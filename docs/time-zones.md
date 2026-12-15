# Time zones

The board's clock keeps UTC (from the phone, NTP, GPS or the RTC: `src/core/Clock.cpp`); the screens, the web page,
quiet hours and the pet show local time by the **time zone** (`Config::zone`, NVS `tz`, `src/core/TimeZone.h`).
A zone follows its summer time by itself; **Fixed UTC offset** keeps the offset typed by the owner all year
(`utc_offset`, as before zones existed).

| Zone (as listed; places it covers) | Standard time | Summer time | Rule |
|---|---|---|---|
| Hawaii | UTC−10 | — | |
| Alaska | UTC−9 | UTC−8 | US/Canada |
| Pacific (Los Angeles); also Vancouver | UTC−8 | UTC−7 | US/Canada |
| Mountain (Denver); also Calgary | UTC−7 | UTC−6 | US/Canada |
| Arizona | UTC−7 | — | |
| Central (Chicago); also Winnipeg | UTC−6 | UTC−5 | US/Canada |
| Saskatchewan | UTC−6 | — | |
| Costa Rica | UTC−6 | — | |
| Eastern (New York); also Toronto | UTC−5 | UTC−4 | US/Canada |
| Atlantic (Halifax) | UTC−4 | UTC−3 | US/Canada |
| Amazon (Manaus) | UTC−4 | — | |
| Newfoundland | UTC−3:30 | UTC−2:30 | US/Canada |
| Brasilia (Sao Paulo) | UTC−3 | — | |
| Azores | UTC−1 | UTC+0 | EU |
| Western Europe: London, Dublin, Lisbon | UTC+0 | UTC+1 | EU |
| Central Europe: Amsterdam, Berlin, Paris | UTC+1 | UTC+2 | EU |
| Eastern Europe: Helsinki, Athens | UTC+2 | UTC+3 | EU |
| Bangkok, Hanoi | UTC+7 | — | |
| Western Australia | UTC+8 | — | |
| Northern Territory | UTC+9:30 | — | |
| South Australia | UTC+9:30 | UTC+10:30 | Australia |
| Queensland | UTC+10 | — | |
| Eastern Australia: Sydney, Melbourne, Hobart | UTC+10 | UTC+11 | Australia |
| New Zealand | UTC+12 | UTC+13 | New Zealand |

Rules: EU — last Sunday of March to last Sunday of October, 01:00 UTC; US/Canada — second Sunday of March 02:00 to
first Sunday of November 02:00 local; Australia — first Sunday of October to first Sunday of April; New Zealand —
last Sunday of September to first Sunday of April (both at 02:00 standard time). A rule change by a government needs
a firmware update. `tests/time/zone_check.py` compares every zone with the IANA data second by second around each
switch, 2024–2040.

## Choosing

- **M9:** Settings → Screen & device → Time zone: OK opens the list (Fixed, then west to east, each with its offset
  now; `PickZone` in `src/ui/UiPick.inc`), <> also steps through it; Save stores it. The UTC offset row below it is
  typed only with Fixed, otherwise it shows the zone's offset now.
- **Web page:** Settings → Screen: Time zone, and the UTC offset used with Fixed. The page shows times by the zone
  with the browser's own zone data (`zoneOffset` in `web/js/core.js`).
- **USB/BLE:** `timezone` (`{"time_zone":"Europe/Amsterdam","name":"Central Europe","utc_offset":60,"local_offset":60}`),
  `timezone list`, `timezone CODE` (an IANA name of the list, or `fixed`); `set {"time_zone":"America/Chicago"}`.
  `status` carries `time_zone` and `local_offset` (minutes east of UTC now), `config` `time_zone`.
- **Site installer:** a Time zone row under the radio area: the browser's own zone when the list has it, else one
  with the same offsets in January and July; written as `MMTZ:<code>` at 0x8C40 of the partition table sector and
  taken with the installer's area (only by a board without an area).
- **Defaults:** the first radio area chosen sets the zone when the country has a single one (the Netherlands:
  Central Europe; the United States, Canada and Australia have several and keep Fixed until chosen).

## 12-hour and 24-hour times

**Time format** (below the UTC offset on the M9; in Settings on the Heltec; Settings → Screen on the web page) shows
times as 21:05 or 9:05 PM: `set {"time_format":"12h"}` or `"24h"`, NVS `hour12`, `src/ui/TimeText.h`. The default is
24-hour; the United States chosen as the first radio area sets 12-hour. On the Heltec a message's time is shortened to
`9:05p`. The browser draws the start and end of the page's own quiet hours (Notifications) in the format of the phone
or computer.

## Updating from a version with only the UTC offset

A board updated in Europe moves once from the offset of winter or summer time to its zone: +60 or +120 to Central
Europe, and in the United Kingdom and Portugal 0 or +60 to Western Europe (`zones::migrate`). Any other offset stays
Fixed. A backup carries `time_zone` with the other settings.
