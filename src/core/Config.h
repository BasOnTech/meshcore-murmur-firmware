#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "hw/Board.h"
#include "i18n/I18n.h"

// Device role, chosen at boot: the usual chat device, a MeshCore repeater or room server. A change takes a restart.
enum DeviceRole : uint8_t { RoleNormal = 0,
                            RoleRepeater = 1,
                            RoleRoom = 2,
                            RoleCount };
// The radio parameters shared by a network (a profile of the networks catalogue): frequency, bandwidth, SF, CR.
struct RadioProfile {
  float frequency = 0, bandwidth = 0;
  uint8_t sf = 0, cr = 0;
  bool set() const { return frequency > 0; }
};
// The frequencies the boards' transceivers tune (SX1262, LR1110 sub-GHz: 150-960 MHz). Which of them are legal,
// and which the antenna is made for, depends on the region: the presets (RadioPresets.h) give the usual ones.
constexpr float FreqMin = 150.0f, FreqMax = 960.0f;
struct Config {
  char name[25] = MM_NODE_NAME;
  float frequency = 869.618f, bandwidth = 62.5f; // the Netherlands preset (RadioPresets.h)
  uint8_t sf = 7, cr = 5, hops = 3, brightness = MM_BRIGHTNESS_DEFAULT;
  uint8_t theme = 0; // M9: the colours of the screen, an index of themes[] (ui/Theme.h)
  uint8_t keyLight = 50; // M9: the keyboard light while the screen is lit, 0 (off)..100 %
  uint8_t pathHash = 2; // bytes per hop in the path of our flood packets, 1..3 (MeshCore path hash mode + 1)
  int8_t power = 10;
  bool relay = true, gps = true, sound = true, batteryVolts = false;
  uint8_t lang = LangEn; // interface language, I18n.h
  uint16_t autoLock = 90, dimAfter = 30;
  int16_t utcOffset = 60; // the Fixed zone's offset, minutes east of UTC
  uint8_t zone = 0; // the time zone (core/TimeZone.h, zones::Id); 0 - Fixed: utcOffset all year
  // Quiet hours: no sound from quietFrom to quietUntil (minutes after local midnight, 30 minute steps; may pass
  // midnight), even with sound on. Without a set clock the hours are unknown and sound stays as set.
  bool quiet = false;
  uint16_t quietFrom = 22 * 60, quietUntil = 9 * 60;
  uint32_t bootCounter = 0;
  // Where the board is used (mesh/RadioArea.h, radioarea::Area): which frequencies it may transmit on. 0 - not
  // chosen yet: the board only listens.
  uint8_t area = 0;
  uint8_t role = RoleNormal;
  uint32_t blePin = 0; // pairing PIN, made once: a restart (e.g. a USB-UART reset) keeps it
  bool bleOn = false;  // Bluetooth on after boot: the last choice; off on a new install
  bool lockDetails = true; // the locked screen names chess opponents, moves and message senders
  bool imperial = false; // distances in feet and miles instead of metres and kilometres (ui/Units.h)
  bool hour12 = false; // times as 9:05 PM instead of 21:05 (ui/TimeText.h)
  bool mergeMessages = false; // M9 chat: messages in a row from one sender share one header (UiChat.inc)
  // Privacy of our position (mesh/Position.h, docs/privacy.md): announcing adverts carry it only with posAdvert
  // ("Share position" always does); every position sent goes at posPrecision (position::Precision: exact,
  // 100 m, 1 km, 5 km grid cells).
  bool posAdvert = false;
  uint8_t posPrecision = 0;
  uint8_t notifyLed = 1, notifyPopup = 1;
#if defined(MM_COMPACT)
  uint8_t notifyWake = 1;
#else
  uint8_t notifyWake = 0; // preserve the keyboard boards' existing screen-off behaviour
#endif
  bool notifyFailed = false;
  char notifyWords[97] = "";
  char apps[256] = ""; // screen menu: order of the apps, "-" hides one (App.h); empty = the default
  // Default region of our flood packets (Regions.h): empty - none; the key is that of "#name" unless an app set
  // another (a private region of the MeshCore app).
  char region[31] = "";
  uint8_t regionKey[16] = {};
  // The regional preset chosen last (RadioPresets.h), by name: tells apart the presets that share the radio.
  char preset[32] = "Netherlands";
  // The profile before the last change of the shared radio parameters ("radio previous" returns to it), and
  // during a test ("radio try") the saved one: the test lives in memory only, a restart brings the saved one back.
  RadioProfile previous, trial;
  bool doubleBack = false; // one-button boards: a double click steps back (single clicks then wait for a second one)
  RadioProfile radio() const {
    RadioProfile r;
    r.frequency = frequency;
    r.bandwidth = bandwidth;
    r.sf = sf;
    r.cr = cr;
    return r;
  }
  void setRadio(const RadioProfile& r) {
    frequency = r.frequency;
    bandwidth = r.bandwidth;
    sf = r.sf;
    cr = r.cr;
  }
  bool sameRadio(const RadioProfile& r) const { return fabsf(frequency - r.frequency) < .0005f && bandwidth == r.bandwidth && sf == r.sf && cr == r.cr; }
  void load();
  bool save();
  bool valid() const;
  bool allowed() const;     // the channel lies in the area's bands (any channel while no area is chosen)
  bool canTransmit() const; // an area chosen, the channel in it and the boot counter saved
  bool quietNow() const; // within the quiet hours now
  int offsetAt(time_t at) const; // minutes east of UTC at a moment: the zone with its summer time, or utcOffset
  bool saveRole(uint8_t next); // stored for the next boot; role stays the running one
  void saveBle(bool on);
  void nameFromKey(const uint8_t* key); // a new install: the default name gets the new key's first 4 hex digits
};
extern Config config;
