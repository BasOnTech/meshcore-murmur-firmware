// Host check of the ledger exchange's receiver (src/games/chess/ChessSync.cpp): tests/chess/sync_check.sh
// Any contact can send record pieces, before any signature is looked at: built with the address sanitizer, so a piece
// written outside its place ends the check.
#include "games/chess/ChessRating.h"
#include "games/chess/ChessSync.h"
#include "mesh/MeshRadio.h"
#include "i18n/I18n.h"
#include "ed_25519.h"
#include <vector>
#include <string>
const char* trKey(const char* english, uint32_t) { return english; }
static uint32_t clockMs = 1;
uint32_t millis() { return clockMs; }
SPIClass SPI;
HardwareSerialShim Serial;
Config config;
MeshRadio meshRadio;
static std::vector<std::string> sent;
bool MeshRadio::busy() const { return false; }
uint32_t MeshRadio::sendGame(const String& text, uint64_t) {
  sent.push_back(text.c_str());
  return sent.size();
}
String MeshRadio::idText(uint64_t) const { return ""; }
bool MeshRadio::nodeVerify(const uint8_t key[32], const uint8_t sig[64], const uint8_t* d, size_t n) { return ed25519_verify(sig, d, n, key); }
static std::vector<uint8_t> file;
bool rating::storeWrite(const uint8_t* d, size_t n) {
  file.assign(d, d + n);
  return true;
}
size_t rating::storeRead(uint8_t* d, size_t cap) {
  if(file.size() > cap) return 0;
  if(!file.empty()) memcpy(d, file.data(), file.size()); // an empty vector may give a null pointer
  return file.size();
}
static int failures = 0;
#define CHECK(c, ...)                            \
  do {                                           \
    if(!(c)) {                                   \
      printf("FAIL %s:%d ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);                       \
      printf("\n");                              \
      failures++;                                \
    }                                            \
  } while(0)
static const uint64_t Peer1 = 0x1122334455667788ULL;
static void take(const std::string& text, uint64_t from = Peer1) {
  CHECK(text.size() < 152, "a message of %zu bytes", text.size());
  ledger::exchange.receive(from, "x", text.c_str());
  ledger::exchange.tick();
}
static std::string piece(const char* id, int k, int n, size_t len) {
  return std::string("\xe2\x99\x9crec ") + id + " " + std::to_string(k) + "/" + std::to_string(n) + " " + std::string(len, 'A');
}
int main() {
  uint8_t pub[2][32], prv[2][64], m[rating::CoreSize + 4];
  for(int i = 0; i < 2; i++) {
    uint8_t seed[32];
    memset(seed, i + 1, 32);
    ed25519_create_keypair(pub[i], prv[i], seed);
  }
  rating::Record r{};
  uint16_t moves[2] = {0x0c1c, 0x3424};
  rating::makeCore(r.core, pub[0], pub[1], 0x3F2A, rating::WhiteWon, 1, moves, 2);
  r.timeW = r.timeB = 1791130000;
  rating::signedBytes(m, r.core, r.timeW);
  ed25519_sign(r.sigW, m, sizeof m, pub[0], prv[0]);
  ed25519_sign(r.sigB, m, sizeof m, pub[1], prv[1]);
  rating::book.begin(pub[0], "A");
  CHECK(rating::book.add(r, "B"), "the record");
  // The real sender's pieces.
  char id[9];
  snprintf(id, sizeof id, "%08lX", (unsigned long)rating::Book::idOfRecord(r));
  take(std::string("\xe2\x99\x9cwant ") + id);
  for(int i = 0; i < 10; i++) {
    clockMs += 7000;
    ledger::exchange.tick();
  }
  std::vector<std::string> parts;
  for(auto& s : sent)
    if(s.find("rec ") != std::string::npos) parts.push_back(s);
  CHECK(parts.size() == 3, "%zu pieces", parts.size());
  if(parts.size() != 3) return 1;
  auto again = [&](std::vector<int> order, unsigned want, const char* what) {
    rating::book.clear();
    for(int i : order) take(parts[i]);
    CHECK(rating::book.records == want, "%s: %u records", what, rating::book.records);
    clockMs += 700000; // an unfinished one is forgotten
    ledger::exchange.tick();
  };
  again({0, 1, 2}, 1, "in order");
  again({2, 0, 1}, 1, "out of order");
  again({0, 0, 1, 1, 2}, 1, "repeated after a lost ACK");
  again({0, 2}, 0, "one missing");
  // Pieces of every length in every place, for more records than there are slots: the last slot ends the allocation.
  for(int n = 1; n <= 4; n++)
    for(int k = 1; k <= n; k++)
      for(size_t len = 0; len <= 124; len++)
        for(int s = 0; s < 5; s++) {
          char other[9];
          snprintf(other, sizeof other, "%08X", 0x1000 + s);
          take(piece(other, k, n, len), Peer1 + s);
        }
  clockMs += 700000;
  ledger::exchange.tick();
  // A wrong piece leaves the good ones of the same record as they were.
  rating::book.clear();
  take(parts[0]);
  take(piece(id, 1, 3, 119));
  take(piece(id, 3, 3, 120));
  take(piece(id, 2, 2, 120));
  take(parts[1]);
  take(parts[2]);
  CHECK(rating::book.records == 1, "good pieces among wrong ones");
  printf("%s\n", failures ? "ledger exchange check FAILED" : "ledger exchange check passed");
  return failures != 0;
}
