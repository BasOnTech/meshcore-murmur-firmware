#include "mesh/PacketLog.h"
#include "mesh/MeshRadio.h"
#include <ArduinoJson.h>
#include <time.h>
#if !defined(MM_UI_PREVIEW)
#include <Packet.h>
#include <Utils.h>
#include <helpers/AdvertDataHelpers.h>
#endif
namespace packetlog {
namespace {
Entry ring[Max];
unsigned head = 0, n = 0;
uint32_t added = 0;
#if !defined(MM_UI_PREVIEW)
// A contact whose key starts with these bytes; "" when none or more than one match.
String contactByHash(const uint8_t* h, uint8_t size) {
  const Peer* found = nullptr;
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(!memcmp(meshRadio.peers[i].publicKey, h, size)) {
      if(found) return "";
      found = &meshRadio.peers[i];
    }
  return found ? String(found->name) : String();
}
#endif
String hex(const uint8_t* b, uint8_t size) {
  String s;
  for(uint8_t i = 0; i < size; i++) {
    char c[3];
    snprintf(c, sizeof c, "%02X", b[i]);
    s += c;
  }
  return s;
}
#if !defined(MM_UI_PREVIEW)
// Who a packet is about: an advert's name, a channel's name or hash, a sender contact by its hash.
void describe(const mesh::Packet* p, Entry& e) {
  String who;
  const uint8_t* pl = p->payload;
  unsigned len = p->payload_len;
  switch(p->getPayloadType()) {
  case PAYLOAD_TYPE_ADVERT:
    if(len > PUB_KEY_SIZE + 4 + SIGNATURE_SIZE) {
      AdvertDataParser a(pl + PUB_KEY_SIZE + 4 + SIGNATURE_SIZE, len - PUB_KEY_SIZE - 4 - SIGNATURE_SIZE);
      who = a.isValid() && a.hasName() ? String(a.getName()) : hex(pl, 2);
    }
    break;
  case PAYLOAD_TYPE_GRP_TXT:
  case PAYLOAD_TYPE_GRP_DATA:
    if(len >= 1) {
      for(unsigned i = 0; i < meshRadio.channelCount; i++) {
        uint8_t h[32];
        mesh::Utils::sha256(h, 32, meshRadio.channelList[i].secret, 16);
        if(h[0] == pl[0]) {
          who = "#" + String(meshRadio.channelList[i].name);
          break;
        }
      }
      if(!who.length()) who = "ch " + hex(pl, 1);
    }
    break;
  case PAYLOAD_TYPE_TXT_MSG:
  case PAYLOAD_TYPE_REQ:
  case PAYLOAD_TYPE_RESPONSE:
  case PAYLOAD_TYPE_PATH:
    if(len >= 2) { // the destination's and the sender's first key byte
      const uint8_t* self = meshRadio.nodeKey();
      e.toUs = self && pl[0] == self[0];
      String from = contactByHash(pl + 1, 1);
      who = from.length() ? from : hex(pl + 1, 1);
    }
    break;
  case PAYLOAD_TYPE_ANON_REQ:
    if(len >= 1 + PUB_KEY_SIZE) {
      const uint8_t* self = meshRadio.nodeKey();
      e.toUs = self && pl[0] == self[0];
      String from = contactByHash(pl + 1, PUB_KEY_SIZE);
      who = from.length() ? from : hex(pl + 1, 2);
    }
    break;
  default: break;
  }
  strlcpy(e.who, who.c_str(), sizeof e.who);
}
#endif
}
#if !defined(MM_UI_PREVIEW)
void add(const mesh::Packet* p, int len, bool tx, float snr, float rssi) {
  if(!p) return;
  Entry& e = ring[head];
  e = Entry{};
  e.at = millis();
  time_t now = time(nullptr);
  e.epoch = now >= 1735689600 ? uint32_t(now) : 0;
  e.type = p->getPayloadType();
  e.route = p->getRouteType();
  e.hops = p->getPathHashCount();
  e.hashSize = p->getPathHashSize();
  e.len = uint8_t(min(len, 255));
  e.tx = tx;
  if(!tx) {
    e.snr4 = int8_t(constrain(lroundf(snr * 4), -128, 127));
    e.rssi = int16_t(rssi);
  }
  memcpy(e.path, p->path, min<unsigned>(sizeof e.path, p->getPathByteLen()));
  describe(p, e);
  head = (head + 1) % Max;
  if(n < Max) n++;
  added++;
}
#else
void add(const mesh::Packet*, int, bool, float, float) {}
void demo() {
  struct D {
    uint8_t type, route, hops;
    bool tx;
    float snr;
    int rssi, len;
    const char* who;
  };
  static const D d[] = {{Advert, Flood, 3, false, 6.5f, -98, 140, "NL-UTR-Rptr"}, {Chan, Flood, 2, false, 9.8f, -91, 62, "#Public"}, {Ack, Direct, 0, false, 11.0f, -84, 14, ""},
                        {Msg, Direct, 1, true, 0, 0, 48, "Anna"}, {Chan, TransportFlood, 4, false, -3.5f, -112, 88, "#nl-chat"}, {Path, Direct, 2, false, 7.2f, -95, 30, "Anna"},
                        {Msg, Flood, 2, false, 5.0f, -101, 54, "Bob T-Deck"}, {Ack, Flood, 1, true, 0, 0, 14, ""}, {Advert, Flood, 0, false, 12.2f, -71, 128, "M9 Osi"},
                        {Chan, Flood, 5, true, 0, 0, 62, "#Public"}, {Trace, Direct, 3, false, 4.5f, -104, 20, ""}, {Ctrl, Flood, 0, false, 8.0f, -88, 12, ""},
                        {Advert, Flood, 6, false, -6.8f, -116, 140, "Fietsenstalling"}, {Req, Direct, 1, false, 6.0f, -97, 40, "Room NL"}};
  uint32_t t = millis() - 600000;
  for(const D& x : d) {
    Entry& e = ring[head];
    e = Entry{};
    e.at = t += 37000;
    e.type = x.type, e.route = x.route, e.hops = x.hops, e.tx = x.tx, e.len = x.len;
    e.snr4 = int8_t(x.snr * 4), e.rssi = x.rssi, e.hashSize = 2;
    for(unsigned i = 0; i < sizeof e.path; i++) e.path[i] = uint8_t(0x3A + 37 * i + x.hops);
    e.toUs = x.type == Msg && !x.tx;
    strlcpy(e.who, x.who, sizeof e.who);
    head = (head + 1) % Max;
    n++;
    added++;
  }
}
#endif
unsigned count() { return n; }
const Entry& at(unsigned i) { return ring[(head + Max - 1 - min(i, Max - 1)) % Max]; }
uint32_t total() { return added; }
const char* typeName(uint8_t type) {
  static const char* const names[16] = {"REQ", "RESP", "MSG", "ACK", "ADVERT", "CHAN", "CHDATA", "ANON", "PATH", "TRACE", "MULTI", "CTRL", "T12", "T13", "T14", "RAW"};
  return names[type & 15];
}
String json(unsigned max) {
  String r = "{\"total\":" + String(added) + ",\"now\":" + String(millis()) + ",\"packets\":[";
  for(unsigned i = 0; i < n && i < max; i++) {
    const Entry& e = at(i);
    StaticJsonDocument<384> d;
    d["age_ms"] = millis() - e.at;
    if(e.epoch) d["unix"] = e.epoch;
    d["dir"] = e.tx ? "tx" : "rx";
    d["type"] = typeName(e.type);
    d["route"] = flood(e) ? "flood" : "direct";
    if(scoped(e)) d["scoped"] = true;
    d["hops"] = e.hops;
    d["hash_size"] = e.hashSize; // bytes per hop in "path"
    d["path"] = hex(e.path, min<unsigned>(sizeof e.path, e.hops * e.hashSize));
    d["len"] = e.len;
    if(!e.tx) {
      d["snr"] = e.snr4 / 4.0f;
      d["rssi"] = e.rssi;
    }
    if(e.toUs) d["to_us"] = true;
    if(e.who[0]) d["who"] = e.who;
    String one;
    serializeJson(d, one);
    if(i) r += ',';
    r += one;
  }
  return r + "]}";
}
}
