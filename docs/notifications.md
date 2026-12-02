# Notifications, quick send and counting

Introduced in firmware 0.19.0 and Android 0.12.0. Build and hardware results are recorded in [verification.md](verification.md).

## Notifications

LED, screen wake and incoming-message pop-up are independent: off, all messages or mentions. Each channel may override or inherit them. Configure them in the app's device settings; compact boards also have a Notifications settings page. M9 screen settings expose wake and pop-up controls.

Mentions use `@[node name]`, case-insensitive for Latin and Cyrillic. Optional comma-separated words also trigger mentions. A plain unmarked name does not. Sound uses the existing sound setting. Events are independent of history retention; queue overflow is reported by `status.notification_dropped`.

Most supported boards have one controllable LED, so ordinary messages, mentions and failures use different blink rates. They do not have separate green and red outputs. `status.notification_led` reports LED availability.

Optional failure alerts distinguish radio TX failure, missing direct-message ACK and no channel repeat heard within 30 seconds. Independent of the alerts, the messages themselves show it: our channel post that no repeater passed on within 30 seconds gets an orange tick and "no repeat" (M9 chat, Heltec, web page; Details: "Sent, no repeater passed it on"), and a direct message without an ACK says why in Details — "No repeater heard it: out of range?" when none of its three attempts was repeated, otherwise "Passed on, no reply from the node" (`MeshRadio::notRepeated`, the repeat count `heard`). Missing a repeat does not prove failed delivery. Delivered still requires the appropriate ACK. Compact incoming-message screens have no outer frame. Dice and manual counting do not let pop-ups consume the next button press.

Web and Android notification settings separately control incoming banners (all, mentions, off) and action feedback (all, errors, off). Operation errors remain visible in the interface. Android system notifications have separate settings.

## Quick send

Ten shared presets, a recipient and optional GPS attachment are stored on the board. Public is the initial recipient. A selected joined channel, chat contact or room is saved by ID; a removed recipient fails instead of silently falling back to Public. Edit and save presets in the app and use them on the device. The ↗ chat button opens quick reply to that conversation.

Since 0.19.1, all supported boards keep recipient selection in a separate card above the presets, visible while scrolling. It shows the current channel or contact: colour on the M9, an outline and selected inversion on the Heltec V4's OLED. Normal entry selects the card; confirming a recipient saves its ID and selects the first preset without sending. Cancelling the recipient list returns to the card.

M9: arrows select, OK on the card opens recipients, OK on a preset sends, back exits. Right with an empty chat composer opens quick reply. Heltec V4 (one button): while paging, the Quick Send, manual counter and dice pages stay closed: a click moves on, a hold opens the page (since 0.20.1; a reply from messages opens Quick Send directly). Inside Quick Send, click selects; hold opens recipients, confirms the chosen recipient or sends a preset. The "< Exit" row remains at the end and advances to the next page.

Presets allow at most 160 UTF-8 bytes; sending also checks the recipient's smaller limit. BLE commands have a shared 255-byte encoded limit including JSON and escaping; longer quoted/multiline templates can be saved through USB or Wi-Fi. GPS attachment defaults off and requires a fresh trusted fix, trusted clock and no GPS conflict. Stale or conflicting coordinates produce an error.

USB/BLE/HTTP: `quick` returns JSON. `quick do {"action":"set","index":0,"text":"OK"}` edits; `target` takes `to`; `send` takes `index` and optional `to`; `gps` takes `enabled`; `reset` restores defaults. HTTP GET/POST `/api/quick` has the same USB/BLE mappings in Android.

