# Comparison with MeshCore and WadaMesh

State of Murmur 1.4.0 from the sources as of 4 December 2026. Sources:
MeshCore `companion-v1.17.1` (companion, repeater, room server, secure chat) and
WadaMesh (firmware with the MeshCore core and an LVGL interface for the M9).
“Yes” means implemented in code. What is confirmed on hardware is listed in
[verification.md](verification.md).

## MeshCore protocol

| Feature | Murmur | Where |
| --- | --- | --- |
| Ed25519 key, signed adverts, receiving other nodes' adverts | Yes | `src/mesh/MeshRadio.cpp` |
| GPS position in the advert and the advert on a hold of the GPS key; as in the stock companion, no periodic adverts: the node advertises itself only with a new key or a new name after boot. The position goes out only with "Share position in adverts" and at the chosen precision ([privacy.md](privacy.md)) | Yes | `MeshCoreBackend::advertise`, `src/mesh/Position.h` |
| Direct messages TXT_MSG, ACK, 3 attempts, direct/flood along the known path | Yes | `startMessage`, `processAck` |
| Public channel (GRP_TXT) | Yes | `onChannelMessageRecv` |
| Hashtag and private channels (`#name`, own key, link/QR, invitations) | Yes, up to 8 including Public ([channels.md](channels.md)) | `src/mesh/Channels.cpp` |
| Relaying with our relay limit, duplicate suppression | Yes | `allowPacketForward` |
| Contacts: auto-add, node type, path, saving | Yes, up to 192 in LittleFS (`/meshmesh/contacts.bin`); a full table overwrites the repeater, room or sensor heard longest ago, a user only when none can go; never a favourite or a node with chat history or a game | `src/mesh/MeshRadio.cpp` |
| Path reset, contact deletion, erasing all nodes | Yes; "Erase all but favourites" (favourites and nodes with a conversation or a game stay) can be undone for 60 s | `MeshRadio::resetPath/removeContact/removeAllContacts` |
| Blocking nodes | Yes, up to 16, by key (channel senders by name) ([blocking.md](blocking.md)) | `src/mesh/Blocklist.cpp` |
| Server modes: repeater and room server, like the stock `simple_repeater` / `simple_room_server` (login, status, telemetry, neighbours, ACL, CLI, posts, regions) | Yes: separate modes, chosen at boot ([repeater.md](repeater.md)) | `src/mesh/MeshServer.cpp` |
| Login to another node's room server/repeater from normal mode (ANON_REQ), room posts (SIGNED_PLAIN) | Yes: M9 screen, web page, USB `remote` | `src/mesh/Remote.inc`, `src/ui/UiRemote.inc` |
| Commands to another node's repeater from normal mode (CLI, TXT_TYPE_CLI_DATA) | Yes (M9, web; not the Heltec V4 screen) | `src/mesh/Remote.inc` |
| Status, telemetry (CayenneLPP) and neighbour requests to other nodes | Yes: screen, web page, USB, MeshCore apps | `src/mesh/Remote.inc` |
| Replies to other nodes' requests | Telemetry (battery, position at the owner's precision, chip temperature) to the contacts allowed, per contact and off by default ([privacy.md](privacy.md#telemetry-for-contacts)); status and neighbour replies: no | `onContactRequest` |
| Trace path, path discovery, discover neighbours (CONTROL) | Trace from the screen and web page; path discovery from MeshCore apps; zero-hop control packets only for the region search; neighbour discovery: no | `src/mesh/Remote.inc`, `src/mesh/RegionSearch.inc` |
| Share contact (zero-hop), export/import, `meshcore://` | Own contact as a QR code (`meshcore://contact/add`): M9 Nodes → MNU, web Nodes. Zero-hop share and card export/import from MeshCore apps; on the board only through backups and USB `contact add {JSON}` | `channels::contactLink`, `src/mesh/Companion.inc` |
| Favourite contacts | Yes: listed first with a star, never overwritten, kept by "Erase all but favourites"; the MeshCore app's star is the same flag | `MeshRadio::setFavourite`, `src/mesh/Companion.inc` |
| Contact search | Yes: by name, on the M9 (type on the Nodes page) and the web page | `sortNodes` in `src/ui/Ui.cpp`, `web/js/nodes.js` |
| Manual add, auto-add settings | No | — |
| Regions (flood scope): default, per channel, search among repeaters, MeshCore apps' commands ([regions.md](regions.md)) | Yes | `src/mesh/Regions.cpp`, `src/mesh/RegionSearch.inc` |
| Path hash size | Yes, 1–3 bytes, 2 by default | `src/mesh/MeshRadio.cpp` |
| Multi-ACK, GRP_DATA, raw packets | No (GRP_DATA is only named in the packet log) | — |
| Companion API (the official apps over BLE/USB/TCP) | Yes over BLE and USB, no TCP ([companion.md](companion.md)) | `src/mesh/Companion.inc` |

Consequences for exchange with third-party nodes: in normal mode Murmur exchanges direct and channel messages,
logs in to repeaters and room servers, reads room posts and requests status and telemetry. It answers telemetry
only to the contacts allowed, and answers no status or neighbour requests. In repeater or room server mode, the
official MeshCore app logs in with a password and controls the board through the CLI.

## WadaMesh interface on the M9

Murmur has: a status bar with unread messages, GPS, Wi-Fi/BLE, signal level from the SNR of the last packet,
clock and battery; avatars with initials and unread badges; ✓ / ✓✓ / error marks on direct messages and a mark
when no repeater passed a post on; a byte counter; replies, copy and paste between chats, pinned and unread chats;
a node card (write, on the map, path reset, telemetry permissions, delete); blocking from a chat's menu; per-kind node lists (users,
repeaters, rooms, sensors), most recently heard first; distance and bearing to a node with a fresh GPS fix; a map
with nodes, compass heading and a scale bar, offline maps with relief and contour lines on the SD and online OSM
tiles over Wi-Fi; regional radio presets (the MeshCore app's community list), a radio settings test and the
previous profile; a lock screen with clock, date and an unread summary; key help; the keyboard light's brightness
(the keyboard controller lights the keys on a press by itself, so there is no flash on a new message). Beyond WadaMesh: a Wi-Fi/BLE/LoRa
signal radar and a Wi-Fi CSI motion sensor, a spectrum analyser, a packet log with airtime against the EU duty
cycle, a battery log, wardriving, notifications with quiet hours, the packet path of a message (repeaters by
path hash, SNR/RSSI, repeats of our own messages; on the map where its nodes shared a position), backups, and games (chess, draughts, battleship, solitaire,
dice, a network pet).

Missing compared with WadaMesh:

- Contacts: sorting other than by favourites and last heard, a list of discovered nodes separate from contacts;
  search and starring on the Heltec's own screen.
- Room servers and repeaters: telemetry with charts, range test.
- Radio: the airtime factor in normal mode (repeater and room modes have it in the CLI).
- Device: first-run wizard, interface size, control
  centre, more languages (we have English). Updates over Wi-Fi: yes, M9 ([update.md](update.md)).
- Other: Lua apps and a store, terminal, file manager, web browser, remote control/VNC, MQTT, console mode.

## What to add first

1. Telemetry charts for repeaters and a range test with a selected node.
2. Answers to status requests and neighbour discovery (CONTROL).

Each network item is tested with a third-party MeshCore node: adverts in both directions, addresses, keys,
messages and delivery receipts. Receiving a packet does not prove that the exchange works.
