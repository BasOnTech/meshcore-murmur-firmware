#pragma once
// The position this node sends to others (adverts, quick send, wardrive pings, a server's advert and telemetry),
// at the precision the owner chose (config.posPrecision, docs/privacy.md). The screen, the web page, USB and
// the phone over the companion link keep the exact fix: they are the owner's own.
//
// A coarse position is the centre of a fixed grid cell, never the fix plus random noise: noise averages out over
// many adverts, a cell gives the same answer every time. Cells are square in metres (the longitude step widens
// with the latitude of the cell's own centre row, so every point of a row uses the same step).
#include <Arduino.h>
#include <math.h>
#include "core/Config.h"

namespace position {
enum Precision : uint8_t { Exact,
                           Metres100,
                           Km1,
                           Km5,
                           PrecisionCount };
// The settings JSON names of the precisions (USB "set", the web page, backups).
inline const char* const Codes[PrecisionCount] = {"exact", "100m", "1km", "5km"};
inline float cellMetres(uint8_t p) { return p == Metres100 ? 100 : p == Km1 ? 1000
                                                               : p == Km5   ? 5000
                                                                            : 0; }
// Decimals that do not pretend to more than the cell: about 1 m, 11 m, 110 m, 1.1 km.
inline unsigned decimals(uint8_t p) { return p == Metres100 ? 4 : p == Km1 ? 3
                                                              : p == Km5   ? 2
                                                                           : 5; }
inline void coarsen(double& lat, double& lon, uint8_t p) {
  float m = cellMetres(p);
  if(m <= 0) return;
  constexpr double MetresPerDegree = 111320.0;
  double stepLat = m / MetresPerDegree;
  double latC = (floor(lat / stepLat) + .5) * stepLat;
  latC = fmin(fmax(latC, -90.0), 90.0);
  double stepLon = m / (MetresPerDegree * fmax(cos(latC * M_PI / 180), .01));
  double lonC = (floor((lon + 180) / stepLon) + .5) * stepLon - 180;
  lat = latC;
  lon = fmin(fmax(lonC, -180.0), 180.0);
}
// The position to send at the owner's precision (degrees in place).
inline void shared(double& lat, double& lon) { coarsen(lat, lon, config.posPrecision); }
// "52.373,4.893": the text form in messages, with the precision's decimals.
inline String text(double lat, double lon) {
  shared(lat, lon);
  unsigned d = decimals(config.posPrecision);
  return String(lat, d) + "," + String(lon, d);
}
} // namespace position
