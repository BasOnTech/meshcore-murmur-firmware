# Murmur verification

What was checked on the boards for each Murmur release, newest first. Building or packaging an image is not a
hardware check, and a result belongs to the image it was taken on, not to every image with the same version.

> **1.18.0, M9 (30 December 2026): fixes ported from upstream MeshMesh 0.34.1–0.37.1.** 210d85b (build 621) on the user's
> M9 (v1.1), boot 536; the Heltec V4 and V4-R8 were only built and the full pass was not run. Over USB as a MeshCore app
> for 55 s on the live mesh: device query and app start answered, the 4 packets the radio received (`rx` 6 → 10) all came
> as copies (0x88, 40–138 bytes, SNR 12.25 to -7.75 dB), and no stray byte between the frames; no restart, radio error 0.
> On the computer only (`tests/companion_check.py`, the screen preview): the app's own time on channel messages, relay
> moments, a post after a damaged header, GPS off on Module health. Open on a board: an app's count of repeats, ACKs
> beside a relaying board, the LR1110 after real damaged headers, and USB replies while Wi-Fi turns off.

> **After 1.13.0, M9 (19 December 2026): "What's new" before an update.** cd90530 with the change uncommitted, installed
> on the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built and the full pass was not
> run. The page was then opened with MNU. The site had no `firmware/changes.txt` yet, so a test
> build counted itself as 1.0.0, and after the first check downloaded the site's `changelog.json` in its place and put the
> real list of 17 versions in the buffer. Over HTTPS: the missing file (HTTP 404) left the update offered; OK on the empty
> page checked again and got the 47 KB file, cut at the 16 KB of the buffer; the page scrolled by rows and pages to its
> last row (USB `uikey`) and looked right in a screenshot. Found there: after an HTTP error the next request on the same
> connection read the rest of the error page and failed; `get()` in `src/net/Internet.cpp` now closes it. The
> two buttons that replaced MNU (Install and What's new) and the hint below the saved networks on Internet over Wi-Fi are
> in the last image installed (boot 506, 132 messages kept) but were looked at only in the preview. A later image (2e8ed95 with
> uncommitted changes, boot 507) has the list of its own version built in: with Wi-Fi off, Settings → Firmware info →
> What's new opened it and scrolled (screenshot, USB `uikey`). Not checked: the
> published `changes.txt` itself, the physical keys.

> **After 1.13.0, M9 (19 December 2026): text commands from a table.** 88 safe USB commands answered the same on an M9
> before and after a6d0745; four differed only in live data (packets heard, a long reply cut by the USB-serial bridge).
> Commands that change or erase something were compared only by their names and order. No hardware check is recorded for
> the node name check (51fdee6) and the dice formula fix (3b729cf) of the same day: they are checked on the computer
> (`tests/companion_check.py`, `tests/dice_check.py`).

> **1.13.0 (16 December 2026): no hardware check recorded** for the Join button under a channel link (98b1868), the tiles
> loaded over Wi-Fi in Saved maps (42ebe1d) and the text of the empty list (0f87f66).

> **After 1.12.0, M9 (16 December 2026): line breaks in the chat composer.** 8b938a4 with uncommitted changes installed on
> the user's M9 (v1.1) with `pio run -e m9 -t upload` (boot 491). The physical Shift+Enter arrived as a plain Enter
> (0x0d), so CTRL breaks the line. Over USB key events CTRL in typed text put a line break at the cursor, and with
> nothing typed opened Settings; nothing was sent. The field growing to 6 rows was looked at only in the preview. Not
> checked: the physical CTRL key and sending such a message. The Heltecs were not built; the full pass was not run.

> **1.12.0, M9 (15 December 2026): Retro DOS with the normal fonts and corners.** Build 542 (3154b8d with uncommitted
> changes) installed on the user's M9 (boot 488); `config` unchanged. The theme survived a restart (boot 489), the home
> screen was read back with the normal fonts, and the theme was set back to `midnight`. Home draws in 33 ms, the map in
> 105 ms. In the preview the theme's screens hold only the 16 colours. The panel itself was not checked, the Heltecs
> were not built and the full pass was not run.

> **After 1.11.0, M9 (15 December 2026): OK in the settings goes to Save.** Build 540 (0c2f4bd with uncommitted changes)
> installed on the user's M9 (boot 487). Over USB key events OK on Brightness did nothing while no value was changed and
> selected Save changes after one was; the change was discarded and `config` is unchanged. Saving that way and the Radio and GPS pages' hints were checked only in the preview; the
> physical keys and taps were not checked. The Heltecs were not built; the full pass was not run.

> **After 1.11.0, M9 (15 December 2026): Retro DOS theme.** Build 539 (2855a3b with uncommitted changes) installed on
> the user's M9 with `pio run -e m9 -t upload` (boot 484); `config` unchanged. Over USB `set {"theme":"dos"}` survived a
> restart (boot 485); the home screen and the map were read back, and the theme was set back to `midnight`. `uiperf`:
> home draws in 35 ms and the map in 91 ms (Midnight earlier that day: 17 and 44 ms), for the pass over the frame and
> the dithered map. In the preview all screens but the one that shows the next theme hold only the 16 colours; 28 of
> them were looked at. The panel itself, choosing the theme with the physical keys and the web page's row were not
> checked. The Heltec V4 and V4-R8 were only built; the full pass was not run.

> **After 1.11.0, M9 (15 December 2026): Night green theme.** An uncommitted image on a5931b3 installed on the user's M9
> with `pio run -e m9 -t upload` (boot 482); `config` unchanged. Over USB `set {"theme":"green"}` survived a restart
> (boot 483), one frame was read back in green, and the theme was set back to `midnight`. The other screens were looked
> at only in the preview; the panel in the dark was not. The Heltec V4 and V4-R8 were only built; the full pass was not
> run.

> **After 1.11.0, M9 (15 December 2026): screen themes.** Build 538 (a5931b3 with uncommitted changes) installed with
> `pio run -e m9 -t upload` (boot 480); every other setting in `config` kept. Over USB `set {"theme":"daylight"}` saved
> and survived a restart (boot 481), an unknown code was refused, and the theme was set back to `midnight`. Frames read
> back from the board: the lock screen in Daylight, the map in Night red. `uiperf`: the lock screen draws in 12 ms in
> Midnight and Daylight and 18 ms in Night red (its pass over the finished frame); the map 44 ms in Midnight and 74 ms
> on average in Night red, its first frame included. All other screens in the five themes were looked at only in the
> preview; legibility on the panel, in sunlight and in the dark, and choosing a theme with the physical keys were not
> checked, nor the web page's row. The Heltec V4 and V4-R8 were only built; the full pass was not run.

> **After 1.11.0, M9 (15 December 2026): time format.** Build 537 (74e3140 with uncommitted changes) installed with
> `pio run -e m9 -t upload` (last boot 478); every other setting in `config` and 131 messages kept. Over USB
> `set {"time_format":"12h"}` saved, survived a restart (boot 479) and was set back to `24h`; `25h` refused. The
> 12-hour screens of the M9 and the Heltec were looked at only in the preview, the web page only in the demo in
> Chrome. The Heltec V4 and V4-R8 were only built; the full pass was not run.

> **After 1.11.0, M9 (15 December 2026): firmware update over Wi-Fi.** 3aee3f5 with the uncommitted updater, installed on
> the user's M9 (v1.1) with `pio run -t upload`; the full pass was not run. The published site had no `bytes` in `release.json` yet, so a
> test build filled in the size and treated the published build 523 as newer; everything else was the shipped code.
> Over HTTPS from the site: the release was found 15 s after Wi-Fi was turned on, with Home still on Chats; a wrong
> SHA-256 was refused after the whole download and the running firmware stayed; cancelling at 10 % stopped it; the update
> started with the menu keys (USB `uikey`) took 2 min 11 s for 3.5 MB, restarted into build 523 in the second slot and kept
> 271 messages, the contacts and NVS. An image that calls `abort()` at the start, written to the free slot over USB
> and chosen for booting, crashed once and the bootloader went back to the old firmware (`went_back` true). A trial image
> was confirmed by a requested restart before 30 s and, in another run, at 30 s. Not checked: an update between two builds
> that both have the updater with the published `release.json`, on battery, with a weak network, LoRa traffic
> during a download, the physical keys.

> **After 1.11.0, M9 (15 December 2026): a channel left returns to the ones heard on air.** An uncommitted image on
> e14f1ae installed on the user's M9 (v1.1) with `pio run -e m9 -t upload` (boot 450); the Heltec V4 targets were only
> built and the full pass was not run. Over USB `#pi4fld`, heard on air, was joined (gone from the list), left (listed
> again with its packet count) and was still listed after a USB `restart`. Packets counted while a channel is joined are
> checked on the computer only (`tests/channels/onair_check.cpp`).

> **After 1.11.0, M9 (15 December 2026): channels heard on air kept over a restart.** An uncommitted image on 94ce5ac
> installed on the user's M9 (v1.1) with `pio run -e m9 -t upload` (boot 446); the Heltec V4 targets were only built and
> the full pass was not run. Three channels heard on air (`#pi4fld`, `#amersfoort` and the unknown A8) were listed after
> a USB `restart` (boot 447) with the same packet counts and RSSI and the right ages. Channels that share a hash byte, a
> full list and a damaged file are checked on the computer only (`tests/channels/onair_check.cpp`).

> **After 1.11.0, M9 (15 December 2026): names for the channels heard on air.** Uncommitted images on b7ca538 installed
> on the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 targets were only built and the full pass was
> not run. With 2989 built-in names (boot 444) the three unjoined channels heard in about 7 minutes of real traffic were
> all named, `#hsnl`, `#amersfoort` and `#test`. The image with the community catalogue added, 5402 names, starts (boot
> 445) with its 131 messages and 6 channels; internal heap as before, 47 KB more PSRAM for 64 heard channels. That the
> listed names open real keys: the 104 keys published on meshwiki.nl equal the ones derived from the names. Not checked:
> a name learned from a chat naming a channel, the full list of 64, and the time the attempts take.

> **After 1.11.0, M9 (13 and 15 December 2026): battery percentage from the cell's measured curve.** A full 51-hour
> discharge of the M9 gave the curve (8a1c84a): the generic one before it read 35 % at 3.70 V with about 7 % left. The
> cell reads about 4.30 V right after a full charge, so the curve now goes on to there (81fca14). A second discharge, 25
> hours down to 3.88 V, matched the expected charge within 1-2 points. Not checked: another M9's cell, the Heltec.

> **After 1.10.1, M9 (11 December 2026): the chat history read at start without a heap allocation per key.** An
> uncommitted image on 6f24f5a installed on the user's M9 (v1.1) with `pio run -e m9 -t upload` (boot 430); the
> Heltec V4 was only built. The full pass was not run. Boot-trace images (`-D MM_BOOT_TRACE`) with temporary timing:
> `meshRadio.begin()` took 2.0 s of a 4 s start, 1.3 s of it reading a 240 KB `history.jsonl` (684 rows); parsing
> took 594 ms, ~40 µs a key, because ArduinoJson 7 allocates every key and string and the heap here takes
> ~1700 cycles an allocation and ~920 a free (counted with interrupts off; a counting loop ran at full speed).
> With the arena: parsing 282 ms, the radio step 1.99 → 1.50 s, USB ready 5.51 → 4.83 s after the reset; 241
> messages restored as before. An internal-RAM arena or document was no faster than PSRAM. The rest of the time is
> code fetched from flash (16 KB instruction cache, DIO): reading the fields 249 ms, the SD 230 ms.

> **After 1.10.1, M9 (11 December 2026): changed rows hashed while they are sent.** An uncommitted image on a8bc833
> installed on the user's M9 (v1.1) with `pio run -e m9 -t upload` (boot 401); the full pass was not run. `uiperf`
> over the same key sequence as below: the longest flush (a whole frame) 24.1 → 16.7 ms (the bus alone needs 15.4),
> averages Home 16.1 → 11.0, Chats 20.9 → 14.5, a chat 15.3 → 10.7, the map 17.0 → 11.3 ms. The radio kept
> receiving and map tiles loaded from the SD; no restart. Not checked: the picture on the panel by eye.

> **After 1.10.1, M9 (11 December 2026): screen frames sent by DMA, chat line counts remembered.** Uncommitted
> images on 8756c6e installed on the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 was only built.
> The full pass was not run. `uiperf` over the same key sequence (Home, Chats, a chat, the map): temporary timing
> images spent 6.3 ms a frame hashing rows, 2.5 ms gathering columns and ~18 ms in Arduino's SPI writes
> (SPI clock register at 80 MHz, so the time was its 64-byte chunks); the longest flush (a whole frame) 46 → 24 ms
> with DMA on SPI3 (boot 398), averages Home 25.6 → 16.1, Chats 37.8 → 20.9 ms. Chat drawing 24.7 → 21.2 ms on a
> chat with a few messages (boot 399). After the flushes the radio kept receiving (15 packets in 193 s) and map
> tiles loaded from the SD; no restart. The simulator's 308 M9 screens match the previous code except message
> times. Not checked: the picture on the panel by eye, sending over LoRa during screen updates, the physical keys.

> **After 1.10.1, M9 (11 December 2026): map tiles read ahead and a scaled placeholder.** Uncommitted images on
> fa692c9 installed on the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built.
> The full pass was not run. The ROM's CRC-32 and a 1 ms pause between read passes (boot 392): a 155 KB tile
> 159 → 156 ms (CRC 14 → 9 ms), every tile still passed its CRC. Prefetch (boot 393), offline at zoom 10: after
> `map reload` the view (0.79 s) and then the ring and the view one zoom out on the SD were read within 2 s; pans
> in four directions, a zoom out and back in read no tile and did not wait. A zoom in to an uncached zoom 11 showed
> the zoom 10 view scaled 2x at once (screenshot), then the sharp tiles in the same places. 21 tiles in memory:
> PSRAM free 6.4 → 4.0 MB. No restart, no damaged tile. Not checked: an area with internet tiles (prefetch must not
> download), the physical keys.

> **After 1.10.1, M9 (11 December 2026): a resting loop with the screen on, the keyboard bus at 400 kHz.**
> Uncommitted images on d8857a7 installed on the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 and
> V4-R8 were only built. The full pass was not run. A temporary profile with switches in one image (boot 389), 10 s
> windows on an idle lit screen: the 2 ms pause ran the loop ~320 times a second, 29 % busy; the 10 ms wait ~110
> times, 15 %; with the keyboard bus at 400 kHz 12 % (a key read 800 → 334 µs). A map view read its tiles as fast
> as before (148 ms for 139 KB). The final image (boot 390) found the keyboard. Not checked: the physical keys at
> 400 kHz and the latency of a first key, the current saved, the Heltec on hardware.

> **After 1.10.1, M9 (11 December 2026): faster map reading from the SD.** Uncommitted images on 353a797 installed on
> the user's M9 (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built. The full pass was not
> run. Offline at zoom 11, `map reload` then `map info`: the old loader with timing only (boot 378) took 6.4 s for
> the view's four tiles (~1.5 s for a 154 KB tile); 20 MHz, 4 KB reads for 8 ms per pass, the next tile at once and
> one open per tile (boot 379) 1.12 s; 20 ms per pass (boot 380) 0.96–0.98 s (~215 ms a tile). Panning and zooming
> loaded every tile the card has (the two missing ones are not on it, `map tile` confirmed); no restart, no damaged
> tile. The notice "Reading map from SD..." shows only after 2 s of waiting (boot 381): the view after
> `map reload` was complete in 0.98 s; a USB screenshot is too slow to catch the notice's absence during a load, so
> that part is untested. A loop profile (temporary, boots 384–385) showed ~350 ms of each ~1 s view spent
> redrawing partial frames; with redraws held while a view reads (boot 387, the final image): zoom 9 (197 KB tiles)
> 0.89 → 0.74 s, zoom 11 0.96 → 0.83 s; 16 KB reads instead of 4 KB changed nothing (142 ms per 197 KB tile).
> Panning and zooming after it showed complete views (screenshot); no restart, RX 10 / TX 1 during the checks.
> Not checked: other SD cards at 20 MHz (the fallback to 4 MHz has not run), LoRa reception while a view loads,
> the physical keys.

> **After 1.10.0, M9 (10 December 2026): battery percentage on plugging in and out.** Installed on the user's M9
> (v1.1) with `pio run -e m9 -t upload`; the Heltec V4 was only built (it has no USB sense pin, unchanged). Before,
> 49 % became 74 % on plugging in. With the charger's lift taken off (`Hardware::batterySample`, `docs/power.md`):
> 61 % on battery stayed 61 % on plugging in; the charger lifted the measured voltage by about 140–150 mV. Unplugging
> after a charge first read 72 % falling every few seconds against 66 % on the charger, from the cell's raised
> voltage; with the estimate held for 5 minutes after unplugging the user saw the percentage stay steady both ways.
> Not checked: a full charge to 100 % (the lift's fade above 4.17 V), the Heltec, the full pass.

> **After 1.9.0, M9 (9 December 2026): radio area.** Uncommitted images on e079901 installed on the user's M9 (v1.1)
> with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built and rendered in the preview. The full pass
> was not run. First image (four areas, boot 350): the update kept the settings (869.618 MHz, Netherlands, region
> `nl`) and guessed Europe; an advert went out (TX 0 → 1); `set` and `radio try` with 915 MHz refused. Second image
> (a country per preset, boot 351): `area list` gave the 17 areas; `area nl` kept the channel, preset and region;
> 915.8 MHz refused with the Netherlands' bands; an advert went out (TX 0 → 1); Settings → Radio → Radio area opened
> the list on the Netherlands and BACK returned (USB `uikey`, not the physical keys). Third image (boot 352): Radio
> area moved to row 1, above Preset; OK on it opened the list, BACK returned to row 1, the preset is row 2. Fourth
> image (boot 353): `radio presets` in the Netherlands lists EU/UK (Narrow), EU/UK (Deprecated), both EU 433 MHz,
> Netherlands and Netherlands (Limburg); the settings kept. Fifth image (boot 354): `area gb` moved the
> Netherlands preset to EU/UK (Narrow) and dropped region `nl`; `area nl` then kept EU/UK (offered there); the
> owner's settings were set back with `set` (Netherlands, 869.618/62.5/SF7/CR5, region `nl`, the previous profile
> as before). Sixth image (boot 355): `radio presets us` lists USA and USA - Southern California, `nl` the six
> above, `other` all 27, `xx` is refused; the settings kept. The country-then-preset screens (M9 list after a
> country, Heltec Area → Preset → Save, the web card) and the site installer (time zone guess, the three tags in
> the flashed table) are checked only in the preview, the web demo and headless Chrome; no board has yet been
> installed from the site with an area, and the installer tags have not been read back on hardware. Seventh image (boot 356):
> time zones. The update moved the saved offset +60 with area `nl` to Central Europe (`status` `time_zone`
> Europe/Amsterdam, `local_offset` 60 in December); `timezone America/New_York` gave −300 and was set back;
> `timezone Mars/Base` refused; radio settings unchanged. The DST rules are checked against the IANA data on the
> host (`tests/time/zone_check.py`); a switch to summer time has not been seen on a board, and the installer's
> `MMTZ:` tag only in headless Chrome. Eighth image (boot 358): units. `set {"units":"imperial"}` saved and
> `metric` restored it, `furlongs` refused; the screens in feet and miles (M9 map scale bar 500 ft, the Units row)
> only in the preview, the web page's distances only in headless Chrome. Not checked on hardware: a new
> install without an area (listen only, the boot list; checked in the preview), an area outside Europe on a board, a
> 915 MHz board, the web page served by a board (checked with the demo in Chrome).

> **After 1.9.0, M9 (8–9 December 2026): platform upgrade.** espressif32 6.11.0 → 9.0.0 (Arduino-ESP32 2.0.17 → 4,
> ESP-IDF 4.4 → 6.1), RadioLib 8, NimBLE-Arduino 2, ArduinoJson 7. Branch images installed on the user's M9 (v1.1)
> with `pio run -e m9 -t upload`, last 8e34b59; the Heltec V4 and V4-R8 were only built (no board at hand). The
> full pass was not run. Kept across the update and back: NVS settings, LittleFS (192 contacts, the history); going
> back crashed as Bluetooth started on pairings stored by NimBLE 2 until 8131fc8. Checked: LoRa receive and send
> (overnight 7926 packets in, 97 out, no restart), the spectrum (~1 s a sweep), the display, flash and crypto self
> tests, the radar (Wi-Fi sweeps take 4.8 s instead of 3.4 s; Bluetooth scan), Internet over Wi-Fi (online in 6 s,
> NTP, HTTPS map tiles), light sleep (94 % of a night) and waking it over USB-UART. Internal heap free (largest
> block) before → after: boot 146.5 (131) → 147.4 (106) KB; Bluetooth on 94.1 (82) → 104.1 (63); radar 60.5 (51)
> → 56.9 (32); map tiles 62 (30) → 85 (39). Bluetooth: status and the full history from a Mac; the owner paired
> MeshCore One on an iPhone and reported it working (after f009fe8). Overnight on battery (screen dark, Bluetooth
> off, indoors, 997ab76): 4308 → 4096 mV in 11 h; 4200 → 4096 mV took 5.9 h, about the rate of 1.6.0's
> 4200 → 4070 mV in 7.5 h (one night each). The backlight flashing in light sleep (Arduino 4's ledcWrite) was seen
> by the owner and fixed in 997ab76; none seen in the evening after it. Long USB replies lose a few bytes on this M9's
> CH340 link with either firmware (4 of 8 48 KB message lists short on 077fa44, 3 of 8 on the branch). Not
> checked: the Heltec boards, Wi-Fi CSI and the BLE probe (two boards), the device web page over the access point,
> a GPS fix, repeater and room modes, power on a meter.

> **After 1.8.0, M9 (8 December 2026): About page.** Installed on the user's M9 (v1.1, build 459, `-dirty` on
> b9daf08) with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built and rendered in the preview. The
> full pass was not run. The user's saved menu order gained About just above Settings; Up twice from the top of Home
> opened it, OK showed the credits and BACK returned to Home. The owner saw the page on the screen (QR, version,
> build, revision, board). Scanning the QR with a phone was not tried.

> **After 1.8.0, M9 (8 December 2026): keyboard light.** Installed on the user's M9 (v1.1, `-dirty` on c97e379)
> with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built. The full pass was not run. The keyboard
> controller held duty 127 in register 2 after power-on. Seen by the owner: writing a duty lights nothing by itself
> (the screen woken over USB, keys dark); a key press lights the keys at that duty, clearly brighter at 100 %, dimmer
> at 30 %, and 0 keeps them dark. The 30 % was set on the M9's Screen & device page through USB keys and saved;
> 0 survived a restart. Not checked: the web page's slider in a browser, a v1.0 keyboard.

> **1.6.0, M9 (5 December 2026): GPS rest kept while the board is still.** Installed on the user's M9 (v1.1,
> `-dirty`) with `pio run -e m9 -t upload`; the Heltec V4 was only built (it has no motion sensor and is unchanged).
> The full pass was not run. Indoors, no fix: logged once a minute for 40 minutes without a restart. Lying still, the
> accelerometer's noise never counted as motion (0.04 g threshold); two touches by hand were seen. A touch during
> the 10-minute rest started the next search on time (900 s); untouched through the following 15-minute rest, the
> GPS stayed off when it was due (`gps_still_rests` 1, still off 5 minutes later). Not checked: a fix held while
> still (needs sky), gentle motion such as a slow car, the one-hour search.
> On battery overnight (the M9's battery log, 15.5 h, screen mostly dark, Bluetooth off, indoors): 4331 → 4029 mV;
> the GPS was on 2259 s (18 rests kept for stillness, 21 searches). The same 4200 → 4070 mV took 7.5 h with this
> image and 5 h the night before with 1.5.0 (no normal-mode sleep, GPS searching every 20 minutes): about a third
> less drain, in line with 62 → 39 mA on the USB meter. One night each, different traffic: not a lab measurement.

> **After 1.5.0, M9 (5 December 2026): light sleep in normal mode.** Installed on the user's M9 (v1.1, `-dirty`
> on a783dd8) with `pio run -e m9 -t upload`; the Heltec V4 was only built, not flashed. The full pass was not run.
> Measured with a USB power meter on the M9's USB input (5 V, battery full, so the charger's own draw is included),
> screen dark and Bluetooth off, normal mode: 62 mA (0.326 W) awake at 80 MHz as before, 39 mA (0.20 W) with
> `power usbsleep on`. Before a restart with Bluetooth switched off (the controller holding 240 MHz) and still
> charging: 1.3 W; screen lit: 1.48 W. In 900 s the board slept 5751 times for 568 s (the GPS's first 5-minute
> search kept it awake) and received 168 packets meanwhile; no restart. A physical key press woke the screen as
> before while it slept (0.1 s keyboard poll). Not checked: the current drawn from the cell on battery, messages and
> ACKs to a sleeping board, the Heltec's normal-mode sleep (button wake, native USB).

