#include "core/Power.h"
#include "core/App.h"
#include "apps/People.h"
#include "apps/Wardrive.h"
#include "apps/BatteryLog.h"
#include "hw/BoardPins.h"
#include "mesh/MeshRadio.h"
#include "apps/Radar.h"
#include "net/BleDiagnostics.h"
#include "net/WifiDiagnostics.h"
#include "hw/Hardware.h"
#include "games/chess/ChessNet.h"
#include "games/duel/Duel.h"
#include "games/chess/ChessTour.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#if !defined(MM_COMPACT)
#include "apps/Maps.h"
#include "apps/Spectrum.h"
#include "net/Internet.h"
#include "net/Updater.h"
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <WiFi.h>
namespace {
TaskHandle_t volatile idleTask = nullptr;
uint32_t inputAt = 0, idleWaits = 0, idleMs = 0, radioEvents = 0;
constexpr uint32_t IdlePollMs = 20; // below the 30 ms button debounce; also drains GPS/USB regularly
// With the screen on: still under a 30 fps frame and close to the M9's 15 ms keyboard poll (the first second after
// a key keeps the 2 ms pause). The 2 ms pause alone ran the loop ~320 times a second on an idle M9 screen, 29 % of
// the CPU at 160 MHz; this wait, ~110 times and 15 %.
constexpr uint32_t ScreenPollMs = 10;
// Work done in slices of the loop that a longer wait would slow down.
bool slicedWork() {
#if !defined(MM_COMPACT)
  if(maps.reading() || maps.webCounting || spectrum::sweeping() || internet.state != Internet::Off) return true;
#endif
  return portalActive();
}
}
void IRAM_ATTR powerRadioIrq() {
  // Called only from the RadioLib GPIO ISR. A pending notification also closes the race
  // between checking the radio IRQ and blocking the task. The RTOS controls sleep;
  // other tasks can still run during this wait.
  if(!idleTask) return;
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(idleTask, &woken);
  if(woken) portYIELD_FROM_ISR();
}
namespace {
void waitForRadio(bool usbIdle) {
  if(!idleTask) idleTask = xTaskGetCurrentTaskHandle();
  bool screenOn = !uiScreenOff();
  if(!usbIdle || radar.active || radar.csi != Radar::CsiOff || wifiProbeActive() || bleProbeActive() || !meshRadio.ready || meshRadio.busy() ||
     millis() - inputAt < 1000 || digitalRead(pins::radioIrq) == HIGH || (screenOn && slicedWork())) {
    ulTaskNotifyTake(pdTRUE, 0);
#if !defined(MM_COMPACT)
    if(maps.reading()) { // between the read passes of a map tile: one tick, still a turn for the other tasks
      delay(1);
      return;
    }
#endif
    delay(2);
    return;
  }
  // Block the task, rather than putting the CPU to sleep from application context.
  // BLE and USB tasks remain runnable; RX/TX IRQs release this wait immediately.
  uint32_t start = millis();
  if(ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(screenOn ? ScreenPollMs : IdlePollMs))) radioEvents++;
  idleWaits++;
  idleMs += millis() - start;
}
}
namespace {
uint32_t offAt = 0;
// The wake button pressed at boot: on after it is held 0.7 s (with the boot, about a second), then released.
bool wakeHeld(int pin) {
  uint32_t start = millis();
  while(millis() - start < 700) {
    if(digitalRead(pin) == HIGH) return false;
    delay(5);
  }
  start = millis();
  while(digitalRead(pin) == LOW && millis() - start < 4000) delay(10);
  return true;
}
[[noreturn]] void sleepNow(int pin);
}
String powerOff() {
  if(!offAt) {
    offAt = millis() + 1500;
    meshRadio.event = "Turning off";
    meshRadio.dirty = true;
  }
  int way = powerOnWay();
  return way >= 0 ? "OK turning off; hold the button to turn on" : "OK turning off; RESET or the power switch turns it on";
}
bool powerOffPending() { return offAt != 0; }
int powerOnWay() { return hardware.wakePin(); }
void flushAll() {
  people::flush();
  wardrive::flush();
  battlog::flush();
  meshRadio.flush();
  chessNet.flush();
  duels.flush();
  tour::net.flush();
  creature.flush();
  dicer.flush(); // counters wait 2 s before writing
}
void powerOffTick() {
  if(!offAt || int32_t(millis() - offAt) < 0) return;
  if(meshRadio.busy() && millis() - offAt < 5000) return;
#if !defined(MM_COMPACT)
  updater::confirm(); // turned off by the user or the empty battery: not a failed start
#endif
  flushAll();
  Serial.println("OFF");
  Serial.flush();
  uiFarewell();
  uint32_t shown = millis();
  int pin = hardware.wakePin();
  // A button still held (the hold that chose "Turn off") would wake the board at once.
  if(pin >= 0) {
    while(digitalRead(pin) == LOW && millis() - shown < 10000) delay(10);
    delay(50);
  }
  while(millis() - shown < 3000) delay(10); // time to read it
  if(radar.active) radar.release();
  meshRadio.sleep();
  if(WiFi.getMode() != WIFI_OFF) WiFi.mode(WIFI_OFF);
  hardware.powerDown(true);
  sleepNow(pin);
}
namespace {
void sleepNow(int pin) {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if(pin >= 0) {
    gpio_num_t g = gpio_num_t(pin);
    esp_sleep_enable_ext0_wakeup(g, 0);
    rtc_gpio_pullup_en(g);
    rtc_gpio_pulldown_dis(g);
  }
  gpio_deep_sleep_hold_en(); // the levels Hardware::powerDown() held
  esp_deep_sleep_start();
}
}
void powerBootCheck() {
  if(!(esp_sleep_get_wakeup_causes() & (1UL << ESP_SLEEP_WAKEUP_EXT0))) return;
  int pin = hardware.wakePin();
  if(pin < 0) return;
  rtc_gpio_deinit(gpio_num_t(pin));
  pinMode(pin, INPUT_PULLUP);
  if(wakeHeld(pin)) return;
  hardware.powerDown(false);
  sleepNow(pin);
}
uint32_t powerIdleWaits() { return idleWaits; }
uint32_t powerIdleMs() { return idleMs; }
uint32_t powerRadioEvents() { return radioEvents; }
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <driver/uart_wakeup.h>
#include <esp_bt.h>
#include <WiFi.h>
#include "core/App.h"
#include "apps/People.h"
#include "core/Config.h"
#include "hw/BoardPins.h"
#include "mesh/MeshRadio.h"
#include "mesh/MeshServer.h"
#include "mesh/Companion.h"
#include "hw/Hardware.h"
#include "apps/Radar.h"
#include "net/Internet.h"
#include "apps/People.h"
#include "net/BleDiagnostics.h"
#include "net/WifiDiagnostics.h"
#if defined(MM_NATIVE_USB)
#include <HWCDC.h>
#endif

