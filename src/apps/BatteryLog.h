#pragma once
#include <Arduino.h>
// Battery log: the voltage every 5 minutes for 48 hours, with what was on meanwhile, and how long each function
// was on since the battery last left USB power (since the last charge). The usage list is an estimate: the board
// has no current sensor, so each function's time on is multiplied by a typical current for this board
// (BatteryLog.cpp). The voltage line is measured. Kept in RAM, saved to LittleFS (/meshmesh/battery.N) every
// hour and on power off.
namespace battlog {
constexpr unsigned Samples = 576, PeriodS = 300; // 48 h
// Sample flags: what was on for most of the 5 minutes (USB: at any time).
enum Flag : uint8_t { FUsb = 1, FScreen = 2, FBle = 4, FWifi = 8, FGps = 16, FFast = 32 };
struct Sample {
  uint16_t mv = 0; // 0: no data (the board was off or restarting)
  uint8_t flags = 0, spare = 0;
};
// The functions of the usage list. Cpu: the processor at 80 MHz, always; CpuFast: the extra at 240 MHz.
enum Use : uint8_t { Cpu, CpuFast, Screen, Gps, Ble, BleLink, Wifi, LoraRx, LoraTx, Other, UseCount };
const char* useName(Use u);      // English; the screens translate with trText()
uint16_t useMa(Use u);           // the typical current assumed for it, mA (the screen: at the current brightness)
uint32_t useSeconds(Use u);      // on since the last charge
float useMah(Use u);             // estimated since the last charge
uint32_t sinceSeconds();         // on battery since the last charge
unsigned count();                // samples held, up to Samples
Sample sample(unsigned i);       // 0 = the oldest
uint32_t newestAge();            // seconds since the newest sample
// %/h over the latest stretch on battery (at least an hour of the last 6), NAN when there is too little.
float drainPerHour();
void begin();
void tick(); // main loop: accounts once a second
void flush(); // power off
String json(); // "battery log" over USB, BLE and the device page
#if defined(MM_UI_PREVIEW)
void demo(); // the preview: two days of made-up data
#endif
}
