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
  return s < 60 ? String(s) + t("s") : s < 3600 ? String(s / 60) + t("m")
                                                : String(s / 3600) + t("h");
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
// A contact by the first byte of its key: its name, "me", or the hash when none or more than one match.
String packetNode(uint8_t h) {
  const uint8_t* self = meshRadio.nodeKey();
  if(self && self[0] == h) return t("me");
  const Peer* found = nullptr;
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(meshRadio.peers[i].publicKey[0] == h) {
      if(found) return hashText(&h, 1);
      found = &meshRadio.peers[i];
    }
  return found ? String(found->name) + " (" + hashText(&h, 1) + ")" : hashText(&h, 1);
}
int packetInfoTop = 0; // the first row shown: the details scroll when they do not fit
void drawPacketInfo() {
  const packetlog::Entry& e = packetShown;
  struct Row {
    String name, value;
  } rows[22];
  int n = 0;
  bool trace = e.type == packetlog::Trace && e.d.trace.hashSize;
  bool direct = e.type == packetlog::Msg || e.type == packetlog::Req || e.type == packetlog::Resp || e.type == packetlog::Path || e.type == packetlog::Anon;
  rows[n++] = {t("Type"), packetKind(e.type) + " (" + packetlog::typeName(e.type) + ")"};
  rows[n++] = {t("Direction"), e.tx ? t("Sent or relayed") : e.toUs ? t("Received, to me")
                                                                    : t("Received")};
  rows[n++] = {t("Time"), e.epoch ? fullTime(e.epoch) : packetAge(millis() - e.at) + t(" ago")};
  if(direct) {
    String from = hashText(&e.d.direct.from, 1); // the name was looked up when the packet was logged
    if(e.who[0] && from != e.who) from = String(e.who) + " (" + from + ")";
    rows[n++] = {t("From"), from};
    rows[n++] = {t("To"), packetNode(e.d.direct.to)};
  } else if(e.who[0]) rows[n++] = {t("About"), e.who};
  if(e.type == packetlog::Advert && e.d.advert.time) {
    const packetlog::Entry::Advert& v = e.d.advert;
    if(v.kind) rows[n++] = {t("Node type"), typeText(v.kind)};
    rows[n++] = {t("Key"), hashText(v.key, 3) + hashText(v.key + 3, 1) + "..."};
    rows[n++] = {t("Advert time"), fullTime(v.time)};
    if(v.position) {
      rows[n++] = {t("Position"), String(v.lat / 1e6, 5) + ", " + String(v.lon / 1e6, 5)};
      float metres, bearing;
      if(distanceTo(v.lat / 1e6, v.lon / 1e6, metres, bearing)) rows[n++] = {t("Distance"), distanceText(metres, bearing)};
    } else rows[n++] = {t("Position"), t("Not shared")};
  }
  String route = packetlog::flood(e) ? t("Flood") + " · " + count(e.hops, "hop", "hops") : String(t("Direct"));
  if(trace) route = t("Direct") + " · " + String(min<unsigned>(e.hops, e.d.trace.hops)) + t(" of ") + count(e.d.trace.hops, "hop", "hops");
  if(packetlog::scoped(e)) route += t(" · region");
  rows[n++] = {t("Route"), route};
  if(trace) { // each repeater on the trace's route and the SNR it heard the packet with
    const packetlog::Entry::Trace& v = e.d.trace;
    for(unsigned i = 0; i < v.hops && i < sizeof v.hash && n < 20; i++) {
      String snr = i < e.hops && i < sizeof e.path ? snrText(int8_t(e.path[i])) : i < e.hops ? String("?")
                                                                                             : String(t("Not reached yet"));
      rows[n++] = {t("Hop ") + String(i + 1) + " · " + hashText(&v.hash[i], 1), snr};
    }
    if(v.hops > sizeof v.hash) rows[n++] = {"...", count(v.hops - sizeof v.hash, "more hop", "more hops")};
  } else if(e.hops) {
    String path;
    unsigned bytes = min<unsigned>(sizeof e.path, e.hops * e.hashSize);
    for(unsigned i = 0; i + e.hashSize <= bytes; i += e.hashSize) path += String(i ? " " : "") + hashText(e.path + i, e.hashSize);
    if(e.hops * e.hashSize > sizeof e.path) path += " ...";
    rows[n++] = {t("Path"), path};
    rows[n++] = {t("Hash size"), count(e.hashSize, "byte", "bytes") + t(" per hop")};
  }
  if(!e.tx) rows[n++] = {t("Signal"), String(e.snr4 / 4.0f, 1) + " dB SNR · " + String(e.rssi) + " dBm"};
  rows[n++] = {t("Size"), String(e.len) + " " + t("bytes")};
  const int top = 25, rowH = 20, shown = 9;
  packetInfoTop = constrain(packetInfoTop, 0, max(0, n - shown));
  for(int i = 0; i < shown && packetInfoTop + i < n; i++) {
    const Row& r = rows[packetInfoTop + i];
    int y = top + i * rowH;
    text(12, y + 13, r.name, textMuted, small);
    textRight(n > shown ? 302 : 308, y + 13, fit(r.value, 180), textPrimary);
  }
  if(n > shown) {
    scrollbar(packetInfoTop, shown, n, top, shown * rowH);
    footer({{"^v", t("Scroll")}, {"BACK", t("Back")}});
  } else footer({{"BACK", t("Back")}});
}
void drawPackets() {
  if(packetInfo) {
    drawPacketInfo();
    return;
  }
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
    if(focus) selectRow(4, y, 312, rowH, radiusRowCompact);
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
    if(e.type == packetlog::Trace && e.d.trace.hashSize) { // a trace's path is SNRs: show its route instead
      for(unsigned i = 0; i < e.d.trace.hops && i < sizeof e.d.trace.hash; i++) via += String(i ? ">" : "") + hashText(&e.d.trace.hash[i], 1);
      bytes = 0;
    }
    for(unsigned i = 0; i < bytes; i += e.hashSize) {
      if(i) via += ">";
      for(unsigned k = 0; k < e.hashSize && i + k < bytes; k++) {
        char h[3];
        snprintf(h, sizeof h, "%02X", e.path[i + k]);
        via += h;
      }
    }
    if(bytes && e.hops * e.hashSize > sizeof e.path) via += "...";
    String line = (via.length() ? (bytes ? t("via ") : t("route ")) + via : e.hops ? String()
                                                                                   : String(t("no repeaters"))) +
                  " · " + String(e.len) + " B";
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
    } else if(key == KeyUp || key == KeyDown) {
      packetInfoTop = max(0, packetInfoTop + (key == KeyDown ? 1 : -1)); // drawPacketInfo keeps it in range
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
  packetInfoTop = 0;
  dirty = true;
  return true;
}
bool packetsKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    unsigned n = packetRows();
    if(n) selected = listMoveClamped(selected, n, key);
    return true;
  }
  return key == Enter; // no packet yet: nothing to open
}
