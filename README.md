# Murmur

> A murmuration is a flock of starlings moving as one network, and a murmur is quiet talk.

This is the Bas on Tech MeshCore firmware

Murmur is a fork of [MeshMesh](https://github.com/IKrasnodymov/meshmesh) by IKrasnodymov and the MeshMesh contributors
(MIT, see `LICENSE`). Since the fork the code and UI have changed so much that it goes its own way.

Differences from MeshMesh:
- Murmur supports ThinkNode M9 and Heltec v4
- Murmur supports English
- Battery usage, Murmur draws a lot less power
- List interface for quick navigating
- Compact chat message list
- Quiet hours for notifications
- Battery drain chart
- Spectrum analyser
- Packet viewer
- Optimized power consumption for better battery life
- Track repeater while walking around to pinpoint their position
- Lists possible channels to join based on heard packages
- Send messages with newlines

---

**Website and one-click browser install: https://murmur.basontech.com/**

Off-grid messaging firmware for the ThinkNode M9 and Heltec V4 LoRa devices. Messages hop by radio from device to
device, with no internet, no cell network and no servers. The radio layer is
[MeshCore](https://github.com/meshcore-dev/MeshCore), so Murmur nodes talk to standard
MeshCore nodes.

<p>
<img src="site/img/m9-home-en.png" width="24%" alt="Home screen">
<img src="site/img/m9-chat-en.png" width="24%" alt="Direct chat">
<img src="site/img/m9-radar-en.png" width="24%" alt="Signal radar">
<img src="site/img/m9-spectrum-en.png" width="24%" alt="Spectrum analyser">
</p>

## Features

- **Chats** — direct and public messages, ✓✓ delivery receipts, retries, route shown per message; reply, copy (into the message or to a clipboard to paste in another chat), resend or delete a message; a mark when no repeater passed a post on; on the M9, MNU on Chats marks a chat unread, pins up to 8 chats to the top or marks every chat read; every single-character emoji (about 1,400) and country flags drawn on the screens, in colour on colour screens (0.32.0).
- **Channels** — up to 8 MeshCore channels: join by #hashtag, `meshcore://` link or QR code, name and key;
  create a private one, invite contacts by direct message, find channels heard on air. [docs/channels.md](docs/channels.md)
- **Regions** — MeshCore flood scope: a default region and one per channel, a search of the regions nearby repeaters serve; repeaters set up with the `region` commands. [docs/regions.md](docs/regions.md)
- **Backup** — settings, channels with keys, contacts, Quick Send, counters, character sheets and, optionally, the node key in one JSON file from the device web page; a restore shows what will change and writes only what you tick, to the same or another board (0.30.0). [docs/backup.md](docs/backup.md)
- **Offline maps** — OpenStreetMap with relief and contour lines on the M9's SD card, missing tiles fetched over home Wi-Fi; nodes, direct links and GPS on the map; the web page draws a node map for either board.
- **Wardriving** — a coverage map of the mesh: packets heard and channel pings with the repeaters that pass them on, logged with a trusted GPS position; Wi-Fi and Bluetooth too; export to CSV, GeoJSON, KML and WiGLE. [docs/wardrive.md](docs/wardrive.md)
- **Nearby nodes** — signal, hops, distance and bearing; contacts, repeaters and rooms. Search by name, favourites listed first with a star (shared with the MeshCore app) and in Chats even before the first message. Your own contact QR for the MeshCore app, and "Erase all but favourites" with a minute to undo it; favourites and the nodes you chat or play with stay.
- **Signal radar** — Wi-Fi, Bluetooth and LoRa around you, with “warmer / colder” homing. “Track” on a repeater asks
  it to answer every few seconds, so you see whether you are getting closer, without trusting its advertised position.
- **Radio area** — the country where the board is used (every country of the regional presets, Europe for the rest of Europe, or Other): it sends only on that country's frequencies, and only listens until one is chosen. [docs/radio-area.md](docs/radio-area.md)
- **Time zones** — local time with summer time for Europe, North America, Brazil, Southeast Asia, Australia and New Zealand, or a fixed UTC offset; set with the country, from the site installer, or in Settings. [docs/time-zones.md](docs/time-zones.md)
- **Units** — distances in metres and kilometres or in feet and miles (Settings; a board set up for the United States starts in feet and miles).
- **Themes** — the M9's screen in Midnight (dark, the default), Daylight (light), Sunlight (light, high contrast), High contrast (dark), Night red or Night green (one colour on black, maps too, for use in the dark) or Retro DOS (only the 16 DOS colours); Settings → Screen & device, shown as you choose.
- **Time format** — 24-hour (21:05) or 12-hour (9:05 PM) times on the screens and the web page (Settings; a board set up for the United States starts with 12-hour).
- **Packet log and airtime** — every packet heard and sent (type, route, hops, SNR, who) and our share of the hour against the EU duty cycle. [docs/packets.md](docs/packets.md)
- **Blocking** — drop a node's messages and adverts, or a channel sender's posts, on this device. [docs/blocking.md](docs/blocking.md)
- **Battery** — a 48-hour charge chart with an estimate of what used the battery; warnings at 20 % and 10 %, and a safe automatic power-off at 3 %. [docs/power.md](docs/power.md)
- **Position privacy** — adverts carry your position only if you turn it on, every position sent can be rounded to a 100 m, 1 km or 5 km cell, and contacts get telemetry only when you allow it. [docs/privacy.md](docs/privacy.md)
- **Updates over Wi-Fi** (M9) — Home shows when a newer firmware is out; the board downloads, checks and installs it itself when you say so, and goes back to the old one if it does not start. [docs/update.md](docs/update.md)
- **Spectrum analyser** (M9) — the LoRa radio sweeps the 863–870 MHz band or 150–960 MHz: a live trace with peak hold, a waterfall and your mesh channel marked. The mesh does not receive while it sweeps. [docs/spectrum.md](docs/spectrum.md)
- **Motion sensor** — two boards detect a person walking between them (Wi-Fi CSI).
- **Chess** with your contacts over the mesh, and Klondike solitaire on the M9.
- **Checkers and sea battle** with your contacts over the mesh (0.33.0): Russian draughts and a 10×10 sea battle, each move an acknowledged message, no rating; all games sit in a Games folder of the menu, and folders can be created, renamed, hidden and filled on the web page. [docs/games.md](docs/games.md)
- **Mesh pet** — a Tamagotchi-like pixel creature on every board that feeds on radio traffic, grows up and can die of hunger or loneliness. [docs/pet.md](docs/pet.md)
- **Dice** — the DIC3R dice roller on every board: RPG pools and formulas (2d6+1, d20, d66, d%), a Warhammer grid with a success threshold and a character sheet of blocks (stats, tracks, marks, abilities that roll and spend) with D&D 5e and R.E.T. templates, built on the web page and sent to a contact over the mesh; the same on the screen and the web page. [docs/dice.md](docs/dice.md)
- **Repeater and room server modes** — chosen at boot (M9 screen, Heltec button) or in Settings,
  on the web page, over USB: the device becomes a stock-compatible MeshCore repeater or room server
  with admin login and remote CLI from the MeshCore app; key, contacts and history stay.
  [docs/repeater.md](docs/repeater.md)
- **MeshCore apps** — the stock MeshCore apps connect over Bluetooth or USB and work with the board's chats, contacts and channels (chess, the pet and the dice stay on the board's screen and web page). [docs/companion.md](docs/companion.md)
- **GPS and compass**, position sharing, lock screen.
- **Web interface** over the device's own Wi-Fi access point or the home Wi-Fi it joins (M9).
- **Device UI in English** (Dutch is planned); the web interface too.

## Boards

| Board | Status |
|---|---|
| Elecrow ThinkNode M9 (keyboard, 320×240 screen) | tested on hardware |
| Heltec WiFi LoRa 32 V4 (OLED, one button) | builds; not yet tested on hardware |
| Heltec WiFi LoRa 32 V4-R8 (8 MB PSRAM revision) | builds; not yet tested on hardware |

This fork supports only these boards; the original MeshMesh also builds for nRF52 and other ESP32 boards.

## Install

**Browser:** open the [website](https://murmur.basontech.com/#install) in Chrome or
Edge on a computer, pick your board and the device language, press **Install**. Updating Murmur
keeps your key, contacts, settings and history; tick “Erase device” only when coming from other firmware.

**esptool:** download the board's zip from the website and run

```sh
python -m esptool --chip esp32s3 --port PORT write-flash --flash-mode dio --flash-freq 80m --flash-size 16MB \
  0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
```

Default radio: the Netherlands preset, 869.618 MHz, BW 62.5 kHz, SF7, CR4/5 — change it in Settings → Radio: pick your
region's preset, or Custom (the first in the list) to type the frequency (150–960 MHz) and set BW, SF and CR yourself;
the web page's Radio settings have the same list. All nodes of a network must match. Follow your country's radio
regulations and use an antenna made for the band.

## Build

```sh
python3 -m venv .venv
.venv/bin/pip install -r tools/requirements.txt
.venv/bin/pio run -e m9            # or heltec_v4, heltec_v4_r8
.venv/bin/python tools/build/package.py m9
```

The screen UI can be rendered on a computer without a board: `tools/ui_preview/build.sh m9 OUTDIR en`.

Theme colours (`0xRRGGBB` in `src/ui/themes/*.h`) get VS Code's colour swatch and picker with a small
local extension: `tools/vscode_hex_color/install.sh` (or `install.sh code-insiders`), then reload the
window. Hover a swatch to pick a colour; it is written back as `0xRRGGBB`. Other files can be enabled
with the `hex0xColor.include` glob setting.

## Documentation

Detailed documentation: [channels](docs/channels.md), [regions](docs/regions.md), [backup](docs/backup.md), [MeshCore compatibility](docs/meshcore-migration.md),
[repeater and room modes](docs/repeater.md), [notifications, quick send and the quick counter](docs/notifications.md),
[privacy](docs/privacy.md), [blocking](docs/blocking.md), [packet log and airtime](docs/packets.md), [power and battery](docs/power.md),
[spectrum analyser](docs/spectrum.md), [checkers, sea battle and folders](docs/games.md), [wardriving](docs/wardrive.md), [MeshCore apps](docs/companion.md),
[chess protocol](docs/chess.md), [mesh pet](docs/pet.md), [dice](docs/dice.md), [map format](docs/maps-format.md), [comparison with MeshCore](docs/feature-parity.md),
[hardware verification](docs/verification.md).

Not verified yet: LoRa range, GPS accuracy under open sky, compass accuracy, relaying through a
third repeater. Not implemented: voice, route planning, updates over Wi-Fi on the Heltec V4 (the M9 has them, [docs/update.md](docs/update.md)).

## License

[MIT](LICENSE). Bundled MeshCore (`lib/MeshCore`) keeps its own MIT license. Screen emoji are drawn from [Twemoji](https://github.com/jdecked/twemoji) graphics by Twitter, Inc and other contributors, [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). Text on the M9 screen is drawn with [Inter](https://rsms.me/inter/) by Rasmus Andersson, [SIL Open Font License 1.1](i18n/fonts/inter/OFL.txt). Map data ©
[OpenStreetMap](https://www.openstreetmap.org/copyright) contributors; the M9's built-in base map is drawn from
[Natural Earth](https://www.naturalearthdata.com) (public domain). The radar idea follows
the RSSI tracker and radar HUDs by [Stevee87](https://github.com/Stevee87).
