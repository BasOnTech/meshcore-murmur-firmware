#include "mesh/ChannelPolicy.h"
#include "mesh/MeshRadio.h"
#include "core/BlobStore.h"
namespace channelPolicy {
namespace {
struct Entry {
  uint64_t id = 0;
  channels::Policy policy{};
};
struct Saved {
  Entry entries[channels::Max];
};
constexpr uint32_t Magic = 0x4d4d5002;
// Before the sound setting (0.33.0): the same file without it; read once and kept as the new record on the next save.
struct PolicyV1 {
  uint8_t led, wake, popup, priority, deviceLimit, unused;
};
struct EntryV1 {
  uint64_t id = 0;
  PolicyV1 policy{};
};
struct SavedV1 {
  EntryV1 entries[channels::Max];
};
constexpr uint32_t MagicV1 = 0x4d4d5001;
bool valid(const channels::Policy& p) { return p.paused <= 1 && p.sound <= 1 && p.led <= 3 && p.wake <= 3 && p.popup <= 3 && p.priority <= 2 && (p.deviceLimit == 0 || p.deviceLimit == 8 || p.deviceLimit == 16); }
}
void load() {
  Saved s{};
  if(!blob::load("/meshmesh/channel-policy", Magic, s)) {
    SavedV1 old{};
    if(!blob::load("/meshmesh/channel-policy", MagicV1, old)) return;
    for(unsigned i = 0; i < channels::Max; i++) {
      const auto& o = old.entries[i].policy;
      s.entries[i].id = old.entries[i].id;
      s.entries[i].policy = {o.led, o.wake, o.popup, o.priority, o.deviceLimit, 0, 1};
    }
  }
  for(auto& e : s.entries) {
    if(e.policy.paused != 1) e.policy.paused = 0; // a former history limit (0, 8, 16 or 32) was in this byte
    int i = meshRadio.channelIndex(e.id);
    if(i >= 0 && valid(e.policy)) meshRadio.channelList[i].policy = e.policy;
  }
}
bool save() {
  Saved saved{};
  for(unsigned i = 0; i < meshRadio.channelCount; i++) {
    saved.entries[i].id = meshRadio.channelList[i].id;
    saved.entries[i].policy = meshRadio.channelList[i].policy;
  }
  return blob::save("/meshmesh/channel-policy", Magic, saved);
}
String set(uint64_t id, JsonObjectConst values) {
  int index = meshRadio.channelIndex(id);
  if(index < 0) return "ERR unknown channel";
  channels::Policy next = meshRadio.channelList[index].policy;
  for(JsonPairConst pair : values) {
    String key = pair.key().c_str();
    if(key == "action" || key == "channel") continue;
    JsonVariantConst value = pair.value();
    if(!value.is<int>() || value.as<int>() < 0 || value.as<int>() > 255) return "ERR policy integer required";
    uint8_t n = value.as<int>();
    if(key == "led") next.led = n;
    else if(key == "wake") next.wake = n;
    else if(key == "popup") next.popup = n;
    else if(key == "priority") next.priority = n;
    else if(key == "device_limit") next.deviceLimit = n;
    else if(key == "app_limit") continue; // a former setting, still in older backups
    else if(key == "sound") next.sound = n;
    else if(key == "paused") next.paused = n;
    else return "ERR unknown policy setting";
  }
  if(!valid(next)) return "ERR policy: modes 0..3, priority 0..2, limit 0|8|16, sound 0|1, paused 0|1";
  const channels::Policy old = meshRadio.channelList[index].policy;
  meshRadio.channelList[index].policy = next;
  if(!save()) {
    meshRadio.channelList[index].policy = old;
    return "ERR storage: channel policy not saved";
  }
  meshRadio.trimHistory();
  meshRadio.dirty = true;
  return "OK channel policy saved";
}
}
