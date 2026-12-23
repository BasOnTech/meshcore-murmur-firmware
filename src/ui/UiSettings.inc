// Settings (included by Ui.cpp): the settings menu, the Radio and Screen & device editors and turning off.
const int settingsCount = 8; // Navigation, Module health and Keys & help are on Home: tools, not settings
// Power off (Power.cpp): the M9 has no button on a GPIO, RESET or the power switch turns it on.
String powerOnHint() { return t("To turn on: RESET or the power switch"); }
bool farewell = false; // the board is about to turn off: the last frame
void drawOff() {
  panel(30, 62, 260, 116, surfaceCard, radiusDialog);
  icon(IcPower, 160, 96, 14, farewell ? iconMuted : warn, surfaceCard);
  textCenter(160, 138, farewell ? t("Device is off") : t("Turning off..."), textPrimary, bold);
  textCenter(160, 160, powerOnHint(), textMuted, small);
}
uint32_t powerArmed = 0; // the first OK on "Turn off" arms it for 5 s
uint32_t discardArmed = 0; // the first BACK on an unsaved Radio or Display draft arms discarding it for 5 s
void drawSettings() {
  Icon icons[] = {IcRadio, IcScreen, IcPin, IcWifi, IcPin, IcTower, IcUpdate, IcPower};
  uint16_t hues[] = {accent, info, warn, info, ok, secondary, updater::available() ? ok : iconMuted, bad};
  String names[] = {t("Radio"), t("Screen & device"), "GPS", t("Connections"), t("Saved maps"), t("Device mode"), t("Firmware info"), t("Turn off")};
  String details[] = {String(config.frequency, 3) + t(" MHz · SF") + String(config.sf) + " · " + String(config.power) + " dBm",
                      t("Brightness ") + String(config.brightness) + " · " + langNames[config.lang < LangCount ? config.lang : 0],
                      flag(config.gps) + " · " + (config.posAdvert ? t("position in adverts") : t("no position in adverts")) + (config.posPrecision ? " · " + precisionText(config.posPrecision) : String()),
                      "Wi-Fi " + flag(portalActive()) + " · BLE " + flag(bleActive()),
                      maps.title.length() ? maps.title + " · " + count(maps.tileCount, "tile", "tiles") : t("No maps"), config.role == RoleRepeater ? t("MeshCore repeater") : config.role == RoleRoom ? t("MeshCore room server")
                                                                                                                                                                                                       : t("Normal: chats, maps, radar"),
                      updater::available() ? updater::version() + t(" · update available") : String(MESHMM_VERSION),
                      powerArmed && millis() - powerArmed <= 5000 ? t("OK again") : t("OK twice")}; // how to turn on: on the off screen
  const int shown = 7; // menu rows as on home, from under the status bar to the footer
  int first = menuFirst(settingsCount, shown);
  for(int i = first; i < settingsCount && i < first + shown; i++) menuRow(24 + (i - first) * tileRowH, i, icons[i], hues[i], names[i], details[i]);
  scrollbar(first, shown, settingsCount, 24, shown * tileRowH - 1);
  footer({{"OK", t("Open")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
// Screen & device and GPS edit the fields 0-21 below (one draft of the config, saved whole): a row of either page
// is a field number. GPS: the receiver, our position in adverts and its precision (mesh/Position.h).
const int8_t displayFields[] = {0, 1, 21, 17, 2, 3, 4, 6, 18, 20, 19, 7, 8, 9, 10, 11, 12, 13, 16}, gpsFields[] = {5, 14, 15};
int field(int row) {
  if(page == GpsSettings) return row >= 0 && row < 3 ? gpsFields[row] : -1;
  return row >= 0 && row < int(sizeof displayFields) ? displayFields[row] : -1;
}
// Radio: the name, the radio area, the preset, 8 values, the region, its search, the previous profile and the
// airtime; Screen & device: 19 values; GPS: 3; then Save.
int settingRows() { return page == Radio ? 16 : page == GpsSettings ? 4
                                                                    : int(sizeof displayFields) + 1; }
// Radio row 0: the device name, the name the mesh sees in our adverts (OK types it). Row 1: the radio area
// (mesh/RadioArea.h), which limits the rows below it; OK opens its list (drawAreaPick), saved at once. Row 2: the
// regional preset (RadioPresets.h); OK lists them (UiPick.inc); a preset sets frequency, BW, SF, CR and the path
// hash it gives. Row 3: the frequency; OK types it (Custom in the preset list starts there), <> steps 1 kHz.
// Rows 11 and 12: the default region of our floods (OK lists the regions found and "Type a region") and the search;
// row 13: the profile before the last change of frequency, BW, SF or CR (OK returns to it), or during a test of a
// network profile (radio try from the page) the test (OK keeps it; a restart returns the saved one).
// Row 14: the airtime of the last hour (mesh/Airtime.h), read only.
const int RowName = 0, RowArea = 1, RowPreset = 2, RowFreq = 3, RowBw = 4, RowSf = 5, RowCr = 6, RowPower = 7, RowHops = 8, RowRelay = 9, RowHash = 10, RowRegion = 11, RowFind = 12, RowPrev = 13, RowAir = 14;
String profileText(const RadioProfile& r) { return String(r.frequency, 3) + " SF" + String(r.sf) + " BW" + String(r.bandwidth, 1) + " CR" + String(r.cr); }
String regionSearchText() {
  auto& s = regions::search;
  if(regions::searching()) return t("Searching: ") + count(s.repeaters, "repeater", "repeaters");
  return s.state == regions::Search::Done ? count(s.count, "region", "regions") : t("OK: start");
}
String regionsFound() {
  String n;
  for(unsigned i = 0; i < regions::search.count; i++) n += String(i ? ", " : "") + regions::search.found[i].name;
  return n;
}
String settingName(int i) {
  if(page == Radio) {
    const char* names[] = {tr("Name"), tr("Radio area"), tr("Preset"), tr("Frequency"), tr("Bandwidth"), tr("Spreading factor"), tr("Coding rate"), tr("TX power"), tr("Relay hop limit"), tr("Relay packets"), tr("Path hash size"), tr("Region"), tr("Find regions")};
    if(i == RowPrev) return config.trial.set() ? t("Radio test") : t("Previous radio");
    if(i == RowAir) return t("Airtime, 1 h");
    return i <= RowFind ? names[i] : "";
  }
  const char* names[] = {tr("Language"), tr("Brightness"), tr("Sounds"), tr("Auto lock"), tr("Dim screen"), tr("GPS receiver"), tr("Time zone"), tr("Battery shows"), tr("Lock screen"), tr("Wake on message"), tr("Message popup"), tr("Quiet hours"), tr("Quiet from"), tr("Quiet until"), tr("Position in adverts"), tr("Position precision"), tr("Merge messages of same sender"), tr("Keyboard light"), tr("UTC offset"), tr("Units"), tr("Time format"), tr("Theme")};
  i = field(i);
  return i >= 0 ? names[i] : "";
}
String minuteText(unsigned m) {
  if(draft.hour12) return timetext::time(m / 60, m % 60, -1, true); // as chosen on this page, also before Save
  char b[12];
  snprintf(b, sizeof b, "%02u:%02u", m / 60, m % 60);
  return b;
}
String settingValue(const Config& c, int i) {
  if(page == Radio) {
    switch(i) {
    case RowName: return c.name;
    case RowPreset: {
      int p = radiopresets::match(c);
      return p < 0 ? String(t("Custom")) : String(radiopresets::list[p].name);
    }
    case RowFreq: return String(c.frequency, 3) + t(" MHz");
    case RowBw: return String(c.bandwidth, 1) + t(" kHz");
    case RowSf: return "SF" + String(c.sf);
    case RowCr: return "4/" + String(c.cr);
    case RowPower: return String(c.power) + " dBm";
    case RowHops: return String(c.hops);
    case RowRelay: return flag(c.relay);
    case RowHash: return count(c.pathHash, "byte", "bytes");
    case RowRegion: return c.region[0] ? String(c.region) : String(t("None"));
    case RowFind: return regionSearchText();
    case RowPrev: return config.trial.set() ? t("OK: keep") : config.previous.set() ? profileText(config.previous)
                                                                                    : t("None");
    case RowAir: return airtime::text();
    case RowArea: return trText(radioarea::list[radioarea::known(c.area) ? c.area : 0].name);
    }
    return "";
  }
  switch(field(i)) {
  case 0: return langNames[c.lang < LangCount ? c.lang : 0];
  case 1: return String(c.brightness);
  case 2: return flag(c.sound);
  case 3: return c.autoLock ? String(c.autoLock) + t(" s") : t("Off");
  case 4: return c.dimAfter ? String(c.dimAfter) + t(" s") : t("Off");
  case 5: return flag(c.gps);
  case 6: return trText(zones::list[zones::known(c.zone) ? c.zone : 0].name);
  case 21: return themeAt(c.theme).name;
  case 20: return c.hour12 ? t("12-hour") : t("24-hour");
  case 19: return c.imperial ? t("Feet, miles") : t("Metres, km");
  case 18: { // a zone's offset now (summer time included), else the fixed one
    int o = c.zone == zones::Fixed ? c.utcOffset : c.offsetAt(time(nullptr)), m = abs(o);
    char b[16]; // room for any int, so the compiler sees nothing cut
    snprintf(b, sizeof b, "%c%02d:%02d", o < 0 ? '-' : '+', m / 60, m % 60);
    return b;
  }
  case 7: return c.batteryVolts ? t("Volts") : t("Percent");
  case 8: return c.lockDetails ? t("Details") : t("Hidden");
  case 9:
  case 10: {
    unsigned mode = field(i) == 9 ? c.notifyWake : c.notifyPopup;
    return mode == 0 ? t("Off") : mode == 1 ? t("All")
                                            : t("Mentions");
  }
  case 11: return flag(c.quiet);
  case 12: return minuteText(c.quietFrom);
  case 13: return minuteText(c.quietUntil);
  case 14: return flag(c.posAdvert);
  case 15: return precisionText(c.posPrecision);
  case 16: return flag(c.mergeMessages);
  case 17: return c.keyLight ? String(c.keyLight) + " %" : t("Off");
  }
  return "";
}
String settingHint(int i) {
  if(page == Radio) {
    switch(i) {
    case RowName: return t("OK: edit, 1-24 UTF-8 bytes");
    case RowPreset: return t("MeshCore regional settings: frequency, BW, SF, CR");
    case RowFreq: return t("OK: type it; <>: 1 kHz steps; must match every node");
    case RowBw: return t("62.5 / 125 / 250 / 500 kHz");
    case RowSf: return t("Higher SF: longer range, slower");
    case RowCr: return t("Error correction 4/5 to 4/8");
    case RowPower: return t("Radio chip setting, 0-22 dBm");
    case RowHops: return t("Relay packets with fewer hops than this");
    case RowRelay: return t("Forward other nodes' MeshCore packets");
    case RowHash: return t("Per hop in our floods; older MeshCore drops 2-3");
    case RowRegion: return t("Repeaters pass on our floods by it; OK: choose");
    case RowFind: return regions::search.count ? t("Found: ") + regionsFound() : t("Asks repeaters that hear this device");
    case RowPrev: return config.trial.set() ? t("A restart returns ") + profileText(config.trial) : config.previous.set() ? t("OK: return to it")
                                                                                                                          : t("Kept on a change of frequency, BW, SF or CR");
    case RowAir: return airtime::limitPercent() > 0 ? t("Our TX share / the EU sub-band's limit; RX: packets heard") : t("Our TX share of the hour; RX: packets heard");
    case RowArea: return draft.area ? t("Sends only on ") + radioarea::bandsText(draft.area) : t("Not chosen: this device only listens");
    }
    return t("Applied to the radio when saved");
  }
  switch(field(i)) {
  case 0: return t("Menu language");
  case 1: return "10-255";
  case 2: return t("Tone for messages and ACKs");
  case 3: return t("0 = off, 30-600 s");
  case 4: return t("0 = off, 10-600 s");
  case 5: return t("Receiver power");
  case 6: return t("OK: list. Summer time follows the zone; Fixed keeps the offset below");
  case 21: return t("Colours of this screen; shown here before you save");
  case 20: return draft.hour12 ? t("Times read as 9:05 PM") : t("Times read as 21:05");
  case 19: return t("How distances read on the screen and the page");
  case 18: return draft.zone == zones::Fixed ? t("Local time, 15 minute steps") : t("Now, set by the time zone");
  case 7: return t("Status bar: charge estimate or measured voltage");
  case 8: return t("Chess moves and message senders while locked");
  case 11: return t("No sounds in these hours, even with sounds on");
  case 12:
  case 13: return t("Local time, 30 minute steps; may pass midnight");
  case 14: return t("Off: only Share position sends where you are");
  case 15: return t("Grid for adverts, quick send and wardrive pings");
  case 16: return t("A sender's messages in a row share one header");
  case 17: return t("Keys light when pressed, for 10 s");
  }
  return t("Stored in device memory");
}
bool draftChanged() {
  for(int i = 0; i < settingRows() - 1; i++)
    if(!(page == Radio && i == RowAir) && settingValue(draft, i) != settingValue(config, i)) return true; // the airtime is not a setting
  return false;
}
void drawEditor() {
  int rows = settingRows(), first = max(0, selected - 6);
  bool changed = draftChanged();
  for(int i = first; i < rows && i < first + 7; i++) {
    int y = 25 + (i - first) * 23 + (i == rows - 1 ? buttonGap : 0);
    bool focus = selected == i;
    target(8, y, 304, 21, i);
    if(i == rows - 1) {
      buttonRow(y, 21, changed ? t("Save changes") : t("No changes"), focus, accent, accentDeep, changed);
      continue;
    }
    String value = settingValue(draft, i);
    bool diff = !(page == Radio && i == RowAir) && value != settingValue(config, i);
    settingRow(y, 21, settingName(i), focus);
    if(diff) g().fillCircle(17, y + 10, 2, onRow(accent, 17, y + 10));
    bool listed = page == Radio && (i == RowPreset || i == RowRegion || i == RowArea); // OK opens a list (UiPick.inc, drawAreaPick)
    if(focus && !listed && !(page == Radio && (i == RowName || i == RowFind || i == RowPrev || i == RowAir))) stepValue(y, 21, value);
    else {
      uint16_t color = diff ? accent : textPrimary;
      if(page == Radio && i == RowAir && airtime::limitPercent() > 0 && airtime::txPercent() >= airtime::limitPercent() * .8f) color = airtime::txPercent() >= airtime::limitPercent() ? bad : warn; // near or over the limit
      textRight(300, y + 15, fit(value, 150), color, focus ? bold : body);
    }
  }
  scrollbar(first, 7, rows, 25, 160);
  text(10, 207, fit(settingHint(selected), 300, small), textSubtle, small);
  if(page == Radio && selected == RowName) footer({{"OK", t("Edit name")}, {"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(page == Radio && selected == RowPrev) footer({{"OK", config.trial.set() ? t("Keep") : t("Return")}, {"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(page == Radio && selected == RowFind) footer({{"OK", t("Search")}, {"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(page == Radio && selected == RowAir) footer({{"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(page == Radio && selected == RowFreq) footer({{"<>", t("Change")}, {"OK", t("Type")}, {"BACK", t("Cancel")}});
  else if(page == Radio && (selected == RowRegion || selected == RowPreset || selected == RowArea)) footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(selected == rows - 1 && changed) footer({{"OK", t("Save")}, {"^v", t("Select")}, {"BACK", t("Cancel")}});
  else if(selected == rows - 1) footer({{"^v", t("Select")}, {"BACK", t("Back")}});
  else if(page == Display && field(selected) == 6) footer({{"<>", t("Change")}, {"OK", t("Choose")}, {"BACK", t("Cancel")}});
  else if(changed) footer({{"<>", t("Change")}, {"OK", t("Go to Save")}, {"BACK", t("Cancel")}});
  else footer({{"<>", t("Change")}, {"^v", t("Select")}, {"BACK", t("Back")}}); // OK does nothing until a value is changed
}
// Typing the frequency (Radio row 2, or Custom in the preset list): MHz with up to 3 decimals, a comma taken as the
// point. Enter keeps it within FreqMin..FreqMax and goes on to the bandwidth.
const unsigned FreqChars = 8;
bool freqEditing() { return page == Radio && selected == RowFreq; }
void freqEditStart() {
  edit = String(draft.frequency, 3);
  editing = true;
}
void freqEditSave() {
  String s = edit;
  s.replace(',', '.');
  s.trim();
  char* end = nullptr;
  float f = strtof(s.c_str(), &end);
  if(!s.length() || !end || *end || !isfinite(f) || f < FreqMin || f > FreqMax) {
    notice(t("Frequency: ") + String(FreqMin, 0) + "-" + String(FreqMax, 0) + t(" MHz"), bad);
    return;
  }
  if(!radioarea::allows(draft.area, f, draft.bandwidth)) {
    notice(String(trText(radioarea::list[draft.area].name)) + ": " + radioarea::bandsText(draft.area), bad);
    return;
  }
  draft.frequency = roundf(f * 1000) / 1000;
  editing = false;
  selected = RowFreq + 1;
}
void alter(int dir) {
  if(page == Radio) {
    switch(selected) {
    case RowName: // OK types it
    case RowPreset:
    case RowRegion:
    case RowArea: return; // OK opens their lists (UiPick.inc, drawAreaPick)
    case RowFreq: draft.frequency = constrain(roundf((draft.frequency + dir * .001f) * 1000) / 1000, FreqMin, FreqMax); break;
    case RowBw: {
      float bw[] = {62.5, 125, 250, 500};
      int i = 0;
      while(i < 3 && draft.bandwidth != bw[i]) i++;
      draft.bandwidth = bw[(i + dir + 4) % 4];
      break;
    }
    case RowSf: draft.sf = constrain(int(draft.sf) + dir, 7, 12); break;
    case RowCr: draft.cr = constrain(int(draft.cr) + dir, 5, 8); break;
    case RowPower: draft.power = constrain(int(draft.power) + dir, 0, MM_MAX_POWER); break;
    case RowHops: draft.hops = constrain(int(draft.hops) + dir, 0, 7); break;
    case RowRelay: draft.relay = !draft.relay; break;
    case RowHash: draft.pathHash = constrain(int(draft.pathHash) + dir, 1, 3); break;
    }
  } else switch(field(selected)) {
    case 0: draft.lang = langStep(draft.lang, dir); break;
    case 1: draft.brightness = constrain(int(draft.brightness) + dir * 15, 10, 255); break;
    case 2: draft.sound = !draft.sound; break;
    case 3: draft.autoLock = constrain(int(draft.autoLock) + dir * 30, 0, 600); break;
    case 4: draft.dimAfter = constrain(int(draft.dimAfter) + dir * 10, 0, 600); break;
    case 5: draft.gps = !draft.gps; break;
    case 6: {
      int at = zones::orderOf(draft.zone);
      draft.zone = zones::order[((at < 0 ? 0 : at) + dir + zones::Count) % zones::Count];
      break;
    }
    case 21: draft.theme = (draft.theme + dir + themeCount) % themeCount; break;
    case 20: draft.hour12 = !draft.hour12; break;
    case 19: draft.imperial = !draft.imperial; break;
    case 18:
      if(draft.zone == zones::Fixed) draft.utcOffset = constrain(int(draft.utcOffset) + dir * 15, -720, 840);
      else notice(t("Set by the time zone; choose Fixed to type an offset"));
      break;
    case 7: draft.batteryVolts = !draft.batteryVolts; break;
    case 8: draft.lockDetails = !draft.lockDetails; break;
    case 9: draft.notifyWake = (draft.notifyWake + dir + 3) % 3; break;
    case 10: draft.notifyPopup = (draft.notifyPopup + dir + 3) % 3; break;
    case 11: draft.quiet = !draft.quiet; break;
    case 12: draft.quietFrom = (draft.quietFrom + dir * 30 + 1440) % 1440; break;
    case 13: draft.quietUntil = (draft.quietUntil + dir * 30 + 1440) % 1440; break;
    case 14: draft.posAdvert = !draft.posAdvert; break;
    case 15: draft.posPrecision = (draft.posPrecision + dir + position::PrecisionCount) % position::PrecisionCount; break;
    case 16: draft.mergeMessages = !draft.mergeMessages; break;
    case 17: draft.keyLight = constrain(int(draft.keyLight) + dir * 10, 0, 100); break;
    }
  dirty = true;
}
// Keep the settings JSON off uiKey's stack: the saved-map library also needs SD/JSON stack space.
void saveDraft() {
  JsonDocument d;
  auto error = deserializeJson(d, configJson());
  if(error) {
    notice(error.c_str(), bad);
    return;
  }
  if(page == Radio) {
    d["frequency"] = draft.frequency;
    d["bandwidth"] = draft.bandwidth;
    d["sf"] = int(draft.sf);
    d["cr"] = int(draft.cr);
    d["power"] = int(draft.power);
    d["hops"] = int(draft.hops);
    d["relay"] = draft.relay;
    d["path_hash"] = int(draft.pathHash);
    d["region"] = draft.region;
    d["preset"] = draft.preset;
    d["name"] = draft.name;
  } else {
    d["lang"] = langCodes[draft.lang];
    d.remove("russian");
    d["brightness"] = int(draft.brightness);
    d["theme"] = themeAt(draft.theme).code;
    d["key_light"] = int(draft.keyLight);
    d["sound"] = draft.sound;
    d["gps"] = draft.gps;
    d["auto_lock"] = int(draft.autoLock);
    d["dim_after"] = int(draft.dimAfter);
    d["utc_offset"] = int(draft.utcOffset);
    d["time_zone"] = zones::list[draft.zone].code;
    d["units"] = draft.imperial ? "imperial" : "metric";
    d["time_format"] = draft.hour12 ? "12h" : "24h";
    d["battery_volts"] = draft.batteryVolts;
    d["lock_details"] = draft.lockDetails;
    d["notify_wake"] = draft.notifyWake;
    d["notify_popup"] = draft.notifyPopup;
    d["quiet"] = draft.quiet;
    d["quiet_from"] = draft.quietFrom;
    d["quiet_until"] = draft.quietUntil;
    d["pos_advert"] = draft.posAdvert;
    d["merge_messages"] = draft.mergeMessages;
    d["pos_precision"] = position::Codes[draft.posPrecision < position::PrecisionCount ? draft.posPrecision : 0];
  }
  String reply = applySettings(d.as<JsonObjectConst>());
  bool saved = reply.startsWith("OK");
  notice(saved ? t("Settings saved") : reply, saved ? ok : bad);
  if(saved) change(Settings);
}
void openRolePick(bool atBoot); // UiServer.inc
void openAreaPick(bool fromRadio); // below
// OK on a settings row opens its page; "Turn off" needs a second OK within 5 s.
void settingsEnter() {
  if(selected == settingsCount - 1) {
    if(!powerArmed || millis() - powerArmed > 5000) {
      powerArmed = millis();
      notice(t("OK again: turn off"), warn);
      return;
    }
    powerArmed = 0;
    powerOff();
    return;
  }
  Page pages[] = {Radio, Display, GpsSettings, Network, Library, RolePick, UpdateView};
  if(pages[selected] == RolePick) openRolePick(false);
  else change(pages[selected]);
}
// OK in the Radio or Screen & device editor: save, type the name, choose the preset or region, return to the previous profile,
// search the regions, or on a value that the arrows step: go to Save, once
// something is changed.
void editorEnter() {
  if(selected == settingRows() - 1) {
    if(draftChanged()) saveDraft();
    else notice(t("Nothing to save"), graphicMuted);
  } else if(page == Radio && selected == RowName) {
    editing = true;
    edit = draft.name;
  } else if(page == Radio && selected == RowPreset) openPick(PickPreset);
  else if(page == Radio && selected == RowFreq) freqEditStart();
  else if(page == Radio && selected == RowRegion) openPick(PickRegion);
  else if(page == Display && field(selected) == 6) openPick(PickZone);
  else if(page == Radio && selected == RowArea) {
    if(draftChanged()) notice(t("Save or cancel the other changes first"), warn);
    else openAreaPick(true);
  } else if(page == Radio && selected == RowPrev) {
    if(!config.trial.set() && !config.previous.set()) {
      notice(t("No previous settings"), graphicMuted);
      return;
    }
    String r = executeCommand(config.trial.set() ? "radio keep" : "radio previous");
    bool done = r.startsWith("OK");
    if(done) draft = config;
    notice(done ? t("Radio settings changed") : r.startsWith("ERR radio busy") ? t("Radio busy, retry")
                                                                               : r.substring(4),
           done ? ok : bad);
  } else if(page == Radio && selected == RowFind) {
    if(config.role != RoleNormal) notice(t("Not in this mode"), warn);
    else if(!regions::find()) notice(t("Radio offline"), bad);
  } else if(draftChanged()) selected = settingRows() - 1;
}
// A row whose value the arrows step and OK leaves for Save (a tap on it steps the value, see uiTouch).
bool stepRow(int i) {
  if(page == Radio) return i >= RowBw && i <= RowHash;
  return i < settingRows() - 1 && field(i) != 6;
}
// Radio area (mesh/RadioArea.h): the list offered after the device mode at every boot while none is chosen (the
// board only listens until then); Settings -> Radio -> Radio area changes it later. Rows in radioarea::order, the
// bands on the right, the focused one's bands and preset below. OK takes the area (and the preset it brings,
// radiopresets::areaChanged); a country with several presets then opens their list on the Radio page, its usual
// one marked, and the choice there is saved at once (presetAfterArea; BACK keeps the usual one). BACK on the
// areas leaves them for now.
Page homePage(); // UiServer.inc
bool areaFromRadio = false; // opened from the Radio page: back there
// The preset list opened right after a country was chosen: its choice is saved at once, then the page the area
// list was opened from (Home after boot, the Radio page from Settings).
enum PresetAfter : uint8_t { PresetNormal,
                             PresetThenHome,
                             PresetThenRadio } presetAfterArea = PresetNormal;
const int AreaRows = radioarea::Count - 1;
void openAreaPick(bool fromRadio) {
  change(AreaPick);
  areaFromRadio = fromRadio;
  selected = max(0, radioarea::orderOf(config.area));
}
void leaveAreaPick() {
  if(!areaFromRadio) {
    change(homePage());
    return;
  }
  change(Radio);
  selected = RowArea;
}
String areaDetail(int a) {
  const char* preset = radioarea::list[a].preset;
  return radioarea::bandsText(a) + " · " + (preset ? String(preset) : String(t("settings stay")));
}
void drawAreaPick() {
  selected = constrain(selected, 0, AreaRows - 1);
  const int shown = 6, rowH = 26;
  int first = constrain(selected - shown / 2, 0, AreaRows - shown);
  for(int i = first; i < AreaRows && i < first + shown; i++) {
    int a = radioarea::order[i], y = 26 + (i - first) * rowH;
    bool focus = selected == i;
    listRow(y, rowH - 2, focus);
    target(8, y, 304, rowH - 2, i);
    if(config.area == a) g().fillCircle(17, y + 12, 3, onRow(accent, 17, y + 12));
    text(26, y + 17, fit(trText(radioarea::list[a].name), 150, focus ? bold : body), focus ? textPrimary : textMuted, focus ? bold : body);
    textRight(300, y + 16, fit(radioarea::bandsText(a, false), 124, small), textSubtle, small); // MHz: in the line below
  }
  scrollbar(first, shown, AreaRows, 26, shown * rowH - 2);
  text(10, 194, fit(areaDetail(radioarea::order[selected]), 300, small), textMuted, small);
  text(10, 210, fit(config.area ? t("Sends only inside the chosen area") : t("Until you choose, this device only listens"), 300, small), config.area ? textSubtle : warn, small);
  footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", config.area ? t("Cancel") : t("Later")}});
}
bool areaPickKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, AreaRows, key);
    return true;
  }
  if(key == KeyBack) {
    leaveAreaPick();
    return true;
  }
  if(key != Enter) return false; // HOME, CTRL, GPS keep their meaning
  int a = radioarea::order[constrain(selected, 0, AreaRows - 1)];
  if(a == config.area) {
    leaveAreaPick();
    return true;
  }
  JsonDocument d;
  d["area"] = radioarea::list[a].code;
  String reply = applySettings(d.as<JsonObjectConst>());
  bool done = reply.startsWith("OK");
  int p = radiopresets::match(config);
  notice(done ? String(trText(radioarea::list[a].name)) + " · " + (p < 0 ? String(config.frequency, 3) + t(" MHz") : String(radiopresets::list[p].name)) : reply, done ? ok : bad);
  if(!done) return true;
  if(a == radioarea::Other || radiopresets::offeredCount(config) < 2) {
    leaveAreaPick();
    return true;
  }
  bool fromRadio = areaFromRadio;
  change(Radio); // the draft is the saved settings
  selected = RowPreset;
  openPick(PickPreset);
  presetAfterArea = fromRadio ? PresetThenRadio : PresetThenHome;
  return true;
}
// The preset list after a country ends: chosen (index into radiopresets::list) or left with BACK (-1, the usual
// preset stays). A chosen preset is saved at once.
void presetAfterAreaDone(int chosen) {
  PresetAfter then = presetAfterArea;
  presetAfterArea = PresetNormal;
  if(chosen >= 0) {
    radiopresets::switchTo(draft, chosen);
    JsonDocument d;
    d["frequency"] = draft.frequency;
    d["bandwidth"] = draft.bandwidth;
    d["sf"] = int(draft.sf);
    d["cr"] = int(draft.cr);
    d["path_hash"] = int(draft.pathHash);
    d["preset"] = draft.preset;
    d["region"] = draft.region;
    String reply = applySettings(d.as<JsonObjectConst>());
    bool done = reply.startsWith("OK");
    notice(done ? String(trText(radioarea::list[config.area].name)) + " · " + radiopresets::list[chosen].name : reply, done ? ok : bad);
  }
  if(then == PresetThenHome) change(homePage());
  else {
    change(Radio);
    selected = RowPreset;
  }
}
