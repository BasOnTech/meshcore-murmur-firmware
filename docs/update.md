# Firmware update over Wi-Fi (M9)

The M9 can install a newer Murmur itself, over the Wi-Fi client (Connections → Internet over Wi-Fi). The Heltec V4
cannot: it has no Wi-Fi client with downloads; update it from the site or over USB.

## On the screen

While the Wi-Fi client is online the board reads `https://murmur.basontech.com/release.json` ten seconds after it
connects and then once a day (an hour later after a failure). When the site has a newer firmware, Home shows it as its
first row, above Chats: **Firmware 1.20.1 · Update available**. Home still opens on the first app. The row stays until
the update is installed or the board restarts (it is not saved). Without Wi-Fi nothing is checked.

OK on the row, or Settings → **Firmware info** at any time (it names the new version and "update available" when there is one), opens the page: the new version and the installed one, and
what an update needs:

| Needs | Ready when |
|---|---|
| Wi-Fi | the client is online, the clock is set (certificates need the date), in normal mode |
| Free space | the app slot that is not running holds the image |
| Battery | 30 % or more, or USB power |

The second button (Right, then OK) opens **What's new**: the changes of every version after the installed one, newest first, as on the site (Up and
Down scroll, Left and Right turn a page). The list is downloaded right after a check finds a newer version. If that
fails the update is offered all the same, and OK on the empty page tries again. While no newer version is known, also
without Wi-Fi, the page shows the changes of the installed version and those before it, which are built into the
firmware (`tools/build/pio_changes.py`).

The first button does what is next: connect to Wi-Fi, check now, or install. Nothing is installed without it, and the
page warns that updating is at your own risk. The download
takes about two minutes; the page keeps the screen on and takes every key meanwhile, BACK cancels. The radio keeps
working. Then the board restarts with the new firmware. Settings, the node key, contacts and history stay.

"Newer" is a higher version number. A later build of the same version is not offered: it reaches the boards with the
next version bump, or from the site or over USB ([releases.md](releases.md)).

## How it is kept safe

- The release list and the image come over HTTPS with the board's root certificates (`src/net/RootCerts.h`). There is
  no setting for another server; only a build flag (`MM_UPDATE_SITE`) changes it.
- The image is written to the slot that is not running (6.2 MB each, `partitions.csv`). The running firmware is not
  touched; a broken or cancelled download changes nothing.
- The image must have the size and the SHA-256 that `release.json` gives for this board, then ESP-IDF checks it
  again before the boot slot changes. The images are not signed: whoever controls the site controls the updates.
- The new firmware starts on trial. It is confirmed after running for 30 s, or by a restart or power-off asked for
  before that (`updater::confirm`). If it crashes, or RESET or the power switch cuts it off in those 30 s, the
  bootloader starts the old firmware again and the page says so.
- The bootloader and the partition table are not updated over Wi-Fi. The site installer and USB flashing write all
  parts and go back to the first slot.
- On a board whose storage had to move into the free slot (`fsformat`, `src/core/Storage.h`) there is no room: the
  page shows "No free slot".

## Over USB or BLE

`update` (state, versions, what is ready, the size of the list of changes, the running slot), `update check`, `update start`, `update cancel`.

Code: `src/net/Updater.cpp`, the download in `src/net/Internet.cpp` (`fetch`), the page `src/ui/UiUpdate.inc`, the row
`homeOrder` in `src/ui/UiHome.inc`. `tools/site/pages.py` writes `bytes` and `sha256` per board into `release.json`
and `publish_check.py` compares them with the image. The changes are `firmware/changes.txt` on the site, at most 12 KB
of plain text (`board_text()` in `tools/site/changelog.py`, from the same commits and edits as the site's changelog; the
oldest versions are left out), read by `src/net/ReleaseNotes.h`. They are not in `release.json`: boards read that
into 4 KB, and a longer one would stop their updates (`publish_check.py` refuses it). What was checked: [verification.md](verification.md).
