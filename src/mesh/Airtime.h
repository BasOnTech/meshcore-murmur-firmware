#pragma once
#include <Arduino.h>
// Airtime over the last hour, in one-minute slots: our transmissions (MeshRadio::txAirMs: the time on air of
// every packet we sent, relays included) and the packets we received (MeshRadio::rxAirMs). Both are worked out
// from packet lengths and the radio settings (RadioLib getTimeOnAir), not measured on the air. The share of the
// hour we transmitted is compared with the EU 863-870 MHz duty-cycle limit of the sub-band the mesh frequency
// and bandwidth fall in (ERC Recommendation 70-03, annex 1: 0.1 %, 1 % or 10 %); elsewhere no limit is shown.
// Received airtime counts only packets decoded here: it is a lower bound of how busy the channel is.
namespace airtime {
void tick();          // main loop: rolls the minute slots
uint32_t txMs();      // last hour
uint32_t rxMs();
uint32_t windowMs();  // the hour, or the uptime when shorter
float txPercent();    // of windowMs()
float rxPercent();
float limitPercent(); // the EU sub-band's duty cycle, 0: not in an EU sub-band (no limit shown)
String text();        // "TX 0.4 % of 10 % · RX 3 %" for the screens
String json();        // "airtime" over USB/BLE, also in status
}