namespace {
constexpr uint32_t Slow = 80;
// The clock while in use. 160 MHz: drawing a frame on the M9 took 25.7 ms against 21.3 ms at 240 (PSRAM and the
// display bus bound), the UI felt the same. USB `power fast 160|240` (not saved) compares them.
uint32_t Fast = 160;
constexpr uint32_t AwakeAfterInput = 30000; // no light sleep this long after a key, USB or BLE command
constexpr uint32_t FirstSleep = 60000;      // after boot: time for the role choice, the advert and USB checks
constexpr uint32_t SleepMs = 500;           // timer wake: keys, room pushes and adverts run at least this often
#if defined(MM_COMPACT)
constexpr uint32_t NormalSleepMs = SleepMs; // the button wakes the board itself
#else
constexpr uint32_t NormalSleepMs = 100; // the M9 keyboard has no interrupt line: it is read on each wake
#endif
bool sleepOnUsb = false; // USB `power usbsleep on`: sleep on USB power too, to measure it with a USB meter
uint32_t sleeps = 0, slowAt = 0;
uint64_t sleptUs = 0, slowMs = 0;
bool radiosUp();
void clock(uint32_t mhz) {
  if(getCpuFrequencyMhz() == mhz) return;
  if(radiosUp()) return; // the Wi-Fi driver or Bluetooth controller keeps the clock it started with
  if(mhz == Slow) slowAt = millis();
  else slowMs += millis() - slowAt;
  setCpuFrequencyMhz(mhz);
#if defined(MM_POWER_DEBUG)
  Serial.printf("PWR clock %u at %lu\n", unsigned(mhz), millis());
#endif
}
// Something needs the full clock or the Wi-Fi radio; the board neither slows down nor sleeps.
// The clock never changes under a running Wi-Fi driver or Bluetooth controller (which, once started,
// stays up until reboot, see Portal.cpp): without this rule a CSI check followed by a map upload over
// the access point ended in a panic on the M9 three times out of three; with it the same run passes.
bool radiosUp() { return WiFi.getMode() != WIFI_OFF || esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_IDLE; }
bool inUse() {
  return !uiScreenOff() || radiosUp() || portalActive() || radar.active || radar.csi != Radar::CsiOff || wifiProbeActive() || bleProbeActive()
#if !defined(MM_COMPACT)
         || internet.state != Internet::Off
#endif
         || millis() - inputAt < 10000;
}
// Normal mode sleeps too, but only where nothing is lost: the GPS resting (its UART bytes would be), no app linked
// (the bytes that wake the board over USB-UART are), and off USB power on the M9 (a host there may send at any time;
// battery life does not matter then). The Heltec's native USB is checked below.
bool normalMaySleep() {
  if(companion::connected() || hardware.gpsOn()) return false;
  return sleepOnUsb || hardware.usbPower != 1;
}
bool maySleep(bool usbIdle) {
  if(bleActive() || !usbIdle || meshRadio.busy() || hardware.sounding()) return false;
  if(config.role == RoleNormal ? !normalMaySleep() : !meshServer.running()) return false;
  if(millis() < FirstSleep || millis() - inputAt < AwakeAfterInput) return false;
#if defined(MM_NATIVE_USB)
  if(HWCDC::isPlugged()) return false; // light sleep would drop the USB Serial/JTAG link of a computer
#endif
  return digitalRead(pins::radioIrq) == LOW; // a received packet waits: handle it first
}
portMUX_TYPE sleepMux = portMUX_INITIALIZER_UNLOCKED;
// As stock MeshCore (ESP32Board::sleep): the radio IRQ pin carries the RadioLib rising-edge interrupt.
// Wake-up needs a level type on it; with interrupts held, a packet arriving meanwhile cannot start
// an endless level interrupt, and the rising edge is restored before they run again.
void lightSleep() {
  const gpio_num_t irq = gpio_num_t(pins::radioIrq);
#if !defined(MM_NATIVE_USB)
  Serial.flush();
  uart_wakeup_cfg_t wake{};
  wake.wakeup_mode = UART_WK_MODE_ACTIVE_THRESH;
  wake.rx_edge_threshold = 3;
  uart_wakeup_setup(UART_NUM_0, &wake);
  esp_sleep_enable_uart_wakeup(0); // the waking bytes are lost
#endif
  esp_sleep_enable_timer_wakeup((config.role == RoleNormal ? NormalSleepMs : SleepMs) * 1000ULL);
  hardware.quietSleep(true);
#if defined(MM_POWER_DEBUG)
  if(sleeps < 5) Serial.printf("PWR sleep %lu at %lu\n", sleeps, millis());
#endif
  portENTER_CRITICAL(&sleepMux);
  if(gpio_get_level(irq)) {
    portEXIT_CRITICAL(&sleepMux);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    hardware.quietSleep(false);
    return;
  } // a packet came in: handle it first
  gpio_wakeup_enable(irq, GPIO_INTR_HIGH_LEVEL); // SX126x DIO1 / LR1110 IRQ / SX127x DIO0: packet received
#if defined(MM_COMPACT)
  if(pins::button >= 0) gpio_wakeup_enable(gpio_num_t(pins::button), GPIO_INTR_LOW_LEVEL); // polled, no interrupt attached
#endif
  esp_sleep_enable_gpio_wakeup();
  int64_t start = esp_timer_get_time();
  esp_light_sleep_start();
  gpio_wakeup_disable(irq);
  gpio_set_intr_type(irq, GPIO_INTR_POSEDGE);
#if defined(MM_COMPACT)
  if(pins::button >= 0) gpio_wakeup_disable(gpio_num_t(pins::button));
#endif
  bool packet = gpio_get_level(irq);
  portEXIT_CRITICAL(&sleepMux);
  hardware.quietSleep(false); // before a beep for the packet that woke us
  sleptUs += esp_timer_get_time() - start;
  sleeps++;
  if(packet) radioIrqPending(); // the edge passed during sleep
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  // USB-UART host: the bytes that woke the board arrive garbled; drop them and stay awake for its commands.
  if(esp_sleep_get_wakeup_causes() & (1UL << ESP_SLEEP_WAKEUP_UART)) {
    delay(3);
    while(Serial.available()) Serial.read();
    inputAt = millis();
  }
}
}

