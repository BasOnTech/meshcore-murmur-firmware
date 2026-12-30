# Working on Murmur

## Purpose and communication

Firmware for the Elecrow ThinkNode M9 and the Heltec V4. This fork builds only these two; upstream MeshMesh also built
for nRF52 and other ESP32 boards. Features, with their main source and document:

- Chats and channels (hashtag, link/QR, key, invitations; M9 Chats MNU: read marks, pins, renaming a user's chat on
  this board — `src/mesh/Aliases.cpp`, USB `alias`, `threadsMenu*` in `src/ui/UiChat.inc`; an M9 message with a channel
  link is shown as sent with a Join button under it, which opens a card that asks: `linkFocus`, `openLink`,
  `drawJoinCard`) — `src/mesh/Channels.cpp`,
  `docs/channels.md`.
- Pausing a channel (stays joined and listed, incoming messages dropped in `onChannelMessageRecv`, before the history and
  the companion app; sending and relaying go on): `channels::Policy::paused`, the byte of a former limit in
  `/meshmesh/channel-policy` — M9 Chats MNU and chat MNU (`channelPauseToggle`), web channel card, `channel do` policy
  `paused`; `status` `channels_paused`; `docs/channels.md`, check `tests/companion_check.py`.
- Channels heard on air (unjoined ones by hash byte, named by trying hashtags: the built-in list
  `tools/gen/channel_names.txt` plus the downloaded `channel_catalog.txt` → `tools/gen/channel_names.py` (`--update`) →
  `src/mesh/ChannelNames.h`, and those mentioned in the chats) — `src/mesh/OnAir.cpp` (saved in `/meshmesh/onair.bin`),
  M9 Nodes → Channels on air (`airList`), `docs/channels.md`, check `tests/channels/names_check.sh`.
- Regions (default and per channel, search at neighbouring repeaters, companion commands 54/55/63/64) —
  `src/mesh/Regions.cpp`, `src/mesh/RegionSearch.inc`, `docs/regions.md`, check `tools/hw/region_check.py`.
- Radio area (the country of every regional preset, Europe for other European countries, Other; `Config::area`,
  NVS `area`, numbers only appended): no TX until chosen
  (`Config::canTransmit`, checked in `startSendRaw`), channels outside it refused (`Config::allowed`), guessed once on
  update from the last preset; preset lists offer the area's own (`radioarea::offers`); chosen as country then
  preset everywhere: M9 boot/Settings list then its presets, Heltec Area and Preset rows, web card, USB
  `area`/`area list`/`radio presets CODE`, the site installer (`firmware/radio.json` from `tools/site/radio_json.py`;
  tags `MMAREA:` 0x8C10 and `MMP:` 0x8C20 in the table it builds) — `src/mesh/RadioArea.h`,
  `docs/radio-area.md`, check `tests/radio/area_check.sh`.
- Time zones with summer time (`Config::zone`, NVS `tz`, numbers only appended; Fixed keeps `utc_offset`): every
  local time goes through `Config::offsetAt`; set by the first area chosen (`zones::ofArea`), migrated once from
  +60/+120 in Europe, M9 Screen & device, web Screen settings (browser zone data), USB `timezone`, installer tag
  `MMTZ:` 0x8C40 — `src/core/TimeZone.h`, `docs/time-zones.md`, check `tests/time/zone_check.py`.
- Units (`Config::imperial`, NVS `imperial`, settings `units` metric|imperial; the first area United States sets
  imperial): every distance shown goes through `units::length`/`scaleBar`/`precision` (`src/ui/Units.h`) or
  `lengthText` (`web/js/core.js`); values, settings and messages stay in metres. M9 Screen & device, Heltec
  Settings, web Screen settings. Peak heights drawn into prepared map tiles stay in metres.
- Time format (`Config::hour12`, NVS `hour12`, settings `time_format` 24h|12h; the first area United States sets 12h):
  every time of day shown goes through `timetext::` (`src/ui/TimeText.h`) or `hourText` (`web/js/core.js`), never its
  own `%d:%02d`. M9 Screen & device, Heltec Settings, web Screen settings. The big clock fonts have digits only: AM/PM
  is drawn beside them in another face. Dates, durations, UTC offsets, logs and exports do not change.
- Screen theme, M9 only (`Config::theme`, NVS `theme`, an index of `themes[]` in `src/ui/Theme.h`: only append;
  settings `theme` midnight|daylight|sunlight|contrast|night|green|dos): Screen & device shows the one being chosen before Save
  (`chooseTheme`), web Screen settings. Check `tests/ui/theme_check.sh` (contrast of every theme).
- Radio settings test and previous profile — `radio try|keep|revert|previous`, `renderNet` in `web/js/settings.js`.
- Regional radio presets with Custom first (M9 preset list types the frequency — `freqEdit*` in `src/ui/UiSettings.inc`;
  web `radio presets`, `radioPreset*` in `web/js/settings.js`; Config::preset "" is Custom) — `src/mesh/RadioPresets.h`.
  Any frequency 150–960 MHz (`FreqMin`/`FreqMax` in `src/core/Config.h`); the Heltec types it digit by digit.
- Offline maps on the SD (relief and contour lines from Terrain Tiles during preparation; node map without a base
  layer — `drawMap` in `web/js/map.js`) — `docs/maps-format.md`.
- Signal radar and Wi-Fi CSI motion sensor — `src/apps/Radar*.cpp`. Homing on a repeater (radar, or "Track" on its
  card) asks it to answer: a zero-hop trace with its 2-byte hash (`remote::pingRepeater`), paced by airtime
  (`Radar::askTick`); its answer is a sample, not its advertised position (often faked).
- Chess with contacts over MeshCore direct messages: rated ELO games signed by both nodes' keys
  (`src/games/chess/ChessRating.cpp`), Swiss tournaments (`src/games/chess/ChessTour.cpp`), `docs/chess.md`.
- Draughts and battleship, unrated — `src/games/duel/` (`Checkers.cpp`, `Sea.cpp`, `Duel.cpp`, `UiDuel.inc`,
  `UiDuelCompact.inc`), `docs/games.md`, check `tests/duel_check.py`. Menu folders ("Games") — `src/core/Apps.cpp`.
- Network pet that feeds on radio traffic — `src/games/pet/`, `docs/pet.md`.
- Dice (DIC3R): RPG rolls and formulas, Warhammer grid, character sheets, D&D and R.E.T. templates, sending a sheet —
  `src/games/dice/`, `docs/dice.md`.
