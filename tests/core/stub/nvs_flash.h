// Stand-ins for the ESP-IDF headers Config.cpp includes (tests/core/config_check.sh).
#pragma once
#include "esp_system.h"
inline esp_err_t nvs_flash_init() { return 0; }
inline esp_err_t nvs_flash_erase() { return 0; }
