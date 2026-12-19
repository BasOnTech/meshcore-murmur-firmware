#include "apps/BatteryLog.h"
#include "core/App.h"
#include "core/Power.h"
#include "core/BlobStore.h"
#include "core/Config.h"
#include "hw/Hardware.h"
#include "i18n/I18n.h"
#include "mesh/MeshRadio.h"
#include <math.h>
#include <time.h>
#if !defined(MM_UI_PREVIEW)
#include <WiFi.h>
#endif
namespace battlog {
namespace {
[[maybe_unused]] constexpr uint32_t Magic = 0x4D4D4231; // "MMB1"; the host program (MM_UI_PREVIEW) keeps no file
constexpr uint32_t TrustedAfter = 1735689600; // 2025-01-01: a clock before this is not set
struct Store {
  Sample s[Samples];
  uint16_t head = 0, n = 0;  // head: where the next sample goes
  uint32_t lastUnix = 0;     // the newest sample's time, 0: unknown
  uint32_t secs[UseCount] = {};
  uint32_t mas[UseCount] = {}; // mA·s
  uint32_t since = 0;          // seconds on battery
};
Store st;
// The current period (PeriodS seconds) and the accounting state.
uint32_t lastTick = 0, newestAt = 0, periodS = 0, mvSum = 0, mvN = 0, txRest = 0;
// Read only by the accounting of the boards (tick), which the host program leaves out.
[[maybe_unused]] uint32_t txMsSeen = 0, gpsBytesSeen = 0, gpsBytesAt = 0, sleptSeen = 0, sleepRest = 0; // light sleep (Power.cpp) in ms, not yet counted
uint16_t onS[6] = {}; // seconds of each flag in this period: usb, screen, ble, wifi, gps, fast
bool booted = true, onUsb = false;
[[maybe_unused]] bool loaded = false;
uint16_t usbFromMv = 0; // the voltage when USB power came, to tell a charge from a short plug-in
unsigned sinceSave = 0;
// Low battery: the voltage averaged over a minute (a transmit dip is not a flat cell), the warnings already given,
// and the power-off countdown.
constexpr int WarnHigh = 20, WarnLow = 10, Empty = 3;
constexpr uint32_t OffDelayMs = 30000;
uint32_t avgSum = 0;
uint16_t avgN = 0, avgMv = 0;
bool sawBattery = false; // a healthy battery (>= 3.5 V, off USB) was seen this boot
int warned = 100;        // the lowest level already announced
int pendingAlert = 0;
uint32_t offAt = 0;
uint16_t simulated = 0; // "battery simulate MV": the guard's voltage, as on battery (checks)
void guard(uint32_t dt, bool usb) {
  uint16_t mv = simulated ? simulated : hardware.batteryMv;
  if(simulated) usb = false;
  if(usb || mv < 2500 || mv > 4500) { // on USB, or no reading: nothing to protect
    avgSum = avgN = 0;
    if(usb) {
      warned = 100;
      if(offAt) {
        offAt = 0;
        pendingAlert = 1; // charging: the power-off is called off
      }
    }
    return;
  }
  avgSum += mv * dt;
  avgN += dt;
  if(avgN < 60) return;
  avgMv = avgSum / avgN;
  avgSum = avgN = 0;
  if(avgMv >= 3500) sawBattery = true;
  // Boards without a USB sense pin (Heltec) guess USB from the voltage: act only after a real battery was seen,
  // so a board on USB with an odd reading never warns or turns itself off.
  if(hardware.usbPower < 0 && !sawBattery && !simulated) return;
  int pc = batteryPercent(avgMv);
  if(pc > warned + 5) warned = 100; // charged meanwhile (or a reading recovered): warn again next time
  if(pc <= Empty && !offAt) {
    offAt = millis() + OffDelayMs;
    pendingAlert = -1;
  } else if(pc <= WarnLow && warned > WarnLow) {
    warned = WarnLow;
    pendingAlert = WarnLow;
  } else if(pc <= WarnHigh && warned > WarnHigh) {
    warned = WarnHigh;
    pendingAlert = WarnHigh;
  }
}
// Typical currents in mA, from datasheet-order figures for these parts; not measured on our boards.
#if defined(MM_COMPACT)
constexpr uint16_t Ma[UseCount] = {22, 18, 0, 25, 10, 10, 90, 5, 250, 3}; // Heltec V4: SX1262 + PA, L76K-class GPS, OLED
#else
constexpr uint16_t Ma[UseCount] = {22, 18, 0, 15, 10, 10, 90, 6, 120, 5}; // M9: LR1110, AG3335, TFT backlight
#endif
// The processor in light sleep (Power.cpp): the ESP32-S3 itself draws well under 1 mA; rounded up for what it keeps on.
constexpr uint16_t SleepMa = 1;
uint16_t screenMa() {
#if defined(MM_COMPACT)
  return 8 + 12u * config.brightness / 255;  // OLED: about the share of lit pixels, contrast barely matters
#else
  return 10 + 50u * config.brightness / 255; // the backlight follows the brightness
#endif
}
bool usbNow() { return hardware.usbPower >= 0 ? hardware.usbPower > 0 : hardware.batteryMv > 4250; }
void push(Sample x) {
  st.s[st.head] = x;
  st.head = (st.head + 1) % Samples;
  if(st.n < Samples) st.n++;
}
void save() {
#if !defined(MM_UI_PREVIEW)
  blob::save("/meshmesh/battery", Magic, st);
#endif
  sinceSave = 0;
}
void close() {
  uint32_t now = hardware.clockTrusted && time(nullptr) > TrustedAfter ? uint32_t(time(nullptr)) : 0;
  if(booted) { // the gap since the last sample before this start
    booted = false;
    unsigned gap = 2; // time unknown: one empty sample marks the restart
    if(now && st.lastUnix && now > st.lastUnix) gap = min<uint32_t>((now - st.lastUnix) / PeriodS, Samples);
    if(st.n)
      for(unsigned i = 1; i < gap; i++) push(Sample{});
  }
  Sample x;
  x.mv = mvN ? mvSum / mvN : 0;
  unsigned half = periodS / 2;
  if(onS[0]) x.flags |= FUsb;
  if(onS[1] > half) x.flags |= FScreen;
  if(onS[2] > half) x.flags |= FBle;
  if(onS[3] > half) x.flags |= FWifi;
  if(onS[4] > half) x.flags |= FGps;
  if(onS[5] > half) x.flags |= FFast;
  push(x);
  st.lastUnix = now;
  newestAt = millis();
  periodS = mvSum = mvN = 0;
  memset(onS, 0, sizeof onS);
  if(++sinceSave >= 12) save();
}
// asleep: seconds of dt the processor spent in light sleep.
[[maybe_unused]] void account(uint32_t dt, uint32_t asleep, bool usb, bool screen, bool ble, bool link, bool wifi, bool gps, bool fast, uint32_t txMs) {
  if(usb != onUsb) {
    // Unplugged after a charge (full, or 0.1 V gained): a new "since the last charge".
    if(!usb && (hardware.batteryMv >= 4100 || hardware.batteryMv >= usbFromMv + 100)) {
      memset(st.secs, 0, sizeof st.secs);
      memset(st.mas, 0, sizeof st.mas);
      st.since = 0;
    }
    if(usb) usbFromMv = hardware.batteryMv;
    onUsb = usb;
  }
  guard(dt, usb);
  periodS += dt;
  if(hardware.batteryMv) {
    mvSum += hardware.batteryMv * dt;
    mvN += dt;
  }
  bool flag[6] = {usb, screen, ble, wifi, gps, fast};
  for(int i = 0; i < 6; i++)
    if(flag[i]) onS[i] += dt;
  if(!usb) {
    st.since += dt;
    auto add = [&](Use u, bool on, uint32_t s, uint16_t ma) {
      if(!on) return;
      st.secs[u] += s;
      st.mas[u] += s * ma;
    };
    // Processor: its time awake; light sleep adds only its small charge.
    add(Cpu, true, dt - asleep, Ma[Cpu]);
    st.mas[Cpu] += asleep * SleepMa;
    add(CpuFast, fast, dt, useMa(CpuFast));
    add(Screen, screen, dt, screenMa());
    add(Gps, gps, dt, Ma[Gps]);
    add(Ble, ble, dt, Ma[Ble]);
    add(BleLink, link, dt, Ma[BleLink]);
    add(Wifi, wifi, dt, Ma[Wifi]);
    add(LoraRx, meshRadio.ready, dt, Ma[LoraRx]);
    add(Other, true, dt, Ma[Other]);
    // Transmit time arrives in ms: whole seconds go to the time, the charge counts every ms.
    txRest += txMs;
    st.secs[LoraTx] += txRest / 1000;
    txRest %= 1000;
    st.mas[LoraTx] += txMs * Ma[LoraTx] / 1000;
  }
  if(periodS >= PeriodS) close();
}
}
const char* useName(Use u) {
  static const char* const names[UseCount] = {N_("Processor"), N_("Processor at full speed"), N_("Screen"), "GPS", "Bluetooth", N_("Bluetooth connection"), "Wi-Fi", N_("LoRa receive"), N_("LoRa transmit"), N_("Other parts")};
  return u < UseCount ? names[u] : "";
}
// CpuFast: Ma is the extra at 240 MHz; it scales with the clock above 80 MHz (powerFastMhz, 160 by default).
uint16_t useMa(Use u) {
  if(u == CpuFast) return Ma[CpuFast] * (max<uint32_t>(powerMhz(), 80) - 80) / 160;
  return u == Screen ? screenMa() : u < UseCount ? Ma[u]
                                                 : 0;
}
uint32_t useSeconds(Use u) { return u < UseCount ? st.secs[u] : 0; }
float useMah(Use u) { return u < UseCount ? st.mas[u] / 3600.0f : 0; }
uint32_t sinceSeconds() { return st.since; }
unsigned count() { return st.n; }
Sample sample(unsigned i) { return i < st.n ? st.s[(st.head + Samples - st.n + i) % Samples] : Sample{}; }
uint32_t newestAge() { return st.n && newestAt ? (millis() - newestAt) / 1000 : 0; }
float drainPerHour() {
  // A straight line through the percentages of the latest samples on battery, at most 6 hours back.
  unsigned k = 0;
  float sx = 0, sy = 0, sxx = 0, sxy = 0;
  for(unsigned i = st.n; i-- > 0 && k < 72;) {
    Sample x = sample(i);
    if(!x.mv || (x.flags & FUsb)) break;
    float px = -float(k), py = batteryPercent(x.mv);
    sx += px, sy += py, sxx += px * px, sxy += px * py;
    k++;
  }
  if(k < 13) return NAN;
  float slope = (k * sxy - sx * sy) / (k * sxx - sx * sx); // % per sample, negative while draining
  return -slope * (3600.0f / PeriodS);
}
void begin() {
#if !defined(MM_UI_PREVIEW)
  loaded = blob::load("/meshmesh/battery", Magic, st) && st.head < Samples && st.n <= Samples;
  if(!loaded) st = Store{};
#endif
  lastTick = millis();
  onUsb = usbNow();
  usbFromMv = hardware.batteryMv;
}
int lastAlert = 0;
uint32_t lastAlertAt = 0;
int alert() {
  int a = pendingAlert;
  pendingAlert = 0;
  if(a) {
    lastAlert = a;
    lastAlertAt = millis();
  }
  return a;
}
String simulate(const String& arg) {
  if(arg == "off") {
    simulated = 0;
    avgSum = avgN = 0;
    if(offAt) {
      offAt = 0;
      pendingAlert = 1;
    }
    warned = 100;
    return "OK battery simulation off";
  }
  long mv = arg.toInt();
  if(mv < 2500 || mv > 4500) return "ERR battery simulate 2500..4500|off";
  simulated = mv;
  avgSum = avgN = 0;
  return "OK the low-battery guard sees " + String(mv) + " mV on battery; it acts on the next minute's average";
}
uint32_t offIn() { return offAt ? max<int32_t>(0, int32_t(offAt - millis())) / 1000 : 0; }
String guardJson() {
  return "{\"off_in\":" + String(offIn()) + ",\"average_mv\":" + String(avgMv) + ",\"simulated\":" + String(simulated) + ",\"last_alert\":" + String(lastAlert) + ",\"alert_age\":" + String(lastAlertAt ? (millis() - lastAlertAt) / 1000 : 0) + "}";
}
void tick() {
  uint32_t now = millis();
#if !defined(MM_UI_PREVIEW)
  if(offAt && int32_t(now - offAt) >= 0 && !powerOffPending()) {
    offAt = 0;
    meshRadio.event = "Battery empty: turning off";
    powerOff(); // flushes the delayed writes (this log too) and sleeps; USB or RESET brings it back
  }
#endif
  if(now - lastTick < 1000) return;
  uint32_t dt = (now - lastTick) / 1000;
  lastTick += dt * 1000;
  if(dt > 60) { // the loop stalled (a long flash write): count no more than a minute
    dt = 60;
    lastTick = now;
  }
#if !defined(MM_UI_PREVIEW)
  if(hardware.gpsBytes != gpsBytesSeen) {
    gpsBytesSeen = hardware.gpsBytes;
    gpsBytesAt = now;
  }
  bool gps = hardware.gpsOn() && now - gpsBytesAt < 10000; // powered and talking: a missing receiver draws nothing
  uint32_t tx = meshRadio.txAirMs - txMsSeen;
  txMsSeen = meshRadio.txAirMs;
  uint32_t slept = powerSleptMs();
  sleepRest += slept - sleptSeen;
  sleptSeen = slept;
  uint32_t asleep = min(sleepRest / 1000, dt);
  sleepRest = min<uint32_t>(sleepRest - asleep * 1000, 1000); // a stalled loop's extra sleep is dropped, as its time is
  account(dt, asleep, usbNow(), !uiScreenOff(), bleActive(), bleConnected(), WiFi.getMode() != WIFI_OFF, gps, getCpuFrequencyMhz() > 80, tx);
#endif
}
void flush() {
  if(periodS >= 60) close(); // most of a period is better kept than lost
  save();
}
String json() {
  String r;
  r.reserve(Samples * 9 + 900);
  r = "{\"period\":" + String(PeriodS) + ",\"age\":" + String(newestAge()) + ",\"unix\":" + String(st.lastUnix) + ",\"since\":" + String(st.since);
  float d = drainPerHour();
  r += ",\"drain\":";
  r += isnan(d) ? String("null") : String(d, 2);
  r += ",\"mv\":[";
  for(unsigned i = 0; i < st.n; i++) {
    if(i) r += ',';
    r += sample(i).mv;
  }
  r += "],\"flags\":[";
  for(unsigned i = 0; i < st.n; i++) {
    if(i) r += ',';
    r += sample(i).flags;
  }
  static const char* const ids[UseCount] = {"cpu", "cpu_fast", "screen", "gps", "ble", "ble_link", "wifi", "lora_rx", "lora_tx", "other"};
  r += "],\"use\":[";
  for(unsigned u = 0; u < UseCount; u++) {
    if(u) r += ',';
    r += "{\"id\":\"" + String(ids[u]) + "\",\"ma\":" + String(useMa(Use(u))) + ",\"s\":" + String(st.secs[u]) + ",\"mah\":" + String(useMah(Use(u)), 1) + "}";
  }
  r += "]}";
  return r;
}
#if defined(MM_UI_PREVIEW)
// Two days: a night with BLE and the CPU at full speed, a charge, then a day with the screen used now and then.
void demo() {
  st = Store{};
  float mv = 4020;
  for(unsigned i = 0; i < Samples; i++) {
    Sample x;
    unsigned h = i / 12;
    bool usb = h >= 20 && h < 23, screen = !usb && (i % 36 < 4), gps = i % 3 == 0;
    x.flags = (usb ? FUsb : 0) | (screen ? FScreen : 0) | FBle | FFast | (gps ? FGps : 0);
    mv += usb ? 6.5f : screen ? -2.2f
                              : -0.9f;
    mv = min(mv, 4180.0f);
    x.mv = i >= 300 && i < 304 ? 0 : uint16_t(mv); // a restart
    push(x);
  }
  uint32_t s = 14 * 3600;
  st.since = s;
  auto set = [&](Use u, uint32_t secs) {
    st.secs[u] = secs;
    st.mas[u] = secs * useMa(u);
  };
  set(Cpu, s), set(CpuFast, s - 1200), set(Screen, 2400), set(Gps, 3100), set(Ble, s), set(BleLink, 0), set(Wifi, 0), set(LoraRx, s), set(Other, s);
  st.secs[LoraTx] = 41;
  st.mas[LoraTx] = 41 * useMa(LoraTx);
  st.lastUnix = time(nullptr);
  newestAt = millis();
}
#endif
}
