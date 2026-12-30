# MeshCore channels

Channels are MeshCore group chats: all members share one 16-byte key (AES-128), messages flood through
the mesh without delivery acknowledgements, and the sender's name is not verified. Murmur keeps up to
8 channels, Public included; the list lives in NVS (`meshmesh-mc/channels`, the name and key of each
joined channel, about 50 bytes each) and survives firmware updates. Keys and links use the formats of the MeshCore app and WadaMesh,
so channels and QR codes are interchangeable with them.

## Adding a channel

| Way | M9 | Web page | Heltec V4 (OLED) |
|---|---|---|---|
| Hashtag (`#name`) | Chats → “Add a channel” | yes | via the page |
| Link `meshcore://channel/add?...` | — (no need to type a long link: see invitations) | paste | via the page |
| QR code | shows the QR of its channel | shows the QR | — |
| Name and key (32 hex or base64) | yes | yes | via the page |
| Create a private channel (random key) | yes, then the card with its QR | yes | via the page |
| Hashtag heard on air | list in “Add a channel”: MNU | list | “Join: #name” in the Messages menu |
| Link in a message (an invitation, or posted in any chat) | “Join” button under the message | “Join” button | “Join” button | “Join: name” menu item |

**Hashtag.** The key is the first 16 bytes of SHA-256 of the string `#name`; leading `#` and spaces are
removed first and Latin letters lowered (as WadaMesh and the MeshCore web client do). `#Test`, `test` and
`# test` give the same channel `#test` with the key `9cd8fcf22a47333b591d96a2b848b73f`. A hashtag channel
is open: anyone who knows or guesses the name can read it.

**Link and QR code.** The MeshCore format (`docs.meshcore.io/qr_codes`):
`meshcore://channel/add?name=<URL-encoded name>&secret=<32 hex>`. The `region_scope` parameter (the channel's
region, MeshCore App 1.47+) sets the region on joining since 0.15.0, and Murmur links carry it
(`docs/regions.md`). The link is found anywhere in a text, so a pasted piece of a conversation works too.
QR code: byte mode, error correction M, versions 1–10; the encoder is our own (`src/mesh/Channels.cpp`, its
JavaScript copy is in `web/js/chats.js`), checked bit for bit against python-qrcode and read by zxing.

**Name and key.** 16 bytes: 32 hexadecimal digits or base64 (24 characters with `==`, like the Public key
`izOH6cXN6mrJ5e26oRXNcg==`). MeshCore does not support 256-bit keys, neither does Murmur.

**New private channel.** The device's random number generator makes the key; then open the channel card
and show its QR code or send an invitation. The key of a private channel is shown on the M9 card (QR and
32 hex), on the page over the device access point; the page over the home network (plain
HTTP) does not get the links of private channels, just as it does not get the node key.

**Heard on air.** Packets of channels this node has not joined cannot be decrypted; only the channel's hash
byte is visible, and the name is never sent. Murmur counts such packets (relayed copies once), for up to 64 channels
(the one not heard for longest makes room), and tries names on them:

