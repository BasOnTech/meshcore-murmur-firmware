# Spectrum analyser (M9)

The M9's LR1110 steps through a span of frequencies and reads its instantaneous RSSI at each step. Home →
**Spectrum** shows the latest sweep as a line, peak hold as dots, the mesh channel (its bandwidth shaded, its
centre dashed), a cursor with its frequency and level, and a waterfall of the past sweeps (newest on top).

| Preset | Span | Step | Measured width | Sweep (M9, measured) |
|---|---|---|---|---|
| Mesh | 863–870 MHz (7 MHz around the mesh frequency outside that band) | 25 kHz | 62.5 kHz | 0.8 s |
| Full | 150–960 MHz | 1 MHz | 500 kHz | 2.7 s |

Keys: Left/Right move the cursor, Up/Down switch the preset, OK pauses and resumes, DEL clears the peak hold.
USB/BLE `spectrum` returns the state, the noise floor (the median of the latest sweep) and the strongest
column of the latest sweep and of the peak hold.

**The mesh receives nothing while it sweeps.** The board has one LoRa transceiver: `MeshRadio::hold()` lends
it to the analyser and `MeshRadio::tick()` leaves the mesh alone meanwhile (sends wait in the queue). The
analyser waits for a send in progress to finish before it starts. It gives the transceiver back
(`MeshRadio::release()` sets it up again with the mesh settings) when the page closes, on pause, when the
screen locks or goes dark. Repeater and room modes do not lend it.

Each step: standby with the TCXO running, tune, start receiving, wait 1 ms, keep the strongest of three
readings. Measured on the M9: the LR1110 answers −127.5 dBm (no reading) for about the first millisecond after
the receiver starts; from RC standby every receive start waited ~5.7 ms for the TCXO, from TCXO standby
~0.7 ms. RadioLib 7.8.1 defines `RADIOLIB_LR11X0_STANDBY_XOSC` as 0 (the RC value), so `Spectrum.cpp` passes
the datasheet's 1. Image rejection is calibrated once for the Mesh span and every 20 MHz in Full.

Limits: not a calibrated instrument (the RSSI is a few dB off), the antenna is tuned for 868 MHz so other
bands look weaker than they are, and a short packet shows only if it is on air when its step is measured (peak
hold and the waterfall keep it). The Heltec V4 has no spectrum page.

Checked on the M9 (2026-12-01): both presets sweep (noise floor about −110 dBm; Full showed −76 dBm at
945 MHz, the GSM-900 downlink band), pause gives the radio back, and after closing the page the mesh received
39 packets in 2 minutes and sent an advert. Releasing the radio when the screen locks or goes dark is in the
code but was not checked on hardware.
