#include "mesh/MeshRadio.h"
#include "hw/Hardware.h"
#include "core/JsonArena.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <memory>
#include <new>
#if defined(MM_UI_PREVIEW)
using HistoryFs = PreviewLittleFs;
static constexpr size_t historySegment = 12 * 1024;
static HistoryFs* historyFs() { return hardware.fsOk ? &LittleFS : nullptr; }
#else
#include <SD.h>
#include <esp_heap_caps.h>
using HistoryFs = fs::FS;
static constexpr size_t historySegment = MeshRadio::HistoryCap * 400; // about one full history of rows: 1.2 MB on the M9, 0.6 MB on the Heltec
static HistoryFs* historyFs() { return hardware.sdOk ? static_cast<fs::FS*>(&SD) : hardware.fsOk ? static_cast<fs::FS*>(&LittleFS)
                                                                                                 : nullptr; }
#endif
namespace {
bool snapshotReady = false;
// Rows in the log: one per message plus one per later change (status, path, a repeat heard). Past twice the history
// (and a margin) a compaction rewrites it, so the log the next start reads stays near one row per message.
unsigned logRows = 0;
bool logBloated(unsigned messages) { return logRows > 2 * messages + 256; }
// The log read through a buffer: File::readStringUntil reads a byte at a time, which took 19 s for a 1 MB log on
// the M9's SD card at every start.
// A row's document: a line of up to 2 KB, its keys and strings, and ArduinoJson's 1 KB pool of slots.
constexpr size_t RowArena = 8 * 1024;
class RowReader {
public:
  explicit RowReader(File& f) : f(f) {}
  // The next row without its newline, nullptr at the end; a row longer than the line buffer comes back empty.
  const char* next(size_t& length) {
    size_t n = 0;
    bool overflow = false, any = false;
    for(;;) {
      if(pos == len) {
        len = f.read(buf, sizeof(buf));
        pos = 0;
        if(!len) {
          if(!any) return nullptr;
          break;
        }
      }
      any = true;
      uint8_t c = buf[pos++];
      if(c == '\n') break;
      if(n < sizeof(line) - 1) line[n++] = char(c);
      else overflow = true;
    }
    if(overflow) n = 0;
    line[n] = 0;
    length = n;
    return line;
  }
  bool done() { return pos == len && !f.available(); }

private:
  File& f;
  uint8_t buf[4096];
  char line[2048];
  size_t pos = 0, len = 0;
};
bool commitSnapshot(HistoryFs* fs) {
  // Keep a recoverable full file until the new one has its final name.
  if(fs->exists("/meshmesh/history.jsonl")) {
    if(fs->exists("/meshmesh/history.previous.jsonl") && !fs->remove("/meshmesh/history.previous.jsonl")) return false;
    if(!fs->rename("/meshmesh/history.jsonl", "/meshmesh/history.previous.jsonl")) return false;
  }
  if(!fs->rename("/meshmesh/history.next.jsonl", "/meshmesh/history.jsonl")) {
    if(!fs->exists("/meshmesh/history.jsonl") && fs->exists("/meshmesh/history.previous.jsonl")) fs->rename("/meshmesh/history.previous.jsonl", "/meshmesh/history.jsonl");
    return false;
  }
  fs->remove("/meshmesh/history.previous.jsonl");
  snapshotReady = false;
  return true;
}
uint32_t rowChecksum(uint32_t crc, const char* row, size_t length) {
  for(size_t i = 0; i < length; i++) {
    crc ^= uint8_t(row[i]);
    crc *= 16777619u;
  }
  crc ^= '\n';
  return crc * 16777619u;
}
uint32_t rowChecksum(uint32_t crc, const String& row) { return rowChecksum(crc, row.c_str(), row.length()); }
String historyRow(const MeshRadio& radio, const ChatMessage& m) {
  JsonDocument d;
  d["protocol"] = m.protocol;
  d["source"] = radio.idText(m.source);
  d["destination"] = radio.idText(m.destination);
  d["session"] = m.session;
  d["id"] = m.id;
  d["time"] = m.timestamp;
  d["name"] = m.name;
  d["text"] = m.text;
  d["outgoing"] = m.outgoing;
  d["status"] = int(m.status);
  if(m.route) {
    d["route"] = int(m.route);
    d["hops"] = m.hops;
    d["tries"] = m.tries;
  }
  MeshRadio::pathJson(d.as<JsonObject>(), m);
  String row;
  serializeJson(d, row);
  return row;
}
bool completedHistory(HistoryFs* fs) {
  File f = fs->open("/meshmesh/history.next.jsonl", FILE_READ);
  if(!f) return false;
  unsigned n = 0;
  uint32_t crc = 2166136261u;
  bool valid = false;
  std::unique_ptr<RowReader> reader(new(std::nothrow) RowReader(f));
  size_t length;
  JsonArena arena(RowArena);
  JsonDocument d(&arena);
  while(const char* row = reader ? reader->next(length) : nullptr) {
    d.clear();
    arena.reset();
    if(deserializeJson(d, row, length)) break;
    if(!d["mm_commit"].isUnbound()) {
      valid = reader->done() && d["mm_commit"].as<unsigned>() == n && d["crc"].as<uint32_t>() == crc;
      break;
    }
    if(d["source"].isUnbound() || ++n > 4 * MeshRadio::HistoryCap) break;
    crc = rowChecksum(crc, row, length);
  }
  f.close();
  return valid;
}
}
// Compaction: the whole history written anew to history.next.jsonl, one row per main-loop pass, then committed in
// place of the log. It writes the slots as they were ordered when it started (a copy of the order: rows given up
// meanwhile do not shift it); messages saved meanwhile go into both files; an explicit deletion starts it again.
namespace {
File next;
uint32_t nextCrc = 0, nextDeleted = 0;
unsigned nextIndex = 0, nextRows = 0, planCount = 0;
uint16_t* plan = nullptr;
bool writeNext(const String& row) {
  if(next.print(row) != row.length() || next.write(uint8_t('\n')) != 1) return false;
  nextCrc = rowChecksum(nextCrc, row);
  nextRows++;
  return true;
}
}
void MeshRadio::compactHistoryTick() {
  HistoryFs* fs = historyFs();
  if(!fs || !compactRequested) return;
  if(snapshotReady) {
    if(commitSnapshot(fs)) {
      compactRequested = false;
      logRows = nextRows;
    }
    return;
  }
  if(next && nextDeleted != historyDeleted) {
    next.close();
    fs->remove("/meshmesh/history.next.jsonl");
  }
  if(!next) {
#if defined(MM_UI_PREVIEW)
    if(!plan) plan = static_cast<uint16_t*>(malloc(sizeof(uint16_t) * HistoryCap));
#else
    if(!plan) plan = static_cast<uint16_t*>(heap_caps_malloc(sizeof(uint16_t) * HistoryCap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#endif
    if(!plan) return;
    next = fs->open("/meshmesh/history.next.jsonl", FILE_WRITE);
    if(!next) return;
    nextDeleted = historyDeleted;
    nextIndex = nextRows = 0;
    nextCrc = 2166136261u;
    planCount = historyCount;
    if(planCount) memcpy(plan, history.order, planCount * sizeof(uint16_t));
  }
  if(nextIndex < planCount) {
    if(!writeNext(historyRow(*this, history.slots[plan[nextIndex]]))) {
      next.close();
      fs->remove("/meshmesh/history.next.jsonl");
      return;
    }
    nextIndex++;
    return;
  }
  String end = "{\"mm_commit\":" + String(nextRows) + ",\"crc\":" + String(nextCrc) + "}";
  bool written = next.print(end) == end.length() && next.write(uint8_t('\n')) == 1;
  next.close();
  if(!written) {
    fs->remove("/meshmesh/history.next.jsonl");
    return;
  }
  snapshotReady = true;
  if(commitSnapshot(fs)) {
    compactRequested = false;
    logRows = nextRows;
  }
}
void MeshRadio::persist(const ChatMessage& m) {
  HistoryFs* fs = historyFs();
  if(!fs) return;
  if(snapshotReady && !commitSnapshot(fs)) return;
  File f = fs->open("/meshmesh/history.jsonl", FILE_APPEND);
  if(!f) {
    fs->mkdir("/meshmesh");
    f = fs->open("/meshmesh/history.jsonl", FILE_APPEND);
  }
  if(!f) return;
  // Bound the log: past a segment a compaction replaces it with the history as it is; only if that keeps failing
  // (four segments) is the oldest part set aside. Other apps' files are never touched.
  if(f.size() > historySegment || logBloated(historyCount)) compactRequested = true;
  if(f.size() > 4 * historySegment) {
    f.close();
    fs->remove("/meshmesh/history.previous.jsonl");
    fs->rename("/meshmesh/history.jsonl", "/meshmesh/history.previous.jsonl");
    f = fs->open("/meshmesh/history.jsonl", FILE_APPEND);
    if(!f) return;
  }
  String row = historyRow(*this, m);
  f.println(row);
  f.close();
  logRows++;
  if(next && !writeNext(row)) { // a compaction under way gets it too; failing, it starts again
    next.close();
    fs->remove("/meshmesh/history.next.jsonl");
  }
  historyGeneration++;
}
void MeshRadio::restoreHistory() {
  HistoryFs* fs = historyFs();
  if(!fs) return;
  bool recovered = completedHistory(fs);
  logRows = 0;
  for(const char* path : {"/meshmesh/history.previous.jsonl", "/meshmesh/history.jsonl", "/meshmesh/history.next.jsonl"}) {
    if(recovered ? strcmp(path, "/meshmesh/history.next.jsonl") != 0 : strcmp(path, "/meshmesh/history.next.jsonl") == 0) continue;
    File f = fs->open(path, FILE_READ);
    if(!f) continue;
    std::unique_ptr<RowReader> reader(new(std::nothrow) RowReader(f));
    size_t length;
    JsonArena arena(RowArena);
    JsonDocument d(&arena);
    while(const char* row = reader ? reader->next(length) : nullptr) {
      d.clear(); // frees what went to the heap; the arena's blocks go with reset()
      arena.reset();
      if(deserializeJson(d, row, length) || d["source"].isUnbound()) continue;
      logRows++;
      ChatMessage m;
      m.protocol = d["protocol"] | 1;
      m.source = strtoull(d["source"] | "0", nullptr, 16);
      const char* dest = d["destination"] | "ALL";
      m.destination = strcmp(dest, "ALL") == 0 ? wire::Broadcast : strtoull(dest, nullptr, 16);
      m.session = d["session"] | 0u;
      m.id = d["id"] | 0u;
      m.timestamp = d["time"] | 0u; // unsigned: "|0" reads an id above 2^31 as 0
      m.outgoing = d["outgoing"] | false;
      m.status = ChatMessage::Status(constrain(d["status"] | 0, 0, 4));
      m.route = ChatMessage::Route(constrain(d["route"] | 0, 0, 2));
      m.hops = d["hops"] | 255;
      m.tries = d["tries"] | 0;
      strlcpy(m.name, d["name"] | "?", sizeof(m.name));
      strlcpy(m.text, d["text"] | "", sizeof(m.text));
      pathRead(d.as<JsonObjectConst>(), m);
      bool found = false;
      for(int i = int(historyCount) - 1; i >= 0; i--) // a later row of the same message (its status) is usually recent
        if(history[i].id == m.id && history[i].source == m.source && history[i].session == m.session && history[i].protocol == m.protocol) {
          history[i].status = m.status;
          if(m.route) {
            history[i].route = m.route;
            history[i].hops = m.hops;
            history[i].tries = m.tries;
          }
          pathRead(d.as<JsonObjectConst>(), history[i]);
          if(m.timestamp >= 1735689600) history[i].timestamp = m.timestamp;
          found = true;
          break;
        }
      if(!found) addMessage(m, false);
    }
    f.close();
  }
  if(recovered) {
    snapshotReady = true;
    commitSnapshot(fs);
  }
  trimHistory();
  // Pending delivery belongs to the previous boot session and is not resumed.
  // Preserve confirmed deliveries and completed broadcasts; never invent an ACK.
  for(unsigned i = 0; i < historyCount; i++) {
    auto& m = history[i];
    if(m.outgoing && (m.status == ChatMessage::Queued ||
                      (m.status == ChatMessage::Sent && !channels::isChannel(m.destination)))) {
      m.status = ChatMessage::Failed;
      persist(m);
    }
  }
  if(logBloated(historyCount)) compactRequested = true; // mostly changes to the same messages: the next start reads less
}
