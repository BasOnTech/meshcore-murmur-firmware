#pragma once
#include <Arduino.h>
// Chat names: a name of the owner's own for a contact, shown instead of the one the node advertises (the M9's Chats,
// the chat's title and its menus; MNU on Chats → Rename / Revert to original name). On this board only, never sent.
// Saved in LittleFS (/meshmesh/aliases.0|1), up to Max; both boards keep them, so a backup restores them anywhere.
namespace aliases {
constexpr unsigned Max = 16, NameBytes = 24;
struct Entry {
  uint64_t id; // the contact's node ID (its key's first 8 bytes)
  char name[NameBytes + 1];
};
void begin();
const char* of(uint64_t id); // nullptr: not renamed
// Renames a contact; an empty name drops its own name. 0: the table is full (or a bad name), 1: saved,
// 2: kept until a restart (the storage failed).
int set(uint64_t id, const char* name);
unsigned count();
const Entry& at(unsigned i);
String json();                       // {"max":16,"aliases":[{"id":"…","name":"…"}]}
String command(const String& line); // "alias", "alias set {\"id\":\"…\",\"name\":\"…\"}" (an empty name reverts)
}
