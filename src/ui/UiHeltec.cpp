#include "core/App.h"
#include "core/JsonText.h"
#include <new>
#include "hw/Hardware.h"
#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include "mesh/Position.h"
#include "mesh/Remote.h"
#include "apps/BatteryLog.h"
#include "apps/Radar.h"
#include "games/chess/ChessNet.h"
#include "games/chess/ChessTour.h"
#include "mesh/MeshServer.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#include "core/Power.h"
#include "mesh/Regions.h"
#include "mesh/RadioPresets.h"
#include "ui/TimeText.h"
#include "ui/Units.h"
#include "ui/Notifications.h"
#include "mesh/QuickSend.h"
#include "apps/People.h"
#include "apps/Wardrive.h"
#include "games/duel/Duel.h"
#include "ui/Emoji.h"
#include "core/Version.h"
#include <algorithm>
#include <math.h>
#include <time.h>
// One PRG button: click = next screen or next menu item; hold = the screen's action, or its menu
// (chess on the board: click = next choice, hold = take it; UiChessCompact.inc).
// Folders (App.h): a folder is a screen of the cycle with its apps listed; a hold enters it, then clicks go through its apps and after the last one back to the folder screen; Back (or a
// double click) returns to it. Folders are made on the web page.
namespace {
enum Page { Home,
            Messages,
            Nodes,
            Chess,
            PetPage,
            DicePage,
            Signals,
            Gps,
            Wifi,
            Ble,
            Settings,
            Modules,
            NotifyPage,
            QuickPage,
            PeoplePage,
            WardrivePage,
            CheckersPage,
            SeaPage,
            FolderPage,
            AboutPage,
            PageCount };
const char* pageNames[] = {"home", "messages", "nodes", "chess", "pet", "dice", "radar", "gps", "wifi", "ble", "settings", "modules", "notifications", "quick", "people", "wardrive", "checkers", "sea", "folder", "about"};
static_assert(sizeof pageNames / sizeof *pageNames == PageCount, "a name for every page");
unsigned quickIndex = 0, quickTargetIndex = 0;
bool quickTargets = false, quickReply = false;
uint64_t quickReplyTo = 0;
int page = Home, menuIndex = 0, messageOffset = 0, nodeIndex = 0;
bool menuOpen = false, dirty = true, screenOff = false;
// One button: pages whose click counts, rolls or picks are entered with a hold, so clicking through the pages passes them.
bool appOpen = false;
uint32_t tallyArmed = 0; // tallyArmed: the quick counter asks to hold again before deleting a card
bool appPage() {
  return page == QuickPage || page == PeoplePage || page == DicePage;
}
bool appClosed() { return appPage() && !appOpen; }
uint32_t drawAt = 0, lastInput = 0, menuAt = 0, actionAt = 0, popupAt = 0, ledAt = 0, pingAt = 0, pingedSamples = 0;
String action;
inline __attribute__((always_inline)) void led(bool on) {
  if(pins::led >= 0) digitalWrite(pins::led, on ? pins::ledOn : !pins::ledOn);
}
uint32_t chessPopupAt = 0, chessSeen = 0, tourSeen = 0, duelSeen = 0;
String chessPopupText; // chess, tournament and game news
uint8_t newsKind = 0; // the news shown: 0 chess or a tournament, 1+Duel::Kind checkers or sea battle
ChatMessage incomingPopup{};
uint8_t ledPattern = 0;
unsigned unreadCount = 0;
struct {
  uint64_t source = 0;
  uint32_t session = 0, id = 0;
} newest;
const uint8_t* activeFont = nullptr;
const uint8_t* const small = u8g2_font_5x8_t_cyrillic;
const uint8_t* const body = u8g2_font_6x13_t_cyrillic;
const uint8_t* const bold = u8g2_font_6x13B_t_cyrillic;
#define t(en) String(tr(en)) // a macro: tr() keys its translation at compile time (I18n.h)
// Lengths in 6 px columns: CJK glyphs take two.
unsigned chars(const String& value) {
  unsigned n = 0;
  for(unsigned i = 0; i < value.length();) n += glyphCells(utf8Next(value, i));
  return n;
}
String clipped(const String& value, unsigned count) {
  unsigned i = 0, n = 0, cut = 0;
  while(i < value.length()) {
    unsigned at = i, w = glyphCells(utf8Next(value, i));
    if(n + w > count) {
      i = at;
      break;
    }
    if(n + w + 2 <= count) cut = i;
    n += w;
  }
  return i < value.length() && count > 2 ? value.substring(0, cut) + ".." : value.substring(0, i);
}
void notice(const String& value) {
  action = value;
  actionAt = millis();
  dirty = true;
}
// SetFont resets transparency; the monochrome canvas treats any non-zero colour as lit.
void useFont(const uint8_t* f) {
  if(f != activeFont) {
    hardware.font.setFont(f);
    hardware.font.setFontMode(1);
    activeFont = f;
  }
}
// Emoji (Emoji.h), two columns (and the 1 px gap) wide: 12 px (8 px in the small fonts) from 1 px under the baseline. The colour
// TFTs (Tracker, T096) draw the picture's colours, monochrome panels its lit group in `color`. An emoji
// without a picture here gets a frame. -1: not an emoji.
int emojiGlyph(int x, int y, uint32_t cp, const uint8_t* f, uint16_t color, bool paint, bool selector) {
  if(emoji::modifier(cp)) return 0;
  int e = emoji::find(cp);
  if(e < 0 || (!selector && emoji::selectorOnly(e))) return -1; // text-default without U+FE0F: text
  int s = f == small || f == u8g2_font_4x6_t_cyrillic ? 8 : emoji::Size;
  uint8_t px[emoji::Size * emoji::Size];
  if(!paint || !emoji::decode(e, px)) return s + 1;
  emoji::mono(px);
  emoji::draw(px, x, y - s + 1 + s / 12, s, [color](int a, int b, uint8_t) { hardware.canvas->drawPixel(a, b, color); });
  return s + 1;
}
// Glyph by glyph: what the font lacks comes from its fallback fonts (I18n.h); Arabic in visual order.
// selector: U+FE0F follows cp, which makes a text-default emoji (☁, ➡) a picture (Emoji.h selectorOnly).
int glyph(int x, int y, uint32_t cp, const uint8_t* f, uint16_t color, bool paint, bool selector = false) {
  if(char l = emoji::flagLetter(cp)) cp = uint8_t(l);
  if(cp >= 0x203c) {
    int w = emojiGlyph(x, y, cp, f, color, paint, selector);
    if(w >= 0) return w;
  }
  const uint8_t* use = cp <= 0xffff && fontHasGlyph(f, cp) ? f : nullptr;
  if(!use && cp <= 0xffff)
    for(const uint8_t* const* x = fallbackFonts(f); *x; x++)
      if(fontHasGlyph(*x, cp)) {
        use = *x;
        break;
      }
  if(!use) {
    if(!emoji::pictograph(cp)) return 0;
    if(paint) hardware.canvas->drawRect(x + 1, y - 9, 10, 10, color);
    return 12;
  }
  useFont(use);
  if(!paint) return u8g2_GetGlyphWidth(&hardware.font.u8g2, cp);
  hardware.font.setForegroundColor(color);
  return hardware.font.drawGlyph(x, y, cp);
}
int width(const String& value, const uint8_t* f) {
  const String& s = value;
  int w = 0;
  for(unsigned i = 0; i < s.length();) {
    uint32_t cp = utf8Next(s, i);
    w += glyph(0, 0, cp, f, 0, false, emoji::selectorFollows(s.c_str(), s.length(), i));
  }
  return w;
}
void say(int x, int y, const String& s, const uint8_t* f = body, uint16_t color = 1) {
  for(unsigned i = 0; i < s.length();) {
    uint32_t cp = utf8Next(s, i);
    x += glyph(x, y, cp, f, color, true, emoji::selectorFollows(s.c_str(), s.length(), i));
  }
}
void sayRight(int x, int y, const String& value, const uint8_t* f = small, uint16_t color = 1) { say(x - width(value, f), y, value, f, color); }
// Up to `maximum` 21-column rows, wrapped at spaces; longer text pages every four seconds.
void textLines(const String& value, int y, unsigned maximum) {
  String rows[12];
  unsigned at = 0, count = 0;
  while(at < value.length() && count < 12) {
    unsigned n = 0, end = at, space = 0;
    while(end < value.length() && value[end] != '\n') {
      unsigned next = end;
      uint32_t c = utf8Next(value, next);
      if(n + glyphCells(c) > 21) break;
      n += glyphCells(c);
      end = next;
      if(c == ' ') space = end;
    }
    if(end < value.length() && value[end] != '\n' && space > at) end = space;
    rows[count++] = value.substring(at, end);
    at = end;
    if(at < value.length() && value[at] == '\n') at++;
  }
  unsigned first = count > maximum ? (millis() / 4000) % (count - maximum + 1) : 0;
  for(unsigned i = first; i < count && i < first + maximum; i++) say(0, y + (i - first) * 12, rows[i]);
}
// Up to `rows` lines of `cols` characters from x, wrapped at spaces (the narrow panels of the game boards).
void textLinesAt(const String& value, int x, int y, unsigned rows, unsigned cols) {
  unsigned at = 0;
  for(unsigned r = 0; r < rows && at < value.length(); r++) {
    unsigned n = 0, end = at, space = 0;
    while(end < value.length() && n < cols) {
      uint8_t c = value[end];
      end += c < 128 ? 1 : (c & 0xe0) == 0xc0 ? 2
                         : (c & 0xf0) == 0xe0 ? 3
                                              : 4;
      n++;
      if(c == ' ') space = end;
    }
    if(end < value.length() && space > at) end = space;
    say(x, y + r * 9, value.substring(at, end), small);
    at = end;
    while(at < value.length() && value[at] == ' ') at++;
  }
}
// The delivery of a game's last command (ChessNet.h, Duel.h): stopped - resending gave up.
String linkText(uint8_t link, bool stopped) {
  switch(link) {
  case ChatMessage::Queued: return t("sending");
  case ChatMessage::Sent: return t("no ACK yet");
  case ChatMessage::Delivered: return t("delivered");
  case ChatMessage::Failed: return stopped ? t("not delivered") : t("will resend");
  }
  return "";
}
bool localTime(time_t at, tm& out) {
  if(at < 1700000000) return false;
  at += config.offsetAt(at) * 60;
  out = *gmtime(&at);
  return true;
}
String clockText(time_t at) {
  tm v;
  return localTime(at, v) ? timetext::time(v.tm_hour, v.tm_min) : String("--:--");
}
// Beside a sender's name, where every column counts: "21:05" or "9:05p".
String clockShort(time_t at) {
  tm v;
  if(!localTime(at, v)) return "--:--";
  return timetext::digits(v.tm_hour, v.tm_min) + (!config.hour12 ? "" : v.tm_hour < 12 ? "a"
                                                                                       : "p");
}
String ago(uint32_t ms) {
  uint32_t s = ms / 1000;
  if(s < 60) return String(s) + t("s");
  if(s < 3600) return String(s / 60) + t("m");
  if(s < 86400) return String(s / 3600) + t("h");
  return String(s / 86400) + t("d");
}
String pathText(const Peer& p) {
  if(p.pathLength == 255) return t("path ?");
  if(!(p.pathLength & 63)) return t("direct");
  return String(p.pathLength & 63) + t(" hops");
}
String typeText(uint8_t type) {
  switch(type) {
  case 2: return t("repeater");
  case 3: return t("room");
  case 4: return t("sensor");
  }
  return t("chat");
}
// The latest answer of a repeater or room, or of a route trace, in two short lines (empty when none).
String remoteLogin(const Peer& p) {
  remote::Session* s = remote::find(p.id);
  if(!s || s->login == remote::Idle) return "";
  switch(s->login) {
  case remote::Waiting: return t("login: waiting");
  case remote::Done: return s->admin ? t("logged in: admin") : s->readOnly ? t("read only")
                                                                           : t("logged in");
  case remote::Refused: return t("login refused");
  default: return remote::noAnswer(*s) == remote::Password ? t("needs password?") : remote::noAnswer(*s) == remote::WrongPassword ? t("wrong password?")
                                                                                                                                  : t("login: no answer");
  }
}
String remoteResult(const Peer& p) {
  auto& tr = remote::trace;
  if(tr.id == p.id && tr.state != remote::Idle) {
    if(tr.state == remote::Waiting) return t("trace: waiting");
    if(tr.state != remote::Done) return t("trace: no answer");
    String r;
    for(unsigned i = 0; i < tr.hops; i++) r += String(tr.snr[i] / 4.0f, 0) + ">";
    return t("SNR ") + r + String(tr.snr[tr.hops] / 4.0f, 0);
  }
  remote::Session* s = remote::find(p.id);
  if(!s || s->status == remote::Idle) return "";
  if(s->status != remote::Done) return s->status == remote::Waiting ? t("status: waiting") : t("status: no answer");
  int charge = nodeBatteryPercent(s->battery);
  return String(s->battery / 1000.0f, 2) + (charge < 0 ? t("V up ") : "V ~" + String(charge) + "% ") + String(s->uptime / 3600) + t("h rx ") + String(s->received);
}
bool distanceTo(const Peer& p, float& metres, float& bearing) {
  if(!p.position || !hardware.gpsFix()) return false;
  double la1 = hardware.gps.location.lat() * M_PI / 180, la2 = p.latitude * M_PI / 180, dl = (p.longitude - hardware.gps.location.lng()) * M_PI / 180;
  double a = sin((la2 - la1) / 2) * sin((la2 - la1) / 2) + cos(la1) * cos(la2) * sin(dl / 2) * sin(dl / 2);
  metres = 12742000 * atan2(sqrt(a), sqrt(1 - a));
  bearing = fmod(atan2(sin(dl) * cos(la2), cos(la1) * sin(la2) - sin(la1) * cos(la2) * cos(dl)) * 180 / M_PI + 360, 360);
  return true;
}
// Nodes: the favourites (set on the web page, over USB or in the MeshCore app) first, then most recently heard.
unsigned sortedNodes(unsigned* order) {
  unsigned n = meshRadio.peerCount;
  uint32_t now = millis();
  for(unsigned i = 0; i < n; i++) order[i] = i;
  auto before = [&](const Peer& a, const Peer& b) {if(a.favourite!=b.favourite)return a.favourite;if(a.heard!=b.heard)return a.heard;return a.heard&&now-a.seen<now-b.seen; };
  for(unsigned i = 1; i < n; i++)
    for(unsigned j = i; j > 0 && before(meshRadio.peers[order[j]], meshRadio.peers[order[j - 1]]); j--) std::swap(order[j], order[j - 1]);
  return n;
}
Peer* shownNode() {
  unsigned order[MAX_CONTACTS];
  unsigned n = sortedNodes(order);
  if(!n) return nullptr;
  nodeIndex %= n;
  return &meshRadio.peers[order[nodeIndex]];
}
const ChatMessage* shownMessage() {
  if(!meshRadio.historyCount) return nullptr;
  messageOffset = constrain(messageOffset, 0, int(meshRadio.historyCount) - 1);
  return &meshRadio.history[meshRadio.historyCount - 1 - messageOffset];
}
// Signal radar (see Radar.h): the selection follows the target, not its row.
uint64_t signalId = 0;
RadarTarget::Kind signalKind = RadarTarget::Wifi;
bool signalManual = false; // until "Next signal", the strongest
int shownSignal() {
  if(!signalManual && radar.count) {
    signalId = radar.targets[0].id;
    signalKind = radar.targets[0].kind;
    return 0;
  }
  for(unsigned i = 0; i < radar.count; i++)
    if(radar.targets[i].id == signalId && radar.targets[i].kind == signalKind) return i;
  if(!radar.count) return -1;
  signalId = radar.targets[0].id;
  signalKind = radar.targets[0].kind;
  return 0;
}
String signalName(const RadarTarget& r) {
  if(r.name[0]) return r.name;
  if(r.kind == RadarTarget::Ble) switch(r.device) {
    case RadarTarget::Phone: return t("phone");
    case RadarTarget::Watch: return t("watch");
    case RadarTarget::Audio: return t("headphones");
    case RadarTarget::Personal: return t("phone/watch");
    case RadarTarget::Computer: return t("computer");
    case RadarTarget::Input: return t("keyboard/mouse");
    case RadarTarget::Sensor: return t("sensor");
    case RadarTarget::Tracker: return t("tracker");
    case RadarTarget::FindMy: return t("Find My device");
    case RadarTarget::Printer: return t("printer");
    default: return t("BLE device");
    }
  return r.kind == RadarTarget::Wifi ? t("hidden network") : meshRadio.idText(r.id);
}
const char* kindLetter(const RadarTarget& r) { return r.kind == RadarTarget::Lora ? "L " : r.kind == RadarTarget::Ble ? "B "
                                                                                                                      : "W "; }
float signalLevel(int rssi) { return constrain((rssi + 100) / 65.f, 0.f, 1.f); } // -100 .. -35 dBm
bool homingFresh() { return radar.fresh(); }
String wifiState() {
  switch(radar.wifi) {
  case Radar::WifiPortal: return t("Wi-Fi: access point");
  case Radar::WifiBusy: return t("Wi-Fi busy");
  case Radar::WifiFailed: return t("Wi-Fi error");
  default: return radar.sweeps ? "" : t("scanning...");
  }
}
String bleState() { return radar.ble == Radar::BleBusy ? t("BLE busy") : radar.ble == Radar::BleFailed ? t("BLE error")
                                                                                                       : ""; }
// Server roles show the pages that still mean something: no chats, nodes or radar.
bool pageShown(int p) {
  if(p == WardrivePage && !MM_WARDRIVE) return false;
  if((p == Chess && !MM_CHESS) || (p == CheckersPage && !MM_CHECKERS) || (p == SeaPage && !MM_SEA) || (p == PetPage && !MM_PET) || (p == DicePage && !MM_DICE)) return false; // modules left out of this image (Modules.h)
  return config.role == RoleNormal || p == Home || p == PetPage || p == DicePage || p == Gps || p == Wifi || p == Ble || p == Settings || p == Modules || p == AboutPage;
} // the pet lives in every role
} // namespace
// The pages after Home, in the default order; the chosen order and the hidden ones: config.apps (App.h).
#define MM_WIFI_APP(x) x,
// The default as on the M9: messages, places, tools, games, then the device itself.
const char* const uiApps[] = {"chats", "quick", "nodes", "gps", "radar",
#if MM_WARDRIVE
                              "wardrive",
#endif
                              "people",
#if MM_CHESS
                              "chess",
#endif
#if MM_CHECKERS
                              "checkers",
#endif
#if MM_SEA
                              "sea",
#endif
#if MM_PET
                              "pet",
#endif
#if MM_DICE
                              "dice",
#endif
                              MM_WIFI_APP("wifi") "ble", "health", "about", "settings"};
