#include "mesh/Blocklist.h"
#include "core/JsonText.h"
#include "mesh/Aliases.h"
#include "mesh/ChatSound.h"
#include "mesh/PacketLog.h"
#include "mesh/Position.h"
#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include "ui/Notifications.h"
#include "mesh/ChannelPolicy.h"
#include "core/Config.h"
#include "hw/Hardware.h"
#include <helpers/BaseChatMesh.h>
#include <helpers/StaticPoolPacketManager.h>
#include <helpers/SimpleMeshTables.h>
#include <helpers/TransportKeyStore.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <new>
#include <bootloader_random.h>
#include <time.h>
#include <SHA256.h>
#include "games/chess/ChessNet.h"
#include "games/duel/Duel.h"
#include "games/chess/ChessTour.h"
#include "games/chess/ChessSync.h"
#include "games/dice/Dice.h"
#include "mesh/MeshServer.h"
#include "core/Power.h"
#include "mesh/Companion.h"
#include "mesh/Remote.h"
#include "mesh/Regions.h"
#include "apps/Wardrive.h"
#include <CayenneLPP.h>
#include <helpers/SensorManager.h>
MeshRadio meshRadio;
// Companion app events (src/mesh/Companion.inc): frames for a connected MeshCore app.
namespace appLink {
void contactMessage(const ContactInfo& from, const mesh::Packet* packet, uint32_t stamp, const char* text);
void channelMessage(int index, const mesh::Packet* packet, uint32_t stamp, const char* text);
void advert(const ContactInfo& c, bool added);
void keyEvent(uint8_t code, const uint8_t* key); // path updated, contact deleted
void cliMessage(const ContactInfo& from, const mesh::Packet* packet, uint32_t stamp, const char* text);
void roomPost(const ContactInfo& room, const mesh::Packet* packet, uint32_t stamp, const uint8_t* author, const char* text);
void response(const ContactInfo& c, const uint8_t* data, uint8_t len); // a server's answer to a login or request
void traced(const mesh::Packet* packet, uint32_t tag, uint32_t auth, uint8_t flags, const uint8_t* snrs, const uint8_t* hashes, uint8_t pathLen);
void heard(float snr, float rssi, const uint8_t* raw, int len); // every received packet, as it came
}
// The screen's and web page's sessions with repeaters and rooms (src/mesh/Remote.inc): true when the answer was theirs.
namespace remote {
bool onResponse(const ContactInfo& c, const uint8_t* data, uint8_t len);
void onCli(const ContactInfo& c, const char* text);
bool onTrace(const mesh::Packet* packet, uint32_t tag, uint8_t flags, const uint8_t* snrs, const uint8_t* hashes, uint8_t pathLen);
}
// Region search (src/mesh/RegionSearch.inc): true when the packet answered it.
namespace regions {
bool onControl(const mesh::Packet* packet);
bool onResponse(const ContactInfo& c, const uint8_t* data, uint8_t len);
int peers(const uint8_t* hash, uint8_t* out, int max); // repeaters asked that are not contacts
const uint8_t* peerKey(uint8_t i);
bool onAnswer(const uint8_t* key, const uint8_t* data, uint8_t len);
}
namespace appLink {
bool discovered(const ContactInfo& c, const uint8_t* inPath, uint8_t inLen, const uint8_t* outPath, uint8_t outLen, uint8_t extraType, const uint8_t* extra, uint8_t extraLen); // true: an app's path discovery
uint32_t confirm(uint32_t ack, uint64_t& destination); // the message ID of an app's send; 0: not one
int scope(uint8_t key[16]); // the app's region for our floods: 0 - not set, 1 - none, 2 - key
void control(const mesh::Packet* packet); // a zero-hop control packet (node discovery answers) for the app
}
#if defined(MM_RADIO_SX1262)
constexpr uint32_t irqTxDone = RADIOLIB_SX126X_IRQ_TX_DONE, irqPreamble = RADIOLIB_SX126X_IRQ_PREAMBLE_DETECTED, irqRxDone = RADIOLIB_SX126X_IRQ_RX_DONE;
constexpr uint32_t irqHeader = RADIOLIB_SX126X_IRQ_HEADER_VALID, irqRxStarted = irqPreamble | irqHeader | RADIOLIB_SX126X_IRQ_SYNC_WORD_VALID;
#else
constexpr uint32_t irqTxDone = RADIOLIB_LR11X0_IRQ_TX_DONE, irqPreamble = RADIOLIB_LR11X0_IRQ_PREAMBLE_DETECTED, irqRxDone = RADIOLIB_LR11X0_IRQ_RX_DONE;
constexpr uint32_t irqHeader = RADIOLIB_LR11X0_IRQ_SYNC_WORD_HEADER_VALID, irqRxStarted = irqPreamble | irqHeader;
#endif
static volatile bool radioIrq = false;
static void IRAM_ATTR onRadioIrq() {
  radioIrq = true;
  powerRadioIrq();
}
void radioIrqPending() { radioIrq = true; }
static uint64_t aliasOf(const uint8_t* key) {
  uint64_t n = 0;
  for(unsigned i = 0; i < 8; i++) n = (n << 8) | key[i];
  return n;
}
static void copyUtf8(char* dest, const char* src, size_t cap) {
  size_t n = strnlen(src, cap);
  if(n >= cap) {
    n = cap - 1;
    while(n && (uint8_t(src[n]) & 0xc0) == 0x80) n--;
  }
  memcpy(dest, src, n);
  dest[n] = 0;
}
class MeshCoreRadioAdapter : public mesh::Radio {
  MeshRadio& owner;

 public:
  explicit MeshCoreRadioAdapter(MeshRadio& o) : owner(o) {}
  int recvRaw(uint8_t* bytes, int cap) override {
    if(owner.transmitting || !radioIrq) return 0;
    radioIrq = false;
    int result = 0;
    size_t n = owner.radio.getPacketLength();
    const uint32_t irq = owner.radio.getIrqFlags(); // readData() clears the flags
#if !defined(MM_RADIO_SX1262)
    const bool headerError = irq & RADIOLIB_LR11X0_IRQ_HEADER_ERR;
#endif
    if((irq & irqRxDone) && n >= 2 && n <= size_t(cap)) {
      int rc = owner.radio.readData(bytes, n);
      bool hasCrc = true;
      // A header that says "no CRC" makes the radio check nothing and report a good packet: a corrupted payload
      // would be relayed as a new packet nobody can decrypt (upstream MeshCore #3739).
      if(!rc && owner.radio.getLoRaRxHeaderInfo(nullptr, &hasCrc) == RADIOLIB_ERR_NONE && !hasCrc) rc = RADIOLIB_ERR_LORA_HEADER_DAMAGED;
      if(!rc) {
        owner.lastRssi = owner.radio.getRSSI();
        owner.lastSnr = owner.radio.getSNR();
        owner.lastRxAt = millis();
        owner.rxCount++;
        owner.rxAirMs += owner.radio.getTimeOnAir(n) / 1000;
        result = n;
      } else owner.rejected++;
    } else owner.rejected++;
#if !defined(MM_RADIO_SX1262)
    // LR1110: after a damaged header the next packets may come shifted in its buffer unless it goes through standby
    // (upstream MeshCore, CustomLR1110); startReceive() alone does not put it there.
    if(headerError) owner.radio.standby();
#endif
    owner.radioError = owner.startReceiving();
    owner.dirty = true;
    return result;
  }
  uint32_t getEstAirtimeFor(int len) override { return max(uint32_t(1), uint32_t(owner.radio.getTimeOnAir(len) / 1000)); }
  float packetScore(float snr, int) override { return constrain((snr + 20.0f) / 30.0f, 0.0f, 1.0f); }
  bool startSendRaw(const uint8_t* bytes, int len) override {
    // Every packet goes out here, relays and both server roles included: nothing is sent while the radio area
    // is not chosen or the channel lies outside it (Config::canTransmit, mesh/RadioArea.h).
    if(!config.canTransmit()) return false;
    radioIrq = false;
    owner.radioError = owner.radio.startTransmit(bytes, len);
    owner.transmitting = owner.radioError == 0;
    if(owner.transmitting) {
      owner.txAirMs += owner.radio.getTimeOnAir(len) / 1000;
      memcpy(owner.lastFrame, bytes, len);
      owner.lastFrameSize = len;
    } else owner.startReceiving();
    return owner.transmitting;
  }
  bool isSendComplete() override { return owner.transmitting && radioIrq && (owner.radio.getIrqFlags() & irqTxDone); }
  void onSendFinished() override {
    owner.radioError = owner.radio.finishTransmit();
    owner.transmitting = false;
    radioIrq = false;
    owner.startReceiving();
  }
  bool isInRecvMode() const override { return owner.ready && !owner.transmitting; }
  bool isReceiving() override { return owner.receiving(); }
  void resetAGC() override { owner.recalibrate(); } // the server's agc.reset.interval
  float getLastRSSI() const override { return owner.lastRssi; }
  float getLastSNR() const override { return owner.lastSnr; }
};
class CoreMillis : public mesh::MillisecondClock {
 public:
  unsigned long getMillis() override { return millis(); }
};
class CoreRandom : public mesh::RNG {
 public:
  void random(uint8_t* bytes, size_t n) override { esp_fill_random(bytes, n); }
};
class CoreRtc : public mesh::RTCClock {
  uint32_t floor = 1735689600U, baseMillis = 0;