- the built-in list, `tools/gen/channel_names.txt`: mesh and general topics, everyday words in many languages,
  countries, regions and cities worldwide, with and without accents and hyphens. Every board tries the whole list,
  whatever its radio area. With it come the hashtags of the community catalogue
  [meshcore-channels](https://github.com/marcelverdult/meshcore-channels) (CC0; `tools/gen/channel_catalog.txt`), odd
  ones included: a name is only shown when a packet really opens with it. `tools/gen/channel_names.py` (`--update`
  downloads the catalogue again) writes both to `src/mesh/ChannelNames.h` sorted by hash byte, so a packet costs
  about twenty attempts;
- the hashtags mentioned in this board's chats ("join #foo"): the last 128 that are not in the list, collected
  again from the saved chats at the start. A new one is tried at once on the last three packets kept of each channel.

When a name fits, the channel is shown as “#name — join”, above the unknown ones; its messages are not shown or
kept before joining. A packet's checksum has only 2 bytes, so a name counts only when the decrypted packet also reads
like a channel message. While a hashtag is being typed, the screen and the page show how many of the kept packets it
opens. The key of a private channel cannot be found this way. All of this only listens: nothing is sent.

A hash byte has 256 values, so channels share one now and then. Each named channel has its own entry, also when its hash
is that of a joined channel; a hashtag channel you leave returns to the list with all its packets, those heard while
joined included. The channels without a name that share a hash cannot be told apart and have one entry.

On the M9, OK on one of them shows its details and MNU has a menu that joins it, or asks for the name of an unknown
one. A name that does not open the kept packets of that channel is refused there, and nothing is joined; “Add a channel”
joins any hashtag.

The list is on the M9 in Nodes → “Channels on air” and under “Add a channel”, on the web page in Nodes → “Channels on
air”: packets, signal and when it was last heard (“saved”: before the restart, with the clock not set yet). Named
channels come first; in both groups the one with the most packets is on top, with equal counts the last heard. The list
survives a restart (`/meshmesh/onair.bin`, `src/mesh/OnAir.cpp`): written 30 seconds after a new channel or name, at
most every 15 minutes for packet counts alone, and before a restart from the menu, the page or USB. A power cut or a
firmware installed over USB loses what was not written yet. For a channel without a name the file keeps its newest packet, still encrypted.

**Link in a message (M9).** The chat shows the message as sent, with a button “Join NAME” under it. ↑ selects the
button (↑ again the message itself, with its usual menu) and OK opens a card that shows the type, the
key's ends, the region and how many of the 8 channels are in use, and asks before joining: anyone can post a link in
an open channel. It warns of a `#name` whose key is not that hashtag's, of a name another of your channels has, and of
a full list. OK joins, with the link's region, and opens the channel; BACK there returns to the chat with the link.
For a channel you are in the button is “Open NAME”. Joining sends nothing on air.

**Invitation.** Channel card → “Invite” → a chat contact: a direct message with the channel link is sent
(encrypted with the node keys, with a delivery acknowledgement). Murmur shows it as “Channel invitation …”
and offers to join; stock MeshCore shows the link text. A Cyrillic name longer than 13 letters does not fit
a message (151 bytes) URL-encoded; then its letters go as they are, without `%D0%..`; Murmur reads both.

## Pausing a channel

For a channel you do not need all the time (a test channel, say): paused, it stays joined and in the list, but the
board drops its incoming messages. They are not kept in the history, count as unread nowhere, cause no sound, light or
pop-up, and do not reach a linked companion app; messages sent meanwhile cannot be fetched later. What was received
before stays. Public can be paused too.

- M9: Chats → MNU → “Pause channel”/“Resume channel”, or “Pause channel” in the channel chat's MNU. A paused channel
  is grey in Chats, with a pause sign for its icon, and its chat says so under the title.
- Web page: the switch “Pause channel” on the channel card; the chat list says “paused”. This also serves the Heltec V4,
  whose own screen has no such setting.
- USB and BLE: `channel do {"action":"policy","channel":"<ID>","paused":1}` (0 resumes); `channels` shows it in `policy`,
  `status.channels_paused` has a bit per channel in list order.

Only receiving stops: you can still send to the channel, a relaying board repeats its packets as before, they count in
the packet log, and wardriving pings there work. The pause outlives a restart and is in the backup. Leaving
the channel ends it: joined again, the channel receives.

## Controls

- **M9.** Chats (one line a chat: name, pin, last time, unread count): Public, the channels, the direct conversations (favourite users too, before a first message), then “Add a channel” as the last row. On a channel row
  ←/→ open the channel card; in a chat, the button under a message with a channel link joins that channel. Card: QR code, hash, key of a private channel,
  “Invite…” (OK opens a list of the chat contacts by name; ↑/↓ choose, OK sends), “Leave channel” (OK twice).
  The chat settings (MNU in a channel chat) have the same “Invite a contact” list. In a chat MNU always opens its
  settings, also while a message is highlighted (as when the chat opens at its first unread one); OK opens the message's menu.
  MNU on Chats, for the highlighted chat: “Mark as read”/“Mark as unread”, “Pin to top” (up to 8), for a channel “Pause channel”, and, for a chat
  with a user, “Rename”: a name of your own shown in Chats and the chat instead of the one the node advertises, and in
  Nodes after the hops (the Nodes search finds it too; on this board only, never sent; up to 16, `/meshmesh/aliases.0|1`, USB `alias`; in the backup). A renamed chat also has “Revert
  to original name”, which drops it; saving an empty name or the original one does the same. “Mark all as read” is
  always there.
- **Heltec V4 (OLED).** Messages name their channel (`Linda #amsterdam`); the “OK”/“Got it”
  replies write to the same channel.
- **Web page and app.** Chat list with the channels, “+ Channel”, channel card with the QR code,
  invitations, removal.
- **USB and BLE.** `channels` lists them (with keys); `channel do {JSON}`:
  `{"action":"add","hashtag":"test"}`, `{"action":"add","link":"meshcore://..."}`,
  `{"action":"add","name":"Friends","key":"<32 hex>"}`, `{"action":"add","create":"Friends"}`,
  `{"action":"remove","channel":"<ID>"}`, `{"action":"invite","channel":"<ID>","to":"<node>"}`,
  `{"action":"probe","hashtag":"ru"}`. Sending: `send <channel ID> text`. HTTP has the same actions:
  `GET/POST /api/channels`.

A channel's ID in the history is `FF` followed by the first 7 bytes of SHA-256 of its key (Public: `ALL`).
A channel that was left disappears from the list; its messages stay in the history and come back when it
is joined again. Public cannot be removed.

## Limits

- One transceiver: channels work on the current radio profile; a channel on another frequency is not heard.
- Channels have no delivery acknowledgements (as in MeshCore); the sender's name is part of the text and is not verified.
- Channels are not added in the repeater and room server modes.
- What has been checked on devices: [verification.md](verification.md).

## Notifications and retention

[Notifications, quick replies, channel priority and retention, periodic time and counting](notifications.md).
