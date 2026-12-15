#pragma once
#include <Arduino.h>
#include "mesh/Channels.h"
// Channels heard on air that this node has not joined (docs/channels.md, "Heard on air"). Their packets carry one
// hash byte of the key; the names are found by trying hashtags: the built-in list, the ones mentioned in the chats
// and the ones typed. Channels that share a hash byte are told apart once they have a name: a hash has an entry for
// each name, and one without a name for all the rest. Kept over a restart in /meshmesh/onair.bin.
namespace onair {
struct Channel {
  static constexpr unsigned Samples = 3;
  uint8_t hash = 0;
  bool live = false; // heard since the start: at is its millis(); else only time tells its age
  uint16_t packets = 0;
  uint32_t at = 0, time = 0; // time: Unix, 0 while the clock was not set
  int16_t rssi = 0;
  int8_t snr4 = 0; // SNR × 4
  char name[channels::NameBytes + 1] = {};
  struct Sample {
    uint8_t length = 0, data[184] = {};
    bool datagram = false;
  } samples[Samples]; // the last packets of one without a name, the newest first, for names learned or typed later
};
constexpr unsigned Max = 64;
extern Channel* const list; // the named ones first, then by packets, then the last heard
extern unsigned count;
// Whether this packet (the start of its MeshCore hash) is new: its relayed copies are not counted.
bool fresh(uint32_t packetHash);
// A new group packet no joined channel opens.
void note(const uint8_t* payload, size_t length, bool datagram, float rssi, float snr);
int probe(const String& raw);   // the packets this hashtag opens, naming their channel; -1: not a hashtag
void learn(const char* text);   // the "#names" a chat message mentions
// Joined hashtag channels leave the list, but their entries are kept aside and counted on: left again, they return.
void joined(const uint8_t secret[16]);                                  // its packets are no longer unknown
void noteJoined(const channels::Channel& c, float rssi, float snr);     // a new packet of a joined channel
void sync(const channels::Channel* channels, unsigned n); // the channels now joined: after leaving one and at the start
uint32_t age(const Channel& c); // seconds since it was heard; UINT32_MAX: before the restart, without a clock
void load();
void tick();
void flush(); // saves what changed: before a restart
}