 public:
  uint32_t getCurrentTime() override { return max(uint32_t(max(time_t(0), time(nullptr))), uint32_t(floor + (millis() - baseMillis) / 1000)); }
  void setCurrentTime(uint32_t value) override {
    floor = max(floor, value);
    baseMillis = millis();
  }
};
static CoreMillis coreMillis;
static CoreRandom coreRandom;
static CoreRtc coreRtc;
// Copies of a flood packet heard again are dropped here; those of a message in the history count as its repeats.
class CoreTables : public SimpleMeshTables {
 public:
  bool wasSeen(const mesh::Packet* p) override {
    bool seen = SimpleMeshTables::wasSeen(p);
    if(seen && p->isRouteFlood()) {
      uint8_t hash[MAX_HASH_SIZE];
      p->calculatePacketHash(hash);
      uint32_t id;
      memcpy(&id, hash, 4);
      meshRadio.echo(id, p->path_len, p->path);
    }
    return seen;
  }
};
static StaticPoolPacketManager corePool(24);
static CoreTables coreTables;
// A path in MeshCore form (path_len: hash size and count) kept with a message, its first 24 bytes.
static void keepPath(ChatMessage& m, uint8_t len, const uint8_t* path) {
  if(!path || !mesh::Packet::isValidPathLen(len)) return;
  m.pathLen = len;
  memset(m.path, 0, sizeof(m.path));
  memcpy(m.path, path, min(size_t(((len >> 6) + 1) * (len & 63)), sizeof(m.path)));
}
static MeshCoreRadioAdapter coreRadio(meshRadio);
// One identity for every role. A stored key must match its private half; a new one avoids the reserved hashes.
static bool loadIdentity(Preferences& p, mesh::LocalIdentity& self, bool& created) {
  uint8_t identity[96] = {};
  created = false;
  bool valid;
  if(p.getBytesLength("identity") == 96) {
    p.getBytes("identity", identity, 96);
    self.readFrom(identity, 96);
    mesh::LocalIdentity derived;
    derived.readFrom(identity, 64);
    valid = derived.matches(self) && mesh::LocalIdentity::validatePrivateKey(identity);
  } else {
    bootloader_random_enable();
    do { self = mesh::LocalIdentity(&coreRandom); } while(self.pub_key[0] == 0 || self.pub_key[0] == 255);
    bootloader_random_disable();
    self.writeTo(identity, 96);
    valid = created = p.putBytes("identity", identity, 96) == 96;
  }
  memset(identity, 0, sizeof(identity));
  return valid;
}
// Keep advert timestamps monotonic across resets even without an RTC.
static void restoreClockFloor(Preferences& p) {
  uint32_t last = max(p.getUInt("last_advert", 0), p.getUInt("last_tx", 0));
  if(last < 2147483647U) coreRtc.setCurrentTime(last + 1);
}
// Small files replaced whole: written to a temporary file first, then renamed over the old one; a reset
// between the two leaves the temporary file, which is read when the file itself is gone or damaged.
static const char* const ContactsFile = "/meshmesh/contacts.bin";
static const char* const ContactsTemp = "/meshmesh/contacts.tmp";
bool readStored(const char* path, const char* temp, void* out, size_t size) {
  if(!hardware.fsOk) return false;
  for(const char* name : {path, temp}) {
    if(!LittleFS.exists(name)) continue;
    File f = LittleFS.open(name, FILE_READ);
    if(!f) continue;
    bool ok = f.size() == size && f.read((uint8_t*)out, size) == size;
    f.close();
    if(ok) return true;
  }
  return false;
}
bool writeStored(const char* path, const char* temp, const void* data, size_t size) {
  if(!hardware.fsOk) return false;
  LittleFS.mkdir("/meshmesh");
  if(LittleFS.exists(temp)) LittleFS.remove(temp);
  File f = LittleFS.open(temp, FILE_WRITE);
  if(!f) return false;
  bool ok = f.write((const uint8_t*)data, size) == size;
  f.close();
  if(!ok) {
    LittleFS.remove(temp);
    return false;
  }
  return LittleFS.rename(temp, path);
}
size_t storedSize(const char* path) {
  if(!hardware.fsOk || !LittleFS.exists(path)) return 0;
  File f = LittleFS.open(path, FILE_READ);
  size_t size = f ? f.size() : 0;
  f.close();
  return size;
}
// ContactInfo.flags: bit 0 protects a contact from being overwritten when the table is full (MeshCore's favourite bit:
// set here for the favourites and the contacts keep() names), bits 1-3 the telemetry permissions, bit 7 the owner's
// favourite (ours; the MeshCore app sees it as bit 0, Companion.inc).
constexpr uint8_t ContactKeep = 0x01, ContactFavourite = 0x80;
class MeshCoreBackend : public BaseChatMesh {
  friend struct CompanionCore;
  friend struct RemoteAccess;
  friend struct RegionAccess;
  MeshRadio& owner;
  uint32_t contactsDue = 0;
  struct Forwarded {
    uint8_t hash[8] = {};
    uint32_t at = 0;
  } forwarded[32];
  unsigned nextForwarded = 0;
  struct SavedContact {
    uint8_t key[32];
    char name[32];
    uint8_t type, pathLength, path[64];
    uint8_t telemetry; // MeshRadio::Telemetry* bits, 8 a favourite; was padding (zero) in older files: "none", no favourite
    uint32_t advert;
    int32_t lat, lon;
  };
  static_assert(sizeof(SavedContact) == 144, "contacts.bin layout");
  struct ContactBlob {
    uint32_t version = 2, count = 0; // 1: 24 contacts, not read any more
    SavedContact contacts[MAX_CONTACTS] = {};
    uint8_t hash[32] = {};
  };
  struct ReceivedId {
    uint64_t source = 0;
    uint32_t stamp = 0, hash = 0;
  } received[128];
  unsigned nextReceived = 0;
  bool duplicate(uint64_t source, uint32_t stamp, const char* text) {
    uint32_t hash;
    mesh::Utils::sha256((uint8_t*)&hash, 4, (const uint8_t*)text, strlen(text));
    for(const auto& r : received)
      if(r.source == source && r.stamp == stamp && r.hash == hash) return true;
    received[nextReceived] = {source, stamp, hash};
    nextReceived = (nextReceived + 1) % 128;
    return false;
  }
  // True for a chat message kept in the history (not a copy, a chess command or a malformed text).
  bool receiveMessage(uint64_t source, uint64_t dest, uint32_t stamp, const char* name, const char* text, const mesh::Packet* packet, uint8_t hops) {
    size_t n = strnlen(text, MAX_TEXT_LEN + 1);
    if(!n || n > MAX_TEXT_LEN || !wire::validUtf8((const uint8_t*)text, n)) {
      owner.rejected++;
      return false;
    }
    if(duplicate(source, stamp, text)) return false;
    for(unsigned i = 0; i < owner.historyCount; i++) {
      const auto& old = owner.history[i];
      if(old.protocol == 2 && !old.outgoing && old.source == source && old.session == stamp && !strcmp(old.text, text)) return false;
    }
    // Chess commands come only from direct messages of keyed contacts, never from the channel.
    if(!channels::isChannel(dest) && (chessNet.receive(source, name, text) || duels.receive(source, name, text) || tour::net.receive(source, name, text) || ledger::exchange.receive(source, name, text) || dicer.receive(source, name, text))) return false;
    ChatMessage m;
    m.source = source;
    m.destination = dest;
    m.timestamp = uint32_t(time(nullptr));
    m.session = stamp;
    m.route = packet->isRouteFlood() ? ChatMessage::RouteFlood : ChatMessage::RouteDirect;
    m.hops = hops;
    // A flood packet carries the repeaters it passed; a direct one arrives with its path consumed.
    if(packet->isRouteFlood()) keepPath(m, packet->path_len, packet->path);
    m.signal = true;
    m.snr = int8_t(constrain(lroundf(owner.lastSnr * 4), -128, 127));
    m.rssi = int16_t(lroundf(owner.lastRssi));
    m.heard = 1;
    {
      uint8_t h[MAX_HASH_SIZE];
      packet->calculatePacketHash(h);
      memcpy(&m.packet, h, 4);
    }
    mesh::Utils::sha256((uint8_t*)&m.id, 4, (const uint8_t*)text, n);
    copyUtf8(m.name, name, sizeof(m.name));
    copyUtf8(m.text, text, sizeof(m.text));
    owner.addMessage(m);
    notifications::incoming(m);
    owner.event = "New message from " + String(m.name);
    return true;
  }
  void updateContact(const ContactInfo& c, bool heard, uint8_t hops = 255) { // hops 255: not known, kept
    if(!wire::validUtf8((const uint8_t*)c.name, strnlen(c.name, sizeof(c.name)))) {
      owner.rejected++;
      return;
    }
    uint64_t id = aliasOf(c.id.pub_key);
    Peer* p = owner.contact(id);
    if(!p) {
      if(owner.peerCount >= MAX_CONTACTS) return;
      p = &owner.peers[owner.peerCount++];
      *p = {};
      p->id = id;
    }
    // Short UI IDs are aliases only. Full keys are always used for cryptography.
    if(p->type && memcmp(p->publicKey, c.id.pub_key, 32)) {
      owner.rejected++;
      owner.event = "Contact ID collision";
      return;
    }
    memcpy(p->publicKey, c.id.pub_key, 32);
    copyUtf8(p->name, c.name, sizeof(p->name));
    p->type = c.type;
    p->pathLength = c.out_path_len;
    p->telemetry = (c.flags >> 1) & MeshRadio::TelemetryAll;
    p->favourite = c.flags & ContactFavourite;
    p->position = c.gps_lat || c.gps_lon;
    p->latitude = c.gps_lat / 1e6f;
    p->longitude = c.gps_lon / 1e6f;
    if(heard) {
      // The trend: SNR against the previous reception with the same hop count (the same kind of path; a different
      // last repeater would compare unrelated links), 2 dB being past the usual spread of one link.
      uint8_t pathHops = hops != 255 ? hops : p->hops;
      p->trend = !p->heard || pathHops != p->hops ? 0 : owner.lastSnr >= p->snr + 2 ? 1
                                                      : owner.lastSnr <= p->snr - 2 ? -1
                                                                                    : 0;
      p->heard = true;
      p->seen = millis();
      p->rssi = owner.lastRssi;
      p->snr = owner.lastSnr;
      if(hops != 255) p->hops = hops;
      if(!hops) {
        p->direct = true;
        p->directAt = p->seen;
      }
    }
    owner.dirty = true;
  }
  // A full table makes room for a new node: MeshCore overwrites the contact heard longest ago that
  // is not marked (flags bit 0). That bit is set here for the owner's favourites and any node with chat history or a
  // game, and for the other chat nodes while a repeater, room or sensor can go instead: a table full of users still
  // takes a new one in place of the user heard longest ago.
  uint32_t protectedAt = 0;
  // The nodes with chat history, gathered again only when the history changes (it holds thousands of messages).
  uint64_t talked[MAX_CONTACTS + 8];
  unsigned talkedCount = 0;
  uint32_t talkedVersion = ~0u;
  bool hasHistory(uint64_t id) {
    if(talkedVersion != owner.historyVersion()) {
      talkedVersion = owner.historyVersion();
      talkedCount = 0;
      uint64_t last = 0;
      for(unsigned i = 0; i < owner.historyCount; i++) {
        const auto& m = owner.history[i];
        for(uint64_t node : {m.source, m.destination}) {
          if(node == last || channels::isChannel(node) || node == wire::Broadcast) continue;
          last = node;
          bool known = false;
          for(unsigned k = 0; k < talkedCount && !known; k++) known = talked[k] == node;
          if(!known && talkedCount < sizeof talked / sizeof *talked) talked[talkedCount++] = node;
        }
      }
    }
    for(unsigned k = 0; k < talkedCount; k++)
      if(talked[k] == id) return true;
    return false;
  }
  bool keep(uint64_t id) {
    if(hasHistory(id)) return true;
    for(auto& g : chessNet.matches)
      if(g.state != ChessMatch::Free && g.peer == id) return true;
    if(duels.playsWith(id)) return true;
    return false;
  }
  void protectContacts() {
    bool otherCanGo = false; // a repeater, room or sensor that is not kept
    for(int pass = 0; pass < 2; pass++)
      for(int i = 0; i < getNumContacts(); i++) {
        ContactInfo c;
        if(!getContactByIdx(i, c)) continue;
        ContactInfo* p = lookupContactByPubKey(c.id.pub_key, 32);
        if(!p) continue;
        bool kept = (p->flags & ContactFavourite) || keep(aliasOf(p->id.pub_key));
        if(pass == 0) otherCanGo |= !kept && p->type != ADV_TYPE_CHAT;
        else p->flags = (p->flags & ~ContactKeep) | (kept || (otherCanGo && p->type == ADV_TYPE_CHAT) ? ContactKeep : 0);
      }
    protectedAt = millis();
  }

 protected:
  bool shouldOverwriteWhenFull() const override { return true; }
  void onContactOverwrite(const uint8_t* key) override {
    Peer* p = owner.contact(aliasOf(key));
    if(p) {
      unsigned i = p - owner.peers;
      memmove(owner.peers + i, owner.peers + i + 1, sizeof(Peer) * (owner.peerCount - i - 1));
      owner.peerCount--;
      owner.peers[owner.peerCount] = {};
    }
    owner.replaced++;
    contactsDue = millis() + 2000;
    owner.dirty = true;
    appLink::keyEvent(0x8F, key);
    protectedAt = 0; // the marks again on the next tick: this may have been the last repeater that could go
  }
  // No contact could go (all marked): the marks again on the next tick, so the node's next advert finds a place
  // if the last repeater that could go went since the last check.
  void onContactsFull() override { protectedAt = 0; }