> **After 1.5.0, M9 (5 December 2026): homing on a repeater ("Track").** Installed on the user's M9 (v1.1, build
> 408, `-dirty`) with `pio run -e m9 -t upload`; the Heltec V4 and V4-R8 were only built, not flashed. The full pass
> was not run. Homing on a repeater sends a zero-hop trace with its 2-byte hash every 7 s (5 s minimum, 50 times the
> 141 ms ping on air); a repeater in direct range answered 14 of 14 pings in 93 s, 0.2–0.6 s after each, with its
> SNR of us (+9.5…+11.25 dB) and our RSSI of it (−90…−93 dBm); standing still, the trend stayed "steady". A
> repeater the M9 hears but that does not hear it (no answer to the 1-byte trace either) and one out of range got no
> answers, and the screen stayed on "No answer yet". Started from a repeater's card through USB keys (Track, then
> homing; BACK back to the card) and over USB (`radar do {"action":"track","node":ID}`); pings stop when homing
> ends. Not checked: the trend while walking, the airtime pause near the EU limit, the Heltec's "Track (radar)".

> **After 1.1.0, M9 (1 December 2026): battery log, spectrum analyser, low battery, blocking, airtime, packet log.**
> Installed on the user's M9 (v1.1) with `pio run -e m9 -t upload` (application only; settings and data kept); the
> Heltec V4 and V4-R8 were only built, not flashed. The full pass (`finish_on_hardware.py`) was not run.
> Battery log: `battery log` answers; the log stays empty on USB (charging); the drain rate and the per-function list
> are not checked against a night on battery, and the list's currents are assumptions (`docs/power.md`). Spectrum:
> Mesh sweeps in 0.8 s, Full in 2.7 s, floor about −110 dBm, −76 dBm at 945 MHz (GSM-900 downlink); pause and
> leaving the page give the radio back (39 packets received in 2 min after, an advert sent); release on lock or a dark
> screen not checked (`docs/spectrum.md`). Low battery: with `battery simulate` the guard warned at 20 % (3.62 V) and
> 10 % (3.55 V), started the 30 s power-off at 3 % (3.40 V) and called it off when "USB" came back; the screen took
> each alert; the board was not let to turn off (only RESET brings the M9 back) and no real flat battery was tried.
> Blocking: `block add/remove` saved and survived a restart; the screen preview blocks and unblocks from a direct
> chat's MNU menu; dropping a blocked node's packets on air was not checked (it needs a second board). Airtime: on the
> live mesh TX 0.35 % of the 10 % limit of 869.4–869.65 MHz and RX 16 % over the first 2 minutes. Packet log: 50
> real packets in 2 minutes (channel posts over 7–12 hops with 2-byte path hashes, "#Public" named, our advert as TX);
> the Packets page opened, froze and scrolled on the M9 through USB keys.

