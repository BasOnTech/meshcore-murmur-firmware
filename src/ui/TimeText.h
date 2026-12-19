#pragma once
// Hours on the screens in the owner's format (Config::hour12, NVS "hour12", settings "time_format"): "21:05" or
// "9:05 PM". Only the text changes: times are kept, sent and logged as before. The web page does the same in
// hourText (web/js/core.js); tests/shared/text_check.py checks both against the same cases.
#include <Arduino.h>
#include "core/Config.h"
#include "i18n/I18n.h"

namespace timetext {
inline int clockHour(int hour, bool hour12 = config.hour12) { return hour12 ? (hour + 11) % 12 + 1 : hour; }
// "AM" or "PM"; empty in the 24-hour format.
inline String half(int hour, bool hour12 = config.hour12) { return !hour12 ? String() : String(hour < 12 ? tr("AM") : tr("PM")); }
// "9:05" without AM or PM, for a place that draws them apart (the big clocks).
inline String digits(int hour, int minute, bool hour12 = config.hour12) {
  char b[24];
  snprintf(b, sizeof b, "%d:%02d", clockHour(hour, hour12), minute);
  return b;
}
// "21:05" or "9:05 PM"; with a second (0-59) "21:05:30" or "9:05:30 PM".
inline String time(int hour, int minute, int second = -1, bool hour12 = config.hour12) {
  String s = digits(hour, minute, hour12);
  if(second >= 0) {
    char b[16];
    snprintf(b, sizeof b, ":%02d", second);
    s += b;
  }
  return hour12 ? s + " " + half(hour, hour12) : s;
}
} // namespace timetext