 public:
  bool engaged(uint64_t id) { return keep(id); } // a conversation in the history or a game
  // A contact known only by its key (no advert heard yet): messages to it go by flood until a path is found.
  // A backup (docs/backup.md) also gives the type and the position.
  bool learn(const uint8_t key[32], const char* name, uint8_t type = ADV_TYPE_CHAT, int32_t lat = 0, int32_t lon = 0, uint8_t telemetry = 0, bool favourite = false) {
    uint64_t id = aliasOf(key);
    if(owner.contact(id) || !memcmp(key, self_id.pub_key, 32)) return true;
    ContactInfo c = {};
    c.id = mesh::Identity(key);
    copyUtf8(c.name, name, sizeof(c.name));
    c.type = type;
    c.out_path_len = OUT_PATH_UNKNOWN;
    c.lastmod = uint32_t(time(nullptr));
    c.gps_lat = lat;
    c.gps_lon = lon;
    c.flags = (telemetry & MeshRadio::TelemetryAll) << 1 | (favourite ? ContactFavourite | ContactKeep : 0);
    if(!addContact(c)) return false;
    updateContact(c, false);
    contactsDue = millis() + 2000;
    return true;
  }
  bool setFavourite(const uint8_t* key, bool on) {
    ContactInfo* c = lookupContactByPubKey(key, 32);
    if(!c) return false;
    c->flags = on ? c->flags | ContactFavourite | ContactKeep : c->flags & ~ContactFavourite;
    updateContact(*c, false);
    protectContacts(); // bit 0 again for a contact no longer starred
    saveContacts();
    return true;
  }
  // A contact's telemetry permission (bits 1-3 of its flags, as the stock companion keeps them; bit 0 is ours).
  bool setTelemetry(const uint8_t* key, uint8_t bits) {
    ContactInfo* c = lookupContactByPubKey(key, 32);
    if(!c) return false;
    c->flags = (c->flags & ~(MeshRadio::TelemetryAll << 1)) | ((bits & MeshRadio::TelemetryAll) << 1);
    updateContact(*c, false);
    saveContacts();
    return true;
  }

 protected:
  void onDiscoveredContact(ContactInfo& c, bool added, uint8_t pathLen, const uint8_t*) override {
    if(blocklist::keyBlocked(c.id.pub_key)) { // a blocked node's advert: not shown, not passed to an app
      blocklist::countDrop();
      return;
    }
    updateContact(c, true, pathLen & 63);
    contactsDue = millis() + 2000;
    appLink::advert(c, added);
  }
  ContactInfo* processAck(const uint8_t* data) override {
    uint32_t ack;
    memcpy(&ack, data, 4);
    uint64_t appTo = 0;
    uint32_t appId = appLink::confirm(ack, appTo);
    for(auto& wait : owner.pending)
      if(wait.active && wait.started)
        for(unsigned i = 0; i < wait.attempts; i++)
          if(wait.ack[i] == ack) {
            Peer* p = owner.contact(wait.message.destination);
            ContactInfo* c = p ? lookupContactByPubKey(p->publicKey, 32) : nullptr;
            if(!c) return nullptr;
            // The ACK packet itself is not at hand: its signal and hops may be a repeater's. Only a zero-hop direct
            // delivery proves the node still hears us directly.
            wait.active = false;
            updateContact(*c, false);
            if(wait.route[i] == ChatMessage::RouteDirect && !wait.hops[i]) {
              p->heard = p->direct = true;
              p->seen = p->directAt = millis();
              p->hops = 0;
            }
            owner.track(wait, i, true, c->out_path_len, c->out_path);
            owner.status(wait.message.id, ChatMessage::Delivered);
            if(!wait.message.game) { // its sound, if the chat has one, is the screen's (mesh/ChatSound.h)
              owner.delivered++;
              owner.event = "Delivered to " + String(c->name);
            }
            return c;
          }
    // An app's message after its one attempt timed out: the app still counts it as delivered.
    if(appId) {
      Peer* p = owner.contact(appTo);
      ContactInfo* c = p ? lookupContactByPubKey(p->publicKey, 32) : nullptr;
      if(!c) return nullptr;
      owner.status(appId, ChatMessage::Delivered);
      owner.delivered++;
      owner.event = "Delivered to " + String(c->name);
      return c;
    }
    return checkConnectionsAck(data); // a server's ACK of a keep-alive (logins of a companion app)
  }
  void onContactPathUpdated(const ContactInfo& c) override {
    updateContact(c, false);
    contactsDue = millis() + 2000;
    appLink::keyEvent(0x81, c.id.pub_key);
  }
  // A flood packet carries the hops it travelled; a direct one arrives with its path consumed, so the
  // (symmetric) path to the sender stands for it.
  static uint8_t hopsOf(const ContactInfo& c, const mesh::Packet* packet) { return packet->isRouteFlood() ? packet->getPathHashCount() : c.out_path_len == OUT_PATH_UNKNOWN ? 255
                                                                                                                                                                            : c.out_path_len & 63; }
  // An answer, command reply, room post or path return from a contact: the node was heard, as with an advert (the
  // packet is authenticated with its key). A direct packet over an unknown route says nothing of the hops: left out,
  // or a relayed signal would pass for the node's own.
  void heardFrom(const ContactInfo& c, const mesh::Packet* packet) {
    uint8_t hops = hopsOf(c, packet);
    if(hops != 255 && !blocklist::keyBlocked(c.id.pub_key)) updateContact(c, true, hops);
  }
  const mesh::Packet* arriving = nullptr; // the packet behind onContactResponse and onContactPathRecv, which do not get it
  void onMessageRecv(const ContactInfo& c, mesh::Packet* packet, uint32_t timestamp, const char* text) override {
    if(blocklist::keyBlocked(c.id.pub_key)) {
      blocklist::countDrop();
      return;
    }
    uint8_t hops = hopsOf(c, packet);
    updateContact(c, true, hops);
    if(receiveMessage(aliasOf(c.id.pub_key), owner.nodeId, timestamp, c.name, text, packet, hops)) appLink::contactMessage(c, packet, timestamp, text);
    markConnectionActive(c);
  }
  // Replies of repeater and room CLIs and room posts: for a companion app (the screen does not show them yet).
  void onCommandDataRecv(const ContactInfo& c, mesh::Packet* packet, uint32_t stamp, const char* text) override {
    markConnectionActive(c);
    heardFrom(c, packet);
    remote::onCli(c, text);
    appLink::cliMessage(c, packet, stamp, text);
  }
  // A room post: the room's conversation in the history, under its author's name (a contact, else its key).
  void onSignedMessageRecv(const ContactInfo& c, mesh::Packet* packet, uint32_t stamp, const uint8_t* author, const char* text) override {
    markConnectionActive(c);
    heardFrom(c, packet);
    if(blocklist::keyBlocked(author, 4)) { // a room post by a blocked author (posts carry 4 bytes of the key)
      blocklist::countDrop();
      return;
    }
    char name[25];
    ContactInfo* a = lookupContactByPubKey(author, 4);
    if(a) copyUtf8(name, a->name, sizeof(name));
    else if(!memcmp(author, self_id.pub_key, 4)) copyUtf8(name, config.name, sizeof(name));
    else snprintf(name, sizeof(name), "%02X%02X%02X%02X", author[0], author[1], author[2], author[3]);
    receiveMessage(aliasOf(c.id.pub_key), owner.nodeId, stamp, name, text, packet, hopsOf(c, packet));
    appLink::roomPost(c, packet, stamp, author, text);
  }
  uint32_t calcFloodTimeoutMillisFor(uint32_t airtime) const override { return 15000 + airtime * 4 + config.hops * 5000; }
  // Our flood packets (messages, ACKs, path returns, requests, adverts) carry the path hash size chosen in the
  // settings and the transport code of their region (MeshRadio::scopeKey), if any.
  void floodKey(mesh::Packet* p, uint32_t delay, bool scoped, const uint8_t key[16]) {
    if(!scoped) {
      sendFlood(p, delay, config.pathHash);
      return;
    }
    TransportKey scope;
    memcpy(scope.key, key, 16);
    uint16_t codes[2] = {scope.calcTransportCode(p), 0};
    sendFlood(p, codes, delay, config.pathHash);
  }
  void floodScoped(mesh::Packet* p, uint32_t delay, int channel = -1) {
    uint8_t key[16];
    bool scoped = owner.scopeKey(channel, key);
    floodKey(p, delay, scoped, key);
  }
  int channelOf(const mesh::GroupChannel& ch) const {
    for(unsigned i = 0; i < owner.channelCount; i++)
      if(!memcmp(owner.channelList[i].secret, ch.secret, 16)) return i;
    return -1;
  }
  void sendFloodScoped(const ContactInfo&, mesh::Packet* p, uint32_t delay) override { floodScoped(p, delay); }
  void sendFloodScoped(const mesh::GroupChannel& ch, mesh::Packet* p, uint32_t delay) override { floodScoped(p, delay, channelOf(ch)); }
  uint32_t calcDirectTimeoutMillisFor(uint32_t airtime, uint8_t path) const override { return 10000 + airtime * 4 * (1 + (path & 63)); }
  void onSendTimeout() override {} // Facade owns four pending sends and bounded retries.
  void onChannelMessageRecv(const mesh::GroupChannel& channel, mesh::Packet* packet, uint32_t stamp, const char* text) override {
    uint64_t dest = ::channels::idOf(channel.secret);
    const ::channels::Channel* c = owner.channel(dest);
    if(c && c->policy.paused) return; // not kept, shown or passed to an app; repeating it is decided elsewhere
    const char* split = strstr(text, ": ");
    String name = split ? String(text).substring(0, split - text) : c ? String(c->name)
                                                                      : String("?");
    uint8_t hash[32];
    mesh::Utils::sha256(hash, 32, (const uint8_t*)name.c_str(), name.length());
    uint64_t source = aliasOf(hash);
    if(blocklist::nameBlocked(name.c_str())) {
      blocklist::countDrop();
      return;
    }
    // Channel sender names are unverified; never turn them into keyed contacts.
    if(receiveMessage(source, dest, stamp, name.c_str(), split ? split + 2 : text, packet, packet->isRouteFlood() ? packet->getPathHashCount() : 255)) appLink::channelMessage(owner.channelIndex(dest), packet, stamp, text);
  }
  static constexpr uint8_t TelemetryRequest = 0x03; // REQ_TYPE_GET_TELEMETRY_DATA of the stock companion
  // A contact's telemetry request, answered as the stock companion does (the sender's timestamp, then CayenneLPP),
  // with only what the owner allowed this contact (MeshRadio::setTelemetry; nothing by default). The request's
  // first reserved byte is an inverse mask: the asker leaves out what it does not want.
  uint8_t onContactRequest(const ContactInfo& c, uint32_t stamp, const uint8_t* data, uint8_t len, uint8_t* reply) override {
    if(!len || data[0] != TelemetryRequest || blocklist::keyBlocked(c.id.pub_key)) return 0;
    uint8_t allowed = (c.flags >> 1) & MeshRadio::TelemetryAll;
    if(len > 1) allowed &= ~data[1];
    if(!(allowed & MeshRadio::TelemetryBattery)) return 0;
    CayenneLPP lpp(48);
    if(hardware.batteryMv) lpp.addVoltage(TELEM_CHANNEL_SELF, hardware.batteryMv / 1000.0f);
    if((allowed & MeshRadio::TelemetryPosition) && config.gps && hardware.gpsFix()) {
      double lat = hardware.gps.location.lat(), lon = hardware.gps.location.lng();
      position::shared(lat, lon);
      lpp.addGPS(TELEM_CHANNEL_SELF, lat, lon, hardware.gps.altitude.meters());
    }
    if(allowed & MeshRadio::TelemetrySensors) lpp.addTemperature(TELEM_CHANNEL_SELF, temperatureRead()); // the chip's
    memcpy(reply, &stamp, 4); // the sender's timestamp tags the response
    memcpy(reply + 4, lpp.getBuffer(), lpp.getSize());
    owner.telemetryServed++;
    return 4 + lpp.getSize();
  }
  void onContactResponse(const ContactInfo& c, const uint8_t* data, uint8_t len) override {
    if(arriving) heardFrom(c, arriving);
    if(!regions::onResponse(c, data, len) && !remote::onResponse(c, data, len)) appLink::response(c, data, len);
  }
  void onControlDataRecv(mesh::Packet* p) override {
    if(!regions::onControl(p)) appLink::control(p);
  } // zero-hop node discovery
 // The region search asks repeaters that need not be contacts: their answers are matched after the contacts'.
  int contactMatches = 0;
  uint8_t regionPeers[MAX_SEARCH_RESULTS];
  int searchPeersByHash(const uint8_t* hash) override {
    contactMatches = BaseChatMesh::searchPeersByHash(hash);
    return contactMatches + regions::peers(hash, regionPeers, MAX_SEARCH_RESULTS - contactMatches);
  }
  void getPeerSharedSecret(uint8_t* secret, int i) override {
    if(i < contactMatches) {
      BaseChatMesh::getPeerSharedSecret(secret, i);
      return;
    }
    if(const uint8_t* k = regions::peerKey(regionPeers[i - contactMatches])) self_id.calcSharedSecret(secret, k);
  }
  void onPeerDataRecv(mesh::Packet* p, uint8_t type, int i, const uint8_t* secret, uint8_t* data, size_t len) override {
    if(i < contactMatches) {
      arriving = p;
      BaseChatMesh::onPeerDataRecv(p, type, i, secret, data, len);
      arriving = nullptr;
      return;
    }
    const uint8_t* k = regions::peerKey(regionPeers[i - contactMatches]);
    if(k && type == PAYLOAD_TYPE_RESPONSE) regions::onAnswer(k, data, len);
  }
  bool onPeerPathRecv(mesh::Packet* p, int i, const uint8_t* secret, uint8_t* path, uint8_t pathLen, uint8_t extraType, uint8_t* extra, uint8_t extraLen) override {
    if(i >= contactMatches) return false;
    arriving = p;
    bool reply = BaseChatMesh::onPeerPathRecv(p, i, secret, path, pathLen, extraType, extra, extraLen);
    arriving = nullptr;
    return reply;
  }
  void onTraceRecv(mesh::Packet* packet, uint32_t tag, uint32_t auth, uint8_t flags, const uint8_t* snrs, const uint8_t* hashes, uint8_t pathLen) override {
    if(!remote::onTrace(packet, tag, flags, snrs, hashes, pathLen)) appLink::traced(packet, tag, auth, flags, snrs, hashes, pathLen);
  }
  // The answer to an app's path discovery reports both paths and is not stored as the route (as in stock MeshCore).
  bool onContactPathRecv(ContactInfo& c, uint8_t* inPath, uint8_t inLen, uint8_t* outPath, uint8_t outLen, uint8_t extraType, uint8_t* extra, uint8_t extraLen) override {
    if(arriving) heardFrom(c, arriving);
    arriving = nullptr; // counted once: the answer inside goes to onContactResponse
    if(appLink::discovered(c, inPath, inLen, outPath, outLen, extraType, extra, extraLen)) return false;
    return BaseChatMesh::onContactPathRecv(c, inPath, inLen, outPath, outLen, extraType, extra, extraLen);
  }
  bool allowPacketForward(const mesh::Packet* p) override {
    bool allowed = config.relay && config.hops > 0 && p->getPathHashCount() < config.hops;
    if(allowed) {
      auto& f = forwarded[nextForwarded];
      p->calculatePacketHash(f.hash);
      f.at = millis();
      nextForwarded = (nextForwarded + 1) % 32;
    }
    return allowed;
  }
  // As the stock companion: any moment within 2.5 airtimes, within 1 for a direct packet. The base class has five fixed
  // moments and none for direct packets; with short messages at SF8/62.5 kHz the second one (183 ms) fell on the
  // recipient's ACK (200 ms), and the sender beside a relay lost every third ACK (seen by upstream MeshMesh).
  uint32_t relayDelay(const mesh::Packet* p, float share) {
    uint32_t t = _radio->getEstAirtimeFor(p->getPathByteLen() + p->payload_len + 2) * share;
    return getRNG()->nextInt(0, 5 * t + 1);
  }
  uint32_t getRetransmitDelay(const mesh::Packet* p) override { return relayDelay(p, 0.5f); }
  uint32_t getDirectRetransmitDelay(const mesh::Packet* p) override { return relayDelay(p, 0.2f); }
  int calcRxDelay(float, uint32_t) const override { return 0; }
  void logRxRaw(float snr, float rssi, const uint8_t raw[], int len) override { appLink::heard(snr, rssi, raw, len); }
  void logRx(mesh::Packet* packet, int len, float) override { packetlog::add(packet, len, false, owner.lastSnr, owner.lastRssi); }
  void logTx(mesh::Packet* packet, int len) override {
    packetlog::add(packet, len, true, 0, 0);
    owner.txCount++;
    uint8_t hash[8];
    packet->calculatePacketHash(hash);
    uint32_t id;
    memcpy(&id, hash, 4);
    bool own = false;
    for(auto& p : owner.pending)
      if(p.active && p.started && p.hash == id) {
        if(p.probe) wardrive::probeSent(p.message.id, id);
        owner.status(p.message.id, ChatMessage::Sent);
        own = true;
        if(::channels::isChannel(p.message.destination)) p.active = false;
      }
    if(!own)
      for(auto& f : forwarded)
        if(f.at && millis() - f.at < 60000 && !memcmp(f.hash, hash, 8)) {
          owner.relayed++;
          f.at = 0;
          break;
        }
    owner.dirty = true;
  }
  void logTxFail(mesh::Packet* packet, int) override {
    uint8_t hash[8];
    packet->calculatePacketHash(hash);
    uint32_t id;
    memcpy(&id, hash, 4);
    for(auto& p : owner.pending)
      if(p.active && p.hash == id) {
        p.active = false;
        owner.status(p.message.id, ChatMessage::Failed, true);
      }
    owner.radioError = owner.radioError ? owner.radioError : RADIOLIB_ERR_TX_TIMEOUT;
    owner.event = "Radio TX error " + String(owner.radioError);
    owner.dirty = true;
  }
  // Only the joined channels match (the free table slots would match their own hash byte).
  int searchChannelsByHash(const uint8_t* hash, mesh::GroupChannel dest[], int max) override {
    int n = 0;
    for(unsigned i = 0; i < owner.channelCount && n < max; i++) {
      ChannelDetails d;
      if(getChannel(i, d) && d.channel.hash[0] == hash[0]) dest[n++] = d.channel;
    }
    return n;
  }
  // The joined channel that opens this group packet (another channel may share its hash byte); nullptr: none.
  const ::channels::Channel* joinedOpens(const mesh::Packet* pkt) {
    mesh::GroupChannel found[::channels::Max];
    int n = searchChannelsByHash(pkt->payload, found, ::channels::Max);
    uint8_t plain[MAX_PACKET_PAYLOAD];
    for(int i = 0; i < n; i++)
      if(mesh::Utils::MACThenDecrypt(found[i].secret, plain, pkt->payload + 1, pkt->payload_len - 1) > 0) return owner.channel(::channels::idOf(found[i].secret));
    return nullptr;
  }
  mesh::DispatcherAction onRecvPacket(mesh::Packet* pkt) override {
    uint8_t type = pkt->getPayloadType();
#if MM_WARDRIVE
    if(wardrive::running()) {
      uint8_t hash[MAX_HASH_SIZE];
      pkt->calculatePacketHash(hash);
      uint32_t id;
      memcpy(&id, hash, 4);
      wardrive::heard(id, type, pkt->isRouteFlood(), pkt->path_len, pkt->path, pkt->payload, pkt->payload_len, owner.lastSnr, owner.lastRssi);
    }
#endif
    if((type == PAYLOAD_TYPE_GRP_TXT || type == PAYLOAD_TYPE_GRP_DATA) && pkt->payload_len > 3) {
      uint8_t hash[MAX_HASH_SIZE];
      pkt->calculatePacketHash(hash);
      uint32_t id;
      memcpy(&id, hash, 4);
      if(onair::fresh(id)) {
        if(const ::channels::Channel* c = joinedOpens(pkt)) onair::noteJoined(*c, owner.lastRssi, owner.lastSnr);
        else onair::note(pkt->payload, pkt->payload_len, type == PAYLOAD_TYPE_GRP_DATA, owner.lastRssi, owner.lastSnr);
        owner.dirty = true;
      }
    }
    return BaseChatMesh::onRecvPacket(pkt);
  }

