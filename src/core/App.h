#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "core/Config.h"
String statusJson();
const char* firmwareRevision(); // the Git revision of this image, "-dirty" when built with local changes
unsigned firmwareBuild(); // the build number (commit count) of this image
String messagesJson(uint64_t chat = 0); // chat 0: the newest and the newest of every conversation (HistoryReply)
String nodesJson();
// Joined channels and those heard on air; private keys (in "link") only when secrets is true.
String channelsJson(bool secrets);
String channelCommand(JsonObjectConst request); // "channel do {JSON}" and POST /api/channels
String configJson();
String applySettings(JsonObjectConst values);
// Apps of the screen menu (Apps.cpp): uiApps lists the IDs of this interface (Ui.cpp, UiHeltec.cpp) in the
// default order; config.apps holds the chosen order and folders ("apps" setting): "-" before an ID hides it,
// "{NAME id id}" is a folder ("_" for a space in the name, "games" the games folder), "-{NAME ...}" hides it.
constexpr unsigned AppsMax = 24, FoldersMax = 6, FolderNameMax = 24; // FolderNameMax: bytes with the final 0
constexpr unsigned AppEntriesMax = AppsMax + FoldersMax;
constexpr uint8_t AppFolder = 0x80; // an entry of the menu: an index into uiApps, or AppFolder|folder
struct AppMenu { // plain data: AppMenu() is all zero
  uint8_t top[AppEntriesMax];
  uint8_t topCount;
  struct Folder {
    char name[FolderNameMax];
    bool hidden;
    uint8_t apps[AppsMax];
    uint8_t count;
  } folder[FoldersMax];
  uint8_t folders;
  bool hidden[AppsMax];
};
extern const char* const uiApps[];
extern const uint8_t uiAppCount;
bool appsParse(const char* text, AppMenu& menu, bool strict); // strict: unknown or repeated IDs, bad folders fail
String appsText(const char* text); // every ID once, in the chosen order and folders
const AppMenu& appsMenu();         // config.apps parsed
// The shown entries (AppEntriesMax) at the top (folder -1) or in a folder: apps, and the folders with a shown app.
unsigned appsShown(uint8_t* out, int folder = -1);
int appsFolderOf(uint8_t app);     // the folder holding an app, or -1
String appsFolderName(uint8_t folder); // as shown: spaces, the games folder in the interface language
bool appsOldDefault(const char* text); // the saved order is only a default before 0.24.0 (Config::load resets it once)
void appsAddGames(char* text, size_t cap); // 0.33.0: the games of an order saved before go to the games folder (once)
void appsCounterToGames(char* text, size_t cap); // the quick counter into the games folder, the folder above Settings (once)
String executeCommand(const String& line);
// Role changes restart the device; the restart waits for the reply to leave over USB, Wi-Fi or BLE.
const char* roleName(uint8_t role);
String setRole(uint8_t role);
void restartTick();
void uiSplash(); // the boot screen (320x240 interface; the Heltec starts without one)
void uiBegin();
void uiTick();
void uiKey(int key);
void uiKeyboardKey(int key); // a key from the device's own keyboard or button (lists accelerate on the M9)
bool uiScreenOff();
String uiPerf(); // "uiperf" over USB: frame times per page since the last report (320x240 interface)
void uiFarewell(); // power off (Power.cpp): "the device is off" and how to turn it on, the last frame before the screen goes dark
// Touch ("uitouch" over USB on the 320x240 M9): 't' tap and 'h' hold at x,y; 'u','d','l','r' swipes.
void uiTouch(char gesture, int x, int y);
String uiStatus();
void portalBegin();
void portalTick();
void portalToggle();
bool portalActive();
String portalPassword();
String connectionCredentials();
void bleToggle();
void bleDropForeignBonds(); // before NimBLEDevice::init: pairings stored by another NimBLE version
bool bleActive();
bool bleRestartSaves(); // Bluetooth off, its controller still up: a restart saves battery
bool bleConnected(); // a phone or computer is connected over BLE
// The advertised name, "MeshCore-<node name>" as on stock firmware: MeshCore apps find the board by it.
String bleName();
void bleRename(); // a new node name: advertised at once
// Radar holders: the web page (Portal.cpp) and the screen pages (Ui.cpp / UiHeltec.cpp).
bool webRadarActive();
bool uiRadarPage();
bool uiSpectrumShown(); // the spectrum page on a lit, unlocked screen (Spectrum.cpp sweeps only then)
String webRadarCommand(const String& line); // "radar web" and "radar do {JSON}"

uint32_t blePin();
