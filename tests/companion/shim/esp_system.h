#pragma once
// Host stand-ins (tests/companion) for the ESP-IDF calls src/mesh/MeshRadio.cpp makes.
#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
inline uint32_t esp_random() { return uint32_t(rand()) ^ (uint32_t(rand()) << 16); }
inline void esp_fill_random(void* buf, size_t len) {
  for(size_t i = 0; i < len; i++) ((uint8_t*)buf)[i] = uint8_t(rand());
}
inline float temperatureRead() { return 30; }
