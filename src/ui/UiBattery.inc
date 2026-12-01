// Battery (included by Ui.cpp): the charge over the last 24 or 48 hours and, below it, the functions that used
// the most since the last charge. The line is measured (the voltage); the list is estimated (time on × a typical
// current, apps/BatteryLog.cpp).
uint8_t batteryHours = 24; // Left/Right: 24 or 48 hours
String spanText(uint32_t s) {
  if(s < 3600) return String(s / 60) + t("m");
  return String(s / 3600) + t("h ") + String(s / 60 % 60) + t("m");
}
uint16_t useColor(battlog::Use u) {
  switch(u) {
  case battlog::Cpu:
  case battlog::CpuFast: return accent;
  case battlog::Screen: return info;
  case battlog::Gps: return warn;
  case battlog::Ble:
  case battlog::BleLink: return secondary;
  case battlog::Wifi: return alert;
  case battlog::LoraRx:
  case battlog::LoraTx: return ok;
  default: return graphicMuted;
  }
}
// The functions with a charge, largest first.
unsigned batteryUses(battlog::Use* out) {
  unsigned n = 0;
  for(unsigned u = 0; u < battlog::UseCount; u++)
    if(battlog::useMah(battlog::Use(u)) >= 0.05f) out[n++] = battlog::Use(u);
  std::sort(out, out + n, [](battlog::Use a, battlog::Use b) { return battlog::useMah(a) > battlog::useMah(b); });
  return n;
}
void drawBattery() {
  auto& d = g();
  uint16_t mv = hardware.batteryMv;
  bool external = hardware.usbPower >= 0 ? hardware.usbPower > 0 : mv > 4250;
  // The charge now and the drain rate.
  text(10, 38, mv ? String(batteryPercent(mv)) + "%" : String("--"), textPrimary, bold);
  float drain = battlog::drainPerHour();
  String rate = external      ? t("Charging")
                : isnan(drain) ? t("Drain: after an hour on battery")
                : drain <= 0.05f ? t("Drain: none measured")
                                 : t("Drain ") + String(drain, 1) + t(" %/h · about ") + String(max(1, int(batteryPercent(mv) / drain))) + t(" h left");
  text(48, 38, fit(rate, 200), textMuted);
  textRight(310, 38, String(mv / 1000.f, 2) + "V", textSubtle, small);
  // The chart: 0-100 % against the hours back, gaps where the board was off, USB power as a band under it.
  const int cx = 30, cw = 278, top = 46, h = 70, base = top + h;
  panel(8, top - 4, 304, h + 24, surfaceCard, radiusCard);
  for(int pc : {0, 50, 100}) {
    int y = base - h * pc / 100;
    d.drawFastHLine(cx, y, cw, gridLine);
    textRight(cx - 3, y + 3, String(pc), textSubtle, small);
  }
  unsigned span = batteryHours * 3600 / battlog::PeriodS, n = battlog::count(), from = n > span ? n - span : 0;
  int px = -1, py = 0;
  for(unsigned i = from; i < n; i++) {
    battlog::Sample s = battlog::sample(i);
    int x = cx + int((span - (n - i)) * (cw - 1) / (span - 1));
    if(s.flags & battlog::FUsb) d.drawFastVLine(x, base + 2, 3, ok);
    else if(s.flags & battlog::FScreen) d.drawFastVLine(x, base + 2, 3, info);
    if(!s.mv) {
      px = -1;
      continue;
    }
    int y = base - h * int(batteryPercent(s.mv)) / 100;
    if(px >= 0) d.drawLine(px, py, x, y, accent);
    else d.drawPixel(x, y, accent);
    px = x, py = y;
  }
  if(!n) textCenter(cx + cw / 2, top + h / 2, t("Collecting: a point every 5 minutes"), textMuted, small);
  String ago = "-" + String(batteryHours) + t("h");
  text(cx, base + 15, ago, textSubtle, small);
  textCenter(cx + cw / 2, base + 15, "-" + String(batteryHours / 2) + t("h"), textSubtle, small);
  textRight(cx + cw, base + 15, t("now"), textSubtle, small);
  // The list: estimated use since the last charge, largest first.
  battlog::Use uses[battlog::UseCount];
  unsigned m = batteryUses(uses);
  float total = 0;
  for(unsigned i = 0; i < m; i++) total += battlog::useMah(uses[i]);
  const int ly = top + h + 32;
  text(10, ly, t("Use since last charge · estimated"), textMuted, small);
  textRight(310, ly, spanText(battlog::sinceSeconds()), textSubtle, small);
  const int rows = 4, rowH = 16;
  if(!m) textCenter(160, ly + 30, external ? t("On USB power: nothing used") : t("Nothing counted yet"), textMuted, small);
  int first = m > unsigned(rows) ? min(selected, int(m) - rows) : 0;
  for(int r = 0; r < rows && first + r < int(m); r++) {
    battlog::Use u = uses[first + r];
    int y = ly + 6 + r * rowH;
    float share = total > 0 ? battlog::useMah(u) / total : 0;
    d.fillCircle(14, y + 7, 3, useColor(u));
    text(22, y + 11, fit(trText(battlog::useName(u)), 124), textPrimary);
    d.fillRoundRect(150, y + 4, 64, 6, radiusBar, surfaceWell);
    d.fillRoundRect(150, y + 4, max(2, int(64 * share)), 6, radiusBar, useColor(u));
    textRight(240, y + 11, String(int(share * 100 + 0.5f)) + "%", textPrimary, small);
    textRight(306, y + 11, spanText(battlog::useSeconds(u)), textSubtle, small);
  }
  if(m > unsigned(rows)) scrollbar(first, rows, m, ly + 6, rows * rowH);
  footer({{"<>", batteryHours == 24 ? t("48 hours") : t("24 hours")}, {"^v", t("Scroll")}, {"BACK", t("Back")}});
}
bool batteryKey(int key) {
  if(key == KeyLeft || key == KeyRight) {
    batteryHours = batteryHours == 24 ? 48 : 24;
    return true;
  }
  if(key == KeyUp || key == KeyDown) {
    battlog::Use uses[battlog::UseCount];
    int m = batteryUses(uses), most = max(0, m - 4);
    selected = constrain(selected + (key == KeyUp ? -1 : 1), 0, most);
    return true;
  }
  return false;
}
