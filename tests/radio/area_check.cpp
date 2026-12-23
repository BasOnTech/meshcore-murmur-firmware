// Host check of the radio areas (src/mesh/RadioArea.h) against the regional presets (src/mesh/RadioPresets.h):
// tests/radio/area_check.sh. The tables are data typed by hand: an area's preset must exist and fit its bands, the
// North American presets must fit their area, and an updated board must keep sending (the guess).
#include "mesh/RadioPresets.h"
#include "core/TimeZone.h"
#include <cstdio>
#include <string>
Config config;
bool Config::valid() const { return frequency >= FreqMin && frequency <= FreqMax; }
bool Config::allowed() const { return radioarea::allows(area, frequency, bandwidth); }
static int failures = 0;
static void expect(bool ok, const char* what) {
  if(!ok) {
    printf("FAIL %s\n", what);
    failures++;
  }
}
int main() {
  using namespace radioarea;
  for(int a = 1; a < Count; a++) {
    if(!list[a].preset) continue;
    int i = radiopresets::find(list[a].preset);
    expect(i >= 0, list[a].preset);
    if(i >= 0) expect(allows(a, radiopresets::list[i].frequency, radiopresets::list[i].bandwidth), list[a].preset);
    Config c;
    c.area = a;
    expect(radiopresets::applyArea(c, a) && c.allowed(), list[a].code);
  }
  for(int i = 0; i < radiopresets::Count; i++) {
    const auto& p = radiopresets::list[i];
    bool na = !strncmp(p.name, "USA", 3) || !strcmp(p.name, "Canada");
    if(na) expect(allows(UnitedStates, p.frequency, p.bandwidth) && allows(Canada, p.frequency, p.bandwidth), p.name);
    if(strstr(p.name, "EU") || strstr(p.name, "Netherlands") || strstr(p.name, "Czech")) expect(allows(Europe, p.frequency, p.bandwidth), p.name);
    expect(allows(Other, p.frequency, p.bandwidth), p.name); // Other takes every preset
    // A board updated on any preset keeps sending on it, in the preset's country: every preset has one.
    uint8_t g = guess(p.frequency, p.bandwidth, p.name);
    expect(g != Unset && g != Other && allows(g, p.frequency, p.bandwidth), p.name);
  }
  // The lists show every area once (radioarea::order), and stored numbers never move.
  int seen[Count] = {};
  for(uint8_t a : order) seen[a]++;
  for(int a = 1; a < Count; a++) expect(seen[a] == 1, list[a].code);
  expect(Europe == 1 && UnitedStates == 2 && Canada == 3 && Other == 4 && Australia == 5 && UnitedKingdom == 17, "stored numbers");
  expect(guess(869.618f, 62.5f, "Netherlands (Limburg)") == Netherlands, "guess Netherlands (Limburg)");
  expect(guess(923.125f, 62.5f, "Australia: QLD") == Australia, "guess Australia: QLD");
  expect(guess(927.875f, 62.5f, "USA - Southern California") == UnitedStates, "guess USA SoCal");
  expect(!allows(Brazil, 910.0f, 62.5f) && allows(Brazil, 905.0f, 125), "Brazil's gap 907.5-915");
  // The preset lists: an area offers its own country's presets (and in Europe the EU ones); its first preset is
  // among them, and Other offers every preset.
  auto offered = [](uint8_t a) {
    std::string names;
    Config c;
    c.area = a;
    for(int i = 0; i < radiopresets::Count; i++)
      if(radiopresets::usable(c, i)) names += std::string(names.empty() ? "" : "|") + radiopresets::list[i].name;
    return names;
  };
  expect(offered(UnitedStates) == "USA|USA - Southern California", "United States offers USA, USA - Southern California");
  expect(offered(Canada) == "Canada", "Canada offers Canada");
  expect(offered(Australia) == "Australia|Australia (Narrow)|Australia (Mid)|Australia: SA, WA|Australia: QLD", "Australia's five");
  expect(offered(Netherlands) == "EU/UK (Narrow)|EU/UK (Deprecated)|EU 433MHz (Long Range)|EU 433MHz (Narrow)|Netherlands|Netherlands (Limburg)", "Netherlands: its own and the EU ones");
  expect(offered(UnitedKingdom) == "EU/UK (Narrow)|EU/UK (Deprecated)|EU 433MHz (Long Range)|EU 433MHz (Narrow)", "United Kingdom: the EU ones");
  {
    Config c;
    int n = 0, all = 0;
    for(int i = 0; i < radiopresets::Count; i++) {
      c.area = Europe;
      n += radiopresets::usable(c, i);
      c.area = Other;
      all += radiopresets::usable(c, i);
    }
    expect(n == 12, "Europe, other country: the 12 European presets");
    expect(all == radiopresets::Count, "Other: every preset");
  }
  for(int a = 1; a < Count; a++) {
    if(!list[a].preset) continue;
    Config c;
    c.area = a;
    expect(radiopresets::usable(c, radiopresets::find(list[a].preset)), list[a].code); // its first preset is offered
  }
  // A change of area: the new area's preset when the one in use is not offered there or leaves its bands.
  auto moved = [](uint8_t from, const char* preset, uint8_t to) {
    Config c;
    c.area = from;
    if(preset[0]) radiopresets::apply(c, radiopresets::find(preset));
    else {
      c.preset[0] = 0;
      c.frequency = 868.8f; // Custom, in Europe's bands
    }
    c.area = to;
    radiopresets::areaChanged(c, from);
    int m = radiopresets::match(c);
    return std::string(m < 0 ? "Custom" : radiopresets::list[m].name);
  };
  expect(moved(UnitedStates, "USA", Canada) == "Canada", "United States -> Canada: Canada");
  expect(moved(Netherlands, "Netherlands", UnitedKingdom) == "EU/UK (Narrow)", "Netherlands -> United Kingdom: EU/UK (Narrow)");
  expect(moved(Netherlands, "Netherlands", UnitedStates) == "USA", "Netherlands -> United States: USA");
  expect(moved(Europe, "Netherlands", Netherlands) == "Netherlands", "Europe -> Netherlands keeps Netherlands");
  expect(moved(Netherlands, "EU/UK (Narrow)", UnitedKingdom) == "EU/UK (Narrow)", "an offered preset stays");
  expect(moved(Netherlands, "", UnitedKingdom) == "Custom", "Custom in the bands stays");
  expect(moved(Netherlands, "", Canada) == "Canada", "Custom outside the bands: the area's preset");
  expect(moved(Netherlands, "Netherlands", Other) == "Netherlands", "Other keeps every preset");
  expect(moved(Unset, "Netherlands", Hungary) == "Hungary", "the first area chosen: its preset");
  {
    Config c; // the Netherlands preset's region goes with it; one typed by the owner stays
    c.area = Netherlands;
    radiopresets::apply(c, radiopresets::find("Netherlands"));
    c.area = UnitedKingdom;
    radiopresets::areaChanged(c, Netherlands);
    expect(!c.region[0], "Netherlands -> United Kingdom drops region nl");
    radiopresets::apply(c, radiopresets::find("Netherlands"));
    strcpy(c.region, "ams");
    c.area = Canada;
    radiopresets::areaChanged(c, UnitedKingdom);
    expect(!strcmp(c.region, "ams"), "a typed region stays");
  }
  {
    Config c; // a new install: Netherlands chosen first brings region nl
    c.area = Netherlands;
    radiopresets::areaChanged(c, Unset);
    expect(!strcmp(c.region, "nl"), "a new install in the Netherlands: region nl");
  }
  // Time zones: an updated board in Europe moves from its winter or summer offset to its zone; elsewhere, or with
  // another offset, it keeps the fixed one. A new install takes the zone its country implies, when it has one.
  expect(zones::migrate(Netherlands, 60) == zones::CentralEurope && zones::migrate(Netherlands, 120) == zones::CentralEurope, "NL +60/+120: Central Europe");
  expect(zones::migrate(Europe, 120) == zones::CentralEurope, "Europe +120: Central Europe");
  expect(zones::migrate(UnitedKingdom, 0) == zones::WesternEurope && zones::migrate(Portugal, 60) == zones::WesternEurope, "GB/PT: Western Europe");
  expect(zones::migrate(Netherlands, 180) == zones::Fixed && zones::migrate(UnitedStates, -300) == zones::Fixed && zones::migrate(Unset, 60) == zones::Fixed, "others stay fixed");
  expect(zones::ofArea(Netherlands) == zones::CentralEurope && zones::ofArea(UnitedStates) == zones::Fixed && zones::ofArea(NewZealand) == zones::NewZealand, "zone of an area");
  for(int z = 0; z < zones::Count; z++) expect(zones::orderOf(z) >= 0 && zones::fromCode(zones::list[z].code) == z, zones::list[z].name); // listed once, codes unique
  // The channel's edges count, not only its centre; nothing outside Europe's bands there.
  expect(allows(Europe, 869.618f, 62.5f), "869.618/62.5 in Europe");
  expect(!allows(Europe, 869.99f, 62.5f), "869.99/62.5 crosses 870 MHz");
  expect(!allows(Europe, 915.8f, 250), "915.8 outside Europe");
  expect(!allows(UnitedStates, 869.618f, 62.5f), "869.618 outside the United States");
  expect(!allows(Canada, 433.65f, 250), "433.65 outside Canada");
  expect(allows(Unset, 915.8f, 250), "not chosen: any channel may be set");
  expect(guess(910.525f, 62.5f, "Canada") == Canada, "guess Canada");
  expect(guess(910.525f, 62.5f, "USA") == UnitedStates, "guess USA");
  expect(guess(915.8f, 250, "Australia") == Australia, "guess Australia");
  expect(guess(910.0f, 250, "Australia") == Other, "a channel outside its preset's country: Other");
  expect(guess(915.0f, 125, "") == Other, "guess Custom 915: Other");
  expect(guess(869.618f, 62.5f, "Netherlands") == Netherlands, "guess Netherlands");
  expect(guess(869.618f, 62.5f, "") == Europe, "guess Custom 869: Europe");
  expect(fromCode("us") == UnitedStates && fromCode("") < 0 && fromCode("xx") < 0, "codes");
  if(failures) return 1;
  printf("PASS radio areas: %d areas, %d presets\n", Count - 1, radiopresets::Count);
  return 0;
}
