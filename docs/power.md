# Power saving

Since 0.4.0 every board uses shared event waits (`src/core/Power.cpp`) in normal chat, repeater and
room roles. With the screen off, a ready idle radio and no active radar/CSI or diagnostic probes,
the application task waits up to 20 ms instead of polling every 2 ms. A LoRa interrupt notifies
it without waiting for the timeout. Buttons, GPS and USB are serviced between waits. USB/BLE
commands or buttons retain the fast loop for 1 s, allowing Android's 8 s background polling
interval to leave idle time. Transmission and queued sends retain the fast loop.

This blocks a FreeRTOS task, rather than forcibly powering down the CPU. Other tasks and BLE/Wi-Fi
continue running. Actual CPU sleep depends on the core, drivers, USB and peripherals. ESP32 keeps
its existing 80 MHz and repeater/room light sleep under their original conditions. Clock changes
remain forbidden with active Wi-Fi/Bluetooth. Native USB attached to a computer blocks ESP32
light sleep, but does not block task waits. Light-sleep IRQ handling is unchanged.

`status` fields `idle_waits`, `idle_wait_ms` and `idle_radio_events` count task waits, their elapsed
time and LoRa notifications received while waiting. They do not measure current or CPU sleep.
`sleeps`, `sleep_ms` and `slow_ms` remain separate ESP32 counters. A lit screen and active use
retain the fast loop.

Run `python tools/hw/power_check.py --port PORT --peer PEER_PORT`. It temporarily changes only the
screen timeout, checks real advert reception during idle, USB and simulated UI wake-up, then
restores the setting.
`python tools/hw/power_pair_check.py PORT1 PORT2` checks three direct messages and ACKs in each
direction without receiver USB polling until ACK, then restores the original roles. See `verification.md`
for results tied to particular images and remaining limitations.

## Power off

Since 0.8.0 the device can be switched off in software: "Turn off..." in the Settings menu of the
Heltec V4 (confirm by holding again), the "Turn off" row in the M9 settings (OK twice), the "Turn off the
device" button in the Settings of the web page and the app, and the USB command `poweroff`. After 1.5 s (the reply leaves; a packet on air gets up to 5 s more)
the firmware flushes delayed writes (contacts, chess, tournaments, the pet, server logins and posts), shows
"Device is off" and how to turn it on for 3 s, puts the transceiver to sleep, turns the screen, GPS and
peripheral supply off and switches off:

| Board | Off | On |
|---|---|---|
| Heltec V4 | ESP32 deep sleep, pin levels held | hold PRG/BOOT for about a second |
| ThinkNode M9 | ESP32 deep sleep | RESET or the power slider: the M9 has no button on a GPIO |

A short press wakes the Heltec only for a moment: without a 0.7 s hold after the start it goes back to sleep.
RESET always turns either board on. A USB update needs the board on. The current while off has not been measured.

[EasySkyMesh](https://github.com/IoTThinks/EasySkyMesh/wiki/PowerSaving#3-test-results) informed this
work. RXPS (duty-cycled LoRa reception) is not implemented.

## GPS power saving (M9)

The GPS stays on while the clock has no time (GPS is its source then), while the screen is on and
while wardriving runs. Otherwise the receiver is powered only to refresh the fix: until a fix of at
least 3 satellites has held for 5 s, or for at most 5 minutes (a start from power-off is slow), then
it is switched off for 5 minutes. Each search without a fix doubles the rest, up to 15 minutes (no
sky, indoors); a fix brings it back to 5. The last fix stays usable for adverts, telemetry, quick
send and the status bar until the next one is due (10 minutes); after that the position counts as
lost. `status` reports `gps_resting`,
`gps_held` and `gps_wakes`. The Heltec V4 keeps its GPS on as before. The current saved and how
quickly the receiver gets a fix again after a rest have not been measured.
LoRa reception remains continuous. MeshMesh current and battery-life gains are unmeasured;
other firmware's measurements do not establish our results.

## Firmware 0.19.0 / Android 0.12.0 settings

[Notifications, quick replies, channel priority and retention, periodic time and counting](notifications.md).
