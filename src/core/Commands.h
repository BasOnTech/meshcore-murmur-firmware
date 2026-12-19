#pragma once
// The text commands of USB, BLE and the web page (executeCommand in core/App.cpp): a table of names, each with how a
// line matches it and its handler. The first entry a line matches runs, so an entry that a later one would also
// match ("forget all" before "forget NODE_ID") comes first. tests/core/commands_check.cpp checks the matching.
#include <Arduino.h>
#include <string.h>

namespace commands {
enum Match : uint8_t {
  Exact,  // the line is the name: "status"
  Prefix, // the name, a space and more: "send ALL hello"; the handler gets what follows the space
  Family, // the name alone, or with a space and more: "chess", "chess move e2e4"; the handler parses the whole line
};
struct Args {
  const String& line;  // trimmed
  const String& input; // as received, for a command that keeps its spaces ("server cli")
  String rest;         // Prefix: what follows the name and its space; empty otherwise
};
using Handler = String (*)(const Args&);
struct Command {
  const char* name;
  Match match;
  Handler run;
};

inline bool matches(const Command& c, const String& line) {
  size_t n = strlen(c.name);
  const char* s = line.c_str();
  if(line.length() < n || strncmp(s, c.name, n)) return false;
  if(c.match == Exact) return line.length() == n;
  if(c.match == Prefix) return s[n] == ' ';
  return !s[n] || s[n] == ' ';
}
// The first command of the table the line matches; nullptr for none.
inline const Command* find(const Command* table, size_t count, const String& line) {
  for(size_t i = 0; i < count; i++)
    if(matches(table[i], line)) return &table[i];
  return nullptr;
}
inline String run(const Command& c, const String& line, const String& input) {
  return c.run(Args{line, input, c.match == Prefix ? line.substring(strlen(c.name) + 1) : String()});
}
} // namespace commands