 public:
  bool identitySaved = false, announce = false;
  void syncChannels() {
    for(unsigned i = 0; i < ::channels::Max; i++) {
      ChannelDetails d = {};
      if(i < owner.channelCount) {
        memcpy(d.channel.secret, owner.channelList[i].secret, 16);
        strlcpy(d.name, owner.channelList[i].name, sizeof(d.name));
      }
      setChannel(i, d);
    }
  }
  MeshCoreBackend(MeshRadio& o) : BaseChatMesh(coreRadio, coreMillis, coreRandom, coreRtc, corePool, coreTables), owner(o) {}
  bool initialize() {
    Preferences p;
    if(!p.begin("meshmesh-mc", false)) return false;
    bool created;
    if(!loadIdentity(p, self_id, created)) {
      p.end();
      return false;
    }
    announce = created;
    identitySaved = true;
    owner.nodeId = aliasOf(self_id.pub_key);
    if(created) config.nameFromKey(self_id.pub_key); // before the check below: the new name is announced
    syncChannels();
    ChannelDetails channel;
    getChannel(0, channel);
    mesh::Utils::sha256((uint8_t*)&owner.networkId, 4, channel.channel.secret, 16);
    // Like a stock companion, the node announces itself on its own only when a new key, a new name or a return
    // from the repeater role has not been announced yet; otherwise adverts are manual (ADV, position, "hello").
    if(p.getString("adv_name", "") != config.name || p.getUChar("adv_type", ADV_TYPE_CHAT) != ADV_TYPE_CHAT) announce = true;
    restoreClockFloor(p);
    // Contacts live in Murmur storage; the 24-contact list of an older firmware (file or NVS) is not read, its NVS copy is freed.
    {
      ContactBlob* blob = new ContactBlob;
      bool found = readStored(ContactsFile, ContactsTemp, blob, sizeof(*blob)) && validBlob(*blob);
      if(p.isKey("contacts")) p.remove("contacts");
      if(found) loadBlob(*blob);
      delete blob;
    }
    p.end();
    begin();
    return true;
  }
  // The contacts of a blob that this node does not have (the start, an undone erase); the count added. The last
  // advert sets the order of replacement.
  unsigned loadBlob(const ContactBlob& blob) {
    unsigned added = 0;
    for(unsigned i = 0; i < blob.count; i++) {
      auto& saved = blob.contacts[i];
      if(!mesh::Packet::isValidPathLen(saved.pathLength) && saved.pathLength != OUT_PATH_UNKNOWN) continue;
      if(lookupContactByPubKey(saved.key, 32)) continue; // heard again since the erase: the newer entry stays
      ContactInfo c = {};
      c.id = mesh::Identity(saved.key);
      memcpy(c.name, saved.name, 32);
      c.name[31] = 0;
      if(!wire::validUtf8((const uint8_t*)c.name, strlen(c.name))) continue;
      c.type = saved.type;
      c.out_path_len = saved.pathLength;
      memcpy(c.out_path, saved.path, 64);
      c.last_advert_timestamp = saved.advert;
      c.lastmod = min(saved.advert, coreRtc.getCurrentTime());
      c.gps_lat = saved.lat;
      c.gps_lon = saved.lon;
      c.flags = (saved.telemetry & MeshRadio::TelemetryAll) << 1 | (saved.telemetry & 8 ? ContactFavourite | ContactKeep : 0);
      if(!addContact(c)) continue;
      updateContact(c, false);
      added++;
    }
    return added;
  }
  // Undo of "Erase all but favourites": the contacts as they were, in PSRAM for a minute (MeshRadio::undoErase).
  ContactBlob* undo = nullptr;
  uint32_t undoUntil = 0;
  bool keepUndo() {
    dropUndo();
    void* room = heap_caps_malloc(sizeof(ContactBlob), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(!room) return false;
    undo = new(room) ContactBlob;
    fillBlob(*undo);
    undoUntil = millis() + 60000;
    return true;
  }
  void dropUndo() {
    if(undo) heap_caps_free(undo);
    undo = nullptr;
  }
  unsigned undoLeft() {
    if(undo && int32_t(millis() - undoUntil) >= 0) dropUndo();
    return undo ? (undoUntil - millis() + 999) / 1000 : 0;
  }
  int restoreUndo() {
    if(!undoLeft()) return -1;
    unsigned n = loadBlob(*undo);
    dropUndo();
    saveContacts();
    return n;
  }
  void fillBlob(ContactBlob& b) {
    ContactBlob* blob = &b;
    blob->count = min(getNumContacts(), MAX_CONTACTS);
    for(unsigned i = 0; i < blob->count; i++) {
      ContactInfo c;
      if(!getContactByIdx(i, c)) continue;
      auto& dest = blob->contacts[i];
      memcpy(dest.key, c.id.pub_key, 32);
      memcpy(dest.name, c.name, 32);
      dest.type = c.type;
      dest.pathLength = c.out_path_len;
      memcpy(dest.path, c.out_path, 64);
      dest.advert = c.last_advert_timestamp;
      dest.lat = c.gps_lat;
      dest.lon = c.gps_lon;
      dest.telemetry = ((c.flags >> 1) & MeshRadio::TelemetryAll) | (c.flags & ContactFavourite ? 8 : 0);
    }
    mesh::Utils::sha256(blob->hash, 32, (const uint8_t*)blob, offsetof(ContactBlob, hash));
  }
  void saveContacts() {
    ContactBlob* blob = new ContactBlob;
    fillBlob(*blob);
    // Without Murmur storage (another firmware's LittleFS) the contacts are not kept: the list is too large for NVS.
    owner.contactsSaved = writeStored(ContactsFile, ContactsTemp, blob, sizeof(*blob));
    delete blob;
    contactsDue = 0;
  }
  static bool validBlob(const ContactBlob& b) {
    uint8_t digest[32];
    mesh::Utils::sha256(digest, 32, (const uint8_t*)&b, offsetof(ContactBlob, hash));
    return b.version == 2 && b.count <= MAX_CONTACTS && !memcmp(digest, b.hash, 32);
  }
  bool reserveStamp(uint32_t stamp) {
    Preferences p;
    if(!p.begin("meshmesh-mc", false)) return false;
    bool saved = p.putUInt("last_tx", stamp) == 4;
    p.end();
    return saved;
  }
  // withPosition: the advert carries our position (at the owner's precision, mesh/Position.h) when GPS has a fix.
  bool advertise(bool withPosition, bool zeroHop = false) {
    if(!identitySaved || !config.canTransmit()) return false;
    coreRtc.setCurrentTime(coreRtc.getCurrentTimeUnique());
    double lat = hardware.gps.location.lat(), lon = hardware.gps.location.lng();
    bool located = withPosition && config.gps && hardware.gpsFix();
    if(located) position::shared(lat, lon);
    auto* pkt = located ? createSelfAdvert(config.name, lat, lon) : createSelfAdvert(config.name);
    if(!pkt) return false;
    uint32_t stamp = wire::get32(pkt->payload + 32);
    Preferences p;
    if(!p.begin("meshmesh-mc", false)) {
      releasePacket(pkt);
      return false;
    }
    bool saved = p.putUInt("last_advert", stamp) == 4;
    if(saved) {
      p.putString("adv_name", config.name);
      p.putUChar("adv_type", ADV_TYPE_CHAT);
    }
    p.end();
    if(!saved) {
      releasePacket(pkt);
      return false;
    }
    if(zeroHop) sendZeroHop(pkt);
    else floodScoped(pkt, 0);
    return true;
  }
  // A relayed path came with a path return and is used as is (the retries flood). "Direct" holds only while the
  // node is heard without relays: within 30 minutes and 5 dB over the SF floor (nodes do not announce periodically).
  bool pathTrusted(const ContactInfo& c) {
    if(c.out_path_len & 63) return true;
    Peer* p = owner.contact(aliasOf(c.id.pub_key));
    return p && p->heard && p->hops == 0 && millis() - p->seen < 1800000 && p->snr >= -2.5f * (config.sf - 4) + 5;
  }
  bool startMessage(MeshRadio::Pending& wait) {
    mesh::Packet* packet = nullptr;
    unsigned attempt = wait.attempts;
    if(::channels::isChannel(wait.message.destination)) {
      int i = owner.channelIndex(wait.message.destination);
      ChannelDetails channel;
      if(i < 0 || !getChannel(i, channel)) return false;
      uint8_t bytes[5 + MAX_TEXT_LEN] = {};
      wire::put32(bytes, wait.wireTimestamp);
      String text = String(config.name) + ": " + wait.message.text;
      memcpy(bytes + 5, text.c_str(), text.length());
      packet = createGroupDatagram(PAYLOAD_TYPE_GRP_TXT, channel.channel, bytes, 5 + text.length());
    } else {
      Peer* p = owner.contact(wait.message.destination);
      if(!p) return false;
      ContactInfo* c = lookupContactByPubKey(p->publicKey, 32);
      if(!c || (c->type != ADV_TYPE_CHAT && c->type != ADV_TYPE_ROOM && !wait.app)) {
        owner.event = "Contact is not a chat node";
        return false;
      } // posts go to rooms too
   // Stock MeshCore layout. Keep timestamp/text stable for retries; attempt changes the ACK/hash.
      uint8_t wire = wait.app ? wait.appAttempt : attempt, bytes[5 + MAX_TEXT_LEN] = {};
      wire::put32(bytes, wait.wireTimestamp);
      bytes[4] = wire & 3;
      size_t n = strlen(wait.message.text);
      memcpy(bytes + 5, wait.message.text, n);
      mesh::Utils::sha256((uint8_t*)&wait.ack[attempt], 4, bytes, 5 + n, self_id.pub_key, 32);
      packet = createDatagram(PAYLOAD_TYPE_TXT_MSG, c->id, c->getSharedSecret(self_id), bytes, 5 + n);
      // Only the first attempt follows a trusted path; the retries flood, so a broken route does not lose the
      // message and the receiver's flood reply carries the new path back.
      if(packet) {
        uint8_t hash[8];
        packet->calculatePacketHash(hash);
        memcpy(&wait.hash, hash, 4);
        uint32_t airtime = coreRadio.getEstAirtimeFor(packet->getRawLength());
        bool viaPath = !wire && c->out_path_len != OUT_PATH_UNKNOWN && pathTrusted(*c);
        wait.route[attempt] = viaPath ? ChatMessage::RouteDirect : ChatMessage::RouteFlood;
        wait.hops[attempt] = viaPath ? c->out_path_len & 63 : 255;
        if(viaPath) {
          sendDirect(packet, c->out_path, c->out_path_len);
          wait.due = millis() + calcDirectTimeoutMillisFor(airtime, c->out_path_len);
        } else {
          floodKey(packet, 0, wait.scoped, wait.scopeKey);
          wait.due = millis() + calcFloodTimeoutMillisFor(airtime);
        }
      }
    }
    if(!packet) return false;
    if(::channels::isChannel(wait.message.destination)) {
      uint8_t hash[8];
      packet->calculatePacketHash(hash);
      memcpy(&wait.hash, hash, 4);
      wait.route[0] = ChatMessage::RouteFlood;
      wait.hops[0] = 255;
      floodKey(packet, 0, wait.scoped, wait.scopeKey);
      wait.due = millis() + 45000;
    }
    {
      Peer* p = ::channels::isChannel(wait.message.destination) ? nullptr : owner.contact(wait.message.destination);
      ContactInfo* c = p && wait.route[attempt] == ChatMessage::RouteDirect ? lookupContactByPubKey(p->publicKey, 32) : nullptr;
      owner.track(wait, attempt, false, c ? c->out_path_len : 255, c ? c->out_path : nullptr);
    }
    wait.started = true;
    wait.attempts++;
    return true;
  }
  // Path reset and removal are stock MeshCore contact operations; the next advert re-adds a removed node.
  bool resetPath(const uint8_t* key) {
    ContactInfo* c = lookupContactByPubKey(key, 32);
    if(!c) return false;
    resetPathTo(*c);
    saveContacts();
    return true;
  }
  bool forget(const uint8_t* key, bool save = true) { // save: false while removing many (then saveNow)
    ContactInfo* c = lookupContactByPubKey(key, 32);
    if(!c || !removeContact(*c)) return false;
    if(save) saveContacts();
    return true;
  }
  void saveNow() { saveContacts(); }
  void flush() {
    if(contactsDue) saveContacts();
  }
  void tick() {
    if(!protectedAt || millis() - protectedAt >= 5000) protectContacts();
    loop();
    if(contactsDue && int32_t(millis() - contactsDue) >= 0) saveContacts();
    if(undo) undoLeft(); // an undo past its minute frees its PSRAM
  }
};
// The preamble flag is latched too (not on the IRQ line): receiving() needs it for listen before talk.
int16_t MeshRadio::startReceiving() {
  constexpr uint32_t mask = (1UL << RADIOLIB_IRQ_RX_DONE) | (1UL << RADIOLIB_IRQ_CRC_ERR) | (1UL << RADIOLIB_IRQ_HEADER_ERR) | (1UL << RADIOLIB_IRQ_TIMEOUT);
  rxStage = 0;
  return radio.startReceive(UINT32_MAX, RADIOLIB_IRQ_RX_DEFAULT_FLAGS | (1UL << RADIOLIB_IRQ_PREAMBLE_DETECTED), mask);
}
// A packet is coming in: the Dispatcher holds our sends (up to 4 s) and recalibrate() waits. Noise can raise the
// preamble flag, and a packet can end without RX done: such flags are cleared after the time a header or the longest
// packet takes (upstream MeshCore 1.17.0, CustomSX1262/CustomLR1110::isReceiving). A header error raises the IRQ line,
// recvRaw() restarts reception.
bool MeshRadio::receiving() {
  if(!ready || transmitting) return false;
  uint32_t irq = radio.getIrqFlags(), now = millis();
  uint8_t stage = (irq & irqHeader) ? 2 : (irq & irqPreamble) ? 1
                                                              : 0;
  if(stage != rxStage) {
    rxStage = stage;
    rxStageAt = now;
  }
  if(!stage) return false;
  if(now - rxStageAt <= (stage == 2 ? rxPayloadMs : rxHeaderMs)) return true;
  radio.clearIrqFlags(irqRxStarted);
  rxStage = 0;
  return false;
}
String MeshRadio::idText(uint64_t id) const {
  if(id == wire::Broadcast) return "ALL";
  char b[17];
  snprintf(b, sizeof(b), "%04lX%08lX", (unsigned long)(id >> 32), (unsigned long)(id & 0xffffffffu));
  return b;
}
static const mesh::LocalIdentity* selfIdentity(MeshCoreBackend* core) { return core ? &core->self_id : meshServer.identity(); }
const uint8_t* MeshRadio::nodeKey() const {
  auto* self = selfIdentity(core);
  return self ? self->pub_key : nullptr;
}
bool MeshRadio::nodeSign(uint8_t sig[64], const uint8_t* data, size_t size) const {
  auto* self = selfIdentity(core);
  if(!self) return false;
  self->sign(sig, data, size);
  return true;
}
bool MeshRadio::nodeVerify(const uint8_t key[32], const uint8_t sig[64], const uint8_t* data, size_t size) {
  mesh::Identity id(key);
  return id.verify(sig, data, size);
}
bool MeshRadio::learnContact(const uint8_t key[32], const char* name, uint8_t type, int32_t lat, int32_t lon, uint8_t telemetry, bool favourite) { return core && type >= ADV_TYPE_CHAT && type <= ADV_TYPE_SENSOR && core->learn(key, name, type, lat, lon, telemetry, favourite) && (!favourite || core->setFavourite(key, true)); } // a contact known already gets the star too
bool MeshRadio::setFavourite(uint64_t id, bool on) {
  Peer* p = contact(id);
  return p && core && core->setFavourite(p->publicKey, on);
}
bool MeshRadio::setTelemetry(uint64_t id, uint8_t bits) {
  Peer* p = contact(id);
  return p && core && core->setTelemetry(p->publicKey, bits);
}
// Backup (docs/backup.md): the node key in MeshCore's export format (the 64-byte private key, hex). A restored key is
// stored for the next start: the running mesh keeps the old one. 1 saved, 0 the same key, -1 invalid, -2 storage.
String MeshRadio::privateKeyText() const {
  auto* self = selfIdentity(core);
  if(!self) return "";
  uint8_t b[96];
  const_cast<mesh::LocalIdentity*>(self)->writeTo(b, 96);
  char out[129];
  mesh::Utils::toHex(out, b, 64);
  memset(b, 0, sizeof b);
  String s(out);
  memset(out, 0, sizeof out);
  return s;
}
int MeshRadio::restoreKey(const String& hex) {
  uint8_t b[96];
  bool hexOk = hex.length() == 128;
  for(unsigned i = 0; hexOk && i < 128; i++) hexOk = isxdigit((unsigned char)hex[i]);
  if(!hexOk || !mesh::Utils::fromHex(b, 64, hex.c_str()) || !mesh::LocalIdentity::validatePrivateKey(b)) {
    memset(b, 0, sizeof b);
    return -1;
  }
  mesh::LocalIdentity id;
  id.readFrom(b, 64);
  id.writeTo(b, 96);
  auto* self = selfIdentity(core);
  int r = 0;
  if(!self || memcmp(self->pub_key, b + 64, 32)) {
    Preferences p;
    r = p.begin("meshmesh-mc", false) && p.putBytes("identity", b, 96) == 96 ? 1 : -2;
    if(r == 1) p.remove("adv_name");
    p.end();
  } // a new key announces itself
  memset(b, 0, sizeof b);
  return r;
}
String MeshRadio::publicKeyText() const {
  auto* self = selfIdentity(core);
  if(!self) return "";
  char out[65];
  mesh::Utils::toHex(out, self->pub_key, 32);
  return out;
}
unsigned MeshRadio::messageLimit(uint64_t destination) const { return channels::isChannel(destination) ? min(151U, unsigned(MAX_TEXT_LEN - strlen(config.name) - 2)) : 151; }
bool MeshRadio::resetPath(uint64_t id) {
  Peer* p = contact(id);
  if(!p || !core || !core->resetPath(p->publicKey)) return false;
  p->pathLength = 255;
  dirty = true;
  return true;
}
bool MeshRadio::removeContact(uint64_t id) {
  Peer* p = contact(id);
  if(!p || !core) return false;
  for(auto& wait : pending)
    if(wait.active && wait.message.destination == id) return false;
  if(!core->forget(p->publicKey)) return false;
  unsigned i = p - peers;
  memmove(peers + i, peers + i + 1, sizeof(Peer) * (peerCount - i - 1));
  peerCount--;
  peers[peerCount] = {};
  dirty = true;
  return true;
}
bool MeshRadio::erasable(const Peer& p) const {
  if(p.favourite || !core || core->engaged(p.id)) return false;
  for(auto& wait : pending)
    if(wait.active && wait.message.destination == p.id) return false;
  return true;
}
unsigned MeshRadio::erasableContacts() const {
  unsigned n = 0;
  for(unsigned i = 0; i < peerCount; i++) n += erasable(peers[i]);
  return n;
}
unsigned MeshRadio::removeAllContacts(unsigned& kept) {
  kept = 0;
  if(!core) return 0;
  core->keepUndo(); // without PSRAM to spare: no undo (undoSeconds() stays 0)
  unsigned removed = 0;
  for(unsigned i = peerCount; i-- > 0;) {
    if(!erasable(peers[i]) || !core->forget(peers[i].publicKey, false)) {
      kept++;
      continue;
    }
    memmove(peers + i, peers + i + 1, sizeof(Peer) * (peerCount - i - 1));
    peerCount--;
    peers[peerCount] = {};
    removed++;
  }
  if(removed) {
    core->saveNow();
    dirty = true;
  } else core->dropUndo();
  return removed;
}
unsigned MeshRadio::undoSeconds() { return core ? core->undoLeft() : 0; }
int MeshRadio::undoErase() {
  int n = core ? core->restoreUndo() : -1;
  if(n >= 0) dirty = true;
  return n;
}
void MeshRadio::begin() {
  nodeId = ESP.getEfuseMac();
  blocklist::begin();
  aliases::begin();
  chatSound::begin();
  loadChannels();
  onair::load();
  onair::sync(channelList, channelCount);
  if(!applyConfig()) {
    restoreHistory();
    return;
  }
  if(config.role != RoleNormal) { // MeshCore repeater or room server: no chat contacts or messages, the same key
    Preferences p;
    mesh::LocalIdentity self;
    bool created, loaded = p.begin("meshmesh-mc", false) && loadIdentity(p, self, created);
    if(loaded) {
      restoreClockFloor(p);
      if(created) config.nameFromKey(self.pub_key);
    }
    p.end();
    if(!loaded || !meshServer.begin(config.role, coreRadio, coreMillis, coreRandom, coreRtc, corePool, coreTables, self)) {
      ready = false;
      event = "MeshCore identity storage error";
    } else {
      nodeId = aliasOf(self.pub_key);
      event = meshServer.room() ? "MeshCore room server ready" : "MeshCore repeater ready";
    }
  } else {
    core = new MeshCoreBackend(*this);
    if(!core->initialize()) {
      ready = false;
      event = "MeshCore identity storage error";
    }
  }
  restoreHistory();
  if(ready && core && core->announce) autoHelloDue = millis() + 3000 + esp_random() % 2000;
}
bool MeshRadio::busy() const { return transmitting || corePool.getOutboundTotal() > 0; }
void MeshRadio::flush() {
  if(core) core->flush();
  onair::flush();
  meshServer.flush();
  if(echoDue) {
    echoDue = millis();
    tickEchoes();
  }
}
void MeshRadio::sleep() {
  if(ready) radio.sleep();
  ready = false;
}
void MeshRadio::cancelPending() {
  for(auto& p : pending)
    if(p.active) {
      status(p.message.id, ChatMessage::Failed);
      p.active = false;
    }
  while(corePool.getOutboundTotal()) {
    auto* packet = corePool.removeOutboundByIdx(0);
    corePool.free(packet);
  }
}
namespace {
uint32_t recalAt = 0;
bool recalFailed = false;
}
bool MeshRadio::applyConfig() {
  if(transmitting) return false;
  cancelPending();
  return startRadio(false);
}
const char* MeshRadio::hold() {
  if(held) return nullptr;
  if(config.role != RoleNormal) return N_("Not in this mode");
  if(!ready) return N_("Radio offline");
  if(busy() || radioIrq) return N_("Sending, one moment");
  held = true;
  return nullptr;
}
void MeshRadio::release() {
  if(!held) return;
  held = false;
  recalAt = millis();
  recalFailed = !startRadio(true);
}
bool MeshRadio::recalibrate() {
  if(transmitting || radioIrq || receiving() || (ready && (radio.getIrqFlags() & irqRxDone))) return false; // not in the middle of a packet
  recalAt = millis();
  recalibrations++;
  recalFailed = !startRadio(true);
  return !recalFailed;
}
bool MeshRadio::startRadio(bool quiet) {
  const RadioProfile r = config.radio();
  uint16_t preamble = r.sf <= 8 ? 32 : 16;
  // RadioLib 8 takes Hz and the TCXO voltage as a member set before begin().
  ConfigLoRa_t lora;
  lora.frequency = uint32_t(lround(double(r.frequency) * 1e6));
  lora.bandwidth = uint32_t(lroundf(r.bandwidth * 1000));
  lora.spreadingFactor = r.sf;
  lora.codingRate = r.cr;
  lora.syncWord = RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE;
  lora.power = config.power;
  lora.preambleLength = preamble;
  radio.tcxoVoltage = pins::radioTcxo > 3.0f ? Voltage3V3 : Voltage1V8;
  radioError = radio.begin(lora);
  if(radioError) {
    delay(150);
    radioError = radio.begin(lora);
  }
  ready = radioError == 0;
  if(ready) {
    // receiving(): preamble, sync word and header (8 symbols + 4.25), and the rest of the longest packet at CR 4/8
    // (the sender's coding rate is in its header).
    float symbolMs = float(1UL << r.sf) / r.bandwidth;
    rxHeaderMs = uint32_t((preamble + 8 + 4.25f) * symbolMs) + 1;
    uint32_t longestMs = radio.getTimeOnAir(MAX_TRANS_UNIT) / 1000;
    rxPayloadMs = (longestMs > rxHeaderMs ? longestMs - rxHeaderMs : 4000) * 8 / constrain(r.cr, 5, 8) + 1;
#if defined(MM_HELTEC_V4)
    extern int heltecFemTx;
    radio.setRfSwitchPins(RADIOLIB_NC, heltecFemTx);
#elif defined(MM_RADIO_SX1262)
    radio.setCurrentLimit(140);
    if(pins::radioRxEn >= 0) radio.setRfSwitchPins(pins::radioRxEn, RADIOLIB_NC);
#else
    static const uint32_t dios[Module::RFSWITCH_MAX_PINS] = {RADIOLIB_LR11X0_DIO5, RADIOLIB_LR11X0_DIO6, RADIOLIB_NC, RADIOLIB_NC, RADIOLIB_NC};
    static const Module::RfSwitchMode_t modes[] = {{LR11x0::MODE_STBY, {LOW, LOW}}, {LR11x0::MODE_RX, {HIGH, LOW}}, {LR11x0::MODE_TX, {HIGH, HIGH}}, {LR11x0::MODE_TX_HP, {LOW, HIGH}}, {LR11x0::MODE_TX_HF, {LOW, LOW}}, {LR11x0::MODE_GNSS, {LOW, LOW}}, {LR11x0::MODE_WIFI, {LOW, LOW}}, END_OF_MODE_TABLE};
    radio.setRfSwitchTable(dios, modes);
#endif
    radio.setRxBoostedGainMode(true);
    radio.setIrqAction(onRadioIrq);
    radioIrq = false;
    radioError = startReceiving();
    ready = radioError == 0;
  }
  if(!quiet || !ready) {
    event = ready ? "MeshCore radio ready" : "Radio error " + String(radioError);
    dirty = true;
  }
  return ready;
}
// An announcement carries our position only when the owner lets adverts carry it (config.posAdvert).
bool MeshRadio::sendHello() { return ready && (core ? core->advertise(config.posAdvert) : meshServer.advertise()); }
bool MeshRadio::sendPosition() {
  if(!config.gps || !hardware.gpsFix()) {
    event = "GPS: waiting for fix";
    dirty = true;
    return false;
  }
  return ready && (core ? core->advertise(true) : meshServer.advertise()); // "Share position": always with it
}
bool MeshRadio::sendMessage(const String& text, uint64_t destination) { return queue(text, destination, false); }
uint32_t MeshRadio::sendGame(const String& text, uint64_t destination) { return channels::isChannel(destination) ? 0 : queue(text, destination, true); }
uint32_t MeshRadio::sendProbe(const String& text, uint64_t channel) { return channels::isChannel(channel) ? queue(text, channel, true, true) : 0; }
bool MeshRadio::sendStamped(const String& text, uint64_t channel, uint32_t stamp) { return channels::isChannel(channel) && queue(text, channel, false, false, stamp); }
uint32_t MeshRadio::queue(const String& text, uint64_t destination, bool game, bool probe, uint32_t stamp) {
  size_t n = text.length();
  if(ready && core && !config.canTransmit()) {
    event = config.area ? "Channel outside the radio area" : "Choose a radio area first";
    dirty = true;
    return false;
  }
  if(!ready || !core || !config.bootCounter || !n || n > messageLimit(destination) || !wire::validUtf8((const uint8_t*)text.c_str(), n) || !destination || destination == nodeId) {
    event = "Message: invalid or radio offline";
    dirty = true;
    return false;
  }
  if(channels::isChannel(destination)) {
    if(channelIndex(destination) < 0) {
      event = "Not a joined channel";
      dirty = true;
      return false;
    }
  } else {
    auto* p = contact(destination);
    if(!p || (p->type != ADV_TYPE_CHAT && p->type != ADV_TYPE_ROOM)) {
      event = "Send advert and discover chat contact first";
      dirty = true;
      return false;
    }
  } // a room takes posts
  Pending* slot = nullptr;
  for(auto& wait : pending)
    if(!wait.active) {
      slot = &wait;
      break;
    }
  if(!slot) {
    event = "Waiting for ACKs";
    dirty = true;
    return false;
  }
  auto& wait = *slot;
  wait = {};
  wait.active = true;
  auto& m = wait.message;
  m.source = nodeId;
  m.destination = destination;
  m.session = config.bootCounter;
  m.id = ++sequence;
  m.timestamp = time(nullptr);
  m.outgoing = true;
  m.status = ChatMessage::Queued;
  strcpy(m.name, config.name);
  strcpy(m.text, text.c_str());
  m.game = game;
  wait.probe = probe;
  wait.scoped = scopeKey(channels::isChannel(destination) ? channelIndex(destination) : -1, wait.scopeKey);
  // An app's time is not reserved: it may be older than our last one, and channels have no replay protection.
  wait.wireTimestamp = stamp ? stamp : coreRtc.getCurrentTimeUnique();
  if(!stamp && !core->reserveStamp(wait.wireTimestamp)) {
    wait.active = false;
    event = "MeshCore timestamp storage error";
    dirty = true;
    return 0;
  }
  if(game) {
    dirty = true;
    return m.id;
  }
  addMessage(m);
  event = channels::isChannel(destination) ? "Queued: broadcast" : "Queued: waiting for delivery";
  return m.id;
}
void MeshRadio::status(uint32_t id, ChatMessage::Status value, bool txError) {
  for(auto& p : pending)
    if(p.message.game && p.message.id == id) {
      if(p.probe) {
        if(value == ChatMessage::Failed) wardrive::probeFailed(id);
        return;
      }
      if(!dicer.delivery(id, value) && !tour::net.delivery(id, value) && !duels.delivery(id, value)) chessNet.delivery(id, value);
      return;
    }
  for(unsigned i = 0; i < historyCount; i++)
    if(history[i].protocol == 2 && history[i].outgoing && history[i].source == nodeId && history[i].session == config.bootCounter && history[i].id == id) {
      if(history[i].status == ChatMessage::Delivered || history[i].status == value) return;
      history[i].status = value;
      notifications::emit(txError ? notifications::TxError : value == ChatMessage::Delivered ? notifications::Confirmed
                                                           : value == ChatMessage::Failed    ? notifications::Unconfirmed
                                                                                             : notifications::Transmitted,
                          history[i]);
      persist(history[i]);
      dirty = true;
      break;
    }
}
// Route of an outgoing message: the current attempt, or the one that got the ACK. Saved with the next status.
// The path: the route of a direct attempt, the one returned with a flood delivery; copies match the attempt's packet.
void MeshRadio::track(const Pending& wait, unsigned attempt, bool delivered, uint8_t pathLen, const uint8_t* path) {
  if(wait.message.game || attempt > 2) return;
  for(unsigned i = 0; i < historyCount; i++) {
    auto& m = history[i];
    if(m.protocol != 2 || !m.outgoing || m.source != nodeId || m.session != config.bootCounter || m.id != wait.message.id) continue;
    m.route = ChatMessage::Route(wait.route[attempt]);
    m.hops = wait.hops[attempt];
    m.tries = attempt + 1;
    if(!delivered) {
      m.packet = wait.hash;
      m.pathLen = 255;
    }
    keepPath(m, pathLen, path);
    // A flood delivery brings the path back with the ACK.
    if(delivered && m.route == ChatMessage::RouteFlood) {
      const Peer* p = contact(m.destination);
      m.hops = p && p->pathLength != 255 ? p->pathLength & 63 : 255;
    }
    dirty = true;
    break;
  }
}
String MeshRadio::routeText(const ChatMessage& m, bool brief) const {
  if(m.protocol != 2 || m.route == ChatMessage::RouteNone || (m.outgoing && (m.status == ChatMessage::Failed || channels::isChannel(m.destination)))) return "";
  String hops = m.hops == 255 ? String() : !m.hops ? String(brief ? tr("direct") : tr("direct"))
                                                   : (brief ? String(m.hops) + tr(" rpt") : String(tr("via ")) + m.hops + tr(" rpt"));
  String s = m.route == ChatMessage::RouteDirect                             ? (hops.length() ? hops : String(tr("routed")))
             : !m.outgoing                                                   ? (hops.length() ? hops : String("flood")) // incoming: how far it came
             : m.status == ChatMessage::Delivered && hops.length() && !brief ? "flood, " + hops
                                                                             : String("flood");
  if(m.outgoing && m.tries > 1) s += m.status == ChatMessage::Delivered ? (brief ? " #" + String(m.tries) : String(tr(" · try ")) + m.tries) : " " + String(m.tries) + "/3";
  return s;
}
void MeshRadio::echo(uint32_t packet, uint8_t pathLen, const uint8_t* path) {
  if(!packet || !mesh::Packet::isValidPathLen(pathLen)) return;
#if MM_WARDRIVE
  wardrive::echo(packet, pathLen, path, lastSnr);
#endif
  notifications::repeatPacket(packet);
  for(unsigned i = 0; i < historyCount; i++) {
    auto& m = history[i];
    if(m.packet != packet) continue;
    if(m.heard < 255) m.heard++;
    if(m.outgoing) notifications::emit(notifications::Repeat, m);
    uint8_t size = (pathLen >> 6) + 1, count = pathLen & 63;
    // The repeater it was heard from: the last hash of the copy; each one listed once, with its first SNR.
    if(count && m.echoes < 4) {
      const uint8_t* last = path + (count - 1) * size;
      bool known = false;
      for(unsigned e = 0; e < m.echoes; e++)
        if(m.echo[e].size == size && !memcmp(m.echo[e].hash, last, size)) known = true;
      if(!known) {
        auto& e = m.echo[m.echoes++];
        memset(e.hash, 0, 3);
        memcpy(e.hash, last, size);
        e.size = size;
        e.snr = int8_t(constrain(lroundf(lastSnr * 4), -128, 127));
      }
    }
    // Copies come in bursts: saved together a few seconds after the last one.
    m.echoSaved = false;
    echoDue = millis() + 5000;
    dirty = true;
    return;
  }
}
static String hexOf(const uint8_t* b, size_t n) {
  static const char d[] = "0123456789ABCDEF";
  String s;
  s.reserve(n * 2);
  for(size_t i = 0; i < n; i++) {
    s += d[b[i] >> 4];
    s += d[b[i] & 15];
  }
  return s;
}
static size_t unhex(const char* s, uint8_t* out, size_t max) {
  size_t n = 0;
  auto v = [](char c) -> int { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                                     : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                                                                            : -1; };
  while(n < max && s[0] && s[1]) {
    int a = v(s[0]), b = v(s[1]);
    if(a < 0 || b < 0) break;
    out[n++] = a << 4 | b;
    s += 2;
  }
  return n;
}
void MeshRadio::pathJson(JsonObject j, const ChatMessage& m) {
  if(m.pathLen != 255) {
    j["path_len"] = m.pathLen;
    j["path"] = hexOf(m.path, min(size_t(((m.pathLen >> 6) + 1) * (m.pathLen & 63)), sizeof(m.path)));
  }
  if(m.signal) {
    j["snr"] = m.snr / 4.0f;
    j["rssi"] = m.rssi;
  }
  if(m.heard) j["heard"] = m.heard;
  if(m.echoes) {
    JsonArray a = j["echoes"].to<JsonArray>();
    for(unsigned i = 0; i < m.echoes; i++) {
      JsonObject e = a.add<JsonObject>();
      e["hash"] = hexOf(m.echo[i].hash, m.echo[i].size);
      e["snr"] = m.echo[i].snr / 4.0f;
    }
  }
}
void MeshRadio::pathRead(JsonObjectConst j, ChatMessage& m) {
  uint8_t len = j["path_len"] | 255;
  if(mesh::Packet::isValidPathLen(len)) {
    m.pathLen = len;
    memset(m.path, 0, sizeof(m.path));
    unhex(j["path"] | "", m.path, sizeof(m.path));
  }
  if(!j["snr"].isNull()) {
    m.signal = true;
    m.snr = int8_t(constrain(lroundf((j["snr"] | 0.0f) * 4), -128, 127));
    m.rssi = j["rssi"] | 0;
  }
  m.heard = max(m.heard, uint8_t(j["heard"] | 0));
  JsonArrayConst a = j["echoes"];
  if(!a.isNull()) {
    m.echoes = 0;
    for(JsonObjectConst e : a) {
      if(m.echoes >= 4) break;
      auto& x = m.echo[m.echoes];
      memset(x.hash, 0, 3);
      x.size = unhex(e["hash"] | "", x.hash, 3);
      if(!x.size) continue;
      x.snr = int8_t(constrain(lroundf((e["snr"] | 0.0f) * 4), -128, 127));
      m.echoes++;
    }
  }
}
void MeshRadio::tickEchoes() {
  if(!echoDue || int32_t(millis() - echoDue) < 0) return;
  echoDue = 0;
  for(unsigned i = 0; i < historyCount; i++)
    if(!history[i].echoSaved) {
      history[i].echoSaved = true;
      persist(history[i]);
    }
}
bool MeshRadio::clockSet() { return time(nullptr) >= 1735689600; }
static uint32_t upSeconds() { return uint32_t(millis() / 1000) + 1; }
// The clock was set: the messages of this boot recorded before it get their time, saved as a later row.
void MeshRadio::stampLate() {
  uint32_t now = time(nullptr), up = upSeconds();
  for(unsigned i = 0; i < historyCount; i++) {
    auto& m = history[i];
    if(!m.uptime || m.timestamp) continue;
    uint32_t ago = up - m.uptime;
    if(ago < now && now - ago >= 1735689600) {
      m.timestamp = now - ago;
      persist(m);
    }
  }
  unstamped = 0;
  dirty = true;
}
// After the last failed attempt a known path is reset: the next message floods and learns a new one.
void MeshRadio::tick() {
  if(unstamped && clockSet()) stampLate();
  tickEchoes();
  compactHistoryTick();
  onair::tick();
  uint32_t now = millis();
  if(recalFailed) {
    if(now - recalAt >= 5000) recalibrate();
    return;
  } // retried until the transceiver answers again
  if(held) return; // the spectrum analyser has the transceiver
  if(ready && !busy() && now - lastRxAt >= 600000 && now - recalAt >= 600000) recalibrate();
  if(!ready) return;
  if(meshServer.running()) {
    meshServer.tick();
    return;
  }
  if(!core) return;
  core->tick();
  remote::tick();
  regions::tick();
  now = millis();
  for(auto& p : pending)
    if(p.active) {
      if(!p.started) {
        if(!busy() && !core->startMessage(p)) {
          p.active = false;
          status(p.message.id, ChatMessage::Failed);
        }
        break;
      }
      if(int32_t(now - p.due) >= 0 && !busy()) {
        if(p.app) {
          p.active = false;
          continue;
        } // the app retries itself
        if(p.attempts >= 3 || channels::isChannel(p.message.destination)) {
          p.active = false;
          status(p.message.id, ChatMessage::Failed);
          if(!p.message.game) event = "No delivery ACK";
          if(!channels::isChannel(p.message.destination)) {
            Peer* c = contact(p.message.destination);
            if(c && c->pathLength != 255) resetPath(c->id);
          }
        } else if(!core->startMessage(p)) {
          p.active = false;
          status(p.message.id, ChatMessage::Failed);
        }
      }
    }
  if(autoHelloDue && int32_t(now - autoHelloDue) >= 0 && !busy()) {
    if(sendHello()) autoHelloDue = 0;
    else autoHelloDue = now + 5000;
  }
}
bool MeshRadio::selfTest() {
  const mesh::LocalIdentity* self = selfIdentity(core);
  if(!self || (core && !core->identitySaved) || !mesh::Utils::selfTestAES()) return false;
  const uint8_t text[] = "MeshCore: Привет";
  uint8_t signature[64];
  self->sign(signature, text, sizeof(text) - 1);
  if(!self->verify(signature, text, sizeof(text) - 1)) return false;
  signature[0] ^= 1;
  if(self->verify(signature, text, sizeof(text) - 1)) return false;
  uint8_t secret[32] = {}, cipher[64], plain[64];
  esp_fill_random(secret, 32);
  int n = mesh::Utils::encryptThenMAC(secret, cipher, text, sizeof(text) - 1);
  int len = mesh::Utils::MACThenDecrypt(secret, plain, cipher, n);
  if(len < int(sizeof(text) - 1) || memcmp(text, plain, sizeof(text) - 1)) return false;
  cipher[n - 1] ^= 1;
  if(mesh::Utils::MACThenDecrypt(secret, plain, cipher, n)) return false;
  SHA256 hmac;
  hmac.resetHMAC(secret, 32);
  hmac.update(cipher + 2, n - 3);
  hmac.finalizeHMAC(secret, 32, cipher, 2);
  if(mesh::Utils::MACThenDecrypt(secret, plain, cipher, n - 1)) return false;
  return wire::validUtf8(text, sizeof(text) - 1);
}
String MeshRadio::diagnosticFrame() const {
  String result;
  result.reserve(lastFrameSize * 2);
  char hex[3];
  for(size_t i = 0; i < lastFrameSize; i++) {
    snprintf(hex, 3, "%02x", lastFrame[i]);
    result += hex;
  }
  return result;
}
// Channels: Public first, then the joined ones from NVS (name and key; the ID follows from the key).
namespace {
// Only the joined channels are stored (NVS is small and shared with Wi-Fi, Bluetooth and the contacts):
// version, count, 8 bytes of SHA-256 of the list, then name and key of each.
struct SavedChannel {
  char name[channels::NameBytes + 1];
  uint8_t secret[16];
};
struct ChannelHead {
  uint8_t version = 2, count = 0, hash[8] = {};
};
// Channel regions (0.15.0) in a record of their own, so an older firmware still reads the list: the channel ID
// (Public: ALL) and its region, for the channels with one.
struct SavedRegion {
  uint64_t id;
  char region[31];
};
constexpr size_t RegionBytes = sizeof(channels::Channel::region);
}
// A stored region: "*" or a valid name; anything else reads as "" (the default).
static void storedRegion(char* dest, const char* raw) {
  char r[RegionBytes];
  memcpy(r, raw, sizeof(r));
  r[sizeof(r) - 1] = 0;
  strcpy(dest, !strcmp(r, regions::Unscoped) || regions::normalize(r) == r ? r : "");
}
void MeshRadio::loadChannels() {
  channelCount = 1;
  channelList[0] = {};
  strcpy(channelList[0].name, "Public");
  memcpy(channelList[0].secret, channels::publicSecret, 16);
  channelList[0].id = wire::Broadcast;
  Preferences p;
  if(!p.begin("meshmesh-mc", true)) {
    channelPolicy::load();
    return;
  }
  size_t n = p.getBytesLength("channels");
  uint8_t bytes[sizeof(ChannelHead) + sizeof(SavedChannel) * (channels::Max - 1)];
  if(n >= sizeof(ChannelHead) && n <= sizeof(bytes) && p.getBytes("channels", bytes, n) == n) {
    ChannelHead head;
    memcpy(&head, bytes, sizeof(head));
    uint8_t digest[8];
    size_t body = n - sizeof(head);
    mesh::Utils::sha256(digest, 8, bytes + sizeof(head), body);
    if(head.version == 2 && head.count < channels::Max && body == head.count * sizeof(SavedChannel) && !memcmp(digest, head.hash, 8))
      for(unsigned i = 0; i < head.count; i++) {
        SavedChannel saved;
        memcpy(&saved, bytes + sizeof(head) + i * sizeof(saved), sizeof(saved));
        saved.name[channels::NameBytes] = 0;
        if(!channels::validName(saved.name) || channels::isPublic(saved.secret) || channel(channels::idOf(saved.secret))) continue;
        auto& c = channelList[channelCount++];
        c = {};
        strcpy(c.name, saved.name);
        memcpy(c.secret, saved.secret, 16);
        c.id = channels::idOf(c.secret);
      }
    memset(bytes, 0, sizeof(bytes));
  }
  SavedRegion r[channels::Max];
  n = p.getBytesLength("ch_regions");
  if(n && n <= sizeof(r) && n % sizeof(SavedRegion) == 0 && p.getBytes("ch_regions", r, n) == n)
    for(size_t i = 0; i < n / sizeof(SavedRegion); i++) {
      int k = channelIndex(r[i].id);
      if(k >= 0) storedRegion(channelList[k].region, r[i].region);
    }
  p.end();
  channelPolicy::load();
}
bool MeshRadio::saveChannels() {
  uint8_t bytes[sizeof(ChannelHead) + sizeof(SavedChannel) * (channels::Max - 1)] = {};
  ChannelHead head;
  head.count = channelCount - 1;
  for(unsigned i = 1; i < channelCount; i++) {
    SavedChannel saved = {};
    strlcpy(saved.name, channelList[i].name, sizeof(saved.name));
    memcpy(saved.secret, channelList[i].secret, 16);
    memcpy(bytes + sizeof(head) + (i - 1) * sizeof(saved), &saved, sizeof(saved));
  }
  size_t body = head.count * sizeof(SavedChannel);
  mesh::Utils::sha256(head.hash, 8, bytes + sizeof(head), body);
  memcpy(bytes, &head, sizeof(head));
  SavedRegion r[channels::Max] = {};
  unsigned regionCount = 0;
  for(unsigned i = 0; i < channelCount; i++)
    if(channelList[i].region[0]) {
      r[regionCount].id = channelList[i].id;
      strlcpy(r[regionCount].region, channelList[i].region, RegionBytes);
      regionCount++;
    }
  Preferences p;
  bool saved = p.begin("meshmesh-mc", false) && p.putBytes("channels", bytes, sizeof(head) + body) == sizeof(head) + body;
  if(saved) saved = regionCount ? p.putBytes("ch_regions", r, regionCount * sizeof(SavedRegion)) == regionCount * sizeof(SavedRegion) : (!p.isKey("ch_regions") || p.remove("ch_regions"));
  p.end();
  memset(bytes, 0, sizeof(bytes));
  return saved;
}
bool MeshRadio::setChannelRegion(uint64_t id, const String& raw) {
  int i = channelIndex(id);
  if(i < 0) return false;
  String r = raw;
  r.trim();
  if(r.length() && r != regions::Unscoped) {
    r = regions::normalize(r);
    if(!r.length()) return false;
  }
  char old[RegionBytes];
  strcpy(old, channelList[i].region);
  strlcpy(channelList[i].region, r.c_str(), RegionBytes);
  if(!saveChannels()) {
    strcpy(channelList[i].region, old);
    return false;
  }
  event = "Channel region: " + String(channelList[i].name) + " " + (r.length() ? r : String("default"));
  dirty = true;
  return true;
}
bool MeshRadio::scopeKey(int channel, uint8_t key[16]) const {
  int app = appLink::scope(key);
  if(app) return app == 2; // the companion app's choice while it is linked
  const char* r = channel >= 0 && channel < int(channelCount) ? channelList[channel].region : "";
  if(!strcmp(r, regions::Unscoped)) return false;
  if(r[0]) {
    regions::keyOf(r, key);
    return true;
  }
  if(!config.region[0]) return false;
  memcpy(key, config.regionKey, 16);
  return true;
}
bool MeshRadio::sending(uint64_t id) const {
  for(auto& wait : pending)
    if(wait.active && wait.message.destination == id) return true;
  return false;
}
const channels::Channel* MeshRadio::channel(uint64_t id) const {
  int i = channelIndex(id);
  return i < 0 ? nullptr : &channelList[i];
}
int MeshRadio::channelIndex(uint64_t id) const {
  for(unsigned i = 0; i < channelCount; i++)
    if(channelList[i].id == id) return i;
  return -1;
}
MeshRadio::ChannelResult MeshRadio::addChannel(const String& name, const uint8_t secret[16], uint64_t* id) {
  uint64_t key = channels::idOf(secret);
  if(id) *id = key;
  if(channel(key)) return ChannelExists;
  if(!core) return ChannelUnavailable;
  if(!channels::validName(name)) return ChannelBadName;
  if(channelCount >= channels::Max) return ChannelFull;
  auto& c = channelList[channelCount++];
  c = {};
  strlcpy(c.name, name.c_str(), sizeof(c.name));
  memcpy(c.secret, secret, 16);
  c.id = key;
  if(!saveChannels()) {
    channelCount--;
    channelList[channelCount] = {};
    return ChannelStorage;
  }
  core->syncChannels();
  onair::joined(secret);
  event = "Channel added: " + name;
  dirty = true;
  return ChannelAdded;
}
MeshRadio::ChannelResult MeshRadio::joinHashtag(const String& raw, uint64_t* id) {
  String tag = channels::hashtag(raw);
  if(!tag.length()) return ChannelBadName;
  uint8_t key[16];
  channels::hashtagSecret(tag, key);
  return addChannel(tag, key, id);
}
MeshRadio::ChannelResult MeshRadio::joinLink(const String& text, uint64_t* id) {
  String name, region;
  uint8_t key[16];
  if(!channels::parseLink(text, name, key, &region)) return ChannelBadLink;
  // Public keeps its name; any other name is the sender's choice. A newly joined channel takes the link's region.
  uint64_t added;
  ChannelResult r = addChannel(channels::isPublic(key) ? String("Public") : name, key, &added);
  if(id) *id = added;
  if(r == ChannelAdded && regions::normalize(region).length()) setChannelRegion(added, region);
  return r;
}
MeshRadio::ChannelResult MeshRadio::createChannel(const String& name, uint64_t* id) {
  if(!channels::validName(name)) return ChannelBadName;
  uint8_t key[16];
  do esp_fill_random(key, 16);
  while(channels::isPublic(key));
  ChannelResult r = addChannel(name, key, id);
  memset(key, 0, 16);
  return r;
}
bool MeshRadio::removeChannel(uint64_t id) {
  int i = channelIndex(id);
  if(i <= 0 || !core || sending(id)) return false;
  channels::Channel old = channelList[i];
  memmove(channelList + i, channelList + i + 1, sizeof(channels::Channel) * (channelCount - i - 1));
  channelCount--;
  channelList[channelCount] = {};
  if(!saveChannels()) {
    memmove(channelList + i + 1, channelList + i, sizeof(channels::Channel) * (channelCount - i));
    channelList[i] = old;
    channelCount++;
    return false;
  }
  core->syncChannels();
  channelPolicy::save();
  onair::sync(channelList, channelCount);
  event = "Channel removed: " + String(old.name);
  dirty = true;
  return true;
}
bool MeshRadio::sendInvite(uint64_t contact, uint64_t id) {
  const channels::Channel* c = channel(id);
  if(!c || channels::isChannel(contact)) return false;
  String link = channels::link(*c);
  if(link.length() > messageLimit(contact)) link = channels::link(*c, true);
  if(link.length() > messageLimit(contact)) {
    event = "Channel name too long for an invitation";
    dirty = true;
    return false;
  }
  return sendMessage(link, contact);
}
static_assert(MAX_GROUP_CHANNELS >= channels::Max, "MAX_GROUP_CHANNELS in platformio.ini holds channels::Max");

#include "mesh/Companion.inc"
#include "mesh/Remote.inc"
#include "mesh/RegionSearch.inc"
