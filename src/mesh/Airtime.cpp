#include "mesh/Airtime.h"
#include "core/Config.h"
#include "mesh/MeshRadio.h"
namespace airtime {
namespace {
constexpr int Slots = 60;
uint32_t tx[Slots] = {}, rx[Slots] = {};
int slot = 0;
uint32_t slotAt = 0, txSeen = 0, rxSeen = 0, minutes = 0;
bool started = false;
uint32_t sum(const uint32_t* v) {
  uint32_t s = 0;
  for(int i = 0; i < Slots; i++) s += v[i];
  return s;
}
}
void tick() {
  uint32_t now = millis();
  if(!started) {
    started = true;
    slotAt = now;
    txSeen = meshRadio.txAirMs;
    rxSeen = meshRadio.rxAirMs;
  }
  tx[slot] += meshRadio.txAirMs - txSeen;
  rx[slot] += meshRadio.rxAirMs - rxSeen;
  txSeen = meshRadio.txAirMs;
  rxSeen = meshRadio.rxAirMs;
  while(now - slotAt >= 60000) { // a new minute: the oldest slot is reused
    slotAt += 60000;
    slot = (slot + 1) % Slots;
    tx[slot] = rx[slot] = 0;
    if(minutes < Slots) minutes++;
  }
}
uint32_t txMs() { return sum(tx); }
uint32_t rxMs() { return sum(rx); }
uint32_t windowMs() { return minutes >= Slots ? 3600000u : max<uint32_t>(60000, minutes * 60000 + (millis() - slotAt)); }
float txPercent() { return 100.0f * txMs() / windowMs(); }
float rxPercent() { return 100.0f * rxMs() / windowMs(); }
float limitPercent() {
  // The channel must fit inside one sub-band: its centre ± half the bandwidth.
  float half = config.bandwidth / 2000.0f, lo = config.frequency - half, hi = config.frequency + half;
  struct Band {
    float from, to, duty;
  };
  static const Band bands[] = {{863.0f, 865.0f, 0.1f}, {865.0f, 868.0f, 1.0f}, {868.0f, 868.6f, 1.0f}, {868.7f, 869.2f, 0.1f}, {869.4f, 869.65f, 10.0f}, {869.7f, 870.0f, 1.0f}};
  for(const Band& b : bands)
    if(lo >= b.from && hi <= b.to) return b.duty;
  return 0;
}
String text() {
  auto pc = [](float v) { return String(v, v < 1 ? 2 : 1); };
  float lim = limitPercent();
  String s = "TX " + pc(txPercent()) + "%";
  if(lim > 0) s += "/" + pc(lim) + "%";
  return s + " · RX " + pc(rxPercent()) + "%";
}
String json() {
  float lim = limitPercent();
  return "{\"window_s\":" + String(windowMs() / 1000) + ",\"tx_ms\":" + String(txMs()) + ",\"rx_ms\":" + String(rxMs()) + ",\"tx_percent\":" + String(txPercent(), 3) + ",\"rx_percent\":" + String(rxPercent(), 3) + ",\"limit_percent\":" + (lim > 0 ? String(lim, 1) : String("null")) + "}";
}
}
