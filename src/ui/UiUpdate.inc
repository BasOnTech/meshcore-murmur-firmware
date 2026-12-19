// Firmware update (included by Ui.cpp): the release on the site, what an update needs and the button that starts it
// (net/Updater.h). Opened from its row on Home, shown while a newer firmware is known, and from Settings.
enum UpdateAction { UpdateNone,
                    UpdateCheck,
                    UpdateWifi,
                    UpdateInstall };
UpdateAction updateAction() {
  if(updater::state() != updater::Idle || config.role != RoleNormal) return UpdateNone;
  if(!updater::wifi().ok) return internet.online() ? UpdateNone : UpdateWifi; // online: only the clock is missing
  return !updater::available() ? UpdateCheck : updater::ready() ? UpdateInstall
                                                                : UpdateNone;
}
// What's new: the changes of every version after this one (net/ReleaseNotes.h), as rows of 16 px. `selected` is the
// first row shown. The rows point into the list and are laid out again when the updater reports a change.
struct ChangeRow {
  uint16_t at;
  uint8_t bytes;
  char kind; // '#' version, '+' '*' '>' a change (its first row), ' ' its next rows, 'h' the heading of a kind, 0 a gap
};
constexpr int ChangeRows = 12;
std::vector<ChangeRow> changeRows;
unsigned changeRowsOf = ~0u;
void layChanges() {
  if(changeRowsOf == updater::changes()) return;
  changeRowsOf = updater::changes();
  changeRows.clear();
  const char* list = updater::changeList();
  char group = 0;
  for(const char* p = list; *p;) {
    const char* end = strchr(p, '\n');
    if(!end) break;
    char kind = *p;
    if(end - p > 2 && p[1] == ' ' && strchr("#+*>", kind)) {
      String line;
      line.concat(p + 2, end - p - 2);
      uint16_t at = p + 2 - list;
      if(kind == '#') {
        if(!changeRows.empty()) changeRows.push_back({0, 0, 0});
        changeRows.push_back({at, uint8_t(min<size_t>(line.length(), 40)), '#'});
      } else {
        if(kind != group) changeRows.push_back({uint16_t(p - list), 1, 'h'});
        String rows[6];
        unsigned n = wrap(line, rows, 6, 284);
        for(unsigned i = 0; i < n; i++) {
          changeRows.push_back({at, uint8_t(rows[i].length()), i ? ' ' : kind});
          at += rows[i].length();
        }
      }
      group = kind;
    }
    p = end + 1;
  }
}
int changesLast() { return max(0, int(changeRows.size()) - ChangeRows); } // the furthest first row
void drawChanges() {
  layChanges();
  if(changeRows.empty()) {
    bool checking = updater::state() == updater::Checking;
    textCenter(160, 112, checking ? t("Checking...") : t("The list of changes was not downloaded"), textMuted);
    if(checking || !updater::wifi().ok) footer({{"BACK", t("Back")}});
    else footer({{"OK", t("Try again")}, {"BACK", t("Back")}});
    return;
  }
  selected = constrain(selected, 0, changesLast());
  const char* list = updater::changeList();
  for(int i = 0; i < ChangeRows && selected + i < int(changeRows.size()); i++) {
    const ChangeRow& r = changeRows[selected + i];
    int y = 37 + i * 16;
    String s;
    s.concat(list + r.at, r.bytes);
    if(r.kind == '#') { // "1.13.0 2026-12-16"
      int gap = s.indexOf(' ');
      text(10, y, t("Firmware ") + (gap < 0 ? s : s.substring(0, gap)), accent, bold);
      if(gap > 0) textRight(308, y, s.substring(gap + 1), textMuted, small);
    } else if(r.kind == 'h') {
      text(10, y, s[0] == '+' ? t("New") : s[0] == '*' ? t("Fixed")
                                                       : t("Faster"),
           textMuted, small);
    } else if(r.kind) {
      if(r.kind != ' ') g().fillCircle(14, y - 4, 2, r.kind == '+' ? ok : r.kind == '*' ? warn
                                                                                        : info);
      text(24, y, s, textPrimary);
    }
  }
  scrollbar(selected, ChangeRows, changeRows.size(), 25, 190);
  if(changesLast()) footer({{"^v", t("Scroll")}, {"<>", t("Page")}, {"BACK", t("Back")}});
  else footer({{"BACK", t("Back")}});
}
bool changesKey(int key) {
  layChanges();
  int by = key == KeyRight ? ChangeRows - 1 : key == KeyLeft ? 1 - ChangeRows
                                                             : 0;
  if(key == KeyUp || key == KeyDown) selected = listMoveClamped(selected, changesLast() + 1, key);
  else if(by) selected = constrain(selected + by, 0, changesLast());
  else if(key == Enter) {
    if(changeRows.empty() && updater::state() == updater::Idle && updater::wifi().ok && !updater::check()) notice(t("Wi-Fi is busy, try again"), warn);
  } else return false;
  dirty = true;
  return true;
}
void drawUpdate() {
  auto state = updater::state();
  bool offer = updater::available(), loading = state == updater::Loading || state == updater::Restarting;
  String installed = String(MESHMM_VERSION) + t(" · build ") + MESHMM_BUILD_TEXT;
  panel(8, 25, 304, 46, surfaceCard, radiusCard);
  icon(IcUpdate, 30, 48, 10, offer ? ok : iconMuted, surfaceCard);
  if(offer) {
    text(52, 45, fit(t("Firmware ") + updater::version() + t(" · build ") + String(updater::build()), 254, bold), textPrimary, bold);
    text(52, 62, fit(t("Installed: ") + installed, 254, small), textMuted, small);
  } else {
    text(52, 45, fit(installed, 254, bold), textPrimary, bold);
    uint32_t at = updater::checkedAt();
    text(52, 62, state == updater::Checking ? t("Checking...") : at ? t("No newer firmware · checked ") + ago(millis() - at)
                                                                    : t("Not checked since the start"),
         textMuted, small);
  }
  // What an update needs, each with its state.
  const updater::Check checks[] = {updater::wifi(), updater::space(), updater::power()};
  const String names[] = {"Wi-Fi", t("Free space"), t("Battery")};
  for(int i = 0; i < 3; i++) {
    int y = 78 + i * 24;
    panel(8, y, 304, 21, surfaceCard, radiusRowCompact);
    g().fillCircle(22, y + 10, 4, checks[i].ok ? ok : warn);
    text(36, rowBaseline(y, 21), names[i], textPrimary);
    textRight(304, rowBaseline(y, 21), fit(checks[i].detail, 180), checks[i].ok ? textMuted : warn);
  }
  if(loading) {
    unsigned pc = updater::percent();
    bool done = state == updater::Restarting;
    text(10, 168, done ? t("Installed, restarting...") : t("Downloading and installing"), textPrimary);
    textRight(310, 168, String(pc) + "%", textPrimary, bold);
    g().fillRoundRect(8, 177, 304, 10, radiusBar, surfaceWell);
    if(pc) g().fillRoundRect(8, 177, max(6, int(304 * pc / 100)), 10, radiusBar, done ? ok : accent);
    textCenter(160, 206, t("Keep the board on"), textMuted, small);
    if(done) footer({});
    else footer({{"BACK", t("Cancel")}});
    return;
  }
  UpdateAction a = updateAction();
  String why = updater::error();
  bool trouble = why.length() || updater::wentBack();
  if(!why.length()) why = updater::wentBack() ? t("The last update did not start: the old firmware is back")
                          : offer             ? t("Settings, keys and chats stay. The board restarts.")
                                              : t("Checked once a day while Wi-Fi is online");
  textCenter(160, 166, fit(why, 300, small), trouble ? warn : textMuted, small);
  String label = a == UpdateInstall ? t("Install the update") : a == UpdateCheck           ? t("Check now")
                                                              : a == UpdateWifi            ? t("Connect to Wi-Fi")
                                                              : state == updater::Checking ? t("Checking...")
                                                                                           : t("Not ready yet");
  if(offer) { // two buttons: install (selected 0) and what is new (1)
    selected = constrain(selected, 0, 1);
    buttonRow(179, 25, label, !selected, accent, accentDeep, a != UpdateNone, 8, 149);
    buttonRow(179, 25, t("What's new"), selected, accent, accentDeep, true, 163, 149);
    target(8, 179, 149, 25, 0);
    target(163, 179, 149, 25, 1);
    textCenter(160, 215, t("Updating is at your own risk"), warn, small);
    if(selected || a != UpdateNone) footer({{"<>", t("Choose")}, {"OK", selected ? t("Open") : a == UpdateInstall ? t("Install")
                                                                                                                  : t("Connect")},
                                            {"BACK", t("Back")}});
    else footer({{"<>", t("Choose")}, {"BACK", t("Back")}});
    return;
  }
  buttonRow(179, 25, label, true, accent, surfaceCard, a != UpdateNone);
  target(8, 179, 304, 25, 0);
  if(a != UpdateNone) footer({{"OK", label}, {"BACK", t("Back")}});
  else footer({{"BACK", t("Back")}});
}
// While an update loads the page keeps every key: the restart at its end would interrupt whatever else was opened.
bool updateKey(int key) {
  if(updater::state() == updater::Loading || updater::state() == updater::Restarting) {
    if(key == KeyBack) updater::cancel();
    else if(updater::state() == updater::Loading) notice(t("Updating: BACK cancels"), warn);
    return true;
  }
  if(updater::available() && (key == KeyLeft || key == KeyRight)) {
    selected = key == KeyRight;
    dirty = true;
    return true;
  }
  if(key != Enter) return false;
  if(updater::available() && selected == 1) {
    change(ChangesView);
    return true;
  }
  UpdateAction a = updateAction();
  if(a == UpdateWifi) change(NetList);
  else if((a == UpdateCheck && !updater::check()) || (a == UpdateInstall && !updater::start())) notice(t("Wi-Fi is busy, try again"), warn);
  return true;
}
// Each uiTick: Home's update row comes and goes, and the selection stays on its app; the page follows the download.
void updateTick(uint32_t now) {
  static unsigned seen = 0;
  if(updater::available() != updateRow) {
    updateRow = !updateRow;
    int by = updateRow ? 1 : -1;
    homeSelected = max(0, homeSelected + by);
    if(page == Home) selected = max(0, selected + by);
    dirty = true;
  }
  if(updater::changes() != seen) {
    seen = updater::changes();
    if(page == Home || page == UpdateView || page == ChangesView) dirty = true;
  }
  if(updater::state() == updater::Loading && page == UpdateView && !locked) lastInput = now; // the screen stays on
}
