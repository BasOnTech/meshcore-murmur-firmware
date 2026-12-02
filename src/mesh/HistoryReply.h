#pragma once
#include "mesh/MeshRadio.h"
// An immutable snapshot of messages for the web page and the apps (one PSRAM block), sent as a JSON array in
// pieces: a caller advances only the bytes actually sent. The newest 128 messages and the newest of every older
// conversation (the chat list), with all of conversation `chat` too; only: that conversation alone.
class HistoryReply {
  ChatMessage* rows = nullptr;
  String row;
  unsigned count = 0, index = 0, offset = 0;
  enum Phase { Open,
               Record,
               Comma,
               Close,
               Newline,
               Done } phase = Done;
  bool valid = true;
  void release();

 public:
  ~HistoryReply() { release(); }
  bool begin(uint64_t chat = 0, bool only = false);
  unsigned size() const { return count; }
  const uint8_t* peek(size_t& size);
  void advance(size_t size);
  bool finished() const { return phase == Done; }
  bool okay() const { return valid; }
};