- A message's packet path (repeaters by path hash, SNR/RSSI, repeats of our own messages) — `MeshRadio::echo`,
  `renderMsg` in `web/js/chats.js`. "Show path on map" (M9 message menu, web message page; only when a stop shared a
  position): sender, numbered repeaters and receiver joined in order, dashed across a hash no single repeater or room
  in the contacts fits, rings on the repeaters of other copies — `mapPath*` in `src/ui/UiMap.inc`, `msgPath` in
  `web/js/chats.js`, `drawPath*` in `web/js/map.js`.
- Notifications (kinds, mentions, per-chat settings, quiet hours, feed; a direct chat's sounds on a new message and
  on delivery, M9 chat MNU, USB `chatsound` — `src/mesh/ChatSound.cpp`) — `src/ui/Notifications.cpp`, `alertFor` in
  `web/js/core.js`, `docs/notifications.md`.
- Repeater and room modes (chosen at boot) — `src/mesh/MeshServer.cpp`, `docs/repeater.md`.
- Wardriving (packet log with position, `#wardrive` pings with repeater echoes, CSV/GeoJSON/KML/WiGLE export) —
  `src/apps/Wardrive.cpp`, `docs/wardrive.md`. Record only with a trusted position (`gpsFix`).
- Backup (settings, node key, channels, contacts, renamed chats, quick send, counters, sheets in one JSON; selective restore) —
  `backup*` in `web/js/settings.js`, `docs/backup.md`.
- Spectrum analyser (M9 only; Mesh and Full presets; the mesh is deaf while it sweeps, `MeshRadio::hold/release`)
  — `src/apps/Spectrum.cpp`, `src/ui/UiSpectrum.inc`, USB `spectrum`, `docs/spectrum.md`.
- Low battery: warnings at 20 %/10 %, safe power-off at 3 % (both boards; Heltec only after a healthy battery was
  seen) — `guard` in `src/apps/BatteryLog.cpp`, USB `battery simulate MV|off` and `battery guard`, `docs/power.md`.
- Blocking nodes (by key; channel senders by name; up to 16) — `src/mesh/Blocklist.cpp`, M9 chat MNU, web node card,
  message page and Settings, USB `block`, `docs/blocking.md`.
- Contact search and favourites: typing on the M9 Nodes page searches every kind by name (or the name given in Chats,
  shown after the hops) (`nodeSearch` in
  `src/ui/Ui.cpp`; every letter, P included, is typed); its search bar is row 0 above the kinds (Users, row 1, is
  selected on entry; OK on the bar lists every node). A kind's list and the search's list have the bar too, as a row
  above the nodes (`nodeBar`: Up from the first node; OK on it goes to the best match); typing on a kind's list
  searches that kind (`nodeQuery` with `nodeKind`). The web Nodes page has a search box. A favourite (M9 Nodes MNU,
  web node card, USB `favourite ID on|off`, the MeshCore app's star) is listed first with a star on every screen (a favourite user is in Chats even before a message: `threads()` in `src/ui/Ui.cpp`, `conversationIds` in `web/js/core.js`),
  never overwritten when the table is full and kept by "Erase all but favourites". Stored as bit 7 of MeshCore's contact flags
  (bit 0, MeshCore's own favourite bit, is our "do not overwrite" mark; the app sees bit 7 as bit 0) and as bit 3 of
  `contacts.bin`'s telemetry byte — `MeshRadio::setFavourite`, `src/mesh/Companion.inc`.
- "Near" in the node counts (M9 Home and Nodes, Heltec, web Home; `Peer::near`, `near` in USB `peers`): heard without a
  repeater in between, within 24 h for a repeater or room, 30 min for the others. Any reply authenticated with a node's
  key counts as hearing it (`heardFrom` in `src/mesh/MeshRadio.cpp`), a trace does not. Check `tests/companion_check.py`.
- Nodes menu (M9 MNU on Nodes, a list or a card): this node's contact QR (`meshcore://contact/add`, also on the web
  Nodes page), the highlighted contact's favourite and telemetry rows, "Show on map" when it shared a position (the
  lists have no P shortcut), and "Erase all but favourites" (two OKs; USB `forget
  all`; favourites and nodes with a conversation or a game stay; undo for 60 s from a PSRAM copy: the same button or USB `forget undo`,
  `MeshRadio::undoErase`) — `src/ui/UiNodes.inc`, `channels::contactLink`, `MeshRadio::removeAllContacts`. QR codes: `channels::qr`; Arduino.h's `bit(b)` macro once broke their format bits.
- Position privacy: adverts carry our position only with `pos_advert` ("Share position" always does), and every
  position sent (adverts, quick send, wardrive pings, a server's advert and telemetry) is snapped to a grid cell of
  `pos_precision` — `src/mesh/Position.h`, `docs/privacy.md`. Owner-facing outputs (screen, web, USB, companion
  self info) keep the exact fix. Telemetry replies to contacts (`onContactRequest`): per contact, off by default,
  MeshCore's permission bits in the contact flags (saved in `contacts.bin`'s former padding byte); M9 card MNU,
  web node card, USB `telemetry`.
- Packet log (last 64 RX/TX packets) and airtime vs the EU duty cycle — `src/mesh/PacketLog.cpp`,
  `src/mesh/Airtime.cpp`, M9 Home → Packets and Settings → Radio, USB `packets`/`airtime`, `docs/packets.md`.
- Firmware update over Wi-Fi (M9 only): the Wi-Fi client reads the site's `release.json` daily; a higher version (not a
  later build of the same one) adds a
  row above the first app of Home (`homeOrder`, `updateRow`; Home opens on the app below it, `homeFirst`), which opens
  the page with what is ready and the button (`src/ui/UiUpdate.inc`, also Settings → Firmware info). Its second button is "What's new": the site's
  `firmware/changes.txt` (`board_text` in `tools/site/changelog.py`, `src/net/ReleaseNotes.h`), fetched after a check
  finds a release, and without one the list built in by `tools/build/pio_changes.py`; never grow `release.json` past the boards' 4 KB buffer. The image goes to
  the free app slot, is checked by SHA-256 and starts on trial: `updater::confirm` after 30 s or at a requested restart
  or power-off, else the bootloader goes back. A new way to restart on purpose must call it (`restartTick` does) —
  `src/net/Updater.cpp`, USB `update`, `docs/update.md`.
- Battery log (48 h chart, estimated use per function since the last charge; M9 Home → Battery, web Modules,
  USB `battery log`) — `src/apps/BatteryLog.cpp`, `src/ui/UiBattery.inc`, `renderBattery` in `web/js/device.js`,
  `docs/power.md`. The per-function currents are assumptions, not measurements.
