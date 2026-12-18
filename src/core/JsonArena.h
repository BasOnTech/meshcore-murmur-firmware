#pragma once
// Memory for a JsonDocument from one buffer, given back all at once (reset()). ArduinoJson 7 allocates every key and
// string by itself, and on the ESP32-S3 the heap takes ~10 µs an allocation and ~6 µs a free (1700 and 920 cycles,
// counted with interrupts off): parsing a 350-byte history row took 1 ms. Blocks carry their size in front, so the
// last one can grow in place (ArduinoJson's string builder grows the string it is reading). What does not fit goes
// to the heap. Use: parse, read the document, clear() it (which frees any heap blocks), then reset() the arena.
#include <ArduinoJson.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

class JsonArena : public ArduinoJson::Allocator {
 public:
  explicit JsonArena(size_t size) : base(static_cast<uint8_t*>(malloc(size))), size(base ? size : 0) {}
  ~JsonArena() { free(base); }
  JsonArena(const JsonArena&) = delete;
  JsonArena& operator=(const JsonArena&) = delete;
  void reset() { used = last = 0; }
  void* allocate(size_t n) override {
    const size_t need = Header + round(n);
    if(used + need > size) return malloc(n);
    uint8_t* block = base + used;
    *reinterpret_cast<uint32_t*>(block) = uint32_t(round(n));
    last = used;
    used += need;
    return block + Header;
  }
  void deallocate(void* p) override {
    if(!inside(p)) free(p);
  }
  void* reallocate(void* p, size_t n) override {
    if(!p) return allocate(n);
    if(!inside(p)) return realloc(p, n);
    uint8_t* block = static_cast<uint8_t*>(p) - Header;
    uint32_t& have = *reinterpret_cast<uint32_t*>(block);
    if(size_t(block - base) == last && last + Header + round(n) <= size) { // the last block: grow or shrink in place
      have = uint32_t(round(n));
      used = last + Header + have;
      return p;
    }
    if(n <= have) return p;
    void* moved = allocate(n);
    if(moved) memcpy(moved, p, have);
    return moved;
  }

 private:
  static constexpr size_t Header = sizeof(void*); // keeps blocks aligned: 4 on the boards, 8 on a computer
  static size_t round(size_t n) { return (n + Header - 1) & ~(Header - 1); }
  bool inside(const void* p) const { return p >= base && p < base + size; }
  uint8_t* base;
  size_t size, used = 0, last = 0;
};
