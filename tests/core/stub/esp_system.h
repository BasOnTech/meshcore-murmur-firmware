// Stand-ins for the ESP-IDF headers Config.cpp includes (tests/core/config_check.sh).
#pragma once
#include <cstdint>
typedef int esp_err_t;
#define ESP_OK 0
inline const char* esp_err_to_name(esp_err_t) { return ""; }
inline void esp_fill_random(void* b, size_t n) {
  for(size_t i = 0; i < n; i++) ((uint8_t*)b)[i] = i + 1;
}