- Diagnostics, the screen UI (emoji — `src/ui/Emoji.cpp`, `tools/gen/emoji.py`), the device web page and the site.

Communicate with the user in English. Carry agreed changes through to build, installation and verification when the
devices are available. Distinguish between an implemented feature, a successful build, installed firmware and
confirmed hardware operation.

Current results and limitations are in `docs/verification.md`. The full hardware pass also writes
`artifacts/release-check.json` and `artifacts/hardware-finish.json` (local, absent where it was not run). Do not present old reports or an identical version string as verification of a new
package.

## Repository

GitHub: this fork, `BasOnTech/meshcore-murmur-firmware`, of the public `IKrasnodymov/meshmesh` (MIT; `README.md` — the overview,
`docs/` — the detailed documents, all in English), main branch `main`. The site is GitHub Pages from `site/`
(https://murmur.basontech.com/): `.github/workflows/pages.yml` builds all boards and `tools/site/pages.py`
(ESP Web Tools browser-install manifests, writing at offsets without erasing NVS). Both write the English text of
`site/i18n/en.json` into the page for crawlers (`tools/site/prerender.py`, kept in step with `render()` in
`site/index.html`; `publish_check.py` rejects a page without it). Local preview with live reload —
`tools/site/serve.py [PORT]` (serves `site/` and a generated `changelog.json`; no board list). The link preview image
`site/img/og.png` — `tools/site/og_image.py` (a grid of the M9 screens in `site/img`, with Montserrat and Lato
installed; run by hand, not in CI). Screen screenshots — `tools/ui_preview`; the interactive simulator in an SDL2 window — `tools/ui_preview/sim.sh [m9] [LANG]`
(`SIM=1` in `build.sh`, code in `tools/ui_preview/live.inc`; rebuilds via fswatch).

Keep sources, vendored MeshCore with its licences, tools and documentation in Git. `backups/`, `artifacts/`, `logs/`,
`vendor-cache/`, the Python environment, build outputs and `.env` stay local and are excluded via `.gitignore`.
The repository is public: do not add flash/NVS dumps, chat history, private keys, Wi-Fi passwords, BLE PINs, real node
addresses or coordinates. Check the staged files before committing.

## Commits

Commit messages follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/):
`<type>(<optional scope>): <summary>`, e.g. `fix(ui): keep the cursor on the selected channel`.
Types: `feat`, `fix`, `refactor`, `perf`, `build`, `ci`, `docs`, `test`, `style`, `chore`; a breaking change
(storage format, protocol, NVS keys) gets `!` after the type and a `BREAKING CHANGE:` footer.
Keep the summary imperative and under ~72 characters; explain the why in the body. Split unrelated
changes into separate commits (e.g. build flags apart from the code fixes they need).

## Devices

- M9: ESP32-S3, 16 MB flash, 8 MB PSRAM, LR1110, 320×240 screen, keyboard, SD, RTC, GPS, IMU, magnetometer.
  PlatformIO target `m9`.
- Heltec V4: ESP32-S3, 16 MB flash, 2 MB PSRAM, SX1262, 128×64 OLED and the PRG button. Target `heltec_v4`.
- The `heltec_v4_r8` target is for another revision with 8 MB PSRAM; a successful build does not mean that revision
  was checked on hardware.
- Shared code distinguishes the M9 from the Heltec by the family (`MM_COMPACT`, set together with `MM_HELTEC_V4`),
  the transceiver (`MM_RADIO_*`), native USB (`MM_NATIVE_USB`) and one button (`MM_ONE_BUTTON`). Pins —
  `src/hw/BoardPins.h`, board properties — `src/hw/Board.h`; the Heltec — `src/hw/HardwareHeltec.cpp` with
  `src/ui/UiHeltec.cpp`, the M9 — `src/hw/Hardware.cpp` with `src/ui/Ui.cpp`.
- Find the ports with `tools/hw/ports.py` (by USB bridge; a module that prints nothing: read `ports.M9_PORT` and
  `ports.HELTEC_PORT`). Check that the devices are present and are the expected ones; port names change after
  reconnecting. The owner's M9 (v1.1) is usually at `/dev/cu.wchusbserial8310`: confirm with `status` (`board`,
  `revision`) before using it.
- Preserve the user's radio profile and per-board power, hops and relay settings on update; checks compare only the
  profile between boards.

## Protocol and compatibility

Murmur uses MeshCore from 0.3.0 onwards (`docs/meshcore-migration.md`, `lib/MeshCore`). The archived 0.2.0 used
its own MM/1 protocol, removed from this fork. Meshtastic is not supported.
Since 0.9.0 the board implements the MeshCore companion protocol itself (`src/mesh/Companion.inc`,
`docs/companion.md`): BLE Nordic UART and the name `MeshCore-<name> XXXX` (4 characters of the key, left out for a name over 15 bytes) always (our own
service still answers; the advertisement is stock MeshCore's, with no manufacturer data: AccessorySetupKit in the iOS app
MeshCore One did not list the board while it carried an `MM` tag there), USB frames `<`/`>`; login to
repeaters and rooms, CLI, status, telemetry, room posts, tracing and path discovery — also on the screen, the web page
and over USB (`remote`, `src/mesh/Remote.h`, `src/mesh/Remote.inc`, M9 — `src/ui/UiRemote.inc`); no TCP. Requests to a
server need a clock later than the previous request (replay protection): set the board's clock in checks (`set_time`).
Matching frequency and other radio parameters does not make the packet, advert, address, key, message and
acknowledgement formats compatible.

WadaMesh uses the MeshCore core. Do not present WadaMesh as a separate protocol incompatible with MeshCore. Keep
original headers and source attributions. Our changes to the vendored MeshCore are listed in
`lib/MeshCore/PATCHES.md`.

When adding compatibility, keep our UI, maps and hardware drivers; change the network layer deliberately. Verify new
compatibility with a real third-party node: adverts both ways, addresses/contacts, messages, keys and ACKs.
Detecting a packet or radio signal is not proof that messages can be exchanged. Do not promise simultaneous discovery
of all networks: each device has one LoRa transceiver, different radio profiles require switching.

## Code and build

