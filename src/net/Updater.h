#pragma once
#include <Arduino.h>
// Firmware updates over Wi-Fi (M9, docs/update.md): once a day while the Wi-Fi client is online the board reads the
// site's release.json; a newer release is offered on Home and installed only when the user starts it. The image goes
// to the app slot that is not running, is checked against the SHA-256 of release.json and by ESP-IDF, and starts on
// trial: a start that never reaches confirm() makes the bootloader go back to the firmware before it.
namespace updater {
enum State { Idle,
             Checking,
             Loading,
             Restarting };
struct Check { // one condition for starting an update
  bool ok;
  String detail;
};
State state();
bool available();  // a release newer than this firmware is known
String version();  // of that release
unsigned build();
// What changed (net/ReleaseNotes.h), read again after changes(): since this firmware while a newer one is known (empty:
// not downloaded), else in this firmware and those before it, which needs no Wi-Fi.
const char* changeList();
uint32_t checkedAt(); // millis() of the last successful check, 0: none since the start
unsigned percent();   // of the download
String error();       // why the last check or update failed, empty: it did not
bool wentBack();      // the firmware in the other slot was installed but did not start
unsigned changes();   // counts up whenever something shown changes
Check wifi();
Check space();
Check power();
bool ready();
bool check();
bool start();
void cancel();
void confirm(); // this firmware works: no going back
void tick();
String command(const String& line); // USB `update`
}
