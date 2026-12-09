// The radio areas and the presets each offers, as JSON for the site installer (tools/site/pages.py -> radio.json):
// the same tables and rules as the firmware (src/mesh/RadioArea.h, src/mesh/RadioPresets.h), in the lists' order.
#include "mesh/RadioPresets.h"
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
  printf("[");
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
  printf("\n]\n");
  return 0;
}
