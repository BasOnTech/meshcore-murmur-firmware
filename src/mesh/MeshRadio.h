#pragma once
#include <Arduino.h>
// RadioLib warns (#warning) against its debug output over native USB CDC (the Heltec); that output is off.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcpp"
#include <RadioLib.h>
#pragma GCC diagnostic pop
#include <ArduinoJson.h>
#include "core/Wire.h"
#include "hw/Board.h"
#include "hw/BoardPins.h"
#include "mesh/Channels.h"
#include "core/Config.h"
#if defined(MM_RADIO_SX1262)
using DeviceRadio = SX1262;
#else
using DeviceRadio = LR1110;
#endif
// The contacts kept (platformio.ini sets it for MeshCore too); the UI preview builds without the flag.
#ifndef MAX_CONTACTS
#define MAX_CONTACTS 192
#endif
class MeshCoreBackend;
class MeshCoreRadioAdapter;
struct CompanionCore;
struct RemoteAccess;
struct RegionAccess;
// The message history (mesh/History.cpp): every conversation (a channel, or a direct chat with one node) keeps
// up to HistoryPerChat messages of its own, never pushed out by another conversation's traffic; the board has
// room for MM_HISTORY_CHATS full conversations. When that room is full, the direct chat whose messages are
// oldest gives up its oldest one; channels (8 x 64 always fit) only replace their own.
#if !defined(MM_HISTORY_CHATS)
#if defined(MM_COMPACT)
#define MM_HISTORY_CHATS 24 // 1536 messages, 0.44 MB of PSRAM
#else
#define MM_HISTORY_CHATS 48 // 3072 messages, 0.88 MB of PSRAM
#endif
#endif
struct ChatMessage {
  uint64_t source = 0, destination = wire::Broadcast;
  uint32_t session = 0, id = 0, timestamp = 0;
  char name[25] = {}, text[161] = {};
  bool outgoing = false;
  uint8_t protocol = 2; // 1: archived MM/1; 2: MeshCore
  bool game = false;    // a chess command: sent like a message, kept out of the chat history
  enum Status : uint8_t { Received,
                          Queued,
                          Sent,
                          Delivered,
                          Failed } status = Received;
  // How it travelled: outgoing - the current attempt, then the one that got the ACK; incoming - the received packet.
  // Flood hops of a delivered message are those of the path returned with the ACK. 255: not known.
  enum Route : uint8_t { RouteNone,
                         RouteDirect,
                         RouteFlood } route = RouteNone;
  uint8_t hops = 255, tries = 0;
  // The path (MeshCore path_len: hash size in the top bits, count below; 255: not kept): incoming flood - the
  // repeaters from the sender to us; outgoing direct - the route used; delivered flood - the route returned.
  // Hashes beyond 24 bytes are not kept.
  uint8_t pathLen = 255, path[24] = {};
  // Incoming: the packet as heard (SNR in quarter dB). heard: copies of the packet heard - incoming: all of them,
  // outgoing: repeaters passing our flood packet on; echo: the last repeater of each copy (other ones, up to 4).
  bool signal = false;
  int8_t snr = 0;
  int16_t rssi = 0;
  uint8_t heard = 0, echoes = 0;
  struct Echo {
    uint8_t hash[3], size;
    int8_t snr;
  } echo[4] = {};
  uint32_t packet = 0; // RAM only: the start of the MeshCore packet hash, to match the copies; 0: none
  bool echoSaved = true; // RAM only: a copy heard since it was last saved
  // RAM only. uptime: the second of this boot it was recorded in while the clock was not set (timestamp 0);
  // the time is filled in when the clock is set. seen: an incoming one read on the screen.
  uint32_t uptime = 0;
  bool seen = false;
};
// A channel heard on air that this node has not joined: its hash byte and, when a common or probed
// hashtag opened one of its packets, that name.
struct HeardChannel {
  static constexpr unsigned Samples = 3;
  uint8_t hash = 0;
  uint16_t packets = 0;
  uint32_t at = 0;
  char name[channels::NameBytes + 1] = {};
  struct Sample {
    uint8_t length = 0, data[184] = {};
    bool datagram = false;
  } samples[Samples]; // its last packets, for names learned or typed later
};
struct Peer {
  uint64_t id = 0;
  char name[25] = {};
  uint32_t seen = 0;
  float rssi = 0, snr = 0, latitude = 0, longitude = 0;
  uint8_t hops = 0;
  bool position = false, heard = false;
  uint8_t publicKey[32] = {}, type = 0, pathLength = 255;
  uint8_t telemetry = 0; // what this contact may ask of our telemetry (MeshRadio::Telemetry*); 0: nothing, the default
  bool favourite = false; // starred by the owner: listed first, never overwritten by a new node, kept by "Erase all"
  int8_t trend = 0;       // the signal since the previous reception over as many hops: 1 better, -1 worse, 0 steady or not comparable
};
class MeshRadio {
 public:
  DeviceRadio radio;
  bool ready = false;
  int16_t radioError = 0;
  uint64_t nodeId = 0;
  uint32_t networkId = 0, rxCount = 0, txCount = 0, rejected = 0, relayed = 0, replaced = 0; // replaced: contacts overwritten by new nodes
  uint32_t txAirMs = 0; // time on air of the packets sent (the battery log's transmit estimate, mesh/Airtime.h)
  uint32_t rxAirMs = 0; // time on air of the packets received (mesh/Airtime.h)
  uint32_t received = 0, delivered = 0; // chat messages received and delivery ACKs since boot (the pet counts them)
  float lastRssi = 0, lastSnr = 0;
  uint32_t lastRxAt = 0;
  // Messages stay in their slot (PSRAM, allocated in begin()); history[i] reads them in time order, 0 the oldest,
  // through an index of slot numbers, so removing one moves 2 bytes a row. A pointer to a message stays valid
  // until that message is removed.
  static constexpr unsigned HistoryPerChat = 64, HistoryCap = HistoryPerChat * MM_HISTORY_CHATS;
  struct HistoryIndex {
    ChatMessage* slots = nullptr;
    uint16_t* order = nullptr;
    ChatMessage& operator[](unsigned i) const { return slots[order[i]]; }
  } history;
  unsigned historyCount = 0;
  ChatMessage* historyPush(); // a slot at the end (the newest), cleared; nullptr: full or no memory
  void historyClear();        // every message out of RAM (checks; the stored history stays)
  uint32_t historyVersion() const { return historyGeneration; } // changes with every added, changed or removed message
  uint64_t conversationOf(const ChatMessage& m) const; // a channel's ID, or the other node of a direct chat
  // Our channel post that no repeater passed on: channels have no ACK, so the board listens for a repeater sending
  // its packet again; 30 s (the window notifications wait too) without one: nothing in range relayed it.
  static bool notRepeated(const ChatMessage& m);
  static uint64_t chatId(const char* text) { return !strcmp(text, "ALL") ? wire::Broadcast : strtoull(text, nullptr, 16); } // as idText() writes it
  // History indices in time order (out: a buffer of the history's own, valid until the next call), their count:
  // the newest `recent` messages, the newest of every older conversation and all of conversation `chat`
  // (0: none). recent 0 with a chat: only that conversation.
  unsigned historySelect(const uint16_t*& out, uint64_t chat, unsigned recent = 128);
  Peer* const peers = new Peer[MAX_CONTACTS];
  unsigned peerCount = 0;
  // Group channels: [0] is Public; the others are kept in NVS. Removing one keeps its history, joining it again shows it.
  channels::Channel channelList[channels::Max];
  unsigned channelCount = 0;
  static constexpr unsigned HeardMax = 64;
  HeardChannel* const heard = new HeardChannel[HeardMax]; // the named ones first; in PSRAM, as peers
  unsigned heardCount = 0, heardSamples = 0;              // heardSamples: packets of unjoined channels since the start
  bool contactsSaved = true; // the last save of the contact list reached storage
  enum ChannelResult : uint8_t { ChannelAdded,
                                 ChannelExists,
                                 ChannelFull,
                                 ChannelBadName,
                                 ChannelBadKey,
                                 ChannelBadLink,
                                 ChannelUnavailable,
                                 ChannelStorage };
  ChannelResult addChannel(const String& name, const uint8_t secret[16], uint64_t* id = nullptr);
  ChannelResult joinHashtag(const String& raw, uint64_t* id = nullptr);
  ChannelResult joinLink(const String& text, uint64_t* id = nullptr); // a meshcore://channel/add link, also inside a message
  ChannelResult createChannel(const String& name, uint64_t* id = nullptr); // a new random key
  bool removeChannel(uint64_t id); // never Public; not while a message to it waits
  bool sending(uint64_t id) const; // a message to it waits to be sent
  const channels::Channel* channel(uint64_t id) const;
  int channelIndex(uint64_t id) const;
  const Peer* findContact(uint64_t id) const {
    for(unsigned i = 0; i < peerCount; i++)
      if(peers[i].id == id) return &peers[i];
    return nullptr;
  }
  Peer* contact(uint64_t id) { return const_cast<Peer*>(findContact(id)); }
  bool sendInvite(uint64_t contact, uint64_t channel); // the channel link as a direct message
  int probeHashtag(const String& raw); // stored packets of unjoined channels this hashtag opens; -1: not a hashtag
  bool setChannelRegion(uint64_t id, const String& region); // "", "*" or a region name (Regions.h); saved
  // Region scope of a flood packet: false - none; channel: index in channelList, -1 for the other packets.
  bool scopeKey(int channel, uint8_t key[16]) const;
  String event = "Ready";
  bool dirty = true;
  MeshRadio() : radio(new Module(pins::radioCs, pins::radioIrq, pins::radioReset, pins::radioBusy, SPI)) {}
  void begin();
  void tick();
  bool applyConfig();
  // Deaf receiver guard: the transceiver is set up again as at boot (reset, calibration, settings)
  // after 10 min without a packet, or by the server's agc.reset.interval; the queue is kept.
  bool recalibrate();
  uint32_t recalibrations = 0;
  // The spectrum analyser (apps/Spectrum.cpp) borrows the transceiver: hold() returns why it cannot (a send waiting,
  // another mode, no radio) or nullptr; meanwhile tick() leaves the mesh alone (sends queue, nothing is received).
  // release() sets the transceiver up again with the mesh settings.
  const char* hold();
  void release();
  bool held = false;
  // Power off (Power.cpp): delayed writes now, then the transceiver sleeps until the next boot.
  void flush();
  void sleep();
  bool sendMessage(const String& text, uint64_t destination = wire::Broadcast);
  uint32_t sendGame(const String& text, uint64_t destination); // message ID for delivery, 0 when refused
  // A wardrive ping (Wardrive.h): a channel message kept out of the history; its packet hash goes to wardrive.
  uint32_t sendProbe(const String& text, uint64_t channel);
  bool sendHello();
  bool sendPosition();
  bool selfTest();
  String diagnosticFrame() const;
  uint32_t diagnosticRx = 0;
  bool busy() const;
  void cancelPending();
  void restoreHistory();
  void trimHistory();
  void compactHistory() { compactRequested = true; } // rewrite the stored history from RAM (checks)
  // Erases the messages of one chat (match: whether a message belongs to id) but those still being sent; the count erased.
  unsigned eraseHistory(bool (*match)(const ChatMessage&, uint64_t), uint64_t id);
  static bool clockSet();
  bool resetPath(uint64_t id);
  bool removeContact(uint64_t id);
  // Telemetry a contact may request (MeshCore REQ_TYPE_GET_TELEMETRY_DATA), per contact and off by default. The bits
  // are MeshCore's TELEM_PERM_*, kept in the contact's flags as the stock companion does (bits 1-3), so the MeshCore
  // app shows and sets them too. Nothing is answered without TelemetryBattery; a position goes at the owner's
  // precision (mesh/Position.h).
  static constexpr uint8_t TelemetryBattery = 1, TelemetryPosition = 2, TelemetrySensors = 4, TelemetryAll = 7;
  bool setTelemetry(uint64_t id, uint8_t bits); // saved; false: no such contact
  // A favourite (the MeshCore app's star, its flags bit 0): listed first, never overwritten when the table is full and
  // kept by removeAllContacts. Saved; false: no such contact.
  bool setFavourite(uint64_t id, bool on);
  uint32_t telemetryServed = 0; // telemetry requests answered since boot
  // Every contact but the favourites and those with a message still being sent (kept), saved once; the count removed.
  // Their adverts add them again; chat history stays.
  unsigned removeAllContacts(unsigned& kept);
  // For a minute after removeAllContacts: the seconds left (0: no undo), and putting the erased contacts back (those
  // heard again meanwhile keep their new entry); the count restored, -1 when there is nothing to undo.
  unsigned undoSeconds();
  int undoErase();
  String idText(uint64_t id) const;
  String publicKeyText() const;
  // The node key signs rated chess results (ChessRating.h): nullptr / false before the identity is loaded.
  String privateKeyText() const;
  int restoreKey(const String& hex); // backup: the node key (docs/backup.md)
  const uint8_t* nodeKey() const;
  bool nodeSign(uint8_t sig[64], const uint8_t* data, size_t size) const;
  static bool nodeVerify(const uint8_t key[32], const uint8_t sig[64], const uint8_t* data, size_t size);
  bool learnContact(const uint8_t key[32], const char* name, uint8_t type = 1, int32_t lat = 0, int32_t lon = 0, uint8_t telemetry = 0, bool favourite = false); // a chat contact from its key (a tournament opponent)
  unsigned messageLimit(uint64_t destination = wire::Broadcast) const;
  String routeText(const ChatMessage& m, bool brief = false) const; // e.g. "via 2 rpt · 2/3"; empty when unknown
  // A copy of a flood packet heard again (the mesh tables): a message of the history counts it as a repeat.
  void echo(uint32_t packet, uint8_t pathLen, const uint8_t* path);
  // The path, signal and repeats of a message in JSON (the history file and /api/messages); read back by pathRead.
  static void pathJson(JsonObject j, const ChatMessage& m);
  static void pathRead(JsonObjectConst j, ChatMessage& m);

