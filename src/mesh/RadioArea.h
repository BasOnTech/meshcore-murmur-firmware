#pragma once
#include <Arduino.h>
#include "i18n/I18n.h"
// The radio area: the country (or Europe, or Other) where the board is used, and so which frequencies it may
// transmit on (Config::area, NVS "area", docs/radio-area.md). Until an area is chosen the board only listens
// (Config::canTransmit); a channel outside the area's bands is refused wherever the radio settings change
// (applySettings, the server CLI) and never sent on. Every country of the regional presets (RadioPresets.h) has an
// area. Other: every frequency the transceiver tunes, for places this table does not know; the owner answers for it.
namespace radioarea {
// Stored in NVS by number: new areas go at the end, never between (as the languages in I18n.h).
enum Area : uint8_t { Unset = 0,
                      Europe = 1,
                      UnitedStates = 2,
                      Canada = 3,
                      Other = 4,
                      Australia = 5,
                      NewZealand = 6,
                      Brazil = 7,
                      CostaRica = 8,
                      Thailand = 9,
                      Vietnam = 10,
                      Netherlands = 11,
                      Czechia = 12,
                      Hungary = 13,
                      Portugal = 14,
                      Slovakia = 15,
                      Switzerland = 16,
                      UnitedKingdom = 17,
                      Count };
struct Band {
  float from, to; // MHz: the whole channel (centre ± half the bandwidth) lies inside
};
struct Info {
  const char* code;   // USB/web/NVS install tag: ISO 3166 country code, "eu", "other"; "" - not chosen
  const char* name;   // N_(): trText() on the screens
  const char* preset; // RadioPresets.h name applied when the area is first chosen; nullptr - keep the settings
  const char* prefix; // presets whose name starts with it belong here (the guess on update); nullptr - none
  Band bands[2];      // {0, 0}: unused
};
// The bands where these boards' LoRa use is licence-free (docs/radio-area.md has the sources). Where sources
// differ the narrower band is taken: Other remains for anything else.
constexpr Band Cept[2] = {{433.05f, 434.79f}, {863.0f, 870.0f}}; // ERC Recommendation 70-03; the UK: IR 2030
#define MM_CEPT {Cept[0], Cept[1]}
inline constexpr Info list[Count] = {
  {"", N_("Not chosen"), nullptr, nullptr, {{0, 0}, {0, 0}}},
  {"eu", N_("Europe, other country"), "EU/UK (Narrow)", "EU", MM_CEPT},
  {"us", N_("United States"), "USA", "USA", {{902.0f, 928.0f}, {0, 0}}}, // FCC part 15
  {"ca", N_("Canada"), "Canada", "Canada", {{902.0f, 928.0f}, {0, 0}}}, // ISED RSS-247
  {"other", N_("Other"), nullptr, nullptr, {{150.0f, 960.0f}, {0, 0}}},
  {"au", N_("Australia"), "Australia", "Australia", {{915.0f, 928.0f}, {0, 0}}},                // ACMA LIPD class licence
  {"nz", N_("New Zealand"), "New Zealand (Narrow)", "New Zealand", {{915.0f, 928.0f}, {0, 0}}}, // RSM SRD GURL
  {"br", N_("Brazil"), "Brazil", "Brazil", {{902.0f, 907.5f}, {915.0f, 928.0f}}},               // Anatel, restricted radiation
  {"cr", N_("Costa Rica"), "Costa Rica", "Costa Rica", {{902.0f, 928.0f}, {0, 0}}},              // SUTEL (902-940 reported)
  {"th", N_("Thailand"), "Thailand", "Thailand", {{920.0f, 925.0f}, {0, 0}}},                    // NBTC, AS923
  {"vn", N_("Vietnam"), "Vietnam (Narrow)", "Vietnam", {{920.0f, 923.0f}, {0, 0}}},               // AS923-2
  {"nl", N_("Netherlands"), "Netherlands", "Netherlands", MM_CEPT},
  {"cz", N_("Czech Republic"), "Czech Republic (Narrow)", "Czech", MM_CEPT},
  {"hu", N_("Hungary"), "Hungary", "Hungary", MM_CEPT},
  {"pt", N_("Portugal"), "Portugal 868", "Portugal", MM_CEPT},
  {"sk", N_("Slovakia"), "Slovakia", "Slovakia", MM_CEPT},
  {"ch", N_("Switzerland"), "Switzerland", "Switzerland", MM_CEPT},
  {"gb", N_("United Kingdom"), "EU/UK (Narrow)", nullptr, MM_CEPT},
};
#undef MM_CEPT
// The order the lists show them in: by name, the rest of Europe after the European countries, Other last.
inline constexpr uint8_t order[Count - 1] = {Australia, Brazil, Canada, CostaRica, Czechia, Hungary, Netherlands, Portugal, Slovakia, Switzerland, UnitedKingdom, Europe, NewZealand, Thailand, UnitedStates, Vietnam, Other};
inline bool known(uint8_t a) { return a < Count; }
inline int orderOf(uint8_t a) {
  for(int i = 0; i < Count - 1; i++)
    if(order[i] == a) return i;
  return -1;
}
// Whether a channel (MHz, bandwidth kHz) fits the area. Not chosen: every channel may be set (nothing is sent).
inline bool allows(uint8_t a, float mhz, float bwKhz) {
  if(!known(a)) return false;
  if(a == Unset) return true;
  float half = bwKhz / 2000.0f;
  for(const Band& b : list[a].bands)
    if(b.to > 0 && mhz - half >= b.from - 1e-4f && mhz + half <= b.to + 1e-4f) return true;
  return false;
}
inline int fromCode(const char* code) {
  for(int i = 1; i < Count; i++)
    if(!strcmp(list[i].code, code)) return i;
  return -1;
}
// The country a preset (RadioPresets.h, by name) belongs to: the area whose prefix starts its name; Unset - none.
inline uint8_t ownerOf(const char* preset) {
  if(preset && preset[0])
    for(int a = 1; a < Count; a++) {
      const char* p = list[a].prefix;
      if(p && !strncmp(preset, p, strlen(p))) return a;
    }
  return Unset;
}
inline bool european(uint8_t a) { return known(a) && a != Unset && list[a].bands[1].from == Cept[1].from && list[a].bands[1].to == Cept[1].to; }
// Whether the preset lists of an area offer a preset: its own country's, and in Europe also the pan-European ones
// (EU/UK); "Europe, other country" offers every European preset (a border region may use a neighbour's). Not
// chosen and Other offer them all. The bands still apply (Config::allowed).
inline bool offers(uint8_t a, const char* preset) {
  if(a == Unset || a == Other) return true;
  uint8_t owner = ownerOf(preset);
  if(owner == a) return true;
  if(european(a) && owner == Europe) return true;
  return a == Europe && european(owner);
}
// The area of a board updated from a version without the setting: the country of the preset chosen last, when the
// channel fits it; otherwise Europe for a channel in its bands, else Other (a Custom channel elsewhere). No board
// stops sending on update.
inline uint8_t guess(float mhz, float bwKhz, const char* preset) {
  if(preset && preset[0])
    for(int a = 1; a < Count; a++) {
      const char* p = list[a].prefix;
      if(p && !strncmp(preset, p, strlen(p)) && allows(a, mhz, bwKhz)) return a;
    }
  return allows(Europe, mhz, bwKhz) ? Europe : Other;
}
// "902-928 MHz" or "433.05-434.79, 863-870 MHz" for messages; without the unit for narrow columns.
inline String bandsText(uint8_t a, bool unit = true) {
  if(!known(a) || a == Unset) return "";
  String s;
  for(const Band& b : list[a].bands) {
    if(b.to <= 0) continue;
    if(s.length()) s += ", ";
    auto num = [](float v) { return fabsf(v - roundf(v)) < 1e-3f ? String(int(roundf(v))) : String(v, fabsf(v * 10 - roundf(v * 10)) < 1e-3f ? 1 : 2); };
    s += num(b.from) + "-" + num(b.to);
  }
  return unit ? s + " MHz" : s;
}
}
