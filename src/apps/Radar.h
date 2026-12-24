#pragma once
#include <Arduino.h>
// Signal radar, after Stevee87's RSSI target tracker: a sweep of nearby Wi-Fi access points,
// Bluetooth LE devices (phones, watches, headphones) and directly heard LoRa nodes, and homing
// on one of them. RSSI measures signal strength only: it gives neither a bearing nor a distance.
struct RadarTarget {
  enum Kind : uint8_t { Wifi,
                        Ble,
                        Lora };
  // What the device is: from the appearance it advertises or its maker's advertising format, a printer by its name.
  enum Device : uint8_t { Unknown,
                          Phone,
                          Watch,
                          Audio,
                          Personal,
                          Computer,
                          Input,
                          Sensor,
                          Tracker,
                          FindMy,
                          Printer };
  Kind kind = Wifi;
  uint64_t id = 0;
  char name[33] = {};
  uint8_t channel = 0;
  bool open = false;
  Device device = Unknown;
  bool guess = false; // the device did not say so itself: its maker or its name suggests it
  uint8_t node = 0;   // LoRa: the node's type in its advert (Peer::type)
  uint16_t vendor = 0xffff;
  int8_t rssi = -127;
  uint32_t seen = 0;
  // Place in the list: `level` averages rssi over a few seconds, `rank` follows it in steps (Radar::sort).
  // 1: no reading yet.
  float level = 1, rank = 1;
};
class Radar {
 public:
  static constexpr unsigned MaxTargets = 64, HistorySize = 120;
  enum WifiState : uint8_t { WifiOff,
                             WifiReady,
                             WifiPortal,
                             WifiBusy,
                             WifiFailed };
  enum BleState : uint8_t { BleOff,
                            BleReady,
                            BleBusy,
                            BleFailed };
  RadarTarget targets[MaxTargets];
  unsigned count = 0;
  bool active = false, tracking = false, dirty = false;
  WifiState wifi = WifiOff;
  BleState ble = BleOff;
  uint32_t sweeps = 0;
  // USB diagnostics: last scan start error and result count, scan time, driver scan-done status.
  int16_t scanStart = 0, scanResult = 0;
  uint32_t scanMs = 0, doneStatus = 0, doneNumber = 0;
  // Homing on `focus`: the median of recent windows feeds a fast and a slow average; their
  // difference, with hysteresis and a hold time, is the trend. sample(0) is the oldest kept sample.
  RadarTarget focus;
  float fast = 0, slow = 0;
  uint16_t rate = 0;
  float peak = -127;
  uint32_t samples = 0, lastSample = 0;
  // Homing on a repeater asks it to answer (remote::pingRepeater, a zero-hop trace) instead of waiting for it to
  // transmit: each answer is a sample of how we hear it, and it reports the SNR it heard us at. One ping at a time,
  // at most every 5 s and at most 2 % of the airtime; slower near the EU duty-cycle limit and paused over it.
  bool asking = false;       // the focus is a repeater: pings go out
  bool askPaused = false;    // over the airtime limit
  uint32_t asked = 0, answered = 0, askEvery = 0, askAt = 0;
  int8_t heardUs = -128;     // x4, its SNR of our last answered ping; -128 none yet
  bool trackNode(uint64_t id); // home on a contact, heard recently or not (Nodes menu "Track")
  void open();
  void close();
  void tick();
  bool track(unsigned index);
  void untrack();
  // The Wi-Fi portal/probe or the BLE service/probe takes the radio: stop using it now.
  // The Bluetooth stack the radar starts stays up for the rest of the boot (see Portal.cpp).
  void release();
  void releaseBle();
  void resetPeak() {
    peak = fast;
    dirty = true;
  }
  int trend() const; // +1 stronger, -1 weaker, 0 steady, stale or too few samples
  bool fresh() const; // a sample within 1.5 s (Wi-Fi, BLE) or 10 min (LoRa)
  unsigned historyCount() const { return samples < HistorySize ? samples : HistorySize; }
  int8_t sample(unsigned i) const;
  unsigned counted(RadarTarget::Kind kind) const;
  unsigned personal(uint32_t within) const; // phones, watches and headphones seen recently
  String json() const;
  // Web page (authenticated Wi-Fi portal): the screen's view - names as on the display, placement hashes
  // instead of addresses, homing and motion histories. USB json() stays without names.
  String webJson() const;
  static uint32_t placement(const RadarTarget& t) { return uint32_t(t.id ^ (t.id >> 29)) * 2654435761u; }
  // Target table and statistics (src/apps/RadarModel.cpp, also linked by the host preview).
  RadarTarget* upsert(RadarTarget::Kind kind, uint64_t id);
  void prune(uint32_t now);
  void sort(); // every 500 ms
  // Picking from the list: for HoldTime after the last press no row moves or leaves, new targets go to the end.
  static constexpr uint32_t HoldTime = 5000, LostAfter = 20000;
  void hold();
  void letGo() { holding = false; }
  bool held() const;
  static bool lost(const RadarTarget& t, uint32_t now) { return t.kind != RadarTarget::Lora && now - t.seen >= LostAfter; }
  void addSample(int rssi, uint32_t at);
  void reset();
  static RadarTarget::Device classify(uint16_t appearance, const uint8_t* maker, size_t makerSize, bool& guess);
  static bool printerName(const char* name);
  // The device a target is taken for: what it says itself is never replaced by a guess, a printer's name counts last.
  static void identify(RadarTarget& t, RadarTarget::Device device, bool guess);
  static bool carried(const RadarTarget& t) { return t.kind == RadarTarget::Ble && t.device >= RadarTarget::Phone && t.device <= RadarTarget::Personal; }
  // Wi-Fi CSI motion sensing between two boards (src/apps/RadarCsi.cpp): a beacon sends ESP-NOW frames
  // at 50 Hz, 6 Mbit/s OFDM, on channel 1; a sensor measures how the channel response of consecutive frames changes
  // (1 - correlation of subcarrier amplitudes averaged over 100 ms). It senses movement near the link, not positions,
  // and a person keeping still is hardly visible. Sweeps and BLE scanning pause meanwhile.
  enum CsiRole : uint8_t { CsiOff,
                           CsiBeacon,
                           CsiSensor };
  static constexpr unsigned MotionHistory = 120; // 0.5 s windows
  CsiRole csi = CsiOff;
  bool csiRunning = false, moving = false;
  uint16_t csiRate = 0;
  int8_t csiRssi = -127;
  float activity = 0, baseline = 0;
  uint32_t csiNowFrames = 0, csiAnyFrames = 0, csiActionFrames = 0, csiMgmtFrames = 0, csiSentOk = 0, csiSentFail = 0;
  uint8_t csiChannel = 0;
  uint32_t csiRestarts = 0;
  bool csiStale = false; // CSI arriving but not changing (driver state seen twice); restarted after 3 s // diagnostics: ESP-NOW frames, CSI callbacks from any sender
  uint32_t csiLast = 0, calibrateUntil = 0, movingAt = 0, motionSamples = 0;
  void setCsi(CsiRole role);
  void calibrate();
  // USB research stream (sensor): raw IQ of the 52 LLTF data subcarriers per beacon frame.
  bool csiStream = false;
  uint32_t csiStreamDropped = 0;
  uint16_t beaconHz = 50;
  bool streamLine(String& out);
  void setBeaconHz(uint16_t hz);
  float motionThreshold() const; // from the calibration, or a default before it
  bool beaconHeard() const; // a sensor received the beacon within 2 s
  float motion(unsigned i) const; // activity history, oldest first
  unsigned motionCount() const { return motionSamples < MotionHistory ? motionSamples : MotionHistory; }
  void addActivity(float value, uint32_t at);

 private:
  float motionLog[MotionHistory] = {}, calibrationSum = 0;
  uint32_t calibrationCount = 0, csiWindowAt = 0, csiRateAt = 0, csiPackets = 0, staleWindows = 0;
  void csiStart();
  void csiStop();
  void csiTick(uint32_t now);
  int8_t history[HistorySize] = {}, recent[5] = {};
  int8_t trendState = 0, candidate = 0;
  uint32_t candidateAt = 0, heldAt = 0;
  bool holding = false;
  bool scanning = false, sniffing = false, bleScanning = false;
  uint32_t lastSweep = 0, scanAt = 0, windowAt = 0, rateAt = 0, rateFrames = 0, loraSeen = 0, loraAt = 0;
  int32_t windowSum = 0;
  uint32_t windowCount = 0;
  void wifiStart();
  void sniff(bool on);
  void mergeScan(const uint8_t* mac, const char* ssid, uint8_t security, int32_t rssi, int32_t channel, uint32_t now);
  void refreshLora(uint32_t now);
  void askTick(uint32_t now);
  void bleTick(uint32_t now);
  void drainBle(uint32_t now);
};
extern Radar& radar;
