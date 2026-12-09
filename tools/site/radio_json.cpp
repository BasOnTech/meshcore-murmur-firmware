// The radio areas with the presets each offers, and the time zones, as JSON for the site installer
// (tools/site/pages.py -> radio.json): the same tables and rules as the firmware (src/mesh/RadioArea.h,
// src/mesh/RadioPresets.h, src/core/TimeZone.h), in the lists' order.
#include "mesh/RadioPresets.h"
#include "core/TimeZone.h"
#include <cstdio>
Config config;
bool Config::valid() const { return frequency >= FreqMin && frequency <= FreqMax; }
bool Config::allowed() const { return radioarea::allows(area, frequency, bandwidth); }
static void str(const char* s) {
  putchar('"');
  for(; *s; s++) {
    if(*s == '"' || *s == '\\') putchar('\\');
    putchar(*s);
  }
  putchar('"');
}
int main() {
  printf("{\"areas\":[");
  for(int k = 0; k < radioarea::Count - 1; k++) {
    uint8_t a = radioarea::order[k];
    const auto& info = radioarea::list[a];
    printf("%s\n{\"code\":", k ? "," : "");
    str(info.code);
    printf(",\"name\":");
    str(info.name);
    printf(",\"bands\":");
    str(radioarea::bandsText(a).c_str());
    printf(",\"preset\":");
    str(info.preset ? info.preset : "");
    printf(",\"zone\":"); // the zone the board takes with this country when the installer gives none
    str(zones::list[zones::ofArea(a)].code);
    printf(",\"presets\":[");
    Config c;
    c.area = a;
    bool first = true;
    if(a != radioarea::Other) // Other keeps the device's settings: nothing to choose
      for(int i = 0; i < radiopresets::Count; i++) {
        if(!radiopresets::usable(c, i)) continue;
        const auto& p = radiopresets::list[i];
        printf("%s{\"name\":", first ? "" : ",");
        str(p.name);
        printf(",\"frequency\":%.3f,\"bandwidth\":%g,\"sf\":%d}", p.frequency, p.bandwidth, p.sf);
        first = false;
      }
    printf("]}");
  }
  printf("\n],\"zones\":[");
  for(int k = 1; k < zones::Count; k++) { // Fixed is not offered: without a zone the country's applies
    const auto& z = zones::list[zones::order[k]];
    printf("%s\n{\"code\":", k > 1 ? "," : "");
    str(z.code);
    printf(",\"name\":");
    str(z.name);
    printf("}");
  }
  printf("\n]}\n");
  return 0;
}
