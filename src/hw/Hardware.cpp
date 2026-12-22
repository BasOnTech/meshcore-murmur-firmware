#include "core/Version.h"
#include "hw/Hardware.h"
#include "hw/BoardPins.h"
#include "hw/FastCanvas.h"
#include "core/Config.h"
#include "core/App.h"
#include "apps/Wardrive.h"
#include "core/Storage.h"
#include <Wire.h>
#include <SD.h>
#include <LittleFS.h>
#include <soc/usb_serial_jtag_reg.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <sys/time.h>
#include <driver/spi_master.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>
Hardware hardware;
// The flush's pixel data on SPI3 with DMA (Hardware.h, strip). The bus has no pins of its own: pixelsBegin routes
// the screen's clock and data pins to it through the GPIO matrix, pixelsEnd back to SPI2 (FSPI) as Arduino's
// spiAttachSCK/spiAttachMOSI do. Both clocks idle low in mode 0, so the hand-over clocks no bit into the panel;
// its CS and D/C are plain GPIOs that Adafruit's driver keeps (CS low, D/C data) between the two.
static spi_device_handle_t pixelDevice = nullptr;
static bool pixelPending = false;
static void pixelsSetup() {
  spi_bus_config_t bus = {};
  bus.mosi_io_num = bus.miso_io_num = bus.sclk_io_num = bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = Hardware::StripPixels * 2;
  spi_device_interface_config_t dev = {};
  dev.mode = 0;
  dev.clock_speed_hz = 80000000; // as display.setSPISpeed: APB/1
  dev.spics_io_num = -1;
  dev.queue_size = 1;
  dev.flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_NO_DUMMY; // transmit only
  if(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return;
  if(spi_bus_add_device(SPI3_HOST, &dev, &pixelDevice) != ESP_OK) {
    pixelDevice = nullptr;
    spi_bus_free(SPI3_HOST);
  }
}
bool Hardware::pixelsBegin() {
  if(!pixelDevice) return false;
  esp_rom_gpio_connect_out_signal(pins::spiClock, SPI3_CLK_OUT_IDX, false, false);
  esp_rom_gpio_connect_out_signal(pins::spiMosi, SPI3_D_OUT_IDX, false, false);
  return true;
}
void Hardware::pixelsSend(const uint16_t* pixels, size_t count) {
  if(pixelPending) spi_device_polling_end(pixelDevice, portMAX_DELAY);
  static spi_transaction_t trans;
  trans = {};
  trans.length = count * 16;
  trans.tx_buffer = pixels;
  pixelPending = spi_device_polling_start(pixelDevice, &trans, portMAX_DELAY) == ESP_OK;
}
void Hardware::pixelsEnd() {
  if(pixelPending) spi_device_polling_end(pixelDevice, portMAX_DELAY);
  pixelPending = false;
  esp_rom_gpio_connect_out_signal(pins::spiClock, FSPICLK_OUT_IDX, false, false);
  esp_rom_gpio_connect_out_signal(pins::spiMosi, FSPID_OUT_IDX, false, false);
}
// The keyboard controller: 0x6c on the M9 V1.0, 0x6d on a later board (the stock firmware names V1.0 and V1.1).
// The first address that answers is kept and names the revision (boardName).
static uint8_t keyboardAt = pins::keyboardAddress;
bool Hardware::read(TwoWire& bus, uint8_t addr, uint8_t reg, uint8_t* bytes, uint8_t size, bool stop) {
  bus.beginTransmission(addr);
  bus.write(reg);
  if(bus.endTransmission(stop)) return false;
  if(bus.requestFrom(int(addr), int(size)) != size) return false;
  for(unsigned i = 0; i < size; i++) bytes[i] = bus.read();
  return true;
}
bool Hardware::probeKeyboard() {
  for(uint8_t at : {uint8_t(pins::keyboardAddress), uint8_t(pins::keyboardAddress + 1)})
    if(read(Wire1, at, 0, &keyboardHw, 1, true)) {
      keyboardAt = at;
      boardName = at == 0x6d ? "ThinkNode M9 v1.1" : "ThinkNode M9 v1.0";
      micKey = at != 0x6d;
      keyLightSent = -1; // a controller found again (after a reset) gets the light again
      return true;
    }
  return false;
}
// The keyboard controller (its own microcontroller) lights the keys on a press and turns them off 10 s later by
// itself; register 2 holds the PWM duty of that light, 127 after power-on (50 %). Writing a duty lights nothing, 0
// keeps the keys dark (both seen on the owner's v1.1). Sent on a change; a write the controller did not take (not
// found yet, a NACK) is sent again on the next call.
void Hardware::keyLight(uint8_t percent) {
  uint8_t duty = min<unsigned>(percent, 100) * 255 / 100;
  if(!keyboardOk || keyLightSent == duty) return;
  Wire1.beginTransmission(keyboardAt);
  Wire1.write(2);
  Wire1.write(duty);
  if(Wire1.endTransmission() == 0) keyLightSent = duty;
}
bool Hardware::write(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}
// Dark: the panel sleeps too (DISPOFF, SLPIN). With only the backlight off it kept driving the last frame
// for hours, and the static lock-screen clock stayed on as a faint ghost over the next pages.
// ST7789: 120 ms between SLPIN and SLPOUT, 5 ms after SLPOUT; the frame memory is kept.
void Hardware::brightness(uint8_t level) {
  static bool asleep = false;
  static uint32_t sleptAt = 0;
  if(!level) {
    // 256 of 256: always HIGH (the backlight is active LOW). Arduino 2 turned 255 into 256 itself; Arduino 4
    // keeps a LOW slice each period, and light sleep stopping the timer inside it lit the screen until wake-up.
    ledcWrite(pins::backlight, 256);
    if(!asleep && canvas) {
      display.enableDisplay(false);
      display.enableSleep(true);
      asleep = true;
      sleptAt = millis();
    }
    return;
  }
  if(asleep) {
    uint32_t slept = millis() - sleptAt;
    if(slept < 120) delay(120 - slept);
    display.enableSleep(false);
    delay(5);
    display.enableDisplay(true);
    asleep = false;
    shownValid = false;
  }
  ledcWrite(pins::backlight, 255 - level);
}
// V1.1 (keyboard at 0x6d, Airoha AG3335): the enable is active HIGH, GPIO10 is pulsed after power-on and
// $PAIR650 (backup mode) is sent before power-off, as the stock firmware does. V1.0: the enable is active LOW.
void Hardware::gpsPower(bool on) {
  bool v11 = keyboardAt == 0x6d;
  if(!on && gpsPowered && v11) {
    Serial1.print("$PAIR650,0*25\r\n");
    Serial1.flush();
    delay(40);
  }
  gpsPowered = on;
  digitalWrite(pins::gpsEnable, on == v11 ? HIGH : LOW);
  digitalWrite(pins::gpsReset, LOW);
  if(on && v11) {
    delay(50);
    // $PAIR650 leaves the AG3335 in backup mode, also across a restart of the ESP (the enable line does not cut its
    // supply): the wake pulse alone does not bring it back, a reset does (active HIGH; found on hardware).
    digitalWrite(pins::gpsReset, HIGH);
    delay(20);
    digitalWrite(pins::gpsReset, LOW);
    digitalWrite(pins::gpsWake, HIGH);
    delay(5);
    digitalWrite(pins::gpsWake, LOW);
  }
  // 115200 baud: the default 256-byte buffer holds 22 ms, less than a map frame; lost sentences fail their checksums.
  if(on) {
    Serial1.setRxBufferSize(2048);
    Serial1.begin(115200, SERIAL_8N1, pins::gpsRx, pins::gpsTx);
    lastGpsBaud = gpsWokeAt = millis();
    gpsFixAt = 0;
    gpsWakes++;
  } else {
    Serial1.end();
    gpsRestAt = millis();
    movedSinceRest = stillCounted = false;
  }
}
void Hardware::setGps(bool enabled) {
  gpsEnabled = enabled;
  gpsHeldUntil = 0;
  gpsPower(enabled);
}
namespace {
constexpr uint32_t GpsRestMs = 5 * 60000, GpsRestMaxMs = 15 * 60000, GpsSearchMs = 5 * 60000, GpsSettleMs = 5000;
constexpr uint32_t GpsStillMaxMs = 60 * 60000; // still: search at least this often anyway
constexpr float MotionG = 0.04f;               // a change between two 1 s accelerometer samples that counts as moving
uint32_t gpsRest = GpsRestMs;
}
// GPS power saving. The receiver stays on while the clock has no time (GPS is its source then), while the screen is
// on and while wardriving runs. Otherwise it is powered only to refresh the fix: until a fix has held for 5 s (time
// for the clock) or for at most 5 minutes (a start from power-off is slow), then it rests 5 minutes; each search
// without a fix doubles the rest up to 15 minutes (no sky, indoors), a fix brings it back to 5. The last fix stays
// usable (gpsFix) until the next one is due, so adverts, telemetry and the status bar keep the position meanwhile.
// With the motion sensor, a board that has not moved since the rest began keeps resting (up to an hour): the last
// search's answer stands, so a fix stays held and a spot without sky is not searched again.
void Hardware::gpsSave() {
  if(!gpsEnabled) return;
  uint32_t now = millis();
  bool keep = time(nullptr) < 1735689600 || !uiScreenOff() || wardrive::running();
  if(!gpsPowered) {
    bool due = now - gpsRestAt >= gpsRest;
    if(due && !keep && imuOk && accelPrimed && !movedSinceRest && now - gpsRestAt < GpsStillMaxMs) {
      if(gpsHeld()) gpsHeldUntil = (now + GpsRestMs + GpsSearchMs) | 1;
      if(!stillCounted) gpsStillRests++;
      stillCounted = true;
      return;
    }
    if(keep || due) gpsPower(true);
    return;
  }
  bool fixed = gpsTime() && !clockConflict;
  if(!fixed) gpsFixAt = 0;
  else if(!gpsFixAt) gpsFixAt = now;
  if(keep) return;
  if(fixed ? now - gpsFixAt >= GpsSettleMs : now - gpsWokeAt >= GpsSearchMs) {
    gpsRest = fixed ? GpsRestMs : min(gpsRest * 2, GpsRestMaxMs);
    if(fixed) gpsHeldUntil = (now + GpsRestMs + GpsSearchMs) | 1;
    gpsPower(false);
  }
}
void Hardware::begin() {
  REG_CLR_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE);
  gpio_deep_sleep_hold_dis();
  for(int pin : {pins::backlight, pins::peripheralPower}) {
    rtc_gpio_hold_dis(gpio_num_t(pin));
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
  for(int pin : {pins::radioCs, pins::lcdCs, pins::sdCs}) {
    gpio_hold_dis(gpio_num_t(pin));
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(pins::gpsEnable, OUTPUT);
  pinMode(pins::gpsReset, OUTPUT);
  pinMode(pins::gpsWake, OUTPUT);
  pinMode(pins::buzzer, OUTPUT);
  gpio_pulldown_en(gpio_num_t(pins::buzzer)); // keeps the driver transistor off whenever the pin is not driven
  pinMode(pins::usbSense, INPUT_PULLUP);
  digitalWrite(pins::buzzer, LOW);
  digitalWrite(pins::gpsWake, LOW);
  SPI.begin(pins::spiClock, pins::spiMiso, pins::spiMosi);
  display.init(240, 320, SPI_MODE0);
  display.setSPISpeed(80000000); // APB/1; the next step down is 40 MHz
  display.setRotation(1);
  display.fillScreen(0x0862);
  ledcAttachChannel(pins::backlight, 5000, 8, 7);
  brightness(config.brightness);
  canvas = new FastCanvas16(320, 240); // Arduino ESP32 allocates this large buffer from PSRAM when available.
  if(!canvas || !canvas->getBuffer()) {
    Serial.println("FATAL framebuffer allocation");
    while(true) delay(1000);
  }
  for(auto& s : strip) {
    s = static_cast<uint16_t*>(heap_caps_malloc(StripPixels * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if(!s) {
      Serial.println("FATAL strip allocation");
      while(true) delay(1000);
    }
  }
  pixelsSetup();
  font.begin(*canvas);
  font.setFont(u8g2_font_6x13_t_cyrillic);
  font.setFontMode(1);
  canvas->fillScreen(0x0862); // the boot screen follows (uiSplash) once the hardware is up
  flush();
  Wire.begin(pins::sda, pins::scl, 100000);
  Wire.setTimeOut(20);
  // The keyboard is alone on its bus: at 400 kHz a key read takes a third of the time at 100 kHz (read 66 times a
  // second). A controller that does not answer at that gets 100 kHz.
  Wire1.begin(pins::keyboardSda, pins::keyboardScl, 400000);
  Wire1.setTimeOut(20);
  keyboardOk = probeKeyboard();
  if(!keyboardOk) {
    Wire1.setClock(100000);
    keyboardOk = probeKeyboard();
  }
  if(keyboardOk) read(Wire1, keyboardAt, 0xfe, &keyboardFw, 1, true);
  setGps(config.gps); // after the keyboard: its address tells the board revision
  rtcOk = rtc.begin(&Wire);
  if(rtcOk && !rtc.lostPower()) {
    rtc.start();
    DateTime date = rtc.now();
    rtcValid = date.year() >= 2025 && date.year() < 2100;
    if(rtcValid) setUtc(date.unixtime(), "RTC");
  }
  // Never auto-format an existing filesystem. Create ours only on an erased partition (a full erase at install).
  fsOk = mountStorage();
  // 20 MHz (APB/4) reads map tiles about five times faster than the former 4 MHz; a card that will not start
  // at it gets the slow clock.
  sdOk = SD.begin(pins::sdCs, SPI, 20000000);
  if(!sdOk) {
    SD.end();
    sdOk = SD.begin(pins::sdCs, SPI, 4000000);
  }
  uint8_t id = 0;
  if(read(Wire, 0x7c, 0, &id, 1) && id == 0x90) {
    compassOk = write(0x7c, 0x0b, 0x80) && write(0x7c, 0x0b, 0);
    delay(10);
    compassOk = compassOk && write(0x7c, 0x0b, 0x30) && write(0x7c, 0x0a, 0x41);
  }
  if(read(Wire, 0x6b, 0, &id, 1) && id == 5) {
    imuOk = write(0x6b, 0x02, 0x40) && write(0x6b, 0x03, 0x07) && write(0x6b, 0x04, 0) && write(0x6b, 0x06, 1) && write(0x6b, 0x08, 1);
  }
  Serial.printf("HW %s keyboard=%d at=%02x hw=%02x fw=%02x rtc=%d valid=%d sd=%d fs=%d compass=%d imu=%d psram=%lu\n", boardName, keyboardOk, keyboardAt, keyboardHw, keyboardFw, rtcOk, rtcValid, sdOk, fsOk, compassOk, imuOk, (unsigned long)ESP.getPsramSize());
}
void Hardware::tick() {
  gpsSave();
  keyLight(config.keyLight); // a setting changed, or the controller found again

  if(gpsPowered) {
    unsigned budget = 1024;
    while(Serial1.available() && budget--) {
      gps.encode(Serial1.read());
      gpsBytes++;
    }
    static bool fallback = false;
    if(!gpsBytes && !fallback && millis() - lastGpsBaud > 6000) {
      Serial1.updateBaudRate(9600);
      fallback = true;
    }
    if(gpsTime() && gps.time.isUpdated()) {
      DateTime now(gps.date.year(), gps.date.month(), gps.date.day(), gps.time.hour(), gps.time.minute(), gps.time.second());
      bool accepted = setUtc(now.unixtime(), "GPS");
      static uint32_t synced = 0;
      if(accepted && rtcOk && (!rtcValid || millis() - synced > 3600000)) {
        rtc.adjust(now);
        rtcValid = true;
        synced = millis();
      }
    }
  }
  if(millis() - lastSample < 1000) return;
  lastSample = millis();
  uint32_t sum = 0;
  unsigned count = 0;
  analogReadResolution(12);
  analogSetPinAttenuation(pins::battery, ADC_11db);
  for(int i = 0; i < 6; i++) {
    unsigned mv = analogReadMilliVolts(pins::battery);
    if(mv >= 1200 && mv <= 2500) {
      sum += mv;
      count++;
    }
  }
  int8_t usb = digitalRead(pins::usbSense) == LOW;
  if(count) batterySample(2 * sum / count, usb != usbPower, usb); // plugged in or out: the voltage steps
  usbPower = usb;
  uint8_t status = 0, data[6];
  if(compassOk && read(Wire, 0x7c, 9, &status, 1) && (status & 1) && !(status & 2) && read(Wire, 0x7c, 1, data, 6)) {
    for(int i = 0; i < 3; i++) mag[i] = int16_t(uint16_t(data[2 * i]) | (uint16_t(data[2 * i + 1]) << 8)) / 1000.0f;
    compassSample = true;
  }
  if(imuOk && read(Wire, 0x6b, 0x2e, &status, 1) && (status & 1) && read(Wire, 0x6b, 0x35, data, 6)) {
    bool moved = false;
    for(int i = 0; i < 3; i++) {
      float g = int16_t(uint16_t(data[2 * i]) | (uint16_t(data[2 * i + 1]) << 8)) / 16384.0f;
      moved = moved || fabsf(g - accel[i]) > MotionG;
      accel[i] = g;
    }
    if(moved && accelPrimed) {
      movedAt = millis();
      movedSinceRest = true;
    }
    accelPrimed = true;
    imuSample = true;
  }
  if(!keyboardOk && millis() - lastProbe > 2000) {
    lastProbe = millis();
    keyboardOk = probeKeyboard();
    if(keyboardOk && gpsPowered) gpsPower(true);
  }
}
int Hardware::readKey() {
  static uint32_t poll = 0;
  if(millis() - poll < 15 || !keyboardOk) return 0;
  poll = millis();
  uint8_t key = 0;
  if(!read(Wire1, keyboardAt, 1, &key, 1, true)) return 0;
  if(key == 0 || key == 255) return 0;
  lastKey = key;
  keyCount++;
  brightness(config.brightness);
  return key;
}
// Off: the backlight and the screen, GPS and sensor supply off (both active LOW), the LR1110 deselected.
// The M9 has no button on a GPIO: RESET or the power slider turns it on.
void Hardware::powerDown(bool started) {
  if(started) {
    ledcDetach(pins::backlight);
    setGps(false);
    keyLight(0); // the keyboard controller may stay powered: dark keys while off
  }
  const int levels[][2] = {{pins::backlight, HIGH}, {pins::peripheralPower, HIGH}, {pins::radioCs, HIGH}};
  for(auto& l : levels) {
    gpio_hold_dis(gpio_num_t(l[0]));
    pinMode(l[0], OUTPUT);
    digitalWrite(l[0], l[1]);
    gpio_hold_en(gpio_num_t(l[0]));
  }
}
int Hardware::wakePin() const { return -1; }
void Hardware::beep() { ping(2200, 60); }
void Hardware::ping(uint16_t hz, uint16_t ms) {
  if(!config.sound || config.quietNow()) return;
  tone(pins::buzzer, hz, ms); // queued behind notes still playing
  const uint32_t now = millis();
  soundUntil = (int32_t(soundUntil - now) > 0 ? soundUntil : now) + ms + 20;
}
bool Hardware::sounding() const { return int32_t(soundUntil - millis()) > 0; }
void Hardware::quietSleep(bool sleeping) {
  const gpio_num_t pin = gpio_num_t(pins::buzzer);
  if(!sleeping) {
    gpio_hold_dis(pin);
    return;
  }
  digitalWrite(pins::buzzer, LOW); // tone() detached the pin back to the GPIO, whose level is this
  gpio_hold_en(pin);
}
void Hardware::flush() { flushChangedRows(*this); }
void Hardware::text(int x, int y, const String& value, uint16_t color) {
  font.setForegroundColor(color);
  font.setCursor(x, y);
  font.print(value);
}
void Hardware::line(int y, const String& value, uint16_t color) { text(12, y, value, color); }
