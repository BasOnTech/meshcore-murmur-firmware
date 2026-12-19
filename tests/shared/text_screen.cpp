// The screens' side of tests/shared/text_check.py: reads "length METRES IMPERIAL" and "hour H M S HOUR12" lines
// (S -1: no seconds) and writes the text src/ui/Units.h and src/ui/TimeText.h make of each, one line each.
#include "ui/Units.h"
#include "ui/TimeText.h"
#include <cstdio>
#include <cstring>

Config config;
const char* trKey(const char* en, uint32_t) { return en; } // English

int main() {
  char kind[16];
  while(scanf("%15s", kind) == 1) {
    if(!strcmp(kind, "length")) {
      float m;
      int imperial;
      if(scanf("%f %d", &m, &imperial) != 2) return 2;
      printf("%s\n", units::length(m, imperial).c_str());
    } else if(!strcmp(kind, "hour")) {
      int h, mi, s, hour12;
      if(scanf("%d %d %d %d", &h, &mi, &s, &hour12) != 4) return 2;
      printf("%s\n", timetext::time(h, mi, s, hour12).c_str());
    } else {
      return 2;
    }
  }
  return 0;
}
