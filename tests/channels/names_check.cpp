// The built-in channel names sit under the hash byte the firmware itself computes, hashtags are found in a
// message as people write them, and a wrongly decrypted packet is refused.
#include "mesh/Channels.h"
#include <random>
#include <string>
#include <vector>
#include <stdio.h>
static int bad = 0;
static void check(bool ok, const std::string& what) {
  if(!ok) printf("FAIL %s\n", what.c_str()), bad++;
}
static bool listed(const char* name) {
  uint8_t key[16];
  channels::hashtagSecret(name, key);
  String tag;
  for(unsigned n = 0; channels::commonName(channels::hashOf(key), n, tag); n++)
    if(tag == name) return true;
  return false;
}
static void tags(const char* text, std::vector<std::string> want) {
  std::vector<std::string> got;
  String tag;
  for(unsigned at = 0; channels::nextHashtag(text, at, tag);) got.push_back(tag.c_str());
  check(got == want, std::string("hashtags of: ") + text);
}
static bool text(const std::string& s, uint8_t type = 0) {
  std::string p("\1\2\3\4", 4);
  p += char(type);
  p += s;
  while(p.size() % 16) p += '\0';
  return channels::plausible(false, (const uint8_t*)p.data(), p.size());
}
int main() {
  unsigned total = 0;
  for(int h = 0; h < 256; h++) {
    String tag;
    for(unsigned n = 0; channels::commonName(h, n, tag); n++, total++) {
      uint8_t key[16];
      channels::hashtagSecret(tag, key);
      check(channels::hashOf(key) == h, std::string("hash of ") + tag.c_str());
      check(channels::hashtag(tag) == tag, std::string("spelling of ") + tag.c_str());
    }
  }
  check(total > 4000, "the list is there");
  for(const char* n : {"#test", "#meshcore", "#denhaag", "#den-haag", "#münchen", "#munchen", "#muenchen", "#newyork", "#são-paulo",
                       "#Österreich", "#москва", "#Москва", "#東京", "#weather", "#wetter", "#mc-radar",
                       "#dekroeg", "#capelleaandenijssel", "#420", "#hansemesh", "#salishmesh"}) check(listed(n), std::string("listed ") + n);
  check(!listed("#nosuchchannel"), "an unknown name is not listed");

  tags("join #Foo, or (#bar-baz)!", {"#foo", "#bar-baz"});
  tags("#one#two", {"#one"});
  tags("number #1 and #2024, https://x.org/a#part &#39; a#b #", {});
  tags("“#münchen” #москва… #東京。 #test🙂", {"#münchen", "#москва", "#東京", "#test"});
  tags("#abcdefghijklmnopqrstuvwxyz0123456789", {}); // longer than a channel name can be
  tags("#end-", {"#end"});

  check(text("Bob: hello"), "a message");
  check(text("Боб: привет\nкак дела"), "a message in Cyrillic with a line break");
  check(text("Bob: caf\xC3"), "a message cut inside a letter");
  check(!text(""), "no text");
  check(!text("Bob: hello", 4), "another text type");
  check(!text("Bob: \x01\x02"), "control characters");
  const uint8_t data[16] = {1, 0, 4, 9, 9, 9, 9}, junk[16] = {1, 0, 4, 9, 9, 9, 9, 5};
  check(channels::plausible(true, data, 16), "a datagram");
  check(!channels::plausible(true, junk, 16), "a datagram with junk after it");
  // What a wrong key leaves is random.
  std::mt19937 random(1);
  unsigned texts = 0, datagrams = 0;
  for(int i = 0; i < 200000; i++) {
    uint8_t p[32];
    for(auto& b : p) b = random();
    texts += channels::plausible(false, p, 32);
    datagrams += channels::plausible(true, p, 32);
  }
  printf("%u names; random blocks of 200000 taken for a text: %u, for a datagram: %u\n", total, texts, datagrams);
  check(texts < 40, "random blocks are refused as a text");
  check(datagrams < 1200, "random blocks are refused as a datagram"); // 1 of 256 has the length that fills the block
  puts(bad ? "FAIL channel names" : "PASS channel names");
  return bad != 0;
}
