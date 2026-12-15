#include "mesh/OnAir.h"
#include <Utils.h>
#include <new>
#include <time.h>
// MeshRadio.cpp: a small file replaced whole; false without storage. storedSize: 0 when there is none.
bool readStored(const char* path, const char* temp, void* out, size_t size);
bool writeStored(const char* path, const char* temp, const void* data, size_t size);
size_t storedSize(const char* path);
namespace onair {
Channel* const list = new Channel[Max]; // large: PSRAM
unsigned count = 0;
namespace {
Channel* const aside = new Channel[channels::Max]; // the joined hashtag channels
unsigned asideCount = 0;
const char* const Path = "/meshmesh/onair.bin";
const char* const Temp = "/meshmesh/onair.tmp";
constexpr uint32_t SoonMs = 30000, LateMs = 15 * 60000; // saved after a new channel or name; after more packets
struct Learned {
  uint8_t hash = 0;
  char name[channels::NameBytes + 1] = {};
};
constexpr unsigned LearnedMax = 128;
Learned* const learned = new Learned[LearnedMax];
unsigned nextLearned = 0;
uint32_t seen[32] = {};
unsigned nextSeen = 0;
bool changed = false;
uint32_t saveAt = 0;

void touch(uint32_t after) {
  uint32_t at = millis() + after;
  if(!changed || int32_t(saveAt - at) > 0) saveAt = at;
  changed = true;
}
bool clockSet() { return ::time(nullptr) >= 1735689600; }
bool opens(const uint8_t key[16], const uint8_t* payload, size_t length, bool datagram) {
  if(length < 4) return false;
  uint8_t secret[32] = {}, plain[MAX_PACKET_PAYLOAD];
  memcpy(secret, key, 16);
  int n = mesh::Utils::MACThenDecrypt(secret, plain, payload + 1, length - 1);
  return n > 0 && channels::plausible(datagram, plain, n);
}
bool opens(const String& tag, const uint8_t* payload, size_t length, bool datagram) {
  uint8_t key[16];
  channels::hashtagSecret(tag, key);
  return opens(key, payload, length, datagram);
}
void erase(unsigned i) {
  memmove(list + i, list + i + 1, sizeof(Channel) * (count - i - 1));
  count--;
}
bool before(const Channel& a, const Channel& b) {
  if(!a.name[0] != !b.name[0]) return a.name[0];
  return a.packets != b.packets ? a.packets > b.packets : age(a) < age(b);
}
// Puts the list in order; mostly one entry is out of place, so it moves only that one.
void sort() {
  for(unsigned i = 1; i < count; i++) {
    unsigned to = i;
    while(to && before(list[i], list[to - 1])) to--;
    if(to == i) continue;
    Channel c = list[i];
    memmove(list + to + 1, list + to, sizeof(Channel) * (i - to));
    list[to] = c;
  }
}
int find(uint8_t hash, const char* name) {
  for(unsigned i = 0; i < count; i++)
    if(list[i].hash == hash && !strcmp(list[i].name, name)) return i;
  return -1;
}
// A new entry, last until sort(). With the list full the one not heard for longest makes room.
Channel& insert(uint8_t hash, const char* name) {
  if(count == Max) {
    unsigned oldest = 0;
    for(unsigned i = 1; i < count; i++)
      if(age(list[i]) >= age(list[oldest])) oldest = i;
    erase(oldest);
  }
  Channel& c = list[count++];
  c = Channel();
  c.hash = hash;
  strlcpy(c.name, name, sizeof(c.name));
  touch(SoonMs);
  return c;
}
// The kept packets of entry i (one without a name) that this key opens leave it: their number, all of the entry's
// when every kept one opens. An entry left without packets is removed.
unsigned take(unsigned i, const uint8_t key[16]) {
  Channel& c = list[i];
  unsigned kept = 0, opened = 0;
  for(auto& s : c.samples) {
    if(!s.length) continue;
    if(opens(key, s.data, s.length, s.datagram)) {
      opened++;
      s.length = 0;
    } else {
      if(&s != &c.samples[kept]) {
        c.samples[kept] = s;
        s.length = 0;
      }
      kept++;
    }
  }
  if(!opened) return 0;
  touch(SoonMs);
  if(!kept) {
    opened = c.packets;
    erase(i);
  } else c.packets = c.packets > opened + kept ? c.packets - opened : kept;
  return opened;
}
// The entry of a name whose packets were found; the ones kept without a name move to it.
Channel& named(uint8_t hash, const String& tag) {
  int i = find(hash, tag.c_str());
  if(i >= 0) return list[i];
  uint8_t key[16];
  channels::hashtagSecret(tag, key);
  Channel old;
  unsigned packets = 0;
  if((i = find(hash, "")) >= 0) {
    old = list[i];
    packets = take(i, key);
  }
  Channel& c = insert(hash, tag.c_str());
  if(packets) {
    c.packets = packets;
    c.live = old.live, c.at = old.at, c.time = old.time, c.rssi = old.rssi, c.snr4 = old.snr4;
  }
  return c;
}
// The name that opens a packet, of the built-in list or the learned ones; empty: none does.
String nameOf(const uint8_t* payload, size_t length, bool datagram) {
  String tag;
  for(unsigned n = 0; channels::commonName(payload[0], n, tag); n++)
    if(opens(tag, payload, length, datagram)) return tag;
  for(unsigned i = 0; i < LearnedMax; i++)
    if(learned[i].name[0] && learned[i].hash == payload[0] && opens(String(learned[i].name), payload, length, datagram)) return learned[i].name;
  return "";
}
// One more packet of it, just now.
void heard(Channel& c, float rssi, float snr) {
  if(c.packets < 65535) c.packets++;
  c.live = true;
  c.at = millis();
  c.time = clockSet() ? uint32_t(::time(nullptr)) : 0;
  c.rssi = int16_t(rssi);
  c.snr4 = int8_t(constrain(snr * 4, -128.0f, 127.0f));
  touch(LateMs);
}
// Another entry's packets, when the two are of one channel: the later signal and time stay.
void add(Channel& to, const Channel& from) {
  if(!to.packets || age(from) < age(to)) to.live = from.live, to.at = from.at, to.time = from.time, to.rssi = from.rssi, to.snr4 = from.snr4;
  to.packets = min(65535u, unsigned(to.packets) + from.packets);
}
// The kept-aside entry of a joined channel; nullptr: no room.
Channel* asideOf(uint8_t hash, const char* name) {
  for(unsigned i = 0; i < asideCount; i++)
    if(aside[i].hash == hash && !strcmp(aside[i].name, name)) return &aside[i];
  if(asideCount == channels::Max) return nullptr;
  Channel& c = aside[asideCount++];
  c = Channel();
  c.hash = hash;
  strlcpy(c.name, name, sizeof(c.name));
  touch(SoonMs);
  return &c;
}
// The file: a head, then for each channel a record, its name and (without a name) its newest packet; a checksum.
struct Head {
  uint32_t magic = 0x3152414F; // "OAR1"
  uint32_t count = 0;
};
struct Record {
  uint32_t time;
  uint16_t packets;
  int16_t rssi;
  int8_t snr4;
  uint8_t hash, nameLength, sampleLength, datagram, joined, unused[2];
};
static_assert(sizeof(Record) == 16, "onair.bin layout");
constexpr size_t FileMax = sizeof(Head) + (Max + channels::Max) * (sizeof(Record) + sizeof(Channel::Sample::data)) + 4;
static_assert(sizeof(Channel::Sample::data) >= channels::NameBytes, "a record has a name or a packet");
uint32_t checksum(const uint8_t* p, size_t n) {
  uint32_t h = 2166136261u;
  while(n--) h = (h ^ *p++) * 16777619u;
  return h;
}
void save() {
  changed = false;
  uint8_t* file = new(std::nothrow) uint8_t[FileMax];
  if(!file) return;
  uint8_t* p = file;
  auto put = [&](const void* data, size_t n) {
    memcpy(p, data, n);
    p += n;
  };
  Head head;
  head.count = count + asideCount;
  put(&head, sizeof(head));
  for(unsigned i = 0; i < count + asideCount; i++) {
    const Channel& c = i < count ? list[i] : aside[i - count];
    Record r = {};
    r.joined = i >= count;
    uint32_t ago = age(c);
    r.time = clockSet() && ago != UINT32_MAX ? uint32_t(::time(nullptr)) - ago : c.time;
    r.packets = c.packets, r.rssi = c.rssi, r.snr4 = c.snr4, r.hash = c.hash;
    r.nameLength = strlen(c.name);
    if(!r.nameLength) r.sampleLength = c.samples[0].length, r.datagram = c.samples[0].datagram;
    put(&r, sizeof(r));
    put(c.name, r.nameLength);
    put(c.samples[0].data, r.sampleLength);
  }
  uint32_t check = checksum(file, p - file);
  put(&check, 4);
  if(!writeStored(Path, Temp, file, p - file)) touch(LateMs);
  delete[] file;
}
}
uint32_t age(const Channel& c) {
  if(c.live) return (millis() - c.at) / 1000;
  uint32_t now = ::time(nullptr);
  return c.time && clockSet() && now >= c.time ? now - c.time : UINT32_MAX;
}
bool fresh(uint32_t packetHash) {
  for(uint32_t s : seen)
    if(s == packetHash) return false;
  seen[nextSeen] = packetHash;
  nextSeen = (nextSeen + 1) % (sizeof(seen) / sizeof(seen[0]));
  return true;
}
void note(const uint8_t* payload, size_t length, bool datagram, float rssi, float snr) {
  if(length < 4) return;
  uint8_t hash = payload[0];
  Channel* c = nullptr;
  for(unsigned i = 0; i < count && !c; i++) // the names found before are the likeliest
    if(list[i].hash == hash && list[i].name[0] && opens(String(list[i].name), payload, length, datagram)) c = &list[i];
  if(!c) {
    String tag = nameOf(payload, length, datagram);
    if(tag.length()) c = &named(hash, tag);
    else {
      int i = find(hash, "");
      c = i >= 0 ? &list[i] : &insert(hash, "");
      memmove(c->samples + 1, c->samples, sizeof(Channel::Sample) * (Channel::Samples - 1));
      auto& s = c->samples[0];
      s.length = min(length, sizeof(s.data));
      s.datagram = datagram;
      memcpy(s.data, payload, s.length);
    }
  }
  heard(*c, rssi, snr);
  sort();
}
int probe(const String& raw) {
  String tag = channels::hashtag(raw);
  if(!tag.length()) return -1;
  uint8_t key[16];
  channels::hashtagSecret(tag, key);
  uint8_t hash = channels::hashOf(key);
  int i = find(hash, tag.c_str());
  if(i >= 0) return list[i].packets;
  if((i = find(hash, "")) < 0) return 0;
  for(const auto& s : list[i].samples)
    if(s.length && opens(key, s.data, s.length, s.datagram)) {
      int packets = named(hash, tag).packets;
      sort();
      return packets;
    }
  return 0;
}
void learn(const char* text) {
  String tag;
  for(unsigned at = 0, names = 0; names < 8 && channels::nextHashtag(text, at, tag); names++) {
    bool known = false;
    for(unsigned i = 0; i < LearnedMax && !known; i++) known = tag == learned[i].name;
    if(known) continue;
    uint8_t key[16];
    channels::hashtagSecret(tag, key);
    uint8_t hash = channels::hashOf(key);
    String common;
    for(unsigned n = 0; !known && channels::commonName(hash, n, common); n++) known = tag == common;
    if(known) continue;
    Learned& l = learned[nextLearned];
    nextLearned = (nextLearned + 1) % LearnedMax;
    l.hash = hash;
    strlcpy(l.name, tag.c_str(), sizeof(l.name));
    probe(tag);
  }
}
void joined(const uint8_t secret[16]) {
  uint8_t hash = channels::hashOf(secret);
  for(unsigned i = 0; i < count;) {
    uint8_t key[16];
    if(list[i].hash == hash && list[i].name[0]) {
      channels::hashtagSecret(list[i].name, key);
      if(!memcmp(key, secret, 16)) {
        if(Channel* a = asideOf(hash, list[i].name)) add(*a, list[i]);
        erase(i);
        touch(SoonMs);
        continue;
      }
    }
    i++;
  }
  int i = find(hash, "");
  if(i >= 0) take(i, secret);
  sort();
}
void noteJoined(const channels::Channel& c, float rssi, float snr) {
  if(!channels::isHashtag(c)) return; // one with a key of its own has no name on air
  if(Channel* a = asideOf(channels::hashOf(c.secret), c.name)) heard(*a, rssi, snr);
}
void sync(const channels::Channel* joinedList, unsigned n) {
  for(unsigned i = 0; i < n; i++) joined(joinedList[i].secret);
  for(unsigned i = 0; i < asideCount;) {
    bool in = false;
    for(unsigned k = 0; k < n && !in; k++) in = !strcmp(joinedList[k].name, aside[i].name) && channels::isHashtag(joinedList[k]);
    if(in) {
      i++;
      continue;
    }
    int at = find(aside[i].hash, aside[i].name);
    add(at >= 0 ? list[at] : insert(aside[i].hash, aside[i].name), aside[i]);
    for(unsigned k = i + 1; k < asideCount; k++) aside[k - 1] = aside[k];
    asideCount--;
    touch(SoonMs);
  }
  sort();
}
void load() {
  size_t size = storedSize(Path);
  if(size < sizeof(Head) + 4 || size > FileMax) return;
  uint8_t* file = new(std::nothrow) uint8_t[size];
  if(!file) return;
  uint32_t check;
  Head head;
  if(readStored(Path, Temp, file, size) && (memcpy(&check, file + size - 4, 4), check == checksum(file, size - 4)) &&
     (memcpy(&head, file, sizeof(head)), head.magic == Head().magic) && head.count <= Max + channels::Max) {
    const uint8_t *p = file + sizeof(head), *end = file + size - 4;
    count = asideCount = 0;
    for(unsigned i = 0; i < head.count; i++) {
      Record r;
      if(size_t(end - p) < sizeof(r)) break;
      memcpy(&r, p, sizeof(r));
      p += sizeof(r);
      if(r.joined ? asideCount == channels::Max : count == Max) break;
      Channel& c = r.joined ? aside[asideCount] : list[count];
      if(r.nameLength > channels::NameBytes || r.sampleLength > sizeof(c.samples[0].data) || size_t(end - p) < size_t(r.nameLength) + r.sampleLength) break;
      c = Channel();
      c.hash = r.hash, c.packets = r.packets, c.time = r.time, c.rssi = r.rssi, c.snr4 = r.snr4;
      memcpy(c.name, p, r.nameLength);
      p += r.nameLength;
      memcpy(c.samples[0].data, p, r.sampleLength);
      c.samples[0].length = r.sampleLength, c.samples[0].datagram = r.datagram;
      p += r.sampleLength;
      (r.joined ? asideCount : count)++;
    }
    // A newer firmware may know more names.
    for(int hash = 0; hash < 256; hash++) {
      int i = find(hash, "");
      if(i < 0 || !list[i].samples[0].length) continue;
      const auto s = list[i].samples[0];
      String tag = nameOf(s.data, s.length, s.datagram);
      if(tag.length()) named(hash, tag);
    }
    sort();
  }
  delete[] file;
}
void tick() {
  if(changed && int32_t(millis() - saveAt) >= 0) save();
}
void flush() {
  if(changed) save();
}
}
