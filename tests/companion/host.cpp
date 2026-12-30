// The companion check's host program (tests/companion/build.sh): the real MeshRadio (src/mesh/MeshRadio.cpp with
// Companion.inc) and MeshCore core as the chat node, with stand-ins below for what it calls on the board.
//
// stdin, a line each:   frame HEX   one frame from the app (USB);  wait MS   time passes, MeshRadio runs
// stdout, a line each:  OK FRAME FRAME ...   the frames the node sends back (hex, in order; none: "OK")
// hear N TEXT   a post by "Linda" in the channel at place N arrives by radio; the frames are those for the app
// repeat   the last packet sent is heard again, as from a repeater; the frames are those for the app
// damaged   a packet with a damaged header reaches the transceiver
// relay N   N posts of another node heard with relaying on: "relay SENT MOMENTS MAX", the packets relayed, the different
// delays before them and the longest one in thousandths of the packet's airtime
// stamp N   "stamp TIME": the time in the last packet sent, a post in the channel at place N
// policy N JSON   the channel's policy, as USB "channel do" sets it: "policy OK ..." or "policy ERR ..."
// reload   the channels and policies are read from the storage again, as at a start
// advert TYPE N   an advert by node N (its key and name "nN" follow from N) of MeshCore type TYPE arrives by radio
// answer N HOPS PATH   repeater N, a saved contact not heard yet, answers a request over HOPS repeaters (PATH 1: inside
// a path return, as to a flooded request): "answer HEARD HOPS" as the contact has them, before and after,
// then whether it is near: now, after 23 h, after 25 h
// erase   "Erase all but favourites": "erase REMOVED KEPT"
// contact N   "contact 1 COUNT" when node N is in the contacts, else "contact 0 COUNT"; COUNT: contacts in all
// and "messages N": the messages in the history,
// and "sent N": packets the transceiver sent so far, "settings JSON;...": what the app asked of applySettings.
#include "core/App.h"
#include "core/Config.h"
#include "core/Power.h"
#include "hw/Hardware.h"
#include "mesh/MeshRadio.h"
#include "mesh/MeshServer.h"
#include "mesh/Companion.h"
#include "mesh/ChannelPolicy.h"
#include "games/chess/ChessNet.h"
#include "games/chess/ChessSync.h"
#include "games/chess/ChessTour.h"
#include "games/duel/Duel.h"
#include "games/dice/Dice.h"
#include "apps/Wardrive.h"
#include "ui/Emoji.h"
#include <Ed25519.h>
#include <Packet.h>
#include <Utils.h>
#include <helpers/AdvertDataHelpers.h>
#include <RadioLib.h>
#include <iostream>
#include <set>
#include <string>

