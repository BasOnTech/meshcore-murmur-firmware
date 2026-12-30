# Power saving

Since 0.4.0 every board uses shared event waits (`src/core/Power.cpp`) in normal chat, repeater and
room roles. With the screen off, a ready idle radio and no active radar/CSI or diagnostic probes,
the application task waits up to 20 ms instead of polling every 2 ms. A LoRa interrupt notifies
it without waiting for the timeout. Buttons, GPS and USB are serviced between waits. USB/BLE
commands or buttons retain the fast loop for 1 s, so a client that polls every few seconds still
leaves idle time. Transmission and queued sends retain the fast loop.

With the screen on, the same wait lasts up to 10 ms, except while work runs in slices of the loop (a map view
reading its tiles from the SD, a spectrum sweep, the Wi-Fi internet client or the access point), which keeps
the 2 ms pause. On the owner's idle M9 screen (11 December 2026) the loop ran ~320 times a second with the 2 ms
pause, 29 % of the time busy at 160 MHz; with the 10 ms wait ~110 times and 15 %, and 12 % with the keyboard's
I2C bus at 400 kHz (a key read 800 → 334 µs; 100 kHz is kept if the controller does not answer at 400). The
current this saves was not measured.

This blocks a FreeRTOS task, rather than forcibly powering down the CPU. Other tasks and BLE/Wi-Fi
continue running. Actual CPU sleep depends on the core, drivers, USB and peripherals. ESP32 keeps
its existing 80 MHz and repeater/room light sleep under their original conditions. Clock changes
remain forbidden with active Wi-Fi/Bluetooth. Native USB attached to a computer blocks ESP32
light sleep, but does not block task waits. Light-sleep IRQ handling is unchanged.

Bluetooth is off on a new install. The Bluetooth controller starts once per boot and is never
deinitialised (`src/net/Portal.cpp`), so with it running the CPU stays at the in-use clock (160 MHz) even with the
screen dark. Switching Bluetooth off at runtime stops advertising and connections but saves the 80 MHz drop only
after the next restart. Until then the board says so (`bleRestartSaves()`): a warning notice when it is turned
off and "Off · restart to save battery" on the M9 Connections row, "Restart to save battery" on the Heltec
Bluetooth page, the web page's Connections card and notice (`status.ble_restart`), and the USB `ble` reply
`OK BLE off; restart to save battery`.

The clock in use (screen lit, recent input, Wi-Fi or Bluetooth up) is 160 MHz since 1.6.0, 240 before: drawing a
frame on the M9 takes 25.7 ms against 21.3 ms at 240 MHz (the frame buffer in PSRAM and the display bus set the
pace), and the UI felt the same. It is set at the start of setup, before Wi-Fi or Bluetooth can start, and never
changes while either runs. USB `power fast 160|240` changes it until the next restart (refused with a radio up), to
compare.

M9 Home → Module health shows the CPU clock now ("CPU", 160 MHz while the screen is lit) and the clock once the
screen is off ("Screen off": 80 MHz, or the clock in the warning colour with what holds it — BLE, Wi-Fi, radar or web,
`powerHeldBy()` in `src/core/Power.cpp`). USB `status`: `cpu_mhz`, and `cpu_held_by` when something holds the in-use clock. The choice (NVS `ble_on`) survives restarts; a board updated from a version that
had Bluetooth on by default keeps it on.

## Light sleep in normal mode

Normal (chat) mode light-sleeps between packets as the repeater and room do, when all of these hold: the screen is
off, the GPS is resting (its serial bytes would be lost), Bluetooth is off, no app is linked, nothing is being sent,
no input for 30 s, and no USB power on the M9 (a host there may send at any time; the bytes that wake the board are
lost). The Heltec stays awake while a computer is attached to its native USB. A LoRa packet, the Heltec button, USB-UART
bytes and a timer wake the board: 0.1 s on the M9, whose keyboard has no interrupt line and is read on each wake;
0.5 s on the Heltec. USB `power usbsleep on` lets it sleep on USB power too until the next restart, to measure it
with a USB meter; `sleeps` and `sleep_ms` in `status` count the sleeps.

