#pragma once
// Host stand-in (tests/companion): PSRAM is the heap.
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_INTERNAL (1 << 11)
inline void* heap_caps_malloc(size_t n, uint32_t) { return malloc(n); }
inline void* heap_caps_calloc(size_t n, size_t s, uint32_t) { return calloc(n, s); }
inline void heap_caps_free(void* p) { free(p); }
inline size_t heap_caps_get_free_size(uint32_t) { return 4 << 20; }
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 4 << 20; }
