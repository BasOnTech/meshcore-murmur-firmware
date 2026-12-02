#include "mesh/HistoryReply.h"
#include "mesh/HistoryJson.h"
#include <new>
#if !defined(MM_UI_PREVIEW)
#include <esp_heap_caps.h>
#endif
void HistoryReply::release() {
  for(unsigned i = 0; rows && i < count; i++) rows[i].~ChatMessage();
  free(rows);
  rows = nullptr;
}
bool HistoryReply::begin(uint64_t chat, bool only) {
  release();
  row = "";
  count = index = offset = 0;
  valid = true;
  phase = Done;
  const uint16_t* picked;
  unsigned n = meshRadio.historySelect(picked, chat, only && chat ? 0 : 128);
  if(n) {
#if defined(MM_UI_PREVIEW)
    rows = static_cast<ChatMessage*>(malloc(sizeof(ChatMessage) * n));
#else
    rows = static_cast<ChatMessage*>(heap_caps_malloc(sizeof(ChatMessage) * n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if(!rows) rows = static_cast<ChatMessage*>(malloc(sizeof(ChatMessage) * n));
#endif
    if(!rows) return false;
    for(unsigned i = 0; i < n; i++) new(&rows[i]) ChatMessage(meshRadio.history[picked[i]]);
  }
  count = n;
  phase = Open;
  return true;
}
const uint8_t* HistoryReply::peek(size_t& size) {
  static const uint8_t open = '[', comma = ',', close = ']', newline = '\n';
  size = 1;
  switch(phase) {
  case Open: return &open;
  case Comma: return &comma;
  case Close: return &close;
  case Newline: return &newline;
  case Record:
    if(!row.length()) {
      StaticJsonDocument<1024> d;
      historyJsonRecord(d, rows[index]);
      size_t bytes = measureJson(d);
      if(d.overflowed() || !row.reserve(bytes)) {
        valid = false;
        phase = Done;
        size = 0;
        return nullptr;
      }
      serializeJson(d, row);
      if(row.length() != bytes) {
        valid = false;
        phase = Done;
        size = 0;
        return nullptr;
      }
    }
    size = row.length() - offset;
    return reinterpret_cast<const uint8_t*>(row.c_str() + offset);
  case Done: size = 0; return nullptr;
  }
  size = 0;
  return nullptr;
}
void HistoryReply::advance(size_t size) {
  if(!size || phase == Done) return;
  if(phase == Record) {
    offset += size;
    if(offset < row.length()) return;
    row = "";
    offset = 0;
    index++;
    phase = index < count ? Comma : Close;
    return;
  }
  switch(phase) {
  case Open: phase = count ? Record : Close; break;
  case Comma: phase = Record; break;
  case Close: phase = Newline; break;
  case Newline: phase = Done; break;
  default: break;
  }
}