Measured on the M9's USB input (5 V, battery full, screen dark, Bluetooth off): 62 mA awake at 80 MHz, 39 mA with
light sleep. The meter includes the charger; the current from the cell on battery was not measured.

`status` fields `idle_waits`, `idle_wait_ms` and `idle_radio_events` count task waits, their elapsed
time and LoRa notifications received while waiting. They do not measure current or CPU sleep.
`sleeps`, `sleep_ms` and `slow_ms` remain separate ESP32 counters (the waits with the screen on count
too). Active use (the first second after input, sliced work) retains the fast loop.

Run `python tools/hw/power_check.py --port PORT --peer PEER_PORT`. It temporarily changes only the
screen timeout, checks real advert reception during idle, USB and simulated UI wake-up, then
restores the setting.
`python tools/hw/power_pair_check.py PORT1 PORT2` checks three direct messages and ACKs in each
direction without receiver USB polling until ACK, then restores the original roles. Results are tied to
the image they ran on.

## Power off

Since 0.8.0 the device can be switched off in software: "Turn off..." in the Settings menu of the
Heltec V4 (confirm by holding again), the "Turn off" row in the M9 settings (OK twice), the "Turn off the
device" button in the Settings of the web page, and the USB command `poweroff`. After 1.5 s (the reply leaves; a packet on air gets up to 5 s more)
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
lost. The M9's motion sensor (accelerometer, read every second) extends the rest: when a rest is over but the board
has not moved since it began (no change over 0.04 g between two samples), the receiver stays off, at most an hour
since the rest began. The last search's answer stands: a fix stays held (adverts keep the position), and a spot
without sky is not searched again. Picking the board up or carrying it ends such a rest at once. `status` reports
`gps_resting`, `gps_held`, `gps_wakes`, `gps_still_rests` (rests kept for stillness) and `moved_s` (seconds since the
last motion; -1 none since boot). The Heltec V4 keeps its GPS on as before. The current saved and how
quickly the receiver gets a fix again after a rest have not been measured.
LoRa reception remains continuous. Apart from the USB-input readings above, Murmur current and battery-life gains
are unmeasured; other firmware's measurements do not establish our results.

## Battery reading

Both boards sample the battery once a second and average it over about 16 s (`Hardware::batterySample`); the
shown voltage follows only a change of 8 mV or more, and a step of 150 mV (or, on the M9, plugging in or out) at
once. The cell's voltage moves by tens of mV with the load and a charger's current, and 10 mV is 2 % around
3.75 V: read raw, the percentage jumped back and forth on USB power. The screens, the page, the app, the battery log
and the low-battery guard all use the smoothed value.

On the charger the charge current lifts the measured voltage by about 160 mV on the M9: taken as it is, 49 % became
74 % on plugging in. While its sense pin reports USB power the M9 shows the cell's estimated resting voltage instead:
over the first minute it measures the lift against the last reading on battery (150 mV when it started on USB) and
takes it off; once the reading reaches 4.17 V the charger holds its full voltage, its current tapers, and the lift
fades over an hour. On the charger the shown charge never falls. Unplugged, the reading starts from that estimate
and stays at or below it for 5 minutes: after a charge the cell's voltage stays raised for minutes (66 % on the
charger read 72, 71, 70 ... after unplugging). `status` gives the measured voltage as
`battery_measured_mv` while it differs. The Heltec has no sense pin and shows the measured voltage.

The percentage comes from the voltage through one curve (`batteryPercent` in `src/hw/Hardware.h` and
`web/js/core.js`), fitted to a full discharge of the owner's M9 (13 December 2026: 51 hours from the charger at a
steady, mostly idle load, screen mostly off). Time on battery stands in for charge, as the load was steady:

| Voltage | 4.30 | 4.20 | 4.10 | 4.00 | 3.90 | 3.85 | 3.80 | 3.75 | 3.70 | 3.65 | 3.50 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Shown | 100 % | 88 % | 78 % | 67 % | 55 % | 46 % | 33 % | 15 % | 7 % | 3 % | 0 % |

