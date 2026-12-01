// Packet log (included by Ui.cpp): the packets this board received and sent, newest first (mesh/PacketLog.h).
// Up/Down select a packet (its path, length and RSSI on the bottom line), OK freezes the list and lets it run again.
packetlog::Entry* packetSnap = nullptr; // the frozen list (PSRAM), nullptr while live
unsigned packetSnapN = 0;
uint32_t packetsShown = 0; // packetlog::total() when last drawn: a new packet redraws the page
uint32_t packetSnapAt = 0;
unsigned packetRows() { return packetSnap ? packetSnapN : packetlog::count(); }
const packetlog::Entry& packetRow(unsigned i) { return packetSnap ? packetSnap[i] : packetlog::at(i); }
String packetAge(uint32_t ms) {
  uint32_t s = ms / 1000;
  return s < 60 ? String(s) + t("s") : s < 3600 ? String(s / 60) + t("m") : String(s / 3600) + t("h");
}
String packetRoute(const packetlog::Entry& e) {
  return (packetlog::flood(e) ? "F" + String(e.hops) : String("D")) + (packetlog::scoped(e) ? "*" : "");
}
uint16_t packetColor(uint8_t type) {
  switch(type) {
  case packetlog::Advert: return secondary;
  case packetlog::Msg:
  case packetlog::Chan: return accent;
  case packetlog::Ack:
  case packetlog::Path: return ok;
  case packetlog::Trace:
  case packetlog::Ctrl: return info;
  default: return textMuted;
  }
}
void drawPackets() {
  auto& d = g();
  packetsShown = packetlog::total();
  unsigned n = packetRows();
  uint32_t now = packetSnap ? packetSnapAt : millis();
  text(8, 33, count(packetlog::total(), "packet", "packets") + t(" since start"), textMuted, small);
  textRight(312, 33, packetSnap ? t("Frozen") : t("Live"), packetSnap ? warn : ok, small);
  if(!n) {
    textCenter(160, 120, t("No packets yet"), textMuted);
    textCenter(160, 138, t("Every packet heard or sent appears here"), textSubtle, small);
  }
  const int top = 38, rowH = 14, rows = 12;
  selected = n ? constrain(selected, 0, int(n) - 1) : 0;
  int first = max(0, min(selected - rows / 2, int(n) - rows));
  for(int r = 0; r < rows && first + r < int(n); r++) {
    const packetlog::Entry& e = packetRow(first + r);
    int y = top + r * rowH;
    bool focus = selected == first + r;
    if(focus) d.fillRect(4, y, 312, rowH, surfaceFocus);
    textRight(34, y + 11, packetAge(now - e.at), textSubtle, small);
    text(40, y + 11, e.tx ? "TX" : "RX", e.tx ? warn : ok, bold);
    text(62, y + 11, packetlog::typeName(e.type), packetColor(e.type));
    text(112, y + 11, packetRoute(e), textMuted);
    if(!e.tx) textRight(170, y + 11, String(e.snr4 / 4.0f, 1), textMuted, small);
    String who = String(e.who) + (e.toUs ? t(" (to me)") : "");
    text(176, y + 11, fit(who, 136), focus ? textPrimary : textMuted);
  }
  if(n > unsigned(rows)) scrollbar(first, rows, n, top, rows * rowH);
  if(n) { // the selected packet: its path hashes, length and RSSI
    const packetlog::Entry& e = packetRow(selected);
    String via;
    unsigned bytes = min<unsigned>(sizeof e.path, e.hops * e.hashSize);
    for(unsigned i = 0; i < bytes; i += e.hashSize) {
      if(i) via += ">";
      for(unsigned k = 0; k < e.hashSize && i + k < bytes; k++) {
        char h[3];
        snprintf(h, sizeof h, "%02X", e.path[i + k]);
        via += h;
      }
    }
    if(e.hops * e.hashSize > sizeof e.path) via += "...";
    String line = (via.length() ? t("via ") + via : e.hops ? String() : String(t("no repeaters"))) + " · " + String(e.len) + " B";
    if(!e.tx) line += " · RSSI " + String(e.rssi);
    text(8, 213, fit(line, 304, small), textSubtle, small);
  }
  footer({{"^v", t("Select")}, {"OK", packetSnap ? t("Run") : t("Freeze")}, {"BACK", t("Back")}});
}
void packetsLeave() {
  free(packetSnap);
  packetSnap = nullptr;
}
bool packetsKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    unsigned n = packetRows();
    if(n) selected = constrain(selected + (key == KeyUp ? -1 : 1), 0, int(n) - 1);
    return true;
  }
  if(key == Enter) {
    if(packetSnap) packetsLeave();
#if defined(MM_UI_PREVIEW)
    else if((packetSnap = (packetlog::Entry*)malloc(sizeof(packetlog::Entry) * packetlog::Max))) {
#else
    else if((packetSnap = (packetlog::Entry*)ps_malloc(sizeof(packetlog::Entry) * packetlog::Max))) {
#endif
      packetSnapN = packetlog::count();
      for(unsigned i = 0; i < packetSnapN; i++) packetSnap[i] = packetlog::at(i);
      packetSnapAt = millis();
    }
    return true;
  }
  return false;
}
