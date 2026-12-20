// The companion check's host program (tests/companion/build.sh): the real MeshRadio (src/mesh/MeshRadio.cpp with
// Companion.inc) and MeshCore core as the chat node, with stand-ins below for what it calls on the board.
//
// stdin, a line each:   frame HEX   one frame from the app (USB);  wait MS   time passes, MeshRadio runs
// stdout, a line each:  OK FRAME FRAME ...   the frames the node sends back (hex, in order; none: "OK")
// hear N TEXT   a post by "Linda" in the channel at place N arrives by radio; the frames are those for the app
// policy N JSON   the channel's policy, as USB "channel do" sets it: "policy OK ..." or "policy ERR ..."
// reload   the channels and policies are read from the storage again, as at a start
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
#include <RadioLib.h>
#include <iostream>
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
int main() {
  config.role = RoleNormal;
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