- `src/` — the application and drivers, each header next to its source, grouped by feature: `core/` (app, config,
  storage, power, clock, version), `i18n/`, `hw/` (boards, pins, displays), `mesh/` (radio, server roles, channels,
  regions, companion, remote, history), `ui/` (screens, icons, navigation, notifications, emoji), `net/` (Wi-Fi,
  portal, diagnostics), `apps/` (maps, radar, wardrive, counter), `games/<game>/` (chess, dice, duel, pet, solitaire:
  logic and its `Ui*.inc` screens together). Includes are written from `src/`: `#include "games/chess/Chess.h"`.
- The M9 screen: `src/ui/Ui.cpp` keeps what the pages share (theme, text, drawing primitives, footer and touch
  targets, read marks and drafts, `change()`, the status bar) and the dispatch (`draw()`, `uiKey()`, `uiTouch()`,
  `uiTick()`). A list moves its selection with `listMove` (wraps) or `listMoveClamped` (stops at the ends), never by
  hand: quick Up/Down presses on the keyboard (`uiKeyboardKey`) accelerate every list the same way, USB `uikey` does
  not. Each page's drawing and its keys are in `src/ui/Ui<Page>.inc`: `UiHome`, `UiChat`, `UiMap`, `UiNodes`,
  `UiSensors`, `UiRadar`, `UiSettings`, `UiWardrive`, `UiQuick`, `UiNetwork`, `UiSystem` (diagnostics, help, lock
  screen), `UiServer`, `UiChannels`, `UiRemote`; the games' screens are next to the games. Ui.cpp includes them inside
  its anonymous namespace, so they share its state; the order matters (a page can use what comes before it; for later
  code it forward-declares, as `UiNodes.inc` does for `openPick`). `uiKey()` keeps the order in which keys are tried
  and calls the page's handler (`chatKey`, `nodesKey`, `settingsEnter`...): add a page's keys there, not inline.
- The Heltec one-button UI (`src/ui/UiHeltec.cpp`): screens where a click does something (quick send, the counter,
  dice) are closed while paging through — a click goes to the next screen, a hold opens it (`appOpen`); add new such
  screens to `appPage()`. With `config.doubleBack` (NVS `dbl_back`, off by default) a click waits 0.4 s and a second
  click is `stepBack()`: add new nested states to `stepBack()`.
- The text commands of USB, BLE and the web page: the table in `executeCommand` (`src/core/App.cpp`, matching in
  `src/core/Commands.h`): a new command is an entry (Exact, Prefix: the handler gets the rest, Family: `x` or
  `x ...`, the whole line); the first entry a line matches runs, so one a later entry would also match comes first.
  Add it to the help reply at the end too.
- `web/` — the source of the web interface, one page written in parts: `web/index.html` (the markup) names
  `web/css/page.css` and the script files `web/js/*.js` with `<!--@include PATH-->` lines. The scripts run in that
  order as one script, so a part may use what an earlier one defines at the top level; a new section goes into the
  file of its area or a new file named in `index.html`. `tools/build/web_page.py` (and `web_page.cjs` for the Node
  tools) assembles the page; everything that serves, ships or checks it — the firmware build, `web_demo.py`,
  `web_usb_bridge.py`, `tests/web/`, `web_i18n.cjs` — reads it through them. The firmware serves the
  page and the dictionaries compressed (gzip): `tools/build/pio_web.py` generates `PortalWeb.h` in the build folder at build time; it is not in Git. The page is
  English; a further language's dictionary is packed with its keys once (`/i18n/keys.js`) and `/i18n/<lang>.js`
  carrying the translations in order (`MeshMeshWebDict`). Page text — `L('…')`/`` L`…${x}` `` and `plural(n,…)`
  (section "Languages"). Do not rebuild sections redrawn on a timer under a focused input field. Demo without a
  board — `tools/site/web_demo.py`.
- `boards/`, `platformio.ini`, `partitions.csv` — hardware targets and build.
- `tools/` — by purpose: `build/` (version, PlatformIO scripts, packaging), `gen/` (generated headers and
  dictionaries: i18n, fonts, emoji, pet sprites, the M9 base map), `site/` (GitHub Pages, screenshots, web demo), `hw/` (USB and BLE
  access, flashing, bridges, maps upload and every check on real boards; they import each other), `ui_preview/` (host
  UI and simulator). A tool that imports from another folder adds it to `sys.path`
  (e.g. `tools/hw/flash.py` → `tools/build/version.py`). Run them from the repository root.
