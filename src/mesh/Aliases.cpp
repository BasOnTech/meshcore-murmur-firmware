#include "mesh/Aliases.h"
#include "core/BlobStore.h"
#include "core/Wire.h"
#include <ArduinoJson.h>
#include <string.h>
namespace aliases {
namespace {
[[maybe_unused]] constexpr uint32_t Magic = 0x4D4D414C; // "MMAL" (unused by the preview, which keeps no files)
struct Store {
  uint8_t n = 0;
  Entry e[Max];
};
Store st;
bool save() {
#if defined(MM_UI_PREVIEW)
  return true;
#else
  return blob::save("/meshmesh/aliases", Magic, st);
#endif
}
int find(uint64_t id) {
  for(unsigned i = 0; i < st.n; i++)
    if(st.e[i].id == id) return i;
  return -1;
}
String idText(uint64_t id) { // as MeshRadio::idText writes a node ID
  char b[17];
  snprintf(b, sizeof b, "%04lX%08lX", (unsigned long)(id >> 32), (unsigned long)(id & 0xffffffffu));
  return b;
}
}
void begin() {
#if !defined(MM_UI_PREVIEW)
  if(!blob::load("/meshmesh/aliases", Magic, st) || st.n > Max) st = Store{};
  for(unsigned i = 0; i < st.n; i++) st.e[i].name[NameBytes] = 0;
#endif
}
const char* of(uint64_t id) {
  int i = id ? find(id) : -1;
  return i < 0 ? nullptr : st.e[i].name;
}
int set(uint64_t id, const char* name) {
  if(!id) return 0;
  size_t len = name ? strlen(name) : 0;
  if(len > NameBytes || !wire::validUtf8((const uint8_t*)name, len)) return 0;
  int i = find(id);
  if(!len) {
    if(i < 0) return 1;
    st.e[i] = st.e[--st.n];
  } else {
    if(i < 0) {
      if(st.n >= Max) return 0;
      i = st.n++;
    }
    Entry& e = st.e[i];
    memset(&e, 0, sizeof e);
    e.id = id;
    memcpy(e.name, name, len);
  }
  return save() ? 1 : 2;
}
unsigned count() { return st.n; }
const Entry& at(unsigned i) { return st.e[i < st.n ? i : 0]; }
String json() {
  String r = "{\"max\":" + String(Max) + ",\"aliases\":[";
  for(unsigned i = 0; i < st.n; i++) {
    if(i) r += ',';
    StaticJsonDocument<160> d;
    d["id"] = idText(st.e[i].id);
    d["name"] = st.e[i].name;
    String one;
    serializeJson(d, one);
    r += one;
  }
  return r + "]}";
}
String command(const String& line) {
  if(line == "alias") return json();
  if(line.startsWith("alias set ")) {
    StaticJsonDocument<256> d;
    if(deserializeJson(d, line.substring(10))) return "ERR alias JSON";
    const char* hex = d["id"] | "";
    char* end = nullptr;
    uint64_t id = strtoull(hex, &end, 16);
    if(!id || !end || *end || strlen(hex) > 16) return "ERR alias id: 16 hex";
    const char* name = d["name"] | "";
    switch(set(id, name)) {
    case 0: return strlen(name) > NameBytes || !wire::validUtf8((const uint8_t*)name, strlen(name)) ? "ERR alias name: up to 24 UTF-8 bytes" : "ERR alias list full";
    case 2: return "ERR alias storage";
    default: return *name ? "OK alias " + idText(id) : "OK alias removed " + idText(id);
    }
  }
  return "ERR alias | alias set {\"id\":\"…\",\"name\":\"…\"}";
}
}