void powerWake() {
  inputAt = millis();
  clock(Fast);
}
void powerTick(bool usbIdle) {
  bool busy = inUse();
  clock(busy ? Fast : Slow);
  if(!busy && maySleep(usbIdle)) {
    delay(2);
    lightSleep();
  } else waitForRadio(usbIdle);
}
uint8_t powerMhz() { return getCpuFrequencyMhz(); }
uint32_t powerFastMhz() { return Fast; }
void powerSleepOnUsb(bool on) { sleepOnUsb = on; }
// Never under a running Wi-Fi driver or Bluetooth controller: the clock must not change there (radiosUp).
bool powerSetFast(uint32_t mhz) {
  if((mhz != 160 && mhz != 240) || radiosUp()) return false;
  Fast = mhz;
  if(getCpuFrequencyMhz() != Slow) clock(Fast);
  return true;
}
bool powerSleepOnUsb() { return sleepOnUsb; }
const char* powerHeldBy() { // inUse() without the screen and recent input
  if(esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_IDLE || bleProbeActive()) return "BLE";
  if(radar.active || radar.csi != Radar::CsiOff) return "radar";
#if !defined(MM_COMPACT)
  if(internet.state != Internet::Off) return "web";
#endif
  if(WiFi.getMode() != WIFI_OFF || portalActive() || wifiProbeActive()) return "Wi-Fi";
  return nullptr;
}
uint32_t powerSleeps() { return sleeps; }
uint32_t powerSleptMs() { return uint32_t(sleptUs / 1000); }
uint32_t powerSlowMs() { return uint32_t(slowMs + (getCpuFrequencyMhz() == Slow ? millis() - slowAt : 0)); }
