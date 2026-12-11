#pragma once
#include <Arduino.h>
// Repeaters and rooms of the mesh from this node's screen and web page (src/mesh/Remote.inc in MeshRadio.cpp): login,
// status, CLI commands and path trace, as the MeshCore apps do. Room posts arrive in the chat history as the
// room's conversation; posting is an ordinary message to the room. Passwords that logged in are kept
// (/meshmesh/remote.bin) and used again; an empty password is the guest login.
namespace remote {
enum State : uint8_t { Idle,
                       Waiting,
                       Done,
                       Refused,
                       Silent }; // Refused: login only (a wrong password gets no answer: Silent)
struct Session {
  uint64_t id = 0;
  State login = Idle, status = Idle, command = Idle;
  bool admin = false;
  bool readOnly = false; // a room let us in to read only: its password (the guest password) lets us post
  // A login without an answer: a wrong password gets none, nor does a guest where the server lets no guest in, and
  // neither can be told from a lost packet. nearby: the server was heard (an advert, a direct ACK) in the last
  // HeardRecentlyMs when the login timed out, so a password is the likely cause.
  bool nearby = false;
  uint32_t loginAt = 0, statusAt = 0, commandAt = 0, due = 0;
  // The last status: battery mV, uptime s, packets, airtime s, queue, noise floor and last RSSI dBm, SNR x4, room posts.
  uint16_t battery = 0, queue = 0, posted = 0;
  int16_t noise = 0, rssi = 0, snr = 0;
  uint32_t uptime = 0, received = 0, sent = 0, airtime = 0;
  bool room = false;
  char reply[3][81] = {};
  uint8_t replies = 0; // the last CLI replies, newest first
  char password[16] = {}; // the one tried last: saved when the login succeeds
  uint8_t statusTries = 0; // a lost status answer is asked once more, as the MeshCore apps do
};
// A path trace through the repeaters of the route and back: each hop's 1-byte hash and the SNR it heard (x4);
// the last value is this node's reception.
struct Trace {
  uint64_t id = 0;
  State state = Idle;
  uint32_t at = 0, tag = 0, due = 0;
  uint8_t hops = 0, hashes[16] = {};
  int8_t snr[17] = {};
};
// Homing on a repeater (the radar): a zero-hop trace naming only its 2-byte hash. A repeater in range that forwards
// appends the SNR it heard us at and sends it out again; we measure that retransmission. One short packet each way,
// no login, nothing of our identity in it. Firmware older than MeshCore 1.11 compares the first byte only and still
// answers. Another repeater in range with the same 2-byte hash would answer too: the first answer counts.
struct Ping {
  uint64_t id = 0;
  State state = Idle;
  uint32_t tag = 0, at = 0, due = 0, air = 0; // air: our packet's estimated time on air, ms
  uint32_t answeredAt = 0;
  int8_t heardUs = 0, snr = 0; // x4: the repeater's SNR of our packet, ours of its retransmission
  int16_t rssi = 0;            // ours of its retransmission
};
extern Ping ping;
bool pingable(uint64_t id); // a repeater contact
bool pingRepeater(uint64_t id);
constexpr unsigned MaxSessions = 3;
extern Session sessions[MaxSessions];
extern Trace trace;
Session* find(uint64_t id);
bool login(uint64_t id, const String& password, bool useSaved = true); // useSaved: an empty password takes the saved one
bool status(uint64_t id);
bool command(uint64_t id, const String& line); // admin only
bool traceTo(uint64_t id);
bool traceable(uint64_t id); // a route through repeaters, or a repeater itself
bool saved(uint64_t id);     // a password that logged in is kept
bool readOnly(uint64_t id);  // logged in to a room that lets us read but not post
constexpr uint32_t HeardRecentlyMs = 30 * 60000UL;
// Why a login got no answer, a guess: Password (none tried, the server was heard lately), WrongPassword (one tried,
// heard lately), Unreachable (not heard lately: distance as likely as a password); Answered when it did answer.
enum NoAnswer : uint8_t { Answered,
                          Password,
                          WrongPassword,
                          Unreachable };
NoAnswer noAnswer(const Session& s);
// A room login came back read only, or a login got no answer from a server heard lately: the screen asks for the
// password when it shows that server.
extern uint64_t passwordFor;
extern uint32_t passwordAsks;
void tick();                 // answers that do not come
String json();               // "remote" over USB and the web page
String usbCommand(const String& line); // "remote ..." USB commands
}
