#pragma once
#include <Arduino.h>
// All boards: with the screen off, block the application task for up to 20 ms, woken by LoRa IRQ.
// The RTOS idle task controls actual CPU sleep; its duration is not measured here.
// Power saving on ESP32 boards:
// CPU clock: 160 MHz (powerFastMhz) while someone uses the device (screen lit, Wi-Fi, radar, recent USB or BLE
// commands) or the Wi-Fi driver or Bluetooth controller has been started, 80 MHz otherwise. Repeater and room modes also enter light sleep between packets:
// the LoRa IRQ line, the button, USB-UART bytes and a 0.5 s timer wake the board. Normal mode does the same with the
// screen off, the GPS resting, Bluetooth off, no app linked and no USB power (M9; 0.1 s timer: the keyboard is polled). A USB-UART host
// sends a few CR first (the board ignores CR) and waits ~50 ms: the bytes that wake it are lost.
void powerWake();             // input arrived: full clock now, no light sleep for a while
void powerTick(bool usbIdle); // end of each loop pass; usbIdle: no USB output or baud change pending
uint8_t powerMhz();
uint32_t powerFastMhz(); // the clock while in use (160 MHz unless `power fast 240`)
// Normal mode light-sleeps on USB power too (not saved): lets a USB meter measure it. Off after a restart.
void powerSleepOnUsb(bool on);
bool powerSleepOnUsb();
// The clock while in use, 160 or 240 MHz (not saved); false with Wi-Fi or Bluetooth up, whose clock must not change.
bool powerSetFast(uint32_t mhz);
// What keeps the full clock once the screen is off and the keys are left alone: "BLE" (the Bluetooth controller,
// up until a restart), "Wi-Fi", "radar", "web" (internet over Wi-Fi), or nullptr: the board drops to 80 MHz.
const char* powerHeldBy();
uint32_t powerSleeps();
uint32_t powerSleptMs();
uint32_t powerSlowMs(); // light sleeps, time asleep, time at 80 MHz
void powerRadioIrq(); // RadioLib ISR only
uint32_t powerIdleWaits();
uint32_t powerIdleMs();
uint32_t powerRadioEvents();
// Power off: deep sleep (Hardware::powerDown). The request answers at once; 1.5 s later (the reply leaves over USB, Wi-Fi or
// BLE; a packet being sent gets up to 5 s more) delayed writes are flushed, the transceiver sleeps and
// the board turns off. Holding the wake button about a second turns it on again; a shorter press sends it
// back to sleep. RESET always starts it.
String powerOff();
bool powerOffPending();
int powerOnWay();      // Hardware::wakePin(): a pin = hold that button (Heltec); -1: RESET or the power switch (M9)
void powerOffTick();   // main loop
void flushAll();       // every delayed write, before turning off or restarting
void powerBootCheck(); // first thing at boot: a wake that is not a held button goes back to sleep
