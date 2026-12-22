// Nodes (included by Ui.cpp): the menu of node kinds, a kind's node list, a node's card with its actions and the "Play" menu.
const Icon kindIcons[NodeKinds] = {IcPerson, IcTower, IcHash, IcSensor, IcMesh};
// A kind's colour: its type's (typeColor), muted for the unknown types.
uint16_t kindHue(uint8_t kind) {
  const uint8_t types[] = {1, 2, 3, 4};
  return kind < KindOther ? typeColor(types[kind]) : iconMuted;
}
// The icon of a kind in its colour; hole: the colour behind it.
void kindIcon(int cx, int cy, int s, uint8_t kind, uint16_t hole) { icon(kindIcons[kind], cx, cy, s, kindHue(kind), hole); }
// The menu: the search bar (row 0: OK or typing opens the search), then a row per kind (nodeKindRow) with its nodes
// and the ones heard in the last 30 minutes, the channels heard on air after Users; on the bar the contacts kept. Users is
// selected on entry, one Up from the bar.
const int nodeKindTop = 52;
// The search bar, the same on the menu and over the search's list: a magnifier, what was typed (the placeholder when
// nothing) and, focused, an accent outline and the cursor; right: a note such as the number of matches.
void nodeSearchBar(bool focus, const String& typed, const String& note = String(), const String& hint = t("Search names")) {
  panel(8, 24, 304, 27, surfaceWell, radiusRowCompact);
  if(focus) ring(8, 24, 304, 27, radiusRowCompact, accent);
  else g().drawRoundRect(8, 24, 304, 27, radiusRowCompact, border);
  uint16_t lens = focus ? accent : iconMuted; // a magnifier: a ring and its handle
  g().drawCircle(22, 36, 5, lens);
  g().drawCircle(22, 36, 4, lens);
  g().drawLine(26, 40, 29, 43, lens);
  g().drawLine(25, 41, 28, 44, lens);
  if(note.length()) textRight(304, 41, note, textMuted, small);
  String shown = fit(typed, 258 - (note.length() ? measure(note, small) + 8 : 0));
  if(focus) g().drawFastVLine(40 + measure(shown), 31, 13, accent); // the cursor, after the text
  if(shown.length()) text(40, 42, shown, textPrimary);
  else text(focus ? 44 : 40, 42, hint, textMuted);
}
void drawNodes() {
  bool barFocus = selected == 0;
  nodeSearchBar(barFocus, String(), String(meshRadio.peerCount) + " / " + String(MAX_CONTACTS));
  target(8, 24, 304, 27, 0);
  unsigned total[NodeKinds] = {}, near[NodeKinds] = {};
  uint32_t now = millis();
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    auto& p = meshRadio.peers[i];
    uint8_t k = nodeKindOf(p.type);
    total[k]++;
    if(p.heard && now - p.seen < 1800000) near[k]++;
  }
  for(int i = 0; i < NodeKinds; i++)
    menuRow(nodeKindTop + (nodeKindRow(i) - 1) * tileRowH, nodeKindRow(i), kindIcons[i], kindHue(i), nodeKindName(i),
            total[i] ? count(total[i], "node", "nodes") + " · " + String(near[i]) + t(" near") : t("None yet"));
  unsigned names = 0;
  while(names < onair::count && onair::list[names].name[0]) names++;
  menuRow(nodeKindTop + (nodeAirRow - 1) * tileRowH, nodeAirRow, IcRadio, accent, t("Channels on air"),
          onair::count ? count(onair::count, "channel", "channels") + " · " + String(names) + t(" named") : t("None yet"));
  if(barFocus) footer({{"OK", t("Search")}, {"MNU", t("Menu")}, {tr("hold GPS"), t("Announce")}});
  else footer({{"A-Z", t("Search")}, {"MNU", t("Menu")}, {tr("hold GPS"), t("Announce")}});
}
// Whether any node of the open kind is kept (a search on a kind's list that matches none says so; an empty kind says
// none was heard).
bool kindHasNodes() {
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(nodeKindOf(meshRadio.peers[i].type) == nodeKind) return true;
  return false;
}
// A kind's nodes (nodeKind) or the search's (nodeSearch: every kind), under the search bar, as on the Nodes menu: Up
// from the first node selects the bar (nodeBar), Down or OK goes back to the nodes. Typing on the bar or on a node
// searches; the names hold what was typed (nodeQuery). Favourites (a star) first, then most recently heard.
const int nodeBarTarget = 999; // the bar's touch target
void drawNodeList() {
  sortNodes();
  const int top = 55, rows = 3;
  bool typing = nodeSearch || nodeQuery.length(), barFocus = nodeBar || !nodeTotal;
  const char* hints[] = {tr("Search users"), tr("Search repeaters"), tr("Search rooms"), tr("Search sensors"), tr("Search other nodes")};
  nodeSearchBar(barFocus || typing, nodeQuery, typing ? count(nodeTotal, "match", "matches") : String(),
                nodeSearch ? t("Search names") : String(hints[nodeKind]));
  target(8, 24, 304, 27, nodeBarTarget);
  if(typing && !nodeTotal && (nodeSearch || kindHasNodes())) {
    textCenter(160, 120, t("No node names match"), textPrimary);
    textCenter(160, 138, t("DEL corrects the search"), textMuted, small);
  } else if(!nodeTotal) {
    kindIcon(160, 92, 16, nodeKind, surfacePage);
    const char* none[] = {tr("No users heard yet"), tr("No repeaters heard yet"), tr("No rooms heard yet"), tr("No sensors heard yet"), tr("No other nodes heard yet")};
    textCenter(160, 136, none[nodeKind], textPrimary);
    textCenter(160, 154, t("Hold GPS to send your announcement"), textMuted, small);
  }
  int first = max(0, selected - (rows - 1));
  uint32_t now = millis();
  for(unsigned i = first; i < nodeTotal && i < unsigned(first + rows); i++) {
    auto& p = meshRadio.peers[nodeOrder[i]];
    int y = top + (i - first) * 48;
    bool focus = !nodeBar && selected == int(i);
    listRow(y, 45, focus);
    target(8, y, 304, 45, i);
    uint8_t kind = nodeKindOf(p.type);
    kindIcon(30, y + 22, 9, kind, focus ? surfaceSelect : surfacePage);
    String age = p.heard ? ago(now - p.seen) : t("saved");
    textRight(306, y + 18, age, p.heard && now - p.seen < 1800000 ? ok : textMuted, small);
    if(p.heard) {
      int bx = 286 - measure(age, small);
      bars(bx, y + 18, snrLevel(p.snr), ok);
      if(p.trend) tri(bx - 7, y + 13, p.trend > 0 ? 0 : 2, 3, p.trend > 0 ? ok : warn); // better or worse than last time
    }
    String name = fit(p.name, 200 - measure(age, small) - (p.favourite ? 14 : 0), bold);
    text(56, y + 18, name, textPrimary, bold);
    if(p.favourite) star(56 + measure(name, bold) + 8, y + 13, 5, favourite);
    float metres, bearing;
    // A kind's list is of one kind; only "Other" mixes types, so its rows give the type number. The search mixes kinds.
    String detail = (nodeSearch ? nodeKindName(kind) + " · " : kind == KindOther ? t("Type ") + String(p.type) + " · "
                                                                                 : String()) +
                    pathText(p);
    if(const char* alias = aliasOf(p.id)) detail += " · " + String(alias); // the name the owner gave it in Chats
    if(p.heard) detail += " · " + String(int(p.rssi)) + " dBm";
    if(distanceTo(p, metres, bearing)) detail += " · " + distanceText(metres, bearing);
    else if(p.position) detail += " · GPS";
    text(56, y + 36, fit(detail, 250, small), textMuted, small);
  }
  scrollbar(first, rows, nodeTotal, top, rows * 48 - 2);
  if(barFocus && nodeTotal) footer({{"A-Z", t("Type")}, {"OK", t("Results")}, {"MNU", t("Menu")}, {"BACK", t("Nodes")}});
  else if(barFocus) footer({{"A-Z", t("Type")}, {"MNU", t("Menu")}, {"BACK", t("Nodes")}});
  else footer({{"OK", t("Details")}, {"A-Z", typing ? t("Type") : t("Search")}, {"MNU", t("Menu")}, {"BACK", t("Nodes")}});
}
enum NodeAction { ActWrite,
                  ActMap,
                  ActResetPath,
                  ActForget,
                  ActServer,
                  ActTrace,
                  ActPlay,
                  ActTrack };