> **After 1.1.0, M9 (1 December 2026): Nodes menu (contact QR, erase all nodes); QR codes fixed.** Installed on the
> user's M9 with `pio run -e m9 -t upload`. Every QR code the boards drew (channel, contact, Wi-Fi) had all 15 format
> modules dark: `format()` in `src/mesh/Channels.cpp` called a lambda named `bit`, which Arduino.h's `bit(b)` macro
> replaced; the preview, without the macro, drew them right. Found by decoding an M9 screenshot (zxing-cpp and OpenCV
> read the preview's code but not the board's; the format word read back was 0x7FFF). After the fix both the contact
> QR (Nodes → MNU) and the Public channel's QR, screenshotted from the M9, decode: the contact link carries the
> board's name, its public key and type 1. The preview's Arduino.h now defines the macro and the scenario checks the
> format word. Scanning with a phone and adding the contact in the MeshCore app was not tried. "Erase all nodes" was
> checked only up to the armed confirmation (BACK left all 192 contacts); erasing was run in the preview, not on the
> board, to keep the user's contacts; `forget all` over USB does the same.

## Not checked on hardware

Open for the current firmware on the M9 and Heltec V4:

- everything on the Heltec V4: the current firmware was only built for it, and its screens rendered on a computer;
- a GPS fix under open sky, compass accuracy and axis orientation;
- LoRa range, forwarding through a third repeater, a repeater forwarding or refusing by region;
- radar direction finding and the CSI motion threshold with a person walking between the boards;
- homing on a repeater while walking (the trend towards and away from it), and its pause near the airtime limit;
- the physical buttons of the boards (checks use USB key events);
- the MeshCore apps from a phone over Bluetooth, other than MeshCore One on an iPhone (used by the owner, 1.9.0);
- the Heltec V4 battery voltage against a voltmeter and its drain on battery;
- a blocked node's packets dropped on air (needs a second board);
- malformed chess record pieces sent over the radio (on the computer only: `tests/chess/sync_check.sh`);
- installing a language from the site;
- the heltec_v4_r8 target (8 MB PSRAM) on that revision of the board.

## Before the fork

Murmur is a fork of [MeshMesh](https://github.com/IKrasnodymov/meshmesh). The checks of its releases 0.2–0.33 are
not kept here: they were made on other images, partly on boards this fork does not build. They remain in the Git
history of this file.
