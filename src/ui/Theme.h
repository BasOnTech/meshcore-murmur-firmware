#pragma once
#include <stdint.h>
// A theme of the colour screen UI (Ui.cpp): colours as 0xRRGGBB and corner radii in pixels. The fields are roles, not
// hues or sizes: each theme file in src/ui/themes/ names its own palette and assigns those colours to the roles. Register a theme in themes[]
// below; applyTheme() (Ui.cpp) converts the chosen one to the RGB565 colours the UI draws with.
// Game art (chess boards, cards, dice, pets, emoji) keeps its own colours.
enum class Light : uint8_t { Full,
                             Red,
                             Green };
struct Theme {
  const char* name;
  const char* code; // the "theme" setting (App.cpp)
  Light light;      // Red, Green: the whole frame, maps and game art too, in shades of that colour (nightFrame, Ui.cpp)
  bool dos = false; // only the 16 DOS colours, maps and game art too (dosRows, Ui.cpp)
  uint32_t surfacePage, surfaceBar, surfaceCard, surfaceFocus;    // surfaces: page, status and key bars, panels, focused panel
  uint32_t surfaceSelect;                                         // the selected row of a list or menu: must stand out from the page in sunlight
  uint32_t surfaceSubbar;                                     // a page's own bars around scrolling content: a chat's subtitle and composer
  uint32_t surfaceWell;                                           // inset on a surface: icon squares, input fields
  uint32_t border, gridLine;                                      // outlines and dividers; chart grid
  uint32_t textPrimary, textMuted, textSubtle;                    // text: main, secondary info, hints and disabled
  uint32_t iconPrimary, iconMuted, iconSubtle;                    // icons and arrow glyphs, same levels
  uint32_t graphicPrimary, graphicMuted, graphicSubtle;           // drawn shapes: outlines, knobs, dividers, chart strokes, same levels
  uint32_t onFill;                                                // text and glyphs on a coloured fill: badges, buttons, knobs, checkmarks
  uint32_t onSelect, onSelectMuted;                               // text, icons and shapes on the selected row (surfaceSelect): main, secondary
  uint32_t badgeOnSelect;                                         // a count badge on the selected row, with textPrimary in it
  uint32_t accent, accentDeep;                                    // focus and the brand colour; the tint behind accent icons and text
  uint32_t secondary, secondaryDeep;                              // the second category: private channels, repeaters, nodes, LoRa, tournaments
  uint32_t tertiary;                                              // a third: the pet, BLE devices
  uint32_t favourite;                                             // a favourite contact's star
  uint32_t mapRoute;                                              // a message's path over the map tiles: line and numbered stops
  uint32_t info, infoDeep, ok, okDeep, warn, warnDeep, alert, bad, badDeep; // state, from neutral to worst (alert: between warn and bad)
  uint32_t onBad;                                                 // text on a `bad` fill that is not a button: count badges, a die showing 1
  uint32_t avatarHues[8], authorHues[8];                          // by a contact's key: the avatar's disc (textPrimary on it), the name in a chat
  // Corner radii; fillRoundRect caps a radius at half the shorter side, so a large one gives round ends.
  uint8_t radiusDialog;                                           // dialogs and popups over a screen
  uint8_t radiusCard;                                             // cards and info panels
  uint8_t radiusRow, radiusRowCompact;                            // list rows and buttons (28 px and up); short rows (20-24 px)
  uint8_t radiusField, radiusWell;                                // text input fields; icon squares
  uint8_t radiusToast, radiusOverlay, radiusKey;                  // the toast; labels and boxes over the map; key caps of the hints
  uint8_t radiusPill, radiusSwitch, radiusBar, radiusStripe;      // badges and counters; on/off switches (round ends: half their height or
                                                                  // more); progress bars; scrollbar and accent stripe
};
#include "ui/themes/Midnight.h"
#include "ui/themes/Daylight.h"
#include "ui/themes/Sunlight.h"
#include "ui/themes/HighContrast.h"
#include "ui/themes/NightRed.h"
#include "ui/themes/NightGreen.h"
#include "ui/themes/Dos.h"
// The themes to choose from; the first is the default. The index is stored in NVS (Config::theme): only append.
constexpr const Theme* themes[] = {&themeMidnight, &themeDaylight, &themeSunlight, &themeHighContrast, &themeNightRed, &themeNightGreen, &themeDos};
constexpr unsigned themeCount = sizeof(themes) / sizeof(themes[0]);
inline const Theme& themeAt(unsigned i) { return *themes[i < themeCount ? i : 0]; } // an index of a newer firmware: the default
