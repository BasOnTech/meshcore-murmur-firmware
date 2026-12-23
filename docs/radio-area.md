# Radio area

The radio area is the country where the board is used, and so which frequencies it may transmit on. It is separate
from a MeshCore [region](regions.md) (flood scope), which only says how far repeaters carry a packet. Every country of
the regional presets (`src/mesh/RadioPresets.h`, the MeshCore app's list) has an area; the table is in
`src/mesh/RadioArea.h`.

| Area | Sends on (MHz) | Preset when first chosen | Source |
|---|---|---|---|
| Australia | 915–928 | Australia | ACMA, LIPD class licence |
| Brazil | 902–907.5, 915–928 | Brazil | Anatel, restricted radiation (Res. 680); 907.5–915 is reserved |
| Canada | 902–928 | Canada | ISED RSS-247 |
| Costa Rica | 902–928 | Costa Rica | TTN country list; SUTEL's plan (902–940 reported) only second-hand |
| Czech Republic, Hungary, Netherlands, Portugal, Slovakia, Switzerland | 433.05–434.79, 863–870 | the country's preset (Portugal 868) | CEPT ERC Recommendation 70-03 |
| United Kingdom | 433.05–434.79, 863–870 | EU/UK (Narrow) | Ofcom IR 2030 |
| Europe, other country | 433.05–434.79, 863–870 | EU/UK (Narrow) | CEPT ERC Recommendation 70-03 |
| New Zealand | 915–928 | New Zealand (Narrow) | RSM, SRD General User Radio Licence (low EIRP limits) |
| Thailand | 920–925 | Thailand | NBTC, AS923 |
| United States | 902–928 | USA | FCC part 15 |
| Vietnam | 920–923 | Vietnam (Narrow) | AS923-2 (the narrower of the sources) |
| Other | 150–960, everything the transceiver tunes | none: the settings stay | — |

The bands are where these boards' LoRa use is licence-free; power limits, duty cycles and listen-before-talk rules
(New Zealand's EIRP cap, AS923) are not modelled, and only the EU duty cycle is shown (Settings → Radio, airtime).
Where sources differ the narrower band is taken. The whole channel counts, not only its centre: 869.99 MHz at
62.5 kHz crosses 870 MHz and is refused in Europe. Other is for places the table does not cover; the owner is
responsible for the rules there, as with Custom values anywhere. These were checked from public sources on
2026-12-09, not with the regulators: check before relying on them.

## Rules

- **Until an area is chosen the board only listens.** It receives, shows and stores packets, but sends nothing:
  no messages, adverts, ACKs, relays, logins or region searches (`Config::canTransmit`; every packet passes
  `startSendRaw` in `src/mesh/MeshRadio.cpp`). A message typed meanwhile is refused with "Choose a radio area first".
- **A channel outside the area is refused** wherever the radio changes: Settings on the M9, the Heltec and the web
  page, USB/BLE `set`, `radio try`, `radio previous`, the MeshCore app's radio command, and the server CLI of the
  repeater and room modes (`set freq`, `tempradio`).
- **The preset lists follow the area** (M9, the web page, `radio presets`): a country offers its own presets (the
  United States: USA and USA - Southern California; Australia: its five), a European country also the pan-European
  ones (EU/UK, EU 433 MHz), "Europe, other country" every European preset (a border region may use a neighbour's),
  and Other every preset. Custom is always there, within the area's bands (`radioarea::offers`).
- **Choosing an area** for the first time applies its preset. A later change applies the new area's preset when the
  preset in use is not one the new area offers, or the channel lies outside its bands (`radiopresets::areaChanged`):
  United States → Canada moves USA to Canada, Netherlands → United Kingdom moves Netherlands to EU/UK (Narrow).
  A preset the new area offers stays (Europe, other country → Netherlands on the Netherlands preset), and so do
  Custom values inside its bands. A flood region the old preset set (Netherlands: `nl`) goes with it; one the owner
  typed stays. Other keeps every setting.
- **Updating from a version without the setting** guesses the area once, so no board stops sending: the country
  of the preset chosen last when the channel fits it (Netherlands (Limburg) → Netherlands, USA - Southern
  California → United States, EU/UK → Europe, other country), else Europe for a Custom channel in its bands, else
  Other. When no flood region is set, the region of the preset the channel fits comes with it (Netherlands: `nl`).
  Elecrow's factory image keeps its settings under the same NVS name, so an install over it without an erase
  (`pio run -t upload`, the site without "Erase") takes this path, not the new-install one: the site installer's
  country and preset are then ignored.
- A new install (or an erased NVS) starts without an area. The site installer can set it (see below); otherwise
  the board asks.

## Where to choose

Everywhere the country is chosen first, then one of its presets (its usual one is preselected), so a board
installed by hand (esptool, PlatformIO) starts on the right network as well as one from the site. A country with a
single preset (Canada, Brazil, Thailand…) skips the second step; Other keeps the device's settings.

- **M9:** a list (by name, Other last; the bands on the right, the focused area's bands and preset below) after the
  device mode choice at boot while none is chosen (BACK: later), and Settings → Radio → Radio area (OK opens it;
  saved at once, so other unsaved radio changes must be saved or cancelled first). A country with several presets
  then opens their list; the one chosen is saved at once (`presetAfterAreaDone` in `src/ui/UiSettings.inc`), BACK
  keeps the usual one. The board sends once the country is saved.
- **Heltec V4:** the radio editor starts with Area and Preset. After the device mode choice at boot it opens on
  Area; click steps through the areas in the same order, hold ends editing and moves on to Preset when the area
  has several (click steps through them), then to Save. A name too wide for the row shows as its code; a long
  preset name is cut.
- **Web page:** a card on Home and Settings while none is chosen: a country, then its presets (`radio presets
  CODE`), one Save for both; and the Radio area field in Settings → Radio.
- **USB/BLE:** `area` shows it (`{"area":"nl","name":"Netherlands","bands":"…","tx_allowed":true}`), `area list`
  lists them (code, name, bands, preset), `area CODE` sets it; `set {"area":"us"}` does the same. Codes: ISO 3166
  (`au br ca cr cz hu nl pt sk ch gb nz th us vn`), `eu` (another European country) and `other`. `status` and `config` carry `area` ("" when not chosen) and `status`
  carries `tx_allowed`.
- **Site installer:** a Radio area row under the device language: the country (guessed from the browser's time
  zone, or "Ask on the device") and its presets, from `firmware/radio.json` (`tools/site/radio_json.py` compiles
  the firmware's own tables, so the lists match the board's). The page builds the partition table it flashes:
  `MMLANG:<lang>` at 0x8C00, `MMAREA:<code>` at 0x8C10 and `MMP:<preset>` at 0x8C20 (32 bytes) of the table's
  sector. The firmware takes them only when no area is set (`Config::load`): it never changes one already chosen
  or guessed, and a preset the area does not offer is ignored (its usual one is used).
- **USB/BLE:** `radio presets CODE` lists the presets another area offers, without changing anything.

NVS key `area` (one byte, `radioarea::Area`; new areas are added at the end, numbers never move). A backup carries it; a restore sets the area before the radio profile.
