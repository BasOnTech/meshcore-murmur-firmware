// Spectrum analyser (included by Ui.cpp): the latest sweep with peak hold, a cursor, the mesh channel and a waterfall.
// apps/Spectrum.cpp sweeps while this page is shown; the mesh receives nothing meanwhile.
int specCursor = spectrum::Cols / 2;
constexpr int SpecX = 32, SpecTop = 40, SpecH = 96, SpecBase = SpecTop + SpecH, SpecFall = 152, SpecFallRows = 66;
constexpr int SpecMin = -130, SpecMax = -30; // the plot's dBm range
int specY(int dbm) { return SpecBase - (constrain(dbm, SpecMin, SpecMax) - SpecMin) * SpecH / (SpecMax - SpecMin); }
float specFreq(int col) { return spectrum::startMHz() + (spectrum::stopMHz() - spectrum::startMHz()) * col / (spectrum::Cols - 1); }
int specCol(float mhz) { return int(lroundf((mhz - spectrum::startMHz()) / (spectrum::stopMHz() - spectrum::startMHz()) * (spectrum::Cols - 1))); }
String specMHz(float f) { return String(f, spectrum::preset() == spectrum::Full ? 0 : 3); }
// Waterfall colours: the page for the floor, then the accent, warn and bad roles as a signal rises.
uint16_t specHeat(int dbm) {
  float x = constrain((dbm + 112) / 52.0f, 0.0f, 1.0f); // the usual floor stays the page colour
  if(x < .4f) return mix(theme->surfacePage, theme->accent, x / .4f);
  if(x < .75f) return mix(theme->accent, theme->warn, (x - .4f) / .35f);
  return mix(theme->warn, theme->bad, (x - .75f) / .25f);
}
void drawSpectrum() {
  auto& d = g();
  using spectrum::Cols;
  // The grid: every 20 dB.
  for(int db = -120; db <= -40; db += 20) {
    d.drawFastHLine(SpecX, specY(db), Cols, gridLine);
    textRight(SpecX - 3, specY(db) + 3, String(db), textSubtle, small);
  }
  // The mesh channel: its bandwidth shaded, its centre a line.
  int mc = specCol(config.frequency);
  if(mc >= 0 && mc < Cols) {
    int half = max(0, specCol(config.frequency + config.bandwidth / 2000.0f) - mc);
    if(half) d.fillRect(SpecX + mc - half, SpecTop, 2 * half + 1, SpecH, okDeep);
    for(int y = SpecTop; y < SpecBase; y += 4) d.drawFastVLine(SpecX + mc, y, 2, ok);
  }
  // Peak hold as dots, the latest sweep as a line.
  int py = -1;
  for(int c = 0; c < Cols; c++) {
    int p = spectrum::peak(c), v = spectrum::level(c);
    if(p > -128) d.drawPixel(SpecX + c, specY(p), warn);
    if(v <= -128) {
      py = -1;
      continue;
    }
    int y = specY(v);
    if(py >= 0) d.drawLine(SpecX + c - 1, py, SpecX + c, y, accent);
    else d.drawPixel(SpecX + c, y, accent);
    py = y;
  }
  d.drawFastVLine(SpecX + specCursor, SpecTop, SpecH, textMuted);
  // The cursor's reading and the state.
  int v = spectrum::level(specCursor), p = spectrum::peak(specCursor);
  String at = specMHz(specFreq(specCursor)) + " MHz";
  if(v > -128) at += "  " + String(v) + " dBm";
  if(p > -128) at += t("  peak ") + String(p);
  text(8, 33, at, textPrimary);
  bool on = spectrum::sweeping();
  textRight(312, 33, spectrum::paused() ? t("Paused, mesh on") : on ? t("Mesh paused")
                                                                    : t("Starting..."),
            spectrum::paused() ? textMuted : warn, small);
  // The frequency axis.
  text(SpecX, 147, specMHz(spectrum::startMHz()), textSubtle, small);
  textRight(SpecX + Cols, 147, specMHz(spectrum::stopMHz()), textSubtle, small);
  String mid = (spectrum::preset() == spectrum::Full ? t("Full") : t("Mesh")) + " · " + String(spectrum::measureKHz(), spectrum::measureKHz() < 100 ? 1 : 0) + " kHz";
  if(spectrum::sweepMs()) mid += " · " + String(spectrum::sweepMs() / 1000.0f, 1) + t(" s/sweep");
  textCenter(SpecX + Cols / 2, 147, mid, textMuted, small);
  // The waterfall: one row per sweep, the newest on top.
  for(int r = 0; r < SpecFallRows; r++) {
    const int8_t* row = spectrum::waterfall(r);
    if(!row) break;
    for(int c = 0; c < Cols; c++) d.drawPixel(SpecX + c, SpecFall + r, specHeat(row[c]));
  }
  d.drawFastVLine(SpecX + specCursor, SpecFall, SpecFallRows, textMuted);
  textRight(SpecX - 3, SpecFall + 8, t("now"), textSubtle, small);
  if(const char* why = spectrum::blocked()) {
    panel(60, 70, 200, 40, surfaceCard, radiusDialog);
    textCenter(160, 87, t("Waiting for the radio"), textPrimary, bold);
    textCenter(160, 102, trText(why), textMuted, small);
  }
  footer({{"<>", t("Cursor")}, {"^v", spectrum::preset() == spectrum::Full ? t("Mesh") : t("Full")}, {"OK", spectrum::paused() ? t("Run") : t("Pause")}, {"BACK", t("Back")}});
}
// The page opens on the mesh channel.
void spectrumCursorHome() {
  int mc = specCol(config.frequency);
  specCursor = spectrum::preset() == spectrum::Mesh && mc >= 0 && mc < spectrum::Cols ? mc : spectrum::Cols / 2;
}
void spectrumEnter() {
  spectrum::open();
  spectrumCursorHome();
}
// Left/Right move the cursor 4 columns, Up/Down switch the preset, OK pauses (the mesh gets its radio back), DEL
// clears the peak hold.
bool spectrumKey(int key) {
  if(key == KeyLeft || key == KeyRight) {
    specCursor = constrain(specCursor + (key == KeyLeft ? -4 : 4), 0, spectrum::Cols - 1);
    return true;
  }
  if(key == KeyUp || key == KeyDown) {
    spectrum::setPreset(spectrum::preset() == spectrum::Full ? spectrum::Mesh : spectrum::Full);
    spectrumCursorHome();
    return true;
  }
  if(key == Enter) {
    spectrum::togglePause();
    return true;
  }
  if(key == Erase) {
    spectrum::clearPeak();
    notice(t("Peak hold cleared"), graphicMuted);
    return true;
  }
  return false;
}
