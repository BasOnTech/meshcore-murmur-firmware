// Packet log (included by Ui.cpp): the packets this board received and sent, newest first (mesh/PacketLog.h).
// Up/Down select a packet (its path, length and RSSI on the bottom line), OK shows its details (a copy: new traffic
// does not move it) until BACK, MNU freezes the list and lets it run again.
packetlog::Entry* packetSnap = nullptr; // the frozen list (PSRAM), nullptr while live
packetlog::Entry packetShown; // the packet whose details are open
String fullTime(uint32_t at); // UiChannels.inc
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
String packetKind(uint8_t type) {
  switch(type) {
  case packetlog::Req: return t("Request");
  case packetlog::Resp: return t("Response");
  case packetlog::Msg: return t("Direct message");
  case packetlog::Ack: return t("Acknowledgement");
  case packetlog::Advert: return t("Advert");
  case packetlog::Chan: return t("Channel message");
  case packetlog::ChanData: return t("Channel data");
  case packetlog::Anon: return t("Anonymous request");
  case packetlog::Path: return t("Path");
  case packetlog::Trace: return t("Trace");
  case packetlog::Multi: return t("Multipart");
  case packetlog::Ctrl: return t("Control");
  default: return t("Raw");
  }
}
void drawPacketInfo() {
  const packetlog::Entry& e = packetShown;
  struct Row {
    String name, value;
  } rows[9];
  int n = 0;
  rows[n++] = {t("Type"), packetKind(e.type) + " (" + packetlog::typeName(e.type) + ")"};
  rows[n++] = {t("Direction"), e.tx ? t("Sent or relayed") : e.toUs ? t("Received, to me") : t("Received")};
  rows[n++] = {t("Time"), e.epoch ? fullTime(e.epoch) : packetAge(millis() - e.at) + t(" ago")};
  if(e.who[0]) rows[n++] = {t("About"), e.who};
  String route = packetlog::flood(e) ? t("Flood") + " · " + count(e.hops, "hop", "hops") : String(t("Direct"));
  if(packetlog::scoped(e)) route += t(" · region");
  rows[n++] = {t("Route"), route};
  if(e.hops) {
    String path;
    unsigned bytes = min<unsigned>(sizeof e.path, e.hops * e.hashSize);
    for(unsigned i = 0; i + e.hashSize <= bytes; i += e.hashSize) path += String(i ? " " : "") + hashText(e.path + i, e.hashSize);
    if(e.hops * e.hashSize > sizeof e.path) path += " ...";
    rows[n++] = {t("Path"), path};
    rows[n++] = {t("Hash size"), count(e.hashSize, "byte", "bytes") + t(" per hop")};
  }
  if(!e.tx) rows[n++] = {t("Signal"), String(e.snr4 / 4.0f, 1) + " dB SNR · " + String(e.rssi) + " dBm"};
  rows[n++] = {t("Size"), String(e.len) + " " + t("bytes")};
  for(int i = 0; i < n; i++) {
    int y = 25 + i * 20;
    text(12, y + 13, rows[i].name, textMuted, small);
    textRight(308, y + 13, fit(rows[i].value, 210), textPrimary);
  }
  footer({{"BACK", t("Back")}});
}
void drawPackets() {
  if(packetInfo) {
    drawPacketInfo();
    return;
  }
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
  if(n) footer({{"^v", t("Select")}, {"OK", t("Details")}, {"MNU", packetSnap ? t("Run") : t("Freeze")}, {"BACK", t("Back")}});
  else footer({{"MNU", packetSnap ? t("Run") : t("Freeze")}, {"BACK", t("Back")}});
}
void packetsLeave() {
  free(packetSnap);
  packetSnap = nullptr;
  packetInfo = false;
}
// Before the general keys (uiKey), which leave MNU unused: OK opens the selected packet's details, which then take
// every key (BACK closes); MNU freezes the list or lets it run.
bool packetsMenuKey(int key) {
  if(packetInfo) {
    if(key == KeyBack) {
      packetInfo = false;
      dirty = true;
    }
    return key == KeyBack || key == KeyAt || key == Enter || key == KeyUp || key == KeyDown || key == KeyLeft || key == KeyRight;
  }
  if(key == KeyAt) {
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
    dirty = true;
    return true;
  }
  if(key != Enter || !packetRows()) return false;
  packetShown = packetRow(constrain(selected, 0, int(packetRows()) - 1));
  packetInfo = true;
  dirty = true;
  return true;
}
bool packetsKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    unsigned n = packetRows();
    if(n) selected = constrain(selected + (key == KeyUp ? -1 : 1), 0, int(n) - 1);
    return true;
  }
  return key == Enter; // no packet yet: nothing to open
}
