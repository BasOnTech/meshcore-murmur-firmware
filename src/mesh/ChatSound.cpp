#include "mesh/ChatSound.h"
#include "core/BlobStore.h"
#include <ArduinoJson.h>
#include <string.h>
namespace chatSound {
namespace {
[[maybe_unused]] constexpr uint32_t Magic = 0x4D4D4353; // "MMCS" (unused by the preview, which keeps no files)
constexpr uint8_t MessageOff = 1, DeliveredOn = 2;   // 0: the defaults, not kept
struct Entry {
  uint64_t id;
  uint8_t flags;
};
struct Store {
  uint8_t n = 0;
  Entry e[Max];
};
Store st;
bool save() {
#if defined(MM_UI_PREVIEW)
  return true;
#else
  return blob::save("/meshmesh/chatsound", Magic, st);
#endif
}
uint8_t flagsOf(uint64_t id) {
  for(unsigned i = 0; i < st.n; i++)
    if(st.e[i].id == id) return st.e[i].flags;
  return 0;
}
String idText(uint64_t id) { // as MeshRadio::idText writes a node ID
  char b[17];
  snprintf(b, sizeof b, "%04lX%08lX", (unsigned long)(id >> 32), (unsigned long)(id & 0xffffffffu));
  return b;
}
}
void begin() {
#if !defined(MM_UI_PREVIEW)
  if(!blob::load("/meshmesh/chatsound", Magic, st) || st.n > Max) st = Store{};
#endif
}
bool message(uint64_t id) { return !(flagsOf(id) & MessageOff); }
bool delivered(uint64_t id) { return flagsOf(id) & DeliveredOn; }
int set(uint64_t id, bool onMessage, bool onDelivered) {
  if(!id) return 0;
  uint8_t flags = (onMessage ? 0 : MessageOff) | (onDelivered ? DeliveredOn : 0);
  int at = -1;
  for(unsigned i = 0; i < st.n; i++)
    if(st.e[i].id == id) at = i;
  if(!flags) {
    if(at < 0) return 1;
    st.e[at] = st.e[--st.n];
  } else {
    if(at < 0) {
      if(st.n >= Max) return 0;
      at = st.n++;
      memset(&st.e[at], 0, sizeof st.e[at]);
      st.e[at].id = id;
    }
    st.e[at].flags = flags;
  }
  return save() ? 1 : 2;
}
String json() {
  String r = "{\"max\":" + String(Max) + ",\"chats\":[";
  for(unsigned i = 0; i < st.n; i++) {
    if(i) r += ',';
    r += "{\"id\":\"" + idText(st.e[i].id) + "\",\"message\":" + (st.e[i].flags & MessageOff ? "false" : "true") + ",\"delivered\":" + (st.e[i].flags & DeliveredOn ? "true" : "false") + "}";
  }
  return r + "]}";
}
String command(const String& line) {
  if(line == "chatsound") return json();
  const char* usage = "ERR chatsound ID [message on|off] [delivered on|off]";
  String rest = line.substring(10);
  rest.trim();
  int at = rest.indexOf(' ');
  String hex = at < 0 ? rest : rest.substring(0, at);
  char* end = nullptr;
  uint64_t id = strtoull(hex.c_str(), &end, 16);
  if(!line.startsWith("chatsound ") || !id || !end || *end || hex.length() > 16) return usage;
  bool onMessage = message(id), onDelivered = delivered(id);
  rest = at < 0 ? String() : rest.substring(at + 1);
  while(rest.length()) { // pairs: "message on", "delivered off"
    rest.trim();
    int a = rest.indexOf(' ');
    if(a < 0) return usage;
    String what = rest.substring(0, a), value;
    rest = rest.substring(a + 1);
    rest.trim();
    int b = rest.indexOf(' ');
    value = b < 0 ? rest : rest.substring(0, b);
    rest = b < 0 ? String() : rest.substring(b + 1);
    if(value != "on" && value != "off") return usage;
    if(what == "message") onMessage = value == "on";
    else if(what == "delivered") onDelivered = value == "on";
    else return usage;
  }
  if(onMessage != message(id) || onDelivered != delivered(id)) {
    int done = set(id, onMessage, onDelivered);
    if(!done) return "ERR chatsound list full";
    if(done == 2) return "ERR chatsound storage";
  }
  return "OK chatsound " + idText(id) + ": message " + (onMessage ? "on" : "off") + ", delivered " + (onDelivered ? "on" : "off");
}
}