// A room's posts open as its chat; a repeater or room has its server page, a chat node behind repeaters a trace.
// A chat node can be invited to a game ("Play": chess, checkers, sea battle). A repeater can be tracked: homing on
// it with the radar, asking it to answer every few seconds.
unsigned nodeActions(const Peer& p, NodeAction* out) {
  unsigned n = 0;
  if(p.type == 1 || p.type == 3) out[n++] = ActWrite;
  if(p.type == 1) out[n++] = ActPlay;
  if(p.type == 2 || p.type == 3) {
    out[n++] = ActServer;
    if(p.type == 2) out[n++] = ActTrack;
  } else if(remote::traceable(p.id)) out[n++] = ActTrace;
  if(p.position) out[n++] = ActMap;
  if(p.pathLength != 255) out[n++] = ActResetPath;
  out[n++] = ActForget;
  return n;
}
// "Play" on a chat node's card: the games; OK opens the game's contact choice with this contact selected.
const int playGames = 3;
void drawPlayMenu(const Peer& p) {
  targetCount = hintCount = 0;
  uint16_t* px = g().getBuffer();
  for(int i = 0; i < 320 * 240; i++) px[i] = (px[i] >> 1) & 0x7bef; // dim the card under the menu
  panel(40, 46, 240, 142, surfaceFocus, radiusDialog);
  g().drawRoundRect(40, 46, 240, 142, radiusDialog, border);
  text(54, 66, fit(t("Play with ") + p.name, 212, bold), textPrimary, bold);
  const Icon icons[] = {IcChess, IcCheckers, IcShip};
  const String names[] = {t("Chess"), t("Checkers"), t("Sea battle")};
  const String about[] = {t("Rated or friendly"), t("Russian draughts"), t("Ten ships each")};
  for(int i = 0; i < playGames; i++) {
    int y = 76 + i * 36;
    bool focus = playSel == i;
    target(48, y, 224, 32, i);
    selRow.on = false;
    if(focus) selectRow(48, y, 224, 32, radiusRow);
    g().fillRoundRect(54, y + 5, 22, 22, radiusWell, surfaceWell);
    icon(icons[i], 65, y + 16, 6, focus ? accent : iconMuted, surfaceWell);
    text(84, y + 14, names[i], textPrimary, bold);
    text(84, y + 26, fit(about[i], 180, small), textMuted, small);
  }
  footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
void drawNode() {
  Peer* p = focusedPeer();
  if(!p) {
    textCenter(160, 110, t("Node was removed"), textMuted);
    footer({{"BACK", nodeSearch ? t("Search") : nodeKindName(nodeKind)}});
    return;
  }
  auto& d = g();
  kindIcon(36, 50, 13, nodeKindOf(p->type), surfacePage);
  String name = fit(p->name, 240 - (p->favourite ? 18 : 0), big);
  text(66, 48, name, textPrimary, big);
  if(p->favourite) star(66 + measure(name, big) + 11, 41, 7, favourite);
  text(66, 64, typeText(p->type), typeColor(p->type), small);
  float metres, bearing;
  String rows[][2] = {
    {t("Last heard"), p->heard ? (millis() - p->seen < 60000 ? ago(0) : ago(millis() - p->seen) + t(" ago")) : t("not since boot")},
    {t("Signal"), p->heard ? String(int(p->rssi)) + " dBm · SNR " + String(p->snr, 1) : String("-")},
    {t("Route"), pathText(*p) + (p->pathLength == 255 ? t(" · flood") : String())},
    {t("Position"), distanceTo(*p, metres, bearing) ? distanceText(metres, bearing) : p->position ? String(p->latitude, 5) + ", " + String(p->longitude, 5)
                                                                                                  : t("not shared")},
    {"ID", meshRadio.idText(p->id)}};
  NodeAction acts[6];
  unsigned n = nodeActions(*p, acts);
  action = constrain(action, 0, int(n) - 1);
  bool two = n > 4; // five or six actions: two rows of buttons
  for(int i = 0; i < 5; i++) {
    int y = two ? 86 + i * 16 : 90 + i * 18;
    text(14, y, rows[i][0], textMuted);
    textRight(306, y, fit(rows[i][1], 180), textPrimary);
    if(i < 4) d.drawFastHLine(14, y + (two ? 4 : 5), 292, surfaceCard);
  }
  const String names[] = {p->type == 3 ? t("Room") : t("Message"), t("On map"), t("Reset path"), deleteArmed ? t("Sure?") : t("Forget"), t("Manage"), t("Trace"), t("Play"), t("Track")};
  unsigned per = two ? (n + 1) / 2 : n;
  for(unsigned i = 0; i < n; i++) {
    unsigned row = i / per, k = i % per, inRow = min(per, n - row * per);
    int w = (304 - (inRow - 1) * 6) / inRow, x = 8 + k * (w + 6), h = two ? 25 : 28, y = two ? 160 + row * 29 : 184;
    bool focus = action == int(i), danger = acts[i] == ActForget;
    target(x, y, w, h, i);
    panel(x, y, w, h, focus ? (danger && deleteArmed ? bad : surfaceFocus) : surfaceCard, radiusRow);
    if(focus) ring(x, y, w, h, radiusRow, danger ? bad : accent);
    if(acts[i] == ActPlay) {
      int tw = measure(names[ActPlay]) + 16;
      icon(IcChess, x + w / 2 - tw / 2 + 5, y + h / 2, 5, focus ? accent : iconMuted, focus ? surfaceFocus : surfaceCard);
      text(x + w / 2 - tw / 2 + 16, y + h / 2 + 5, names[ActPlay], textPrimary);
      continue;
    }
    textCenter(x + w / 2, y + h / 2 + 5, fit(names[acts[i]], w - 8), danger ? (focus ? textPrimary : bad) : textPrimary);
  }
  footer({{"<>", t("Action")}, {"OK", t("Run")}, {"BACK", nodeSearch ? t("Search") : nodeKindName(nodeKind)}});
  if(playMenu) drawPlayMenu(*p);
}
void openPick(Page p, uint64_t peer); // UiDuel.inc
void openRemote(); // UiRemote.inc
void homeOnNode(uint64_t id); // UiRadar.inc
void playChoose() {
  Peer* p = focusedPeer();
  playMenu = false;
  if(!p) return;
  if(playSel == 0) {
    openPick(ChessPick, p->id);
    return;
  }
  duelKind = playSel == 2 ? Duel::Sea : Duel::Checkers;
  openPick(DuelPick, p->id);
}
void runNodeAction() {
  Peer* p = focusedPeer();
  if(!p) return;
  NodeAction acts[6];
  unsigned n = nodeActions(*p, acts);
  NodeAction a = acts[constrain(action, 0, int(n) - 1)];
  if(a != ActForget) deleteArmed = false;
  switch(a) {
  case ActWrite:
    recipient = p->id;
    chatReturn = Node;
    composer = "";
    change(Chat);
    break;
  case ActServer:
    openRemote();
    break;
  case ActPlay:
    playMenu = true;
    playSel = 0;
    break;
  case ActTrack:
    homeOnNode(p->id);
    break;
  case ActTrace:
    openRemote();
    if(!remote::traceTo(p->id)) notice(t("Not sent: radio or route"), bad);
    break;
  case ActMap:
    maps.follow = false;
    maps.center(p->latitude, p->longitude);
    change(Map);
    break;
  case ActResetPath: {
    if(meshRadio.busy()) {
      notice(t("Radio busy, try again"), warn);
      break;
    }
    bool reset = meshRadio.resetPath(p->id);
    notice(reset ? t("Path reset: next message floods") : t("Path reset failed"), reset ? ok : bad);
    break;
  }
  case ActForget:
    if(!deleteArmed) {
      deleteArmed = true;
      notice(t("OK again removes the contact"), warn);
      break;
    }
    deleteArmed = false;
    if(meshRadio.removeContact(p->id)) {
      notice(t("Contact removed; its next advert adds it again"), ok);
      change(NodeList);
    } else notice(t("Cannot remove while sending"), bad);
    break;
  }
}
// The games of "Play" on a node card; other keys (HOME, MSG...) leave the card as usual.
bool playMenuKey(int key) {
  if(key == KeyUp || key == KeyDown || key == KeyLeft || key == KeyRight) {
    playSel = (playSel + (key == KeyUp || key == KeyLeft ? playGames - 1 : 1)) % playGames;
    return true;
  }
  if(key == Enter || key == KeyHold) {
    playChoose();
    return true;
  }
  if(key == KeyBack || key == Erase) {
    playMenu = false;
    return true;
  }
  return false;
}
// The Nodes menu opens a kind's list; a letter or digit typed there opens the search with it, where typing goes on and
// DEL corrects (past the first character: back to the menu). Typing on a kind's list searches that kind; DEL corrects.
// A list's search bar is a row above its nodes, as on the menu: the arrows reach it, OK on it goes to the results.
// A node's card: the arrows pick an action, OK opens or runs it. "Show on map" is in the Nodes menu (MNU).
bool nodesKey(int key) {
  bool typed = key >= 32 && key < 127;
  if(page == Nodes) {
    if(typed && key != ' ') {
      nodeSearch = true;
      nodeQuery = String(char(key));
      focusNode = 0;
      bool bar = selected == 0; // typed on the bar: it stays selected
      change(NodeList);
      nodeBar = bar;
      return true;
    }
    if(key != Enter && key != KeyHold) return false;
    if(selected == 0) { // the search bar: every node until a name is typed, the bar stays selected for typing
      nodeSearch = true;
      nodeQuery = "";
      focusNode = 0;
      change(NodeList);
      nodeBar = true;
      return true;
    }
    if(selected == nodeAirRow) {
      airList = true;
      change(ChannelAdd);
      return true;
    }
    nodeKind = selected < nodeAirRow ? KindUsers : min(selected - 2, NodeKinds - 1);
    nodeSearch = false;
    change(NodeList);
    return true;
  }
  if(page == NodeList && (key == KeyUp || key == KeyDown)) { // the bar is row 0, the nodes 1..nodeTotal
    sortNodes();
    int row = listMove(nodeBar || !nodeTotal ? 0 : selected + 1, nodeTotal + 1, key);
    nodeBar = row == 0;
    if(!nodeBar) {
      selected = row - 1;
      focusNode = meshRadio.peers[nodeOrder[selected]].id;
    }
    return true;
  }
  if(page == NodeList && nodeBar && (key == Enter || key == KeyHold)) { // OK on the bar: to the best match
    if(nodeTotal) {
      nodeBar = false;
      selected = 0;
      focusNode = meshRadio.peers[nodeOrder[0]].id;
    }
    return true;
  }
  if(page == NodeList && (typed || key == Erase)) {
    if(nodeSearch && key == Erase && nodeQuery.length() <= 1) {
      change(Nodes, true);
      return true;
    }
    if(!nodeQuery.length() && (key == Erase || key == ' ')) return true; // nothing to correct; no leading space
    if(key == Erase) nodeQuery.remove(wire::previousCharacter(nodeQuery.c_str(), nodeQuery.length()));
    else if(nodeQuery.length() < 24) nodeQuery += char(key);
    focusNode = 0; // the best match first
    selected = 0;
    sortNodes();
    return true;
  }
  if(page == Node && (key == KeyLeft || key == KeyRight || key == KeyUp || key == KeyDown)) {
    Peer* p = focusedPeer();
    if(!p) return true;
    NodeAction acts[6];
    int n = nodeActions(*p, acts);
    action = (action + (key == KeyLeft || key == KeyUp ? -1 : 1) + n) % n;
    return true;
  }
  if(key != Enter && key != KeyHold) return false;
  if(page == Node) runNodeAction();
  else if(nodeTotal) {
    focusNode = meshRadio.peers[nodeOrder[selected]].id;
    change(Node);
  }
  return true;
}
// The Nodes menu (MNU on Nodes, a kind's list or a card), drawn like a chat's menu: this node's contact as a QR code
// (the MeshCore app's "Add contact" scan, docs.meshcore.io/qr_codes) and below, as the chat menu's erase button,
// erasing every node kept (their adverts add them again; chats keep their messages). For a minute after an erase the
// button undoes it (MeshRadio::undoErase).
// Opened from a node's card or with a node highlighted in a list, the menu also stars that contact as a favourite
// (MeshRadio::setFavourite; the arrows or OK) and sets what it may request of this node's telemetry
// (MeshRadio::setTelemetry; nothing by default), as a Settings value: the arrows step off, battery, + position,
// + sensors (OK does nothing here); each change is saved at once. A node that shared its position also has
// "Show on map", which centres the map on it.
enum NodesMenuRow { NodesMyQr,
                    NodesFavourite,
                    NodesTelemetry,
                    NodesMap,
                    NodesErase };
bool nodesQr = false; // the contact QR fills the page; BACK or OK closes it
Page nodesMenuFrom = Nodes;
uint64_t nodesMenuNode = 0; // the card's node or the list's highlighted one; 0: opened on Nodes
Peer* nodesMenuPeer() { return nodesMenuNode ? peerOf(nodesMenuNode) : nullptr; }
int nodesMenuRows() {
  Peer* p = nodesMenuPeer();
  return !p ? 2 : p->position ? 5
                              : 4;
}
NodesMenuRow nodesMenuRow(int i) {
  return i == nodesMenuRows() - 1 ? NodesErase : NodesMenuRow(i); // the rows in order, the map's only with a position
}
String telemetryText(uint8_t bits) {
  if(!(bits & MeshRadio::TelemetryBattery)) return t("Off");
  String s = t("Battery");
  if(bits & MeshRadio::TelemetryPosition) s += t(", position");
  if(bits & MeshRadio::TelemetrySensors) s += t(", sensors");
  return s;
}
const uint8_t telemetryLevels[] = {0, MeshRadio::TelemetryBattery, MeshRadio::TelemetryBattery | MeshRadio::TelemetryPosition, MeshRadio::TelemetryAll};
// The level after (dir 1) or before (-1) bits, wrapping; bits set elsewhere (the app, USB) step from the level below.
uint8_t stepTelemetry(uint8_t bits, int dir) {
  const int n = sizeof telemetryLevels;
  int at = 0;
  for(int i = 0; i < n; i++)
    if(telemetryLevels[i] <= bits) at = i;
  if(dir < 0 && telemetryLevels[at] != bits) dir = 0; // a custom set goes down to the level below it
  return telemetryLevels[(at + dir + n) % n];
}
int drawQr(const String& text, int x0, int y0); // UiChannels.inc: the code on white, its side in pixels (0: too long)
String ownContactLink() { return channels::contactLink(config.name, meshRadio.publicKeyText()); }
void openNodesMenu() {
  nodesMenuFrom = page;
  nodesMenuNode = page == Node ? focusNode : page == NodeList && !nodeBar && selected >= 0 && unsigned(selected) < unsigned(nodeTotal) ? meshRadio.peers[nodeOrder[selected]].id
                                                                                                                                       : 0;
  nodesQr = false;
  deleteArmed = false;
  change(NodesMenu);
}
void drawNodesMenu() {
  if(nodesQr) {
    String key = meshRadio.publicKeyText();
    int side = key.length() ? drawQr(ownContactLink(), 8, 27) : 0;
    int x = 8 + side + 10, w = 312 - x, y = 40;
    if(!side) {
      textCenter(160, 110, t("No node key yet"), textMuted);
      footer({{"BACK", t("Back")}});
      return;
    }
    text(x, y, fit(config.name, w, bold), textPrimary, bold);
    y += 14;
    text(x, y, fit(t("Companion"), w, small), accent, small);
    char head[9] = {};
    for(int i = 0; i < 8 && i < int(key.length()); i++) head[i] = toupper((unsigned char)key[i]);
    y += 12;
    text(x, y, t("Key ") + head, textSubtle, small);
    y += 22;
    String rows[4];
    unsigned n = wrap(t("Scan it in the MeshCore app (Add contact) to add this node"), rows, 4, w);
    for(unsigned i = 0; i < n; i++, y += 13) text(x, y, rows[i], textMuted, small);
    footer({{"BACK", t("Back")}});
    return;
  }
  int rows = nodesMenuRows();
  selected = constrain(selected, 0, rows - 1);
  NodesMenuRow row = nodesMenuRow(selected);
  for(int k = 0; k < rows; k++) {
    NodesMenuRow i = nodesMenuRow(k);
    int y = 25 + k * 25 + (i == NodesErase ? buttonGap : 0);
    bool focus = selected == k;
    target(8, y, 304, 23, k);
    if(i == NodesFavourite) { // a switch, as on the Connections page
      settingRow(y, 23, t("Favourite"), focus);
      toggle(270, y + 4, nodesMenuPeer()->favourite);
      continue;
    }
    if(i == NodesTelemetry) {
      settingRow(y, 23, t("Telemetry"), focus);
      String value = fit(telemetryText(nodesMenuPeer()->telemetry), 170, bold);
      if(focus) stepValue(y, 23, value);
      else textRight(300, rowBaseline(y, 23), value, textPrimary);
      continue;
    }
    if(i == NodesMap) {
      settingRow(y, 23, t("Show on map"), focus);
      continue;
    }
    if(i == NodesErase && meshRadio.undoSeconds()) {
      buttonRow(y, 23, t("Undo erase") + " (" + String(meshRadio.undoSeconds()) + t(" s") + ")", focus, accent, accentDeep);
      continue;
    }
    if(i == NodesErase) {
      unsigned n = meshRadio.erasableContacts();
      buttonRow(y, 23, !n ? t("Nothing to erase") : deleteArmed ? t("Sure? OK again")
                                                                : t("Erase all but favourites") + " (" + String(n) + ")",
                focus, bad, badDeep, n);
      continue;
    }
    settingRow(y, 23, t("Show my contact QR"), focus);
  }
  bool undo = meshRadio.undoSeconds();
  String hint = row == NodesMyQr        ? t("Others add this node by scanning it")
                : row == NodesFavourite ? t("Listed first, starred; never replaced or erased")
                : row == NodesTelemetry ? t("What ") + String(nodesMenuPeer()->name) + t(" may request; position at your precision")
                : row == NodesMap       ? t("Centres the map on ") + String(nodesMenuPeer()->name)
                : undo                  ? t("Puts the erased nodes back; for a minute")
                                        : t("Favourites and chats stay; adverts add the others again");
  text(10, 207, fit(hint, 300, small), textSubtle, small);
  if(row == NodesErase && undo) footer({{"OK", t("Undo")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == NodesErase) footer({{"OK", deleteArmed ? t("Erase") : t("Confirm...")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == NodesFavourite) footer({{"OK", t("On/off")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == NodesTelemetry) footer({{"<>", t("Change")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else footer({{"OK", t("Show")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
bool nodesMenuBack() {
  if(!nodesQr) return false;
  nodesQr = false;
  dirty = true;
  return true;
} // BACK first closes the QR code
void nodesMenuStatus(JsonDocument& d) {
  NodesMenuRow row = nodesMenuRow(selected);
  d["menu_row"] = row == NodesErase ? "erase" : row == NodesTelemetry ? "telemetry"
                                              : row == NodesFavourite ? "favourite"
                                              : row == NodesMap       ? "map"
                                                                      : "qr";
  if(Peer* p = nodesMenuPeer()) {
    d["menu_telemetry"] = p->telemetry;
    d["menu_favourite"] = p->favourite;
  }
  d["menu_qr"] = nodesQr;
  d["contacts"] = meshRadio.peerCount;
  d["undo"] = meshRadio.undoSeconds();
}
void nodesMenuKey(int key) {
  if(nodesQr) {
    if(key == Enter || key == KeyHold) nodesQr = false;
    return;
  }
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, nodesMenuRows(), key);
    deleteArmed = false;
    return;
  }
  NodesMenuRow row = nodesMenuRow(selected);
  bool arrow = key == KeyLeft || key == KeyRight;
  if(row == NodesFavourite && (arrow || key == Enter || key == KeyHold)) { // OK (or an arrow) flips the switch
    deleteArmed = false;
    Peer* p = nodesMenuPeer();
    bool on = !p->favourite;
    if(!meshRadio.setFavourite(p->id, on)) notice(t("Favourite not saved"), bad);
    else notice(on ? t("Favourite: listed first") : t("No longer a favourite"), ok);
    return;
  }
  if(row == NodesTelemetry && !arrow) return; // only the arrows change it
  if(row == NodesTelemetry) {
    deleteArmed = false;
    Peer* p = nodesMenuPeer();
    uint8_t bits = stepTelemetry(p->telemetry, key == KeyLeft ? -1 : 1);
    if(!meshRadio.setTelemetry(p->id, bits)) notice(t("Telemetry not saved"), bad);
    return;
  }
  if(key != Enter && key != KeyHold) return;
  if(row == NodesMyQr) {
    deleteArmed = false;
    nodesQr = true;
    return;
  }
  if(row == NodesMap) {
    Peer* p = nodesMenuPeer();
    maps.follow = false;
    maps.center(p->latitude, p->longitude);
    change(Map);
    return;
  }
  if(meshRadio.undoSeconds()) {
    deleteArmed = false;
    int n = meshRadio.undoErase();
    notice(n < 0 ? String(t("Too late to undo")) : t("Nodes restored: ") + String(n), n < 0 ? warn : ok);
    return;
  }
  unsigned erasable = meshRadio.erasableContacts();
  if(!erasable) {
    notice(t("Nothing to erase"), graphicMuted);
    return;
  }
  if(!deleteArmed) {
    deleteArmed = true;
    notice(t("OK again: erase ") + count(erasable, "node", "nodes"), warn);
    return;
  }
  deleteArmed = false;
  unsigned kept, n = meshRadio.removeAllContacts(kept);
  nodesMenuFrom = Nodes; // a kind's list or a card of a node erased would be empty
  nodesMenuNode = 0;
  String done = t("Nodes erased: ") + String(n) + (kept ? t(", kept (favourites, chats, sending): ") + String(kept) : String());
  notice(meshRadio.undoSeconds() ? done + t("; OK undoes") : done, kept ? warn : ok);
}
