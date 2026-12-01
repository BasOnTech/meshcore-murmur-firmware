// Nodes (included by Ui.cpp): the menu of node kinds, a kind's node list, a node's card with its actions and the "Play" menu.
const Icon kindIcons[NodeKinds] = {IcPerson, IcTower, IcHash, IcSensor, IcMesh};
// A kind's colour: its type's (typeColor), muted for the unknown types.
uint16_t kindHue(uint8_t kind) {
  const uint8_t types[] = {1, 2, 3, 4};
  return kind < KindOther ? typeColor(types[kind]) : iconMuted;
}
// The icon of a kind in its colour; hole: the colour behind it.
void kindIcon(int cx, int cy, int s, uint8_t kind, uint16_t hole) { icon(kindIcons[kind], cx, cy, s, kindHue(kind), hole); }
// The menu: a row per kind with its nodes and the ones heard in the last 30 minutes; under it the contacts kept.
void drawNodes() {
  unsigned total[NodeKinds] = {}, near[NodeKinds] = {};
  uint32_t now = millis();
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    auto& p = meshRadio.peers[i];
    uint8_t k = nodeKindOf(p.type);
    total[k]++;
    if(p.heard && now - p.seen < 1800000) near[k]++;
  }
  for(int i = 0; i < NodeKinds; i++)
    menuRow(24 + i * tileRowH, i, kindIcons[i], kindHue(i), nodeKindName(i),
            total[i] ? count(total[i], "node", "nodes") + " · " + String(near[i]) + t(" near") : t("None yet"));
  textCenter(160, 24 + NodeKinds * tileRowH + 22, String(meshRadio.peerCount) + " / " + String(MAX_CONTACTS) + t(" contacts kept"), textMuted, small);
  footer({{"OK", t("Open")}, {"MNU", t("Menu")}, {tr("hold GPS"), t("Announce")}});
}
// A kind's nodes (nodeKind), most recently heard first.
void drawNodeList() {
  sortNodes();
  if(!nodeTotal) {
    kindIcon(160, 92, 16, nodeKind, surfacePage);
    const char* none[] = {tr("No users heard yet"), tr("No repeaters heard yet"), tr("No rooms heard yet"), tr("No sensors heard yet"), tr("No other nodes heard yet")};
    textCenter(160, 136, none[nodeKind], textPrimary);
    textCenter(160, 154, t("Hold GPS to send your announcement"), textMuted, small);
  }
  int first = max(0, selected - 3);
  uint32_t now = millis();
  for(unsigned i = first; i < nodeTotal && i < unsigned(first + 4); i++) {
    auto& p = meshRadio.peers[nodeOrder[i]];
    int y = 24 + (i - first) * 48;
    bool focus = selected == int(i);
    listRow(y, 45, focus);
    target(8, y, 304, 45, i);
    kindIcon(30, y + 22, 9, nodeKind, focus ? surfaceFocus : surfacePage);
    String age = p.heard ? ago(now - p.seen) : t("saved");
    textRight(306, y + 18, age, p.heard && now - p.seen < 1800000 ? ok : textMuted, small);
    if(p.heard) bars(286 - measure(age, small), y + 18, snrLevel(p.snr), ok);
    text(56, y + 18, fit(p.name, 200 - measure(age, small), bold), textPrimary, bold);
    float metres, bearing;
    // The list is of one kind; only "Other" mixes types, so its rows give the type number.
    String detail = (nodeKind == KindOther ? t("Type ") + String(p.type) + " · " : String()) + pathText(p);
    if(p.heard) detail += " · " + String(int(p.rssi)) + " dBm";
    if(distanceTo(p, metres, bearing)) detail += " · " + distanceText(metres, bearing);
    else if(p.position) detail += " · GPS";
    text(56, y + 36, fit(detail, 250, small), textMuted, small);
  }
  scrollbar(first, 4, nodeTotal, 24, 190);
  footer({{"OK", t("Details")}, {"P", t("On map")}, {"MNU", t("Menu")}, {"BACK", t("Nodes")}});
}
enum NodeAction { ActWrite,
                  ActMap,
                  ActResetPath,
                  ActForget,
                  ActServer,
                  ActTrace,
                  ActPlay };