// The board.
static uint32_t now = 100000;
uint32_t millis() { return now; }
Config config;
Hardware hardware;
EspShim ESP;
SPIClass SPI;
void powerRadioIrq() {}
uint32_t blePin() { return 123456; }
bool Config::canTransmit() const { return true; }
void Config::nameFromKey(const uint8_t*) {}
bool Config::save() { return true; }
// Settings and commands: kept for the check to read, answered as on the board when they are well formed.
static std::string settingsAsked;
String applySettings(JsonObjectConst v) {
  String s;
  serializeJson(v, s);
  settingsAsked += std::string(s.c_str()) + ";";
  return "OK settings saved";
}
String executeCommand(const String& line) { return line.startsWith("identity set ") ? "ERR identity: test" : "OK"; }
int emoji::find(uint32_t) { return -1; }
// The server roles: never started in the normal role.
MeshServer meshServer;
bool MeshServer::begin(uint8_t, mesh::Radio&, mesh::MillisecondClock&, mesh::RNG&, mesh::RTCClock&, mesh::PacketManager&, mesh::MeshTables&, const mesh::LocalIdentity&) { return false; }
bool MeshServer::room() const { return false; }
void MeshServer::tick() {}
void MeshServer::flush() {}
bool MeshServer::advertise(bool) { return false; }
const mesh::LocalIdentity* MeshServer::identity() const { return nullptr; }
// Games and wardriving: no direct message here is theirs.
ChessNet chessNet;
bool ChessNet::receive(uint64_t, const char*, const char*) { return false; }
void ChessNet::delivery(uint32_t, uint8_t) {}
DuelNet duels;
bool DuelNet::receive(uint64_t, const char*, const char*) { return false; }
bool DuelNet::delivery(uint32_t, uint8_t) { return false; }
bool DuelNet::playsWith(uint64_t) const { return false; }
namespace tour {
Net net;
bool Net::receive(uint64_t, const char*, const char*) { return false; }
bool Net::delivery(uint32_t, uint8_t) { return false; }
}
namespace ledger {
Ledger exchange;
bool Ledger::receive(uint64_t, const char*, const char*) { return false; }
}
dice::Dicer dicer;
namespace dice {
bool Dicer::receive(uint64_t, const char*, const char*) { return false; }
bool Dicer::delivery(uint32_t, uint8_t) { return false; }
}
namespace wardrive {
bool running() { return false; }
void heard(uint32_t, uint8_t, bool, uint8_t, const uint8_t*, const uint8_t*, size_t, float, float) {}
void echo(uint32_t, uint8_t, const uint8_t*, float) {}
void probeSent(uint32_t, uint32_t) {}
void probeFailed(uint32_t) {}
}
bool Ed25519::verify(const uint8_t*, const uint8_t*, const void*, size_t) { return true; }

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                                               : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                                                      : -1; }
static void run(uint32_t ms) {
  for(uint32_t t = 0; t < ms; t += 10) {
    now += 10;
    meshRadio.tick();
  }
}
// A channel post as another node's radio sends it: flood, no repeaters yet.
static void hear(const channels::Channel& c, const std::string& text) {
  static uint32_t stamp = 1800000000;
  uint8_t secret[PUB_KEY_SIZE] = {}, plain[5 + 160] = {}, packet[MAX_TRANS_UNIT] = {(PAYLOAD_TYPE_GRP_TXT << PH_TYPE_SHIFT) | ROUTE_TYPE_FLOOD, 0, channels::hashOf(c.secret)};
  memcpy(secret, c.secret, 16);
  stamp++;
  memcpy(plain, &stamp, 4);
  std::string post = "Linda: " + text;
  post.copy((char*)plain + 5, 150);
  int n = mesh::Utils::encryptThenMAC(secret, packet + 3, plain, 5 + std::min(post.size(), size_t(150)));
  meshRadio.radio.hear(std::string((const char*)packet, 3 + n));
}
// An advert as another node sends it: flood, no repeaters (signatures pass: Ed25519::verify above).
static void advert(uint8_t type, unsigned n) {
  static uint32_t stamp = 1800000000;
  uint8_t packet[MAX_TRANS_UNIT] = {(PAYLOAD_TYPE_ADVERT << PH_TYPE_SHIFT) | ROUTE_TYPE_FLOOD, 0};
  size_t at = 2;
  for(int i = 0; i < PUB_KEY_SIZE; i++) packet[at++] = uint8_t(n * 31 + i * 7 + (n >> 8) * 13 + 1);
  stamp++;
  memcpy(packet + at, &stamp, 4);
  at += 4 + SIGNATURE_SIZE;
  packet[at++] = type | ADV_NAME_MASK;
  at += snprintf((char*)packet + at, 16, "n%u", n);
  meshRadio.radio.hear(std::string((const char*)packet, at));
}
static void answer(unsigned n, unsigned hops, bool inPath) {
  uint8_t key[PUB_KEY_SIZE], own[64], secret[PUB_KEY_SIZE], plain[48] = {}, packet[MAX_TRANS_UNIT] = {};
  for(int i = 0; i < PUB_KEY_SIZE; i++) key[i] = uint8_t(n * 31 + i * 7 + (n >> 8) * 13 + 1);
  char name[16];
  snprintf(name, sizeof name, "n%u", n);
  meshRadio.learnContact(key, name, ADV_TYPE_REPEATER);
  Peer* p = nullptr;
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(!memcmp(meshRadio.peers[i].publicKey, key, sizeof key)) p = &meshRadio.peers[i];
  if(!p) {
    printf("answer: no contact\n");
    return;
  }
  printf("answer %d %u", p->heard, p->hops);
  mesh::LocalIdentity self;
  mesh::Utils::fromHex(own, sizeof own, meshRadio.privateKeyText().c_str());
  self.readFrom(own, sizeof own);
  self.calcSharedSecret(secret, key);
  size_t at = 0;
  packet[at++] = (inPath ? PAYLOAD_TYPE_PATH : PAYLOAD_TYPE_RESPONSE) << PH_TYPE_SHIFT | ROUTE_TYPE_FLOOD;
  packet[at++] = uint8_t(hops);
  for(unsigned i = 0; i < hops; i++) packet[at++] = uint8_t(0xA0 + i);
  packet[at++] = self.pub_key[0];
  packet[at++] = key[0];
  size_t len = 0;
  if(inPath) {
    plain[len++] = 0; // the path to it: none
    plain[len++] = PAYLOAD_TYPE_RESPONSE;
  }
  plain[len] = uint8_t(n); // a tag nothing waits for
  len += 32;
  at += mesh::Utils::encryptThenMAC(secret, packet + at, plain, len);
  meshRadio.radio.hear(std::string((const char*)packet, at));
  run(500);
  printf(" %d %u %d%d%d\n", p->heard, p->hops, p->near(now), p->near(now + 23 * 3600000), p->near(now + 25 * 3600000));
}
static bool known(unsigned n) {
  char name[16];
  snprintf(name, sizeof name, "n%u", n);
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(!strcmp(meshRadio.peers[i].name, name)) return true;
  return false;
}
int main() {
  config.role = RoleNormal;
  config.bootCounter = 1; // without a boot number the node refuses to send its own messages
  hardware.fsOk = true;
  meshRadio.begin();
  run(100);
  std::string line;
  while(std::getline(std::cin, line)) {
    if(line.rfind("frame ", 0) == 0) {
      std::string h = line.substr(6);
      uint8_t frame[1024];
      size_t n = 0;
      for(size_t i = 0; i + 1 < h.size() && n < sizeof frame; i += 2) {
        int a = hex(h[i]), b = hex(h[i + 1]);
        if(a < 0 || b < 0) break;
        frame[n++] = uint8_t(a << 4 | b);
      }
      companion::command(frame, n, companion::LinkUsb);
      run(20);
    } else if(line.rfind("wait ", 0) == 0) {
      run(uint32_t(atol(line.c_str() + 5)));
    } else if(line.rfind("hear ", 0) == 0) {
      hear(meshRadio.channelList[atoi(line.c_str() + 5)], line.substr(7));
      run(500);
    } else if(line == "repeat" && !radiolibSent().empty()) {
      meshRadio.radio.hear(std::string(radiolibSent().back()));
      run(500);
    } else if(line == "damaged") {
      meshRadio.radio.hearDamagedHeader();
      run(100);
    } else if(line.rfind("relay ", 0) == 0) {
      bool relay = config.relay;
      config.relay = true;
      std::set<uint32_t> moments;
      size_t relayed = 0;
      uint32_t longest = 0;
      for(int i = atoi(line.c_str() + 6); i > 0; i--) {
        run(5000); // what the node sends by itself goes out first
        size_t sent = radiolibSent().size();
        hear(meshRadio.channelList[0], "relay this");
        uint32_t at = now;
        for(int t = 0; t < 500 && radiolibSent().size() == sent; t++) run(10);
        relayed += radiolibSent().size() - sent;
        moments.insert(now - at);
        longest = std::max(longest, (now - at) * 1000 / (meshRadio.radio.getTimeOnAir(radiolibSent().back().size()) / 1000));
      }
      config.relay = relay;
      printf("relay %zu %zu %u\n", relayed, moments.size(), longest);
      uint8_t f[companion::MaxFrame];
      while(companion::next(f, companion::LinkUsb)) {}
      fflush(stdout);
      continue;
    } else if(line.rfind("stamp ", 0) == 0 && !radiolibSent().empty()) {
      const std::string& p = radiolibSent().back();
      uint8_t secret[PUB_KEY_SIZE] = {}, plain[MAX_TRANS_UNIT] = {};
      memcpy(secret, meshRadio.channelList[atoi(line.c_str() + 6)].secret, 16);
      int n = p.size() > 3 ? mesh::Utils::MACThenDecrypt(secret, plain, (const uint8_t*)p.data() + 3, int(p.size()) - 3) : 0;
      uint32_t stamp = 0;
      if(n >= 4) memcpy(&stamp, plain, 4);
      printf("stamp %u\n", stamp);
      fflush(stdout);
      continue;
    } else if(line.rfind("policy ", 0) == 0) {
      JsonDocument d;
      deserializeJson(d, line.c_str() + 9);
      printf("policy %s\n", channelPolicy::set(meshRadio.channelList[atoi(line.c_str() + 7)].id, d.as<JsonObjectConst>()).c_str());
      fflush(stdout);
      continue;
    } else if(line == "reload") {
      for(auto& c : meshRadio.channelList) c.policy = {};
      channelPolicy::load();
      printf("reload\n");
      fflush(stdout);
      continue;
    } else if(line.rfind("advert ", 0) == 0) {
      unsigned type = 0, n = 0;
      sscanf(line.c_str() + 7, "%u %u", &type, &n);
      advert(uint8_t(type), n);
      run(1100); // the protection marks are refreshed every 5 s at most: adverts come far apart on the air
    } else if(line.rfind("answer ", 0) == 0) {
      unsigned n = 0, hops = 0, inPath = 0;
      sscanf(line.c_str() + 7, "%u %u %u", &n, &hops, &inPath);
      answer(n, hops, inPath);
      uint8_t f[companion::MaxFrame];
      while(companion::next(f, companion::LinkUsb)) {}
      fflush(stdout);
      continue;
    } else if(line == "erase") {
      unsigned kept, removed = meshRadio.removeAllContacts(kept);
      printf("erase %u %u\n", removed, kept);
      fflush(stdout);
      continue;
    } else if(line.rfind("contact ", 0) == 0) {
      printf("contact %d %u\n", known(unsigned(atol(line.c_str() + 8))), meshRadio.peerCount);
      fflush(stdout);
      continue;
    } else if(line == "messages") {
      printf("messages %u\n", unsigned(meshRadio.historyCount));
      fflush(stdout);
      continue;
    } else if(line == "sent") {
      printf("sent %zu\n", radiolibSent().size());
      fflush(stdout);
      continue;
    } else if(line == "settings") {
      printf("settings %s\n", settingsAsked.c_str());
      settingsAsked.clear();
      fflush(stdout);
      continue;
    } else {
      printf("ERR frame HEX|wait MS|sent|settings\n");
      fflush(stdout);
      continue;
    }
    std::string out = "OK";
    uint8_t f[companion::MaxFrame];
    while(size_t k = companion::next(f, companion::LinkUsb)) {
      out += ' ';
      for(size_t i = 0; i < k; i++) {
        char b[3];
        snprintf(b, sizeof b, "%02x", f[i]);
        out += b;
      }
    }
    printf("%s\n", out.c_str());
    fflush(stdout);
  }
  return 0;
}