 private:
  friend class MeshCoreBackend;
  friend class MeshCoreRadioAdapter;
  friend struct CompanionCore;
  friend struct RemoteAccess;
  friend struct RegionAccess;
  MeshCoreBackend* core = nullptr;
  struct Pending {
    bool active = false, started = false;
    ChatMessage message;
    uint32_t due = 0, ack[3] = {}, hash = 0, wireTimestamp = 0;
    uint8_t attempts = 0, route[3] = {}, hops[3] = {};
    // app: sent for a companion app, which retries itself: one attempt with its timestamp and attempt byte.
    bool app = false;
    uint8_t appAttempt = 0;
    bool probe = false; // a wardrive ping
  // Its region, fixed when queued (an app may choose another right after): scoped - with scopeKey.
    bool scoped = false;
    uint8_t scopeKey[16] = {};
  } pending[4];
  uint32_t sequence = 0, autoHelloDue = 0;
  bool transmitting = false;
  // Listen before talk: a packet is on the air from its preamble to its end (receiving()). A preamble without a
  // header within rxHeaderMs, or a header older than rxPayloadMs (the longest packet), is a stuck flag.
  uint8_t rxStage = 0; // 0 - quiet, 1 - preamble, 2 - header
  uint32_t rxStageAt = 0, rxHeaderMs = 0, rxPayloadMs = 0;
  bool receiving();
  uint8_t lastFrame[255] = {};
  size_t lastFrameSize = 0;
  uint32_t queue(const String& text, uint64_t destination, bool game, bool probe = false);
  bool startRadio(bool quiet);
  int16_t startReceiving();
  void addMessage(const ChatMessage& m, bool persist = true);
  void status(uint32_t id, ChatMessage::Status value, bool txError = false);
  void track(const Pending& wait, unsigned attempt, bool delivered = false, uint8_t pathLen = 255, const uint8_t* path = nullptr);
  uint32_t echoDue = 0;
  void tickEchoes();
  void persist(const ChatMessage& m);
  void stampLate();
  unsigned unstamped = 0;
  bool historyProtected(const ChatMessage& m) const;
  // compact: rewrite the stored history without it (a deletion); a row given up for room needs none, the per-chat
  // limits drop it again when the log is read back.
  void historyErase(unsigned index, bool compact = true);
  uint32_t historyDeleted = 0; // explicit deletions: a compaction already under way starts again
  bool historyReady(); // the slots and their index, allocated once
  uint16_t* historyFree = nullptr;
  unsigned historyFreeCount = 0;
  // Working space of historySelect and trimHistory, in PSRAM with the slots (static arrays would take internal RAM).
  struct HistoryChat {
    uint64_t id;
    uint16_t rows, limit;
  };
  static constexpr unsigned HistoryChats = MAX_CONTACTS + channels::Max + 8; // the conversations a pass can tell apart
  uint16_t* historyPicked = nullptr;
  uint8_t* historyTake = nullptr;
  HistoryChat* historyChats = nullptr;
  void compactHistoryTick();
  uint32_t historyGeneration = 0;
  bool compactRequested = false;
  // Hashtags mentioned in the chats, tried on the channels heard on air; filled again from the history at the start.
  struct LearnedName {
    uint8_t hash = 0;
    char name[channels::NameBytes + 1] = {};
  };
  static constexpr unsigned LearnedMax = 128;
  LearnedName* const learned = new LearnedName[LearnedMax];
  unsigned nextLearned = 0;
  void learnNames(const char* text);
  uint32_t seenGroup[16] = {};
  unsigned nextSeenGroup = 0;
  void loadChannels();
  bool saveChannels();
  void noteChannel(const uint8_t* payload, size_t length, uint32_t packetHash, bool datagram);
  void nameHeard(unsigned i, const char* name);
};
extern MeshRadio meshRadio;
void radioIrqPending(); // light sleep: the IRQ line rose while interrupts were held
// A small file replaced whole through a temporary copy (Murmur storage); false without that storage.
bool readStored(const char* path, const char* temp, void* out, size_t size);
bool writeStored(const char* path, const char* temp, const void* data, size_t size);
