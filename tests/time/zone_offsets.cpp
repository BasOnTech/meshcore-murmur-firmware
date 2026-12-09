// Prints the UTC offset (minutes) core/TimeZone.h gives for each "ZONE_NUMBER UNIX_TIME" line of stdin:
// tests/time/zone_check.py compares them with the IANA zone data.
#include "core/TimeZone.h"
#include <cstdio>
int main() {
  int z;
  long long t;
  while(scanf("%d %lld", &z, &t) == 2) printf("%d\n", zones::offsetAt(z, 0, time_t(t)));
  return 0;
}