- `tests/` — checks that run on the computer alone, against the real sources: `chess/`
  (rules and rated results), `core/` (how a command line matches the table of `core/Commands.h`; the area and region `Config::load` starts with, ESP-IDF stand-ins in `core/stub/`), `duel_check.py` (checkers and sea battle), `dice_check.py` (malformed formulas, damaged sheets and sheet parts), `companion_check.py` (the real MeshRadio and MeshCore core built by `companion/build.sh` with stand-ins for the transceiver and board in `companion/`: an app session, then malformed frames of every command), `shared/` (what the screens and the web
  page both write — distances, times of day — from the same cases in `text_vectors.json`; needs node), `web/`
  (the device page's chat filter and map codec, on data taken from a board). `sh tests/run.sh` runs all of them but
  `web/` (needs `pio run -e m9` first for the libraries).
  It also renders the screens of both boards with the checks in their scenarios, and compiles everything with the
  address and undefined-behaviour sanitizers (`SAN=` turns them off; `tools/ui_preview/build.sh` alone runs without).
- Dependencies are pinned in `platformio.ini`; change them only when necessary. The platform is espressif32 9.0.0
  (Arduino-ESP32 4, ESP-IDF 6.1, prebuilt: its sdkconfig cannot be rebuilt here). `boards/sdkconfig/sdkconfig.h`
  comes first in the include path and overrides what NimBLE-Arduino 2 builds its host from (buffer counts as on
  NimBLE 1.4, host memory in PSRAM). ArduinoJson 7: `serializeJson(doc, string)` replaces the string's content, it
  does not append. NimBLE 1.4 and 2 store pairings in different record layouts (`bleDropForeignBonds`).

```sh
.venv/bin/pio run -e m9 -e heltec_v4 -e heltec_v4_r8
.venv/bin/python tools/build/package.py m9
.venv/bin/python tools/build/package.py heltec_v4
.venv/bin/python tools/build/package.py heltec_v4_r8
```

Build the affected boards. Repeat and extend checks for the errors and changes found; do not add tests that merely
duplicate the implementation.

Style: `.venv/bin/python tools/build/format_check.py [BASE]` (in `test.yml`) runs ruff (`ruff.toml`: errors only) on
every Python file and clang-format (`.clang-format`) on the C++ lines of `src/` and `tests/` changed since BASE (default:
where the branch left main; `src/` and `tests/` follow it throughout), generated headers are skipped. Pinned versions:
`.venv/bin/pip install clang-format==23.1.8 ruff==0.17.8`. Fix the C++ lines, with the changes staged, with
`.venv/bin/git-clang-format --binary .venv/bin/clang-format --extensions cpp,h,inc BASE`. The device page's script:
`node tools/build/web_lint.cjs` (ESLint, pinned in `tools/package.json`; in both workflows) checks the parts joined,
as they run. It does not reformat them: the page is written densely, and Prettier would add about 12 KB to the
compressed page in flash.

## Colours and themes

- The colour screen UI (`src/ui/Ui.cpp` and the `Ui*.inc` it includes) takes its colours from a theme:
  `src/ui/Theme.h` declares the `Theme` struct and `themes[]` (the first is the default), each theme is a file in
  `src/ui/themes/`: Midnight, Daylight (light), Sunlight (light, high contrast), HighContrast (dark), NightRed, NightGreen, Dos. Surfaces
  may be light or dark, so never assume that `textPrimary` is light. `applyTheme()` in `Ui.cpp` converts the chosen theme to the
  RGB565 globals the UI draws with; `theme->…` keeps the `0xRRGGBB` values for `mix()`. The Heltec mono UI
  (`UiHeltec.cpp`, `*Compact.inc`) does not use themes.
- Colours are named by role, never by hue or a vague word (no `violet`, `pink`, `ink`, `dim`, `card`). Hue names live
  only in a theme file's own palette namespace (`midnight::violet`), and the theme assigns them to roles.
- The roles: surfaces `surfacePage`, `surfaceBar` (status and key bars), `surfaceSubbar` (a page's own bars around
  scrolling content: a chat's subtitle and composer), `surfaceCard`, `surfaceFocus` (focused panel, dialog),
  `surfaceSelect` (the selected row of a list or menu, `listRow`: a light fill, so it shows in sunlight; what a row
  draws on it turns `onSelect`/`onSelectMuted` by itself through `onRow()` in `text()`, `icon()`, `tri()`, `bars()`
  and `toggle()`; a shape a row draws itself in `accent` goes through `onRow()` too, a count badge on it is
  `badgeOnSelect` with `textPrimary`, and drawing on a fill of its own inside the row takes `SelectHold`), `surfaceWell`
  (inset: icon squares, input fields), `border`, `gridLine`; foreground per kind, each with `Primary`/`Muted`/`Subtle`
  — `text*` for text, `icon*` for `icon()` and arrow glyphs, `graphic*` for drawn shapes (lines, knobs, bars, chart
  strokes, the toast's colour bar); `onFill` for text and glyphs on a coloured fill (badges, buttons, toggle knob,
  checkmarks); `accent`, `secondary`, `tertiary` for categories; `mapRoute` for a message's path drawn over map tiles
  (a hue no tile uses); state `info`, `ok`, `warn`, `alert` (between warn and
  bad), `bad`; `*Deep` for the tint behind a role's icon or text (dark or pale, as the theme is); `onBad` for text on a
  `bad` fill that is not a button; `avatarHues[]` (under `textPrimary`) and `authorHues[]` (a sender's name in a chat).
- Pick the role by what is drawn and on what: text on a panel — `text*`; an icon's hole is the colour behind it
  (`surfacePage` on the page, `surfaceWell` on a well); content on an `accent` or state fill — `onFill`.
- No `rgb(0x…)` for UI chrome: use a role, or add one to `Theme.h`, to every theme file (designated initializers in
  the struct's order) and to `applyTheme()`. Game art (chess board and pieces, cards, dice and pet colours, emoji)
  keeps its own colours, and so do the marks over it (`artCursor`, `artWarn`..., `boardCursor()`); a colour that is not the
  theme's drawn on its page or a card (a die's, a counter's, a pet's) goes through `legible()`.
- `light` (Red or Green, the night themes): `nightFrame()` turns the finished frame that colour before every `hardware.flush()` (a new place that
  flushes must call it) and `nightMap()` dims the map tiles under the nodes.
- `dos` (Retro DOS): `nightFrame()` takes every pixel to the nearest of the 16 DOS colours (`dosRows`), `nightMap()`
  dithers the map tiles to them. A theme changes colours only: fonts and corners stay the same in all of them.
- Screens in another theme: `THEME=night tools/ui_preview/build.sh m9 OUTDIR`. Look at new screens in Daylight and Night
  red as well as Midnight. RGB565 tints greys: check a new light surface on a rendered screen.
- Check a colour refactor (or any refactor meant to leave the screens unchanged) on screenshots: render before and
  after with `tools/site/site_shots.py` or `tools/ui_preview/build.sh m9 OUTDIR` to two folders and compare the pixels.
  Mask out the clock first: the status bar (rows 0–20 of the 320×240 screen) shows the time on every screen, so a
  plain comparison reports every screen as changed. Even then, screens with message times, the lock-screen clock or
  game ages (chats, threads, chess list, locked) differ between two runs of the same code: render the "before" twice
  to see which screens differ by themselves, and check that the "after" differs only in those places.

## Versions and publishing

The public firmware version is SemVer; the single source is `versions.properties`. After a change:
`python tools/build/version.py --generate`, then `--check`; `src/core/Version.h` is generated and committed. Details —
`docs/releases.md`. The firmware reports `version`, `build` (the commit count), `revision` (Git SHA + `-dirty`
locally), `build_sha256`; packages and the site include the build, revision and hashes. The site's changelog comes
from `feat`/`fix`/`perf` commit subjects (`tools/site/changelog.py`; reword or hide a line in
`tools/site/changelog_edits.json`), so write those summaries for users. Do not treat an identical SemVer as proof of an identical image.
A push to any other branch, or a pull request from a fork, runs `.github/workflows/test.yml` (translations, host checks,
all boards; publishes nothing; skipped when only `docs/` or a top-level `.md` changed).
A push to `main` runs `.github/workflows/pages.yml`: version and translation checks (screens, page, chess), all boards
and language packages, screenshots, tests, the site, then Pages. Any required failure blocks publishing. A push that
changes only site files (`tools/site/site_only.py`) skips the boards, screenshots and tests and republishes the
site with the last successful run's packages; `release.json` then names that older revision. After
pushing, check that Actions finished and check the public `release.json`. The build/deploy does not flash boards, but
M9s with Wi-Fi on offer their users a published version bump within a day (later builds of the same version are not
offered).
Update the documentation and these instructions by hand from actual results before committing.

## Languages

Firmware screens — English (`src/i18n/I18n.h`; the language number is stored in NVS, do not change the order;
upstream Russian and 13 other languages were removed, their stored numbers fall back to English). English is written
in the code: `t("English")`, `tr("English")`, `count(n,"one","many")`; strings of a table are marked with `N_("...")`
and read with `trText()`. A further language (Dutch is planned) goes to the end of `Lang` with
`i18n/firmware/<lang>.json` following `i18n/README.md`: `tools/gen/i18n.py sync`, translate,
`.venv/bin/python tools/gen/i18n.py generate` (the table; the Latin Extended font subsets need `vendor-cache/fonts`),
`tools/gen/i18n.py check`, build, and review the screens with `tools/site/site_shots.py OUTDIR <lang>`.

Site — `site/i18n/en.json`; the detailed documents in `docs/` are English. The device web page — English: the English
text in the code is the dictionary key of `i18n/web/<lang>.json` for a further language; in `web/` write
`L('…')`, `` L`…${x}` `` (do not glue a phrase together from pieces), `plural(n,'{n} game','{n} games')`. Then
`node tools/gen/web_i18n.cjs sync`, `node tools/gen/web_i18n.cjs check` (needs `npm ci --prefix tools`). The page
language — `?lang=`, chosen on the login screen/in "Settings" (`mm-lang`), otherwise the browser language. Page
screenshots for the site — `tools/site/web_shots.py` (demo data `tools/site/web_demo.py`, in CI); `site/img` holds the
fallbacks.
The site installs the firmware with the chosen language: `partitions-<lang>.bin` with a tag at 0x8C00; the tag is
applied once. `src/core/Modules.h` (`MM_CHESS`, `MM_PET`, `MM_DICE`, `MM_WARDRIVE`, `MM_CHECKERS`, `MM_SEA`): both
boards build every module. Cyrillic fonts stay in all images: Cyrillic messages arrive over the radio.

## Installation and data safety

Both original flashes are saved and verified in `backups/` together with metadata. Before writing, verify the full
backup, the model, MAC and component digests with `tools/hw/flash.py`. Use DIO, 80 MHz, 16 MB and the intended
offsets of the four components. QIO previously caused a boot loop on these boards.

Preserve history, the network key, NVS, calibration and SD cards. NVS is 20 KB and is shared with Wi-Fi and BLE: keep
large and frequently changing data (contacts `/meshmesh/contacts.bin`, read markers `/meshmesh/read.bin`, history) in
LittleFS; the headroom is visible in `status` (`nvs_free`, `contacts_saved`). Do not format the SD or reset settings
as part of a normal update. Keep backups, files with keys, passwords, PINs and histories with 0600 permissions; do not
print secrets to a shared log or report. Authorisation for the necessary updates holds within the agreed task; do not
ask for it again without a new reason.

```sh
.venv/bin/python tools/hw/finish_on_hardware.py --check
.venv/bin/python tools/hw/finish_on_hardware.py
```

The first mode checks the packages without USB. The second installs and verifies both boards in sequence, stopping
on an error. Run the full pass (20–30 min) for the final package, not after every edit: while debugging, flash the
affected board with `tools/hw/flash.py` and do targeted checks, stating explicitly in the report that the full pass
was not run. Individual steps are written to `logs/finish-*.log`, previous reports are archived. Report the cause of
an error and the actual state of the installed devices precisely. If the environment forbids USB
(`Operation not permitted`), do not bypass the access restrictions.

## Operation and hardware verification

The radio keeps being serviced during maps, USB downloads and the lock screen. Split long operations; watch memory,
lengths, CRC, UTF-8, timeouts and atomic saving. Show the DELIVERED state only after a matching ACK; do not treat a
send left unfinished across a restart as delivered; the absence of a repeat is not proof of non-delivery. The input
language is independent of the interface language.

For an STA client with BLE enabled, keep Wi-Fi modem sleep enabled: `WiFi.setSleep(true)`. Disabling it caused a
confirmed `abort()` in the ESP32-S3 driver (`logs/heltec-wifi-reset-trace.log`). Do not mask the problem by disabling
BLE in the interface coexistence check.

One process owns each USB port. Other sessions may be working in the same working tree: coordinate USB ports and
shared files with them (especially `src/ui/Ui.cpp`) and do not build packages from someone else's unfinished edits.
Do not start several reads or a flash on top of an active check of the same port. Use `tools/hw/device.py`: it
handles DTR/RTS and the accumulation of partial native-USB replies on the Heltec.

LoRa and BLE checks must confirm a real radio exchange, growth of RX/TX, no restarts, no USB injections and a single
copy of the message. Boot numbers in reports must match the installation being checked. USB key events check the
production UI, but not the physical buttons. Node JavaScript checks do not replace a visual check in the browser.

## Power saving

The shared code waits up to 20 ms for the LoRa IRQ notification with the screen off and no active send, radar/CSI or
probes, in all roles; with the screen on up to 10 ms, unless sliced work runs (map tiles from the SD, a spectrum
sweep, Wi-Fi internet or the access point: `slicedWork` in `src/core/Power.cpp`; add new such work there). After a
USB/BLE command or a button press the fast loop is held for 1 s. The M9 keyboard bus runs at 400 kHz (100 kHz
fallback). `idle_waits`,
`idle_wait_ms`, `idle_radio_events` measure the task's waiting, not CPU sleep or current. Check —
`tools/hw/power_check.py --port PORT --peer PORT`; when checking a direct message, do not poll the receiver's USB until
the ACK. After a message the screen may turn off again on its timer — a late read of `screen_off` does not prove there
was no wake-up. `docs/power.md`; RXPS is not implemented yet. The M9 GPS rests between fixes once the clock has a time
(`Hardware::gpsSave`; `status` `gps_resting`, `gps_held`, `gps_wakes`); while it rests `gpsFix()` keeps the last fix.
A board the motion sensor found still since the rest began keeps resting, up to an hour (`gps_still_rests`, `moved_s`).
Battery voltage on the Heltec V4: 2.5 dB attenuation and a 4.9 × 1.045 divider. Check new multipliers against the
owner's voltmeter, not against another firmware; not yet checked on hardware.

`src/core/Power.cpp`: 80 MHz with the screen off and no Wi-Fi/radar, light sleep in repeater and room modes
(`docs/repeater.md`) and in normal mode with the screen off, the GPS resting, no app linked and no USB power (M9:
keyboard polled on a 0.1 s timer wake; USB `power usbsleep on` to measure with a USB meter). The transceiver's IRQ line has a RadioLib edge interrupt: set the level type for wake-up only
inside a critical section and restore `GPIO_INTR_POSEDGE` after sleep — otherwise an interrupt storm (interrupt
watchdog on the M9) or lost reception. Bytes that woke the board over USB-UART are lost: send a CR before a command
(`tools/hw/device.py`). Do not change the frequency while the Wi-Fi driver or the Bluetooth controller is running:
after CSI this caused an M9 panic while loading a map.

Power results in `docs/verification.md` are tied to particular images: do not carry them over to other images by
version number alone. History is serialised one entry at a time; running out of memory returns an explicit error, and
`status.messages_listed` (the length of a plain `messages` reply) lets you check completeness. Every conversation
keeps up to 64 messages of its own in PSRAM slots (48 conversations on the M9, 24 on the Heltec,
`src/mesh/History.cpp`); `history[i]` reads them in time order through an index, and `historyPush()` /
`historyClear()` are the only ways to add raw rows (checks). After switching from repeater to normal mode, the hardware test
waits for an advert of type CHAT, not just the key.

## Radar and Wi-Fi CSI

`src/apps/Radar*.cpp`: a Wi-Fi/BLE/LoRa sweep, RSSI direction finding and a CSI motion sensor (ESP-NOW beacon ↔
receiver). Rules found on hardware:
- The radar uses Wi-Fi only while it is open and only with the access point and the Wi-Fi probe off;
  `portalToggle()` calls `radar.release()`.
- Do not deinitialise the Bluetooth controller after the first start (`NimBLEDevice::deinit`): deinitialising right
  after stopping the scan caused an M9 panic in the NimBLE task, and deinitialising with a restart "froze" CSI data
  until reboot. "BLE off" means no advertising and no connections. The message
  `wifi:timeout when WiFi un-init, type=4` when turning Wi-Fi off with a live controller caused no failures.
- Wi-Fi scanning goes through `src/net/WifiScan.cpp` (`esp_wifi_scan_start` with a zeroed configuration): since
  Arduino 3 the `WiFi` class sets `WIFI_SCAN_DONE_BIT` and keeps results only for its own `scanNetworks()`, so the end
  comes from our SCAN_DONE handler and the records from the driver. A sweep takes ~4.8 s on the M9 with ESP-IDF 6.
- The order of the list (`Radar::sort`): by an averaged RSSI in 6 dB steps, never the raw reading; Up/Down (Heltec: Next
  signal) hold every row for 5 s after the last press (`Radar::hold`; a lost signal stays, dimmed on the M9). Check
  `tests/radar/order_check.sh`.
- What a device is (`Radar::classify`, `identify`): its own appearance or its maker's format, else a guess (`guess`,
  shown with "?") from the maker or, for printers, the name. The device names in `json()` and `webJson()` follow the
  order of `RadarTarget::Device`: append to all. The M9 list draws `targetIcon`; the radar picture keeps dots.
- The CSI beacon: ESP-NOW, OFDM 6 Mbit/s, channel 1 (MCS0 frames did not go on air); when stopping the beacon restore
  the default rate, otherwise CSI on reception on the same board "freezes".
- USB `radar` does not output other people's network names or Bluetooth addresses; `radar web` outputs the names,
  like the web page, and holds the radar for 10 s, like `/api/radar`.
- Checks: `tools/hw/radar_check.py`, `tools/hw/csi_check.py` (real radio reception). Motion detection is checked only
  with a person walking between the boards; the automated check confirms only the stream and the change in CSI.

RSSI gives neither direction nor distance; phones' BLE addresses change, the device count is approximate. CSI between
two boards detects motion in the zone between them, but not where people are. The firmware does not measure
breathing or heart rate; locating people without devices would require three or more nodes and training on a grid of
points.

## Maps, GPS and the limits of verification

Map packages — `artifacts/maps/*.mmmap`. Keep the map, the catalogue and the previous intact tiles on corrupted or
interrupted downloads. The M9 access point does not provide internet. The M9 as a Wi-Fi client (`src/net/Internet.cpp`,
"Network → Internet over Wi-Fi") downloads missing OSM tiles, NTP time and IP-based position itself, caching tiles on
the SD. The client yields Wi-Fi to the access point, the radar and the Wi-Fi probe (`internet.yieldRadio()` before a
mode change) and reconnects after them. `tools/hw/maps.py` does not draw relief. Overpass cycles through mirrors: the
main server often answers 504/429.

GPS can receive a spoofed signal (a multi-satellite fix with a wrong date has been seen). GPS/RTC time earlier than
the build date is rejected (`src/core/Clock.cpp`, `gps_conflict`, the position is not used); GPS does not overwrite
time from the phone/NTP; such a date must not be taken as a current position, used for following, sending coordinates
or overwriting trusted time. ESP32 time survives a restart (not a power-off) and is saved only with a known source;
messages recorded before the clock was set get their time when it is set (`MeshRadio::stampLate`). A saved compass
calibration does not prove accuracy or axis orientation.

Repeater and room modes (`src/mesh/MeshServer.cpp`, `docs/repeater.md`) are checked from the side of the official
MeshCore companion: `tools/hw/repeater_check.py`, `tools/hw/room_check.py`. For this the Heltec is temporarily
flashed with the stock companion: MeshCore `companion-v1.17.1`, built as `meshmesh_stock_interop` for our flash layout
(`tools/hw/stock_roundtrip.py` expects the checkout in `vendor-cache/meshcore-stock`). Order: JSON snapshots and a full
flash copy in `backups/` with `verify-flash`, the checks, then the copy is written back and verified. The stock
firmware formats our LittleFS, so do not install it without a copy. `tools/hw/stock_roundtrip.py` is part of the full
pass: stock protocol/sources v1.17.1, DIO/dio_qspi, a matching bootloader and partition table (only the LittleFS label
is replaced with SPIFFS, the geometry is the same). The first start can take more than 45 s; the tool waits for USB to
be ready. Restoring the full 16 MB copy is verified byte by byte before starting. Restoring from the bootloader uses a
watchdog reset. While the board is in server mode, its normal-mode contacts are not updated.

What is and is not confirmed on hardware (GPS under open sky, compass accuracy, LoRa range, radar direction finding,
CSI threshold, region forwarding, language install from the site, …) is tracked in `docs/verification.md`. Update it
and this file from actual results, not assumptions.

## Feature notes

Rules from earlier releases that still apply to the M9 and Heltec:

- Notifications and quick send (`src/ui/Notifications.cpp`, `src/mesh/QuickSend.cpp`, `src/mesh/ChannelPolicy.cpp`,
  `src/mesh/History.cpp`, `src/mesh/HistoryStorage.cpp`): an independent event queue, 10 templates with a recipient by
  ID; the recipient is a separate tile at the top of the list. Batched `Preferences` writes apply only inside
  `Config::save`; replay-protection timestamps are saved synchronously.
- Quick counter (`people::Tally` in `src/apps/People.h`, file `/meshmesh/tally`, M9 — `src/apps/UiTally.inc`, web —
  `renderPeople`/`tallyAct`): up to 8 cards, the open card is shared by the screen and the page. The app id and
  commands stay `people`. The default order is `uiApps`; never reorder a user's saved `apps`. `path_hash` defaults to
  2 (boards with 1 switch once, NVS `path_hash2`); the repeater and room take the same setting.
- Home menu: Settings is always the last item of the top level, on both boards, whatever the saved `apps` order
  says (`settingsLast` in `src/core/Apps.cpp`, run after the apps a saved order does not name are appended); the web
  page's app editor keeps it last (no move buttons, nothing moves below it). A new app therefore lands just above
  Settings. The default puts About (`about`: name, version, build, revision, board, the website as a QR code;
  OK shows the credits — `drawAbout` in `src/ui/UiSystem.inc`, `AboutPage` in `UiHeltec.cpp`) second last and the
  Games folder above it, with the quick counter (`people`, in `GameIds`) at its front; saved orders got the folder and
  the counter once (NVS `apps4`, `appsCounterToGames`) and get About above Settings as a new app. The web home has the
  same arrangement. The build number reaches only the files in `SHOWN` of `tools/build/pio_version.py`, the revision
  only `App.cpp` (`firmwareRevision()`).
- Character sheet (`src/games/dice/Dice.h`, `drawDiceBlock` in `src/games/dice/UiDice.inc`): blocks (stat, gauge,
  marks, ability, note, header; up to 64) with formulas referencing block codes (`@dex`, `@dex!`); one
  `/meshmesh/sheetN.bin` per character, only the current one in memory; `dice.bin` version 3 (version 2 is read). The
  sheet string `MMS1~…` is sent in parts `🎲S ID K/N` as direct messages with ACK. BLE writes are at most 255 bytes:
  long strings use `dice sheet put K/N`. Browser check: `tools/ui_preview/build.sh` with `KEEP=PATH` keeps the
  program, `PATH --dice` answers `dice` commands from stdin (`loopback` returns the sent parts as received). The
  builder is on the page (`sheetBuild`, commands `dice sheet set/add/move/del`).
- Radio test (`Config::previous`, NVS `radio_prev`; `Config::trial`: `Config::save` writes the saved profile, a
  restart brings it back): only frequency, BW, SF and CR change.
- M9 chat composer (`drawChat`, `chatKey` in `src/ui/UiChat.inc`): grows to 6 rows, then scrolls; CTRL inserts a line
  break while there is typed text (`chatTyping()` in `uiKey()`), otherwise it opens Settings. Shift+Enter cannot do it:
  on the owner's v1.1 the keyboard controller sends the same 0x0d as Enter, Shift alone sends nothing and registers
  0–31 (register 1, the key, aside) did not change while it was held. The web page uses Shift+Enter.
- M9 keyboard light (`key_light` 0–100 %, NVS `kb_light`, default 50 = the controller's own duty 127;
  `Hardware::keyLight`, applied in `Hardware::tick`): the keyboard controller lights the keys on a press for 10 s by
  itself; register 2 only sets the duty (0 keeps them dark). A write lights nothing, so the keys cannot flash on a
  message.
- Emoji: `tools/gen/emoji.py` builds `src/ui/EmojiData.h` from Twemoji 15.1 (CC-BY 4.0, attribution in the README and
  the header; cached in `vendor-cache/twemoji`). `src/ui/Emoji.cpp` — lookup and decoder, `src/ui/Emoji.h` —
  modifiers, a frame for emoji without a picture, `mono()` for monochrome screens. Flags (two regional indicators) are
  pictures too (`findFlag`, keys 0xE000 + the letters, the generator's `FLAGS`); on the M9 `nextGlyph()` draws a pair
  as one, a letter badge when it has no picture; the Heltec shows the letters. Drawn by `glyph()` in `src/ui/Ui.cpp`
  and `emojiGlyph()`/`glyph()` in `src/ui/UiHeltec.cpp`; width — `glyphCells()` (2). The set is every
  single-code-point emoji that is an emoji by default (Unicode's `emoji-test.txt` 15.1, cached; Python could not
  reach unicode.org here, `curl` into `vendor-cache/twemoji/emoji-test-15.1.txt` works) plus the `EMOJI` list for
  text-default ones drawn always (❤, ☀); every other text-default one (☁ ➡ 🌦 ™) has a picture drawn only when
  U+FE0F follows it, as phones send them (`selected()` in the generator, `emoji::selectorOnly`, the lookahead in
  `nextGlyph()` and UiHeltec's `width()`/`say()`); skin tones and joined sequences are not drawn (the base emoji or a frame shows).
- Backup (`renderBackup`/`backupSave`/`backupRestore` in `web/js/settings.js`): assembled with ordinary commands, writes
  back only what is ticked, the node key last (`identity set` restarts the board after 1.5 s; `restartTick` calls
  `meshRadio.flush()` first). Commands `identity` (128 hex), `identity set`, `contact add {JSON}`
  (`MeshRadio::privateKeyText/restoreKey/learnContact`); over Wi-Fi the key is returned only via the access point
  (`src/net/Portal.cpp`). Settings are written in chunks of up to 200 bytes; a contact's path is not part of the backup.
  The backup has a single public key (`node.public_key`).
- Duels and folders: games of both kinds in `duels` (up to 6, files `/meshmesh/duels.0|1`), USB `duel …`,
  `GET /api/duel`, direct messages `🏁…`/`🚢…` with ACK and resend as in chess. The battleship winner sends their
  layout, the loser checks it against the answers. The `apps` setting — `{NAME id …}` folders, `-{…}` hidden, `games`
  — "Games" in the screen language; the saved order moved the games into the folder once (NVS `apps3`). Over BLE `set`
  is at most 255 bytes: the page does not save an app order longer than 240 bytes. Protocol check —
  `tests/duel_check.py` (in CI); screens — the `tools/ui_preview/scenario_games_*.inc` scenarios.
