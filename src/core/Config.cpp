#include "core/Config.h"
#include <esp_system.h>
#include <nvs_flash.h>
#include <bootloader_random.h>
#include "core/Wire.h"
#include "mesh/Regions.h"
#include "core/App.h"
#include "mesh/RadioArea.h"
#include "mesh/RadioPresets.h"
#include "core/TimeZone.h"
#include "ui/Theme.h"
#if !defined(MM_UI_PREVIEW)
#include <esp_flash.h>
#endif
Config config;
namespace {
// The site installer's radio area: tools/site/pages.py writes "MMAREA:<code>" after the language field
// (I18n.cpp installLanguage) in the tail of the partition table sector. -1: none.
int installArea() {
  char b[17] = {};
#if defined(MM_UI_PREVIEW)
  return -1;
#else
  if(esp_flash_read(nullptr, b, 0x8c10, 16) != ESP_OK) return -1;
#endif
  b[16] = 0;
  return strncmp(b, "MMAREA:", 7) ? -1 : radioarea::fromCode(b + 7);
}
// The time zone chosen with it: "MMTZ:<IANA name>" (TimeZone.h codes) in the 32 bytes after the preset. -1: none.
int installZone() {
  char b[33] = {};
#if defined(MM_UI_PREVIEW)
  return -1;
#else
  if(esp_flash_read(nullptr, b, 0x8c40, 32) != ESP_OK) return -1;
#endif
  b[32] = 0;
  return strncmp(b, "MMTZ:", 5) ? -1 : zones::fromCode(b + 5);
}
// The preset chosen with it: "MMP:<name>" (RadioPresets.h, up to 27 bytes) in the next 32 bytes. -1: none.
int installPreset() {
  char b[33] = {};
#if defined(MM_UI_PREVIEW)
  return -1;
#else
  if(esp_flash_read(nullptr, b, 0x8c20, 32) != ESP_OK) return -1;
#endif
  b[32] = 0;
  return strncmp(b, "MMP:", 4) ? -1 : radiopresets::find(b + 4);
}
}
int Config::offsetAt(time_t at) const { return zones::offsetAt(zone, utcOffset, at); }
bool Config::allowed() const { return radioarea::allows(area, frequency, bandwidth); }
bool Config::canTransmit() const { return bootCounter && area != radioarea::Unset && allowed(); }
bool Config::valid() const {
  return isfinite(frequency) && frequency >= FreqMin && frequency <= FreqMax &&
         (bandwidth == 62.5f || bandwidth == 125.0f || bandwidth == 250.0f || bandwidth == 500.0f) &&
         sf >= 7 && sf <= 12 && cr >= 5 && cr <= 8 && power >= 0 && power <= MM_MAX_POWER && hops <= 7 && pathHash >= 1 && pathHash <= 3 && brightness >= 10 && keyLight <= 100 &&
         (autoLock == 0 || (autoLock >= 30 && autoLock <= 600)) && (dimAfter == 0 || (dimAfter >= 10 && dimAfter <= 600)) && utcOffset >= -720 && utcOffset <= 840 && utcOffset % 15 == 0 &&
         quietFrom < 1440 && quietUntil < 1440 && quietFrom % 30 == 0 && quietUntil % 30 == 0 &&
         notifyLed <= 2 && notifyWake <= 2 && notifyPopup <= 2 && strnlen(notifyWords, sizeof notifyWords) < sizeof notifyWords && wire::validUtf8((const uint8_t*)notifyWords, strlen(notifyWords)) &&
         strnlen(name, sizeof(name)) > 0 && strnlen(name, sizeof(name)) < sizeof(name) && strnlen(region, sizeof(region)) < sizeof(region) &&
         wire::validUtf8((const uint8_t*)region, strlen(region)) &&
         wire::validUtf8((const uint8_t*)name, strlen(name));
}
bool Config::quietNow() const {
  time_t at = time(nullptr);
  if(!quiet || quietFrom == quietUntil || at < 1700000000) return false;
  unsigned m = (at + offsetAt(at) * 60) / 60 % 1440;
  return quietFrom < quietUntil ? m >= quietFrom && m < quietUntil : m >= quietFrom || m < quietUntil;
}
void Config::load() {
  // An NVS partition that nvs_flash_init cannot open holds nothing readable: erased, so the node gets a key and
  // settings again. Writes lost under a wrong flash driver mode leave one; NimBLE aborts on it when Bluetooth
  // starts.
  esp_err_t nvs = nvs_flash_init();
  if(nvs != ESP_OK) {
    Serial.printf("NVS unreadable (%s); erased, settings and key start anew\n", esp_err_to_name(nvs));
    nvs_flash_erase();
    nvs_flash_init();
  }
  Preferences p;
  if(!p.begin("meshmesh", false)) {
    bootCounter = 0;
    Serial.println("ERR NVS unavailable; TX disabled");
    return;
  }
  p.getString("name", name, sizeof(name));
  if(!name[0]) strcpy(name, MM_NODE_NAME);
  frequency = p.getFloat("freq", 869.618f);
  bandwidth = p.getFloat("bw", 62.5f);
  sf = p.getUChar("sf", 7);
  cr = p.getUChar("cr", 5);
  power = p.getChar("power", 10);
  hops = p.getUChar("hops", 3);
  pathHash = p.getUChar("path_hash", 2);
  relay = p.getBool("relay", true);
  gps = p.getBool("gps", MM_GPS_DEFAULT);
  sound = p.getBool("sound", true);
  batteryVolts = p.getBool("bat_v", false);
  brightness = p.getUChar("light", MM_BRIGHTNESS_DEFAULT);
  keyLight = p.getUChar("kb_light", keyLight);
  theme = p.getUChar("theme", 0);
  if(theme >= themeCount) theme = 0;
  if(keyLight > 100) keyLight = 50;
  autoLock = p.getUShort("lock", 90);
  dimAfter = p.getUShort("dim", 30);
  lockDetails = p.getBool("lock_txt", true);
  posAdvert = p.getBool("pos_adv", false);
  mergeMessages = p.getBool("msg_merge", false);
  imperial = p.getBool("imperial", false);
  hour12 = p.getBool("hour12", false);
  posPrecision = p.getUChar("pos_prec", 0);
  if(posPrecision > 3) posPrecision = 0;
  notifyLed = p.getUChar("n_led", notifyLed);
  if(notifyLed > 2) notifyLed = 1;
  notifyWake = p.getUChar("n_wake", notifyWake);
  if(notifyWake > 2) notifyWake = 0;
  notifyPopup = p.getUChar("n_popup", notifyPopup);
  if(notifyPopup > 2) notifyPopup = 1;
  notifyFailed = p.getBool("n_failed", false);
  p.getString("n_words", notifyWords, sizeof notifyWords);
  if(!wire::validUtf8((const uint8_t*)notifyWords, strlen(notifyWords))) notifyWords[0] = 0;
  utcOffset = p.getShort("utc_offset", 60);
  quiet = p.getBool("quiet", false);
  quietFrom = p.getUShort("quiet_from", 22 * 60);
  quietUntil = p.getUShort("quiet_to", 9 * 60);
  if(quietFrom >= 1440 || quietFrom % 30) quietFrom = 22 * 60;
  if(quietUntil >= 1440 || quietUntil % 30) quietUntil = 9 * 60;
  // 0.24.0: two bytes of path hash by default; boards still on the old default of one byte move to two, once.
  if(!p.isKey("path_hash2")) {
    if(pathHash == 1) {
      pathHash = 2;
      p.putUChar("path_hash", pathHash);
    }
    p.putBool("path_hash2", true);
  }
  strlcpy(apps, p.getString("apps", "").c_str(), sizeof apps);
  if(!p.isKey("apps2")) {
    if(appsOldDefault(apps)) {
      apps[0] = 0;
      p.putString("apps", "");
    }
    p.putBool("apps2", true);
  } // 0.24.0: the new default order
  if(!p.isKey("apps3")) {
    char was[sizeof apps];
    strlcpy(was, apps, sizeof was);
    appsAddGames(apps, sizeof apps);
    if(strcmp(was, apps)) p.putString("apps", apps);
    p.putBool("apps3", true);
  } // 0.33.0: the games folder
  if(!p.isKey("apps4")) {
    char was[sizeof apps];
    strlcpy(was, apps, sizeof was);
    appsCounterToGames(apps, sizeof apps);
    if(strcmp(was, apps)) p.putString("apps", apps);
    p.putBool("apps4", true);
  } // the quick counter in the games folder, the folder just above Settings
  strlcpy(region, p.getString("region", "").c_str(), sizeof region);
  strlcpy(preset, p.getString("preset", "Netherlands").c_str(), sizeof preset);
  if(!region[0]) memset(regionKey, 0, 16);
  else if(p.getBytesLength("region_key") != 16 || p.getBytes("region_key", regionKey, 16) != 16) regions::keyOf(region, regionKey);
  // Radio area (mesh/RadioArea.h): a board updated from a version without it gets one from its saved channel,
  // once, so it keeps sending; a new install starts without one and only listens until the site installer's tag
  // or the owner chooses. The tag fills only a missing area: it never changes a chosen one or its radio.
  if(p.isKey("area")) area = p.getUChar("area", radioarea::Unset);
  else if(p.isKey("boot")) {
    area = radioarea::guess(frequency, bandwidth, preset);
    p.putUChar("area", area);
    // The flood region its preset brings (Netherlands: nl), as choosing the preset does, when none is set: Elecrow's
    // factory image keeps settings in this namespace too, so a first install over it comes this way.
    int now = radiopresets::match(*this);
    if(!region[0] && now >= 0 && radiopresets::list[now].scope) {
      strlcpy(region, radiopresets::list[now].scope, sizeof region);
      regions::keyOf(region, regionKey);
      p.putString("region", region);
      p.putBytes("region_key", regionKey, 16);
    }
  }
  if(!radioarea::known(area)) area = radioarea::Unset;
  if(area == radioarea::Unset) {
    int tagged = installArea();
    if(tagged > 0) {
      area = tagged;
      radiopresets::applyArea(*this, area);
      int chosen = installPreset(); // one of the area's presets, chosen with it; otherwise its usual one stays
      if(chosen >= 0 && radiopresets::usable(*this, chosen)) radiopresets::switchTo(*this, chosen);
      if(region[0]) { // the preset's scope (Netherlands: "nl")
        regions::keyOf(region, regionKey);
        p.putString("region", region);
        p.putBytes("region_key", regionKey, 16);
      }
      p.putUChar("area", area);
      p.putFloat("freq", frequency);
      p.putFloat("bw", bandwidth);
      p.putUChar("sf", sf);
      p.putUChar("cr", cr);
      p.putUChar("path_hash", pathHash);
      p.putString("preset", preset);
      int z = installZone(); // the browser's zone, else the one the country implies
      zone = z > 0 ? z : zones::ofArea(area);
      p.putUChar("tz", zone);
    }
  }
  // Time zone: NVS "tz"; versions before it kept only the fixed UTC offset. An updated board in Europe moves from the
  // offset of winter or summer time to its zone (zones::migrate), so the clock follows summer time from now on.
  if(p.isKey("tz")) zone = p.getUChar("tz", zones::Fixed);
  else if(p.isKey("boot")) {
    zone = zones::migrate(area, utcOffset);
    p.putUChar("tz", zone);
  }
  if(!zones::known(zone)) zone = zones::Fixed;
  // Language: "lang" since 0.3.7; older versions kept only "russian".
  lang = p.getUChar("lang", LangEn);
  if(!langAvailable(lang)) lang = LangEn; // not in this image: English until an image with it is installed
  // The site installer's choice applies once per installation; afterwards Settings decide.
  String chosen = installLanguage();
  if(chosen.length() && langAvailable(langFromCode(chosen)) && p.getString("inst_lang", "") != chosen) {
    lang = langFromCode(chosen);
    p.putUChar("lang", lang);
    p.putString("inst_lang", chosen);
  }
  role = p.getUChar("role", RoleNormal);
  if(role >= RoleCount) role = RoleNormal;
  if(p.isKey("key")) p.remove("key"); // the MM/1 network key of 0.2: no longer used, its NVS room freed
  blePin = p.getUInt("ble_pin", 0);
  // A new install starts with Bluetooth off: a controller started once stays up until reboot and keeps the CPU at
  // 240 MHz (Power.cpp), so only a user who turns it on pays for it, and the choice then survives restarts.
  // A board updated from a version that had it on in the normal role, never switched, keeps it on (saved once).
  if(!p.isKey("ble_on")) p.putBool("ble_on", p.isKey("boot") && role == RoleNormal);
  bleOn = p.getBool("ble_on", false);
  if(blePin < 100000 || blePin > 999999) {
    uint8_t e[3];
    bootloader_random_enable();
    esp_fill_random(e, 3);
    bootloader_random_disable();
    blePin = 100000 + (uint32_t(e[0]) << 16 | uint32_t(e[1]) << 8 | e[2]) % 900000;
    p.putUInt("ble_pin", blePin);
  }
  bootCounter = p.getUInt("boot", 0) + 1;
  if(!bootCounter || p.putUInt("boot", bootCounter) != sizeof(bootCounter)) {
    bootCounter = 0;
    Serial.println("ERR boot counter; TX disabled");
  }
  if(p.getBytesLength("radio_prev") == sizeof previous) p.getBytes("radio_prev", &previous, sizeof previous);
  doubleBack = p.getBool("dbl_back", false);
  p.end();
  {
    Config c = *this;
    c.setRadio(previous);
    if(!previous.set() || !c.valid() || sameRadio(previous)) previous = RadioProfile();
  }
  if(!valid()) {
    frequency = 869.618f;
    bandwidth = 62.5f;
    sf = 7;
    cr = 5;
    strcpy(preset, "Netherlands");
    power = 10;
    hops = 3;
    pathHash = 2;
    strcpy(name, "Murmur");
    region[0] = 0;
    memset(regionKey, 0, 16);
    // The area's own preset where it has one: the default above is a European channel.
    radiopresets::applyArea(*this, area);
    if(region[0]) regions::keyOf(region, regionKey); // the preset's scope (Netherlands: "nl")
  }
}
bool Config::save() {
  Preferences p;
  if(!p.begin("meshmesh", false)) return false;
  p.putUChar("n_led", notifyLed);
  p.putUChar("n_wake", notifyWake);
  p.putUChar("n_popup", notifyPopup);
  p.putBool("n_failed", notifyFailed);
  p.putString("n_words", notifyWords);
  const RadioProfile kept = trial.set() ? trial : radio(); // a test is not saved
  p.putString("name", name);
  p.putFloat("freq", kept.frequency);
  p.putFloat("bw", kept.bandwidth);
  p.putUChar("sf", kept.sf);
  p.putUChar("cr", kept.cr);
  if(previous.set()) p.putBytes("radio_prev", &previous, sizeof previous);
  else if(p.isKey("radio_prev")) p.remove("radio_prev");
  p.putBool("dbl_back", doubleBack);
  p.putChar("power", power);
  p.putUChar("hops", hops);
  p.putUChar("path_hash", pathHash);
  p.putBool("relay", relay);
  p.putBool("gps", gps);
  p.putBool("sound", sound);
  p.putBool("bat_v", batteryVolts);
  p.putUChar("lang", lang);
  p.putUChar("light", brightness);
#if !defined(MM_COMPACT)
  p.putUChar("kb_light", keyLight); // M9 only: the Heltec has no keyboard (NVS is small)
  p.putUChar("theme", theme);       // M9 only too: a colour screen
#endif
  p.putUShort("lock", autoLock);
  p.putUShort("dim", dimAfter);
  p.putBool("lock_txt", lockDetails);
  p.putBool("pos_adv", posAdvert);
  p.putBool("msg_merge", mergeMessages);
  p.putBool("imperial", imperial);
  p.putBool("hour12", hour12);
  p.putUChar("pos_prec", posPrecision);
  p.putShort("utc_offset", utcOffset);
  p.putBool("quiet", quiet);
  p.putUShort("quiet_from", quietFrom);
  p.putUShort("quiet_to", quietUntil);
  p.putString("apps", apps);
  p.putString("preset", preset); // "": Custom, kept so it does not fall back to the default
  p.putUChar("area", area);
  p.putUChar("tz", zone);
  if(region[0]) {
    p.putString("region", region);
    p.putBytes("region_key", regionKey, 16);
  } else {
    p.remove("region");
    p.remove("region_key");
  }
  bool saved = true;
  p.end();
  return saved;
}
bool Config::saveRole(uint8_t next) {
  if(next >= RoleCount) return false;
  Preferences p;
  if(!p.begin("meshmesh", false)) return false;
  bool saved = p.putUChar("role", next) == 1;
  p.end();
  return saved;
} // config.role keeps the running role
void Config::saveBle(bool on) {
  if(bleOn == on) return;
  bleOn = on;
  Preferences p;
  if(p.begin("meshmesh", false)) {
    p.putBool("ble_on", on);
    p.end();
  }
}
// Every new board would be called MM_NODE_NAME: a new install (its key made at this boot) still on that name takes
// the first 4 hex digits of the key ("M9 7B8A"), the same digits as in its Bluetooth name, so boards differ in
// contact lists. Boards with a key keep their name. Saved at once.
void Config::nameFromKey(const uint8_t* key) {
  if(strcmp(name, MM_NODE_NAME)) return;
  snprintf(name, sizeof name, MM_NODE_NAME " %02X%02X", key[0], key[1]);
  Preferences p;
  if(p.begin("meshmesh", false)) {
    p.putString("name", name);
    p.end();
  }
}
