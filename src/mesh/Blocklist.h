#pragma once
#include <Arduino.h>
// Blocked nodes: what they send is dropped on this device, before the screen, the history, notifications and a
// companion app see it. An entry has the node's public key (direct messages, room posts, adverts) and/or its name
// (channel posts carry only the sender's name, unverified: blocking a name drops every post under that name).
// A blocked node still gets the ACK MeshCore sends on receipt: it is not told it is blocked. Saved in LittleFS
// (/meshmesh/blocked.0|1), up to 16 entries.
namespace blocklist {
constexpr unsigned Max = 16;
struct Entry {
  uint8_t key[32]; // all zero: by name only
  char name[25];
};
void begin();
bool keyBlocked(const uint8_t* key, size_t len = 32); // len: a key prefix (room post authors carry 4 bytes)
bool nameBlocked(const char* name);
bool add(const uint8_t* key, const char* name); // key may be nullptr (a channel sender)
bool remove(unsigned i);
bool removeKey(const uint8_t* key);
unsigned count();
const Entry& at(unsigned i);
uint32_t dropped(); // since boot
void countDrop();
String json();
String command(const String& line); // "block", "block add {JSON}", "block remove N"
}
