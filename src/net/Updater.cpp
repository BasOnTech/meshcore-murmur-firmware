#include "net/Updater.h"
#include "core/JsonText.h"
#if !defined(MM_COMPACT)
#include "core/App.h"
#include "core/Version.h"
#include "hw/Board.h"
#include "hw/Hardware.h"
#include "net/Internet.h"
#include "net/ReleaseNotes.h"
#include "ChangesText.h" // made at build time by tools/build/pio_changes.py
#include <ArduinoJson.h>
#include <SHA256.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <time.h>
// Where the releases are: release.json and firmware/<board>/firmware.bin (tools/site/pages.py). A build flag can point
// a test image at another server; there is no setting for it, so nobody with access to the board can either.
#ifndef MM_UPDATE_SITE
#define MM_UPDATE_SITE "https://murmur.basontech.com/"
#endif
// Arduino confirms a new image before setup() unless told to wait; confirm() does it once the firmware runs.
extern "C" bool verifyRollbackLater() { return true; }
namespace updater {
namespace {
constexpr uint32_t Day = 24 * 3600000UL, Retry = 3600000, TrialMs = 30000, LoadMs = 15 * 60000;
constexpr unsigned MinBattery = 30;
State now = Idle;
unsigned revision = 0;
uint32_t checked = 0, nextCheck = 0, onlineAt = 0;
String failure;
struct Release {
  char version[16];
  unsigned build;
  uint32_t bytes;
  uint8_t sha[32];
} latest = {};
// Written by the worker, read by the loop.
volatile uint32_t got = 0;
volatile bool stop = false;

const esp_partition_t* slot() {
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  return p && p != esp_ota_get_running_partition() ? p : nullptr;
}
// LittleFS moved into the free slot on a flash that lost writes (core/Storage.h): no room for an update there.
bool slotTaken(const esp_partition_t* p) {
  const esp_partition_t* fs = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "littlefs");
  return fs && fs->address >= p->address && fs->address < p->address + p->size;
}
bool clockSet() { return time(nullptr) >= 1735689600; } // certificates need the date

struct ListReceiver final : Internet::Receiver {
  char text[4096];
  size_t size = 0;
  bool take(const uint8_t* bytes, size_t n) override {
    if(size + n >= sizeof text) return false;
    memcpy(text + size, bytes, n);
    size += n;
    return true;
  }
  bool finish(bool whole, char*, size_t) override {
    text[size] = 0;
    return whole;
  }
};
ListReceiver* list = nullptr; // while a check runs

// What changed (net/ReleaseNotes.h). Of a list longer than the buffer the start is kept: the newest versions.
struct ChangesReceiver final : Internet::Receiver {
  char* text = static_cast<char*>(heap_caps_malloc(notes::Max + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  size_t size = 0;
  ~ChangesReceiver() { heap_caps_free(text); }
  bool take(const uint8_t* bytes, size_t n) override {
    if(!text) return false;
    n = min(n, notes::Max - size);
    memcpy(text + size, bytes, n);
    size += n;
    return true;
  }
  bool finish(bool whole, char*, size_t) override {
    if(!text) return false;
    size = whole ? notes::keepNewer(text, size, MESHMM_VERSION) : 0;
    return size;
  }
};
ChangesReceiver* loadingChanges = nullptr; // the second half of a check that found a release
ChangesReceiver* changeText = nullptr;     // the list shown

struct ImageReceiver final : Internet::Receiver {
  esp_ota_handle_t handle = 0;
  bool open = false;
  esp_err_t failed = ESP_OK;
  SHA256 hash;
  bool take(const uint8_t* bytes, size_t n) override {
    if(stop || got + n > latest.bytes) return false;
    if(!open) {
      const esp_partition_t* p = slot();
      failed = p ? esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &handle) : ESP_ERR_NOT_FOUND; // erases as it goes: the radio keeps its turns
      if(failed) return false;
      open = true;
    }
    hash.update(bytes, n);
    failed = esp_ota_write(handle, bytes, n);
    if(failed) return false;
    got = got + n;
    return true;
  }
  bool finish(bool whole, char* error, size_t size) override {
    bool good = false;
    if(stop) strlcpy(error, "Cancelled", size);
    else if(failed) snprintf(error, size, "Flash: %s", esp_err_to_name(failed));
    else if(whole) {
      uint8_t sum[32];
      hash.finalize(sum, sizeof sum);
      good = open && got == latest.bytes && !memcmp(sum, latest.sha, sizeof sum);
      if(!good) strlcpy(error, "The download does not match the release", size);
    }
    if(good) {
      open = false; // esp_ota_end() frees the handle, also when it refuses the image
      esp_err_t e = esp_ota_end(handle);
      if(!e) e = esp_ota_set_boot_partition(slot());
      if(e) snprintf(error, size, "Image: %s", esp_err_to_name(e));
      good = !e;
    }
    if(open) esp_ota_abort(handle);
    open = false;
    return good;
  }
};
ImageReceiver* image = nullptr; // while an update loads

bool readList(const char* text) {
  JsonDocument d;
  if(deserializeJson(d, text)) return false;
  JsonObjectConst b = d["boards"][MM_BOARD_ID];
  const char* v = b["version"] | "";
  const char* sha = b["sha256"] | "";
  Release r = {};
  r.build = b["build"] | 0u;
  r.bytes = b["bytes"] | 0u;
  if(!*v || strlen(v) >= sizeof r.version || strlen(sha) != 64 || !r.build) return false;
  strlcpy(r.version, v, sizeof r.version);
  for(int i = 0; i < 32; i++) {
    unsigned x;
    if(sscanf(sha + i * 2, "%2x", &x) != 1) return false;
    r.sha[i] = x;
  }
  // Only a higher version is offered: a later build of the same version is not (docs/update.md).
  bool offer = notes::newer(r.version, MESHMM_VERSION);
  if(offer && !r.bytes) return false; // a release list from before updates over Wi-Fi
  if(!offer || strcmp(r.version, latest.version)) { // the changes of another release
    delete changeText;
    changeText = nullptr;
  }
  latest = offer ? r : Release{};
  return true;
}
void fail(const String& why) {
  failure = why;
  now = Idle;
  revision++;
}
}
State state() { return now; }
bool available() { return latest.build; }
String version() { return latest.version; }
unsigned build() { return latest.build; }
uint32_t checkedAt() { return checked; }
unsigned percent() { return latest.bytes ? uint64_t(got) * 100 / latest.bytes : 0; }
String error() { return failure; }
const char* changeList() { return !available() ? builtInChanges : changeText ? changeText->text
                                                                             : ""; }
bool wentBack() {
  static const bool back = esp_ota_get_last_invalid_partition() != nullptr; // known from the start
  return back;
}
unsigned changes() { return revision; }
Check wifi() {
  if(config.role != RoleNormal) return {false, tr("Only in normal mode")};
  if(internet.online() && !clockSet()) return {false, tr("Waiting for the time")};
  return {internet.online() && !internet.periodicActive(), internet.online() ? internet.ssid : internet.stateText()};
}
Check space() {
  const esp_partition_t* p = slot();
  if(!p || slotTaken(p)) return {false, tr("No free slot")};
  String room = String(p->size / 1048576.f, 1) + " MB";
  if(!latest.bytes) return {true, room + tr(" free")};
  return {latest.bytes <= p->size, String(latest.bytes / 1048576.f, 1) + tr(" of ") + room};
}
Check power() {
  if(hardware.usbPower == 1) return {true, tr("USB power")};
  unsigned pc = hardware.batteryMv ? batteryPercent(hardware.batteryMv) : 0;
  return {pc >= MinBattery, hardware.batteryMv ? String(pc) + "%" + (pc < MinBattery ? tr(" · needs ") + String(MinBattery) + "%" : String()) : String("--")};
}
bool ready() { return available() && now == Idle && wifi().ok && space().ok && power().ok; }
bool check() {
  if(now != Idle || !wifi().ok || !internet.idle()) return false;
  if(!list) list = new ListReceiver();
  list->size = 0;
  if(!internet.fetch(MM_UPDATE_SITE "release.json", *list, 20000)) return false;
  now = Checking;
  revision++;
  return true;
}
bool start() {
  if(!ready() || !internet.idle()) return false;
  confirm(); // ESP-IDF refuses an update from a firmware still on trial
  got = 0;
  stop = false;
  delete image;
  image = new ImageReceiver();
  if(!internet.fetch(MM_UPDATE_SITE "firmware/" MM_BOARD_ID "/firmware.bin", *image, LoadMs)) return false;
  failure = "";
  now = Loading;
  revision++;
  return true;
}
void cancel() {
  if(now == Loading) stop = true;
}
void confirm() {
  static bool done = false;
  if(done) return;
  done = true;
  esp_ota_img_states_t s;
  if(esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
    Serial.printf("UPDATE confirmed: %s\n", esp_err_to_name(e));
  }
}
void tick() {
  uint32_t t = millis();
  if(t > TrialMs) confirm();
  bool good;
  String why;
  if((now == Checking || now == Loading) && internet.fetched(good, why)) {
    if(loadingChanges) { // without them the update is offered all the same
      if(good) {
        delete changeText;
        changeText = loadingChanges;
      } else {
        Serial.printf("UPDATE changes: %s\n", why.length() ? why.c_str() : "not understood");
        delete loadingChanges;
      }
      loadingChanges = nullptr;
      fail(String());
    } else if(now == Checking) {
      if(good && !readList(list->text)) {
        good = false;
        why = "Release list not understood";
      }
      delete list;
      list = nullptr;
      nextCheck = t + (good ? Day : Retry);
      if(good) checked = t ? t : 1;
      if(good && available()) {
        loadingChanges = new ChangesReceiver();
        if(internet.fetch(MM_UPDATE_SITE "firmware/changes.txt", *loadingChanges, 20000)) {
          failure = "";
          revision++;
          return; // still Checking
        }
        delete loadingChanges;
        loadingChanges = nullptr;
      }
      fail(good ? String() : why);
    } else {
      delete image;
      image = nullptr;
      if(good) {
        now = Restarting;
        revision++;
        executeCommand("restart");
      } else fail(why);
    }
  }
  if(now == Loading) {
    static unsigned shown = 0;
    if(percent() != shown) {
      shown = percent();
      revision++;
    }
  }
  if(!internet.online() || internet.periodicActive()) onlineAt = 0;
  else if(!onlineAt) onlineAt = t ? t : 1;
  // Ten seconds after the connection (the clock comes first), then daily.
  if(now == Idle && onlineAt && t - onlineAt > 10000 && (!nextCheck || int32_t(t - nextCheck) >= 0) && !check()) nextCheck = t + 10000;
}
String command(const String& line) {
  if(line == "update check") return check() ? "OK checking" : "ERR update: Wi-Fi client offline or busy";
  if(line == "update start") return start() ? "OK update started" : available() ? "ERR update: not ready"
                                                                                : "ERR update: nothing newer";
  if(line == "update cancel") {
    cancel();
    return "OK update cancelled";
  }
  if(line != "update") return "ERR update: check|start|cancel";
  static const char* const names[] = {"idle", "checking", "loading", "restarting"};
  JsonDocument d;
  d["state"] = names[now];
  d["version"] = MESHMM_VERSION;
  d["build"] = firmwareBuild();
  d["available"] = available();
  if(available()) {
    d["new_version"] = latest.version;
    d["new_build"] = latest.build;
    d["bytes"] = latest.bytes;
  }
  d["changes_bytes"] = strlen(changeList()); // "What's new" on the screen; 0: not downloaded
  if(now == Loading) d["percent"] = percent();
  d["checked_s"] = checked ? int32_t((millis() - checked) / 1000) : -1;
  d["error"] = failure;
  d["went_back"] = wentBack();
  d["slot"] = esp_ota_get_running_partition()->label;
  auto add = [&](const char* name, const Check& c) {
    d["ready"][name]["ok"] = c.ok;
    d["ready"][name]["detail"] = c.detail;
  };
  add("wifi", wifi());
  add("space", space());
  add("power", power());
  return jsonText(d);
}
}
#endif