const uint8_t uiAppCount = sizeof uiApps / sizeof *uiApps;
namespace {
const uint8_t appPages[] = {Messages, QuickPage, Nodes, Gps, Signals,
#if MM_WARDRIVE
                            WardrivePage,
#endif
                            PeoplePage,
#if MM_CHESS
                            Chess,
#endif
#if MM_CHECKERS
                            CheckersPage,
#endif
#if MM_SEA
                            SeaPage,
#endif
#if MM_PET
                            PetPage,
#endif
#if MM_DICE
                            DicePage,
#endif
                            MM_WIFI_APP(Wifi) Ble, Modules, AboutPage, Settings};
static_assert(sizeof appPages == sizeof uiApps / sizeof *uiApps, "a page for every app ID");
// Folders: folderAt is the folder of the folder screen. A place in the cycle is a page, or FolderPage|folder<<8
// (showPage takes both).
int folderAt = 0;
int folderCode(int f) { return FolderPage | f << 8; }
unsigned folderPages(int f, uint8_t* out) {
  uint8_t e[AppsMax];
  unsigned k = appsShown(e, f), n = 0;
  for(unsigned i = 0; i < k; i++)
    if(pageShown(appPages[e[i]])) out[n++] = appPages[e[i]];
  return n;
}
// What a click goes through: Home, then the shown apps and folders in the chosen order (a folder without a shown app is left out).
unsigned pageCycle(int* cycle) {
  unsigned n = 0;
  cycle[n++] = Home;
  uint8_t e[AppEntriesMax], p[AppsMax];
  unsigned k = appsShown(e);
  for(unsigned i = 0; i < k; i++) {
    if(!(e[i] & AppFolder)) {
      if(pageShown(appPages[e[i]])) cycle[n++] = appPages[e[i]];
    } else if(folderPages(e[i] & ~AppFolder, p)) cycle[n++] = folderCode(e[i] & ~AppFolder);
  }
  return n;
}
// The folder of the app shown when that folder is in the cycle and shows the app (however the page was opened:
// a click, a menu, news), else -1.
int pageFolder() {
  for(uint8_t i = 0; i < uiAppCount && page != FolderPage; i++)
    if(appPages[i] == page) {
      int f = appsFolderOf(i), c[AppEntriesMax + 1];
      unsigned n = f < 0 ? 0 : pageCycle(c);
      for(unsigned k = 0; k < n; k++)
        if(c[k] == folderCode(f)) {
          uint8_t p[AppsMax];
          unsigned m = folderPages(f, p);
          for(unsigned j = 0; j < m; j++)
            if(p[j] == page) return f;
        }
    }
  return -1;
}
int here() {
  int f = pageFolder();
  return page == FolderPage ? folderCode(folderAt) : f >= 0 ? folderCode(f)
                                                            : page;
}
// In a folder: its apps, the folder screen before the first and after the last. A hidden page opened by an event: back to Home.
int stepPage(int step) {
  int f = pageFolder();
  if(f >= 0) {
    uint8_t p[AppsMax];
    unsigned n = folderPages(f, p);
    for(unsigned i = 0; i < n; i++)
      if(p[i] == page) {
        int j = int(i) + step;
        return j >= 0 && j < int(n) ? p[j] : folderCode(f);
      }
  }
  int c[AppEntriesMax + 1];
  unsigned n = pageCycle(c);
  int h = here();
  for(unsigned i = 0; i < n; i++)
    if(c[i] == h) return c[(i + n + step) % n];
  return Home;
}
int nextPage() { return stepPage(1); }
int previousPage() { return stepPage(-1); }
int folderBack() {
  int f = pageFolder();
  return f >= 0 ? folderCode(f) : -1;
} // the folder screen an app of a folder returns to
void showPage(int next) {
  page = next & 0xff;
  appOpen = false;
  if(page == FolderPage) folderAt = next >> 8;
  if(page == Signals) {
    signalManual = false;
    radar.letGo();
    radar.open();
  } else if(!webRadarActive() && !wardrive::holdsRadar()) radar.close();
  if(page == QuickPage) {
    quickTargets = false;
    quickIndex = 0;
  }
  if(page == Messages) {
    messageOffset = 0;
    unreadCount = 0;
  }
}
// An app's name in a folder's list.
String appName(int p) {
  switch(p) {
  case Messages: return t("Messages");
  case QuickPage: return t("Quick send");
  case Nodes: return t("Nodes");
  case Gps: return "GPS";
  case Signals: return t("Radar");
  case WardrivePage: return t("Wardrive");
  case PeoplePage: return t("Quick counter");
  case Chess: return t("Chess");
  case CheckersPage: return t("Checkers");
  case SeaPage: return t("Sea battle");
  case PetPage: return t("Pet");
  case DicePage: return t("Dice");
  case Wifi: return "Wi-Fi";
  case Ble: return "Bluetooth";
  case Settings: return t("Settings");
  case NotifyPage: return t("Notifications");
  case FolderPage: return appsFolderName(folderAt);
  case AboutPage: return t("About");
  }
  return t("Modules");
}
// Device role: offered for 5 s after boot (click: next, hold: choose) and from the menus.
bool rolePick = false, rolePickBoot = false, rolePickFlow = false; // rolePickFlow: opened at boot (a click ends rolePickBoot's timer, not the flow)
int roleSel = 0;
uint32_t rolePickAt = 0;
String roleShort(int r) { return r == RoleRepeater ? t("Repeater") : r == RoleRoom ? t("Room server")
                                                                                   : t("Normal"); }
void openRolePick(bool atBoot) {
  rolePick = true;
  rolePickBoot = rolePickFlow = atBoot;
  rolePickAt = millis();
  roleSel = config.role;
  dirty = true;
}
#if MM_CHESS
#include "games/chess/UiChessCompact.inc"
#endif
#if MM_DUEL
#include "games/duel/UiDuelCompact.inc"
#endif
#if MM_PET
#include "games/pet/UiPetCompact.inc"
#endif
template <class T>
String applyOne(const char* key, T value) {
  JsonDocument d;
  d[key] = value;
  return applySettings(d.as<JsonObjectConst>());
}
// Radio settings on the device: a draft saved at once, as on the M9. One button: click - next row,
// hold - change it (click - next value, hold - done); the frequency goes digit by digit (click - the
// digit +1, hold - the next digit)..
// Region: the default one of our floods (Regions.h), chosen among the regions found; Find regions: asks the
// repeaters that hear this node (hold). Previous: the profile before the last change of frequency, BW, SF or CR (hold
// returns to it); during a test of a network profile from the page or app it is the test (hold keeps it, a restart
// returns the saved one). Area (first): the radio area (mesh/RadioArea.h); a new one brings its preset into the draft
// (radiopresets::areaChanged). Preset: the area's presets (as the M9's list), click steps through them. Ending the
// Area edit goes on to Preset when the area has several, else to Save; ending the Preset edit goes to Save. Opened
// on Area after the boot's mode choice while none is chosen.
enum RadioRow { RowArea,
                RowPreset,
                RowFreq,
                RowBw,
                RowSf,
                RowCr,
                RowPower,
                RowHops,
                RowRelay,
                RowHash,
                RowRegion,
                RowFind,
                RowPrev,
                RowSave,
                RowCancel,
                RadioRows };
bool radioEdit = false, radioEditing = false;
int radioRow = 0, radioDigit = 0;
// The draft lives in zeroed memory, made a copy of config when the editor opens: a Config object with its defaults
// would keep them in the image.
alignas(Config) uint8_t radioDraftSpace[sizeof(Config)];
Config& radioDraft = *reinterpret_cast<Config*>(radioDraftSpace);
void openRadio() {
  new(radioDraftSpace) Config(config);
  radioEdit = true;
  radioEditing = false;
  radioRow = 0;
  radioDigit = 0;
  dirty = true;
}
String radioName(int i) {
  switch(i) {
  case RowFreq: return t("Frequency");
  case RowBw: return t("Bandwidth");
  case RowSf: return "SF";
  case RowCr: return "CR";
  case RowPower: return t("Power");
  case RowHops: return t("Relay limit");
  case RowRelay: return t("Relaying");
  case RowHash: return t("Path hash");
  case RowRegion: return t("Region");
  case RowFind: return t("Find regions");
  case RowPrev: return config.trial.set() ? t("Test") : t("Previous");
  case RowArea: return t("Area");
  case RowPreset: return t("Preset");
  case RowSave: return t("Save");
  default: return t("Cancel");
  }
}
String radioValue(const Config& c, int i) {
  switch(i) {
  case RowFreq: return String(c.frequency, 3);
  case RowBw: return String(c.bandwidth, 1);
  case RowSf: return String(c.sf);
  case RowCr: return "4/" + String(c.cr);
  case RowPower: return String(c.power) + " dBm";
  case RowHops: return String(c.hops);
  case RowRelay: return c.relay ? t("on") : t("off");
  case RowHash: return plural(c.pathHash, "byte", "bytes");
  case RowRegion: return c.region[0] ? String(c.region) : String(t("none"));
  case RowPreset: {
    int m = radiopresets::match(c);
    return m < 0 ? String(t("Custom")) : String(radiopresets::list[m].name);
  }
  case RowArea: { // a name too wide beside "Area" shows as its code (EU, GB)
    uint8_t a = radioarea::known(c.area) ? c.area : 0;
    String n = trText(radioarea::list[a].name);
    if(a && width(n, small) > 92) {
      n = "";
      for(const char* c = radioarea::list[a].code; *c; c++) n += char(toupper(*c));
    }
    return n;
  }
  case RowPrev: return config.trial.set() ? t("keep") : config.previous.set() ? String(config.previous.frequency, 3) + "/" + String(config.previous.sf)
                                                                              : String("-");
  case RowFind: {
    auto& s = regions::search;
    return regions::searching() ? String(s.repeaters) + t(" rpt...") : s.state == regions::Search::Done ? plural(s.count, "found", "found")
                                                                                                        : String("");
  }
  }
  return "";
}
bool radioChanged() {
  for(int i = 0; i < RowSave; i++)
    if(radioValue(radioDraft, i) != radioValue(config, i)) return true;
  return false;
}
// The frequency digit being set: 0..2 - the megahertz (FreqMin..FreqMax, always three digits), 3..5 - the kilohertz.
const int FreqDigits = 6;
void radioDigitSpan(const String& v, unsigned& from, unsigned& to) {
  from = radioDigit < 3 ? radioDigit : radioDigit + 1; // past the point
  to = from + 1;
}
void radioStep(int dir) {
  auto& d = radioDraft;
  switch(radioRow) {
  case RowFreq: {
    const long units[FreqDigits] = {100000, 10000, 1000, 100, 10, 1};
    long k = lroundf(d.frequency * 1000), unit = units[radioDigit];
    int digit = k / unit % 10;
    k += (radioDigit == 0 ? 1 + (digit - 1 + dir + 9) % 9 - digit : (digit + dir + 10) % 10 - digit) * unit; // hundreds: 1..9
    d.frequency = constrain(k, long(FreqMin * 1000), long(FreqMax * 1000)) / 1000.f;
    break;
  }
  case RowBw: {
    const float bw[] = {62.5f, 125, 250, 500};
    int i = 0;
    while(i < 3 && d.bandwidth != bw[i]) i++;
    d.bandwidth = bw[(i + dir + 4) % 4];
    break;
  }
  case RowSf: d.sf = 7 + (d.sf - 7 + dir + 6) % 6; break;
  case RowCr: d.cr = 5 + (d.cr - 5 + dir + 4) % 4; break;
  case RowPower: d.power = (d.power + dir + MM_MAX_POWER + 1) % (MM_MAX_POWER + 1); break;
  case RowHops: d.hops = (d.hops + dir + 8) % 8; break;
  case RowRelay: d.relay = !d.relay; break;
  case RowHash: d.pathHash = 1 + (d.pathHash - 1 + dir + 3) % 3; break;
  case RowRegion: strlcpy(d.region, regions::cycle(d.region, dir, false).c_str(), sizeof d.region); break;
  case RowPreset: {
    int i = radiopresets::step(d, dir);
    if(i >= 0) radiopresets::switchTo(d, i);
    else notice(t("No presets here"));
    break;
  }
  case RowArea: {
    const int n = radioarea::Count - 1; // in the lists' order (radioarea::order)
    int at = radioarea::orderOf(d.area);
    int a = radioarea::order[at < 0 ? (dir > 0 ? 0 : n - 1) : (at + dir + n) % n];
    d.setRadio(config.radio()); // stepping through the areas starts each from the saved settings
    d.pathHash = config.pathHash;
    strlcpy(d.preset, config.preset, sizeof d.preset);
    strlcpy(d.region, config.region, sizeof d.region);
    d.area = a;
    radiopresets::areaChanged(d, config.area);
    break;
  }
  case RowFind:
    if(!regions::find()) notice(t("Radio offline"));
    break;
  case RowPrev: {
    if(!config.trial.set() && !config.previous.set()) {
      notice(t("No previous settings"));
      break;
    }
    String r = executeCommand(config.trial.set() ? "radio keep" : "radio previous");
    bool done = r.startsWith("OK");
    if(done) radioDraft.setRadio(config.radio());
    notice(done ? t("Radio settings changed") : r.startsWith("ERR radio busy") ? t("Radio busy, retry")
                                                                               : r.substring(4));
    break;
  }
  }
  dirty = true;
}
void radioSave() {
  if(!radioChanged()) {
    radioEdit = false;
    notice(t("Nothing to save"));
    return;
  }
  JsonDocument j;
  auto& d = radioDraft;
  j["frequency"] = d.frequency;
  j["bandwidth"] = d.bandwidth;
  j["sf"] = int(d.sf);
  j["cr"] = int(d.cr);
  j["power"] = int(d.power);
  j["hops"] = int(d.hops);
  j["relay"] = d.relay;
  j["path_hash"] = int(d.pathHash);
  j["region"] = d.region;
  j["preset"] = d.preset;
  if(d.area) j["area"] = radioarea::list[d.area].code;
  String r = applySettings(j.as<JsonObjectConst>());
  bool saved = r.startsWith("OK");
  if(saved) radioEdit = false;
  notice(saved ? t("Settings saved") : r.startsWith("ERR radio busy") ? t("Radio busy, retry")
                                                                      : r.substring(4));
}
void radioButton(bool click, bool hold) {
  if(radioEditing) {
    if(click) radioStep(1);
    else if(hold) {
      if(radioRow == RowFreq && radioDigit < FreqDigits - 1) radioDigit++;
      else {
        radioEditing = false;
        radioDigit = 0;
        // A country chosen: its presets next (when it has several), then Save.
        if(radioRow == RowArea) radioRow = radioDraft.area != radioarea::Other && radiopresets::offeredCount(radioDraft) > 1 ? RowPreset : RowSave;
        else if(radioRow == RowPreset) radioRow = RowSave;
      }
    }
    return;
  }
  if(click) {
    radioRow = (radioRow + 1) % RadioRows;
    return;
  }
  if(!hold) return;
  if(radioRow == RowSave) radioSave();
  else if(radioRow == RowCancel) radioEdit = false;
  else if(radioRow == RowRelay || radioRow == RowFind || radioRow == RowPrev) radioStep(1);
  else {
    radioEditing = true;
    radioDigit = 0;
  }
}
// The device mode choice ends; after boot, the radio editor on its Area row follows while no area is chosen (the
// board only listens until then).
void rolePickDone() {
  bool boot = rolePickFlow;
  rolePick = rolePickBoot = rolePickFlow = false;
  if(!boot || config.area != radioarea::Unset) return;
  openRadio();
  radioRow = RowArea;
  notice(t("Choose the radio area"));
}
// The key hints of the radio screen: what a click and a hold do now.
String radioHint() {
  if(radioEditing) return radioRow == RowFreq ? t("click-digit+ hold-next") : t("click-change hold-done");
  return radioRow == RowSave ? t("click-next hold-save") : radioRow == RowCancel ? t("click-next hold-leave")
                                                                                 : t("click-next hold-change");
}

#if MM_WARDRIVE
// Wardrive (Wardrive.h): its summary or the repeaters heard (wardriveList); hold opens the menu.
bool wardriveList = false;
String wdHash(const uint8_t* h, uint8_t size) {
  String s;
  char b[3];
  for(uint8_t i = 0; i < size && i < 3; i++) {
    snprintf(b, 3, "%02X", h[i]);
    s += b;
  }
  return s;
}
String wdSnr(int8_t q) {
  char b[12];
  snprintf(b, sizeof b, "%+.1f", q / 4.0f);
  return b;
}
String wdMode() {
  if(!wardrive::running()) return t("Off");
  String s;
  if(wardrive::settings.passive) s = t("Listening");
  if(wardrive::settings.ping) s += String(s.length() ? " + " : "") + t("pings");
  if(wardrive::settings.nets) s += String(s.length() ? " + " : "") + "Wi-Fi";
  return s;
}
String wdPosition() {
  int32_t lat, lon;
  if(!wardrive::position(lat, lon)) return t("No position: no GPS fix");
  return "GPS " + String(lat / 1e6, 5) + " " + String(lon / 1e6, 5);
}
String wdCounts() {
  String s = plural(wardrive::points(), "point", "points");
  if(wardrive::settings.nets || wardrive::nets()) s += " · Wi-Fi " + String(wardrive::nets());
  return s;
}
String wdLast() {
  const auto& r = wardrive::last();
  if(wardrive::pinging()) return t("Ping: listening...");
  if(!r.done) return t("No pings yet");
  if(!r.count) return t("Ping: nobody repeated");
  return t("Ping: ") + String(r.count) + t(" rpt, ") + wdHash(r.hash, r.size) + " " + wdSnr(r.snr);
}
unsigned wdOrder(unsigned* order, const wardrive::Repeater*& list) {
  unsigned n = wardrive::repeaters(list);
  for(unsigned i = 0; i < n; i++) order[i] = i;
  std::sort(order, order + n, [&](unsigned a, unsigned b) {unsigned x=list[a].echoes*4+list[a].rx,y=list[b].echoes*4+list[b].rx;return x!=y?x>y:list[a].snr>list[b].snr; });
  return n;
}
#endif
// Actions: a screen with one action runs it on hold; several open a menu.
enum Act { ActFormat,
           ActJoin,
           ActJoinHeard,
           ActWrite,
           ActChess,
           ActChessOpen,
           ActChessNext,
           ActCheckers,
           ActSea,
           ActDuelOpen,
           ActDuelNext,
           ActSound,
           ActRole,
           ActForward,
           ActAdvert,
           ActReplyOk,
           ActReplyAck,
           ActOlder,
           ActNewer,
           ActNextNode,
           ActNodeOk,
           ActResetPath,
           ActGps,
           ActPosition,
           ActPosAdvert,
           ActPosPrecision,
           ActWifi,
           ActBle,
           ActLanguage,
           ActBattery,
           ActScreen,
           ActContrast,
           ActSelfTest,
           ActHoming,
           ActNextSignal,
           ActStopHoming,
           ActResetPeak,
           ActCsiBeacon,
           ActCsiSensor,
           ActCalibrate,
           ActPetCuddle,
           ActPetFeed,
           ActPetHeal,
           ActPetEgg,
           ActPetDeath,
           ActPetAdopt,
           ActPetRelease,
           ActPeopleMinus,
           ActPeopleNext,
           ActPeopleAdd,
           ActPeopleDelete,
           ActPeopleReset,
           ActPeopleBle,
           ActPeopleWifi,
           ActPeopleWindow,
           ActPeopleRssi,
           ActPeoplePersonal,
           ActPeopleClear,
           ActPeopleExit,
           ActQuick,
           ActNotify,
           ActNotifyLed,
           ActNotifyWake,
           ActNotifyPopup,
           ActNotifyFailed,
           ActPowerOff,
           ActRadio,
           ActDiceRoll,
           ActDiceSaved,
           ActDiceNextSaved,
           ActDiceCount,
           ActDiceType,
           ActDiceMod,
           ActDiceHero,
           ActDiceMode,
           ActDiceGridMore,
           ActDiceGridFive,
           ActDiceGridRow,
           ActDiceGridType,
           ActDiceThreshold,
           ActDicePlus1,
           ActDiceMinus1,
           ActDicePlus5,
           ActDiceMinus5,
           ActDiceNextCounter,
           ActDiceAddCounter,
           ActDiceTap,
           ActDiceAct,
           ActDicePrevBlock,
           ActDiceAccept,
           ActDiceDecline,
           ActDiceExit,
           ActRemoteLogin,
           ActRemoteStatus,
           ActTrace,
           ActTrackNode,
           ActWardriveRun,
           ActWardrivePing,
           ActWardriveView,
           ActWardriveNets,
           ActDoubleBack,
           ActUnits,
           ActTimeFormat,
           ActClose };
constexpr unsigned MenuMax = 14;
#if MM_DICE
#include "games/dice/UiDiceCompact.inc"
#endif
// Channels are added on the web page or over USB; here: an invitation in a message and a hashtag heard on air.
const onair::Channel* heardTag() { return onair::count && onair::list[0].name[0] ? &onair::list[0] : nullptr; } // the named ones are first
String channelTag(uint64_t id) {
  const channels::Channel* c = meshRadio.channel(id);
  return channels::isPublic(c ? c->secret : channels::publicSecret) ? String(" #") : " " + String(c->name[0] == '#' ? "" : "#") + c->name;
}
String messageText(const ChatMessage& m) {
  String name;
  uint8_t key[16];
  return channels::parseLink(m.text, name, key) ? t("Invitation to channel ") + name : String(m.text);
}
void joinedNotice(MeshRadio::ChannelResult r, const String& name) { notice(r == MeshRadio::ChannelAdded ? t("Joined ") + name : r == MeshRadio::ChannelExists ? t("Already in ") + name
                                                                                                                              : r == MeshRadio::ChannelFull   ? t("8 channels at most")
                                                                                                                                                              : t("Not joined")); }
unsigned actions(Act* out) {
  unsigned n = 0;
  switch(page) {
  case Home:
    // Storage left by another firmware: the key, settings and contacts are in NVS, the history and games
    // are not kept.
    if(!hardware.fsOk) out[n++] = ActFormat;
    out[n++] = ActAdvert;
    if(config.role != RoleNormal) {
      out[n++] = ActForward;
      out[n++] = ActRole;
    }
    break;
  case Messages: {
    String name;
    uint8_t key[16];
    const ChatMessage* m = shownMessage();
    if(m && channels::parseLink(m->text, name, key) && !meshRadio.channel(channels::idOf(key))) out[n++] = ActJoin;
  }
    if(heardTag()) out[n++] = ActJoinHeard;
    if(meshRadio.historyCount) {
      out[n++] = ActReplyOk;
      out[n++] = ActReplyAck;
      out[n++] = ActOlder;
      out[n++] = ActNewer;
      out[n++] = ActQuick;
    }
    break;
  case Nodes:
    if(Peer* p = shownNode()) {
      out[n++] = ActNextNode;
      if(p->type == 1) {
        if(MM_CHESS) out[n++] = ActChess;
        if(MM_CHECKERS) out[n++] = ActCheckers;
        if(MM_SEA) out[n++] = ActSea;
      } // games with a chat contact
      if(p->type == 1) out[n++] = ActNodeOk;
      if(p->type == 2 || p->type == 3) {
        out[n++] = ActRemoteLogin;
        out[n++] = ActRemoteStatus;
      } // with the saved password, else as a guest
      if(p->type == 2) out[n++] = ActTrackNode; // homing on the radar, asking it to answer
      if(remote::traceable(p->id)) out[n++] = ActTrace;
      if(p->pathLength != 255) out[n++] = ActResetPath;
    }
    out[n++] = ActAdvert;
    break;
  case Chess:
#if MM_CHESS
  {
    ChessMatch* games[ChessNet::MaxMatches];
    unsigned g = chessGames(games);
    if(g) {
      out[n++] = ActChessOpen;
      if(g > 1) out[n++] = ActChessNext;
    }
  }
#endif
  break;
  case CheckersPage:
  case SeaPage:
#if MM_DUEL
  {
    Duel* games[DuelNet::Max];
    unsigned g = duelGames(duelKind(), games);
    if(g) {
      out[n++] = ActDuelOpen;
      if(g > 1) out[n++] = ActDuelNext;
    }
  }
#endif
  break;
  case Signals:
    if(radar.csi == Radar::CsiSensor) {
      out[n++] = ActCalibrate;
      out[n++] = ActCsiSensor;
    } else if(radar.tracking) {
      out[n++] = ActStopHoming;
      out[n++] = ActResetPeak;
    } else {
      out[n++] = ActCsiBeacon;
      if(radar.csi == Radar::CsiOff) {
        out[n++] = ActCsiSensor;
        if(radar.count) {
          out[n++] = ActHoming;
          out[n++] = ActNextSignal;
        }
      }
    }
    break; // CSI first: the beacon is the usual Heltec role
#if MM_PET
  case PetPage:
    if(!creature.has()) {
      out[n++] = ActPetAdopt;
      break;
    } // a pet is optional
    if(!creature.alive()) out[n++] = ActPetEgg;
    else {
      out[n++] = ActPetCuddle;
      if(creature.s.stage != pet::Egg) {
        out[n++] = ActPetFeed;
        if(creature.s.health < 800) out[n++] = ActPetHeal;
      }
    }
    out[n++] = ActPetDeath;
    out[n++] = ActPetRelease;
    break;
#endif
#if MM_DICE
  case DicePage: n = diceActions(out); break;
#endif
  case Gps:
    out[n++] = ActGps;
    out[n++] = ActPosition;
    out[n++] = ActPosAdvert;
    out[n++] = ActPosPrecision;
    break;
  case Wifi: out[n++] = ActWifi; break;
  case Ble: out[n++] = ActBle; break;
  case Settings:
    out[n++] = ActRadio;
    out[n++] = ActLanguage;
    out[n++] = ActBattery;
    out[n++] = ActScreen;
    out[n++] = ActContrast;
    out[n++] = ActDoubleBack;
    out[n++] = ActUnits;
    out[n++] = ActTimeFormat;
    out[n++] = ActRole;
    out[n++] = ActPowerOff;
    out[n++] = ActNotify;
    break;
  case PeoplePage:
    out[n++] = ActPeopleMinus;
    if(people::tally.count > 1) out[n++] = ActPeopleNext;
    if(people::tally.count < people::Counters) out[n++] = ActPeopleAdd;
    out[n++] = ActPeopleReset;
    if(people::tally.count > 1) out[n++] = ActPeopleDelete;
    out[n++] = ActPeopleBle;
    out[n++] = ActPeopleWifi;
    out[n++] = ActPeopleWindow;
    out[n++] = ActPeopleRssi;
    out[n++] = ActPeoplePersonal;
    out[n++] = ActPeopleClear;
    out[n++] = ActPeopleExit;
    break;
#if MM_WARDRIVE
  case WardrivePage:
    out[n++] = ActWardriveRun;
    if(wardrive::running()) out[n++] = ActWardrivePing;
    out[n++] = ActWardriveView;
    out[n++] = ActWardriveNets;
    break;
#endif
  case NotifyPage:
    if(pins::led >= 0) out[n++] = ActNotifyLed;
    out[n++] = ActNotifyWake;
    out[n++] = ActNotifyPopup;
    out[n++] = ActNotifyFailed;
    break;
  case Modules:
    if(!hardware.fsOk) out[n++] = ActFormat;
    out[n++] = ActSelfTest;
    break; // FS ERR is shown here
  }
  if(n > 1) out[n++] = ActClose;
  return n;
}
bool keepsMenu(Act a) {
#if MM_DICE
  if(a >= ActDiceRoll && a <= ActDiceExit) return diceKeeps(a);
#endif
  return (a == ActPeopleDelete && tallyArmed) || a == ActFormat || a == ActPowerOff || a == ActSound || a == ActNextSignal || a == ActOlder || a == ActNewer || a == ActNextNode || a == ActChessNext || a == ActDuelNext || a == ActLanguage || a == ActBattery || a == ActPosAdvert || a == ActPosPrecision || a == ActDoubleBack || a == ActScreen || a == ActContrast || a == ActPetDeath || a == ActPetRelease;
}
String flag(bool value) { return value ? t("On") : t("Off"); }
String actName(Act a) {
  if(a >= ActPeopleMinus && a <= ActPeopleExit) {
    switch(a) {
    case ActPeopleMinus: return "-1";
    case ActPeopleNext: return t("Next: ") + people::name((people::tally.current + 1) % people::tally.count);
    case ActPeopleAdd: return t("New counter");
    case ActPeopleDelete: return tallyArmed ? t("Hold again: delete") : t("Delete this counter");
    case ActPeopleReset: return t("Reset to 0");
    case ActPeopleBle: return "BLE: " + flag(people::settings.ble);
    case ActPeopleWifi: return "Wi-Fi: " + flag(people::settings.wifi);
    case ActPeopleWindow: return t("Window: ") + String(people::settings.window) + "s";
    case ActPeopleRssi: return "RSSI: " + String(people::settings.rssi);
    case ActPeoplePersonal: return t("Phones/watches only: ") + flag(people::settings.personal);
    case ActPeopleClear: return t("Clear device window");
    default: return "< " + t("Exit");
    }
  }

#if MM_DICE
  if(a >= ActDiceRoll && a <= ActDiceExit) return diceActName(a);
#endif
  const ChatMessage* m = shownMessage();
  bool publicChat = m && channels::isChannel(m->destination);
  switch(a) {
  case ActQuick: return t("Quick send");
#if MM_WARDRIVE
  case ActWardriveRun: return wardrive::running() ? t("Stop wardrive") : t("Start: listen + ping");
  case ActWardrivePing: return t("Ping now");
  case ActWardriveView: return wardriveList ? t("Show summary") : t("Repeaters heard");
  case ActWardriveNets: return "Wi-Fi/BLE: " + flag(wardrive::settings.nets);
#endif
  case ActNotify: return t("Notifications");
  case ActNotifyLed:
  case ActNotifyWake:
  case ActNotifyPopup: {
    uint8_t mode = a == ActNotifyLed ? config.notifyLed : a == ActNotifyWake ? config.notifyWake
                                                                             : config.notifyPopup;
    return (a == ActNotifyLed ? String("LED: ") : a == ActNotifyWake ? t("Wake: ")
                                                                     : t("Popup: ")) +
           (mode == 0 ? t("off") : mode == 1 ? t("all")
                                             : String("@"));
  }
  case ActNotifyFailed: return t("TX alert: ") + (config.notifyFailed ? t("on") : t("off"));
  case ActWrite: return page == Nodes                          ? t("Write message...")
                        : page == Messages && m && !publicChat ? t("Write reply...")
                                                               : t("Write to channel...");
  case ActFormat: return t("Create storage...");
  case ActJoin: {
    String name;
    uint8_t key[16];
    channels::parseLink(m ? m->text : "", name, key);
    return t("Join ") + name;
  }
  case ActJoinHeard: {
    const onair::Channel* h = heardTag();
    return t("Join heard ") + (h ? h->name : "");
  }
  case ActChess: return t("Chess: invite");
  case ActChessOpen: return t("Open game");
  case ActChessNext: return t("Next game");
  case ActCheckers: return t("Checkers: invite");
  case ActSea: return t("Sea battle: invite");
  case ActDuelOpen: return t("Open game");
  case ActDuelNext: return t("Next game");
  case ActSound: return config.sound ? t("Sound: on") : t("Sound: off");
  case ActRole: return t("Device mode...");
  case ActForward: return meshServer.view().forwarding ? t("Forwarding: off") : t("Forwarding: on");
  case ActAdvert: return t("Announce node");
  case ActReplyOk: return t("Reply: OK") + String(publicChat ? " #" : "");
  case ActReplyAck: return t("Reply: Got it");
  case ActOlder: return t("Older message");
  case ActNewer: return t("Newer message");
  case ActNextNode: return t("Next node");
  case ActNodeOk: return t("Send: OK");
  case ActResetPath: return t("Reset path");
  case ActRemoteLogin: {
    Peer* p = shownNode();
    return p && remote::saved(p->id) ? t("Log in") : t("Log in as guest");
  }
  case ActRemoteStatus: return t("Server status");
  case ActTrace: return t("Trace route");
  case ActTrackNode: return t("Track (radar)");
  case ActGps: return config.gps ? t("Turn GPS off") : t("Turn GPS on");
  case ActPosition: return t("Share position");
  case ActPosAdvert: return config.posAdvert ? t("Adverts: with position") : t("Adverts: no position");
  case ActPosPrecision: {
    return config.posPrecision && config.posPrecision < position::PrecisionCount ? t("Precision: about ") + units::precision(config.posPrecision) : t("Precision: exact");
  }
  case ActWifi: return portalActive() ? t("Turn Wi-Fi off") : t("Turn Wi-Fi on");
  case ActBle: return bleActive() ? t("Turn BLE off") : t("Turn BLE on");
  case ActLanguage: return t("Language: ") + langNames[config.lang < LangCount ? config.lang : 0];
  case ActBattery: return config.batteryVolts ? t("Battery: volts") : t("Battery: percent");
  case ActDoubleBack: return config.doubleBack ? t("Double click: back") : t("Double click: off");
  case ActTimeFormat: return config.hour12 ? t("Time: 12-hour") : t("Time: 24-hour");
  case ActUnits: return config.imperial ? t("Units: feet, miles") : t("Units: metres, km");
  case ActScreen: return t("Screen off: ") + (config.dimAfter ? String(config.dimAfter) + t(" s") : t("never"));
  case ActContrast: return t("Contrast: ") + String(config.brightness);
  case ActHoming: {
    int i = shownSignal();
    return t("Home in: ") + (i >= 0 ? signalName(radar.targets[i]) : String("-"));
  }
  case ActNextSignal: return t("Next signal");
  case ActCsiBeacon: return radar.csi == Radar::CsiBeacon ? t("Stop beacon") : t("CSI beacon: on");
  case ActCsiSensor: return radar.csi == Radar::CsiSensor ? t("CSI motion: off") : t("CSI sensor");
  case ActCalibrate: return t("Calibrate (10 s still)");
  case ActStopHoming: return t("Stop homing");
  case ActResetPeak: return t("Reset peak");
  case ActPetCuddle: return creature.s.stage == pet::Egg ? t("Knock") : t("Pet");
  case ActPetFeed: return t("Feed a snack: ") + String(creature.s.snacks);
  case ActPetHeal: return t("Heal");
  case ActPetEgg: return t("New egg");
  case ActPetAdopt: return t("Start a pet");
  case ActPetRelease: return t("Let it go...");
  case ActPetDeath: return creature.s.mortal ? t("Death: on") : t("Death: off");
  case ActPowerOff: return t("Turn off...");
  case ActRadio: return t("Radio...");
  case ActSelfTest: return t("Encryption test");
  case ActClose: return t("< Close menu");
  default: break;
  }
  return "";
}
void reply(const String& text) {
  const ChatMessage* m = shownMessage();
  if(!m) return;
  uint64_t to = channels::isChannel(m->destination) ? m->destination : m->outgoing ? m->destination
                                                                                   : m->source;
  bool sent = to != meshRadio.nodeId && meshRadio.sendMessage(text, to);
  notice(sent ? t("Reply ") + text + t(" queued") : t("Reply not queued"));
}
void run(Act a) {
  if(a != ActPeopleDelete) tallyArmed = 0;
  if(a >= ActPeopleMinus && a <= ActPeopleExit) {
    if(a == ActPeopleMinus) {
      people::change(-1);
      return;
    }
    if(a == ActPeopleNext) {
      people::select((people::tally.current + 1) % people::tally.count);
      return;
    }
    if(a == ActPeopleAdd) {
      if(people::add()) notice(people::name(people::tally.current));
      return;
    }
    if(a == ActPeopleDelete) {
      if(tallyArmed && millis() - tallyArmed < 5000) {
        tallyArmed = 0;
        String gone = people::name(people::tally.current);
        if(people::remove(people::tally.current)) notice(t("Deleted: ") + gone);
      } else tallyArmed = millis();
      return;
    }
    if(a == ActPeopleExit) {
      showPage(nextPage());
      return;
    }
    JsonDocument d;
    d["action"] = a == ActPeopleReset ? "reset" : a == ActPeopleClear ? "window_reset"
                                                                      : "settings";
    if(a == ActPeopleBle) d["ble"] = !people::settings.ble;
    if(a == ActPeopleWifi) d["wifi"] = !people::settings.wifi;
    if(a == ActPeopleWindow) d["window"] = people::settings.window == 30 ? 60 : people::settings.window == 60 ? 300
                                                                                                              : 30;
    if(a == ActPeopleRssi) d["rssi"] = people::settings.rssi >= -40 ? -100 : people::settings.rssi + 5;
    if(a == ActPeoplePersonal) d["personal_only"] = !people::settings.personal;
    String r = people::command(d.as<JsonObjectConst>());
    notice(!r.startsWith("OK") ? r : a == ActPeopleReset ? t("Counter reset")
                                   : a == ActPeopleClear ? t("New device window")
                                                         : actName(a));
    return;
  }

#if MM_DICE
  if(a >= ActDiceRoll && a <= ActDiceExit) {
    diceRun(a);
    return;
  }
#endif
  switch(a) {
  case ActQuick: {
    const ChatMessage* m = shownMessage();
    if(m) {
      quickReplyTo = channels::isChannel(m->destination) ? m->destination : m->outgoing ? m->destination
                                                                                        : m->source;
      quickReply = true;
      showPage(QuickPage);
      appOpen = true;
      quickIndex = 1;
    }
    break;
  }
  case ActNotify: showPage(NotifyPage); break;
#if MM_WARDRIVE
  case ActWardriveRun:
  case ActWardriveNets: {
    JsonDocument d;
    d["action"] = a == ActWardriveRun && wardrive::running() ? "stop" : "settings";
    if(a == ActWardriveNets) d["nets"] = !wardrive::settings.nets;
    else if(!wardrive::running()) {
      d["passive"] = true;
      d["ping"] = true;
    }
    String r = wardrive::command(d.as<JsonObjectConst>());
    notice(r.startsWith("ERR") ? r : a == ActWardriveNets ? "Wi-Fi/BLE: " + flag(wardrive::settings.nets)
                                   : wardrive::running()  ? t("Wardrive on")
                                                          : t("Wardrive off"));
    break;
  }
  case ActWardrivePing: {
    int32_t lat, lon;
    notice(wardrive::ping() ? t("Ping queued") : !wardrive::position(lat, lon) ? t("No position yet")
                                                                               : t("A ping is under way"));
    break;
  }
  case ActWardriveView: wardriveList = !wardriveList; break;
#endif
  case ActNotifyLed: notice(applyOne("notify_led", (config.notifyLed + 1) % 3)); break;
  case ActNotifyWake: notice(applyOne("notify_wake", (config.notifyWake + 1) % 3)); break;
  case ActNotifyPopup: notice(applyOne("notify_popup", (config.notifyPopup + 1) % 3)); break;
  case ActNotifyFailed: notice(applyOne("notify_failed", !config.notifyFailed)); break;
  case ActFormat: {
    static uint32_t armed = 0;
    if(!armed || millis() - armed > 5000) {
      armed = millis();
      notice(t("Hold again: erase"));
      break;
    }
    armed = 0;
    String r = executeCommand("fsformat");
    if(r.startsWith("OK")) executeCommand("restart");
    notice(r.startsWith("OK") ? t("Storage created, restart") : r);
    break;
  }
  case ActJoin: {
    const ChatMessage* m = shownMessage();
    String name;
    uint8_t key[16];
    if(m && channels::parseLink(m->text, name, key)) joinedNotice(meshRadio.joinLink(m->text), name);
    break;
  }
  case ActJoinHeard: {
    const onair::Channel* h = heardTag();
    if(h) {
      String name = h->name;
      joinedNotice(meshRadio.joinHashtag(name), name);
    }
    break;
  }
  case ActWrite:
    break;
#if MM_CHESS
  case ActChess:
    if(Peer* p = shownNode()) { // the board shows the invitation; no news popup for it
      uint32_t before = chessNet.events;
      ChessMatch* m = chessNet.invite(p->id, 2);
      if(m) {
        showPage(Chess);
        openChess(m);
        notice(t("Challenge sent"));
      } else if(chessNet.events != before) notice(chessNet.event);
      chessSeen = chessNet.events;
    }
    break;
  case ActChessOpen: {
    ChessMatch* games[ChessNet::MaxMatches];
    unsigned g = chessGames(games);
    if(g) openChess(games[chessSel % g]);
    break;
  }
  case ActChessNext:
    chessSel++;
    menuIndex = 0;
    break;
#endif
#if MM_DUEL
  case ActCheckers:
  case ActSea:
    if(Peer* p = shownNode()) { // the game screen shows the invitation; no news popup for it
      uint32_t before = duels.events;
      Duel* g = duels.invite(p->id, a == ActSea ? Duel::Sea : Duel::Checkers);
      if(g) {
        showPage(duelPageOf(*g));
        openDuel(g);
        notice(t("Challenge sent"));
      } else if(duels.events != before) notice(duels.event);
      duelSeen = duels.events;
    }
    break;
  case ActDuelOpen: {
    Duel* games[DuelNet::Max];
    unsigned g = duelGames(duelKind(), games);
    if(g) openDuel(games[duelSel % g]);
    break;
  }
  case ActDuelNext:
    duelSel++;
    menuIndex = 0;
    break;
#endif
  case ActRole: openRolePick(false); break;
  case ActRadio: openRadio(); break;
  case ActForward: {
    String r = meshServer.command(meshServer.view().forwarding ? "set repeat off" : "set repeat on");
    notice(r.startsWith("OK") ? (meshServer.view().forwarding ? t("Forwarding on") : t("Forwarding off")) : r);
    break;
  }
  case ActAdvert: notice(meshRadio.sendHello() ? t("Node announced") : t("Announcement failed")); break;
  case ActReplyOk: reply("OK"); break;
  case ActReplyAck: reply(t("Got it")); break;
  case ActOlder:
    messageOffset++;
    shownMessage();
    break;
  case ActNewer: messageOffset = max(0, messageOffset - 1); break;
  case ActNextNode:
    nodeIndex++;
    menuIndex = 0;
    break;
  case ActNodeOk: {
    Peer* p = shownNode();
    bool sent = p && meshRadio.sendMessage("OK", p->id);
    notice(sent ? t("OK queued") : t("Not queued"));
    break;
  }
  case ActResetPath: {
    Peer* p = shownNode();
    notice(p && !meshRadio.busy() && meshRadio.resetPath(p->id) ? t("Path reset") : t("Path reset failed"));
    break;
  }
  case ActRemoteLogin:
  case ActRemoteStatus:
  case ActTrace: {
    Peer* p = shownNode();
    bool sent = p && (a == ActRemoteLogin ? remote::login(p->id, "") : a == ActRemoteStatus ? remote::status(p->id)
                                                                                            : remote::traceTo(p->id));
    notice(sent ? t("Sent, waiting") : t("Not sent"));
    break;
  }
  case ActGps: notice(applyOne("gps", !config.gps).startsWith("OK") ? "GPS: " + String(config.gps ? t("on") : t("off")) : t("Radio busy, retry")); break;
  case ActPosition: notice(meshRadio.sendPosition() ? t("Position shared") : t("Needs a GPS fix")); break;
  case ActPosAdvert: applyOne("pos_advert", !config.posAdvert); break;
  case ActPosPrecision: applyOne("pos_precision", position::Codes[(config.posPrecision + 1) % position::PrecisionCount]); break;
  case ActWifi: portalToggle(); break;
  case ActBle:
    bleToggle();
    if(bleRestartSaves()) notice(t("BLE off: restart saves battery"));
    break;
  case ActSound:
    applyOne("sound", !config.sound);
    hardware.beep();
    break;
  case ActLanguage: applyOne("lang", langCodes[langStep(config.lang, 1)]); break;
  case ActBattery: applyOne("battery_volts", !config.batteryVolts); break;
  case ActDoubleBack: applyOne("double_back", !config.doubleBack); break;
  case ActTimeFormat: applyOne("time_format", config.hour12 ? "24h" : "12h"); break;
  case ActUnits: applyOne("units", config.imperial ? "metric" : "imperial"); break;
  case ActScreen: {
    const uint16_t steps[] = {0, 15, 30, 60, 120, 300};
    int i = 0;
    while(i < 5 && steps[i] != config.dimAfter) i++;
    applyOne("dim_after", steps[(i + 1) % 6]);
    break;
  }
  case ActContrast: {
    const uint8_t steps[] = {10, 60, 150, 255};
    int i = 0;
    while(i < 3 && steps[i] < config.brightness) i++;
    applyOne("brightness", steps[(i + 1) % 4]);
    break;
  }
  case ActHoming: {
    int i = shownSignal();
    signalManual = true;
    if(i >= 0 && radar.track(i)) {
      pingedSamples = radar.samples;
      notice(t("Homing started"));
    }
    break;
  }
  case ActNextSignal: {
    int i = shownSignal();
    signalManual = true;
    radar.hold(); // the next one is the row below, also after the menu
    if(i >= 0) {
      i = (i + 1) % radar.count;
      signalId = radar.targets[i].id;
      signalKind = radar.targets[i].kind;
    }
    menuIndex = 0;
    break;
  }
  case ActStopHoming: radar.untrack(); break;
  case ActTrackNode: {
    Peer* p = shownNode();
    uint64_t id = p ? p->id : 0;
    if(!id) break;
    showPage(Signals); // opens the radar
    signalManual = true;
    if(radar.trackNode(id)) {
      pingedSamples = radar.samples;
      notice(t("Homing started"));
    }
    break;
  }
  case ActResetPeak:
    radar.resetPeak();
    notice(t("Peak reset"));
    break;
  case ActCsiBeacon: radar.setCsi(radar.csi == Radar::CsiBeacon ? Radar::CsiOff : Radar::CsiBeacon); break;
  case ActCsiSensor: radar.setCsi(radar.csi == Radar::CsiSensor ? Radar::CsiOff : Radar::CsiSensor); break;
  case ActCalibrate:
    if(radar.beaconHeard()) {
      radar.calibrate();
      notice(t("Calibrating 10 s"));
    } else notice(t("No beacon heard"));
    break;
#if MM_PET
  case ActPetCuddle: creature.cuddle(); break;
  case ActPetFeed: creature.feed(); break;
  case ActPetHeal: creature.heal(); break;
  case ActPetEgg: creature.newEgg(); break; // it answers in its bubble
  case ActPetDeath: notice(creature.setMortal(!creature.s.mortal)); break;
  case ActPetAdopt:
    creature.newEgg();
    menuOpen = false;
    break;
  case ActPetRelease: {
    static uint32_t armed = 0;
    if(!armed || millis() - armed > 5000) {
      armed = millis();
      notice(t("Hold again: let it go"));
      break;
    }
    armed = 0;
    notice(creature.release());
    menuOpen = false;
    break;
  }
#endif
  case ActPowerOff: {
    static uint32_t armed = 0;
    if(!armed || millis() - armed > 5000) {
      armed = millis();
      notice(t("Hold again: turn off"));
      break;
    }
    armed = 0;
    powerOff();
    menuOpen = false;
    break;
  }
  case ActClose:
  default: break;
  case ActSelfTest: {
    bool valid = meshRadio.selfTest();
    meshRadio.event = valid ? "Encryption test OK" : "Encryption test FAILED";
    notice(valid ? t("Encryption: OK") : t("Encryption: ERROR"));
    break;
  }
  }
}

// HUD: title on the left; unread, GPS, links, signal and battery on the right.
void header(const String& title) {
  auto& c = *hardware.canvas;
  int x = 127;
  unsigned mv = hardware.batteryMv;
  // Measured battery: volts or the charge estimate as text; the icon stays for no battery and for USB power.
  if(mv && (config.batteryVolts || mv <= 4250)) {
    String v = config.batteryVolts ? String(mv / 1000.f, 2) + "V" : String(batteryPercent(mv)) + "%";
    sayRight(x + 1, 7, v);
    x -= width(v, small) + 3;
  } else {
    unsigned pct = batteryPercent(mv);
    c.drawRect(x - 12, 1, 12, 7, 1);
    c.drawFastVLine(x, 3, 3, 1);
    if(mv > 4250) {
      c.drawLine(x - 8, 2, x - 6, 4, 1);
      c.drawLine(x - 6, 4, x - 4, 4, 1);
      c.drawLine(x - 4, 4, x - 2, 6, 1);
    } else if(mv) c.fillRect(x - 10, 3, max(1u, 8 * pct / 100), 3, 1);
    x -= 16;
  }
  bool fresh = meshRadio.lastRxAt && millis() - meshRadio.lastRxAt < 600000;
  unsigned level = !meshRadio.ready || !fresh ? 0 : meshRadio.lastSnr >= 5  ? 4
                                                  : meshRadio.lastSnr >= 0  ? 3
                                                  : meshRadio.lastSnr >= -5 ? 2
                                                                            : 1;
  for(unsigned k = 0; k < 4; k++) {
    int h = 2 + k * 2;
    if(k < level) c.fillRect(x - 14 + k * 4, 8 - h, 3, h, 1);
    else c.drawPixel(x - 13 + k * 4, 7, 1);
  }
  if(!meshRadio.ready) c.drawLine(x - 15, 0, x - 1, 8, 1);
  x -= 18;
  if(config.gps) {
    c.drawCircle(x - 3, 3, 2, 1);
    if(hardware.gpsFix()) c.fillCircle(x - 3, 3, 2, 1);
    c.drawLine(x - 5, 4, x - 3, 8, 1);
    c.drawLine(x - 1, 4, x - 3, 8, 1);
    x -= 8;
  }
  if(portalActive()) {
    for(int r : {2, 4, 6})
      for(int a = -45; a <= 45; a += 15) c.drawPixel(x - 4 + roundf(r * sinf(a * M_PI / 180)), 8 - roundf(r * cosf(a * M_PI / 180)), 1);
    x -= 10;
  }
  if(bleActive()) {
    c.drawLine(x - 3, 0, x - 3, 8, 1);
    c.drawLine(x - 3, 0, x - 1, 2, 1);
    c.drawLine(x - 1, 2, x - 5, 6, 1);
    c.drawLine(x - 3, 8, x - 1, 6, 1);
    c.drawLine(x - 1, 6, x - 5, 2, 1);
    x -= 8;
  }
  if(config.quietNow()) { // quiet hours (do not disturb): a crescent moon
    c.fillCircle(x - 3, 4, 3, 1);
    c.fillCircle(x - 1, 3, 2, 0);
    x -= 9;
  }
  if(unreadCount) {
    String n = String(unreadCount);
    sayRight(x, 7, n);
    x -= width(n, small) + 1;
    c.drawRect(x - 9, 1, 9, 7, 1);
    c.drawLine(x - 9, 1, x - 5, 5, 1);
    c.drawLine(x - 1, 1, x - 5, 5, 1);
    x -= 12;
  }
  say(0, 7, clipped(title, max(3, (x - 2) / 5)), small);
  c.drawFastHLine(0, 10, 128, 1);
}
// The longest start of value that fits px with "..", measured in the font (fallback glyphs are wider than a column).
String fitted(const String& value, int px, const uint8_t* f) {
  if(width(value, f) <= px) return value;
  int room = px - width("..", f);
  unsigned i = 0, cut = 0;
  while(i < value.length()) {
    unsigned next = i;
    utf8Next(value, next);
    if(width(value.substring(0, next), f) > room) break;
    cut = i = next;
  }
  return value.substring(0, cut) + "..";
}
void footer(const String& hint) {
  auto& c = *hardware.canvas;
  int x = 1, cycle[AppEntriesMax + 1];
  unsigned n = pageCycle(cycle);
  int h = here();
#if MM_DICE
  if(diceTapOn()) n = 0; // counting: the button does not change the screen, the hint takes the row
#endif
  for(unsigned i = 0; i < n; i++) {
    if(cycle[i] == h) c.fillRect(x, 58, 2, 4, 1);
    else c.drawPixel(x, 61, 1);
    x += 3;
  }
  if(hint.length()) sayRight(128, 63, fitted(clipped(hint, 20), 128 - x, small));
}
String hint() {
#if MM_DICE
  if(diceTapOn()) return t("click+ hold- 5s:exit");
#endif
  Act acts[MenuMax];
  unsigned n = actions(acts);
  if(!n) return "";
  return n == 1 ? t("hold: ") + actName(acts[0]) : t("hold: menu");
}
unsigned quickTargetCount() { return quickSend::targetCount(); }
uint64_t quickTarget(unsigned i) { return quickSend::target(i); }
String quickName(uint64_t id) {
  const auto* ch = meshRadio.channel(id);
  const Peer* p = meshRadio.findContact(id);
  return ch ? String(ch->name) : p ? String(p->name)
                                   : t("Choose recipient");
}
String quickLabel(unsigned i) {
  if(!i) return t("Choose recipient");
  if(i <= quickSend::Count) return quickSend::state.text[i - 1][0] ? String(quickSend::state.text[i - 1]) : String("--");
  return "< " + t("Exit");
}
bool quickKey(int key) {
  if(page != QuickPage) return false;
  if(key == 0x86) {
    if(quickTargets) {
      quickTargets = false;
      quickIndex = 0;
    } else {
      quickReply = false;
      showPage(Home);
    }
    return true;
  }
  bool click = key == 13 || key == 0x82 || key == 0xb6, hold = key == 0xa3;
  if(click) {
    if(quickTargets) {
      unsigned n = quickTargetCount();
      if(n) quickTargetIndex = (quickTargetIndex + 1) % n;
    } else quickIndex = (quickIndex + 1) % (quickSend::Count + 2);
  }
  if(hold) {
    if(quickTargets) {
      if(!quickTargetCount()) {
        notice(t("No recipients"));
        quickTargets = false;
        quickIndex = 0;
        return true;
      }
      quickTargetIndex %= quickTargetCount();
      JsonDocument d;
      d["action"] = "target";
      d["to"] = meshRadio.idText(quickTarget(quickTargetIndex));
      String r = quickSend::command(d.as<JsonObjectConst>());
      notice(r);
      if(r.startsWith("OK")) {
        quickReply = quickTargets = false;
        quickIndex = 1;
      }
    } else if(!quickIndex) {
      quickTargets = true;
      quickTargetIndex = 0;
    } else if(quickIndex > quickSend::Count) {
      quickReply = false;
      showPage(nextPage());
    } else notice(quickSend::send(quickIndex - 1, quickReply ? quickReplyTo : 0));
  }
  return true;
}
void drawQuickMono() {
  auto& c = *hardware.canvas;
  if(quickTargets) {
    say(0, 20, fitted(t("Choose recipient"), 128, small), small);
    unsigned n = quickTargetCount();
    int first = max(0, min(int(quickTargetIndex) - 1, int(n) - 3));
    for(unsigned i = first; i < n && i < unsigned(first + 3); i++) {
      int y = 23 + (i - first) * 11;
      bool focus = i == quickTargetIndex;
      if(focus) c.fillRect(0, y, 128, 11, 1);
      say(2, y + 9, fitted(quickName(quickTarget(i)), 124, small), small, focus ? 0 : 1);
    }
    return;
  }
  bool focus = !quickIndex && appOpen;
  c.drawRoundRect(0, 12, 128, 17, 3, 1);
  if(focus) c.fillRoundRect(0, 12, 128, 17, 3, 1);
  say(3, 25, fitted(quickName(quickReply ? quickReplyTo : quickSend::state.to), 112, body), body, focus ? 0 : 1);
  c.fillTriangle(119, 17, 119, 23, 123, 20, focus ? 0 : 1);
  int first = max(1, min(int(quickIndex) - 1, int(quickSend::Count)));
  for(unsigned i = first; i <= quickSend::Count + 1 && i < unsigned(first + 2); i++) {
    int y = 31 + (i - first) * 13;
    bool selected = i == quickIndex && appOpen;
    if(selected) c.fillRect(0, y, 128, 13, 1);
    say(2, y + 10, fitted(quickLabel(i), 124, small), small, selected ? 0 : 1);
  }
}

void drawMenu() {
  auto& c = *hardware.canvas;
  Act acts[MenuMax];
  unsigned n = actions(acts);
  if(!n) {
    menuOpen = false;
    return;
  }
  menuIndex %= n;
  int first = max(0, min(menuIndex - 1, int(n) - 3));
  c.fillRect(0, 12, 128, 45, 0);
  c.drawRect(0, 12, 128, 45, 1);
  for(unsigned i = first; i < n && i < unsigned(first + 3); i++) {
    int y = 14 + (i - first) * 14;
    bool focus = int(i) == menuIndex;
    if(focus) c.fillRect(2, y, 124, 13, 1);
    say(5, y + 10, clipped(actName(acts[i]), 20), body, focus ? 0 : 1);
  }
  c.fillRect(0, 57, 128, 7, 0);
  footer(t("click-next hold-run"));
}
void drawPopup(const ChatMessage& m) {
  auto& c = *hardware.canvas;
  c.fillScreen(0);
  c.drawRect(3, 3, 11, 8, 1);
  c.drawLine(3, 3, 8, 7, 1);
  c.drawLine(13, 3, 8, 7, 1);
  say(18, 11, clipped(String(m.name) + (channels::isChannel(m.destination) ? channelTag(m.destination) : String()), 18), bold);
  textLines(messageText(m), 25, 3);
  sayRight(126, 62, t("click: close"));
}
String newsTitle() { return newsKind == 1 ? t("Checkers") : newsKind == 2 ? t("Sea battle")
                                                          : newsKind      ? t("Games")
                                                                          : t("Chess"); }
void drawChessPopup() {
  auto& c = *hardware.canvas;
  c.fillScreen(0);
  c.drawRect(0, 0, 128, 64, 1);
  if(newsKind == 2) {
    c.fillTriangle(3, 8, 13, 8, 11, 11, 1);
    c.fillRect(5, 8, 7, 3, 1);
    c.fillRect(7, 4, 3, 4, 1);
  } // a ship
  else if(newsKind == 1) {
    c.fillCircle(8, 7, 4, 1);
    c.drawCircle(8, 7, 2, 0);
  } // a draughts man
  else {
    c.fillCircle(8, 5, 2, 1);
    c.fillTriangle(8, 5, 5, 10, 11, 10, 1);
    c.fillRect(4, 10, 9, 2, 1);
  } // a pawn
  say(18, 11, newsTitle(), bold);
  textLines(chessPopupText, 25, 3);
  if(config.role == RoleNormal) sayRight(126, 62, t("hold: open the game"), small);
}
// Hold (OK) on news: the game it is about, or its game's list.
void openNews() {
  if(config.role != RoleNormal) return;
#if MM_CHESS
  if(!newsKind) {
    ChessMatch* m = chessNet.eventMatch;
    showPage(Chess);
    openChess(m && m->state != ChessMatch::Free ? m : nullptr);
  }
#endif
#if MM_DUEL
  if(newsKind) {
    Duel* g = duels.eventGame;
    if(g && g->state != Duel::Free) {
      showPage(duelPageOf(*g));
      openDuel(g);
    } else if(newsKind < 3) {
      showPage(newsKind == 2 ? SeaPage : CheckersPage);
      openDuel(nullptr);
    }
  }
#endif
}
void drawRolePick() {
  auto& c = *hardware.canvas;
  c.fillScreen(0);
  for(int r = 0; r < RoleCount; r++) {
    int y = 21 + r * 12;
    bool focus = r == roleSel;
    if(focus) c.fillRect(0, y - 10, 128, 12, 1);
    say(3, y, roleShort(r), body, !focus);
    if(r == config.role) sayRight(125, y, t("now"), small, !focus);
  }
  uint32_t gone = millis() - rolePickAt;
  unsigned left = gone >= 5000 ? 0 : (5000 - gone + 999) / 1000;
  header(t("Device mode"));
  sayRight(128, 63, rolePickBoot ? t("as now in ") + String(left) + t("s") : t("click-next hold-choose"), small);
  if(action.length() && millis() - actionAt < 3500) {
    c.fillRect(0, 36, 128, 20, 0);
    c.drawRect(0, 36, 128, 20, 1);
    say(3, 50, clipped(action, 20));
  }
  hardware.flush();
}
// Radio settings: three rows; the value being changed (or the frequency digit) drawn inverted.
void drawRadioEdit() {
  auto& c = *hardware.canvas;
  c.fillScreen(0);
  int first = max(0, min(radioRow - 1, RadioRows - 3));
  for(int r = first; r < first + 3; r++) {
    int y = 21 + (r - first) * 12;
    bool focus = r == radioRow;
    if(focus) c.fillRect(0, y - 10, 128, 12, 1);
    say(3, y, radioName(r), small, !focus);
    if(r >= RowSave) continue;
    String v = radioValue(radioDraft, r);
    if(!(focus && radioEditing && r == RowFreq)) // a long preset name gives way to the row's name
      while(v.length() > 1 && width(v, small) > 119 - width(radioName(r), small)) v.remove(v.length() - 1);
    int x = 125 - width(v, small);
    sayRight(125, y, v, small, !focus);
    if(radioValue(config, r) != v) c.fillRect(x - 4, y - 5, 2, 2, !focus); // changed, not saved yet
    if(focus && radioEditing) {
      unsigned a = 0, b = v.length();
      if(r == RowFreq) radioDigitSpan(v, a, b);
      int u = x + width(v.substring(0, a), small);
      String part = v.substring(a, b);
      c.fillRect(u - 1, y - 9, width(part, small) + 2, 11, 0);
      say(u, y, part, small, 1);
    }
  }
  header(t("Radio") + (radioChanged() ? " *" : ""));
  sayRight(128, 63, radioHint(), small);
  if(action.length() && millis() - actionAt < 3500) {
    c.fillRect(0, 36, 128, 20, 0);
    c.drawRect(0, 36, 128, 20, 1);
    say(3, 50, clipped(action, 20));
  }
  hardware.flush();
}
// Power off pending (Power.cpp): what turns the board on again.
String powerOnHint() {
  int way = powerOnWay();
  if(way < 0) return t("RESET or power switch");
  return t("hold ") + MM_BUTTON;
}
// The quick counter: the open card's name and count, a dot for every card and the devices nearby when counted.
String tallyNear() {
  String s;
  if(people::settings.ble) s = "BLE " + String(people::count(false)) + (people::saturated(false) ? "+" : "");
  if(people::settings.wifi) s += String(s.length() ? " " : "") + "Wi-Fi " + String(people::count(true)) + (people::saturated(true) ? "+" : "");
  return s;
}
void drawTallyMono() {
  auto& c = *hardware.canvas;
  const auto& k = people::tally;
  bool many = k.count > 1;
  say(0, 23, clipped(people::name(k.current), many ? 16 : 21), bold);
  if(many) sayRight(128, 22, String(k.current + 1) + "/" + String(k.count));
  String v = String(people::value());
  say(64 - width(v, u8g2_font_10x20_t_cyrillic) / 2, 44, v, u8g2_font_10x20_t_cyrillic);
  String near = tallyNear();
  if(near.length()) say(0, 54, clipped(near, many ? 25 - k.count : 25), small);
  if(many)
    for(unsigned i = 0; i < k.count; i++) {
      int x = 127 - (k.count - 1 - i) * 5 - 2;
      if(i == k.current) c.fillRect(x - 1, 50, 3, 3, 1);
      else c.drawPixel(x, 51, 1);
    }
}
bool farewell = false; // the board is about to turn off: the last frame
void drawOff() {
  auto& c = *hardware.canvas;
  c.fillScreen(0);
  say(0, 24, farewell ? t("Device is off") : t("Turning off..."), bold);
  say(0, 44, t("To turn on:"), small);
  say(0, 54, powerOnHint(), small);
  hardware.flush();
}
// Server home: role, radio, traffic and the passwords an owner needs for the MeshCore app.
void drawServerHome() {
  ServerView v = meshServer.view();
  bool room = config.role == RoleRoom;
  say(0, 21, roleShort(config.role), bold);
  if(meshRadio.ready) sayRight(128, 20, String(config.frequency, 3) + t(" MHz"));
  else sayRight(128, 20, hardware.fsOk ? t("Radio error") : t("No storage"));
  say(0, 31, room ? t("posts ") + String(v.posts) + t("  in ") + String(v.clients) : "RX " + String(meshRadio.rxCount) + " TX " + String(meshRadio.txCount) + t(" fwd ") + String(meshRadio.relayed), small);
  say(0, 40, t("admin ") + v.password, small);
  say(0, 49, (room ? t("room ") : t("guest ")) + (v.guest.length() ? v.guest : t("none")) + (v.forwarding ? "" : t("  no fwd")), small);
}
// What an app has for the player: unread messages, games waiting for a move or an answer.
unsigned appNews(int p) {
#if MM_CHESS
  if(p == Chess) return chessNet.waiting();
#endif
#if MM_DUEL
  if(p == CheckersPage || p == SeaPage) return duels.waiting(p == SeaPage ? Duel::Sea : Duel::Checkers);
#endif
  return p == Messages ? unreadCount : 0;
}
// A folder: its apps in one column, two when more than four; the one a hold (OK) opens lit.
void drawFolderMono() {
  auto& c = *hardware.canvas;
  uint8_t p[AppsMax];
  unsigned n = folderPages(folderAt, p), rows = n > 4 ? (n + 1) / 2 : n;
  if(rows > 4) rows = 4;
  int w = n > 4 ? 64 : 128;
  for(unsigned i = 0; i < n && i < rows * 2; i++) {
    int x = i / rows * 64, y = 13 + i % rows * 11;
    bool focus = i == 0;
    unsigned k = appNews(p[i]);
    String badge = k ? String(k) : String();
    if(focus) c.fillRect(x, y, w - 1, 11, 1);
    say(x + 2, y + 9, fitted(appName(p[i]), w - 6 - (k ? width(badge, small) + 3 : 0), small), small, !focus);
    if(k) sayRight(x + w - 3, y + 9, badge, small, !focus);
  }
}
void draw() {
  auto& c = *hardware.canvas;
  if(powerOffPending()) {
    drawOff();
    return;
  }
  if(rolePick) {
    drawRolePick();
    return;
  }
  if(radioEdit) {
    drawRadioEdit();
    return;
  }
  c.fillScreen(0);
  const ChatMessage* last = &incomingPopup;
  if(popupAt && millis() - popupAt < 8000 && last && !last->outgoing) {
    drawPopup(*last);
    hardware.flush();
    return;
  }
  popupAt = 0;
  if(chessPopupAt && millis() - chessPopupAt < 8000) {
    drawChessPopup();
    hardware.flush();
    return;
  }
  chessPopupAt = 0;
  String title;
  switch(page) {
  case PeoplePage:
    title = t("Quick counter");
    drawTallyMono();
    break;
  case QuickPage:
    title = t("Quick send");
    drawQuickMono();
    break;
#if MM_WARDRIVE
  case WardrivePage:
    title = t("Wardrive");
    if(wardriveList) {
      unsigned order[24];
      const wardrive::Repeater* l;
      unsigned n = wdOrder(order, l);
      if(!n) say(0, 30, t("No repeaters yet"), small);
      for(unsigned i = 0; i < n && i < 4; i++) {
        auto& e = l[order[i]];
        say(0, 20 + i * 9, clipped(wdHash(e.hash, e.size) + " " + wdSnr(e.snr) + t("dB echo ") + String(e.echoes) + " rx " + String(e.rx), 25), small);
      }
    } else {
      say(0, 21, clipped(wdMode(), 21), bold);
      say(0, 32, clipped(wdPosition(), 25), small);
      say(0, 41, clipped(wdCounts(), 25), small);
      say(0, 50, clipped(wdLast(), 25), small);
    }
    break;
#endif
  case NotifyPage:
    title = t("Notifications");
    say(0, 28, t("LED / screen / popup"), small);
    say(0, 42, t("hold: menu"), small);
    break;
  case Home: {
    title = config.name;
    if(config.role != RoleNormal) {
      drawServerHome();
      break;
    }
    tm now;
    if(config.hour12 && localTime(time(nullptr), now)) { // AM or PM in the small font: the radio profile is to the right
      String clock = timetext::digits(now.tm_hour, now.tm_min);
      say(0, 31, clock, u8g2_font_10x20_t_cyrillic);
      say(width(clock, u8g2_font_10x20_t_cyrillic) + 2, 31, timetext::half(now.tm_hour), small);
    } else say(0, 31, clockText(time(nullptr)), u8g2_font_10x20_t_cyrillic);
    if(meshRadio.ready) {
      sayRight(128, 20, String(config.frequency, 3) + t(" MHz"));
      sayRight(128, 30, "SF" + String(config.sf) + " BW" + String(config.bandwidth, 1));
    } else sayRight(128, 24, t("Radio error ") + String(meshRadio.radioError));
    unsigned near = 0;
    for(unsigned i = 0; i < meshRadio.peerCount; i++)
      if(meshRadio.peers[i].heard && millis() - meshRadio.peers[i].seen < 1800000) near++;
    say(0, 43, "RX " + String(meshRadio.rxCount) + "  TX " + String(meshRadio.txCount) + t("  near ") + String(near), small);
    unsigned mv = hardware.batteryMv;
    say(0, 52, (mv > 4250 ? t("USB power") : String(mv / 1000.f, 2) + "V") + (config.relay ? t("  relay on") : ""), small);
    break;
  }
  case Messages: {
    const ChatMessage* m = shownMessage();
    title = t("Messages") + (m ? " " + String(meshRadio.historyCount - messageOffset) + "/" + String(meshRadio.historyCount) : "");
    if(m) {
      String who = m->outgoing ? t("You") : String(m->name);
      if(channels::isChannel(m->destination)) who += channelTag(m->destination);
      const char* states[] = {"", tr("queued"), tr("sent"), tr("delivered"), tr("no ACK")};
      // Not passed on by any repeater (a channel post, or every attempt of a direct message): out of range?
      bool alone = MeshRadio::notRepeated(*m) || (m->outgoing && m->status == ChatMessage::Failed && !m->heard && !channels::isChannel(m->destination));
      String route = meshRadio.routeText(*m, true), st = m->outgoing ? String(alone ? tr("no repeat") : states[m->status]) + (route.length() ? " " + route : String()) : (route.length() ? route + " " : String()) + clockShort(m->timestamp);
      say(0, 23, clipped(who, 20 - chars(st)), bold);
      sayRight(128, 22, st);
      textLines(messageText(*m), 36, 2);
    } else {
      say(0, 30, t("No messages yet"));
      say(0, 44, t("They appear here"), small);
    }
    break;
  }
  case Nodes: {
    unsigned order[MAX_CONTACTS];
    unsigned n = sortedNodes(order);
    Peer* p = shownNode();
    title = t("Nodes") + (n ? " " + String(nodeIndex % n + 1) + "/" + String(n) : "");
    if(p) {
      say(0, 23, p->favourite ? "* " + clipped(p->name, 19) : clipped(p->name, 21), bold); // * a favourite
      say(0, 33, typeText(p->type) + ", " + pathText(*p), small);
      String login = remoteLogin(*p), result = remoteResult(*p);
      if(login.length() || result.length()) {
        say(0, 42, login.length() ? login : String(int(p->rssi)) + " dBm SNR " + String(p->snr, 1), small);
        say(0, 51, result, small);
        break;
      }
      say(0, 42, p->heard ? String(int(p->rssi)) + " dBm SNR " + String(p->snr, 1) + ", " + ago(millis() - p->seen) : t("saved, not heard"), small);
      float metres, bearing;
      if(distanceTo(*p, metres, bearing)) {
        const char* dirs[] = {tr("N"), tr("NE"), tr("E"), tr("SE"), tr("S"), tr("SW"), tr("W"), tr("NW")};
        int k = int((bearing + 22.5f) / 45) % 8;
        say(0, 51, units::length(metres) + " " + dirs[k], small);
      } else if(p->position) say(0, 51, t("has GPS position"), small);
    } else {
      say(0, 30, t("No nodes heard"));
      say(0, 44, t("hold: announce"), small);
    }
    break;
  }
  case Signals: {
    if(radar.csi == Radar::CsiSensor) {
      title = t("Motion CSI");
      bool heard = radar.beaconHeard();
      String state = radar.wifi != Radar::WifiReady ? t("no Wi-Fi: AP on?") : !heard               ? t("no beacon")
                                                                            : radar.csiStale       ? t("CSI frozen")
                                                                            : radar.calibrateUntil ? t("calibrating")
                                                                            : radar.moving         ? t("MOTION")
                                                                                                   : t("still");
      say(0, 31, state, u8g2_font_10x20_t_cyrillic);
      float threshold = radar.motionThreshold(), scale = max(threshold * 2.5f, radar.activity * 1.1f);
      c.drawRect(0, 36, 128, 6, 1);
      if(heard) c.fillRect(1, 37, max(1, int(126 * min(1.f, radar.activity / scale))), 4, 1);
      c.drawFastVLine(1 + int(125 * threshold / scale), 34, 10, 1);
      say(0, 52, String(radar.activity * 1000, 1) + t(" / thr ") + String(threshold * 1000, 1) + (radar.baseline > 0 ? "" : "*"), small);
      say(30, 62, String(radar.csiRate) + t("/s"), small);
    } else if(radar.tracking) {
      const RadarTarget& f = radar.focus;
      bool fresh = homingFresh();
      int trend = radar.trend();
      title = t("Homing");
      say(0, 21, clipped(String(kindLetter(f)) + signalName(f), 21), bold);
      int shown = lroundf(radar.fast);
      say(0, 41, radar.samples ? String(shown) : String("--"), u8g2_font_10x20_t_cyrillic);
      say(radar.samples && shown <= -100 ? 42 : 34, 41, "dBm", small);
      bool wifiLost = (f.kind == RadarTarget::Wifi && radar.wifi != Radar::WifiReady) || (f.kind == RadarTarget::Ble && radar.ble != Radar::BleReady);
      sayRight(128, 31, wifiLost ? (f.kind == RadarTarget::Ble ? bleState() : wifiState()) : !fresh    ? (radar.samples > 1 ? t("lost") : t("no signal"))
                                                                                           : trend > 0 ? t("stronger")
                                                                                           : trend < 0 ? t("weaker")
                                                                                                       : t("steady"),
               bold);
      if(fresh && !wifiLost) {
        int x = 70, y = 25;
        if(trend > 0) c.fillTriangle(x, y + 4, x + 8, y + 4, x + 4, y - 2, 1);
        else if(trend < 0) c.fillTriangle(x, y - 2, x + 8, y - 2, x + 4, y + 4, 1);
      }
      sayRight(128, 41, t("peak ") + (radar.samples ? String(int(lroundf(radar.peak))) : String("-")), small);
      c.drawRect(0, 45, 128, 6, 1);
      if(radar.samples) c.fillRect(1, 46, max(1, int(126 * signalLevel(shown))), 4, 1);
      if(radar.samples) {
        int px = 1 + int(125 * signalLevel(lroundf(radar.peak)));
        c.drawFastVLine(px, 43, 10, 1);
      }
      // A repeater that is asked: answers of pings sent, or the airtime pause.
      String st = radar.asking                  ? (radar.askPaused ? t("airtime pause") : String(radar.answered) + "/" + String(radar.asked) + t(" ans"))
                  : f.kind == RadarTarget::Lora ? String(radar.samples) + t(" pkts")
                                                : String(radar.rate) + t("/s");
      say(30, 62, st, small);
    } else {
      bool beacon = radar.csi == Radar::CsiBeacon;
      int sel = shownSignal();
      // Beacon: sweeps and BLE pause, so the title shows the beacon instead of the counts.
      title = beacon ? t("CSI beacon ") + String(radar.csiRate) + t("/s") : t("Radar") + " W" + String(radar.counted(RadarTarget::Wifi)) + " B" + String(radar.counted(RadarTarget::Ble)) + " L" + String(radar.counted(RadarTarget::Lora));
      String st = beacon ? String() : wifiState();
      if(!st.length() && !beacon) st = bleState();
      if(sel < 0) {
        say(0, 30, beacon ? t("Beacon on") : t("No signals yet"));
        say(0, 44, st.length() ? st : beacon ? t("hold: switch off")
                                             : t("Wi-Fi and LoRa"),
            small);
      } else {
        unsigned rows = st.length() ? 3 : 4; // a status line takes the 4th row, clear of the bottom hint
        int first = max(0, min(sel - 1, int(radar.count) - int(rows)));
        for(int i = first; i < int(radar.count) && i < first + int(rows); i++) {
          const RadarTarget& r = radar.targets[i];
          int y = 19 + (i - first) * 10;
          if(i == sel) c.fillRect(0, y - 8, 128, 10, 1);
          say(1, y, String(kindLetter(r)) + clipped(signalName(r), 17), small, i != sel);
          sayRight(127, y, String(int(r.rssi)), small, i != sel);
        }
        if(st.length()) say(0, 49, clipped(st, 25), small);
      }
    }
    break;
  }
  case Gps: {
    title = "GPS";
    bool fix = hardware.gpsFix();
    say(0, 23, !config.gps ? t("GPS off") : fix                           ? t("Position fix")
                                          : hardware.clockConflict        ? t("Old GPS date")
                                          : hardware.gps.passedChecksum() ? t("Searching sky")
                                                                          : t("No data from GPS"),
        bold);
    say(0, 33, t("Satellites ") + String(hardware.gps.satellites.value()) + "  NMEA " + String(hardware.gps.passedChecksum()), small);
    if(fix) say(0, 42, String(hardware.gps.location.lat(), 5) + ", " + String(hardware.gps.location.lng(), 5), small);
    say(0, 51, t("Clock ") + clockText(time(nullptr)) + " " + (hardware.clockSource == "unset" ? t("not set") : hardware.clockSource), small);
    break;
  }
  case Wifi:
    title = "Wi-Fi";
    if(portalActive()) {
      say(0, 23, "MM-" + meshRadio.idText(meshRadio.nodeId).substring(6), bold);
      say(0, 36, portalPassword());
      say(0, 48, "192.168.4.1", small);
    } else {
      say(0, 27, t("Access point off"));
      say(0, 41, t("Web chat and settings"), small);
    }
    break;
  case Ble:
    title = "Bluetooth";
    if(bleActive()) {
      String n = bleName();
      say(0, 23, n, width(n, bold) <= 128 ? bold : small);
      say(0, 37, "PIN " + String(blePin()), bold);
    } else {
      say(0, 27, t("Bluetooth off"));
      say(0, 41, bleRestartSaves() ? t("Restart to save battery") : t("Secure pairing"), small);
    }
    break;
  case Settings:
    title = t("Settings");
    say(0, 20, t("Language: ") + langNames[config.lang < LangCount ? config.lang : 0], small);
    say(0, 28, t("Battery: ") + (config.batteryVolts ? t("volts") : t("percent")), small);
    say(0, 36, t("Screen off: ") + (config.dimAfter ? String(config.dimAfter) + t(" s") : t("never")), small);
    say(0, 44, t("Contrast: ") + String(config.brightness), small);
    say(0, 52, String(config.frequency, 3) + " SF" + String(config.sf) + " CR4/" + String(config.cr) + " " + String(config.power) + "dBm", small);
    break;
#if MM_CHESS
  case Chess:
    if(chessOpen && chessOpen->state != ChessMatch::Free) {
      drawChessBoard(*chessOpen);
      return;
    }
    chessOpen = nullptr;
    drawChessList(title);
    break;
#endif
#if MM_DUEL
  case CheckersPage:
  case SeaPage:
    if(Duel* g = shownDuel()) {
      drawDuel(*g);
      return;
    }
    drawDuelList(title);
    break;
#endif
  case FolderPage:
    title = appsFolderName(folderAt);
    drawFolderMono();
    break;
#if MM_PET
  case PetPage:
    title = petTitle();
    drawPetMono();
    break;
#endif
#if MM_DICE
  case DicePage:
    title = diceTitle();
    drawDiceMono();
    break;
#endif
  case AboutPage: { // the M9's About page in four lines: the firmware, its revision, the website, the licence
    title = t("About");
    String rev = firmwareRevision();
    say(0, 21, "Murmur " MESHMM_VERSION + String(t(" · build ")) + MESHMM_BUILD_TEXT, small);
    say(0, 30, t("Revision ") + rev.substring(0, 7) + (rev.endsWith("-dirty") ? "-dirty" : ""), small);
    say(0, 39, "murmur.basontech.com", small);
    say(0, 48, t("© 2026 Bas on Tech · MIT"), small);
    break;
  }
  default:
    title = t("Modules");
    say(0, 21, "LoRa " + String(meshRadio.ready ? "OK" : "ERR") + "  FS " + String(hardware.fsOk ? "OK" : "ERR") + "  GPS " + String(!config.gps ? "-" : hardware.gps.passedChecksum() ? "OK"
                                                                                                                                                                                       : "?"),
        small);
    say(0, 30, String(ESP.getFreeHeap() / 1024) + "K RAM" + (ESP.getPsramSize() ? "  " + String(ESP.getFreePsram() / 1024) + "K PSRAM" : String()), small);
    say(0, 39, t("relayed ") + String(meshRadio.relayed) + t("  rejected ") + String(meshRadio.rejected), small);
    say(0, 48, t("up ") + ago(millis()) + t("  boot ") + String(config.bootCounter), small);
  }
  header(title);
  if(menuOpen) drawMenu();
  else footer(page == FolderPage ? t("hold: open") : appClosed()        ? t("hold: open")
                                                   : page == PeoplePage ? t("click +1 hold-menu")
                                                   :
#if MM_DICE
                                                   page == DicePage ? (dicer.s.mode == dice::Sheet ? t("click-next hold-menu") : t("click-roll hold-menu"))
                                                   :
#endif
                                                   page == QuickPage ? (quickTargets || !quickIndex || quickIndex > quickSend::Count ? t("click-next hold-run") : t("click-next hold-send"))
                                                                     : hint());
  if(action.length() && millis() - actionAt < 3500) {
    c.fillRect(0, 36, 128, 20, 0);
    c.drawRect(0, 36, 128, 20, 1);
    say(3, 50, clipped(action, 20));
  }
  hardware.flush();
}
}
// Double click = back, as on the stock MeshCore screen (config.doubleBack, off by default): a click waits DoubleMs
// for a second one, so with the option on a single click acts that much later. Counting keeps clicks immediate.
static constexpr uint32_t DoubleMs = 400;
static uint32_t clickAt = 0;
static bool fastClicks() {
#if MM_DICE
  if(diceTapOn()) return true;
#endif
  return appOpen && page == PeoplePage;
}
// One step back: a popup or menu closes, an edit or game is left, an open app closes, else the previous page.
static void stepBack() {
  if(popupAt) {
    popupAt = 0;
    return;
  }
  if(chessPopupAt) {
    chessPopupAt = 0;
    return;
  }
  if(rolePick) {
    rolePickDone();
    return;
  }
  if(radioEdit) {
    if(radioEditing) {
      radioEditing = false;
      radioDigit = 0;
    } else radioEdit = false;
    return;
  }
  if(menuOpen) {
    menuOpen = false;
    return;
  }
#if MM_CHESS
  if(page == Chess && chessOpen) {
    if(chessMenu) chessMenu = false;
    else if(chessHeld >= 0) chessHeld = -1;
    else chessOpen = nullptr;
    return;
  }
#endif
#if MM_DUEL
  if(duelBack()) return;
#endif
  if(page == QuickPage && quickTargets) {
    quickTargets = false;
    return;
  }
  if(appPage() && appOpen) {
    appOpen = false;
    quickReply = false;
    return;
  }
  int f = folderBack();
  showPage(f >= 0 ? f : previousPage()); // an app of a folder: back to the folder screen
}
static void uiKeyNow(int key);
void uiKeyboardKey(int key) { uiKey(key); } // one button: nothing to accelerate
void uiKey(int key) {
  if(powerOffPending()) return;
  if(clickAt) {
    bool second = key == 13;
    clickAt = 0;
    if(second) {
      lastInput = millis();
      dirty = true;
      stepBack();
      return;
    }
    uiKeyNow(13);
  } // another key: the waiting click first
  if(key == 13 && config.doubleBack && !screenOff && !fastClicks()) {
    clickAt = millis();
    if(!clickAt) clickAt = 1;
    lastInput = millis();
    return;
  }
  uiKeyNow(key);
}
static void uiKeyNow(int key) {
  if(powerOffPending()) return; // the screen says it is turning off
  lastInput = millis();
  dirty = true;
  if(screenOff) {
    screenOff = false;
    hardware.brightness(config.brightness); // the first press only wakes the panel
    if(!appOpen || (page != DicePage && page != PeoplePage)) // an open dice/count page also acts on the waking press
      return;
  }
  if(radioEdit) {
    radioButton(key == 13 || key == 0x82, key == 0xa3);
    return;
  }
  if(rolePick) {
    if(key == 0x86) {
      rolePickDone();
      return;
    }
    if(key == 13 || key == 0x82) {
      roleSel = (roleSel + 1) % RoleCount;
      rolePickBoot = false;
      return;
    }
    if(key == 0xa3) {
      if(roleSel == config.role) {
        rolePickDone();
        return;
      }
      String r = setRole(roleSel);
      notice(r.startsWith("OK") ? t("Restarting: ") + roleShort(roleSel) : r);
      if(!r.startsWith("OK")) rolePick = false;
    }
    return;
  }
  if(popupAt) {
    popupAt = 0;
    if(key == 13) return;
  }
  if(chessPopupAt && page != DicePage) {
    chessPopupAt = 0;
    if(key == 0xa3) openNews();
    return;
  }
  if(page == FolderPage && !menuOpen) {
    uint8_t p[AppsMax];
    if(key == 0xa3) {
      if(folderPages(folderAt, p)) showPage(p[0]);
    } else if(key == 0x86) showPage(Home);
    else if(key == 13 || key == 0x82) showPage(nextPage());
    return;
  }
  if(appClosed() && !menuOpen) {
    if(key == 0xa3) {
      appOpen = true;
      quickTargets = false;
      quickIndex = 0;
    } else if(key == 0x86) showPage(Home);
    else if(key == 13 || key == 0x82) showPage(nextPage());
    return;
  }
  if(quickKey(key)) return;
  if(menuOpen) {
    menuAt = millis();
    Act acts[MenuMax];
    unsigned n = actions(acts);
    if(!n) {
      menuOpen = false;
      return;
    }
    if(key == 13 || key == 0x82) {
      menuIndex = (menuIndex + 1) % n;
      return;
    }
    if(key == 0xa3) {
      Act a = acts[menuIndex % n];
      run(a);
      if(!keepsMenu(a)) menuOpen = false;
    }
    return;
  }
#if MM_CHESS
  if(page == Chess && chessButton(key)) return;
#endif
#if MM_DUEL
  if((page == CheckersPage || page == SeaPage) && duelButton(key)) return;
#endif
#if MM_DICE
  if(diceTapKey(key) || diceRollKey(key)) return;
#endif
  if(page == PeoplePage && (key == 13 || key == 0x82)) {
    people::change(1);
    return;
  }
  if(key == 0x86) {
    showPage(Home);
    return;
  }
  if(key == 13 || key == 0x82) {
    showPage(nextPage());
    return;
  }
  if(key == 0xa3) {
    Act acts[MenuMax];
    unsigned n = actions(acts);
    if(n == 1) run(acts[0]);
    else if(n > 1) {
      menuOpen = true;
      menuIndex = 0;
      menuAt = millis();
    }
  }
}
bool uiRadarPage() { return page == Signals; }
void uiBegin() {
  openRolePick(true);
  chessSeen = chessNet.events;
#if MM_DUEL
  duelSeen = duels.events;
#endif
  if(pins::led >= 0) pinMode(pins::led, OUTPUT);
  led(false);
  lastInput = millis();
  if(meshRadio.historyCount) {
    auto& m = meshRadio.history[meshRadio.historyCount - 1];
    newest = {m.source, m.session, m.id};
  }
  draw();
}
String uiStatus() {
  JsonDocument d;
  if(page == QuickPage) {
    d["quick_row"] = quickIndex;
    if(!quickTargets && quickIndex && quickIndex <= quickSend::Count) d["quick_index"] = quickIndex - 1;
    d["quick_targets"] = quickTargets;
    if(quickTargets) d["quick_target_index"] = quickTargetIndex;
    d["quick_to"] = meshRadio.idText(quickReply ? quickReplyTo : quickSend::state.to);
  }
  d["action"] = millis() - actionAt < 3500 ? action : String();
  d["page"] = rolePick ? "role" : pageNames[page];
  d["role"] = roleName(config.role);
  if(rolePick) {
    d["role_selected"] = roleSel;
    d["boot_pick"] = rolePickBoot;
  }
  if(radioEdit) {
    d["page"] = "radio";
    d["radio_row"] = radioRow;
    d["radio_editing"] = radioEditing;
    d["radio_digit"] = radioDigit;
    d["radio_draft"] = radioValue(radioDraft, radioRow);
  }
  d["locked"] = false;
  d["app_open"] = appOpen;
  d["menu"] = menuOpen;
  d["menu_index"] = menuIndex;
  if(menuOpen) {
    Act choices[MenuMax];
    d["menu_count"] = actions(choices);
  }
  d["screen_off"] = screenOff;
  d["popup"] = popupAt != 0;
  d["click_wait"] = clickAt != 0; // a click waiting for a second one (double click = back)
  d["chess_popup"] = chessPopupAt != 0;
  d["unread"] = unreadCount;
  {
    int f = pageFolder();
    if(page == FolderPage || f >= 0) {
      d["folder"] = f >= 0 ? f : folderAt;
      d["in_folder"] = f >= 0;
    }
  }
#if MM_DUEL
  if(chessPopupAt) d["news_kind"] = newsKind;
  if((page == CheckersPage || page == SeaPage) && shownDuel()) duelStatus(d.as<JsonObject>());
#endif
#if MM_CHESS
  if(page == Chess && chessOpen) {
    char id[5];
    snprintf(id, sizeof id, "%04X", chessOpen->id);
    d["chess_game"] = id;
    d["chess_cursor"] = chessCursor;
    d["chess_held"] = chessHeld;
    d["chess_menu"] = chessMenu;
    d["chess_menu_index"] = chessMenuIndex;
    if(chessMenu) {
      ChessAct acts[8];
      unsigned k = chessActions(*chessOpen, acts);
      d["chess_act"] = int(acts[chessMenuIndex % k]);
    }
  }
#endif
  if(page == Signals) {
    d["radar_selected"] = shownSignal();
    d["csi_role"] = radar.csi;
  }
#if MM_DICE
  if(page == DicePage) {
    d["sheet_block"] = diceBlockSel;
    d["dice_saved"] = diceSavedSel;
    d["dice_tapping"] = diceTapOn();
  }
#endif
  return jsonText(d);
}
bool uiScreenOff() { return screenOff; }
void uiFarewell() {
  farewell = true;
  screenOff = false;
  hardware.brightness(config.brightness);
  draw();
}
String uiPerf() { return "ERR uiperf: the 320x240 interface only"; }
void uiTick() {
  uint32_t now = millis();
  if(powerOffPending()) {
    static bool shown = false;
    if(!shown) {
      shown = true;
      screenOff = false;
      hardware.brightness(config.brightness);
      draw();
    }
    return;
  } // drawn once: the board turns off
  if(clickAt && now - clickAt >= DoubleMs) {
    clickAt = 0;
    uiKeyNow(13);
  } // no second click came
  notifications::Event receivedEvent;
  while(notifications::take(receivedEvent)) {
    const auto& e = receivedEvent;
    bool wake = false;
    if(e.kind == notifications::Incoming) {
      if(page != Messages) unreadCount++;
      incomingPopup = e.message;
      if(notifications::enabled(notifications::mode(e.message, config.notifyLed, 0), e.mention)) {
        ledAt = now;
        ledPattern = e.mention ? 2 : 1;
      }
      wake = notifications::enabled(notifications::mode(e.message, config.notifyWake, 1), e.mention);
      bool counting = page == PeoplePage;
#if MM_DICE
      counting = counting || page == DicePage;
#endif
      if(!counting && notifications::enabled(notifications::mode(e.message, config.notifyPopup, 2), e.mention)) {
        popupAt = now;
        menuOpen = false;
      }
      hardware.beep();
      dirty = true;
    } else if(config.notifyFailed && (e.kind == notifications::TxError || e.kind == notifications::Unconfirmed)) {
      ledAt = now;
      ledPattern = 3;
      notice(e.kind == notifications::TxError ? t("Radio TX error") : channels::isChannel(e.message.destination) ? t("No repeat heard")
                                                                                                                 : t("Delivery not confirmed"));
    }
    if(wake) {
      if(screenOff) {
        screenOff = false;
        hardware.brightness(config.brightness);
      }
      lastInput = now;
    }
  }
  // Low battery (apps/BatteryLog.cpp): lit, a beep and the warning.
  if(int a = battlog::alert()) {
    if(screenOff) {
      screenOff = false;
      hardware.brightness(config.brightness);
    }
    lastInput = now;
    hardware.beep();
    notice(a == -1 ? t("Battery empty: off in 30 s") : a == 1 ? t("On USB: staying on")
                                                              : t("Battery low: ") + String(a) + "%");
  }
  // Game news: a popup (none while counting or rolling), the LED and the screen awake. News of the game on the
  // screen updates the board instead of covering it (show false).
  auto news = [&](const String& text, uint8_t kind, bool show) {if(show){chessPopupText=text;newsKind=kind;chessPopupAt=page==DicePage||page==PeoplePage?0:now;}
  ledAt=now;if(page!=DicePage&&page!=PeoplePage)menuOpen=false;if(screenOff){screenOff=false;hardware.brightness(config.brightness);}lastInput=now;dirty=true; };
  if(tour::net.events != tourSeen) {
    tourSeen = tour::net.events;
    if(tour::net.event.length()) news(tour::net.event, 0, true);
  }
  if(chessNet.events != chessSeen) {
    chessSeen = chessNet.events;
    if(chessNet.event.length()) {
      bool show = true;
#if MM_CHESS
      if(page == Chess && chessOpen && chessNet.eventMatch == chessOpen && !menuOpen) {
        chessNet.viewed(*chessOpen);
        show = false;
      }
#endif
      news(chessNet.event, 0, show);
    }
  }
#if MM_DUEL
  if(duels.events != duelSeen) {
    duelSeen = duels.events;
    if(duels.event.length()) {
      Duel* g = duels.eventGame;
      bool show = !(g && g == duelOpen && page == duelPageOf(*g) && !menuOpen && !duelMenu);
      if(!show) duels.viewed(*g);
      news(duels.event, g ? 1 + g->kind : 3, show);
    }
  }
  if(duelOpen && (page == CheckersPage || page == SeaPage) && (duelHeld >= 0 || duelOpen->myTurn() || duelOpen->aim >= 0)) dirty = true; // the cursor, the picked piece or the shot in flight blinks
  if(duels.dirty && (page == CheckersPage || page == SeaPage)) {
    dirty = true;
    duels.dirty = false;
  }
#endif
  if(ledAt) {
    uint32_t e = now - ledAt;
    led(e < 1500 && (e / (ledPattern == 2 ? 125 : ledPattern == 3 ? 100
                                                                  : 250)) %
                        2 ==
                      0);
    if(e >= 1500) {
      ledAt = 0;
      led(false);
    }
  }
  // Homing ping on the LED (the V4 has no buzzer): faster as the signal strengthens.
  if(!ledAt && page == Signals && radar.tracking) {
    bool fresh = homingFresh();
    float level = constrain((radar.fast + 85) / 55.f, 0.f, 1.f);
    lastInput = now;
    if(fresh && radar.focus.kind == RadarTarget::Lora) {
      if(radar.samples != pingedSamples) {
        pingedSamples = radar.samples;
        pingAt = now;
      }
    } else if(fresh && now - pingAt >= uint32_t(1200 - 1140 * level * level)) pingAt = now;
    led(pingAt && now - pingAt < 40);
  } else if(!ledAt && page == Signals && radar.csi == Radar::CsiSensor) {
    lastInput = now;
    pingAt = 1;
    led(radar.moving);
  } // LED on while motion is sensed
  else if(!ledAt && pingAt) {
    pingAt = 0;
    led(false);
  }
  if(rolePickBoot && now - rolePickAt >= 5000) {
    rolePickDone();
    dirty = true;
  }
  if(rolePick) lastInput = now; // the choice stays lit
  if(menuOpen && now - menuAt > 10000) {
    menuOpen = false;
    dirty = true;
  }
  if(config.dimAfter && !screenOff && now - lastInput >= config.dimAfter * 1000UL) {
    screenOff = true;
    hardware.brightness(0);
  }
  if(screenOff) return;
  if(page == PetPage) dirty = true; // it moves
#if MM_DICE
  if(page == DicePage && dicer.events != diceSeen) {
    diceSeen = dicer.events;
    dirty = true;
  } // rolls from the web page or the app
  if(dicer.rolls != diceRollsSeen) {
    diceRollsSeen = dicer.rolls;
    diceSeenAt = now;
  }
  if(dicer.notes != diceNotes) {
    diceNotes = dicer.notes;
    notice(dicer.note);
  } // a sheet sent or received
#endif
#if MM_CHESS
  if(page == Chess && chessOpen && (chessHeld >= 0 || (chessOpen->state == ChessMatch::Playing && chessOpen->myTurn()))) dirty = true; // the picked piece or the cursor blinks
#endif
  if(chessNet.dirty && page == Chess) {
    dirty = true;
    chessNet.dirty = false;
  }
  if((dirty || meshRadio.dirty || radar.dirty || now - drawAt > 1000) && now - drawAt > 150) {
    draw();
    drawAt = now;
    dirty = false;
    meshRadio.dirty = false;
    radar.dirty = false;
  }
}
