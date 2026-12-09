#pragma once
#include <esp_wifi.h>
// A Wi-Fi scan started with esp_wifi_scan_start (a zeroed configuration: Arduino's scanNetworks() once left
// home_chan_dwell_time uninitialised), shared by the radar and the Internet client. Since Arduino 3 the
// WiFi class sets WIFI_SCAN_DONE_BIT and keeps the results only for scans it started itself, so the end
// comes from our own SCAN_DONE handler and the results straight from the driver.
namespace wifiscan {
// Starts an active scan, dwelling minMs..maxMs on each channel.
esp_err_t start(bool showHidden, uint32_t minMs, uint32_t maxMs);
// The driver reported the end of the scan started last.
bool done();
// Copies up to max results into out and frees the driver's list; returns how many were copied.
uint16_t take(wifi_ap_record_t* out, uint16_t max);
// Stops a running scan and frees its results.
void stop();
}
