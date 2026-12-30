#pragma once
#include <Arduino.h>
#include "hw/Board.h"
#include "hw/BoardPins.h"
#if defined(MM_HELTEC_V4)
#include <Adafruit_SSD1306.h>
#elif defined(MM_COMPACT)
#include <Adafruit_GFX.h>
#else
#include <Adafruit_ST7789.h>
#if !defined(MM_UI_PREVIEW)
#include <esp_heap_caps.h>
#endif
#endif
#include <U8g2_for_Adafruit_GFX.h>
#include <TinyGPSPlus.h>
#include <RTClib.h>

class Hardware {
 public:
#if defined(MM_HELTEC_V4)
  Adafruit_SSD1306 display;
#elif defined(MM_COMPACT)
  Adafruit_GFX* panel = nullptr; // the board's screen; nullptr when it has none or it did not answer
#else
  Adafruit_ST7789 display;
#endif
  GFXcanvas16* canvas = nullptr;
#if !defined(MM_HELTEC_V4) && !defined(MM_COMPACT)
  static constexpr int HashRows = 240;
  uint64_t shownHash[HashRows] = {}; // a hash of each row last sent to the panel: flush() sends only the rows that differ
  bool shownValid = false;           // false: the next flush sends the whole frame
  uint32_t flushRows = 0;    // rows sent by the last flush
  // The flush's pixel data by DMA (Hardware.cpp): two strips of columns, one filled while the other goes out.
  // The screen shares its SPI pins with the radio and the SD on Arduino's SPI bus (SPI2), whose driver sends 64 bytes
  // at a time and waits for each: a whole frame took 36 ms instead of 15. Within a flush, with that bus's lock held
  // (startWrite), the clock and data pins are handed to SPI3, otherwise unused, and given back after the last strip.
  static constexpr int StripColumns = 16, StripPixels = StripColumns * 240;
  uint16_t* strip[2] = {}; // internal DMA-capable RAM; nullptr until begin()
  bool pixelsBegin();      // false: no DMA, the strips go through display.writePixels (byte order swapped there)
  void pixelsSend(const uint16_t* pixels, size_t count); // big-endian; waits for the strip before it first
  void pixelsEnd();        // waits for the last strip and gives the pins back to SPI2
#endif
  U8G2_FOR_ADAFRUIT_GFX font;
  TinyGPSPlus gps;
  RTC_PCF8563 rtc;
  bool keyboardOk = false, rtcOk = false, rtcValid = false, sdOk = false, fsOk = false;
  bool compassOk = false, imuOk = false, compassSample = false, imuSample = false;
  float mag[3] = {}, accel[3] = {};
  uint16_t batteryMv = 0;  // smoothed (batterySample): what the screens, the page, the app and the battery log use
  uint32_t batteryAvg = 0; // the running average × 16
  // A 1 s sample in: averaged over about 16 s, and batteryMv follows only a change of 8 mV or more. The cell's
  // voltage moves by tens of mV with the load and, on a charger, its current, and 10 mV is 2 % around 3.75 V: shown
  // raw, the percentage jumped (57, 60, 61, 58 on USB power). A step of 150 mV, or plugging in or out (step), is
  // taken at once.
  // On the charger (charging, from a sense pin) the charge current lifts the measured voltage by about 160 mV on the
  // M9: shown as it is, 49 % became 74 % on plugging in. batteryMv is then the cell's estimated resting voltage:
  // the lift is measured over the first minute (the average settles in about 16 s, the charger later) against the
  // last batteryMv on battery (ChargeLift when the board started on USB) and taken off; once the charger holds its
  // full voltage (ChargeFullMv) its current tapers and the lift fades over ChargeTaperMs. On the charger batteryMv
  // does not fall.
  // Unplugged, the average starts from that estimate rather than from one sample taken while the charger lets go,
  // and for UnplugHoldMs batteryMv stays at or below it: the cell's voltage stays raised for minutes after a charge
  // (66 % on the charger read 72, 71, 70 ... after unplugging).
  static constexpr int ChargeLift = 150, ChargeFullMv = 4170;
  static constexpr uint32_t ChargeLiftMs = 60000, ChargeTaperMs = 3600000, UnplugHoldMs = 300000;
  uint16_t batteryRawMv = 0; // smoothed, as measured (on the charger with its lift)
  uint16_t restMv = 0;       // the last batteryMv on battery, 0: none since the start
  uint16_t unplugMv = 0;     // batteryMv when unplugged, 0 once UnplugHoldMs has passed
  int chargeLift = 0;
  bool wasCharging = false;
  uint32_t chargeSince = 0, chargeFullSince = 0, unplugAt = 0;
  void batterySample(uint16_t mv, bool step = false, bool charging = false) {
    uint32_t now = millis();
    bool unplugged = step && !charging && wasCharging && batteryMv;
    wasCharging = charging;
    int32_t target = int32_t(mv) << 4, avg = int32_t(batteryAvg);
    if(unplugged) {
      avg = int32_t(batteryMv) << 4;
      unplugMv = batteryMv;
      unplugAt = now;
    } else if(!batteryAvg || step || abs(int(mv) - (avg >> 4)) >= 150) avg = target;
    else avg += (target - avg) / 16;
    batteryAvg = uint32_t(avg);
    batteryRawMv = uint16_t((avg + 8) >> 4);
    int shown = batteryRawMv;
    if(charging) {
      unplugMv = 0;
      if(step) {
        chargeSince = now;
        chargeFullSince = 0;
        chargeLift = restMv ? 0 : ChargeLift;
      }
      if(restMv && now - chargeSince < ChargeLiftMs) chargeLift = max(0, int(batteryRawMv) - int(restMv));
      if(!chargeFullSince && batteryRawMv >= ChargeFullMv) chargeFullSince = now | 1;
      int lift = chargeLift;
      if(chargeFullSince) {
        uint32_t t = min(now - chargeFullSince, ChargeTaperMs);
        lift = int(int64_t(chargeLift) * (ChargeTaperMs - t) / ChargeTaperMs);
      }
      shown = max(shown - lift, int(batteryMv)); // at plug-in batteryMv is still the reading on battery
    } else if(unplugMv) {
      if(now - unplugAt < UnplugHoldMs) shown = min(shown, int(unplugMv));
      else unplugMv = 0;
    }
    if(!batteryMv || (step && !unplugged) || abs(shown - int(batteryMv)) >= 8 || avg == target) batteryMv = uint16_t(shown);
    if(!charging) restMv = batteryMv;
  }
  int8_t usbPower = -1; // USB power (charging) from a sense pin: 1 yes, 0 battery, -1 no pin (the screens guess from the voltage)
  uint32_t gpsBytes = 0, lastKey = 0, keyCount = 0, utc = 0;
  uint8_t keyboardHw = 0, keyboardFw = 0;
  const char* boardName = MM_BOARD_NAME; // the M9 adds its revision once the keyboard answers (Hardware.cpp)
  bool micKey = true; // false on the M9 V1.1: its keyboard has no MIC key, hold OK (about 5 s) locks instead (Ui.cpp)
#if defined(MM_HELTEC_V4)
  Hardware() : display(128, 64, &Wire, pins::oledReset) {}
#elif defined(MM_COMPACT)
  Hardware() {}
#else
  Hardware() : display(&SPI, pins::lcdCs, pins::lcdDc, pins::lcdReset) {}
#endif
  bool clockTrusted = false, clockConflict = false;
  String clockSource = "unset";
  void beginClock();
  bool setUtc(uint32_t epoch, const char* source, bool persist = false);
  String clockInfo();
  bool gpsFix();
  // M9 GPS power saving: while the receiver rests, the last fix stays usable until the next one is due.
  bool gpsHeld() { return gpsHeldUntil && int32_t(millis() - gpsHeldUntil) < 0 && gps.location.isValid() && !clockConflict; }
  bool gpsResting() const { return gpsEnabled && !gpsPowered; }
#if defined(MM_COMPACT)
  bool gpsOn() const { return gpsEnabled; } // the Heltec keeps its GPS powered while enabled
#else
  bool gpsOn() const { return gpsPowered; }
#endif
  uint32_t gpsWakes = 0;
  // M9: rests the motion sensor kept going because the board had not moved (gpsSave); time of the last motion.
  uint32_t gpsStillRests = 0, movedAt = 0;
  uint32_t clockSyncAt = 0;
  uint32_t clockAge() const { return clockSyncAt ? uint32_t(millis() - clockSyncAt) : UINT32_MAX; }
  bool gpsTime(); // the receiver's date and time may set the clock
  unsigned gpsInView(String* systems = nullptr); // satellites in view (GSV); systems: "GP:9 GB:6"
  void begin();
  void tick();
  int readKey();
  void brightness(uint8_t level);
  // M9: how bright the keyboard lights on a key press, 0 (dark)..100 % (Hardware.cpp). tick() applies
  // config.keyLight. Does nothing on the Heltec.
  void keyLight(uint8_t percent);
  void setGps(bool enabled);
  void beep();
  void ping(uint16_t hz, uint16_t ms);
  // A tone is still playing (queued notes included): no light sleep then (Power.cpp). The unplug beep was the first
  // to play on battery with the screen dark; the board slept within it, the LEDC stopped and woke 10 times a second,
  // and the beep came out as crackling static.
  bool sounding() const;
  void quietSleep(bool sleeping); // light sleep: the buzzer's driver held off, so its transistor cannot pick up noise
  void flush();
  // Power off (Power.cpp): the screen, GPS and peripheral supplies off; the levels are held through
  // deep sleep. started: begin() ran; false on a wake that goes back to sleep, when only the pin levels
  // are set again.
  void powerDown(bool started);
  int wakePin() const; // the button that turns it on again, pressed = LOW; -1: only RESET or the power switch
  void text(int x, int y, const String& value, uint16_t color = 0xffff);
  void line(int y, const String& value, uint16_t color = 0xffff);

