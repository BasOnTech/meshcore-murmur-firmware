#include "net/WifiScan.h"
#include <esp_event.h>

namespace wifiscan {
namespace {
volatile bool finished = false;
bool registered = false;
void onDone(void*, esp_event_base_t, int32_t, void*) { finished = true; }
}
esp_err_t start(bool showHidden, uint32_t minMs, uint32_t maxMs) {
  if(!registered) registered = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, onDone, nullptr) == ESP_OK;
  if(!registered) return ESP_FAIL;
  esp_wifi_clear_ap_list();
  finished = false;
  wifi_scan_config_t c = {};
  c.show_hidden = showHidden;
  c.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  c.scan_time.active.min = minMs;
  c.scan_time.active.max = maxMs;
  return esp_wifi_scan_start(&c, false);
}
bool done() { return finished; }
uint16_t take(wifi_ap_record_t* out, uint16_t max) {
  uint16_t n = max;
  if(esp_wifi_scan_get_ap_records(&n, out) != ESP_OK) n = 0; // also frees the driver's list
  esp_wifi_clear_ap_list();
  return n;
}
void stop() {
  esp_wifi_scan_stop();
  esp_wifi_clear_ap_list();
  finished = false;
}
}
