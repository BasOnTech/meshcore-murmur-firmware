#pragma once
// Time zones with daylight saving time: the clock keeps UTC, the screens show local time by the zone (Config::zone,
// NVS "tz"; Config::offsetAt). Fixed: the UTC offset typed by the owner (Config::utcOffset, NVS "utc_offset"), as
// before zones. The rules are those in force since 2007 (US, Canada), 1996 (EU) and 2008 (Australia, New Zealand);
// zones without DST keep their offset all year. Codes are IANA names: the web page and the site use them with the
// browser's own time zone data. Numbers are stored: append only, never reorder.
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "mesh/RadioArea.h" // and i18n/I18n.h: N_()

namespace zones {
enum Rule : uint8_t { NoDst,
                      EuRule, // last Sunday of March 01:00 UTC - last Sunday of October 01:00 UTC
                      UsRule, // second Sunday of March 02:00 local - first Sunday of November 02:00 local
                      AuRule, // first Sunday of October 02:00 standard - first Sunday of April 03:00 local
                      NzRule }; // last Sunday of September 02:00 standard - first Sunday of April 03:00 local
enum Id : uint8_t { Fixed = 0,
                    WesternEurope = 1,
                    CentralEurope = 2,
                    EasternEurope = 3,
                    Azores = 4,
                    Newfoundland = 5,
                    Atlantic = 6,
                    Eastern = 7,
                    Central = 8,
                    Saskatchewan = 9,
                    Mountain = 10,
                    Arizona = 11,
                    Pacific = 12,
                    Alaska = 13,
                    Hawaii = 14,
                    CostaRica = 15,
                    Brasilia = 16,
                    Amazon = 17,
                    Indochina = 18,
                    WesternAustralia = 19,
                    NorthernTerritory = 20,
                    SouthAustralia = 21,
                    Queensland = 22,
                    EasternAustralia = 23,
                    NewZealand = 24,
                    Count };
struct Zone {
  const char* code; // IANA name of a place in it
  const char* name;
  int16_t offset; // standard time, minutes east of UTC
  Rule rule;
};
constexpr Zone list[Count] = {
    {"", N_("Fixed UTC offset"), 0, NoDst},
    {"Europe/London", N_("Western Europe"), 0, EuRule},
    {"Europe/Amsterdam", N_("Central Europe"), 60, EuRule},
    {"Europe/Helsinki", N_("Eastern Europe"), 120, EuRule},
    {"Atlantic/Azores", N_("Azores"), -60, EuRule},
    {"America/St_Johns", N_("Newfoundland"), -210, UsRule},
    {"America/Halifax", N_("Atlantic (Halifax)"), -240, UsRule},
    {"America/New_York", N_("Eastern (New York)"), -300, UsRule},
    {"America/Chicago", N_("Central (Chicago)"), -360, UsRule},
    {"America/Regina", N_("Saskatchewan"), -360, NoDst},
    {"America/Denver", N_("Mountain (Denver)"), -420, UsRule},
    {"America/Phoenix", N_("Arizona"), -420, NoDst},
    {"America/Los_Angeles", N_("Pacific (Los Angeles)"), -480, UsRule},
    {"America/Anchorage", N_("Alaska"), -540, UsRule},
    {"Pacific/Honolulu", N_("Hawaii"), -600, NoDst},
    {"America/Costa_Rica", N_("Costa Rica"), -360, NoDst},
    {"America/Sao_Paulo", N_("Brasilia (Sao Paulo)"), -180, NoDst},
    {"America/Manaus", N_("Amazon (Manaus)"), -240, NoDst},
    {"Asia/Bangkok", N_("Bangkok, Hanoi"), 420, NoDst},
    {"Australia/Perth", N_("Western Australia"), 480, NoDst},
    {"Australia/Darwin", N_("Northern Territory"), 570, NoDst},
    {"Australia/Adelaide", N_("South Australia"), 570, AuRule},
    {"Australia/Brisbane", N_("Queensland"), 600, NoDst},
    {"Australia/Sydney", N_("Eastern Australia"), 600, AuRule},
    {"Pacific/Auckland", N_("New Zealand"), 720, NzRule},
};
// The lists' order: Fixed, then west to east.
constexpr uint8_t order[Count] = {Fixed, Hawaii, Alaska, Pacific, Mountain, Arizona, Central, Saskatchewan, CostaRica,
                                  Eastern, Atlantic, Amazon, Newfoundland, Brasilia, Azores, WesternEurope, CentralEurope,
                                  EasternEurope, Indochina, WesternAustralia, NorthernTerritory, SouthAustralia, Queensland,
                                  EasternAustralia, NewZealand};
inline bool known(uint8_t z) { return z < Count; }
inline int orderOf(uint8_t z) {
  for(int i = 0; i < Count; i++)
    if(order[i] == z) return i;
  return -1;
}
// "" is Fixed; -1: not a zone of the list.
inline int fromCode(const char* code) {
  for(int z = 0; z < Count; z++)
    if(!strcmp(list[z].code, code)) return z;
  return -1;
}
// Days since 1970-01-01 of a date (Howard Hinnant's days_from_civil).
inline long days(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = unsigned(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097L + long(doe) - 719468L;
}
// The day of the n-th Sunday of a month (n = 1..4), or its last (n = 0).
inline long sunday(int y, unsigned m, int n) {
  if(n == 0) {
    long last = days(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - 1;
    return last - ((last + 4) % 7); // 1970-01-01 was a Thursday: (day + 4) % 7 is 0 on a Sunday
  }
  long first = days(y, m, 1);
  return first + (7 - (first + 4) % 7) % 7 + 7 * (n - 1);
}
inline bool summer(const Zone& z, time_t at) {
  if(z.rule == NoDst) return false;
  long long t = at;
  int y = 1970 + int(t / 31556952LL); // the year of `at`, corrected below
  while(t < days(y, 1, 1) * 86400LL) y--;
  while(t >= days(y + 1, 1, 1) * 86400LL) y++;
  const long long std = z.offset * 60LL; // local standard time = UTC + std
  long long from, to;
  switch(z.rule) {
  case EuRule:
    from = sunday(y, 3, 0) * 86400LL + 3600;
    to = sunday(y, 10, 0) * 86400LL + 3600;
    return t >= from && t < to;
  case UsRule:
    from = sunday(y, 3, 2) * 86400LL + 7200 - std;
    to = sunday(y, 11, 1) * 86400LL + 3600 - std; // 02:00 summer time is 01:00 standard
    return t >= from && t < to;
  case AuRule:
    from = sunday(y, 10, 1) * 86400LL + 7200 - std;
    to = sunday(y, 4, 1) * 86400LL + 7200 - std;
    return t >= from || t < to; // southern summer spans the new year
  case NzRule:
    from = sunday(y, 9, 0) * 86400LL + 7200 - std;
    to = sunday(y, 4, 1) * 86400LL + 7200 - std;
    return t >= from || t < to;
  default: return false;
  }
}
// Minutes east of UTC at a moment; `fixed` for the Fixed zone.
inline int offsetAt(uint8_t zone, int fixed, time_t at) {
  if(!known(zone) || zone == Fixed) return fixed;
  const Zone& z = list[zone];
  return z.offset + (summer(z, at) ? 60 : 0);
}
// The zone a radio area implies when it has a single one (a new install, the first area chosen); Fixed: several.
inline uint8_t ofArea(uint8_t area) {
  switch(area) {
  case radioarea::UnitedKingdom:
  case radioarea::Portugal: return WesternEurope;
  case radioarea::Netherlands:
  case radioarea::Czechia:
  case radioarea::Hungary:
  case radioarea::Slovakia:
  case radioarea::Switzerland:
  case radioarea::Europe: return CentralEurope;
  case radioarea::CostaRica: return CostaRica;
  case radioarea::Thailand:
  case radioarea::Vietnam: return Indochina;
  case radioarea::NewZealand: return NewZealand;
  case radioarea::Brazil: return Brasilia;
  default: return Fixed;
  }
}
// A board updated from a version with only the UTC offset: in Europe, the offsets of Central European winter and
// summer time (+60, +120) become Central Europe, those of Western Europe (0, +60) in the United Kingdom and Portugal
// Western Europe. Anything else stays Fixed with its offset.
inline uint8_t migrate(uint8_t area, int offset) {
  if(area == radioarea::UnitedKingdom || area == radioarea::Portugal) return offset == 0 || offset == 60 ? WesternEurope : Fixed;
  if(radioarea::european(area)) return offset == 60 || offset == 120 ? CentralEurope : Fixed;
  return Fixed;
}
} // namespace zones