 private:
  uint32_t lastSample = 0, lastProbe = 0, lastGpsBaud = 0;
  bool gpsEnabled = false, gpsPowered = false;
  bool movedSinceRest = true, stillCounted = false, accelPrimed = false;
  uint32_t gpsWokeAt = 0, gpsFixAt = 0, gpsRestAt = 0, gpsHeldUntil = 0;
  uint32_t soundUntil = 0;
  int16_t keyLightSent = -1; // the duty the keyboard controller took last; -1: send the next one
  void gpsPower(bool on);
  void gpsSave();
  bool read(TwoWire& bus, uint8_t addr, uint8_t reg, uint8_t* bytes, uint8_t size, bool stop = false);
  bool write(uint8_t addr, uint8_t reg, uint8_t value);
  bool probeKeyboard(); // M9: the keyboard controller at either of its addresses
};
extern Hardware hardware;
#if !defined(MM_HELTEC_V4) && !defined(MM_COMPACT) && !defined(MM_UI_PREVIEW)
// The 320x240 ST7789 screen (M9): the canvas goes out from its first changed row to its last. A moved cursor,
// the status bar clock or a toast sends a few rows instead of all 240 (150 KB, over 15 ms at 80 MHz).
// A row is compared by a 64-bit hash kept in internal RAM rather than against a copy of the last frame:
// the canvas is in PSRAM, and comparing with a copy read both frames (300 KB) and wrote the changed rows again.
// Every step of both lanes is a bijection, so a change confined to one 32-bit word is always seen; a wider
// change goes unnoticed only if both lanes collide (about 1 in 2^64).
struct RowHash {
  uint32_t a = 0x811c9dc5, b = 0x9747b28c;
  void add(uint32_t w) {
    a = (a ^ w) * 0x01000193u;
    b = (b + w) * 0x9e3779b1u;
    b ^= b >> 15;
  }
  uint64_t value() const { return uint64_t(a) << 32 | b; }
};
inline uint64_t rowHash(const uint32_t* p, int words) {
  RowHash r;
  for(int i = 0; i < words; i++) r.add(p[i]);
  return r.value();
}
inline void flushChangedRows(Hardware& h) {
  const int W = h.canvas->width(), H = h.canvas->height();
  uint16_t* buf = h.canvas->getBuffer();
  static constexpr int Strip = Hardware::StripColumns; // columns gathered at a time: one PSRAM cache line a row
  if(H > Hardware::HashRows || W % Strip) {
    h.display.drawRGBBitmap(0, 0, buf, W, H);
    h.flushRows = H;
    return;
  }
  // The panel is portrait: it refreshes along our columns. Rows written in landscape (MADCTL MV) met its scan line on
  // a diagonal, so a moving highlight showed a triangle of the old frame; and two bands written one after the other
  // (the old and the new highlight) could be split by a refresh, both rows lit or neither for a frame. So the rows
  // from the first changed to the last go out in one window, column by column in the panel's own order (MY only:
  // canvas column x is memory row 319 - x, CASET y): the scan overtakes the write at most once, along a straight
  // line. Restored to rotation 1's MY|MV after the frame.
  static constexpr uint8_t Native = 0x80, Landscape = 0xA0; // ST77XX_MADCTL_MY; MY | MV
  // Only the rows outside the window are hashed before it is sent: from the top down to the first changed row and
  // from the bottom up to the last (their hashes are unchanged, so nothing is stored). The rows in the window are
  // hashed while their columns are gathered, as the strip before goes out by DMA: hashing every row first read the
  // whole canvas from PSRAM again and took 6 ms of a frame.
  auto differs = [&](int y) { return rowHash(reinterpret_cast<const uint32_t*>(buf + y * W), W / 2) != h.shownHash[y]; };
  int first = 0, last = H - 1;
  if(h.shownValid) {
    while(first < H && !differs(first)) first++;
    if(first < H)
      while(last > first && !differs(last)) last--;
  }
  h.flushRows = 0;
  if(first < H) {
    const int rows = last - first + 1;
    static RowHash hashes[Hardware::HashRows];
    for(int r = 0; r < rows; r++) hashes[r] = RowHash();
    h.display.sendCommand(ST77XX_MADCTL, &Native, 1);
    h.display.startWrite();
    h.display.setAddrWindow(first, 0, rows, W); // CASET first..last, RASET every column
    const bool dma = h.pixelsBegin();
    int k = 0;
    for(int x0 = 0; x0 < W; x0 += Strip, k ^= 1) {
      uint16_t* line = h.strip[k]; // the other strip may still be going out
      for(int r = 0; r < rows; r++) {
        const uint32_t* src = reinterpret_cast<const uint32_t*>(buf + (first + r) * W + x0);
        RowHash& rh = hashes[r];
        uint16_t* out = line + r;
        for(int i = 0; i < Strip / 2; i++, out += 2 * rows) {
          const uint32_t w = src[i]; // two pixels, the left one in the low half
          rh.add(w);
          if(dma) { // the panel takes big-endian
            out[0] = __builtin_bswap16(uint16_t(w));
            out[rows] = __builtin_bswap16(uint16_t(w >> 16));
          } else {
            out[0] = uint16_t(w);
            out[rows] = uint16_t(w >> 16);
          }
        }
      }
      if(dma) h.pixelsSend(line, size_t(Strip) * rows);
      else h.display.writePixels(line, uint32_t(Strip) * rows);
    }
    if(dma) h.pixelsEnd();
    h.display.endWrite();
    h.display.sendCommand(ST77XX_MADCTL, &Landscape, 1);
    for(int r = 0; r < rows; r++) h.shownHash[first + r] = hashes[r].value();
    h.flushRows = rows;
  }
  h.shownValid = true;
}
#endif
// Charge of a Li-ion cell from its voltage, rounded: the same curve as batteryPercent() of web/index.html,
// so the screen, the page and the app agree. Fitted to a full discharge of the M9's cell at a steady, mostly idle load
// (docs/power.md): it reads 4.30 V off the charger and holds above 4.20 V for hours (about an eighth of its charge),
// spends most of the rest between 3.95 and 3.75 V and is nearly empty at 3.70 V. The
// earlier curve (35 % at 3.70 V, 15 % at 3.60 V) showed 60 % with a third left and dropped from 35 % to 7 % in
// the last two hours.
inline unsigned batteryPercent(uint16_t v) {
  static const uint16_t mv[] = {3500, 3650, 3700, 3750, 3800, 3850, 3900, 4000, 4100, 4200, 4300};
  static const uint8_t pc[] = {0, 3, 7, 15, 33, 46, 55, 67, 78, 88, 100};
  constexpr int n = sizeof(mv) / sizeof(mv[0]);
  if(v <= mv[0]) return 0;
  for(int i = 1; i < n; i++)
    if(v <= mv[i]) {
      unsigned span = mv[i] - mv[i - 1];
      return pc[i - 1] + (2u * (pc[i] - pc[i - 1]) * (v - mv[i - 1]) + span) / (2 * span);
    }
  return 100;
}
// Charge of another node's cell (a repeater's or room's status), a rough guess: the usual Li-ion curve, full at 4.20 V.
// The curve above is this M9's own, whose reading is about 0.1 V higher. -1: no battery reported (0 V), or a voltage
// that no single Li-ion cell has.
inline int nodeBatteryPercent(uint16_t v) {
  static const uint16_t mv[] = {3300, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
  static const uint8_t pc[] = {0, 5, 15, 35, 55, 70, 82, 93, 100};
  constexpr int n = sizeof(mv) / sizeof(mv[0]);
  if(v < 2500 || v > 4400) return -1;
  if(v <= mv[0]) return 0;
  for(int i = 1; i < n; i++)
    if(v <= mv[i]) return pc[i - 1] + (pc[i] - pc[i - 1]) * (v - mv[i - 1]) / (mv[i] - mv[i - 1]);
  return 100;
}
