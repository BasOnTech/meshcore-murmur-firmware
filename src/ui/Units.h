#pragma once
// Distances on the screens in the owner's units (Config::imperial, NVS "imperial", settings "units"): metres and
// kilometres, or feet and miles. Values are kept and sent in metres; only the text changes. The web page does the
// same in lengthText (web/js/core.js); tests/shared/text_check.py checks both against the same cases.
#include <Arduino.h>
#include "core/Config.h"
#include "i18n/I18n.h"

namespace units {
constexpr float FeetPerMetre = 3.28084f, MetresPerMile = 1609.344f;
// "120 m", "2.4 km", "35 km"; "390 ft", "1.5 mi", "22 mi". Short distances to 10 m or 10 ft.
inline String length(float m, bool imperial = config.imperial) {
  if(imperial) {
    float ft = m * FeetPerMetre;
    if(ft < 1000) return String(int(ft / 10) * 10) + tr(" ft");
    float mi = m / MetresPerMile;
    return String(mi, mi < 10 ? 1 : 0) + tr(" mi");
  }
  if(m < 1000) return String(int(m / 10) * 10) + tr(" m");
  return String(m / 1000, m < 10000 ? 1 : 0) + tr(" km");
}
// A map scale bar: the longest round length (metres, and its text) that fits in `maxPx` at `metresPerPx`.
inline float scaleBar(double metresPerPx, int maxPx, String& label, bool imperial = config.imperial) {
  if(imperial) {
    static const float feet[] = {20, 50, 100, 200, 500, 1000, 2000};
    static const float miles[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000};
    float best = feet[0] / FeetPerMetre;
    label = String(int(feet[0])) + tr(" ft");
    for(float f : feet)
      if(f / FeetPerMetre / metresPerPx <= maxPx) {
        best = f / FeetPerMetre;
        label = String(int(f)) + tr(" ft");
      }
    for(float mi : miles)
      if(mi * MetresPerMile / metresPerPx <= maxPx) {
        best = mi * MetresPerMile;
        label = String(int(mi)) + tr(" mi");
      }
    return best;
  }
  static const int nice[] = {5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000};
  int dist = nice[0];
  for(int v : nice)
    if(v / metresPerPx <= maxPx) dist = v;
  label = dist >= 1000 ? String(dist / 1000) + tr(" km") : String(dist) + tr(" m");
  return dist;
}
// The grid of a position precision (mesh/Position.h): "100 m", "1 km", "5 km" or about the same in feet and miles.
inline String precision(uint8_t p, bool imperial = config.imperial) {
  static const char* const metric[] = {"", "100 m", "1 km", "5 km"};
  static const char* const usual[] = {"", "330 ft", "0.6 mi", "3 mi"};
  return p < 4 ? String((imperial ? usual : metric)[p]) : String();
}
} // namespace units