The preset and channel-selection idea comes from the [dt267 guide](https://github.com/dt267/MeshCore-Low-Power-Firmware/blob/main/Companion_Display_Guide.md#quick-send-channel-screen). MeshMesh uses its own UI and network implementation.

## Channel priority and retention

Channels have low, normal or high priority. Device limits: automatic, 8 or 16; Android archive limits: automatic, 8, 16 or 32. Automatic low priority retains 16 device messages and 32 Android messages. Every conversation — a channel, a private channel or a direct chat — keeps up to 64 messages of its own (a channel's device limit or automatic low priority keeps fewer); a new message replaces that conversation's oldest, never another conversation's (`src/mesh/History.cpp`). The board has room for 48 full conversations on the M9 and 24 on the Heltec (3072 / 1536 messages in PSRAM); when that room is full, the oldest direct message gives up its slot, and channels (8 × 64 always fit) keep theirs. Active sends are protected until complete. Reducing a cap removes that channel's oldest rows. Messages stay in their slot and an index keeps the time order; the chat list and the unread counts are kept until the history or a read mark changes.

The web page polls the newest 128 messages plus the newest of every older conversation, and an open chat in full (`/api/messages?chat=ID`); USB and BLE `messages` give the same, `messages ID` only that conversation; `status.messages_listed` is the length of a plain `messages` reply.

Compaction writes one row per main-loop iteration and retains the previous complete file until the new snapshot is committed. Presets, channel policies and manual counts use two verified LittleFS copies, keeping large records out of NVS.

Android archives foreground and background reads across all transports, separately by full node public key. Atomic storage is bounded to 32 nodes, 4096 messages per node and 1024 per ordinary conversation. Repeated polls, clock stamping and ACK updates do not duplicate messages. Only messages actually fetched by the app are archived; the standalone web page shows device history.

## Periodic Wi-Fi time

Both boards can save a network and enable periodic NTP without the persistent Wi-Fi client. With that client off and the clock not refreshed for an hour, a temporary connection lasts at most 45 seconds. Success switches Wi-Fi off until the next hour. Failures retry after 10, 20, 40 and 60 minutes. Access point, radar, CSI and Wi-Fi probes take priority. Fresh phone time postpones NTP regardless of the phone transport; web and Android refresh time every 30 minutes.

Configure this in Connection / Internet. Commands: `internet save {"ssid":"...","password":"..."}`, `internet ntp on|off`, `internet` for status. `internet add` still enables the persistent client. Periodic NTP defaults off. NTP success requires an available network and hardware verification.

## Quick counter

Since 0.24.0 the "People counter" is the "Quick counter": up to 8 cards, each with its own name, colour and value
0–999999 (people, laps, sets). A card without a name shows as "Counter N". The open card is shared by the screen,
the page and the app; the manual count of earlier versions becomes the first card. Values are saved 2 s after the
last press (`/meshmesh/tally`); adding, renaming and deleting are saved at once. The last card cannot be deleted.
The module works in images without Dice too. It sits in the Games folder of the menu (and the games page of the web
page).

- M9: the page opens straight on a card — OK/up +1, down −1, left/right turn the cards, and past the last one is "New counter". N or a hold names it, C colours it, R twice resets it to 0,
  DEL twice deletes it, B and W show the BLE and Wi-Fi estimate under the card.
- Heltec V4 (one button): a hold opens the page, then click +1, hold opens the menu: −1, "Next: <name>", "New counter",
  "Reset to 0", "Delete this counter" (hold again within 5 s), BLE, Wi-Fi, window and exit.
- Page and app: cards swipe left and right, a tap on the number is +1, with −1, "Edit" (name and value), colour,
  reset and delete with confirmation, dots and a "New counter" card.

Automatic results are BLE devices and Wi-Fi devices, kept separate from manual counting and from each other. RSSI threshold −100…−30 dBm, window 30/60/300 seconds, optional BLE phone/watch filter. Each table has 128 temporary identifiers and indicates saturation and dropped observations. No names, addresses or payloads are saved by the counter; identifiers are salted per boot and tables stay in RAM.

Background BLE scanning is passive and shares the existing controller with advertising and connections. Passive Wi-Fi listens to probe requests and client frames, hopping permitted channels; it yields to access point, radar, CSI, probes and Internet. Both automatic modes default off.

People may carry multiple devices, devices may not advertise, and addresses may change. Automatic device counts are estimates rather than headcounts and are not added to the manual result. The page explains this beside the indicators.

Commands: `people` returns JSON (`counters` with `name`, `value`, `color`, `current`, `counters_max`; `manual` is the open card's value for older pages); `people do {"action":"change","delta":1}` (`index` picks a card, the open one by default), `reset`, `set` with `value`, `select`, `add` with an optional `name`, `rename` with `name`, `color` with `color` 0–14, `delete`, `window_reset`, `settings` with `ble`, `wifi`, `personal_only`, `window`, `rssi`. HTTP GET/POST `/api/people` has matching Android mappings.
