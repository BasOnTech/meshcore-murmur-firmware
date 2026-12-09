// List picker (included by Ui.cpp after UiSettings.inc and UiChannels.inc): a long choice opened with OK instead of
// stepping through it with <>. The radio preset and the default region (Radio), a channel's region (its card and
// the chat settings), the time zone (Screen & device), and the nodes with a position, nearest the map's centre first (MNU on the map). ^v choose, OK takes it, BACK closes; leaving the page closes it too (change()). It borrows
// `selected`, so touch picks a row as on any list, and gives the page its row back.
const int PickMax = 64;
struct Pick {
  PickKind kind;
  String title;
  int count = 0, current = -1, back = 0;
  String names[PickMax], details[PickMax], values[PickMax];
  int16_t index[PickMax]; // a preset's place in radiopresets::list, a node's in meshRadio.peers
} pick;
const char* const PickType = "\x01type"; // the last row of a region list: type one
void pickAdd(const String& name, const String& detail, const String& value, int16_t i = -1) {
  if(pick.count >= PickMax) return;
  pick.names[pick.count] = name;
  pick.details[pick.count] = detail;
  pick.values[pick.count] = value;
  pick.index[pick.count++] = i;
}
// The regions to offer: the default (and None for a channel), those found at neighbouring repeaters, the current one
// when it is neither, then "Type a region".
void pickRegions(const String& now, bool channel) {
  pickAdd(channel ? channelRegionText("") : String(t("None")), channel ? t("Repeaters' default") : t("Floods without a region"), "");
  if(channel) pickAdd(t("None"), t("Not scoped"), regions::Unscoped);
  bool listed = !now.length() || (channel && now == regions::Unscoped);
  for(unsigned i = 0; i < regions::search.count; i++) {
    String r = regions::search.found[i].name;
    pickAdd(r, t("Found nearby"), r);
    listed = listed || r == now;
  }
  if(!listed) pickAdd(now, t("Current"), now);
  for(int i = 0; i < pick.count; i++)
    if(pick.values[i] == now) pick.current = i;
  pickAdd(t("Type a region..."), regions::search.count ? String() : String(t("None found yet")), PickType);
}
void openPick(PickKind kind) {
  presetAfterArea = PresetNormal; // a list left by another key (HOME...) must not save a later one; set by the caller
  pick.kind = kind;
  pick.count = 0;
  pick.current = -1;
  if(kind == PickPreset) {
    pick.title = t("Radio preset");
    int now = radiopresets::match(draft);
    pickAdd(t("Custom"), t("Type your own values"), "", -1); // first: any region, the list or not
    if(now < 0) pick.current = 0;
    for(int i = 0; i < radiopresets::Count; i++) {
      if(!radiopresets::usable(draft, i)) continue;
      auto& p = radiopresets::list[i];
      if(i == now) pick.current = pick.count;
      pickAdd(p.name, String(p.frequency, 3) + " · SF" + String(p.sf) + " · BW" + String(p.bandwidth, p.bandwidth == int(p.bandwidth) ? 0 : 1), "", i);
    }
  } else if(kind == PickNode) {
    pick.title = t("Nodes on the map");
    // Nearest the map's centre first; kilometres on the flat (enough to sort and to read).
    static uint16_t order[MAX_CONTACTS];
    static float km[MAX_CONTACTS];
    int n = 0;
    float k = cosf(maps.latitude * float(M_PI) / 180);
    for(unsigned i = 0; i < meshRadio.peerCount; i++) {
      auto& p = meshRadio.peers[i];
      if(!p.position) continue;
      float dx = (p.longitude - maps.longitude) * k, dy = p.latitude - maps.latitude;
      km[i] = sqrtf(dx * dx + dy * dy) * 111.2f;
      order[n++] = i;
    }
    if(!n) {
      notice(t("No nodes with a position"), graphicMuted);
      return;
    }
    std::sort(order, order + n, [](uint16_t a, uint16_t b) { return km[a] < km[b]; });
    uint32_t now = millis();
    for(int j = 0; j < n && j < PickMax; j++) {
      auto& p = meshRadio.peers[order[j]];
      float d = km[order[j]];
      String far = d < 1 ? String(int(d * 1000)) + t(" m") : String(d, d < 10 ? 1 : 0) + t(" km");
      if(p.id == mapFocus) pick.current = pick.count;
      pickAdd(p.name, far + " · " + (p.heard ? ago(now - p.seen) : String(t("saved"))), "", order[j]);
    }
  } else if(kind == PickZone) { // Fixed first, then west to east, each with its offset now
    pick.title = t("Time zone");
    time_t now = time(nullptr);
    for(int k = 0; k < zones::Count; k++) {
      uint8_t z = zones::order[k];
      int o = zones::offsetAt(z, draft.utcOffset, now), m = abs(o);
      char b[16];
      snprintf(b, sizeof b, "UTC%c%02d:%02d", o < 0 ? '-' : '+', m / 60, m % 60);
      if(z == draft.zone) pick.current = pick.count;
      pickAdd(trText(zones::list[z].name), b, "", z);
    }
  } else if(kind == PickRegion) {
    pick.title = t("Region of our floods");
    pickRegions(draft.region, false);
  } else {
    const channels::Channel* c = meshRadio.channel(focusChannel);
    if(!c) return;
    pick.title = t("Region of ") + String(c->name);
    pickRegions(c->region, true);
  }
  pick.back = selected;
  selected = max(0, pick.current);
  pickOpen = true;
}
void closePick() {
  pickOpen = false;
  selected = pick.back;
  dirty = true;
}
void drawPick() {
  selected = constrain(selected, 0, pick.count - 1);
  text(10, 38, fit(pick.title, 300, bold), textPrimary, bold);
  const int shown = 6, rowH = 26;
  int first = constrain(selected - shown / 2, 0, max(0, pick.count - shown));
  for(int i = first; i < pick.count && i < first + shown; i++) {
    int y = 46 + (i - first) * rowH;
    bool focus = selected == i;
    listRow(y, rowH - 2, focus);
    target(8, y, 304, rowH - 2, i);
    if(i == pick.current) g().fillCircle(17, y + 12, 3, accent);
    text(26, y + 17, fit(pick.names[i], 150, focus ? bold : body), focus ? textPrimary : textMuted, focus ? bold : body);
    if(pick.details[i].length()) textRight(300, y + 16, fit(pick.details[i], 120, small), textSubtle, small);
  }
  scrollbar(first, shown, pick.count, 46, shown * rowH - 2);
  footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
void presetAfterAreaDone(int chosen); // UiSettings.inc
void pickChoose(int i) {
  String value = pick.values[i];
  PickKind kind = pick.kind;
  closePick();
  if(kind == PickPreset && presetAfterArea != PresetNormal && pick.index[i] >= 0) { // right after a country: saved now
    presetAfterAreaDone(pick.index[i]);
    return;
  }
  presetAfterArea = PresetNormal; // Custom after a country: typed on the Radio page and saved there
  if(kind == PickPreset) { // saved with the other radio settings (Save)
    if(pick.index[i] >= 0) radiopresets::apply(draft, pick.index[i]);
    else { // Custom: type the frequency, then step BW, SF and CR
      draft.preset[0] = 0;
      selected = RowFreq;
      freqEditStart();
    }
    return;
  }
  if(kind == PickZone) { // saved with the other settings (Save)
    draft.zone = pick.index[i];
    return;
  }
  if(kind == PickNode) { // centre the map on it, ring it and show its name
    auto& p = meshRadio.peers[pick.index[i]];
    maps.follow = false;
    maps.center(p.latitude, p.longitude);
    mapFocus = p.id;
    return;
  }
  if(value == PickType) { // the region editor of the Radio page, the card or the chat settings
    if(kind == PickRegion) edit = draft.region;
    else {
      const channels::Channel* c = meshRadio.channel(focusChannel);
      String now = c ? String(c->region) : String();
      edit = now == regions::Unscoped ? String() : now;
    }
    editing = true;
    return;
  }
  if(kind == PickRegion) strlcpy(draft.region, value.c_str(), sizeof draft.region); // saved with Save
  else saveChannelRegion(value);
}
bool pickKey(int key) {
  if(!pickOpen) return false;
  if(key == KeyBack) {
    closePick();
    if(presetAfterArea != PresetNormal) presetAfterAreaDone(-1); // the country's usual preset stays
  }
  else if(key == KeyUp || key == KeyDown) selected = listMove(selected, pick.count, key);
  else if(key == Enter || key == KeyHold) pickChoose(constrain(selected, 0, pick.count - 1));
  return true; // other keys wait until the list is closed
}
