# Position privacy

Your position leaves the board only in what it sends to other nodes. Two settings control that: whether
adverts carry the position at all, and how precise every position sent is. The screen, the device web page,
USB and the phone over the companion link always keep the exact fix: they belong to the owner.

## What sends a position

| Sender | When it carries the position |
| --- | --- |
| Advert on "Announce" (hold GPS on the M9, the Heltec menu, USB `hello`, the automatic announce, a MeshCore app's advert) | only with **Position in adverts** on |
| "Share position" / "Send position" (Navigation, the Heltec GPS page, the web page, USB `position`) | always: this is the deliberate share |
| Quick send with "Add GPS position" | when that option is on (` @lat,lon` after the text) |
| Wardrive ping on `#wardrive` with coordinates | when the wardrive setting adds them |
| Telemetry reply to a contact that asked (normal mode) | only to a contact allowed **position** in its telemetry permission (off for every contact by default, see below) |
| Repeater and room mode: the advert with the admin's `gps advert share`, telemetry with location permission, the CLI's `gps` | as MeshCore's admin settings say |

Every one of these goes at **Position precision**.

## Settings

- **Position in adverts** (`pos_advert`, NVS `pos_adv`): off by default, also after an update from a version
  that always put the fix in adverts. Off: announcing tells the mesh the name and key only; "Share position" is
  the one way to send where you are.
- **Position precision** (`pos_precision`, NVS `pos_prec`): `exact`, `100m`, `1km` or `5km`; `exact` by default.
  A coarse position is the centre of a fixed grid cell of that size (`src/mesh/Position.h`): at most half the
  cell's diagonal from the fix (about 71 m, 710 m, 3.5 km), and the same answer every time inside the cell.
  Messages show it with matching decimals (5, 4, 3, 2). Random noise is not used: averaged over many adverts it
  gives the fix away.

Where: M9 Settings → GPS (with the GPS receiver; the Navigation tool with the compass is on Home), the Heltec
GPS page (hold: menu), the web page's Settings, USB `set {"pos_advert":false,"pos_precision":"1km"}`. Backups
carry both.

Stock MeshCore apps show a coarse position like any other: the protocol does not change.

## Telemetry for contacts

Other MeshCore nodes can request a node's telemetry (the app's "Telemetry" on a contact). In normal mode the
board answers only the contacts you allow, and every contact starts with nothing allowed: the request then gets no
answer at all. Per contact:

- **Battery**: the battery voltage. Nothing is answered without it.
- **Position**: the GPS position at **Position precision**, only with a trusted fix.
- **Sensors**: the chip's temperature (the boards have no air sensor).

The permission is MeshCore's own (bits 1–3 of the contact's flags, as the stock companion keeps them), so the
MeshCore app connected to the board shows and changes it too. It is saved with the contacts, survives an update
(contacts saved before it read as "nothing") and goes into backups. A blocked node gets no answer. The asker can
leave parts out, not add any.

Where: M9 node card → MNU → Telemetry (OK steps off, battery, + position, + sensors), the web page's node card,
USB `telemetry NODE_ID none|all|battery,position,sensors`; `status` counts the answers (`telemetry_served`).
The Heltec has no screen control for it.

## Update checks

While the M9's Wi-Fi client is on (off by default) it asks `murmur.basontech.com` for the latest release once after
connecting and then daily ([update.md](update.md)). The request carries the firmware version and the board model in its
user agent, and like any web request the IP address; no node name, key or position. Turning Wi-Fi off stops it.

## Limits

- A coarse position is not anonymity. The repeaters that relay your packets (the path) and the signal strength
  at nearby nodes also tell roughly where you are.
- Crossing from one cell to the next shows that you are near the edge between them.
- Adverts are kept by every node that heard them and collected by public map sites; what was sent before cannot
  be taken back.
- Wardriving is about precise coverage: a coarse ping position makes the community coverage data less useful.
  The local wardrive log keeps the exact fix.
- In repeater and room mode the admin's MeshCore settings still decide whether the advert carries a position;
  the precision applies on top.
