#include "core/App.h"
#include "core/JsonText.h"
#include "core/Version.h"
#include "hw/Hardware.h"
#include "ui/UiIcons.h"
#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include "mesh/Remote.h"
#include "apps/Maps.h"
#include "ui/Navigation.h"
#include "apps/Radar.h"
#include "net/Internet.h"
#include "net/Updater.h"
#include "games/solitaire/Solitaire.h"
#include "games/chess/ChessNet.h"
#include "games/duel/Duel.h"
#include "games/chess/ChessRating.h"
#include "games/chess/ChessTour.h"
#include "games/chess/ChessSync.h"
#include "mesh/MeshServer.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#include "core/Power.h"
#include "apps/BatteryLog.h"
#include "apps/Spectrum.h"
#include "mesh/Blocklist.h"
#include "mesh/Aliases.h"
#include "mesh/ChatSound.h"
#include "mesh/Airtime.h"
#include "mesh/PacketLog.h"
#include <algorithm>
#include "mesh/Regions.h"
#include "mesh/RadioPresets.h"
#include "core/TimeZone.h"
#include "ui/TimeText.h"
#include "ui/Units.h"
#include "ui/Notifications.h"
#include "mesh/ChannelPolicy.h"
#include "mesh/QuickSend.h"
#include "mesh/Position.h"
#include "apps/People.h"
#include "apps/Wardrive.h"
#include <Preferences.h>
#include "core/Wire.h"
#include <time.h>
#include <math.h>
#include <initializer_list>
#include "ui/Emoji.h"
#include <algorithm>
#include "ui/AaFonts.h"
#include "ui/Theme.h"
// Defined in U8g2_for_Adafruit_GFX.cpp; used to fall back to Latin-1 and placeholders for missing glyphs.
uint8_t u8g2_IsGlyph(u8g2_font_t* u8g2, uint16_t encoding);
int8_t u8g2_GetGlyphWidth(u8g2_font_t* u8g2, uint16_t encoding);
// The home tiles, in drawHome() order; the chosen order and the hidden ones: config.apps (App.h).
// The default: messages, places, tools, games, then the device itself.
const char* const uiApps[] = {"chats", "quick", "nodes", "nav", "map", "radar", "spectrum", "packets", "wardrive", "people", "chess", "checkers", "solitaire", "sea", "pet", "dice", "connect", "health", "battery", "help", "about", "settings"};
const uint8_t uiAppCount = sizeof uiApps / sizeof *uiApps;
namespace {
enum Page { Home,
            Threads,
            Chat,
            Map,
            Nodes,
            Sensors,
            Settings,
            Radio,
            Display,
            Network,
            Diagnostics,
            Help,
            Library,
            Node,
            Scope,
            Homing,
            Motion,
            Game,
            NetList,
            ChessList,
            ChessPick,
            ChessBoard,
            RolePick,
            ServerHome,
            ChannelAdd,
            ChannelInfo,
            ChessTour,
            ChessTourNew,
            PetView,
            DiceView,
            Remote,
            QuickView,
            PeopleView,
            WardriveView,
            Folder,
            CheckersList,
            SeaList,
            DuelPick,
            CheckersBoard,
            SeaBoard,
            ChatMenu,
            NodeList,
            BatteryView,
            SpectrumView,
            PacketView,
            NodesMenu,
            GpsSettings,
            ThreadsMenu,
            About,
            AreaPick,
            UpdateView,
            ChangesView };
const char* pageNames[] = {"home", "threads", "chat", "map", "nodes", "sensors", "settings", "radio", "display", "network", "diagnostics", "help", "library", "node", "radar", "homing", "motion", "solitaire", "internet", "chess", "chess_pick", "chess_board", "role", "server", "channel_add", "channel", "chess_tour", "chess_tour_new", "pet", "dice", "remote", "quick", "people", "wardrive", "folder", "checkers", "sea", "duel_pick", "checkers_board", "sea_board", "chat_menu", "node_list", "battery", "spectrum", "packets", "nodes_menu", "gps_settings", "threads_menu", "about", "area", "update", "changes"};
enum Key { Enter = 13,
           Erase = 8,
           KeyMsg = 0x81,
           KeyHome = 0x82,
           KeyAt = 0x83,
           KeyAdv = 0x84,
           KeyMap = 0x85,
           KeyBack = 0x86,
           KeyGps = 0x87,
           KeyMic = 0x88,
           KeySet = 0x90,
           KeyHold = 0xa3,
           KeyLeft = 0xb4,
           KeyUp = 0xb5,
           KeyDown = 0xb6,
           KeyRight = 0xb7 };
Page page = Home, chatReturn = Threads, subReturn = Settings, pickReturn = Home, updateReturn = Home, netReturn = Network; // subReturn: where BACK leaves a page opened from several places; pickReturn: a game's contact choice
// App folders (Apps.cpp): the folder on the Folder page, and the folder the open app came from (BACK returns there, -1: Home).
int folderOpen = -1, appFolder = -1;
Duel::Kind duelKind = Duel::Checkers; // the checkers or sea battle list and contact choice (UiDuel.inc)
bool playMenu = false;
int playSel = 0; // the node card's "Play": chess, checkers, sea battle
bool quickTargets = false, tallyNew = false;
uint64_t quickReplyTo = 0; // tallyNew: the quick counter shows its "new card"
bool scopeManual = false, csiBeaconRole = false; // radar: selection moved by the user; CSI page role
 // radar list: the user moved the selection off the strongest signal
uint32_t lastDraw = 0, lastInput = 0, toastAt = 0;
String toast, eventSeen;
uint16_t toastColor = 0;
int selected = 0, chatOffset = 0, action = 0;
// Scroll acceleration, the same in every list: Up/Down pressed quickly on the keyboard, each within 250 ms of the
// last and the same way, step further on a list longer than 8 rows: 2 rows from the 4th press of the run, 4 from
// the 8th. A pause or the other direction starts again at 1. Only the keyboard counts (uiKeyboardKey): USB
// uikey, the checks and touch swipes keep one row per key. A fast run stops at the ends; one step wraps as before.
bool keyboardKey = false;
int listStep(int key, int total) {
  static uint32_t at = 0;
  static int run = 0, way = 0;
  int w = key == KeyUp ? -1 : 1;
  uint32_t now = millis();
  run = keyboardKey && w == way && now - at < 250 ? run + 1 : 0;
  way = w;
  at = now;
  return total <= 8 ? 1 : run >= 7 ? 4
                        : run >= 3 ? 2
                                   : 1;
}
// The row Up/Down leads to in a list of total rows that wraps round at its ends (a fast run stops there).
int listMove(int sel, int total, int key) {
  if(total <= 0) return 0;
  int s = listStep(key, total), next = sel + (key == KeyUp ? -s : s);
  return s > 1 ? constrain(next, 0, total - 1) : (next % total + total) % total;
}
// The same for a list that stops at its ends.
int listMoveClamped(int sel, int total, int key) {
  if(total <= 0) return 0;
  int s = listStep(key, total);
  return constrain(sel + (key == KeyUp ? -s : s), 0, total - 1);
}
uint64_t linkedFrom = 0, linkedTo = 0; // a channel opened from its link in a chat: BACK in linkedTo returns to linkedFrom
bool linkFocus = false; // of the picked message, the button of its channel link is selected (UiChat.inc)
bool chatPicked = false; // a message in the open chat is picked (^v): OK opens its menu (UiChat.inc)
uint64_t recipient = wire::Broadcast, focusNode = 0, focusChannel = 0;
String composer, edit;
String clipboard; // a message copied to paste into any chat (the message menu, UiChannels.inc); cleared when the screen goes off or locks
bool editing = false, dirty = true, keyed = false, locked = false, wakeOnly = false, deleteArmed = false;
bool aboutCredits = false; // the About page shows the credits (OK switches; UiSystem.inc)
Config draft;
struct ComposerDraft {
  uint64_t recipient = 0;
  String text;
  uint32_t touched = 0;
} drafts[16];
struct ReadMark {
  uint64_t id;
  uint32_t at;
} marks[65];
unsigned markCount = 0;
JsonDocument library;
uint64_t conversations[65];
unsigned conversationCount = 1;
unsigned nodeOrder[MAX_CONTACTS], nodeTotal = 0;
uint8_t nodeKind = 0; // the list opened from the Nodes menu: NodeKind
// Typing on the Nodes menu opens the search instead: a list of every kind, the nodes whose name holds what was typed.
bool nodeSearch = false;
String nodeQuery;
bool airList = false; // the add-channel page shows only the channels heard on air, opened from Nodes
bool airCard = false, airMenu = false; // a channel heard on air: its details, its menu
int airShown = -1; // its row when last drawn
bool nodeBar = false; // a node list's search bar is selected (Up from its first node), not a node

// Palette: the active theme (ui/Theme.h, ui/themes/) as RGB565 and its corner radii; theme keeps its 0xRRGGBB values for mix().
constexpr uint16_t rgb(uint32_t v) { return ((v >> 8) & 0xf800) | ((v >> 5) & 0x07e0) | ((v >> 3) & 0x1f); }
const Theme* theme = themes[0];
uint16_t surfacePage, surfaceBar, surfaceCard, surfaceFocus, surfaceSelect, surfaceSubbar, surfaceWell, border, gridLine, accent, accentDeep;
uint16_t textPrimary, textMuted, textSubtle, iconPrimary, iconMuted, iconSubtle, graphicPrimary, graphicMuted, graphicSubtle, onFill, onSelect, onSelectMuted, badgeOnSelect;
uint16_t secondary, secondaryDeep, tertiary, favourite, mapRoute, info, infoDeep, ok, okDeep, warn, warnDeep, alert, bad, badDeep, onBad;
uint16_t avatarHues[8], authorHues[8];
uint8_t radiusDialog, radiusCard, radiusRow, radiusRowCompact, radiusField, radiusWell, radiusToast, radiusOverlay, radiusKey, radiusPill, radiusSwitch, radiusBar, radiusStripe;
const int buttonGap = 8; // the space above a menu's closing button (Save, Erase...): set apart from the rows above it
void applyTheme(const Theme& t) {
  theme = &t;
  surfacePage = rgb(t.surfacePage), surfaceBar = rgb(t.surfaceBar), surfaceCard = rgb(t.surfaceCard), surfaceFocus = rgb(t.surfaceFocus), surfaceSelect = rgb(t.surfaceSelect), surfaceSubbar = rgb(t.surfaceSubbar), surfaceWell = rgb(t.surfaceWell), border = rgb(t.border), gridLine = rgb(t.gridLine);
  textPrimary = rgb(t.textPrimary), textMuted = rgb(t.textMuted), textSubtle = rgb(t.textSubtle);
  iconPrimary = rgb(t.iconPrimary), iconMuted = rgb(t.iconMuted), iconSubtle = rgb(t.iconSubtle);
  graphicPrimary = rgb(t.graphicPrimary), graphicMuted = rgb(t.graphicMuted), graphicSubtle = rgb(t.graphicSubtle);
  onFill = rgb(t.onFill), onSelect = rgb(t.onSelect), onSelectMuted = rgb(t.onSelectMuted), badgeOnSelect = rgb(t.badgeOnSelect);
  accent = rgb(t.accent), accentDeep = rgb(t.accentDeep);
  secondary = rgb(t.secondary), secondaryDeep = rgb(t.secondaryDeep), tertiary = rgb(t.tertiary), favourite = rgb(t.favourite), mapRoute = rgb(t.mapRoute), info = rgb(t.info), infoDeep = rgb(t.infoDeep);
  ok = rgb(t.ok), okDeep = rgb(t.okDeep), warn = rgb(t.warn), warnDeep = rgb(t.warnDeep), alert = rgb(t.alert), bad = rgb(t.bad), badDeep = rgb(t.badDeep), onBad = rgb(t.onBad);
  for(unsigned i = 0; i < 8; i++) avatarHues[i] = rgb(t.avatarHues[i]), authorHues[i] = rgb(t.authorHues[i]);
  radiusDialog = t.radiusDialog, radiusCard = t.radiusCard, radiusRow = t.radiusRow, radiusRowCompact = t.radiusRowCompact;
  radiusField = t.radiusField, radiusWell = t.radiusWell, radiusToast = t.radiusToast, radiusOverlay = t.radiusOverlay, radiusKey = t.radiusKey;
  radiusPill = t.radiusPill, radiusSwitch = t.radiusSwitch, radiusBar = t.radiusBar, radiusStripe = t.radiusStripe;
}
const bool themeApplied = (applyTheme(*themes[0]), true); // before any drawing, also in the host preview
// The theme of the next frame: the chosen one, or on Screen & device the one being chosen, shown before it is saved.
void chooseTheme() {
  const Theme& t = themeAt(page == Display && !locked ? draft.theme : config.theme);
  if(&t != theme) applyTheme(t);
}
uint32_t blend(uint32_t a, uint32_t b, float f) {
  auto ch = [&](int s) { return uint32_t(((a >> s) & 255) * (1 - f) + ((b >> s) & 255) * f); };
  return ch(16) << 16 | ch(8) << 8 | ch(0);
}
uint16_t mix(uint32_t a, uint32_t b, float f) { return rgb(blend(a, b, f)); }
// A colour that is not the theme's (a die's, a counter's) drawn on its page or a card: taken towards the text colour
// until it stands out 3:1, so the pale ones stay visible on a light theme. On a dark theme they pass as they are.
float luminance(uint32_t c) { // a square for the sRGB curve: close enough here
  auto ch = [&](int s) { float v = ((c >> s) & 255) / 255.f; return v * v; };
  return .2126f * ch(16) + .7152f * ch(8) + .0722f * ch(0);
}
uint16_t legible(uint32_t hue) {
  float back = luminance(theme->surfaceCard) + .05f;
  for(float f = 0; f < 1; f += .15f) {
    uint32_t c = blend(hue, theme->textPrimary, f);
    float l = luminance(c) + .05f;
    if(max(l, back) / min(l, back) >= 3) return rgb(c);
  }
  return textPrimary;
}
// A one-colour theme (Theme::light Red or Green): what its own colours did not draw (map tiles, emoji, game art, QR
// codes) takes that colour by its brightness, so no other light leaves the screen. Text blended into a coloured fill
// keeps the larger of its brightness and its own colour, or its edges would go dark.
uint16_t nightColor(int v) { return theme->light == Light::Red ? v << 11 : v << 6 | (v >> 4) << 5; } // v: 0..31
int nightLevel(uint16_t p) {
  int r = p >> 11, gr = p >> 6 & 31, b = p & 31, v = (r * 77 + gr * 150 + b * 29) >> 8;
  return max(v, theme->light == Light::Red ? r - max(gr, b) : gr - max(r, b));
}
// The DOS theme: the nearest of the 16 colours, from a table over 4 bits of each channel made at the first use.
uint16_t dosColor(int r, int gr, int b) { // 0..15 each
  static uint8_t nearest[4096];
  static bool made = false;
  if(!made) {
    made = true;
    for(int i = 0; i < 4096; i++) {
      int best = INT32_MAX;
      for(int k = 0; k < 16; k++) {
        uint32_t c = dos::palette[k];
        int dr = (i >> 8) * 17 - int(c >> 16 & 255), dg = (i >> 4 & 15) * 17 - int(c >> 8 & 255), db = (i & 15) * 17 - int(c & 255);
        int far = 3 * dr * dr + 6 * dg * dg + db * db; // the eye weighs green most, blue least
        if(far < best) best = far, nearest[i] = k;
      }
    }
  }
  return rgb(dos::palette[nearest[r << 8 | gr << 4 | b]]);
}
// h rows from y in the 16 colours. Dithered (map tiles), a colour between two of them becomes a pattern of both.
void dosRows(int y, int h, bool dither) {
  static const int8_t bayer[16] = {-4, 0, -3, 1, 2, -2, 3, -1, -3, 1, -4, 0, 3, -1, 2, -2}; // of 15
  uint16_t* px = hardware.canvas->getBuffer() + y * 320;
  uint16_t from = 0, to = 0; // a run of one colour is looked up once
  for(int i = 0; i < 320 * h; i++) {
    uint16_t p = px[i];
    int r = p >> 12, gr = p >> 7 & 15, b = p >> 1 & 15;
    if(dither) {
      int o = bayer[(i / 320 & 3) << 2 | (i & 3)];
      px[i] = dosColor(constrain(r + o, 0, 15), constrain(gr + o, 0, 15), constrain(b + o, 0, 15));
      continue;
    }
    if(p != from) from = p, to = dosColor(r, gr, b);
    if(p != to) px[i] = to;
  }
}
// Called on the finished frame, before every flush.
void nightFrame() {
  if(theme->dos) dosRows(0, 240, false);
  if(theme->light == Light::Full) return;
  const uint16_t others = theme->light == Light::Red ? 0x07ff : 0xf81f;
  uint16_t* px = hardware.canvas->getBuffer();
  for(int i = 0; i < 320 * 240; i++)
    if(px[i] & others) px[i] = nightColor(nightLevel(px[i])); // the theme's own colours are right already
}
// Map tiles are near white: on a one-colour theme they are drawn at a third, so that they do not light up the dark and
// the nodes and labels over them stand out.
void nightMap(int y, int h) {
  if(theme->dos) dosRows(y, h, true);
  if(theme->light == Light::Full) return;
  uint16_t* px = hardware.canvas->getBuffer() + y * 320;
  for(int i = 0; i < 320 * h; i++) px[i] = nightColor(nightLevel(px[i]) / 3);
}
// Marks drawn over game art (the boards, the sea, the felt), which looks the same in every theme.
const uint16_t artCursor = rgb(0x1fc2ae), artInfo = rgb(0x4f9df7), artOk = rgb(0x4cc26b), artWarn = rgb(0xe9b13b), artBad = rgb(0xe5564d), artLight = rgb(0xe4e9ee), artMuted = rgb(0x8d99a6);
// The cursor on a wooden board: in one colour the teal is as bright as the wood, so it is black there.
uint16_t boardCursor(bool allowed) { return theme->light != Light::Full ? (allowed ? 0 : nightColor(10)) : allowed ? artCursor
                                                                                                                   : artWarn; }
// The selected row of a list (listRow) is a light fill, so what a row draws on it in the page's light colours turns
// dark there: text(), icon() and bars() take their colour through onRow(), which maps any colour drawn inside that
// row to onSelect, or onSelectMuted for the muted and subtle levels. The rows need not know: the colours they pass are
// the page's. A panel drawn over the row (a menu, a dialog) ends it, and draw() clears it each frame. Drawing on a
// fill of its own inside the row (an avatar's disc, a badge's pill) holds the mapping with SelectHold.
struct SelectRow {
  int16_t x0, y0, x1, y1;
  bool on, held;
} selRow{};
bool inSelect(int x, int y) { return selRow.on && !selRow.held && x >= selRow.x0 && x < selRow.x1 && y >= selRow.y0 && y < selRow.y1; }
uint16_t onRow(uint16_t c, int x, int y) {
  if(!inSelect(x, y)) return c;
  bool muted = c == textMuted || c == textSubtle || c == iconMuted || c == iconSubtle || c == graphicMuted || c == graphicSubtle || c == border;
  return muted ? onSelectMuted : onSelect;
}
struct SelectHold {
  bool was = selRow.held;
  SelectHold() { selRow.held = true; }
  ~SelectHold() { selRow.held = was; }
};

// Text: the Cyrillic fonts lack Latin-1 and punctuation such as "·", "°", "№"; other languages' letters
// come from the fallback fonts of I18n.h, and Arabic is drawn in visual order.
// A face draws from its anti-aliased Inter face (aa, src/ui/AaFonts.h) first, sized to the cap height of the
// bitmap face it replaces; what aa lacks (CJK, Arabic, ...) comes from the u8g2 faces on the same baseline.
struct Face {
  const uint8_t* main;
  const uint8_t* latin;
  const AaFont& aa;
};
const Face body{u8g2_font_6x13_t_cyrillic, u8g2_font_6x13_tf, mmAaBody}, bold{u8g2_font_6x13B_t_cyrillic, u8g2_font_6x13B_tf, mmAaBold}, small{u8g2_font_5x8_t_cyrillic, u8g2_font_5x8_tf, mmAaSmall};
const Face card{u8g2_font_9x15_t_cyrillic, u8g2_font_9x15B_tf, mmAaCard}; // menu row names
const Face big{u8g2_font_10x20_t_cyrillic, u8g2_font_10x20_tf, mmAaBig}, digits{u8g2_font_logisoso42_tn, nullptr, mmAaDigits};
const Face nameFace{u8g2_font_10x20_tf, nullptr, mmAaTitle}; // the boot screen's name: only the letters of "Murmur"
const AaGlyph* aaFind(const AaFont& f, uint32_t cp) {
  int lo = 0, hi = int(f.count) - 1;
  while(lo <= hi) {
    int m = (lo + hi) / 2;
    uint16_t c = f.glyphs[m].cp;
    if(c == cp) return &f.glyphs[m];
    if(c < cp) lo = m + 1;
    else hi = m - 1;
  }
  return nullptr;
}
// Blends the glyph's 4-bit coverage into the RGB565 canvas, each channel bg+(fg-bg)*a/15, clipped to the canvas.
int aaDraw(int x, int y, const AaGlyph& gl, const AaFont& f, uint16_t color) {
  GFXcanvas16& c = *hardware.canvas;
  uint16_t* buf = c.getBuffer();
  const int W = c.width(), H = c.height();
  const int fr = color >> 11, fg = (color >> 5) & 0x3f, fb = color & 0x1f, x0 = x + gl.dx, y0 = y - gl.top;
  const uint8_t* d = f.data + gl.offset;
  // Clipped once per glyph rather than per pixel: only the rows and columns on the canvas are visited.
  const int r0 = max(0, -y0), r1 = min(int(gl.h), H - y0), k0 = max(0, -x0), k1 = min(int(gl.w), W - x0);
  for(int r = r0; r < r1; r++) {
    uint16_t* row = buf + (y0 + r) * W + x0;
    for(int k = k0, n = r * gl.w + k0; k < k1; k++, n++) {
      int a = n & 1 ? d[n >> 1] & 0x0f : d[n >> 1] >> 4;
      if(!a) continue;
      uint16_t& p = row[k];
      if(a == 15) {
        p = color;
        continue;
      }
      int br = p >> 11, bg_ = (p >> 5) & 0x3f, bb = p & 0x1f;
      p = uint16_t(((br + ((fr - br) * a + 7) / 15) << 11) | ((bg_ + ((fg - bg_) * a + 7) / 15) << 5) | (bb + ((fb - bb) * a + 7) / 15));
    }
  }
  return gl.advance;
}
const uint8_t* activeFont = nullptr;
void useFont(const uint8_t* f) {
  if(f != activeFont) {
    hardware.font.setFont(f);
    hardware.font.setFontMode(1);
    activeFont = f;
  }
} // SetFont resets transparency
uint32_t nextCp(const String& s, unsigned& i) {
  uint8_t c = s[i];
  unsigned n = c < 0x80 ? 1 : (c & 0xe0) == 0xc0 ? 2
                            : (c & 0xf0) == 0xe0 ? 3
                                                 : 4;
  uint32_t cp = n == 1 ? c : n == 2 ? c & 0x1f
                           : n == 3 ? c & 0x0f
                                    : c & 0x07;
  for(unsigned k = 1; k < n && i + k < s.length(); k++) cp = cp << 6 | (uint8_t(s[i + k]) & 0x3f);
  i += n;
  return cp;
}
const char* substitute(uint32_t cp) {
  switch(cp) {
  case 0x2026: return "...";
  case 0x2013:
  case 0x2014:
  case 0x2212: return "-";
  case 0x2116: return "No";
  case 0x2018:
  case 0x2019: return "'";
  case 0x201c:
  case 0x201d:
  case 0x201e: return "\"";
  case 0x2192: return "->";
  case 0x2190: return "<-";
  case 0x2022: return "\xc2\xb7";
  }
  return nullptr;
}
// Emoji (Emoji.h): the picture in its colours, 12 px (8 px in the small face) from 1 px under the baseline,
// 2 px apart (the pictures fill their squares).
int emojiPicture(int x, int y, int e, const Face& f, bool paint) {
  int s = f.main == small.main ? 8 : emoji::Size;
  uint8_t px[emoji::Size * emoji::Size];
  if(paint && emoji::decode(e, px)) emoji::draw(px, x, y - s + 1 + s / 12, s, [](int a, int b, uint8_t v) { hardware.canvas->drawPixel(a, b, rgb(emoji::palette[v - 1])); });
  return s + 2;
}
// selector: U+FE0F follows cp, which makes a text-default emoji (☁, ➡) a picture (Emoji.h selectorOnly).
int glyph(int x, int y, uint32_t cp, const Face& f, uint16_t color, bool paint, bool selector = false) {
  auto& u = hardware.font;
  const uint8_t* use = nullptr;
  if(char l = emoji::flagLetter(cp)) cp = uint8_t(l);
  if(cp >= 0x203c) {
    if(emoji::modifier(cp)) return 0;
    int e = emoji::find(cp);
    if(e >= 0 && (selector || !emoji::selectorOnly(e))) return emojiPicture(x, y, e, f, paint);
  }
  if(const AaGlyph* a = aaFind(f.aa, cp)) return paint ? aaDraw(x, y, *a, f.aa, color) : a->advance;
  if(cp <= 0xffff) {
    useFont(f.main);
    if(u8g2_IsGlyph(&u.u8g2, cp)) use = f.main;
    else if(f.latin) {
      useFont(f.latin);
      if(u8g2_IsGlyph(&u.u8g2, cp)) use = f.latin;
    }
  }
  if(!use && cp <= 0xffff)
    for(const uint8_t* const* x = fallbackFonts(f.main); *x; x++)
      if(fontHasGlyph(*x, cp)) {
        use = *x;
        break;
      } // other languages' letters
  if(!use) {
    if(const char* sub = substitute(cp)) {
      String s(sub);
      int w = 0;
      for(unsigned i = 0; i < s.length();) w += glyph(x + w, y, nextCp(s, i), f, color, paint);
      return w;
    }
    int w = f.aa.zeroWidth, a = f.aa.capHeight;
    if(paint) hardware.canvas->drawRect(x + 1, y - a, max(2, w - 2), a, color);
    return w; // visible placeholder, e.g. emoji
  }
  useFont(use);
  if(!paint) return u8g2_GetGlyphWidth(&u.u8g2, cp);
  u.setForegroundColor(color);
  return u.drawGlyph(x, y, cp);
}
// A flag (two regional indicators, e.g. NL) without a picture: its letters in the small face on an outlined badge,
// so it reads as a flag and not as the text "NL". A lone indicator stays a plain letter (glyph()).
int flagBadge(int x, int y, char a, char b, const Face& f, uint16_t color, bool paint) {
  char letters[3] = {a, b, 0};
  int w = 0;
  for(char* c = letters; *c; c++) w += glyph(0, 0, uint8_t(*c), small, 0, false);
  int bw = w + 5, h = f.aa.capHeight + 4;
  if(paint) {
    hardware.canvas->drawRoundRect(x + 1, y - h + 2, bw, h, 2, graphicMuted);
    int lx = x + 4;
    for(char* c = letters; *c; c++) lx += glyph(lx, y - 1, uint8_t(*c), small, color, true);
  }
  return bw + 3;
}
// The next character of s from i: a flag pair as one badge, otherwise glyph().
int nextGlyph(int x, int y, const String& s, unsigned& i, const Face& f, uint16_t color, bool paint) {
  uint32_t cp = nextCp(s, i);
  if(char a = emoji::flagLetter(cp)) {
    unsigned j = i;
    if(j < s.length())
      if(char b = emoji::flagLetter(nextCp(s, j))) {
        i = j;
        int e = emoji::findFlag(a, b);
        return e >= 0 ? emojiPicture(x, y, e, f, paint) : flagBadge(x, y, a, b, f, color, paint);
      }
  }
  return glyph(x, y, cp, f, color, paint, emoji::selectorFollows(s.c_str(), s.length(), i));
}
int measure(const String& text, const Face& f = body) {
  const String& s = text;
  int w = 0;
  for(unsigned i = 0; i < s.length();) w += nextGlyph(0, 0, s, i, f, 0, false);
  return w;
}
int text(int x, int y, const String& s, uint16_t color = textPrimary, const Face& f = body) {
  color = onRow(color, x, y - 3);
  for(unsigned i = 0; i < s.length();) x += nextGlyph(x, y, s, i, f, color, true);
  return x;
}
void textRight(int x, int y, const String& s, uint16_t color = textPrimary, const Face& f = body) { text(x - measure(s, f), y, s, color, f); }
void textCenter(int x, int y, const String& s, uint16_t color = textPrimary, const Face& f = body) { text(x - measure(s, f) / 2, y, s, color, f); }
// By value: a temporary (t(), a concatenation) is moved in and back out, so text that fits is not copied.
String fit(String s, int px, const Face& f = body) {
  if(measure(s, f) <= px) return s;
  int dots = measure("...", f), w = 0;
  unsigned i = 0, end = 0;
  while(i < s.length()) {
    int g = nextGlyph(0, 0, s, i, f, 0, false);
    if(w + g + dots > px) break;
    w += g;
    end = i;
  }
  s.remove(end);
  s += "...";
  return s;
}
// Word wrap by pixel width; long words break anywhere.
unsigned wrap(const String& s, String* rows, unsigned maxRows, int px, const Face& f = body) {
  unsigned count = 0, i = 0;
  String row;
  int rowW = 0;
  auto push = [&] {if(count<maxRows)rows[count++]=row;row="";rowW=0; };
  while(i < s.length() && count < maxRows) {
    if(s[i] == '\n') {
      push();
      i++;
      continue;
    }
    unsigned start = i;
    int w = 0;
    while(i < s.length() && s[i] != '\n') {
      bool space = s[i] == ' ';
      w += nextGlyph(0, 0, s, i, f, 0, false);
      if(space) break;
    }
    String word = s.substring(start, i);
    if(rowW + w <= px) {
      row += word;
      rowW += w;
      continue;
    }
    if(rowW) {
      push();
      if(count >= maxRows) break;
    }
    if(w <= px) {
      row = word;
      rowW = w;
      continue;
    }
    for(unsigned j = 0; j < word.length();) {
      unsigned at = j;
      int g = nextGlyph(0, 0, word, j, f, 0, false);
      if(rowW + g > px) {
        push();
        if(count >= maxRows) break;
      }
      row += word.substring(at, j);
      rowW += g;
    }
  }
  if(row.length() && count < maxRows) rows[count++] = row;
  return count;
}
#define t(en) String(tr(en)) // a macro: tr() keys its translation at compile time (I18n.h)
String flag(bool v) { return v ? t("On") : t("Off"); }
String count(unsigned n, const char* one, const char* many) { return plural(n, one, many); }
// A text field's cursor (the editor dialog's `edit`, a chat's composer): < and > move it a character, typing and DEL
// work there. It is kept as bytes from the end, and text set anywhere else (a field opened, a paste, a sent message)
// puts it at the end: `seen` is the text it was last placed in.
struct Caret {
  unsigned tail = 0;
  String seen;
  unsigned at(const String& s) {
    if(s != seen) {
      seen = s;
      tail = 0;
    }
    return s.length() - min<unsigned>(tail, s.length());
  }
  void place(const String& s, unsigned pos) {
    seen = s;
    tail = s.length() - pos;
  }
};
Caret editCaret, composerCaret;
// < or > over a character (a UTF-8 sequence whole); false at that end of the text.
bool caretMove(const String& s, Caret& c, bool right) {
  unsigned pos = c.at(s);
  if(right ? pos >= s.length() : !pos) return false;
  if(right)
    do pos++;
    while(pos < s.length() && (uint8_t(s[pos]) & 0xc0) == 0x80);
  else pos = wire::previousCharacter(s.c_str(), pos);
  c.place(s, pos);
  return true;
}
void caretInsert(String& s, Caret& c, const String& add) {
  unsigned pos = c.at(s);
  s = s.substring(0, pos) + add + s.substring(pos);
  c.place(s, pos + add.length());
}
void caretErase(String& s, Caret& c) { // the character before the cursor
  unsigned pos = c.at(s);
  if(!pos) return;
  unsigned from = wire::previousCharacter(s.c_str(), pos);
  s.remove(from, pos - from);
  c.place(s, from);
}
// Where the cursor at byte pos of s falls in its wrapped rows (wrap() keeps every byte but the line breaks): the row,
// and the bytes of that row before it. At a soft break the cursor starts the next row.
void caretSpot(const String& s, const String* rows, unsigned n, unsigned pos, unsigned& row, unsigned& bytes) {
  unsigned o = 0;
  for(unsigned k = 0; k < n; k++) {
    unsigned len = rows[k].length();
    bool hard = o + len >= s.length() || s[o + len] == '\n';
    if(pos < o + len || (pos == o + len && (hard || k + 1 == n))) {
      row = k;
      bytes = pos - o;
      return;
    }
    o += len;
    if(o < s.length() && s[o] == '\n') o++;
  }
  row = n ? n - 1 : 0;
  bytes = n ? rows[row].length() : 0;
}
void notice(const String& value, uint16_t color = accent) {
  toast = value;
  toastAt = millis();
  toastColor = color;
  dirty = true;
}

// Drawing primitives and icons (drawn, not font glyphs, so they scale and take state colours).
GFXcanvas16& g() { return *hardware.canvas; }
void panel(int x, int y, int w, int h, uint16_t fill, int r = 6) {
  if(selRow.on && (y < selRow.y0 || y + h > selRow.y1)) selRow.on = false; // drawn over the selected row: a menu or a dialog
  g().fillRoundRect(x, y, w, h, r, fill);
}
void ring(int x, int y, int w, int h, int r = 6, uint16_t color = accent) {
  g().drawRoundRect(x, y, w, h, r, color);
  g().drawRoundRect(x + 1, y + 1, w - 2, h - 2, max(r - 1, 1), color);
}
// Arrow head pointing up (0), right (1), down (2) or left (3): 45 degree spans mirrored about its axis, base half-width
// s. GFX's fillTriangle rounds the two halves of a vertical-based triangle differently, so < and > came out lopsided.
void tri(int x, int y, int dir, int s, uint16_t c) {
  c = onRow(c, x, y);
  for(int i = 0; i <= s; i++) {
    int w = i, d = i - (s + 1) / 2;
    if(dir == 0) g().drawFastHLine(x - w, y + d, 2 * w + 1, c);
    else if(dir == 2) g().drawFastHLine(x - w, y - d, 2 * w + 1, c);
    else if(dir == 1) g().drawFastVLine(x - d, y - w, 2 * w + 1, c);
    else g().drawFastVLine(x + d, y - w, 2 * w + 1, c);
  }
}
// A five-pointed star (a favourite), point up, outer radius r: filled pixel by pixel, so it stays even when small.
void star(int cx, int cy, int r, uint16_t c) {
  float px[10], py[10];
  for(int i = 0; i < 10; i++) {
    float a = -float(M_PI) / 2 + i * float(M_PI) / 5, l = i % 2 ? r * 0.45f : r;
    px[i] = cx + l * cosf(a);
    py[i] = cy + l * sinf(a);
  }
  for(int y = cy - r; y <= cy + r; y++)
    for(int x = cx - r; x <= cx + r; x++) {
      bool in = false;
      for(int i = 0, j = 9; i < 10; j = i++)
        if((py[i] > y) != (py[j] > y) && x < (px[j] - px[i]) * (y - py[i]) / (py[j] - py[i]) + px[i]) in = !in;
      if(in) g().drawPixel(x, y, c);
    }
}
void thickLine(int x0, int y0, int x1, int y1, uint16_t c) {
  g().drawLine(x0, y0, x1, y1, c);
  g().drawLine(x0 + 1, y0, x1 + 1, y1, c);
}
// On the selected row only an icon drawn on the row itself turns dark; one on a well or a disc keeps its colours.
void icon(Icon id, int cx, int cy, int s, uint16_t c, uint16_t hole = surfacePage) {
  uint16_t subtle = iconSubtle;
  if(inSelect(cx, cy) && (hole == surfacePage || hole == surfaceSelect)) c = onRow(c, cx, cy), subtle = onSelectMuted, hole = surfaceSelect;
  SelectHold hold; // the ? and i drawn below already have their colour
  drawIcon(g(), id, cx, cy, s, c, hole, subtle);
  if(id == IcHelp || id == IcInfo) textCenter(cx, cy + 5, id == IcHelp ? "?" : "i", c, bold);
}
void bars(int x, int y, unsigned level, uint16_t color) {
  uint16_t off = onRow(border, x, y - 1);
  color = onRow(color, x, y - 1);
  for(unsigned k = 0; k < 4; k++) {
    int h = 3 + k * 2;
    g().fillRect(x + k * 4, y - h, 3, h, k < level ? color : off);
  }
}
// A vertical battery: body 6×8 from y with the nub above it, filled from the bottom; fill: 0..6 rows.
void battery(int x, int y, unsigned fill, uint16_t color) {
  g().drawRect(x, y, 6, 8, color);
  g().fillRect(x + 2, y - 2, 2, 2, color);
  if(fill) g().fillRect(x + 1, y + 7 - fill, 4, fill, color);
}
// A power plug 6×10 from (x, y): two prongs, the body, the cable.
void plug(int x, int y, uint16_t color) {
  g().fillRect(x + 1, y, 1, 2, color);
  g().fillRect(x + 4, y, 1, 2, color);
  g().fillRect(x, y + 2, 6, 3, color);
  g().fillRect(x + 1, y + 5, 4, 1, color);
  g().fillRect(x + 2, y + 6, 2, 4, color);
}
// The status bar's Wi-Fi mark 13×10 from (x, y): three 1 px arcs with gaps and a dot, drawn pixel by pixel because the
// scaled IcWifi runs together at this size.
void wifiMark(int x, int y, uint16_t color) {
  static const uint16_t rows[10] = {0b0001111111000, 0b0111000001110, 0b1100000000011, 0b1000111110001, 0b0011000001100,
                                    0b0010000000100, 0b0000011100000, 0b0000100010000, 0b0000001000000, 0b0000011100000};
  for(int r = 0; r < 10; r++)
    for(int c = 0; c < 13; c++)
      if(rows[r] >> (12 - c) & 1) g().drawPixel(x + c, y + r, color);
}
unsigned snrLevel(float snr) { return snr >= 5 ? 4 : snr >= 0   ? 3
                                                   : snr >= -5  ? 2
                                                   : snr >= -10 ? 1
                                                                : 0; }
// Avatars: initial of the name, colour from the ID.
String initial(const String& name) {
  if(!name.length()) return "?";
  unsigned i = 0;
  uint32_t cp = nextCp(name, i);
  if(cp >= 0x430 && cp <= 0x44f) cp -= 0x20;
  else if(cp == 0x451) cp = 0x401;
  else if(cp < 128) cp = toupper(cp);
  else if(cp >= 0x800) return "?";
  char b[4] = {};
  if(cp < 0x80) b[0] = cp;
  else {
    b[0] = 0xc0 | cp >> 6;
    b[1] = 0x80 | (cp & 0x3f);
  }
  return b;
}
void avatar(int cx, int cy, int r, uint64_t id, const String& name, int type = -1) {
  SelectHold hold; // drawn on its own disc
  uint16_t hue = avatarHues[(id ^ id >> 17 ^ id >> 41) % 8];
  if(!id) {
    g().fillCircle(cx, cy, r, surfaceCard);
    g().fillRect(cx - r / 2, cy - 1, r, 3, accent);
    g().fillRect(cx - 1, cy - r / 2, 3, r, accent);
    return;
  } // "add a channel"
  if(channels::isChannel(id)) {
    const channels::Channel* c = meshRadio.channel(id);
    bool priv = c && !channels::isPublic(c->secret) && !channels::isHashtag(*c);
    if(c && c->policy.paused) { // two bars instead of its icon, without colour
      const int w = max(3, r / 4), h = r;
      g().fillCircle(cx, cy, r, surfaceCard);
      for(int x : {cx - w - w / 2, cx + w - w / 2}) g().fillRect(x, cy - h / 2, w, h, iconMuted);
      return;
    }
    g().fillCircle(cx, cy, r, priv ? secondaryDeep : accentDeep);
    // The hash is as wide as the "add a channel" plus; the lock needs more size to keep its shackle readable.
    if(priv) icon(IcLock, cx, cy, r < 12 ? r - 3 : r * 3 / 5, secondary); // a small disc (a one-line row): the lock fills more of it
    else icon(IcHash, cx, cy, r / 2, accent);
    return;
  }
  if(type > 1) {
    uint16_t tc = type == 2 ? secondary : type == 3 ? warn
                                                    : info;
    g().fillCircle(cx, cy, r, surfaceCard);
    g().drawCircle(cx, cy, r, tc);
    icon(type == 2 ? IcTower : type == 3 ? IcHash
                                         : IcSensor,
         cx, cy, r / 2 + 1, tc, surfaceCard);
    return;
  }
  g().fillCircle(cx, cy, r, hue);
  textCenter(cx, cy + (r > 12 ? 5 : 4), initial(name), textPrimary, r > 12 ? bold : small);
}
// Touch targets of the frame on screen (uiTouch): the items a tap selects (index as in "selected")
// and the footer hints, which act as their keys. draw() clears them.
struct Target {
  int16_t x, y, w, h, index;
};
Target targets[16];
unsigned targetCount = 0;
struct HintSpot {
  int16_t x0, x1;
  int key;
};
HintSpot hintSpots[6];
unsigned hintCount = 0;
// index >= 0 selects that item; a negative index is a key (-KeyRight).
void target(int x, int y, int w, int h, int index) {
  if(targetCount < 16) targets[targetCount++] = {int16_t(x), int16_t(y), int16_t(w), int16_t(h), int16_t(index)};
}
int hintKey(const char* k) {
  static const struct {
    const char* name;
    int key;
  } keys[] = {{"OK", Enter}, {"BACK", KeyBack}, {"DEL", Erase}, {"MSG", KeyMsg}, {"MAP", KeyMap}, {"HOME", KeyHome}, {"GPS", KeyAdv}, {"MIC", KeyMic}, {"CTRL", KeySet}, {"SPC", ' '}, {"<>", KeyRight}, {"<", KeyLeft}, {"^v", KeyDown}, {"+/-", '+'}, {"MNU", KeyAt}};
  for(auto& v : keys)
    if(!strcmp(k, v.name)) return v.key;
  if(!strcmp(k, tr("hold GPS"))) return KeyGps; // touching "hold GPS Announce" announces
  return k[0] >= 'A' && k[0] <= 'Z' && !k[1] ? k[0] + 32 : 0; // letter keys (chess, solitaire, map)
}
// Softkey footer: [KEY] action pairs; "<>" and "^v" draw arrow pairs.
struct Hint {
  const char* key;
  String action;
};
void footer(std::initializer_list<Hint> hints) {
  auto& d = g();
  d.fillRect(0, 221, 320, 19, surfaceBar);
  d.drawFastHLine(0, 220, 320, border);
  int x = 6;
  for(auto& h : hints) {
    bool arrows = !strcmp(h.key, "<>") || !strcmp(h.key, "^v") || !strcmp(h.key, "<");
    int kw = arrows ? 17 : measure(h.key, small) + 8, aw = measure(h.action, body);
    if(x + kw + 4 + aw > 316) break;
    if(int key = hintKey(h.key))
      if(hintCount < 6) hintSpots[hintCount++] = {int16_t(x - 3), int16_t(x + kw + 4 + aw + 5), key};
    d.fillRoundRect(x, 224, kw, 13, radiusKey, border);
    if(!strcmp(h.key, "<>")) {
      tri(x + 5, 230, 3, 3, iconPrimary);
      tri(x + 12, 230, 1, 3, iconPrimary);
    } else if(!strcmp(h.key, "<")) tri(x + 8, 230, 3, 3, iconPrimary);
    else if(!strcmp(h.key, "^v")) {
      tri(x + 5, 231, 0, 3, iconPrimary);
      tri(x + 12, 229, 2, 3, iconPrimary);
    } else text(x + 4, 234, h.key, textPrimary, small);
    text(x + kw + 4, 235, h.action, textMuted);
    x += kw + 4 + aw + 10;
  }
}
// Conversations, read marks and drafts.
bool belongs(const ChatMessage& m, uint64_t id) { return channels::isChannel(id) ? m.destination == id : (m.outgoing ? m.destination == id : m.source == id && (m.destination == meshRadio.nodeId || m.protocol == 1)); }
// Chats: the pinned chats in the order pinned, the other joined channels (Public first), the other direct
// conversations, newest first (then the favourite users without one), and "add a channel" (ID 0) last. A left channel's messages stay in the history but out of the
// list (and out of the pinned ones); a pinned direct chat stays when its messages are gone.
// Pinned chats (MNU on Chats): up to PinMax, in a file in Murmur storage (loadPins/savePins below); without the
// storage they last until a restart.
const unsigned PinMax = 8;
uint64_t pinned[PinMax];
unsigned pinCount = 0;
uint32_t pinVersion = 0; // a pin changed
void loadPins();
bool isPinned(uint64_t id) {
  loadPins();
  for(unsigned i = 0; i < pinCount; i++)
    if(pinned[i] == id) return true;
  return false;
}
// The list and the unread count are kept until the history, the channels, the pins or a read mark change: the
// history holds thousands of messages and the status bar asks for the count every frame.
uint32_t readVersion = 0; // a read mark or a message's seen flag changed
uint64_t channelSignature() {
  uint64_t s = meshRadio.channelCount;
  for(unsigned i = 0; i < meshRadio.channelCount; i++) s = s * 1099511628211ull ^ meshRadio.channelList[i].id;
  return s;
}
// Favourite users (MeshCore chat contacts) are listed in Chats even before a message: a change of the stars rebuilds it.
bool favouriteChat(const Peer& p) { return p.favourite && p.type == 1; }
uint64_t favouriteSignature() {
  uint64_t s = 0;
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(favouriteChat(meshRadio.peers[i])) s = s * 1099511628211ull ^ meshRadio.peers[i].id;
  return s;
}
void threads() {
  static uint32_t version = ~0u, pins = ~0u;
  static uint64_t signature = 0;
  loadPins();
  uint64_t current = channelSignature() * 31 ^ favouriteSignature();
  if(version == meshRadio.historyVersion() && signature == current && pins == pinVersion) return;
  version = meshRadio.historyVersion();
  signature = current;
  pins = pinVersion;
  conversationCount = 0;
  for(unsigned i = 0; i < pinCount; i++)
    if(!channels::isChannel(pinned[i]) || meshRadio.channel(pinned[i])) conversations[conversationCount++] = pinned[i];
  for(unsigned i = 0; i < meshRadio.channelCount; i++)
    if(!isPinned(meshRadio.channelList[i].id)) conversations[conversationCount++] = meshRadio.channelList[i].id;
  unsigned direct = conversationCount;
  for(int i = int(meshRadio.historyCount) - 1; i >= 0; i--) {
    auto& m = meshRadio.history[i];
    if(channels::isChannel(m.destination)) continue;
    uint64_t id = m.outgoing ? m.destination : m.source;
    bool found = isPinned(id);
    for(unsigned j = direct; j < conversationCount && !found; j++)
      if(conversations[j] == id) found = true;
    if(!found && conversationCount < 64) conversations[conversationCount++] = id;
  }
  for(unsigned i = 0; i < meshRadio.peerCount && conversationCount < 64; i++) { // favourites with no messages yet
    const Peer& p = meshRadio.peers[i];
    bool found = !favouriteChat(p) || isPinned(p.id);
    for(unsigned j = direct; j < conversationCount && !found; j++)
      if(conversations[j] == p.id) found = true;
    if(!found) conversations[conversationCount++] = p.id;
  }
  conversations[conversationCount++] = 0; // "Add a channel", always the last row
}
Peer* peerOf(uint64_t id) {
  return meshRadio.contact(id);
}
const char* aliasOf(uint64_t id);
// A chat's name as the node gives it (its advert, else its last message), whatever the owner renamed it to.
String advertisedName(uint64_t id) {
  if(channels::isChannel(id)) {
    const channels::Channel* c = meshRadio.channel(id);
    return c ? String(c->name) : t("Channel");
  }
  if(Peer* p = peerOf(id)) return p->name;
  for(int i = meshRadio.historyCount - 1; i >= 0; i--)
    if(meshRadio.history[i].source == id) return meshRadio.history[i].name;
  return meshRadio.idText(id);
}
String nameOf(uint64_t id) {
  if(const char* a = aliasOf(id)) return a;
  return advertisedName(id);
}
String readKey(uint64_t id) {
  if(id == wire::Broadcast) return "all";
  char b[15] = {};
  unsigned n = 0;
  do {
    b[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[id % 36];
    id /= 36;
  } while(id);
  String key = "r";
  while(n) key += b[--n];
  return key;
}
// Read marks: one file in Murmur storage (NVS is small); a mark an older firmware left in NVS is read
// once and removed when that chat is read again. Without the storage they stay in NVS.
struct ReadFile {
  uint32_t version = 1, count = 0;
  ReadMark marks[65] = {};
  uint32_t check = 0;
};
uint32_t fnv(const uint8_t* p, size_t n) {
  uint32_t h = 2166136261u;
  while(n--) h = (h ^ *p++) * 16777619u;
  return h;
}
bool marksLoaded = false;
void loadMarks() {
  marksLoaded = true;
  ReadFile* f = new ReadFile;
  if(readStored("/meshmesh/read.bin", "/meshmesh/read.tmp", f, sizeof(*f))) {
    if(f->version == 1 && f->count <= 65 && f->check == fnv((const uint8_t*)f, offsetof(ReadFile, check)))
      for(unsigned i = 0; i < f->count && markCount < 65; i++) marks[markCount++] = f->marks[i];
  }
  delete f;
}
bool saveMarks() {
  ReadFile* f = new ReadFile;
  f->count = markCount;
  for(unsigned i = 0; i < markCount; i++) f->marks[i] = marks[i];
  f->check = fnv((const uint8_t*)f, offsetof(ReadFile, check));
  bool saved = writeStored("/meshmesh/read.bin", "/meshmesh/read.tmp", f, sizeof(*f));
  delete f;
  return saved;
}
uint32_t readAt(uint64_t id) {
  if(!marksLoaded) loadMarks();
  for(unsigned i = 0; i < markCount; i++)
    if(marks[i].id == id) return marks[i].at;
  uint32_t v = 0;
  Preferences p;
  if(p.begin("meshmesh-ui", true)) {
    v = p.getUInt(readKey(id).c_str(), 0);
    p.end();
  }
  if(markCount < 65) marks[markCount++] = {id, v};
  return v; // cached: status bar needs unread totals every frame
}
unsigned unread(uint64_t id) {
  uint32_t at = readAt(id);
  unsigned n = 0;
  for(unsigned i = 0; i < meshRadio.historyCount; i++) {
    auto& m = meshRadio.history[i];
    if(belongs(m, id) && !m.outgoing && !m.seen && (m.timestamp > at || (!m.timestamp && m.uptime))) n++;
  }
  return n;
}
// The oldest unread message of a chat (its place in the history), -1 when all are read.
int firstUnread(uint64_t id) {
  uint32_t at = readAt(id);
  for(unsigned i = 0; i < meshRadio.historyCount; i++) {
    auto& m = meshRadio.history[i];
    if(belongs(m, id) && !m.outgoing && !m.seen && (m.timestamp > at || (!m.timestamp && m.uptime))) return i;
  }
  return -1;
}
unsigned unreadTotal() {
  static uint32_t version = ~0u, read = ~0u;
  static uint64_t signature = 0;
  static unsigned total = 0;
  if(version == meshRadio.historyVersion() && read == readVersion && signature == channelSignature()) return total;
  threads();
  version = meshRadio.historyVersion();
  read = readVersion;
  signature = channelSignature();
  total = 0;
  for(unsigned i = 0; i < conversationCount; i++)
    if(conversations[i]) total += unread(conversations[i]);
  return total;
}
// Marks a chat's received messages seen and moves its read mark to the newest of them; true when the mark moved
// (then it still has to be saved: storeMarks).
bool markSeen(uint64_t id) {
  uint32_t at = 0;
  for(unsigned i = 0; i < meshRadio.historyCount; i++) {
    auto& m = meshRadio.history[i];
    if(belongs(m, id) && !m.outgoing) {
      at = max(at, m.timestamp);
      if(!m.seen) readVersion++;
      m.seen = true;
    }
  }
  if(at <= readAt(id)) return false;
  for(unsigned i = 0; i < markCount; i++)
    if(marks[i].id == id) marks[i].at = at;
  readVersion++;
  return true;
}
// Saves the read marks once for the chats given (ids[0..n)): in the file, dropping their old NVS marks, or, without
// the storage, each in NVS.
void storeMarks(const uint64_t* ids, unsigned n) {
  if(!n) return;
  bool saved = saveMarks();
  Preferences p;
  if(!p.begin("meshmesh-ui", false)) return;
  for(unsigned i = 0; i < n; i++) {
    String key = readKey(ids[i]);
    if(saved) {
      if(p.isKey(key.c_str())) p.remove(key.c_str());
    } else p.putUInt(key.c_str(), readAt(ids[i]));
  }
  p.end();
}
void markRead() {
  if(markSeen(recipient)) storeMarks(&recipient, 1);
}
// Every chat in the list read (MNU on Chats); the number of messages that were unread.
unsigned markAllRead() {
  threads();
  unsigned before = unreadTotal(), n = 0;
  uint64_t moved[65];
  for(unsigned i = 0; i < conversationCount; i++)
    if(conversations[i] && markSeen(conversations[i])) moved[n++] = conversations[i];
  storeMarks(moved, n);
  return before;
}
// A chat's newest received message unread again (MNU on Chats), to come back to: its read mark goes back to just
// before it. False when the chat has received nothing.
bool markUnread(uint64_t id) {
  ChatMessage* last = nullptr;
  for(int i = int(meshRadio.historyCount) - 1; i >= 0 && !last; i--)
    if(belongs(meshRadio.history[i], id) && !meshRadio.history[i].outgoing) last = &meshRadio.history[i];
  if(!last) return false;
  last->seen = false;
  readVersion++;
  if(last->timestamp && last->timestamp - 1 < readAt(id)) { // an unstamped message counts as unread by its flag alone
    for(unsigned i = 0; i < markCount; i++)
      if(marks[i].id == id) marks[i].at = last->timestamp - 1;
    storeMarks(&id, 1);
  }
  return true;
}
struct PinFile {
  uint32_t version = 1, count = 0;
  uint64_t ids[PinMax] = {};
  uint32_t check = 0;
};
void loadPins() {
  static bool loaded = false;
  if(loaded) return;
  loaded = true;
  PinFile f;
  if(readStored("/meshmesh/pins.bin", "/meshmesh/pins.tmp", &f, sizeof f) && f.version == 1 && f.count <= PinMax && f.check == fnv((const uint8_t*)&f, offsetof(PinFile, check)))
    for(unsigned i = 0; i < f.count; i++) pinned[pinCount++] = f.ids[i];
  pinVersion++;
}
bool savePins() {
  PinFile f;
  f.count = pinCount;
  for(unsigned i = 0; i < pinCount; i++) f.ids[i] = pinned[i];
  f.check = fnv((const uint8_t*)&f, offsetof(PinFile, check));
  return writeStored("/meshmesh/pins.bin", "/meshmesh/pins.tmp", &f, sizeof f);
}
// Chat names (MNU on Chats, a direct chat with a user; mesh/Aliases.h): renaming a chat to the name the node
// advertises, or to nothing, drops its own name. 0 the table is full, 1 saved, 2 kept until a restart.
const char* aliasOf(uint64_t id) { return channels::isChannel(id) ? nullptr : aliases::of(id); }
int setAlias(uint64_t id, const String& name) { return aliases::set(id, name == advertisedName(id) ? "" : name.c_str()); }
// Pins a chat at the top of the list (below the others pinned) or unpins it: 0 when PinMax are pinned already,
// 1 saved, 2 changed but not saved (no storage).
int togglePin(uint64_t id) {
  loadPins();
  unsigned at = 0;
  while(at < pinCount && pinned[at] != id) at++;
  if(at < pinCount) {
    for(unsigned i = at + 1; i < pinCount; i++) pinned[i - 1] = pinned[i];
    pinCount--;
  } else if(pinCount >= PinMax) return 0;
  else pinned[pinCount++] = id;
  pinVersion++;
  return savePins() ? 1 : 2;
}
void rememberComposer() {
  int chosen = -1;
  for(int i = 0; i < 16; i++)
    if(drafts[i].recipient == recipient) {
      chosen = i;
      break;
    }
  if(chosen < 0)
    for(int i = 0; i < 16; i++)
      if(!drafts[i].recipient) {
        chosen = i;
        break;
      }
  if(chosen < 0) {
    chosen = 0;
    for(int i = 1; i < 16; i++)
      if(drafts[i].touched < drafts[chosen].touched) chosen = i;
  }
  drafts[chosen].recipient = recipient;
  drafts[chosen].text = composer;
  drafts[chosen].touched = millis();
}
String restoredComposer() {
  for(auto& d : drafts)
    if(d.recipient == recipient) return d.text;
  return "";
}
// The Nodes menu: a list per kind of node; "Other" takes the types this firmware does not know.
enum NodeKind : uint8_t { KindUsers,
                          KindRepeaters,
                          KindRooms,
                          KindSensors,
                          KindOther,
                          NodeKinds };
uint8_t nodeKindOf(uint8_t type) { return type == 1 ? KindUsers : type == 2 ? KindRepeaters
                                                                : type == 3 ? KindRooms
                                                                : type == 4 ? KindSensors
                                                                            : KindOther; }
String nodeKindName(uint8_t kind) {
  const char* names[] = {tr("Users"), tr("Repeaters"), tr("Rooms"), tr("Sensors"), tr("Other")};
  return names[kind < NodeKinds ? unsigned(kind) : unsigned(KindOther)];
}
// Whether a node's name holds q, ASCII letters in either case.
bool nameHas(const char* name, const String& q) {
  size_t n = strlen(name), m = q.length();
  for(size_t i = 0; i + m <= n; i++) {
    size_t k = 0;
    while(k < m && tolower((unsigned char)name[i + k]) == tolower((unsigned char)q[k])) k++;
    if(k == m) return true;
  }
  return false;
}
// The rows of the Nodes menu: 0 the search bar, Users, the channels heard on air, then the other kinds.
const int nodeAirRow = 2, nodeRows = NodeKinds + 2;
int nodeKindRow(int kind) { return kind == KindUsers ? 1 : kind + 2; }
// A node list (nodeKind, or the search's every kind), its names (or the name given in Chats) holding nodeQuery: favourites first, then most recently heard; focus follows the node, not its row.
void sortNodes() {
  nodeTotal = 0;
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    const Peer& p = meshRadio.peers[i];
    const char* alias = aliasOf(p.id);
    if((nodeSearch || nodeKindOf(p.type) == nodeKind) && (nameHas(p.name, nodeQuery) || (alias && nameHas(alias, nodeQuery)))) nodeOrder[nodeTotal++] = i;
  }
  uint32_t now = millis();
  auto before = [&](const Peer& a, const Peer& b) {if(a.favourite!=b.favourite)return a.favourite;if(a.heard!=b.heard)return a.heard;return a.heard&&now-a.seen<now-b.seen; };
  for(unsigned i = 1; i < nodeTotal; i++)
    for(unsigned j = i; j > 0 && before(meshRadio.peers[nodeOrder[j]], meshRadio.peers[nodeOrder[j - 1]]); j--) std::swap(nodeOrder[j], nodeOrder[j - 1]);
  if(!nodeTotal) {
    selected = 0;
    return;
  }
  for(unsigned i = 0; i < nodeTotal; i++)
    if(meshRadio.peers[nodeOrder[i]].id == focusNode) {
      selected = i;
      return;
    }
  selected = constrain(selected, 0, int(nodeTotal) - 1);
  focusNode = meshRadio.peers[nodeOrder[selected]].id;
}
Peer* focusedPeer() { return peerOf(focusNode); }
String netError();
String petTileDetail();
String diceTileDetail();
String tallyTileDetail();
uint16_t tallyHue(unsigned i);
bool tallyAdding();
String diceEditTitle();
unsigned diceEditLimit();
String diceEditHint();
String diceEditOk();
bool diceEditRaw();
void gameOpen();
void spectrumEnter(); // UiSpectrum.inc
void packetsLeave();  // UiPackets.inc
void gameLeave();
String gameTitle();
String gameTileDetail();
String chessTileDetail();
String chessTitle();
String tourTitle();
String duelTileDetail(int kind);
String duelTitle();
bool sharedPage(Page p) { return p == Radio || p == Display || p == GpsSettings || p == Sensors || p == Network || p == Diagnostics || p == Help || p == Library; }
// The settings editors (UiSettings.inc): Radio, Screen & device and GPS, each a draft of the config saved at once.
bool editorPage() { return page == Radio || page == Display || page == GpsSettings; }
// Leaving the radar pages keeps the radar running while the web page or the wardrive nets log holds it.
// A page opened from the menu, the settings, the map or a hotkey goes back there (NetList is Network's own).
// BACK returns to the menu tile or the settings row that was opened.
int homeSelected = 0, settingsSelected = 0, folderSelected = 0;
// The row Home opens on: the first app, below the firmware update row while that is shown (UiHome.inc, updateTick).
bool updateRow = false;
int homeFirst() { return updateRow ? 1 : 0; }
// An app opened from a folder goes back to the folder (with its tile selected) where it would go Home.
bool pickOpen = false; // a list picker (UiPick.inc) covers the page; changing the page closes it
enum PickKind { PickPreset, // the radio preset (Radio)
                PickRegion, // the default region of our floods (Radio)
                PickScope, // a channel's region (its card and the chat settings)
                PickNode, // the nodes with a position (MNU on the map)
                PickZone }; // the time zone (Screen & device)
void openPick(PickKind kind);
bool mapPathShown = false; // the map shows a message's path (UiMap.inc); any change of page ends it
void loadLibrary(); // UiMap.inc
void openAtUnread(); // UiChat.inc
void change(Page next, bool back = false) {
  pickOpen = false;
  mapPathShown = false;
  if(next == Home && appFolder >= 0 && page != Home && page != Folder) {
    uint8_t o[AppEntriesMax];
    if(appsShown(o, appFolder)) {
      folderOpen = appFolder;
      next = Folder;
      back = true;
    }
  }
  if(next == Home) appFolder = -1;
  playMenu = airCard = airMenu = false;
  airShown = -1;
  if(page == Folder) folderSelected = selected;
  if(next == PeopleView) tallyNew = false;
  if(sharedPage(next) && !sharedPage(page) && page != NetList) subReturn = page;
  if(page == Home) homeSelected = selected;
  if(next == UpdateView && page != UpdateView && page != NetList && page != ChangesView) updateReturn = page;
  if(next == NetList) netReturn = page == UpdateView ? UpdateView : Network;
  if(page == Settings) settingsSelected = selected;
  if(page == Game && next != Game) gameLeave();
  if(next == Game && page != Game) gameOpen();
  if(next == SpectrumView && page != SpectrumView) spectrumEnter();
  if(page == SpectrumView && next != SpectrumView) spectrum::close();
  if(page == PacketView && next != PacketView) packetsLeave();
  if(page == Chat && next != Chat) rememberComposer();
  if(next != Chat && next != ChatMenu) linkedTo = 0;
  if(next == Chat && page != ChatMenu) chatPicked = false; // the message menu returns to its pick
  bool radarPage = next == Scope || next == Homing || next == Motion;
  if(radarPage && page != Scope && page != Homing && page != Motion) {
    scopeManual = false;
    radar.letGo();
  }
  if(radarPage) radar.open();
  else if(!webRadarActive() && !wardrive::holdsRadar()) radar.close();
  if(radarPage || !webRadarActive()) radar.setCsi(next != Motion ? Radar::CsiOff : csiBeaconRole ? Radar::CsiBeacon
                                                                                                 : Radar::CsiSensor);
  if(next == Scope) radar.untrack();
  bool fromAir = page == ChannelAdd && airList;
  if(page == ChannelAdd && next != ChannelAdd) airList = false;
  Page left = page;
  page = next;
  selected = back && next == Home ? homeSelected : back && next == Folder   ? folderSelected
                                                 : back && next == Settings ? settingsSelected
                                                 : next == Home             ? homeFirst()
                                                 : next == Nodes            ? (fromAir ? nodeAirRow : back && nodeSearch ? 0
                                                                                                    : back               ? nodeKindRow(nodeKind)
                                                                                                                         : 1) // 0: the search bar
                                                                            : 0;
  chatOffset = 0;
  action = 0;
  editing = false;
  deleteArmed = false;
  dirty = true;
  if(next == Radio || next == Display || next == GpsSettings) draft = config;
  if(next == Threads) threads();
  if(next == Threads && back && left == Chat) // back from a chat: keep it highlighted, not the top row
    for(unsigned i = 0; i < conversationCount; i++)
      if(conversations[i] == recipient) selected = i;
  if(next == Chat) {
    composer = restoredComposer();
    if(left != ChatMenu) openAtUnread(); // before the messages are marked read
    markRead();
  }
  if(next == Library) loadLibrary();
  // A card opened from elsewhere (a server's page, a chat) goes back to the list of its kind.
  if(next == Node && page != NodeList && page != NodesMenu && page != Node) {
    nodeSearch = false;
    nodeQuery = "";
    if(Peer* p = focusedPeer()) nodeKind = nodeKindOf(p->type);
  }
  if(next == Nodes) {
    nodeSearch = false;
    nodeQuery = "";
  }
  if(next == NodeList) {
    nodeBar = false;
    sortNodes();
  }
  if(next == NetList) internet.rescan();
}

// Time, distances and short labels.
bool localTime(time_t at, tm& out) {
  if(at < 1700000000) return false;
  at += config.offsetAt(at) * 60;
  out = *gmtime(&at);
  return true;
}
String clockText() {
  tm v;
  if(!localTime(time(nullptr), v)) return "--:--";
  return timetext::time(v.tm_hour, v.tm_min);
}
String timeText(uint32_t at) {
  tm v, today;
  if(!localTime(at, v)) return "";
  if(!localTime(time(nullptr), today) || (v.tm_yday == today.tm_yday && v.tm_year == today.tm_year)) return timetext::time(v.tm_hour, v.tm_min);
  char b[24];
  snprintf(b, sizeof b, "%02d-%02d", v.tm_mday, v.tm_mon + 1);
  return b;
}
// A local time's hour and minute, "9:05" or "9:05 AM"; empty without a clock time.
String hourText(uint32_t at) {
  tm v;
  if(!localTime(at, v)) return "";
  return timetext::time(v.tm_hour, v.tm_min);
}
// The local day of a time, counted from 1970; -1 without a clock time.
long dayNumber(uint32_t at) {
  tm v;
  if(!localTime(at, v)) return -1;
  return (long(at) + config.offsetAt(at) * 60L) / 86400;
}
String dateText(uint32_t at);
// A chat's day line: "Today", "Yesterday", else the date ("Thursday, December 4").
String dayText(uint32_t at) {
  long day = dayNumber(at), today = dayNumber(time(nullptr));
  if(day >= 0 && day == today) return t("Today");
  if(day >= 0 && day == today - 1) return t("Yesterday");
  return dateText(at);
}
String dateText() { return dateText(time(nullptr)); }
String dateText(uint32_t at) {
  tm v;
  if(!localTime(at, v)) return t("Clock not set");
  const char* days[] = {tr("Sunday"), tr("Monday"), tr("Tuesday"), tr("Wednesday"), tr("Thursday"), tr("Friday"), tr("Saturday")};
  // Month names as the date below uses them (Russian: genitive).
  const char* months[] = {tr("January"), tr("February"), tr("March"), tr("April"), tr("May"), tr("June"), tr("July"), tr("August"), tr("September"), tr("October"), tr("November"), tr("December")};
  String s = t("{weekday}, {month} {day}");
  s.replace("{weekday}", days[v.tm_wday]);
  s.replace("{month}", months[v.tm_mon]);
  s.replace("{day}", String(v.tm_mday));
  return s;
}
String ago(uint32_t ms) {
  uint32_t s = ms / 1000;
  if(s < 60) return t("now");
  if(s < 3600) return String(s / 60) + t(" min");
  if(s < 86400) return String(s / 3600) + t(" h");
  return String(s / 86400) + t(" d");
}
// Wardrive signal: a path hash, SNR in quarter dB and its colour (Wardrive.h).
String hashText(const uint8_t* h, uint8_t size) {
  String s;
  char b[3];
  for(uint8_t i = 0; i < size && i < 3; i++) {
    snprintf(b, 3, "%02X", h[i]);
    s += b;
  }
  return s;
}
String snrText(int8_t q) { return String(q / 4.0f, 1) + t(" dB"); }
uint16_t snrColor(int8_t q) { return q == -128 ? bad : q >= 20  ? ok
                                                     : q >= -20 ? warn
                                                                : alert; } // quarter dB: 5 dB and over, -5 dB and over, weaker; -128 nobody
String pathText(const Peer& p) {
  if(p.pathLength == 255) return t("path unknown");
  if(!(p.pathLength & 63)) return t("direct");
  return count(p.pathLength & 63, "hop", "hops");
}
String typeText(uint8_t type) {
  switch(type) {
  case 1: return t("Chat node");
  case 2: return t("Repeater");
  case 3: return t("Room server");
  case 4: return t("Sensor");
  }
  return t("Node");
}
// An RGB565 colour at a share of its brightness: a map dot's rim in its own hue, darker.
uint16_t darker(uint16_t c, float f = .6f) { return uint16_t(int(((c >> 11) & 31) * f) << 11 | int(((c >> 5) & 63) * f) << 5 | int((c & 31) * f)); }
uint16_t typeColor(uint8_t type) { return type == 2 ? secondary : type == 3 ? warn
                                                                : type == 4 ? info
                                                                            : accent; }
bool distanceTo(double lat, double lon, float& metres, float& bearing) {
  if(!hardware.gpsFix()) return false;
  double la1 = hardware.gps.location.lat() * M_PI / 180, la2 = lat * M_PI / 180, dl = (lon - hardware.gps.location.lng()) * M_PI / 180;
  double a = sin((la2 - la1) / 2) * sin((la2 - la1) / 2) + cos(la1) * cos(la2) * sin(dl / 2) * sin(dl / 2);
  metres = 12742000 * atan2(sqrt(a), sqrt(1 - a));
  bearing = fmod(atan2(sin(dl) * cos(la2), cos(la1) * sin(la2) - sin(la1) * cos(la2) * cos(dl)) * 180 / M_PI + 360, 360);
  return true;
}
bool distanceTo(const Peer& p, float& metres, float& bearing) { return p.position && distanceTo(p.latitude, p.longitude, metres, bearing); }
String distanceText(float m, float bearing) {
  const char* dirs[] = {tr("N"), tr("NE"), tr("E"), tr("SE"), tr("S"), tr("SW"), tr("W"), tr("NW")};
  int k = int((bearing + 22.5f) / 45) % 8;
  return units::length(m) + " " + dirs[k];
}

// Status bar (HUD): title on the left; radio, GPS, links, battery and clock on the right.
String title() {
  if(locked) return config.name;
  switch(page) {
  case Home: return "Murmur";
  case Threads: return t("Chats");
  case Chat: return nameOf(recipient);
  case Map: return t("Map");
  case Nodes: return t("Nodes");
  case NodeList: return (nodeSearch ? String(t("Search")) : nodeKindName(nodeKind)) + (nodeTotal ? " (" + String(nodeTotal) + ")" : String());
  case Node: {
    Peer* p = focusedPeer();
    return p ? String(p->name) : t("Node");
  }
  case Sensors: return t("Navigation");
  case Settings: return t("Settings");
  case Radio: return t("Radio");
  case Display: return t("Screen & device");
  case GpsSettings: return "GPS";
  case Network: return t("Connections");
  case Diagnostics: return t("Module health");
  case BatteryView: return t("Battery");
  case SpectrumView: return t("Spectrum");
  case PacketView: return t("Packets");
  case Help: return t("Keys");
  case About: return t("About");
  case Library: return t("Saved maps");
  case Scope: return t("Radar: signals");
  case Homing: return t("Homing");
  case Game: return gameTitle();
  case Motion: return t("Radar: motion (CSI)");
  case NetList: return t("Internet over Wi-Fi");
  case ChessList: return t("Chess") + " · ELO " + String(rating::book.myElo());
  case ChessPick: return t("New chess game");
  case ChessBoard: return chessTitle();
  case ChessTour: return tourTitle();
  case ChessTourNew: return t("New tournament");
  case PetView: return t("Pet");
  case DiceView: return t("Dice");
  case PeopleView: return t("Quick counter");
  case WardriveView: return t("Wardrive");
  case QuickView: return t("Quick send");
  case Remote: return t("Server and route");
  case RolePick: return t("Device mode");
  case AreaPick: return t("Radio area");
  case UpdateView: return t("Firmware info");
  case ChangesView: return t("What's new");
  case ChannelAdd: return airList ? t("Channels on air") : t("Add a channel");
  case ChannelInfo: return nameOf(focusChannel);
  case ChatMenu: return nameOf(recipient);
  case NodesMenu: return t("Nodes");
  case ThreadsMenu: return t("Chats");
  case Folder: return appsFolderName(folderOpen);
  case CheckersList:
  case SeaList:
  case DuelPick:
  case CheckersBoard:
  case SeaBoard: return duelTitle();
  case ServerHome: return config.role == RoleRoom ? t("Room server") : t("Repeater");
  }
  return "";
}
// The page shows the unread count itself (home or a folder with the Chats row, or a folder holding it, on screen):
// the status bar leaves its envelope out. Set by the page, cleared for every frame (draw()).
bool unreadOnPage = false;
bool packetInfo = false; // the Packets page shows one packet's details (UiPackets.inc)
Page homePage();
// The status bar's back arrow: BACK leads somewhere other than the home menu (a list, a card, a folder, the page a
// shared page was opened from). The home menu, a folder and the pages opened straight from the menu have none.
bool backArrow() {
  if(locked || page == Home || page == Folder || page == homePage()) return false;
  if(page == Map && mapPathShown) return true; // BACK returns to the message
  if(sharedPage(page)) return subReturn != homePage() || appFolder >= 0;
  switch(page) {
  case Threads:
  case Map:
  case Nodes:
  case Settings:
  case Scope:
  case Motion:
  case Game:
  case ChessList:
  case CheckersList:
  case SeaList:
  case DiceView:
  case QuickView:
  case PeopleView:
  case WardriveView:
  case BatteryView:
  case SpectrumView:
  case RolePick: return appFolder >= 0;
  case PacketView: return appFolder >= 0 || packetInfo; // BACK closes a packet's details first // a menu app: back to its folder, if it came from one
  case PetView: return appFolder >= 0 || homePage() != Home; // a repeater's or room's pet: back to its page
  default: return true;
  }
}
void statusBar() {
  auto& d = g();
  d.fillRect(0, 0, 320, 20, surfaceBar);
  d.drawFastHLine(0, 20, 320, border);
  int x = 315;
  String clock = clockText();
  textRight(x, 15, clock, textPrimary, bold);
  x -= measure(clock, bold) + 8;
  uint16_t mv = hardware.batteryMv;
  bool external = hardware.usbPower >= 0 ? hardware.usbPower > 0 : mv > 4250;
  unsigned pct = batteryPercent(mv);
  // Always the percentage (or volts), also while charging: the M9 always has its battery. On the charger batteryMv
  // is the cell's estimated resting voltage, without the charger's lift (Hardware::batterySample).
  if(mv) {
    String p = config.batteryVolts ? String(mv / 1000.f, 2) + "V" : String(pct) + "%";
    textRight(x, 14, p, textMuted, small);
    x -= measure(p, small) + 3;
  }
  // The battery in the colour of its state (full on external power), a plug 1 px to its left on external power.
  uint16_t level = !mv ? graphicMuted : external || pct > 30 ? ok
                                      : pct > 15             ? warn
                                                             : bad;
  x -= 6;
  battery(x, 7, !mv ? 0 : external ? 6
                                   : max(1u, 6 * pct / 100),
          level);
  x -= 3;
  if(external) {
    plug(x - 4, 5, level);
    x -= 8;
  }
  bool fresh = meshRadio.lastRxAt && millis() - meshRadio.lastRxAt < 600000;
  bars(x - 15, 15, meshRadio.ready && fresh ? max(1u, snrLevel(meshRadio.lastSnr)) : 0, ok);
  if(!meshRadio.ready) {
    d.drawLine(x - 15, 5, x - 4, 15, bad);
    d.drawLine(x - 4, 5, x - 15, 15, bad);
  }
  x -= 21;
  if(meshRadio.busy()) {
    tri(x + 2, 10, 0, 3, accent);
    x -= 9;
  }
  if(config.gps) {
    icon(IcPin, x - 4, 9, 5, hardware.gpsFix() ? ok : hardware.clockConflict ? bad
                                                                             : warn,
         surfaceBar);
    x -= 13;
  }
  if(portalActive()) {
    wifiMark(x - 12, 5, accent);
    x -= 17;
  } else if(internet.state != Internet::Off && internet.state != Internet::Paused) {
    wifiMark(x - 12, 5, internet.online() ? ok : iconSubtle);
    x -= 17;
  }
  if(bleActive()) {
    icon(IcBle, x - 3, 9, 5, info, surfaceBar);
    x -= 10;
  }
  if(config.quietNow()) { // quiet hours (do not disturb)
    icon(IcMoon, x - 4, 10, 4, iconMuted, surfaceBar);
    x -= 12;
  }
  unsigned n = page == Threads || page == ThreadsMenu || page == Chat || unreadOnPage ? 0 : unreadTotal();
  if(n) {
    String c = String(n);
    textRight(x, 14, c, warn, small);
    x -= measure(c, small) + 2;
    icon(IcMail, x - 7, 10, 7, warn, surfaceBar);
    x -= 19;
  }
  String name = title();
  if(backArrow()) {
    tri(10, 10, 3, 4, iconMuted);
    text(17, 15, fit(name, x - 22, bold), textPrimary, bold);
  } else if(page == Home && !locked) {
    // The firmware version beside the name, when the status icons leave room for it.
    String full = name + " v" MESHMM_VERSION;
    text(8, 15, measure(full, bold) <= x - 14 ? full : name, accent, bold);
  } else text(8, 15, fit(name, x - 14, bold), page == Home ? accent : textPrimary, bold);
}
// The notice takes the key bar's place for its 3.5 s: every page draws down to the bar, so anywhere higher it
// covered buttons and text (often the very button an "OK again" notice is about); the keys come back after.
void drawToast() {
  if(!toast.length() || millis() - toastAt >= 3500) return;
  auto& d = g();
  d.fillRect(0, 221, 320, 19, surfaceFocus);
  d.drawFastHLine(0, 220, 320, border);
  d.fillRoundRect(6, 224, 3, 13, radiusStripe, toastColor);
  text(16, 235, fit(toast, 298), textPrimary);
}
void scrollbar(int first, int visible, int total, int y, int h) {
  if(total <= visible) return;
  int th = max(12, h * visible / total), ty = y + (h - th) * first / max(1, total - visible);
  g().fillRoundRect(315, y, 3, h, radiusStripe, surfaceCard);
  g().fillRoundRect(315, ty, 3, th, radiusStripe, graphicSubtle);
}
// The highlight alone marks the selection, as on home: surfaceSelect, light so that it shows in sunlight; what the row
// draws on it turns dark (onRow). An unselected row is not painted: it would only write bg over the cleared bg, and on
// the M9 every filled pixel is a PSRAM write (half of a home frame was fills).
void selectRow(int x, int y, int w, int h, int r) {
  panel(x, y, w, h, surfaceSelect, r);
  selRow = {int16_t(x), int16_t(y), int16_t(x + w), int16_t(y + h), true, false};
}
void listRow(int y, int h, bool focus) {
  if(focus) selectRow(8, y, 304, h, radiusRow);
}
// The first row of a game list (chess, checkers, sea battle): a plus in a disc centred at cy, "New game" and a hint.
void newGameRow(int cy, int r, int hintY, const String& hint, int hintW) {
  g().fillCircle(32, cy, r, accentDeep);
  g().fillRect(31, cy - 8, 3, 17, accent);
  g().fillRect(24, cy - 1, 17, 3, accent);
  text(56, cy - 4, t("New game"), textPrimary, bold);
  text(56, hintY, fit(hint, hintW, small), textMuted, small);
}

// Menu and settings rows (Settings, the server page, a chat's and the nodes' menus): 304 wide at x 8, 21 or 23 high.
// The text's baseline is y + 15 in a 21-high row, y + 16 in a 23-high one.
int rowBaseline(int y, int h) { return y + (h + 9) / 2; }
// The highlight and the row's name at the left.
void settingRow(int y, int h, const String& name, uint16_t color, bool focus) {
  listRow(y, h, focus);
  text(24, rowBaseline(y, h), name, color);
}
void settingRow(int y, int h, const String& name, bool focus) { settingRow(y, h, name, focus ? textPrimary : textMuted, focus); }
// A focused value that Left/Right change: right-aligned with an arrow on each side. Fit a long value before.
void stepValue(int y, int h, const String& value) {
  int w = measure(value, bold);
  tri(300, y + h / 2, 1, 4, accent);
  text(292 - w, rowBaseline(y, h), value, accent, bold);
  tri(284 - w, y + h / 2, 3, 4, accent);
}
// A row that is an action, its label centred: `fill` when focused, `rest` otherwise. An inactive one (nothing to
// save or erase) is a plain card with a ring when focused.
void buttonRow(int y, int h, const String& label, bool focus, uint16_t fill, uint16_t rest, bool active = true, int x = 8, int w = 304) {
  panel(x, y, w, h, active ? (focus ? fill : rest) : surfaceCard, radiusRowCompact);
  if(focus && !active) ring(x, y, w, h, radiusRowCompact, border);
  textCenter(x + w / 2, rowBaseline(y, h), label, active ? (focus ? onFill : textPrimary) : textMuted, bold);
}
// An on/off switch, 30 x 16 (Connections, Sensors, the server page, the nodes' menu).
// On the selected row: a dark track (muted when off) with a knob in the row's colour.
void toggle(int x, int y, bool on) {
  bool sel = inSelect(x + 15, y + 8);
  g().fillRoundRect(x, y, 30, 16, radiusSwitch, sel ? (on ? onSelect : onSelectMuted) : on ? accent
                                                                                           : border);
  g().fillCircle(on ? x + 22 : x + 8, y + 8, 6, sel ? surfaceSelect : on ? onFill
                                                                         : graphicMuted);
}

// Module health: the same eight modules as the diagnostics page. A GPS switched off in the settings is not a fault.
constexpr int ModuleGps = 5;
bool moduleOff(int i) { return i == ModuleGps && !config.gps; }
unsigned moduleStates(bool* state) {
  bool s[] = {meshRadio.ready, hardware.keyboardOk, hardware.sdOk, hardware.fsOk, hardware.rtcValid, hardware.gps.passedChecksum() > 0, hardware.compassSample, hardware.imuSample};
  unsigned faults = 0;
  for(int i = 0; i < 8; i++) {
    if(state) state[i] = s[i];
    faults += !s[i] && !moduleOff(i);
  }
  return faults;
}
// The cursor's bar, x where the next glyph would start: after the text 2 px wide, in the text 1 px in the gap before
// the next glyph (a wider bar would cover its first stroke).
void caretBar(int x, int y, bool end) { g().fillRect(end ? x + 1 : x - 1, y, end ? 2 : 1, 12, accent); }
#include "ui/UiHome.inc"
#include "ui/UiChat.inc"
#include "ui/UiMap.inc"
#include "ui/UiNodes.inc"
#include "ui/UiSensors.inc"
#include "ui/UiRadar.inc"
#include "ui/UiSettings.inc"
#include "ui/UiWardrive.inc"
#include "ui/UiQuick.inc"
#include "ui/UiNetwork.inc"
#include "ui/UiSystem.inc"
#include "ui/UiBattery.inc"
#include "ui/UiSpectrum.inc"
#include "ui/UiPackets.inc"
#include "ui/UiServer.inc"
#include "ui/UiChannels.inc"
#include "ui/UiPick.inc"
#include "ui/UiRemote.inc"
void drawEditing() {
  targetCount = hintCount = 0; // the page under the dialog does not take taps
  uint16_t* px = g().getBuffer();
  for(int i = 0; i < 320 * 240; i++) px[i] = (px[i] >> 1) & 0x7bef; // dim the page under the dialog
  bool key = page == Network, pass = page == NetList || page == ServerHome;
  panel(12, 60, 296, 122, surfaceFocus, radiusDialog);
  g().drawRoundRect(12, 60, 296, 122, radiusDialog, border);
  text(26, 82, key ? t("Network key · 64 hex") : page == ChannelAdd                   ? channelEditTitle()
                                               : page == ChessTourNew                 ? String(t("Tournament name"))
                                               : page == PetView                      ? String(t("Pet name"))
                                               : page == PeopleView                   ? String(t("Counter name"))
                                               : page == ThreadsMenu                  ? String(t("Chat name"))
                                               : page == DiceView                     ? diceEditTitle()
                                               : page == ServerHome                   ? serverEditTitle()
                                               : remoteEditPage()                     ? remoteEditTitle()
                                               : freqEditing()                        ? String(t("Frequency, MHz"))
                                               : page == Radio && selected != RowName ? String(t("Region"))
                                               : regionEditPage()                     ? String(t("Region of the channel"))
                                               : pass                                 ? fit(t("Wi-Fi password: ") + pendingSsid, 268, bold)
                                                                                      : t("Device name"),
       textPrimary, bold);
  panel(24, 92, 272, 52, surfaceWell, radiusField);
  g().drawRoundRect(24, 92, 272, 52, radiusField, accent);
  String rows[10];
  unsigned n = wrap(edit, rows, 10, 258), row = 0, bytes = 0;
  caretSpot(edit, rows, n, editCaret.at(edit), row, bytes);
  unsigned first = min(n > 3 ? n - 3 : 0, row); // a long text shows its end, or the row with the cursor
  for(unsigned i = first; i < n && i < first + 3; i++) text(32, 108 + (i - first) * 15, rows[i], textPrimary);
  caretBar(32 + (n ? measure(rows[row].substring(0, bytes)) : 0), 98 + int(row - first) * 15, editCaret.at(edit) == edit.length());
  textRight(294, 160, freqEditing() ? String(FreqMin, 0) + "-" + String(FreqMax, 0) + t(" MHz") : String(edit.length()) + "/" + String(key ? 64 : (page == Radio && selected != RowName) || regionEditPage() ? int(regions::NameBytes)
                                                                                                                                                : page == ChannelAdd                                         ? channelEditLimit()
                                                                                                                                                : page == ServerHome                                         ? serverEditLimit()
                                                                                                                                                : remoteEditPage()                                           ? remoteEditLimit()
                                                                                                                                                : pass                                                       ? 63
                                                                                                                                                : page == ChessTourNew                                       ? 32
                                                                                                                                                : page == PetView                                            ? 15
                                                                                                                                                : page == DiceView                                           ? diceEditLimit()
                                                                                                                                                : page == PeopleView                                         ? int(people::NameBytes)
                                                                                                                                                                                                             : 24) +
                                                                                                    t(" bytes"),
            textSubtle, small);
  if(page == DiceView) {
    text(26, 160, diceEditHint(), textSubtle, small);
  } else if(page == ChannelAdd) {
    text(26, 160, fit(channelEditHint(), 230, small), textSubtle, small);
  } else if(remoteEditPage()) {
    text(26, 160, remoteEdit == EditPassword ? t("Saved after a successful login") : t("As in the MeshCore app: ver, get name, neighbors..."), textSubtle, small);
  } else if(page == ServerHome) {
    text(26, 160, serverEditHint(), textSubtle, small);
  } else if(freqEditing()) {
    text(26, 160, t("Same on every node; 1 kHz steps"), textSubtle, small);
  } else if((page == Radio && selected != RowName) || regionEditPage()) { // the name (Radio row 0) has none, as before
    text(26, 160, page == Radio ? t("As on repeaters: nl, ams...; empty: none") : t("As on repeaters: nl, ams...; empty: default"), textSubtle, small);
  } else if(page == ThreadsMenu) {
    text(26, 160, t("On this board only; empty: the original"), textSubtle, small);
  } else if(pass) text(26, 160, t("8-63 characters"), textSubtle, small);
  text(26, 175, page == DiceView ? diceEditOk() : page == ChannelAdd ? channelEditOk()
                                                : remoteEditPage()   ? (remoteEdit == EditPassword ? t("OK: log in   BACK: cancel") : t("OK: send   BACK: cancel"))
                                                : serverPostEdit()   ? t("OK: post   BACK: cancel")
                                                                     : t("OK: save   BACK: cancel"),
       textMuted, small);
}
#include "games/solitaire/UiSolitaire.inc"
#include "games/chess/UiChess.inc"
#include "games/duel/UiDuel.inc"
#include "games/chess/UiTour.inc"
#include "games/pet/UiPet.inc"
#include "games/dice/UiDice.inc"
#include "apps/UiTally.inc"
#include "ui/UiUpdate.inc"
String tourTitle() { return tourOpen && tourOpen->state != tour::Free ? String(tourOpen->name) : t("Tournament"); }
String chessTitle() { return chessOpen && chessOpen->state != ChessMatch::Free ? t("Chess · ") + chessOpen->name : t("Chess"); }
// "uiperf" over USB: frames drawn per page since the last report, with the time spent drawing into the
// canvas and sending it to the panel (average/longest, ms) and the rows sent per frame.
constexpr int PageCount = sizeof pageNames / sizeof *pageNames;
static_assert(PageCount == ChangesView + 1, "a name for every page, ChangesView last"); // frameStats is indexed by page
constexpr int PerfSlots = PageCount + 1; // every page, then the lock screen
struct FrameStats {
  uint32_t frames, drawUs, drawMax, flushUs, flushMax, rows;
};
FrameStats frameStats[PerfSlots];
uint32_t perfSince = 0;
String perfReport() {
  String r = "UIPERF " + String((millis() - perfSince) / 1000) + " s";
  for(int i = 0; i < PerfSlots; i++) {
    auto& p = frameStats[i];
    if(!p.frames) continue;
    const char* name = i < PerfSlots - 1 ? pageNames[i] : "locked";
    char line[128];
    snprintf(line, sizeof line, "\n%s frames=%lu draw=%.1f/%.1f flush=%.1f/%.1f ms rows=%lu", name, (unsigned long)p.frames, p.drawUs / 1000.f / p.frames, p.drawMax / 1000.f, p.flushUs / 1000.f / p.frames, p.flushMax / 1000.f, (unsigned long)(p.rows / p.frames));
    r += line;
  }
  memset(frameStats, 0, sizeof frameStats);
  perfSince = millis();
  return r;
}
// The boot screen (uiSplash) stays at least splashMs while the start finishes; the loop runs meanwhile (radio, USB),
// only drawing waits, and the boot mode choice starts its countdown when it shows.
constexpr uint32_t splashMs = 2000;
bool splashHold = false;
uint32_t splashAt = 0;
// Plugged in: the status bar's battery with its plug, large, for chargeMs (drawCharging in uiTick). A dark screen
// lights for it and goes dark again unless a key was pressed meanwhile.
constexpr uint32_t chargeMs = 1500;
int8_t chargeSeen = -1; // hardware.usbPower at the last tick: -1 not read yet (no splash at boot)
bool chargeShown = false, chargeDark = false;
uint32_t chargeAt = 0;
void draw() {
  if(splashHold) return;
  uint32_t started = micros();
  chooseTheme();
  auto& c = g();
  c.fillScreen(surfacePage);
  selRow = {};
  targetCount = hintCount = 0;
  unreadOnPage = false;
  if(powerOffPending()) {
    drawOff();
    nightFrame();
    hardware.flush();
    return;
  }
  if(locked) drawLocked();
  else if(pickOpen) drawPick();
  else switch(page) {
    case Home: drawHome(); break;
    case Threads: drawThreads(); break;
    case Chat: drawChat(); break;
    case Map: drawMap(); break;
    case Library: drawLibrary(); break;
    case Nodes: drawNodes(); break;
    case NodeList: drawNodeList(); break;
    case Node: drawNode(); break;
    case Sensors: drawSensors(); break;
    case Settings: drawSettings(); break;
    case Radio:
    case Display:
    case GpsSettings: drawEditor(); break;
    case Network: drawNetwork(); break;
    case NetList: drawNetList(); break;
    case Diagnostics: drawDiagnostics(); break;
    case BatteryView: drawBattery(); break;
    case SpectrumView: drawSpectrum(); break;
    case PacketView: drawPackets(); break;
    case Help: drawHelp(); break;
    case About: drawAbout(); break;
    case Scope: drawScope(); break;
    case Homing: drawHoming(); break;
    case Game: drawGame(); break;
    case Motion: drawMotion(); break;
    case ChessList: drawChessList(); break;
    case ChessPick: drawChessPick(); break;
    case ChessBoard: drawChessBoard(); break;
    case ChessTour: drawTourCard(); break;
    case ChessTourNew: drawTourNew(); break;
    case RolePick: drawRolePick(); break;
    case AreaPick: drawAreaPick(); break;
    case UpdateView: drawUpdate(); break;
    case ChangesView: drawChanges(); break;
    case ServerHome: drawServer(); break;
    case PetView: drawPet(); break;
    case DiceView: drawDice(); break;
    case QuickView: drawQuick(); break;
    case PeopleView: drawTally(); break;
    case WardriveView: drawWardrive(); break;
    case ChannelAdd: drawChannelAdd(); break;
    case ChannelInfo: drawChannelInfo(); break;
    case ChatMenu: drawChatMenu(); break;
    case NodesMenu: drawNodesMenu(); break;
    case ThreadsMenu: drawThreadsMenu(); break;
    case Remote: drawRemote(); break;
    case Folder: drawFolder(); break;
    case CheckersList:
    case SeaList: drawDuelList(); break;
    case DuelPick: drawDuelPick(); break;
    case CheckersBoard:
    case SeaBoard: drawDuelGame(); break;
    }
  statusBar();
  if(editing && !locked) drawEditing();
  drawToast();
  nightFrame();
  uint32_t drawn = micros();
  hardware.flush();
  uint32_t sent = micros();
  auto& p = frameStats[locked ? PerfSlots - 1 : page];
  p.frames++;
  p.drawUs += drawn - started;
  p.drawMax = max(p.drawMax, drawn - started);
  p.flushUs += sent - drawn;
  p.flushMax = max(p.flushMax, sent - drawn);
  p.rows += hardware.flushRows;
}
}
static bool realErase = false; // DEL tapped in the footer: a real delete
bool uiRadarPage() { return page == Scope || page == Homing || page == Motion; }
bool uiScreenOff() { return wakeOnly; }
bool uiSpectrumShown() { return page == SpectrumView && !locked && !wakeOnly; }
String uiPerf() { return perfReport(); }
void uiFarewell() {
  farewell = true;
  wakeOnly = locked = false;
  hardware.brightness(config.brightness);
  draw();
}
// The boot screen while the radio, maps and the rest start: the name large, what it is, the version and build.
// A murmuration: starlings moving as one network. A large and a small lobe of the flock, tilted against each other
// and joined by a thin curved neck; across each lobe the density rises and falls in bands where the sheet of birds
// turns over; birds faint toward the edges; a few strays ahead. The same flock every boot (fixed seed).
void drawFlock(int cx, int cy) {
  auto& d = g();
  uint32_t seed = 0x5eed1e55;
  auto rnd = [&]() {
    seed = seed * 1664525 + 1013904223;
    return (seed >> 8) / 16777216.f;
  };
  // Drawn around (cx, cy), then stretched sideways so the flock crosses the whole screen, edge to edge.
  constexpr float stretch = 1.3f;
  auto sx = [&](float x) { return 160 + (x - cx - 20) * stretch; };
  auto bird = [&](float x, float y, float faint) { d.drawPixel(int(sx(x)), int(y), mix(theme->textPrimary, theme->surfacePage, constrain(.1f + .75f * faint, 0.f, 1.f))); };
  struct Lobe {
    float x, y, rx, ry, tilt, bands, phase;
    int birds;
  } lobes[] = {{-38, 4, 62, 30, -.28f, 9, 0, 990}, {66, -8, 34, 20, .45f, 7, 1.7f, 430}};
  for(auto& l : lobes) {
    float c = cosf(l.tilt), s = sinf(l.tilt);
    for(int n = 0; n < l.birds;) {
      float u = rnd() * 2 - 1, v = rnd() * 2 - 1, r = u * u + v * v;
      if(r > 1) continue;
      float wobble = 1 + .18f * sinf(5 * atan2f(v, u) + l.phase); // a ragged, living outline
      if(sqrtf(r) > wobble * (.75f + .25f * rnd())) continue;
      if(rnd() > .35f + .65f * (.5f + .5f * sinf(l.bands * (u * .8f + v * .6f) + l.phase))) continue; // the folds
      n++;
      float px = u * l.rx, py = v * l.ry;
      bird(cx + l.x + px * c - py * s, cy + l.y + px * s + py * c, sqrtf(r));
    }
  }
  for(int n = 0; n < 160; n++) { // the neck between the lobes
    float t = rnd();
    bird(cx + 18 + 34 * t + (rnd() - .5f) * 6, cy - 2 - 10 * sinf(float(M_PI) * t) + (rnd() - .5f) * (4 + 6 * t), .3f + .4f * rnd());
  }
  for(int k = 0; k < 9; k++) { // strays ahead of the flock
    int x = int(sx(cx + 104 + 30 * rnd())), y = cy - 30 + int(36 * rnd());
    uint16_t c = mix(theme->textPrimary, theme->surfacePage, .3f + .35f * rnd());
    d.drawPixel(x - 1, y - 1, c);
    d.drawPixel(x, y, c);
    d.drawPixel(x + 1, y - 1, c);
  }
}
void uiSplash() {
  splashAt = millis();
  chooseTheme();
  auto& d = g();
  d.fillScreen(surfacePage);
  drawFlock(150, 64);
  textCenter(160, 152, "Murmur", accent, nameFace);
  textCenter(160, 178, t("MeshCore firmware"), textMuted, big);
  textCenter(160, 198, "v" MESHMM_VERSION + String(t(" · build ")) + MESHMM_BUILD_TEXT, textSubtle, small);
  nightFrame();
  hardware.flush();
}
void uiBegin() {
  splashHold = splashAt && millis() - splashAt < splashMs; // the boot screen is up: let it stay its 2 s
  lastInput = millis();
  page = homePage();
  openRolePick(true);
  draw();
} // the role choice after every boot
String uiStatus() {
  JsonDocument d;
  d["page"] = pageNames[page];
  d["role"] = roleName(config.role);
  if(page == RolePick) d["boot_pick"] = bootPick;
  if(page == PacketView) d["packet_info"] = packetInfo;
  if(updateRow) d["update_row"] = true; // Home: row 0 is the firmware update, the apps start at 1
  if(page == Radio) {
    d["radio_preset"] = settingValue(draft, RowPreset);
    d["radio_name"] = draft.name; // unsaved, like the region
    d["radio_region"] = draft.region; // unsaved: a preset with a scope sets it (RadioPresets.h)
    d["radio_frequency"] = String(draft.frequency, 3); // unsaved, as typed or stepped
  }
  d["locked"] = locked;
  if(toast.length() && millis() - toastAt < 5000) d["toast"] = toast; // the notice on screen (checks)
  if(pickOpen) d["pick"] = pick.kind == PickPreset ? "preset" : pick.kind == PickRegion ? "region"
                                                              : pick.kind == PickScope  ? "scope"
                                                              : pick.kind == PickZone   ? "zone"
                                                                                        : "nodes";
  d["selected"] = selected;
  if(page == PeopleView) {
    d["tally_current"] = people::tally.current;
    d["tally_new"] = tallyAdding();
    d["tally_value"] = people::value();
  }
  if(page == QuickView) {
    d["quick_targets"] = quickTargets;
    d["quick_to"] = meshRadio.idText(quickReplyTo ? quickReplyTo : quickSend::state.to);
    if(!quickTargets && selected > 0) d["quick_index"] = selected - 1;
  }
  d["recipient"] = recipient == wire::Broadcast ? "ALL" : meshRadio.idText(recipient);
  d["composer"] = composer;
  d["composer_bytes"] = composer.length();
  d["composer_cursor"] = composerCaret.at(composer); // bytes before the cursor
  d["editing"] = editing;
  if(editing) d["edit_cursor"] = editCaret.at(edit); // the text itself may be a password: not given
  d["chat_offset"] = chatOffset;
  if(page == Chat || page == ChatMenu)
    if(const ChatMessage* m = pickedMessage()) {
      d["chat_pick"] = m->text;
      d["chat_link_button"] = linkFocus;
    }
  d["idle_seconds"] = (millis() - lastInput) / 1000;
  if(page == Game) gameStatus(d);
  chessStatus(d);
  duelStatus(d);
  tourStatus(d);
  if(page == Folder) {
    d["folder"] = folderOpen;
    d["folder_name"] = appsFolderName(folderOpen);
  }
  if(appFolder >= 0) d["from_folder"] = appFolder;
  if(page == Node) d["play_menu"] = playMenu;
  if(page == Nodes || page == NodeList) d["node_kind"] = nodeKind;
  if((nodeSearch || nodeQuery.length()) && (page == NodeList || page == Node)) d["node_search"] = nodeQuery;
  if(page == NodeList) d["node_bar"] = nodeBar;
  if((page == NodeList || page == Node) && focusNode && !(page == NodeList && nodeBar)) d["selected_node"] = meshRadio.idText(focusNode);
  if(page == Node) {
    d["action"] = action;
    if(playMenu) d["play_selected"] = playSel;
  }
  if(page == ChannelInfo) d["channel"] = meshRadio.idText(focusChannel);
  if(page == Network) d["wifi_qr"] = wifiQr;
  if(page == ChatMenu) chatMenuStatus(d);
  if(page == Map) mapStatus(d);
  if(page == NodesMenu) nodesMenuStatus(d);
  if(page == ThreadsMenu) threadsMenuStatus(d);
  if(page == Threads && selected >= 0 && selected < int(conversationCount)) d["thread"] = conversations[selected] ? meshRadio.idText(conversations[selected]) : String("add"); // the highlighted row
  if(page == ChannelAdd) {
    d["add_step"] = int(addStep);
    d["air_list"] = airList;
    d["air_card"] = airCard;
    d["air_menu"] = airMenu;
  }
  d["channels"] = meshRadio.channelCount;
  if(page == Scope || page == Homing || page == Motion) {
    d["csi_role"] = radar.csi;
    d["radar_targets"] = radar.count;
    d["radar_selected"] = scopeSelected();
    d["radar_sound"] = radarSound;
  }
  if(page == DiceView) {
    const char* sheets[] = {"main", "saved", "characters", "templates", "send", "offer", "block"};
    d["dice_sheet"] = sheets[diceSheet];
    d["dice_selected"] = diceSel;
    d["sheet_block"] = sheetSel;
    d["sheet_note"] = sheetNote;
    d["block_field"] = blockField;
  }
  return jsonText(d);
}
void uiKeyboardKey(int key) { // a key from the M9 keyboard: it may accelerate a list (listStep)
  keyboardKey = true;
  uiKey(key);
  keyboardKey = false;
}
void uiKey(int key) {
  if(powerOffPending()) return;
  bool asleep = wakeOnly;
  lastInput = millis();
  hardware.brightness(config.brightness);
  wakeOnly = false;
  dirty = true;
  keyed = true;
  if(locked) { // a hold (timed by the M9 keyboard controller, not by us) or OK and a second key within a second unlock
    static uint32_t firstOk = 0;
    bool second = firstOk && millis() - firstOk < 1000;
    firstOk = key == Enter && !second ? millis() : 0;
    if(key == KeyHold || (second && key == Enter)) { // back to the page that was open, also when a game waits
      locked = false;
      return;
    }
    int game = second && key == KeyAt ? lockGame() : 0;
    if(!game && !(second && key == KeyMsg)) return;
    locked = editing = false;
    if(game) {
      if(game == 1) chessEnter(const_cast<ChessMatch*>(lockChess()));
      else duelEnter(const_cast<Duel*>(lockDuel()));
      return;
    } // OK, MSG: on to the chats, as MSG does on any page
  }
  if(asleep) return;
  if(key == KeyMic || (key == KeyHold && !hardware.micKey && page != Chat)) {
    locked = true;
    return;
  } // M9 V1.1: no MIC key, the long OK press locks (stock firmware)
  if(key == KeyAt && page == Chat) {
    openChatMenu(); // also with a message picked, as in a chat opened at its first unread one: that menu is on OK
    return;
  }
  if(editing) {
    if(key == KeyBack) {
      editing = false;
      return;
    }
    if(key == Erase) {
      caretErase(edit, editCaret);
      return;
    }
    if(key == KeyLeft || key == KeyRight) {
      caretMove(edit, editCaret, key == KeyRight);
      return;
    }
    if(key == Enter) {
      if(page == ChannelAdd) {
        channelEditSave();
        return;
      }
      if(page == ChessTourNew) {
        tourNameSave();
        return;
      }
      if(page == DiceView) {
        diceEditSave();
        return;
      }
      if(page == PeopleView) {
        tallySaveName();
        return;
      }
      if(page == ThreadsMenu) {
        threadsRenameSave();
        return;
      }
      if(page == PetView) {
        if(creature.rename(edit)) {
          editing = false;
          notice(t("Name saved"), ok);
        } else notice(t("Name: 1-15 UTF-8 bytes"), bad);
        return;
      }
      if(page == ServerHome) {
        serverSaveEdit();
        return;
      }
      if(remoteEditPage()) {
        remoteSaveEdit();
        return;
      }
      if(regionEditPage()) {
        channelRegionSave();
        return;
      }
      if(freqEditing()) {
        freqEditSave();
        return;
      }
      if(page == Radio && selected != RowName) { // a typed region (the region list's "Type a region")
        String r = regions::normalize(edit);
        if(edit.length() && !r.length()) {
          notice(t("Region: letters, digits, '-'"), bad);
          return;
        }
        strlcpy(draft.region, r.c_str(), sizeof draft.region);
        editing = false;
        return;
      }
      if(page == NetList) {
        if(edit.length() < 8) {
          notice(t("Password: 8-63 characters"), bad);
          return;
        }
        if(internet.save(pendingSsid, edit)) {
          editing = false;
          edit = "";
          internet.connectTo(pendingSsid);
          notice(t("Connecting to ") + pendingSsid);
        } else notice(netError(), bad);
        return;
      }
      if(page == Network) {
        JsonDocument d;
        d["key"] = edit;
        String r = applySettings(d.as<JsonObjectConst>());
        if(r.startsWith("OK")) editing = false;
        notice(r);
      } else if(edit.length() && edit.length() <= 24 && wire::validUtf8((const uint8_t*)edit.c_str(), edit.length())) {
        strlcpy(draft.name, edit.c_str(), sizeof draft.name);
        editing = false;
      } else notice(t("Name: 1-24 UTF-8 bytes"), bad);
      return;
    }
    if(key >= 32 && key < 127) {
      String ch = String(char(key));
      if(freqEditing() && !isdigit(key) && key != '.' && key != ',') return; // MHz: digits and the point
      if(edit.length() + ch.length() <= (freqEditing() ? FreqChars : page == Network                                            ? 64u
                                                                   : (page == Radio && selected != RowName) || regionEditPage() ? regions::NameBytes
                                                                   : page == NetList                                            ? 63u
                                                                   : page == ServerHome                                         ? serverEditLimit()
                                                                   : remoteEditPage()                                           ? remoteEditLimit()
                                                                   : page == ChannelAdd                                         ? channelEditLimit()
                                                                   : page == ChessTourNew                                       ? 32u
                                                                   : page == PetView                                            ? 15u
                                                                   : page == DiceView                                           ? diceEditLimit()
                                                                   : page == PeopleView                                         ? people::NameBytes
                                                                                                                                : 24u)) caretInsert(edit, editCaret, ch);
    }
    return;
  }
  if(page == Node && playMenu && playMenuKey(key)) return; // the games of "Play"; other keys (HOME, MSG...) leave the card as usual
  if(page == Node && key != Enter && key != KeyHold) deleteArmed = false;
  if(page == RolePick && rolePickKey(key)) return;
  if(page == AreaPick && areaPickKey(key)) return;
  if(page == UpdateView && updateKey(key)) return;
  if(page == ChangesView && changesKey(key)) return;
  if(key == KeySet && chatTyping()) { // CTRL breaks the line; the keyboard sends Shift+Enter as a plain Enter
    chatKey('\n');
    return;
  }
  if(key == KeyHome || key == KeyMsg || key == KeyMap || key == KeySet) appFolder = -1; // straight there, not back to a folder
  if(key == KeyHome) {
    change(homePage());
    return;
  }
  if(config.role != RoleNormal && (key == KeyMsg || key == KeyMap)) {
    notice(t("Not in this mode: Settings > Device mode"), warn);
    return;
  }
  if(key == KeyMsg) {
    change(Threads);
    return;
  }
  if(key == KeyMap) {
    change(Map);
    return;
  }
  if(key == KeySet) {
    change(Settings);
    return;
  }
  if(key == KeyAdv) { // the GPS key: a press turns the GPS on or off, a hold (KeyGps) announces this node
    gpsToggle();
    return;
  }
  if(key == KeyGps) {
    bool sent = meshRadio.sendHello();
    notice(sent ? t("Node announced") : t("Announcement failed"), sent ? ok : bad);
    return;
  }
  if(pickKey(key)) return; // an open list picker takes the keys until it closes
  if(page == Game && gameKey(key)) return; // the game handles BACK, arrows, OK and letters itself
  if(chessPage() && chessKey(key)) return;
  if(duelPage() && duelKey(key)) return;
  if(page == Folder && key == KeyBack) {
    change(Home, true);
    return;
  }
  if(page == ChatMenu && key == KeyBack && chatMenuBack()) return; // the folder's tile stays selected
  if(page == Map && key == KeyBack && mapPathShown) { // back to the message menu the path was opened from
    mapPathBack();
    return;
  }
  if(page == NodesMenu && key == KeyBack && nodesMenuBack()) return;
  if(page == ThreadsMenu && key == KeyBack) { // back to the chat that was highlighted
    closeThreadsMenu();
    return;
  }
  if(page == PacketView && packetsMenuKey(key)) return; // OK: the packet's details (BACK closes them); MNU: freeze
  if(page == ChannelAdd && airKey(key)) return; // a channel heard on air: OK its details, MNU its menu
  if(page == ChannelInfo && key == KeyBack && closeInvitePick()) return; // BACK first closes the invitation list
  if(page == Network && networkKey(key)) return;
  if(page == PetView && petKey(key)) return;
  if(page == DiceView && diceKey(key)) return;
  if(page == QuickView && quickKey(key)) return;
  if(page == PeopleView && tallyKey(key)) return;
  if(page == ServerHome && (key == 'p' || key == 'P')) {
    change(PetView);
    return;
  } // the pet of a repeater or room
  if(page == ServerHome && serverKey(key)) return;
  if(page == Remote && remoteKey(key)) return;
  if(key == KeyBack && editorPage() && draftChanged() && (!discardArmed || millis() - discardArmed > 5000)) { // unsaved: go to Save, a second BACK discards
    discardArmed = millis();
    selected = settingRows() - 1;
    notice(t("Unsaved: OK saves, BACK discards"), warn);
    return;
  }
  if(key == KeyBack) discardArmed = 0;
  if(key == KeyBack && linkedBack()) return; // a channel opened from its link: back to the chat with the link
  if(key == KeyBack) {
    change(page == ChannelAdd ? (airList ? Nodes : Threads) : page == ChannelInfo ? infoReturn
                                                            : page == ChatMenu    ? Chat
                                                            : page == NodesMenu   ? nodesMenuFrom
                                                            : page == NetList     ? netReturn
                                                            : page == UpdateView  ? updateReturn
                                                            : page == ChangesView ? UpdateView
                                                            : page == Homing      ? homingReturn
                                                            : page == Chat        ? chatReturn
                                                            : page == Node        ? NodeList
                                                            : page == NodeList    ? Nodes
                                                            : sharedPage(page)    ? subReturn
                                                                                  : homePage(),
           true);
    return;
  }
  if(key == KeyAt && page == Map) { // MNU is the page's own menu: on the map, the nodes on it
    openPick(PickNode);
    return;
  }
  if(key == KeyAt && (page == Nodes || page == NodeList || page == Node)) { // the Nodes menu: my contact QR, a node's map, erase all
    openNodesMenu();
    return;
  }
  if(key == KeyAt && page == Threads) { // the Chats menu: mark all read
    openThreadsMenu();
    return;
  }
  if(key == KeyAt) return; // MNU opens a page's own menu (a chat, the map, Nodes, Chats) and does nothing elsewhere
  if(page == ThreadsMenu) {
    threadsMenuKey(key);
    return;
  }
  if(page == NodesMenu) {
    nodesMenuKey(key);
    return;
  }
  if(page == ChannelInfo) {
    channelInfoKey(key);
    return;
  }
  if(page == ChatMenu) {
    chatMenuKey(key);
    return;
  }
  if(page == Threads && threadsKey(key)) return;
  if(page == Chat) {
    chatKey(key);
    return;
  }
  if(page == NetList && key == Erase) {
    netListErase();
    return;
  }
  if(page == Map) {
    mapKey(key);
    return;
  }
  if((page == Nodes || page == NodeList || page == Node) && nodesKey(key)) return;
  if((page == Home || page == Folder) && homeKey(key)) return;
  if(page == Sensors && sensorsKey(key)) return;
  if(page == BatteryView && batteryKey(key)) return;
  if(page == SpectrumView && spectrumKey(key)) return;
  if(page == PacketView && packetsKey(key)) return;
  if(page == WardriveView && wardriveKey(key)) return;
  if((page == Scope || page == Motion || page == Homing) && radarKey(key)) return;
  if(key == KeyUp || key == KeyDown) {
    if(page == Threads) threads();
    if(page == NodeList) sortNodes();
    int total = page == Threads ? conversationCount : page == ChannelAdd ? addRows()
                                                    : page == Nodes      ? nodeRows
                                                    : page == NodeList   ? nodeTotal
                                                    : page == Settings   ? settingsCount
                                                    : editorPage()       ? settingRows()
                                                    : page == Network    ? 4
                                                    : page == NetList    ? 1 + int(netCount())
                                                    : page == Sensors    ? 3
                                                    : page == Library    ? int(libraryRows())
                                                                         : 1;
    selected = listMove(selected, total, key);
    if(page == NodeList && nodeTotal) focusNode = meshRadio.peers[nodeOrder[selected]].id;
    return;
  }
  if(editorPage() && (key == KeyLeft || key == KeyRight)) {
    alter(key == KeyLeft ? -1 : 1);
    return;
  }
  if(key != Enter && key != KeyHold) return;
  if(page == Library) libraryEnter();
  else if(page == ChannelAdd) channelAddEnter();
  else if(page == Settings) settingsEnter();
  else if(editorPage()) editorEnter();
  else if(page == Network) networkEnter();
  else if(page == NetList) netListEnter();
  else if(page == Diagnostics) diagnosticsEnter();
  else if(page == About) {
    aboutCredits = !aboutCredits;
    dirty = true;
  }
}
// Touch: the title bar goes back, footer hints are their keys, a tap on a list item or tile opens it
// (settings rows, the mode choice and challenge contacts: the first tap selects), the chess board
// takes a tap as the cursor and OK; swipes are the arrows and a hold is "hold OK", as on the ball.
void uiTouch(char gesture, int x, int y) {
  keyed = true;
  if(locked || wakeOnly) {
    uiKey(gesture == 'h' ? KeyHold : 0);
    return;
  } // a tap only wakes; a hold unlocks
  if(gesture == 'h') {
    uiKey(KeyHold);
    return;
  }
  if(page == PeopleView && !editing && (gesture == 'l' || gesture == 'r')) {
    uiKey(gesture == 'l' ? KeyRight : KeyLeft);
    return;
  } // cards follow the finger
  if(gesture != 't') {
    uiKey(gesture == 'u' ? KeyUp : gesture == 'd' ? KeyDown
                                 : gesture == 'l' ? KeyLeft
                                                  : KeyRight);
    return;
  }
  if(dirty) return; // the screen has not caught up with the last action: the tap was aimed at the old one
  if(y < 21) {
    uiKey(KeyBack);
    return;
  }
  if(y >= 221) {
    for(unsigned i = 0; i < hintCount; i++)
      if(x >= hintSpots[i].x0 && x < hintSpots[i].x1) {
        realErase = hintSpots[i].key == Erase;
        uiKey(hintSpots[i].key);
        return;
      }
    return;
  }
  if(page == DiceView && !editing && diceTap(x, y)) return;
  if((page == CheckersBoard || page == SeaBoard) && duelTap(x, y)) return;
  if(page == ChessBoard && chessOpen && chessOpen->state == ChessMatch::Playing && chessPromo < 0 && x >= BoardX && x < BoardX + Cell * 8 && y >= BoardY && y < BoardY + Cell * 8) {
    int f = (x - BoardX) / Cell, r = 7 - (y - BoardY) / Cell;
    if(flipped()) {
      f = 7 - f;
      r = 7 - r;
    }
    chessCursor = r * 8 + f;
    uiKey(Enter);
    return;
  }
  for(unsigned i = 0; i < targetCount; i++) {
    auto& v = targets[i];
    if(x < v.x || x >= v.x + v.w || y < v.y || y >= v.y + v.h) continue;
    if(v.index < 0) {
      uiKey(-v.index);
      return;
    }
    if(page == Chat) {
      chatTap(v.index);
      return;
    }
    if(page == Node) {
      if(playMenu) playSel = v.index;
      else action = v.index;
      uiKey(Enter);
      return;
    }
    bool confirm = page == ChatMenu || page == NodesMenu || page == ThreadsMenu || editorPage() || page == ServerHome || page == RolePick || page == AreaPick || page == ChessPick || page == DuelPick;
    if(confirm && selected != v.index) {
      selected = v.index;
      dirty = true;
      lastInput = millis();
      return;
    }
    if(page == NodeList && v.index == nodeBarTarget) { // the search bar: selected, typing goes there
      nodeBar = true;
      dirty = true;
      return;
    }
    selected = v.index;
    if(page == NodeList && nodeTotal) focusNode = meshRadio.peers[nodeOrder[selected]].id;
    uiKey(editorPage() && stepRow(selected) ? KeyRight : Enter); // a setting's value: OK would go to Save
    return;
  }
}
String eventLabel(const String& value) {
  if(value.startsWith("New message from ")) return tr("New message from ") + value.substring(17);
  if(value.startsWith("Delivered to ")) return tr("Delivered to ") + value.substring(13);
  if(value == "Queued: waiting for delivery") return tr("Queued: waiting for delivery");
  if(value == "Queued: broadcast") return tr("Queued: broadcast");
  if(value == "No delivery ACK") return tr("No delivery ACK");
  if(config.lang != LangEn && (value.startsWith("Radio TX error") || value.startsWith("TX failed"))) return tr("Radio TX error");
  return value;
}
// The status bar's battery and plug (battery(), plug()) ten times larger, the battery filled to its charge, and
// "Charging" with the percentage below.
void drawCharging() {
  auto& d = g();
  d.fillScreen(surfacePage);
  uint16_t mv = hardware.batteryMv;
  unsigned pct = batteryPercent(mv);
  const int s = 10, px = 95, top = 55; // the plug 6 wide, a gap of 1, the battery 6: 130 px across, centred
  d.fillRect(px + 1 * s, top, s, 2 * s, ok);
  d.fillRect(px + 4 * s, top, s, 2 * s, ok);
  d.fillRect(px, top + 2 * s, 6 * s, 3 * s, ok);
  d.fillRect(px + 1 * s, top + 5 * s, 4 * s, s, ok);
  d.fillRect(px + 2 * s, top + 6 * s, 2 * s, 4 * s, ok);
  int bx = px + 7 * s, by = top + 2 * s, bw = 6 * s, bh = 8 * s, line = 6;
  d.fillRect(bx + 2 * s, top, 2 * s, 2 * s, ok); // the nub
  for(int i = 0; i < line; i++) d.drawRect(bx + i, by + i, bw - 2 * i, bh - 2 * i, ok);
  int inner = bh - 4 * line, fill = mv ? max(line, int(inner * pct / 100)) : 0;
  if(fill) d.fillRect(bx + 2 * line, by + bh - 2 * line - fill, bw - 4 * line, fill, ok);
  textCenter(160, top + 10 * s + 40, String(t("Charging")) + (mv ? " " + String(pct) + "%" : ""), textPrimary, big);
  nightFrame();
  hardware.flush();
}
void uiTick() {
  if(splashHold) {
    if(millis() - splashAt < splashMs) return;
    splashHold = false;
    bootPickAt = millis(); // the mode choice's 5 s count from when it shows
    dirty = true;
  }
  uint32_t now = millis();
  notifications::Event notification;
  while(notifications::take(notification)) {
    if(notification.kind == notifications::Incoming) {
      if(notifications::sound(notification.message)) hardware.beep();
      if(notifications::enabled(notifications::mode(notification.message, config.notifyWake, 1), notification.mention)) {
        wakeOnly = false;
        hardware.brightness(config.brightness);
        lastInput = now;
      }
      if(notifications::enabled(notifications::mode(notification.message, config.notifyPopup, 2), notification.mention) && page != DiceView && page != PeopleView) notice(t("New message from ") + notification.message.name, accent);
      dirty = true;
    } else if(notification.kind == notifications::Confirmed) { // a rising two-note chime, unlike the new-message beep
      uint64_t to = notification.message.destination;
      if(!channels::isChannel(to) && chatSound::delivered(to)) {
        hardware.ping(2600, 40);
        hardware.ping(3300, 70);
      }
    } else if(config.notifyFailed && (notification.kind == notifications::TxError || notification.kind == notifications::Unconfirmed) && page != DiceView && page != PeopleView) {
      notice(notification.kind == notifications::TxError ? t("Radio TX error") : channels::isChannel(notification.message.destination) ? t("No repeat heard")
                                                                                                                                       : t("No delivery ACK"),
             warn);
    }
  }

  // Low battery (apps/BatteryLog.cpp): lit, a beep and the warning, on any page.
  if(int a = battlog::alert()) {
    wakeOnly = false;
    hardware.brightness(config.brightness);
    lastInput = now;
    hardware.beep();
    notice(a == -1 ? t("Battery empty: turning off in 30 s") : a == 1 ? t("On USB power: staying on")
                                                                      : t("Battery low: ") + String(a) + "%",
           a == 1 ? ok : a == -1 ? bad
                                 : warn);
  }
  if(powerOffPending()) {
    static bool shown = false;
    if(!shown) {
      shown = true;
      wakeOnly = locked = false;
      hardware.brightness(config.brightness);
      draw();
    }
    return;
  } // drawn once: the board turns off
  // Plugged in: a short beep and the charging splash for a second, also on a dark screen (which goes dark again
  // after it).
  if(hardware.usbPower >= 0) {
    if(chargeSeen == 0 && hardware.usbPower == 1 && !splashHold) {
      chargeShown = true;
      chargeAt = now;
      chargeDark = wakeOnly;
      wakeOnly = false; // lit (no light sleep while it shows)
      hardware.brightness(config.brightness);
      hardware.ping(1760, 70); // short; silent with Sound off or in the quiet hours (Hardware::ping)
      drawCharging();
    }
    // Unplugged: a lower beep, so a loose cable or a power bank switching off is noticed; the screen stays as it is.
    if(chargeSeen == 1 && hardware.usbPower == 0 && !splashHold) hardware.ping(880, 70);
    chargeSeen = hardware.usbPower;
  }
  bool keyedSince = int32_t(lastInput - chargeAt) > 0; // a key (or a waking message) ends it early and keeps the light
  if(chargeShown && (now - chargeAt >= chargeMs || keyedSince)) {
    chargeShown = false;
    if(chargeDark && !keyedSince) {
      hardware.brightness(0);
      wakeOnly = true;
    }
    dirty = true;
  }
  if(bootPick && page == RolePick && now - bootPickAt >= bootPickMs) {
    bootPick = false;
    leaveBootPick();
  }
  updateTick(now);
  if(page == Game) gameTick(now);
  // Rolls from the web page or the app tumble on the screen too.
  if(dicer.rolls != diceRolls) {
    diceRolls = dicer.rolls;
    if(page == DiceView) diceRollAt = sheetRollAt = now;
  }
  if(page == DiceView && dicer.events != diceSeen) {
    diceSeen = dicer.events;
    dirty = true;
  }
  if(dicer.notes != diceNotes) {
    diceNotes = dicer.notes;
    notice(dicer.note, dicer.out.failed ? warn : accent);
  } // a sheet sent or received
  chessTick();
  duelTick();
  tourTick();
  // Homing is used while walking without pressing keys: the screen stays on and unlocked.
  if((page == Homing || page == Motion) && !locked) lastInput = now;
  // Motion start beeps once (at most every 5 s).
  if(page == Motion && radar.moving && !wasMoving && now - motionBeepAt > 5000) {
    motionBeepAt = now;
    hardware.ping(1800, 120);
  }
  wasMoving = page == Motion && radar.moving;
  if(config.autoLock && now - lastInput >= config.autoLock * 1000UL && !locked) {
    locked = true;
    dirty = true;
  }
  if(config.dimAfter && now - lastInput >= config.dimAfter * 1000UL && !chargeShown) {
    hardware.brightness(0);
    wakeOnly = true;
  }
  if((wakeOnly || locked) && clipboard.length()) clipboard = ""; // a copied message lasts while the screen is in use
  // Ping: faster and higher as the signal strengthens (-85..-30 dBm, steeper when close); LoRa pings
  // once per new packet. A lost target gets a quiet low tick every 2 s instead of a stale ping.
  if(page == Homing && !locked && radarSound && radar.tracking) {
    float x = constrain((radar.fast + 85) / 55.f, 0.f, 1.f);
    if(!radarFresh()) {
      if(radar.samples && now - pingAt >= 2000) {
        pingAt = now;
        hardware.ping(300, 30);
      }
    } else if(radar.focus.kind == RadarTarget::Lora) {
      if(radar.samples != pingedSamples) {
        pingedSamples = radar.samples;
        hardware.ping(600 + 1000 * x, 60);
      }
    } else if(now - pingAt >= uint32_t(1200 - 1140 * x * x)) {
      pingAt = now;
      hardware.ping(600 + 1000 * x, 40);
    }
  }
  if(meshRadio.event != eventSeen) {
    eventSeen = meshRadio.event;
    bool incoming = eventSeen.startsWith("New message from ");
    if(page == Chat && !incoming) {
      markRead();
      notice(eventLabel(eventSeen), eventSeen.startsWith("Delivered") ? ok : eventSeen.startsWith("No delivery") || eventSeen.startsWith("Radio TX") ? bad
                                                                                                                                                     : accent);
    }
  }
  remotePasswordTick(); // a room login that came back read only asks for the room password
  if(toast.length() && now - toastAt >= 3500) {
    toast = "";
    dirty = true;
  }
  // The HUD clock, signal and battery change on every page.
  bool animate = !locked && ((page == Game && gameAnimating()) || page == Scope || page == Homing || page == Motion || page == PetView || (page == DiceView && now - diceRollAt < DiceSpin + 150)); // the sweep beam moves every frame
 // The network list refreshes itself while open; a scan briefly pauses traffic.
  if(page == NetList && !locked && internet.enabled && (!internet.scannedAt || now - internet.scannedAt > 20000) && now - netScanAt > 20000) {
    netScanAt = now;
    internet.rescan();
  }
  // A dark screen is not drawn: a key lights it and redraws (and light sleep stays short).
  bool update = dirty || meshRadio.dirty || maps.dirty || internet.dirty || animate || now - lastDraw >= 1000 || (page == SpectrumView && spectrum::fresh()) || (page == PacketView && packetlog::total() != packetsShown); // the spectrum: once per sweep, which leaves the radio most of the time; packets: on a new one
  // A key or touch draws on the next pass; the radar sweep runs at up to 30 fps (a frame costs ~32 ms on M9), other animations at 20 fps; radio, map and network updates at most every 150 ms.
  uint32_t gap = keyed && dirty ? 0 : animate ? (uiRadarPage() ? 33 : 50)
                                              : 150;
  // While a map view reads its tiles from the SD (about a second), only a key redraws: every frame copies the canvas
  // to the display in between. The view is drawn once complete, or with the notice after 2 s.
  if(page == Map && !keyed && maps.reading() && maps.waitedMs() < 2000) update = false;
  if(update && !wakeOnly && !chargeShown && now - lastDraw >= gap) {
    draw();
    lastDraw = now;
    dirty = false;
    keyed = false;
    meshRadio.dirty = false;
    maps.dirty = false;
    radar.dirty = false;
    internet.dirty = false;
  }
}
