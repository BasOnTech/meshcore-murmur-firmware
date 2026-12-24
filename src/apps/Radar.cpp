// NimBLE-Arduino 2's NimBLEStream hides Print::availableForWrite(). GCC reports it at Print.h, which comes in
// before NimBLE, so the warning is off for the whole file.
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#include "apps/Radar.h"
#include "net/WifiScan.h"
#include "apps/People.h"
#include "core/App.h"
#include "mesh/MeshRadio.h"
#include "net/WifiDiagnostics.h"
#include "net/BleDiagnostics.h"
#include "net/Internet.h"
#include "apps/Wardrive.h"
#include "mesh/Airtime.h"
#include "mesh/Remote.h"
#include "core/Wire.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <NimBLEDevice.h>
Radar& radar = *new Radar; // on the heap: its start values would otherwise take flash (.data)
namespace {
// Homing frames arrive on the Wi-Fi task; the loop drains them in 100 ms windows.
portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;
uint8_t bssid[6];
int32_t frameSum = 0;
uint32_t frameCount = 0;
void onFrame(void* buffer, wifi_promiscuous_pkt_type_t type) {
  if(type != WIFI_PKT_MGMT) return;
  auto* p = (const wifi_promiscuous_pkt_t*)buffer;
  // Beacons and probe responses only: the access point sends them at a fixed rate and power.
  if(p->rx_ctrl.sig_len < 24 || (p->payload[0] != 0x80 && p->payload[0] != 0x50) || memcmp(p->payload + 10, bssid, 6)) return;
  taskENTER_CRITICAL(&guard);
  frameSum += p->rx_ctrl.rssi;
  frameCount++;
  taskEXIT_CRITICAL(&guard);
}
void onScanDone(void*, esp_event_base_t, int32_t, void* data) {
  auto* e = (wifi_event_sta_scan_done_t*)data;
  radar.doneStatus = e->status;
  radar.doneNumber = e->number;
}
bool scanHandler = false;
esp_err_t startScan() { return wifiscan::start(true, 100, 110); }
uint64_t macId(const uint8_t* m) {
  uint64_t v = 0;
  for(int i = 0; i < 6; i++) v = v << 8 | m[i];
  return v;
}
// Bluetooth advertisements arrive on the NimBLE host task; the loop drains this ring.
struct Heard {
  uint64_t address;
  int8_t rssi;
  RadarTarget::Device device;
  bool guess;
  uint16_t vendor;
  char name[33];
};
Heard heard[32];
unsigned heardHead = 0, heardTail = 0, heardDropped = 0;
class Scanner : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* d) override {
    Heard h{};
    const uint8_t* a = d->getAddress().getVal();
    for(int i = 5; i >= 0; i--) h.address = h.address << 8 | a[i];
    h.rssi = constrain(d->getRSSI(), -127, 0);
    std::string maker = d->haveManufacturerData() ? d->getManufacturerData() : std::string();
    h.device = Radar::classify(d->haveAppearance() ? d->getAppearance() : 0, (const uint8_t*)maker.data(), maker.size(), h.guess);
    h.vendor = maker.size() >= 2 ? uint8_t(maker[0]) | uint8_t(maker[1]) << 8 : 0xffff;
    if(d->haveName()) {
      std::string n = d->getName();
      size_t len = min(n.size(), sizeof(h.name) - 1);
      memcpy(h.name, n.data(), len);
      if(!wire::validUtf8((const uint8_t*)h.name, len))
        for(size_t k = 0; k < len; k++)
          if(uint8_t(h.name[k]) >= 0x80) h.name[k] = '?';
    }
    taskENTER_CRITICAL(&guard);
    unsigned next = (heardHead + 1) % 32;
    if(next != heardTail) {
      heard[heardHead] = h;
      heardHead = next;
    } else heardDropped++;
    taskEXIT_CRITICAL(&guard);
  }
} scanner;
}
void Radar::open() {
  if(active) return;
  active = true;
  count = 0;
  sweeps = 0;
  tracking = false;
  reset();
  wifi = WifiOff;
  ble = BleOff;
  lastSweep = 0;
  loraAt = 0;
  dirty = true;
  tick();
}
void Radar::close() {
  if(!active) return;
  untrack();
  setCsi(CsiOff);
  bool ours = wifi == WifiReady;
  release();
  // The Bluetooth stack is never deinitialised: a deinit right after a scan stop ran a stale host
  // event (M9 panic, PC 0 in nimble_port_run), and any deinit + init froze Wi-Fi CSI until reboot.
  releaseBle();
  if(ours && !portalActive() && !wifiProbeActive()) WiFi.mode(WIFI_OFF);
  wifi = WifiOff;
  ble = BleOff;
  active = false;
  count = 0;
}
void Radar::release() {
  csiStop();
  sniff(false);
  scanning = false;
  wifiscan::stop();
  if(wifi == WifiReady) wifi = WifiOff;
}
// Stops our scan and restores the scan defaults the BLE probe relies on.
void Radar::releaseBle() {
  // The stack stays up (see bleToggle in Portal.cpp): a deinit and a later init froze Wi-Fi CSI data.
  if(NimBLEDevice::isInitialized()) {
    NimBLEScan* s = NimBLEDevice::getScan();
    if(bleScanning) s->stop();
    s->setScanCallbacks(nullptr);
    s->setMaxResults(0xff);
    s->setDuplicateFilter(true);
    s->clearResults();
  }
  bleScanning = false;
  taskENTER_CRITICAL(&guard);
  heardHead = heardTail = 0;
  taskEXIT_CRITICAL(&guard);
  if(ble == BleReady) ble = BleOff;
}
// The radar never shares Wi-Fi with the access point or the USB Wi-Fi probe.
void Radar::wifiStart() {
  people::releaseWifi();
  internet.yieldRadio(); // scans, homing and CSI need the radio off any access point
  if(!WiFi.mode(WIFI_STA)) {
    wifi = WifiFailed;
    return;
  }
  WiFi.setSleep(true); // required for Wi-Fi/BLE coexistence on ESP32-S3; see AGENTS.md
  if(!scanHandler) scanHandler = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, onScanDone, nullptr) == ESP_OK;
  wifi = WifiReady;
  lastSweep = 0;
}
void Radar::sniff(bool on) {
  if(on == sniffing) return;
  if(!on) {
    esp_wifi_set_promiscuous(false);
    sniffing = false;
    return;
  }
  for(int i = 5; i >= 0; i--) bssid[i] = focus.id >> (8 * (5 - i));
  taskENTER_CRITICAL(&guard);
  frameSum = 0;
  frameCount = 0;
  taskEXIT_CRITICAL(&guard);
  wifi_promiscuous_filter_t filter{WIFI_PROMIS_FILTER_MASK_MGMT};
  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(onFrame);
  if(esp_wifi_set_promiscuous(true) != ESP_OK || esp_wifi_set_channel(focus.channel, WIFI_SECOND_CHAN_NONE) != ESP_OK) {
    esp_wifi_set_promiscuous(false);
    wifi = WifiFailed;
    return;
  }
  sniffing = true;
}
// One network of a scan.
void Radar::mergeScan(const uint8_t* mac, const char* ssid, uint8_t security, int32_t rssi, int32_t channel, uint32_t now) {
  RadarTarget* t = upsert(RadarTarget::Wifi, macId(mac));
  if(!t) return;
  // SSIDs are raw bytes: keep valid UTF-8, replace anything else by '?'.
  strlcpy(t->name, ssid, sizeof(t->name));
  size_t len = strlen(t->name);
  if(!wire::validUtf8((const uint8_t*)t->name, len))
    for(size_t k = 0; k < len; k++)
      if(uint8_t(t->name[k]) >= 0x80) t->name[k] = '?';
  t->channel = channel;
  t->open = security == WIFI_AUTH_OPEN;
  identify(*t, RadarTarget::Unknown, false);
  t->rssi = constrain(rssi, -127, 0);
  t->seen = now;
  wardrive::wifi(mac, t->name, channel, security, rssi);
}
// LoRa strength means the node itself only for packets heard directly (zero hops). Nodes stay where they are in the
// table, which keeps their average and the order of the list.
void Radar::refreshLora(uint32_t now) {
  auto direct = [now](const Peer& p) { return p.heard && !p.hops && now - p.seen <= 1800000; };
  if(!held()) {
    unsigned n = 0;
    for(unsigned i = 0; i < count; i++) {
      const Peer* p = targets[i].kind == RadarTarget::Lora ? meshRadio.findContact(targets[i].id) : nullptr;
      if(targets[i].kind != RadarTarget::Lora || (p && direct(*p))) targets[n++] = targets[i];
    }
    count = n;
  }
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    const Peer& p = meshRadio.peers[i];
    if(!direct(p)) continue;
    RadarTarget* t = upsert(RadarTarget::Lora, p.id);
    if(!t) break;
    strlcpy(t->name, p.name, sizeof(t->name));
    t->rssi = constrain(int(p.rssi), -127, 0);
    t->seen = p.seen;
    t->node = p.type;
  }
}
void Radar::drainBle(uint32_t now) {
  taskENTER_CRITICAL(&guard);
  unsigned lost = heardDropped;
  heardDropped = 0;
  taskEXIT_CRITICAL(&guard);
  people::noteDropped(false, lost);
  bool homing = tracking && focus.kind == RadarTarget::Ble;
  for(unsigned k = 0; k < 32; k++) {
    Heard h;
    taskENTER_CRITICAL(&guard);
    bool any = heardTail != heardHead;
    if(any) {
      h = heard[heardTail];
      heardTail = (heardTail + 1) % 32;
    }
    taskEXIT_CRITICAL(&guard);
    if(!any) break;
    people::hear(false, h.address, h.rssi, (h.device == RadarTarget::Phone || h.device == RadarTarget::Watch || h.device == RadarTarget::Personal));
    if(!active) continue;
    wardrive::ble(h.address, h.name, h.rssi);
    if(homing && h.address == focus.id) {
      windowSum += h.rssi;
      windowCount++;
      rateFrames++;
    }
    RadarTarget* t = upsert(RadarTarget::Ble, h.address);
    if(!t) continue;
    if(h.name[0]) strlcpy(t->name, h.name, sizeof(t->name));
    identify(*t, h.device, h.guess);
    if(h.vendor != 0xffff) t->vendor = h.vendor;
    if(!(homing && h.address == focus.id)) {
      t->rssi = h.rssi;
      t->seen = now;
    }
  }
}
// Bluetooth: our own scan on the Murmur BLE service stack, or on a stack the radar starts itself.
void Radar::bleTick(uint32_t now) {
  if(bleProbeActive()) {
    if(ble == BleReady) releaseBle();
    if(ble != BleBusy) dirty = true;
    ble = BleBusy;
    return;
  }
  if(ble == BleFailed) return;
  bool wanted = csi == CsiOff && (!tracking || focus.kind != RadarTarget::Wifi); // CSI and homing on Wi-Fi get all the 2.4 GHz airtime
  if(!wanted) {
    if(bleScanning && NimBLEDevice::isInitialized()) NimBLEDevice::getScan()->stop();
    bleScanning = false;
    return;
  }
  if(!NimBLEDevice::isInitialized()) {
    bleDropForeignBonds();
    NimBLEDevice::init("");
    bleScanning = false;
  } // stays up for the rest of the boot
  ble = BleReady;
  NimBLEScan* s = NimBLEDevice::getScan();
  if(!bleScanning || !s->isScanning()) {
    s->setScanCallbacks(&scanner, true);
    s->setMaxResults(0);
    s->setDuplicateFilter(false);
    s->setActiveScan(active);
    s->setInterval(100);
    s->setWindow(active ? 90 : 30);
    bleScanning = s->start(0, false);
    if(!bleScanning) {
      ble = BleFailed;
      dirty = true;
    }
  }
  drainBle(now);
}
bool Radar::track(unsigned index) {
  if(index >= count) return false;
  untrack();
  focus = targets[index];
  reset();
  tracking = true;
  if(focus.kind == RadarTarget::Lora) {
    const Peer* p = meshRadio.findContact(focus.id);
    loraSeen = p ? p->seen : 0;
  }
  asking = focus.kind == RadarTarget::Lora && remote::pingable(focus.id);
  askPaused = false;
  addSample(focus.rssi, focus.seen); // the sweep reading, with its real age
  windowSum = 0;
  windowCount = 0;
  windowAt = rateAt = millis();
  rateFrames = 0;
  return true;
}
// A contact the sweep does not list (not heard directly for 30 min) starts without a sample: a repeater is asked.
bool Radar::trackNode(uint64_t id) {
  for(unsigned i = 0; i < count; i++)
    if(targets[i].kind == RadarTarget::Lora && targets[i].id == id) return track(i);
  const Peer* p = meshRadio.findContact(id);
  if(!p) return false;
  untrack();
  focus = RadarTarget();
  focus.kind = RadarTarget::Lora;
  focus.id = id;
  strlcpy(focus.name, p->name, sizeof(focus.name));
  reset();
  tracking = true;
  loraSeen = p->seen;
  asking = remote::pingable(id);
  askPaused = false;
  dirty = true;
  return true;
}
void Radar::untrack() {
  if(!tracking) return;
  sniff(false);
  asking = false;
  tracking = false;
  reset();
  lastSweep = 0;
  dirty = true;
}
void Radar::tick() {
  if(!active) {
    if(people::settings.ble) bleTick(millis());
    else if(bleScanning) releaseBle();
    return;
  }
  uint32_t now = millis();
  WifiState want = portalActive() ? WifiPortal : wifiProbeActive() ? WifiBusy
                                                                   : WifiReady;
  if(want != WifiReady) {
    if(wifi == WifiReady) release();
    if(wifi != want) dirty = true;
    wifi = want;
  } else if(wifi != WifiReady && wifi != WifiFailed) wifiStart();
  bool homingWifi = tracking && focus.kind == RadarTarget::Wifi, sweep = !tracking || focus.kind == RadarTarget::Lora;
  // CSI keeps the radio on one channel: finish no sweep, just stop it.
  if(csi != CsiOff) {
    if(scanning) {
      wifiscan::stop();
      scanning = false;
    }
    csiTick(now);
  } else if(wifi == WifiReady) {
    if(scanning) {
      if(wifiscan::done()) {
        constexpr uint16_t MaxRecords = 40;
        auto* records = (wifi_ap_record_t*)malloc(MaxRecords * sizeof(wifi_ap_record_t));
        int n = records ? wifiscan::take(records, MaxRecords) : 0;
        if(!records) wifiscan::stop();
        scanResult = n;
        scanMs = now - scanAt;
        for(int i = 0; i < n; i++) {
          char ssid[sizeof(records[i].ssid) + 1] = {};
          memcpy(ssid, records[i].ssid, sizeof(records[i].ssid));
          mergeScan(records[i].bssid, ssid, records[i].authmode, records[i].rssi, records[i].primary, now);
        }
        free(records);
        scanning = false;
        lastSweep = now;
        sweeps++;
        dirty = true;
      } else if(now - scanAt > 8000) { // a sweep took 4.8 s on the M9 with ESP-IDF 6 (the BLE scan shares the radio)
        wifiscan::stop();
        scanning = false;
        scanResult = WIFI_SCAN_FAILED;
        lastSweep = now;
      }
    }
    // Homing listens on the target's channel; a sweep would hop away from it.
    else if(homingWifi) {
      if(!sniffing) sniff(true);
      if(sniffing) {
        taskENTER_CRITICAL(&guard);
        windowSum += frameSum;
        windowCount += frameCount;
        rateFrames += frameCount;
        frameSum = 0;
        frameCount = 0;
        taskEXIT_CRITICAL(&guard);
      }
    } else if(sweep && now - lastSweep >= 500) {
      scanAt = now;
      scanStart = startScan();
      if(scanStart == ESP_OK) scanning = true;
      else lastSweep = now;
    }
  }
  bleTick(now);
  // Wi-Fi and BLE homing: one sample per 100 ms window that received anything.
  if(tracking && focus.kind != RadarTarget::Lora) {
    if(now - windowAt >= 100) {
      windowAt = now;
      if(windowCount) addSample(windowSum / int32_t(windowCount), now);
      windowSum = 0;
      windowCount = 0;
    }
    if(now - rateAt >= 1000) {
      rate = rateFrames * 1000 / (now - rateAt);
      rateFrames = 0;
      rateAt = now;
      dirty = true;
    }
  }
  if(tracking && focus.kind == RadarTarget::Lora) {
    for(unsigned i = 0; i < meshRadio.peerCount; i++) {
      const Peer& p = meshRadio.peers[i];
      if(p.id != focus.id || p.seen == loraSeen) continue;
      loraSeen = p.seen;
      if(p.heard && !p.hops) {
        addSample(int(p.rssi), p.seen);
        rate++;
      }
    }
    if(asking) askTick(now);
  }
  if(now - loraAt >= 500) {
    loraAt = now;
    refreshLora(now);
    prune(now);
    sort();
  }
}
// One ping at a time: the answer is a sample, a missed one only counts. The pace is the slower of 5 s and 2 % of the
// airtime (50 times the ping's time on air), 30 s once our transmissions reach 80 % of the EU duty-cycle limit,
// none over it.
void Radar::askTick(uint32_t now) {
  remote::Ping& p = remote::ping;
  if(p.id == focus.id && p.state == remote::Done) {
    p.state = remote::Idle;
    answered++;
    heardUs = p.heardUs;
    addSample(p.rssi, p.answeredAt);
    rate++;
  } else if(p.id == focus.id && p.state == remote::Silent) {
    p.state = remote::Idle;
    dirty = true;
  }
  if(p.state == remote::Waiting) return;
  float limit = airtime::limitPercent(), used = airtime::txPercent();
  bool paused = limit > 0 && used >= limit;
  if(paused != askPaused) dirty = true;
  askPaused = paused;
  if(paused) return;
  askEvery = max<uint32_t>(5000, p.air * 50);
  if(limit > 0 && used >= limit * .8f) askEvery = max<uint32_t>(askEvery, 30000);
  if(askAt && now - askAt < askEvery) return;
  askAt = now; // a ping that could not go out is tried again after the same pause
  if(remote::pingRepeater(focus.id)) {
    asked++;
    dirty = true;
  }
}