The M9 reads its cell at about 4.30 V right after a full charge (14 December 2026: 4.31 V on unplugging, 4.22 V
four hours later), and the cell spends about an eighth of its charge above 4.20 V: a curve that ended at 4.20 V
showed 100 % for the first hours off the charger. The cell falls quickly below 3.70 V (3.70 to 3.53 V in two hours). The earlier, generic curve showed 35 % at
3.70 V and 15 % at 3.60 V, so the shown charge dropped from about 45 % to 7 % over the last eight hours. One
discharge of one cell at a light load: under a heavier load (screen, Wi-Fi) the voltage sits lower and the charge
shows lower; the Heltec, with whatever cell it has, uses the same curve unchecked.

Another node's battery (the status of a repeater or room: M9 Manage page, Heltec node menu, web node card,
`battery_percent` in USB `remote`) goes through a curve of its own, `nodeBatteryPercent`: the usual Li-ion one, 100 % at
4.20 V, 35 % at 3.70 V, 0 % at 3.30 V. It is shown with "~" because the cell is unknown: a LiFePO4 pack, for one, reads
as nearly empty. No percentage is shown for 0 V (no battery reported) or outside 2.5–4.4 V.

## Battery log

`src/apps/BatteryLog.cpp` keeps the battery voltage every 5 minutes for 48 hours (576 points) and, for each
point, what was on for most of it: USB power, the screen, Bluetooth, Wi-Fi, the GPS and the CPU above 80 MHz.
It also counts how long each function has been on since the last charge: the counters restart when USB power
goes away after the battery reached 4.1 V or gained 0.1 V. The log is saved to LittleFS
(`/meshmesh/battery.0|1`) every hour and on power off; a restart leaves a gap in the line.

- M9: Home → Battery (just above Settings). The charge over 24 hours (Left/Right: 48), with USB power (green) and screen-on time
  (blue) under the line, the drain rate and the time left, then the functions sorted by their estimated use
  (Up/Down scrolls).
- The device page: Modules → Battery, the same chart and list. USB/BLE: `battery log` (JSON: `mv`, `flags`,
  `drain`, `since` and `use` with `ma`, `s` and `mah` for each function).

The line is measured; the list is **estimated**. The board has no current sensor, so each function's time on is
multiplied by a typical current for its parts (the table `Ma` in `BatteryLog.cpp`: processor 22 mA awake at 80 MHz
and 18 mA more at 240 MHz, scaled to the clock (9 mA at 160); its time is the time awake, light sleep adds 1 mA to its charge but not to its time; M9 backlight 10–60 mA by brightness, GPS 15 mA on the M9 and 25 mA on the Heltec, BLE
10 mA plus 10 mA with a connection, Wi-Fi 90 mA, LoRa receive 5–6 mA, transmit 120 mA (M9) or 250 mA (Heltec)
for the packets' time on air, other parts 3–5 mA). These numbers have not been measured on our boards; replace
them with measurements from a USB power meter when they exist. The drain rate is a straight line through the
charge of the last stretch on battery (at least an hour, at most 6), so it follows the voltage curve and is
only a rough guide on the flat middle of a Li-ion cell.

## Low battery

Both boards average the battery voltage over a minute (so a transmit dip does not count) and, off USB power:
warn once at 20 % and once at 10 % (the screen lights, beeps and shows the charge), and at 3 % say
"Battery empty: turning off in 30 s" and then turn off as "Turn off" does (delayed writes flushed, deep sleep), so the
cell is not run flat with unsaved data. USB power within those 30 s calls it off. Charging re-arms the warnings.
The Heltec V4 has no USB sense pin and its battery reading is not yet checked against a voltmeter: it acts only after
it has seen a healthy battery (3.5 V or more) since boot, so a board on USB with an odd reading never turns itself off.
USB `battery simulate MV|off` feeds the guard a voltage as if on battery (checks); `battery guard` shows the
countdown, the minute's average and the last alert. Implemented in `src/apps/BatteryLog.cpp`.

## Notifications and retention

[Notifications, quick replies, channel priority and retention, periodic time and counting](notifications.md).
