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
  buttonRow(179, 25, label, true, accent, surfaceCard, a != UpdateNone);
  target(8, 179, 304, 25, 0);
  if(offer) textCenter(160, 215, t("Updating is at your own risk"), warn, small);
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
  if(key != Enter) return false;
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
    if(page == Home || page == UpdateView) dirty = true;
  }
  if(updater::state() == updater::Loading && page == UpdateView && !locked) lastInput = now; // the screen stays on
}