// A room's posts open as its chat; a repeater or room has its server page, a chat node behind repeaters a trace.
// A chat node can be invited to a game ("Play": chess, checkers, sea battle).
unsigned nodeActions(const Peer& p, NodeAction* out) {
  unsigned n = 0;
  if(p.type == 1 || p.type == 3) out[n++] = ActWrite;
  if(p.type == 1) out[n++] = ActPlay;
  if(p.type == 2 || p.type == 3) out[n++] = ActServer;
  else if(remote::traceable(p.id)) out[n++] = ActTrace;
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
    panel(48, y, 224, 32, focus ? surfaceCard : surfaceFocus, radiusRow);
    if(focus) ring(48, y, 224, 32, radiusRow);
    g().fillRoundRect(54, y + 5, 22, 22, radiusWell, surfaceWell);
    icon(icons[i], 65, y + 16, 6, focus ? accent : iconMuted, surfaceWell);
    text(84, y + 14, names[i], textPrimary, bold);
    text(84, y + 26, fit(about[i], 180, small), textMuted, small);
  }
  footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", t("Close")}});
}
void drawNode() {
  Peer* p = focusedPeer();
  if(!p) {
    textCenter(160, 110, t("Node was removed"), textMuted);
    footer({{"BACK", nodeKindName(nodeKind)}});
    return;
  }
  auto& d = g();
  kindIcon(36, 50, 13, nodeKindOf(p->type), surfacePage);
  text(66, 48, fit(p->name, 240, big), textPrimary, big);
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
  const String names[] = {p->type == 3 ? t("Room") : t("Message"), t("On map"), t("Reset path"), deleteArmed ? t("Sure?") : t("Forget"), t("Manage"), t("Trace"), t("Play")};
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
  footer({{"<>", t("Action")}, {"OK", t("Run")}, {"BACK", nodeKindName(nodeKind)}});
  if(playMenu) drawPlayMenu(*p);
}
void openPick(Page p, uint64_t peer); // UiDuel.inc
void openRemote(); // UiRemote.inc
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
// The Nodes menu opens a kind's list. The list and a node's card: P shows the node on the map, the arrows pick a card's
// action, OK opens or runs it.
bool nodesKey(int key) {
  if(page == Nodes) {
    if(key != Enter && key != KeyHold) return false;
    nodeKind = constrain(selected, 0, NodeKinds - 1);
    change(NodeList);
    return true;
  }
  if(key == 'p' || key == 'P') {
    if(Peer* p = focusedPeer()) {
      if(p->position) {
        maps.follow = false;
        maps.center(p->latitude, p->longitude);
        change(Map);
      } else notice(t("This node has not shared GPS"), warn);
    }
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
enum NodesMenuRow { NodesMyQr,
                    NodesErase };
const int nodesMenuRows = 2;
bool nodesQr = false; // the contact QR fills the page; BACK or OK closes it
Page nodesMenuFrom = Nodes;
int drawQr(const String& text, int x0, int y0); // UiChannels.inc: the code on white, its side in pixels (0: too long)
String ownContactLink() { return channels::contactLink(config.name, meshRadio.publicKeyText()); }
void openNodesMenu() {
  nodesMenuFrom = page;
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
  selected = constrain(selected, 0, nodesMenuRows - 1);
  for(int i = 0; i < nodesMenuRows; i++) {
    int y = 25 + i * 25 + (i == NodesErase ? buttonGap : 0);
    bool focus = selected == i;
    target(8, y, 304, 23, i);
    if(i == NodesErase && meshRadio.undoSeconds()) {
      panel(8, y, 304, 23, focus ? accent : accentDeep, radiusRowCompact);
      textCenter(160, y + 16, t("Undo erase") + " (" + String(meshRadio.undoSeconds()) + t(" s") + ")", focus ? onFill : textPrimary, bold);
      continue;
    }
    if(i == NodesErase) {
      unsigned n = meshRadio.peerCount;
      panel(8, y, 304, 23, n ? (focus ? bad : badDeep) : surfaceCard, radiusRowCompact);
      if(focus && !n) ring(8, y, 304, 23, radiusRowCompact, border);
      textCenter(160, y + 16, !n ? t("No nodes") : deleteArmed ? t("Sure? OK again")
                                                               : t("Erase all nodes") + " (" + String(n) + ")",
                 n ? (focus ? onFill : textPrimary) : textMuted, bold);
      continue;
    }
    listRow(y, 23, focus);
    text(24, y + 16, t("Show my contact QR"), focus ? textPrimary : textMuted);
  }
  bool undo = meshRadio.undoSeconds();
  text(10, 207, fit(selected == NodesMyQr ? t("Others add this node by scanning it") : undo ? t("Puts the erased nodes back; for a minute") : t("Adverts add them again; chats keep their messages"), 300, small), textSubtle, small);
  if(selected == NodesErase && undo) footer({{"OK", t("Undo")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(selected == NodesErase) footer({{"OK", deleteArmed ? t("Erase") : t("Confirm...")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else footer({{"OK", t("Show")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
bool nodesMenuBack() {
  if(!nodesQr) return false;
  nodesQr = false;
  dirty = true;
  return true;
} // BACK first closes the QR code
void nodesMenuStatus(JsonDocument& d) {
  d["menu_row"] = selected == NodesErase ? "erase" : "qr";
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
    selected = (selected + 1) % nodesMenuRows;
    deleteArmed = false;
    return;
  }
  if(key != Enter && key != KeyHold) return;
  if(selected == NodesMyQr) {
    deleteArmed = false;
    nodesQr = true;
    return;
  }
  if(meshRadio.undoSeconds()) {
    deleteArmed = false;
    int n = meshRadio.undoErase();
    notice(n < 0 ? String(t("Too late to undo")) : t("Nodes restored: ") + String(n), n < 0 ? warn : ok);
    return;
  }
  if(!meshRadio.peerCount) {
    notice(t("No nodes"), graphicMuted);
    return;
  }
  if(!deleteArmed) {
    deleteArmed = true;
    notice(t("OK again: erase all nodes"), warn);
    return;
  }
  deleteArmed = false;
  unsigned kept, n = meshRadio.removeAllContacts(kept);
  nodesMenuFrom = Nodes; // a kind's list or a card of a node erased would be empty
  String done = t("Nodes erased: ") + String(n) + (kept ? t(", kept while sending: ") + String(kept) : String());
  notice(meshRadio.undoSeconds() ? done + t("; OK undoes") : done, kept ? warn : ok);
}
