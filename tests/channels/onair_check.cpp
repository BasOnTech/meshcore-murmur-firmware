// The channels heard on air (src/mesh/OnAir.cpp) on packets encrypted as MeshCore does: names found, learned and
// typed, channels that share a hash byte, joining, the full list, and the list after a restart.
#include "mesh/OnAir.h"
#include <Utils.h>
#include <map>
#include <string>
#include <vector>
#include <stdio.h>
static uint32_t fake = 1000;
uint32_t millis() { return fake; }
static std::map<std::string, std::vector<uint8_t>> files;
static int writes = 0;
size_t storedSize(const char* path) { return files.count(path) ? files[path].size() : 0; }
bool readStored(const char* path, const char*, void* out, size_t size) {
  if(storedSize(path) != size) return false;
  if(size) memcpy(out, files[path].data(), size);
  return true;
}
bool writeStored(const char* path, const char*, const void* data, size_t size) {
  files[path].assign((const uint8_t*)data, (const uint8_t*)data + size);
  writes++;
  return true;
}
static int bad = 0;
static void check(bool ok, const char* what) {
  if(!ok) printf("FAIL %s\n", what), bad++;
}
static void keyOf(const std::string& tag, uint8_t key[16]) { channels::hashtagSecret(tag.c_str(), key); }
static uint8_t hashOf(const std::string& tag) {
  uint8_t key[16];
  keyOf(tag, key);
  return channels::hashOf(key);
}
static void hear(const uint8_t key[16], const std::string& text, float rssi = -90) {
  uint8_t secret[32] = {}, plain[160] = {1, 2, 3, 4, 0}, packet[184];
  memcpy(secret, key, 16);
  if(!text.empty()) memcpy(plain + 5, text.data(), text.size());
  packet[0] = channels::hashOf(key);
  int n = mesh::Utils::encryptThenMAC(secret, packet + 1, plain, 5 + text.size());
  fake += 1000;
  onair::note(packet, n + 1, false, rssi, 5.5f);
}
static void hear(const std::string& tag, const std::string& text) {
  uint8_t key[16];
  keyOf(tag, key);
  hear(key, text);
}
static const onair::Channel* entry(const std::string& name, uint8_t hash) {
  for(unsigned i = 0; i < onair::count; i++)
    if(onair::list[i].hash == hash && name == onair::list[i].name) return &onair::list[i];
  return nullptr;
}
static const onair::Channel* entry(const std::string& tag) { return entry(tag, hashOf(tag)); }
static bool inOrder() { // the named first, then the busiest, then the last heard
  for(unsigned i = 1; i < onair::count; i++) {
    const auto &a = onair::list[i - 1], &b = onair::list[i];
    if(!a.name[0] != !b.name[0] ? !a.name[0] : a.packets != b.packets ? a.packets < b.packets
                                                                      : onair::age(a) > onair::age(b)) return false;
  }
  return true;
}
static bool namedFirst() {
  bool unknown = false;
  for(unsigned i = 0; i < onair::count; i++) {
    if(!onair::list[i].name[0]) unknown = true;
    else if(unknown) return false;
  }
  return true;
}
// A name in no list with this hash byte.
static std::string rare(uint8_t hash, int skip = 0) {
  for(int i = 0;; i++) {
    std::string tag = "#zzrare" + std::to_string(i) + "x";
    if(hashOf(tag) == hash && !skip--) return tag;
  }
}
int main() {
  const uint8_t h = hashOf("#test");
  const std::string a = rare(h), b = rare(h, 1), c = rare(h, 2);

  hear(a, "Bob: one");
  hear(b, "Ann: two");
  check(onair::count == 1 && entry("", h) && entry("", h)->packets == 2, "channels without a name share their hash's entry");
  hear("#test", "Bob: hello");
  check(entry("#test") && entry("#test")->packets == 1 && entry("", h)->packets == 2 && namedFirst(), "a name with the same hash gets its own entry, first");
  check(entry("#test")->rssi == -90 && entry("#test")->snr4 == 22, "signal");
  onair::learn(("join " + a + " and #test").c_str());
  check(entry(a) && entry(a)->packets == 1 && entry("", h) && entry("", h)->packets == 1, "a learned name takes only its packets");
  hear(a, "Bob: three");
  check(entry(a)->packets == 2 && entry("", h)->packets == 1, "later packets go to the named one");
  check(inOrder() && a == onair::list[0].name, "the busier named channel is first");
  check(onair::probe(b.c_str()) == 1 && entry(b) && !entry("", h), "a typed name takes the last unnamed packet");
  check(onair::probe(c.c_str()) == 0 && !entry(c), "a name without packets is not listed");
  check(onair::probe("#test") == 1 && onair::probe("") == -1, "probing a known name and nothing");
  onair::learn(("see " + c).c_str());
  hear(c, "Eve: later");
  check(entry(c) && entry(c)->packets == 1, "a name learned before its first packet");

  uint8_t key[16];
  keyOf("#test", key);
  onair::joined(key);
  check(!entry("#test") && entry(a) && entry(b), "joining removes that channel, not the others of its hash");
  for(int i = 0; i < 16; i++) key[i] = i * 7 + 1;
  hear(key, "secret");
  check(entry("", channels::hashOf(key)), "a private channel is unknown");
  onair::joined(key);
  check(!entry("", channels::hashOf(key)), "joining it by key removes it");

  // A restart: the list comes back, with its ages and the packet a later name needs.
  const std::string d = rare(hashOf("#weather"));
  hear(d, "Bob: kept");
  hear("#weather", "Bob: sun");
  unsigned count = onair::count;
  int before = writes;
  onair::tick();
  check(writes == before, "not saved at once");
  fake += 30000;
  onair::tick();
  check(writes == before + 1, "saved 30 seconds after a new channel");
  fake += 2 * 3600000;
  onair::tick();
  check(writes == before + 1, "not saved again without a change");
  hear("#weather", "Bob: rain");
  fake += 60000;
  onair::tick();
  check(writes == before + 1, "another packet alone can wait");
  onair::flush();
  onair::flush();
  check(writes == before + 2, "saved before a restart, once");
  onair::count = 0;
  fake = 500;
  onair::load();
  check(onair::count == count && entry("#weather") && entry("#weather")->packets == 2 && entry(a) && namedFirst(), "the list after a restart");
  check(onair::age(*entry("#weather")) >= 60 && onair::age(*entry("#weather")) < 120, "the age after a restart");
  check(onair::age(*entry(a)) > 7200 && onair::age(*entry(a)) < 8000, "an older age after a restart");
  check(onair::probe(d.c_str()) == 1 && entry(d), "a packet kept over the restart is named later");
  auto good = files["/meshmesh/onair.bin"];
  for(size_t cut : {size_t(0), size_t(5), good.size() / 2, good.size() - 1}) {
    files["/meshmesh/onair.bin"].assign(good.begin(), good.begin() + cut);
    onair::count = 0;
    onair::load();
    check(onair::count == 0, "a cut file is refused");
  }

  // Leaving a joined hashtag channel puts it back, with what was heard before and while joined, over a restart too.
  auto channel = [](const char* tag) {
    channels::Channel c;
    strcpy(c.name, tag);
    channels::hashtagSecret(tag, c.secret);
    return c;
  };
  files["/meshmesh/onair.bin"] = good;
  onair::count = 0;
  onair::load();
  channels::Channel in[2] = {channel("#weather"), channel("#nl")};
  onair::joined(in[0].secret);
  onair::sync(in, 2);
  check(!entry("#weather") && !entry("#nl"), "joined channels are not listed");
  onair::flush();
  onair::load();
  onair::sync(in, 2);
  check(!entry("#weather"), "a joined channel is not listed after a restart");
  onair::sync(in + 1, 1);
  check(entry("#weather") && entry("#weather")->packets == 2 && namedFirst(), "a channel left returns as it was");
  onair::noteJoined(in[1], -70, 8);
  onair::noteJoined(in[1], -71, 8);
  check(!entry("#nl"), "packets of a joined channel do not list it");
  onair::flush();
  onair::load();
  onair::sync(nullptr, 0); // left, and the power cut before the list was saved
  check(entry("#nl") && entry("#nl")->packets == 2 && entry("#nl")->rssi == -71, "a channel only heard while joined is listed after leaving");
  unsigned listed = onair::count;
  onair::sync(nullptr, 0);
  check(onair::count == listed, "nothing returns twice");
  channels::Channel own;
  strcpy(own.name, "Friends");
  memset(own.secret, 9, 16);
  onair::noteJoined(own, -70, 8);
  onair::sync(nullptr, 0);
  check(onair::count == listed, "a private channel left does not show its name");

  // More channels than the list holds: the one not heard for longest goes.
  unsigned tests = entry("#test") ? entry("#test")->packets : 0;
  check(tests == 1, "the channel joined at first is back after leaving it");
  for(int i = 0; i < 100; i++) {
    for(int k = 0; k < 16; k++) key[k] = i * 31 + k * 17 + 3;
    hear(key, "x" + std::to_string(i));
    if(i % 10 == 0) hear("#test", "Bob: again");
  }
  check(inOrder() && !strcmp(onair::list[0].name, "#test"), "a full list is in order");
  check(onair::count <= onair::Max && namedFirst() && entry("#test") && entry("#test")->packets == tests + 10, "a full list keeps what is still heard");
  check(entry("", channels::hashOf(key)), "a full list takes the newest");
  onair::flush();
  count = onair::count;
  onair::count = 0;
  onair::load();
  check(onair::count == count && inOrder(), "a full list after a restart");
  check(onair::fresh(77) && !onair::fresh(77) && onair::fresh(78), "a relayed copy is not new");
  printf("%u channels, file %zu bytes\n", count, files["/meshmesh/onair.bin"].size());
  puts(bad ? "FAIL channels on air" : "PASS channels on air");
  return bad != 0;
}
