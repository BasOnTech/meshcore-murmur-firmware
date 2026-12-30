# MeshCore apps (companion protocol)

Since 0.9.0 the stock MeshCore apps can connect to a board running Murmur: MeshCore,
MeshCore Open and other clients of the companion protocol, for example the `meshcore` Python library.
The app works with the board's own chats, contacts and channels. Chess, the pet, the dice, maps and
the radar stay on the board's screen and web page.

## Connecting

A newly installed board starts with Bluetooth off to save power: turn it on once (M9: Settings → Connections → Bluetooth LE, OK;
Heltec: the Bluetooth page, hold; the device web page: the Bluetooth LE card; USB: `ble`). It then stays on across restarts until you turn it off. A board
updated from an earlier version keeps Bluetooth as it was. The board's Bluetooth advertises as stock firmware does: the Nordic UART
service (`6E400001-B5A3-F393-E0A9-E50E24DCCA9E`) and the name `MeshCore-<node name> XXXX` (XXXX are the first 4 hex digits of the
node key, so boards with the same name differ in the list of devices; they are left out when the name is longer than 15
bytes, which is then cut to 20; on the mesh the node keeps its plain name). MeshCore apps find the board by this name. Like stock firmware it carries the TX power and no manufacturer data: iOS's AccessorySetupKit (MeshCore One)
did not list the board while it carried an `MM` mark there. The board's own service `7a9e0001-…` still answers. One phone connects at a
time.

Pairing is protected by the same PIN shown on the screen. The `MeshCore-…` name is shown in "Connections"
on the screen and on the web page. The radar counts Bluetooth devices named `MeshCore-`, `Murmur ` and
`MeshMesh ` (older firmware) as mesh nodes.

The same protocol works over USB, as on the stock firmware: the byte `<`, a 2-byte length (low byte
first), then the frame; replies come as `>`, the length, the frame. Text USB commands keep working.
The first text command closes the link with the app, so frames never mix with text.

## What works

Protocol version 10 (`examples/companion_radio` of MeshCore companion-v1.17.1), code in `src/mesh/Companion.inc`.

- Device and node information: name, key, radio parameters, power.
- Contacts: the list (also only those changed since a given mark), lookup by key, adding, editing,
  removing, path reset, exporting and importing a contact card, sending a contact's card to nearby nodes.
- Direct messages. The app retries on its own; the board makes one attempt per request. A retry of
  the same message does not add a new history row. The delivery acknowledgement (ACK) reaches the app
  as on the stock firmware, also after its timeout has passed.
- Channels: the list by number, joining by key or hashtag, leaving. Public stays first.
- Receiving: direct and channel messages wait for the app in a queue (12 frames, in RAM). When it
  overflows, old channel messages go first. Messages appear on the screen as usual.
- A copy of every packet heard (`PUSH_CODE_LOG_RX_DATA` 0x88), by which apps count the repeats of their messages.
  A channel message goes out with the time the app gave it, so the app recognises the repeats.
  Copies are skipped while replies wait in the queue, and for packets too long for a frame (over 173 bytes).
- Node advert (flooded or zero-hop), time (read and set), name, radio parameters, power, relaying,
  path hash size (since 0.11.0, `CMD_SET_PATH_HASH_MODE`: mode 0–2 = 1–3 bytes; the same setting as
  “Path hash size” on the board), battery and storage, core, radio and packet statistics, restart.
- Messages sent from the app are kept in the board's history and shown on the screen and the web page.
- Since 0.10.0, MeshCore repeaters and rooms (stock ones and Murmur in a server mode): login with a
  password (admin, member, guest), CLI commands and their replies, status, telemetry and binary requests
  (neighbours, access list), anonymous requests, room posts with ACK and the room's posts (signed messages
  with their author), connection check and logout. CLI replies and room posts reach the app only: the
  screen and the web page do not show them yet.
- Since 0.10.0, path trace through given repeaters (hashes and the SNR of each hop) and path discovery to
  a node (a flooded telemetry request; both paths go to the app and are not stored as the route). The
  board's own telemetry is its battery voltage.
- Since 0.15.0, regions (`docs/regions.md`): the default region (`CMD_SET_DEFAULT_FLOOD_SCOPE` 63,
  `CMD_GET_DEFAULT_FLOOD_SCOPE` 64; the same "Region" as in the board's radio settings), the session region
  (`CMD_SET_FLOOD_SCOPE_KEY` 54: a key, a reset or the "unscoped" flag; it holds while the app is connected) and
  zero-hop control packets (`CMD_SEND_CONTROL_DATA` 55, answers as `PUSH_CODE_CONTROL_DATA` 0x8E) for the app's
  region search.

The clock. A repeater or room drops a request whose time is not newer than the client's previous one
(replay protection). The official apps set the board's clock when they connect; if the clock is not set
and the app has already sent a message with its own time, the board's next requests are refused until
the clock is set. The room's "read up to" mark is kept on the board only until a restart: after it the
room may send past posts again.

Input limits are those of the screen: radio parameters within Murmur settings (150–960 MHz,
BW 62.5/125/250/500 kHz), the name up to 24 bytes of UTF-8, a channel name by the rules of `docs/channels.md`.

## What is missing

The board answers these commands with "unsupported" (`ERR_CODE_UNSUPPORTED_CMD`):

- raw packets, channel data, data signing;
- the telemetry mode of the other parameters: in normal mode the board answers telemetry requests only from the
  contacts allowed, per contact and off by default ([privacy.md](privacy.md#telemetry-for-contacts)), so a path
  discovery to it from any other node gets no answer; repeaters and rooms answer;
- coordinates for the advert set from the app (the position comes from the board's GPS), other
  parameters (extra ACKs, manual contact adding), auto-add settings, receive delay,
  PIN change;
- exporting and importing the private key (answered "disabled", as on stock firmware without that option).

Chess moves arriving over the radio are not passed to the app: they are service messages.
Channels with 256-bit keys are not supported by MeshCore either.

In the repeater and room modes only the device information request answers: those modes have no chats.

## Verification

Checked on MeshMesh 0.9.0–0.10.0, before the fork, and not rerun on Murmur as a whole:

- the Heltec V4 and a T114 over USB frames (`tools/hw/companion_check.py`, both ways): direct messages with
  ACKs, replies, Public, one copy on the peer;
- the `meshcore` 2.3.15 Python library on the Heltec V4 over USB, the T114 as a room and as a repeater:
  admin login, status, CLI (`ver`, `get name`), room and repeater telemetry (voltage, temperature), a room
  post with ACK, the room's post with its author, the board's own telemetry, path trace through the T114
  (6 of 6 in a row), path discovery to the repeater. A wrong password: the repeater does not answer and
  the app waits for its timeout (as with stock firmware).

On this computer, in `tests/run.sh` (under the address and undefined-behaviour sanitizers): `tests/companion_check.py`
builds the real `MeshRadio` (with this protocol) and MeshCore core with stand-ins for the transceiver and the board
(`tests/companion/`), runs an app session (device query, app start, a contact added and listed, a text sent, a
channel set and read, the node renamed), then every command code with malformed frames of 1 to 48 bytes, frames over
the limit and random ones, and the session again. It checks the protocol code, not the radio or another node.
A name for the node that is not UTF-8 or has a control character is refused (as in the settings).

Not checked from a phone over Bluetooth.
