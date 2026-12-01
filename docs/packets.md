# Packet log and airtime

## Packet log

The last 64 packets the board received or sent (its relays included), in RAM (`src/mesh/PacketLog.cpp`, fed by
MeshCore's `logRx`/`logTx` in normal, repeater and room modes). Each shows its age, RX or TX, the MeshCore payload
type (ADVERT, MSG, CHAN, ACK, PATH, REQ, RESP, ANON, TRACE, CTRL…), the route (F*n*: flood with *n* hops, D: direct,
`*`: with a region's transport code), the SNR, and who it is about where that can be told: an advert's node name,
one of our channels (others as their hash), a contact by its 1-byte hash (when only one contact matches), "to me" for
packets addressed to this board. The selected packet's path hashes, length and RSSI are on the bottom line.

- M9: Home → Packets. Up/Down select, OK shows the selected packet's details (type, direction, time, who, route, path
  hashes, hash size, SNR/RSSI, size) until BACK, MNU freezes the list to read it and lets it run again. The details
  are a copy, so new traffic does not change them.
- Web page: Modules → Packets (the last 30, refreshed every 5 s). USB/BLE: `packets [N]`.

## Airtime

The time on air of the last hour, in one-minute slots (`src/mesh/Airtime.cpp`): our transmissions (relays
included) and the packets we received, worked out from packet lengths and the radio settings, not measured on the
air. Our share is compared with the EU duty cycle of the sub-band the channel (centre ± half the bandwidth) falls in
(ERC Recommendation 70-03: 863–865 MHz 0.1 %, 865–868.6 MHz 1 %, 868.7–869.2 MHz 0.1 %, 869.4–869.65 MHz 10 %,
869.7–870 MHz 1 %); outside those no limit is shown. Received airtime counts only packets decoded here, so the channel
is at least that busy. Over the first hour after a start the share is of the time since the start.

- M9: Settings → Radio → "Airtime, 1 h" (warn colour from 80 % of the limit, bad at the limit).
- Web page: Settings → Radio. USB/BLE: `airtime`; `status` has `airtime_tx_percent`, `airtime_rx_percent` and
  `airtime_limit_percent`.

The firmware does not hold transmissions back when the limit is reached: the reading is for the user.
