// The radio area and flood region a board starts with (Config::load in core/Config.cpp), from what NVS holds:
// tests/core/config_check.sh. One case per run (the Preferences shim keeps one store): `config_check CASE`.
#include "core/Config.cpp"
#include <cstdio>
HardwareSerialShim Serial;
void appsAddGames(char*, size_t) {}
void appsCounterToGames(char*, size_t) {}
bool appsOldDefault(const char*) { return false; }
int langFromCode(const String&) { return 0; }
bool langAvailable(uint8_t) { return true; }
String installLanguage() { return String(); }
namespace regions {
void keyOf(const String&, uint8_t* k) { memset(k, 0xAB, 16); }
}
int main(int argc, char** argv) {
  std::string c = argc > 1 ? argv[1] : "";
  Preferences p;
  p.begin("meshmesh");
  if(c != "new") p.putUInt("boot", 7); // settings of earlier firmware without an area (Elecrow's factory image)
  if(c == "eu") {
    p.putFloat("freq", 869.525f);
    p.putFloat("bw", 250);
    p.putUChar("sf", 11);
    p.putString("preset", "EU/UK (Deprecated)");
  }
  if(c == "typed") p.putString("region", "ams");
  config.load();
  bool ok = false;
  if(c == "new") ok = config.area == radioarea::Unset && !config.region[0]; // asks; the installer or owner chooses
  if(c == "elecrow") ok = config.area == radioarea::Netherlands && !strcmp(config.region, "nl") && p.getString("region") == "nl" && config.regionKey[0] == 0xAB;
  if(c == "eu") ok = config.area == radioarea::Europe && !config.region[0];       // its preset brings no region
  if(c == "typed") ok = config.area == radioarea::Netherlands && !strcmp(config.region, "ams"); // a region set stays
  if(!ok) printf("FAIL config %s: area %d region '%s'\n", c.c_str(), config.area, config.region);
  return !ok;
}
