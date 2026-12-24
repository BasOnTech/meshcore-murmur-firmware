#include "apps/Radar.h"
#include <cstdio>
#include <cstdlib>
static uint32_t now = 100000;
uint32_t millis() { return now; }
static Radar model;
Radar& radar = model;
static void must(bool ok, const char* what) {
  if(ok) return;
  printf("FAIL radar order: %s\n", what);
  exit(1);
}
static void hear(uint64_t id, int rssi) {
  RadarTarget* t = radar.upsert(RadarTarget::Ble, id);
  t->rssi = rssi;
  t->seen = now;
}
static void step() { // as Radar::tick does every 500 ms
  now += 500;
  radar.prune(now);
  radar.sort();
}
static int row(uint64_t id) {
  for(unsigned i = 0; i < radar.count; i++)
    if(radar.targets[i].id == id) return i;
  return -1;
}
int main() {
  const int noise[] = {0, 5, -4, 3, -6, 6, -2, -5, 4, 1};
  auto air = [&](int i, bool third) {
    hear(1, -60 + noise[i % 10]);
    hear(2, -61 + noise[(i * 3 + 4) % 10]);
    if(third) hear(3, -75 + noise[(i * 7 + 2) % 10]);
  };
  int raw = 0, moved = 0, top = -1;
  for(int i = 0; i < 200; i++) {
    air(i, true);
    raw += i && (radar.targets[row(1)].rssi > radar.targets[row(2)].rssi) != (noise[(i - 1) % 10] - noise[((i - 1) * 3 + 4) % 10] + 1 > 0);
    step();
    if(i >= 20) moved += top != row(1);
    top = row(1);
  }
  must(raw > 40, "the readings themselves keep swapping");
  must(moved <= 2, "noise alone does not swap rows");
  must(row(3) == 2, "a clearly weaker device is last");
  // A device that really comes closer still gets to the top, within a few seconds.
  for(int i = 0; i < 10; i++) {
    air(i, false);
    hear(3, -40);
    step();
  }
  must(row(3) == 0, "a device coming closer moves up");
  // Held: nothing moves or leaves, a new device goes to the end; each press starts the 5 s again.
  int one = row(1), two = row(2);
  for(int press = 0; press < 6; press++) {
    radar.hold();
    for(int i = 0; i < 9; i++) {
      hear(1, -90);
      hear(2, -50);
      hear(4, -30);
      step();
      must(row(1) == one && row(2) == two && row(3) == 0 && row(4) == 3, "a held list keeps its rows");
    }
  }
  must(Radar::lost(radar.targets[row(3)], now), "the silent device is marked lost");
  now += 5000;
  step();
  must(!radar.held() && row(3) < 0 && row(4) == 0 && row(2) == 1 && row(1) == 2, "after 5 s the list is sorted and pruned again");
  puts("PASS radar: list order steady under noise, held while picking");
}
