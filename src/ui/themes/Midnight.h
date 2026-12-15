#pragma once
// Midnight, the default: neutral dark surfaces, colour reserved for focus and state.
namespace midnight {
constexpr uint32_t night = 0x080c11, light = 0xe4e9ee, grey = 0x8d99a6, greyMid = 0x77838f, greyDark = 0x56626e;
constexpr uint32_t teal = 0x1fc2ae, tealDeep = 0x14524b, blue = 0x4f9df7, green = 0x4cc26b, greenDeep = 0x1d3b26;
constexpr uint32_t amber = 0xe9b13b, amberDeep = 0x3b3016, orange = 0xf08a4b, red = 0xe5564d, redDeep = 0x521a1a;
constexpr uint32_t violet = 0xa78bfa, violetDeep = 0x2e2450, pink = 0xf472b6, hotPink = 0xff3d9a;
constexpr uint32_t lime = 0x1fc2ae, moss = 0x3d4f2a, bark = 0x52423a; // lime: the selected row's colour
} // namespace midnight
constexpr Theme themeMidnight{
  .name = "Midnight",
  .code = "midnight",
  .light = Light::Full,
  .surfacePage = midnight::night,
  .surfaceBar = 0x000000,
  .surfaceCard = 0x131a22,
  .surfaceFocus = 0x1c2835,
  .surfaceSelect = midnight::lime, // 8.7:1 on the page: the selected row shows in sunlight
  .surfaceSubbar = 0x0e141b,
  .surfaceWell = midnight::night,
  .border = 0x2a3542,
  .gridLine = 0x223040,
  .textPrimary = midnight::light,
  .textMuted = midnight::grey,
  .textSubtle = midnight::greyMid, // 5.1:1 on the page, 4.5:1 on a card: small hint text stays legible
  .iconPrimary = midnight::light,
  .iconMuted = midnight::grey,
  .iconSubtle = midnight::greyDark,
  .graphicPrimary = midnight::light,
  .graphicMuted = midnight::grey,
  .graphicSubtle = midnight::greyDark,
  .onFill = midnight::night,
  .onSelect = midnight::night,      // 8.7:1 on lime
  .onSelectMuted = midnight::moss,  // 4.0:1 on lime
  .badgeOnSelect = midnight::bark, // 4.3:1 on lime; light text on it 7.7:1
  .accent = midnight::teal,
  .accentDeep = midnight::tealDeep,
  .secondary = midnight::violet,
  .secondaryDeep = midnight::violetDeep,
  .tertiary = midnight::pink,
  .favourite = midnight::amber,
  .mapRoute = midnight::hotPink, // no tile colour (greens, greys, water blue) comes near it
  .info = midnight::blue,
  .infoDeep = 0x1d3557,
  .ok = midnight::green,
  .okDeep = midnight::greenDeep,
  .warn = midnight::amber,
  .warnDeep = midnight::amberDeep,
  .alert = midnight::orange,
  .bad = midnight::red,
  .badDeep = midnight::redDeep,
  .onBad = midnight::light,
  .avatarHues = {0x2f7d6f, 0x3f6fb5, 0x8a5cc2, 0xb5693f, 0x4f8a3a, 0xa8466a, 0x3a8aa0, 0x8f7a2e},
  .authorHues = {0x6f7d6f, 0x7f6ff5, 0xca5cc2, 0xf5697f, 0x4fca7a, 0xe8466a, 0x7acae0, 0xcf7a6e}, // the avatar hues, lightened
  .radiusDialog = 10,
  .radiusCard = 8,
  .radiusRow = 3,
  .radiusRowCompact = 6,
  .radiusField = 7,
  .radiusWell = 6,
  .radiusToast = 6,
  .radiusOverlay = 4,
  .radiusKey = 3,
  .radiusPill = 2,
  .radiusSwitch = 8,
  .radiusBar = 3,
  .radiusStripe = 1,
};
