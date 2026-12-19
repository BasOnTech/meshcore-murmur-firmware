#include "mesh/Blocklist.h"
#include "core/BlobStore.h"
#include <ArduinoJson.h>
#include <string.h>
namespace blocklist {
namespace {
[[maybe_unused]] constexpr uint32_t Magic = 0x4D4D424C; // "MMBL"; the host program keeps no file
struct Store {
  uint8_t n = 0;
  Entry e[Max];
};
Store st;
uint32_t drops = 0;
bool zeroKey(const uint8_t* k) {
  for(int i = 0; i < 32; i++)
    if(k[i]) return false;
  return true;
}
bool save() {
#if defined(MM_UI_PREVIEW)
  return true;
#else
  return blob::save("/meshmesh/blocked", Magic, st);
#endif
}
String hex(const uint8_t* k) {
  char b[65];
  for(int i = 0; i < 32; i++) snprintf(b + 2 * i, 3, "%02X", k[i]);
  return b;
}
bool unhex(const char* s, uint8_t* out) {
  if(!s || strlen(s) != 64) return false;
  for(int i = 0; i < 32; i++) {
    unsigned v;
    if(sscanf(s + 2 * i, "%2x", &v) != 1) return false;
    out[i] = v;
  }
  return true;
}
}
void begin() {
#if !defined(MM_UI_PREVIEW)
  if(!blob::load("/meshmesh/blocked", Magic, st) || st.n > Max) st = Store{};
#endif
}
bool keyBlocked(const uint8_t* key, size_t len) {
  if(!key || !len) return false;
  for(unsigned i = 0; i < st.n; i++)
    if(!zeroKey(st.e[i].key) && !memcmp(st.e[i].key, key, min<size_t>(len, 32))) return true;
  return false;
}
bool nameBlocked(const char* name) {
  if(!name || !*name) return false;
  for(unsigned i = 0; i < st.n; i++)
    if(st.e[i].name[0] && !strcmp(st.e[i].name, name)) return true;
  return false;
}
bool add(const uint8_t* key, const char* name) {
  bool hasKey = key && !zeroKey(key);
  if(!hasKey && (!name || !*name)) return false;
  if(hasKey ? keyBlocked(key) : nameBlocked(name)) return true;
  if(st.n >= Max) return false;
  Entry& e = st.e[st.n];
  memset(&e, 0, sizeof e);
  if(hasKey) memcpy(e.key, key, 32);
  if(name) strlcpy(e.name, name, sizeof e.name);
  st.n++;
  if(save()) return true;
  st.n--;
  return false;
}
bool remove(unsigned i) {
  if(i >= st.n) return false;
  Store before = st;
  memmove(&st.e[i], &st.e[i + 1], sizeof(Entry) * (st.n - i - 1));
  st.n--;
  if(save()) return true;
  st = before;
  return false;
}
bool removeKey(const uint8_t* key) {
  for(unsigned i = 0; i < st.n; i++)
    if(!memcmp(st.e[i].key, key, 32)) return remove(i);
  return false;
}
unsigned count() { return st.n; }
const Entry& at(unsigned i) { return st.e[min<unsigned>(i, Max - 1)]; }
uint32_t dropped() { return drops; }
void countDrop() { drops++; }
String json() {
  String r = "{\"max\":" + String(Max) + ",\"dropped\":" + String(drops) + ",\"blocked\":[";
  for(unsigned i = 0; i < st.n; i++) {
    if(i) r += ',';
    JsonDocument d;
    d["name"] = st.e[i].name;
    if(!zeroKey(st.e[i].key)) d["key"] = hex(st.e[i].key);
    String one;
    serializeJson(d, one);
    r += one;
  }
  return r + "]}";
}
// "block" lists; "block add {"key":"64 hex","name":"..."}" (either); "block remove N" (the list's index).
String command(const String& line) {
  if(line == "block") return json();
  if(line.startsWith("block add ")) {
    JsonDocument d;
    if(deserializeJson(d, line.substring(10))) return "ERR block JSON";
    uint8_t key[32];
    const char* k = d["key"] | "";
    bool hasKey = *k && unhex(k, key);
    if(*k && !hasKey) return "ERR block key: 64 hex";
    const char* name = d["name"] | "";
    if(!hasKey && !*name) return "ERR block needs a key or a name";
    if(st.n >= Max && !(hasKey ? keyBlocked(key) : nameBlocked(name))) return "ERR block list full";
    return add(hasKey ? key : nullptr, name) ? "OK blocked" : "ERR block storage";
  }
  if(line.startsWith("block remove ")) return remove(line.substring(13).toInt()) ? "OK unblocked" : "ERR block remove N";
  return "ERR block | block add {JSON} | block remove N";
}
}
