#pragma once
#include <stddef.h>
#include <stdint.h>
// Small helpers for bytes on the air and text in messages: the broadcast destination, little-endian 32-bit
// fields of MeshCore payloads, and UTF-8 checks for names and message text.
namespace wire {
constexpr uint64_t Broadcast = UINT64_MAX; // the Public channel and "everyone" as a destination
inline void put32(uint8_t* p, uint32_t n) {
  for(int i = 0; i < 4; i++) p[i] = uint8_t(n >> (8 * i));
}
inline uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
// Well-formed UTF-8 without control characters other than line break and tab.
inline bool validUtf8(const uint8_t* p, size_t n) {
  for(size_t i = 0; i < n;) {
    uint8_t a = p[i++];
    if(a < 0x80) {
      if(a < 0x20 && a != '\n' && a != '\t') return false;
      continue;
    }
    unsigned k;
    uint32_t cp, minimum;
    if(a >= 0xc2 && a <= 0xdf) {
      k = 1;
      cp = a & 31;
      minimum = 0x80;
    } else if(a >= 0xe0 && a <= 0xef) {
      k = 2;
      cp = a & 15;
      minimum = 0x800;
    } else if(a >= 0xf0 && a <= 0xf4) {
      k = 3;
      cp = a & 7;
      minimum = 0x10000;
    } else return false;
    if(i + k > n) return false;
    while(k--) {
      uint8_t b = p[i++];
      if((b & 0xc0) != 0x80) return false;
      cp = (cp << 6) | (b & 63);
    }
    if(cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return false;
  }
  return true;
}
// A name (of this node, a channel): well-formed UTF-8 without any control character, line break and tab included.
inline bool validName(const char* p, size_t n) {
  for(size_t i = 0; i < n; i++)
    if(uint8_t(p[i]) < 0x20 || p[i] == 0x7f) return false;
  return validUtf8((const uint8_t*)p, n);
}
// The start of the character before byte `size` (a multi-byte character is not cut).
inline size_t previousCharacter(const char* p, size_t size) {
  if(!size) return 0;
  size_t i = size - 1;
  while(i > 0 && (uint8_t(p[i]) & 0xc0) == 0x80) --i;
  return i;
}
} // namespace wire
