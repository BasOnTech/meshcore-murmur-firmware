// Map (included by Ui.cpp): the map with its HUD and the library of saved maps.
// Map: north-up tiles with HUD chips, own position, node markers and a scale bar.
// The node chosen from the map's node list (MNU, UiPick.inc): ringed, and its name always shown; panning clears it.
uint64_t mapFocus = 0;
// A message's path (the message menu's "Show path on map", UiChannels.inc): the sender, the repeaters by their key
// hashes and the receiver, in the order the packet travelled (this node is the receiver of an incoming message and
// the sender of our own), then the repeaters heard with other copies or passing ours on (loose rings). A hash names
// a repeater only when exactly one repeater or room among the contacts has it, and it is on the map only when that
// node shared a position; a stop not on the map stays in the chain, bridged by a dashed line. mapPathShown
// (Ui.cpp) says the map draws it; leaving the map ends it.
struct MapPath {
  enum Kind : uint8_t { Sender,
                        Hop,
                        Receiver,
                        Echo };
  struct Stop {
    float lat = 0, lon = 0;
    bool located = false, self = false;
    Kind kind = Hop;
    uint8_t hop = 0;
  } stop[2 + sizeof(ChatMessage::path) + 4];
  uint8_t count = 0, hops = 0, hopsLocated = 0;
  uint8_t located = 0; // stops on the map other than this node
} mapPath;
// The one repeater or room among the contacts whose key starts with this hash; nullptr: none or several.
const Peer* repeaterByHash(const uint8_t* hash, uint8_t size) {
  const Peer* found = nullptr;
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    const Peer& p = meshRadio.peers[i];
    if((p.type != 2 && p.type != 3) || memcmp(p.publicKey, hash, size)) continue;
    if(found) return nullptr;
    found = &p;
  }
  return found;
}
// A channel post carries only a name: the one contact of that name, if there is exactly one.
const Peer* contactNamed(const char* name) {
  const Peer* found = nullptr;
  for(unsigned i = 0; name[0] && i < meshRadio.peerCount; i++) {
    if(strcmp(meshRadio.peers[i].name, name)) continue;
    if(found) return nullptr;
    found = &meshRadio.peers[i];
  }
  return found;
}
void mapPathAdd(MapPath::Kind kind, const Peer* p, uint8_t hop = 0, bool self = false) {
  if(mapPath.count >= sizeof(mapPath.stop) / sizeof(mapPath.stop[0])) return;
  auto& s = mapPath.stop[mapPath.count++];
  s = MapPath::Stop();
  s.kind = kind;
  s.hop = hop;
  s.self = self;
  if(self && hardware.gpsFix()) {
    s.lat = hardware.gps.location.lat();
    s.lon = hardware.gps.location.lng();
    s.located = true;
  } else if(p && p->position) {
    s.lat = p->latitude;
    s.lon = p->longitude;
    s.located = true;
    mapPath.located++;
  }
}
// Fills mapPath from a message of chat `chat`; the number of stops on the map other than this node.
int mapPathBuild(const ChatMessage& m, uint64_t chat) {
  mapPath = MapPath();
  bool channel = channels::isChannel(chat);
  const Peer* other = channel ? (m.outgoing ? nullptr : contactNamed(m.name)) : meshRadio.findContact(m.outgoing ? chat : m.source);
  if(m.outgoing) mapPathAdd(MapPath::Sender, nullptr, 0, true);
  else mapPathAdd(MapPath::Sender, other);
  uint8_t size = (m.pathLen >> 6) + 1, hops = m.pathLen == 255 ? 0 : m.pathLen & 63;
  for(uint8_t k = 0; k < hops && (k + 1u) * size <= sizeof(m.path); k++) {
    const Peer* p = repeaterByHash(m.path + k * size, size);
    mapPathAdd(MapPath::Hop, p, k + 1);
    mapPath.hops++;
    if(p && p->position) mapPath.hopsLocated++;
  }
  if(!m.outgoing) mapPathAdd(MapPath::Receiver, nullptr, 0, true);
  else if(!channel) mapPathAdd(MapPath::Receiver, other);
  for(uint8_t k = 0; k < m.echoes && k < 4; k++) mapPathAdd(MapPath::Echo, repeaterByHash(m.echo[k].hash, m.echo[k].size));
  return mapPath.located;
}
double mercatorY(double lat) {
  double r = lat * M_PI / 180;
  return (1 - log(tan(r) + 1 / cos(r)) / M_PI) / 2; // 0 at the top of the world, 1 at the bottom
}
// Picks the closest zoom that shows all the path's stops and places them in the map area below the HUD chips
// (rows 85-205: the chips reach row 78, the scale bar starts at 196 on the right).
void mapPathFit() {
  double lat0 = 90, lat1 = -90, lon0 = 180, lon1 = -180;
  unsigned n = 0;
  for(unsigned i = 0; i < mapPath.count; i++) {
    auto& s = mapPath.stop[i];
    if(!s.located) continue;
    lat0 = min(lat0, double(s.lat));
    lat1 = max(lat1, double(s.lat));
    lon0 = min(lon0, double(s.lon));
    lon1 = max(lon1, double(s.lon));
    n++;
  }
  if(!n) return;
  maps.follow = false;
  mapFocus = 0;
  double y0 = mercatorY(lat1), y1 = mercatorY(lat0), ym = (y0 + y1) / 2;
  maps.center(atan(sinh(M_PI * (1 - 2 * ym))) * 180 / M_PI, (lon0 + lon1) / 2);
  double w = (lon1 - lon0) / 360 * 256, h = (y1 - y0) * 256;
  int z = 15;
  while(z > Maps::MinZoom && (w * (1UL << z) > 270 || h * (1UL << z) > 110)) z--;
  maps.changeZoom(z - maps.zoom);
  maps.pan(0, -25); // the view's centre (row 120) 25 px north of the stops' centre: they sit at row 145
}
// Clips the segment to the map area (Liang-Barsky); false: none of it is there.
bool clipToMap(double& x0, double& y0, double& x1, double& y1) {
  double t0 = 0, t1 = 1, dx = x1 - x0, dy = y1 - y0;
  double p[4] = {-dx, dx, -dy, dy}, q[4] = {x0 - 1, 318 - x0, y0 - 22, 218 - y0};
  for(int i = 0; i < 4; i++) {
    if(p[i] == 0) {
      if(q[i] < 0) return false;
      continue;
    }
    double r = q[i] / p[i];
    if(p[i] < 0) t0 = max(t0, r);
    else t1 = min(t1, r);
    if(t0 > t1) return false;
  }
  x1 = x0 + t1 * dx;
  y1 = y0 + t1 * dy;
  x0 += t0 * dx;
  y0 += t0 * dy;
  return true;
}
// A 2 px line in mapRoute on a dark 4 px edge; dashed: 6 px drawn, 4 px left out.
void pathSegment(double x0, double y0, double x1, double y1, bool dashed) {
  if(!clipToMap(x0, y0, x1, y1)) return;
  auto& d = g();
  double len = max(1.0, hypot(x1 - x0, y1 - y0)), ux = (x1 - x0) / len, uy = (y1 - y0) / len;
  for(int pass = 0; pass < 2; pass++)
    for(double a = 0; a < len; a += dashed ? 10 : len) {
      double b = dashed ? min(len, a + 6) : len;
      int ax = lround(x0 + ux * a), ay = lround(y0 + uy * a), bx = lround(x0 + ux * b), by = lround(y0 + uy * b);
      for(int ox = pass ? 0 : -1; ox <= (pass ? 1 : 2); ox++)
        for(int oy = pass ? 0 : -1; oy <= (pass ? 1 : 2); oy++) d.drawLine(ax + ox, ay + oy, bx + ox, by + oy, pass ? mapRoute : surfaceBar);
    }
}
void drawMapPathLines() {
  double scale = 256.0 * (1UL << maps.zoom), cy = mercatorY(maps.latitude);
  int prev = -1;
  for(unsigned i = 0; i < mapPath.count; i++) {
    auto& s = mapPath.stop[i];
    if(s.kind == MapPath::Echo || !s.located) continue;
    if(prev >= 0) {
      auto& p = mapPath.stop[prev];
      pathSegment(160 + (p.lon - maps.longitude) / 360 * scale, 120 + (mercatorY(p.lat) - cy) * scale,
                  160 + (s.lon - maps.longitude) / 360 * scale, 120 + (mercatorY(s.lat) - cy) * scale, int(i) - prev > 1);
    }
    prev = i;
  }
}
// The stops over the node dots: numbered repeaters, a ring on the other end, rings on the repeaters of other copies.
void drawMapPathStops() {
  auto& d = g();
  double scale = 256.0 * (1UL << maps.zoom), cy = mercatorY(maps.latitude);
  for(int pass = 0; pass < 2; pass++) // the loose rings first: the chain stays on top
    for(unsigned i = 0; i < mapPath.count; i++) {
      auto& s = mapPath.stop[i];
      if(!s.located || s.self || (s.kind == MapPath::Echo) != !pass) continue;
      double fx = 160 + (s.lon - maps.longitude) / 360 * scale, fy = 120 + (mercatorY(s.lat) - cy) * scale;
      if(fx < 6 || fx >= 314 || fy < 26 || fy >= 216) continue;
      int x = int(fx), y = int(fy);
      if(s.kind == MapPath::Echo) {
        d.drawCircle(x, y, 6, secondary);
        d.drawCircle(x, y, 7, secondary);
      } else if(s.kind == MapPath::Hop) {
        d.fillCircle(x, y, 8, surfaceBar);
        d.fillCircle(x, y, 7, mapRoute);
        textCenter(x + 1, y + 4, String(s.hop), onFill, small);
      } else {
        d.drawCircle(x, y, 6, mapRoute);
        d.drawCircle(x, y, 7, mapRoute);
        d.drawCircle(x, y, 8, surfaceBar);
      }
    }
}
void mapStatus(JsonDocument& d) {
  if(!mapPathShown) return;
  JsonObject o = d["map_path"].to<JsonObject>();
  o["stops"] = mapPath.count;
  o["located"] = mapPath.located;
  o["hops"] = mapPath.hops;
  o["hops_located"] = mapPath.hopsLocated;
}
void drawMap() {
  auto& d = g();
  maps.draw(0, 21, 320, 199);
  nightMap(21, 199);
  bool online = internet.online();
  if(!maps.haveCenter || (!maps.available && !online && !maps.visibleTiles)) {
    panel(30, 70, 260, 86, surfaceCard, radiusDialog);
    icon(IcPin, 160, 96, 12, iconSubtle, surfaceCard);
    textCenter(160, 128, online ? t("Finding location by IP...") : !maps.available ? t("Needs Wi-Fi internet or an SD card")
                                                                                   : t("Connect Wi-Fi or load a map"),
               textPrimary);
    textCenter(160, 144, online ? t("GPS will take over after a fix") : t("Connections > Internet over Wi-Fi"), textMuted, small);
  } else {
    double scale = 256.0 * (1UL << maps.zoom);
    auto yy = [&](double l) {double r=l*M_PI/180;return (1-log(tan(r)+1/cos(r))/M_PI)/2*scale; };
    auto point = [&](double lat, double lon, int& x, int& y) {if(!isfinite(lat)||!isfinite(lon)||fabs(lat)>85.05112878)return false;x=160+int((lon-maps.longitude)/360*scale);y=120+int(yy(lat)-yy(maps.latitude));return x>=6&&x<314&&y>=26&&y<216; };
    {
      const wardrive::Recent* pts;
      unsigned n = wardrive::recent(pts);
      for(unsigned i = 0; i < n; i++) {
        int x, y;
        if(!point(pts[i].lat / 1e6, pts[i].lon / 1e6, x, y)) continue; // the wardrive log: pings larger
        if(pts[i].kind == wardrive::Ping) {
          d.fillCircle(x, y, 5, surfaceBar);
          d.fillCircle(x, y, 3, snrColor(pts[i].snr));
        } else d.fillCircle(x, y, 2, snrColor(pts[i].snr));
      }
    }
    if(mapPathShown) drawMapPathLines(); // under the node dots
    // Dots first, then names, most recently heard first: a name that would cover one already placed or another
    // node's dot tries the next corner around its dot, or is left out. Zoomed out (zoom 6 shows the whole country) most names give way.
    static uint16_t order[MAX_CONTACTS];
    static int16_t at[MAX_CONTACTS][2];
    unsigned shown = 0;
    for(unsigned i = 0; i < meshRadio.peerCount; i++) {
      auto& p = meshRadio.peers[i];
      int x, y;
      if(!p.position || !point(p.latitude, p.longitude, x, y)) continue;
      uint16_t hue = typeColor(p.type); // a small dot, its rim the same hue darker (it reads on light and dark tiles)
      d.fillCircle(x, y, 4, darker(hue));
      d.fillCircle(x, y, 3, hue);
      at[i][0] = x;
      at[i][1] = y;
      order[shown++] = i;
    }
    std::sort(order, order + shown, [](uint16_t a, uint16_t b) {
      bool fa = meshRadio.peers[a].id == mapFocus, fb = meshRadio.peers[b].id == mapFocus;
      return fa != fb ? fa : int32_t(meshRadio.peers[a].seen - meshRadio.peers[b].seen) > 0;
    }); // the chosen node first, then the most recently heard
    if(shown && meshRadio.peers[order[0]].id == mapFocus) {
      d.drawCircle(at[order[0]][0], at[order[0]][1], 6, accent);
      d.drawCircle(at[order[0]][0], at[order[0]][1], 7, accent);
    }
    struct Box {
      int16_t x0, y0, x1, y1;
    };
    static Box placed[48];
    unsigned labels = 0;
    for(unsigned k = 0; k < shown && labels < 48; k++) {
      auto& p = meshRadio.peers[order[k]];
      int x = at[order[k]][0], y = at[order[k]][1];
      // The whole name where there is room (zoomed in), otherwise shortened.
      String full = fit(p.name, 150, small), shortName = fit(p.name, 80, small);
      bool done = false;
      for(int pass = 0; pass < 2 && !done; pass++) {
        if(pass && shortName == full) break;
        const String& name = pass ? shortName : full;
        int w = measure(name, small) + 6;
        // Diagonally off the dot, the corner nearest it square and just past its rim: above right, above left,
        // below right, below left.
        for(int spot = 0; spot < 4; spot++) {
          bool right = !(spot & 1), above = spot < 2;
          int lx = right ? x + 4 : x - 4 - w, ty = above ? y - 15 : y + 4;
          if(lx < 2 || lx + w > 316 || ty < 22 || ty + 11 > 219) continue;
          Box b{int16_t(lx), int16_t(ty), int16_t(lx + w), int16_t(ty + 11)};
          bool free = true, focus = p.id == mapFocus; // the chosen node's name goes in its first spot regardless
          for(unsigned j = 0; j < labels && free && !focus; j++) free = b.x0 >= placed[j].x1 + 2 || placed[j].x0 >= b.x1 + 2 || b.y0 >= placed[j].y1 + 1 || placed[j].y0 >= b.y1 + 1;
          for(unsigned j = 0; j < shown && free && !focus; j++) { // nor over another node's dot
            int dx = at[order[j]][0], dy = at[order[j]][1];
            free = j == k || b.x0 >= dx + 5 || dx - 5 >= b.x1 || b.y0 >= dy + 5 || dy - 5 >= b.y1;
          }
          if(!free) continue;
          placed[labels++] = b;
          d.fillRoundRect(lx, ty, w, 11, radiusOverlay, surfaceBar);
          d.fillRect(right ? lx : lx + w - radiusOverlay, above ? ty + 11 - radiusOverlay : ty, radiusOverlay, radiusOverlay, surfaceBar);
          text(lx + 3, ty + 8, name, textPrimary, small);
          done = true;
          break;
        }
      }
    }
    if(mapPathShown) drawMapPathStops();
    if(hardware.gpsFix()) {
      int x, y;
      if(point(hardware.gps.location.lat(), hardware.gps.location.lng(), x, y)) {
        if(navigation.headingValid) {
          float a = navigation.heading * M_PI / 180;
          d.fillTriangle(x + roundf(18 * sinf(a)), y - roundf(18 * cosf(a)), x + roundf(8 * sinf(a - 0.6f)), y - roundf(8 * cosf(a - 0.6f)), x + roundf(8 * sinf(a + 0.6f)), y - roundf(8 * cosf(a + 0.6f)), info);
        }
        d.fillCircle(x, y, 7, graphicPrimary);
        d.fillCircle(x, y, 5, info);
      }
    }
    if(!maps.follow && !mapFocus && !mapPathShown) { // the centre cross; a chosen node sits there, ringed
      d.fillRect(151, 119, 19, 3, surfaceBar);
      d.fillRect(159, 111, 3, 19, surfaceBar);
      d.drawFastHLine(152, 120, 17, graphicPrimary);
      d.drawFastVLine(160, 112, 17, graphicPrimary);
      d.drawCircle(160, 120, 5, surfaceBar);
    }
    // A view read from the SD usually takes about a second: the notice shows only when it takes longer than 2 s.
    bool notice = maps.fetching || !maps.waiting || maps.waitedMs() >= 2000;
    if(!maps.visibleTiles && notice) {
      panel(30, 96, 260, 44, surfaceCard, radiusCard);
      textCenter(160, 114, maps.fetching ? t("Downloading map...") : maps.waiting ? t("Reading map from SD...")
                                                                   : online       ? t("Tiles unavailable")
                                                                                  : t("This zoom is not downloaded"),
                 textPrimary);
      if(!maps.waiting) textCenter(160, 130, online ? fit(netError(), 240, small) : t("+/- zoom · Wi-Fi internet loads maps"), textMuted, small);
    }
    double metresPerPx = cos(maps.latitude * M_PI / 180) * 40075016.686 / scale;
    String scaleText;
    float dist = units::scaleBar(metresPerPx, 90, scaleText);
    int px = max(8, int(dist / metresPerPx));
    int sw = max(px, measure(scaleText, small)) + 12;
    d.fillRoundRect(312 - sw, 196, sw, 19, radiusOverlay, surfaceBar);
    d.fillRect(306 - px, 209, px, 2, graphicPrimary);
    d.drawFastVLine(306 - px, 206, 5, graphicPrimary);
    d.drawFastVLine(305, 206, 5, graphicPrimary);
    textRight(306, 204, scaleText, textPrimary, small);
    // The base map in flash is Natural Earth (public domain), every other tile OpenStreetMap.
    String credit = maps.visibleTiles && maps.builtinTiles == maps.visibleTiles ? "Natural Earth" : "© OpenStreetMap";
    d.fillRoundRect(4, 203, measure(credit, small) + 8, 12, radiusOverlay, surfaceBar);
    text(8, 212, credit, textMuted, small);
  }
  String area = fit(maps.available && maps.inArea() ? maps.title : online ? "OpenStreetMap"
                                                                          : t("Offline map"),
                    120, small) +
                "  z" + String(maps.zoom) + (maps.fetching ? t(" · loading") : "");
  int aw = measure(area, small) + 22;
  d.fillRoundRect(6, 26, aw, 16, radiusOverlay, surfaceBar);
  icon(IcPin, 14, 34, 5, ok, surfaceBar);
  text(22, 37, area, textPrimary, small);
  bool fix = hardware.gpsFix();
  String gps = !config.gps ? t("GPS off") : fix                    ? "GPS " + String(hardware.gps.satellites.value())
                                          : hardware.clockConflict ? t("GPS: old date")
                                                                   : t("GPS: searching");
  int gw = measure(gps, small) + 10;
  d.fillRoundRect(6, 45, gw, 15, radiusOverlay, surfaceBar);
  text(11, 56, gps, !config.gps ? textMuted : fix ? ok
                                                  : warn,
       small);
  if(mapPathShown) { // how much of the path the map can show
    String s = !mapPath.hops ? String(t("No repeaters on the path")) : String(mapPath.hopsLocated) + " / " + count(mapPath.hops, "repeater on the map", "repeaters on the map");
    d.fillRoundRect(6, 63, measure(s, small) + 10, 15, radiusOverlay, surfaceBar);
    text(11, 74, s, mapPath.hopsLocated == mapPath.hops ? textPrimary : warn, small);
  }
  if(navigation.headingValid) {
    int cx = 298, cy = 42;
    d.fillCircle(cx, cy, 15, surfaceBar);
    d.drawCircle(cx, cy, 15, border);
    float a = navigation.heading * M_PI / 180;
    d.fillTriangle(cx + roundf(11 * sinf(a)), cy - roundf(11 * cosf(a)), cx + roundf(4 * cosf(a)), cy + roundf(4 * sinf(a)), cx - roundf(4 * cosf(a)), cy - roundf(4 * sinf(a)), bad);
    d.fillTriangle(cx - roundf(11 * sinf(a)), cy + roundf(11 * cosf(a)), cx + roundf(4 * cosf(a)), cy + roundf(4 * sinf(a)), cx - roundf(4 * cosf(a)), cy - roundf(4 * sinf(a)), graphicMuted);
    String deg = String(int(navigation.heading + .5f) % 360) + "°";
    d.fillRoundRect(cx - 15, 60, 30, 12, radiusOverlay, surfaceBar);
    textCenter(cx, 69, deg, textPrimary, small);
  }
  if(mapPathShown) footer({{"<>", t("Pan")}, {"+/-", t("Zoom")}, {"OK", t("Fit path")}, {"BACK", t("Message")}});
  else footer({{"<>", t("Pan")}, {"+/-", t("Zoom")}, {"OK", maps.follow ? t("Following") : t("To GPS")}, {"MNU", t("Nodes")}});
}
// Saved maps: the areas put on the SD, then one row for the tiles the map loaded over Wi-Fi (Maps::webTiles, counted
// again when the page opens).
void loadLibrary() {
  deserializeJson(library, maps.areas());
  if(library.size() && library[library.size() - 1]["id"] == "web") library.remove(library.size() - 1);
}
unsigned libraryRows() { return library.size() + (maps.webTiles ? 1 : 0); }
void drawLibrary() {
  unsigned total = libraryRows();
  if(!total) {
    icon(IcPin, 160, 78, 14, iconSubtle);
    if(!maps.available) {
      textCenter(160, 116, t("No SD card"), textPrimary);
      textCenter(160, 134, t("Maps are kept on it"), textMuted, small);
    } else if(maps.webCounting) textCenter(160, 116, t("Looking for maps on the SD..."), textPrimary);
    else {
      textCenter(160, 116, t("No saved maps"), textPrimary);
      textCenter(160, 134, t("Add an area on the web page, under Map,"), textMuted, small);
      textCenter(160, 148, t("or look at the map with Wi-Fi internet on"), textMuted, small);
    }
  }
  int first = max(0, selected - 3);
  for(unsigned i = first; i < total && i < unsigned(first + 4); i++) {
    int y = 24 + (i - first) * 48;
    bool focus = selected == int(i);
    listRow(y, 45, focus);
    target(8, y, 304, 45, i);
    g().fillRoundRect(18, y + 8, 30, 30, radiusWell, surfaceCard);
    icon(IcPin, 33, y + 22, 9, ok, surfaceCard);
    bool web = i == library.size();
    String name = web ? String(t("Loaded over Wi-Fi")) : library[i]["name"].as<String>();
    String tiles = count(web ? maps.webTiles : library[i]["tiles"].as<unsigned>(), "tile on SD", "tiles on SD");
    if(web) tiles += t(" · zoom ") + String(maps.webMinZoom) + (maps.webMaxZoom > maps.webMinZoom ? "-" + String(maps.webMaxZoom) : String());
    text(58, y + 19, fit(name, 200, bold), textPrimary, bold);
    text(58, y + 36, tiles, textMuted, small);
    if(!web && name == maps.title) {
      uint16_t c = onRow(accent, 290, y + 22);
      g().drawLine(284, y + 22, 288, y + 26, c);
      g().drawLine(288, y + 26, 296, y + 17, c);
      g().drawLine(284, y + 23, 288, y + 27, c);
      g().drawLine(288, y + 27, 296, y + 18, c);
    }
  }
  scrollbar(first, 4, total, 24, 190);
  if(!total) footer({{"BACK", t("Back")}});
  else footer({{"OK", t("Open")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
// The map takes every key that reaches it (MNU, its node list, is in uiKey): L the saved maps, arrows pan, +/- zoom (also O/I, the same keys without Shift), OK follows the GPS.
void mapKey(int key) {
  if(key == 'l' || key == 'L') {
    change(Library);
    return;
  }
  if(key == KeyLeft || key == KeyRight || key == KeyUp || key == KeyDown) mapFocus = 0;
  if(key == KeyLeft) maps.pan(-70, 0);
  if(key == KeyRight) maps.pan(70, 0);
  if(key == KeyUp) maps.pan(0, -70);
  if(key == KeyDown) maps.pan(0, 70);
  if(key == '+' || key == '=' || key == 'o' || key == 'O') maps.changeZoom(1);
  if(key == '-' || key == '_' || key == 'i' || key == 'I') maps.changeZoom(-1);
  if(key == Enter && mapPathShown) {
    mapPathFit();
    return;
  }
  if(key == Enter) {
    maps.follow = true;
    if(hardware.gpsFix()) maps.center(hardware.gps.location.lat(), hardware.gps.location.lng());
    else notice(t("Waiting for GPS fix"), warn);
  }
}
// OK on a saved map opens it.
void libraryEnter() {
  if(!libraryRows()) return;
  if(maps.selectArea(selected >= int(library.size()) ? String("web") : library[selected]["id"].as<String>())) change(Map);
  else notice(t("Map unavailable"), bad);
}
