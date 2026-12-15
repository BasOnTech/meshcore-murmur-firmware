#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include <time.h>
#include <new>
#include <utility>
#if !defined(MM_UI_PREVIEW)
#include <esp_heap_caps.h>
#endif
static uint32_t upSeconds() { return uint32_t(millis() / 1000) + 1; }
namespace {
// What one conversation keeps: a channel's device limit, 16 for an automatic low-priority channel, otherwise
// HistoryPerChat.
unsigned retainedLimit(const MeshRadio& radio, uint64_t conversation) {
  auto* c = radio.channel(conversation);
  unsigned n = c ? (c->policy.deviceLimit ? c->policy.deviceLimit : c->policy.priority == 0 ? 16
                                                                                            : MeshRadio::HistoryPerChat)
                 : MeshRadio::HistoryPerChat;
  return n < MeshRadio::HistoryPerChat ? n : MeshRadio::HistoryPerChat;
}
void* bigAlloc(size_t size) {
#if defined(MM_UI_PREVIEW)
  return malloc(size);
#else
  void* p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(size);
#endif
}
}
bool MeshRadio::notRepeated(const ChatMessage& m) {
  if(!m.outgoing || !channels::isChannel(m.destination) || m.status != ChatMessage::Sent || m.heard) return false;
  uint32_t now = time(nullptr);
  if(m.timestamp && clockSet()) return now < m.timestamp || now - m.timestamp >= 30;
  return !m.uptime || upSeconds() - m.uptime >= 30; // read back from storage (no age in this boot): old
}
uint64_t MeshRadio::conversationOf(const ChatMessage& m) const { return channels::isChannel(m.destination) || m.outgoing ? m.destination : m.source; }
bool MeshRadio::historyReady() {
  if(history.slots) return true;
  auto* slots = static_cast<ChatMessage*>(bigAlloc(sizeof(ChatMessage) * HistoryCap));
  auto* order = static_cast<uint16_t*>(bigAlloc(sizeof(uint16_t) * HistoryCap));
  auto* spare = static_cast<uint16_t*>(bigAlloc(sizeof(uint16_t) * HistoryCap));
  auto* picked = static_cast<uint16_t*>(bigAlloc(sizeof(uint16_t) * HistoryCap));
  auto* take = static_cast<uint8_t*>(bigAlloc(HistoryCap));
  auto* chats = static_cast<HistoryChat*>(bigAlloc(sizeof(HistoryChat) * HistoryChats));
  if(!slots || !order || !spare || !picked || !take || !chats) {
    for(void* p : {(void*)slots, (void*)order, (void*)spare, (void*)picked, (void*)take, (void*)chats}) free(p);
    return false;
  }
  historyPicked = picked;
  historyTake = take;
  historyChats = chats;
  for(unsigned i = 0; i < HistoryCap; i++) {
    new(&slots[i]) ChatMessage();
    spare[i] = uint16_t(HistoryCap - 1 - i); // slot 0 is handed out first
  }
  history.slots = slots;
  history.order = order;
  historyFree = spare;
  historyFreeCount = HistoryCap;
  return true;
}
ChatMessage* MeshRadio::historyPush() {
  if(!historyReady() || !historyFreeCount || historyCount >= HistoryCap) return nullptr;
  uint16_t slot = historyFree[--historyFreeCount];
  history.slots[slot] = ChatMessage();
  history.order[historyCount++] = slot;
  historyGeneration++;
  return &history.slots[slot];
}
void MeshRadio::historyClear() {
  while(historyCount) historyErase(historyCount - 1, false);
}
bool MeshRadio::historyProtected(const ChatMessage& m) const {
  for(const auto& p : pending)
    if(p.active && !p.message.game && p.message.source == m.source && p.message.session == m.session && p.message.id == m.id) return true;
  return false;
}
void MeshRadio::historyErase(unsigned index, bool compact) {
  if(index >= historyCount) return;
  historyFree[historyFreeCount++] = history.order[index];
  memmove(history.order + index, history.order + index + 1, (historyCount - index - 1) * sizeof(uint16_t));
  historyCount--;
  historyGeneration++;
  if(compact) compactRequested = true;
}
unsigned MeshRadio::eraseHistory(bool (*match)(const ChatMessage&, uint64_t), uint64_t id) {
  unsigned n = 0;
  for(unsigned i = 0; i < historyCount;)
    if(match(history[i], id) && !historyProtected(history[i])) {
      historyErase(i);
      n++;
    } else i++;
  if(n) {
    historyDeleted++;
    dirty = true;
  }
  return n;
}
// After a policy change and on start: every conversation down to its limit, its oldest rows first. One pass from
// the newest counts each conversation's rows (a small table: the conversations on the board).
void MeshRadio::trimHistory() {
  if(!historyReady()) return;
  HistoryChat* seen = historyChats;
  unsigned conversations = 0, removed = 0;
  for(int i = int(historyCount) - 1; i >= 0; i--) {
    uint64_t id = conversationOf(history[i]);
    HistoryChat* s = nullptr;
    for(unsigned k = 0; k < conversations && !s; k++)
      if(seen[k].id == id) s = &seen[k];
    if(!s) {
      if(conversations >= HistoryChats) continue; // more conversations than contacts: left as they are
      s = &seen[conversations++];
      *s = {id, 0, uint16_t(retainedLimit(*this, id))};
    }
    if(++s->rows > s->limit && !historyProtected(history[i])) {
      historyErase(unsigned(i), false);
      removed++;
    }
  }
  // The stored history is rewritten only when rows went (a lowered limit): on start nothing usually does, the
  // limits already applied while the log was read, and a full rewrite per boot would only wear the card.
  if(removed) {
    compactRequested = true;
    dirty = true;
  }
}
void MeshRadio::addMessage(const ChatMessage& m, bool save) {
  if(save && !m.outgoing && !m.game) received++;
  if(!m.game) onair::learn(m.text);
  if(!historyReady()) return;
  uint64_t chat = conversationOf(m);
  // Its own conversation first: at its limit the oldest message that is not being sent makes room.
  unsigned rows = 0, own = HistoryCap;
  for(unsigned i = 0; i < historyCount; i++)
    if(conversationOf(history[i]) == chat) {
      rows++;
      if(own == HistoryCap && !historyProtected(history[i])) own = i;
    }
  if(rows >= retainedLimit(*this, chat)) {
    if(own == HistoryCap) return;
    historyErase(own, false);
  }
  // The board's room full: the oldest message of a direct chat (the quietest one gives up first); a channel only
  // when no direct chat has any, and never this conversation.
  if(historyCount >= HistoryCap) {
    unsigned victim = HistoryCap;
    for(unsigned pass = 0; pass < 2 && victim == HistoryCap; pass++)
      for(unsigned i = 0; i < historyCount; i++) {
        const ChatMessage& h = history[i];
        uint64_t other = conversationOf(h);
        if(other == chat || historyProtected(h) || (pass == 0 && channels::isChannel(other))) continue;
        victim = i;
        break;
      }
    if(victim == HistoryCap) return;
    historyErase(victim, false);
  }
  ChatMessage* added = historyPush();
  if(!added) return;
  *added = m;
  if(save && !clockSet()) {
    added->timestamp = 0;
    added->uptime = upSeconds();
    unstamped++;
  }
  if(save) persist(*added);
  dirty = true;
}
unsigned MeshRadio::historySelect(const uint16_t*& out, uint64_t chat, unsigned recent) {
  out = historyPicked;
  if(!historyReady()) return 0;
  uint8_t* take = historyTake;
  HistoryChat* known = historyChats;
  unsigned from = historyCount > recent ? historyCount - recent : 0, knownCount = 0;
  auto remember = [&](uint64_t id) {
    for(unsigned k = 0; k < knownCount; k++)
      if(known[k].id == id) return false;
    if(knownCount < HistoryChats) known[knownCount++].id = id;
    return true;
  };
  for(int i = int(historyCount) - 1; i >= 0; i--) {
    uint64_t id = conversationOf(history[i]);
    bool newest = remember(id); // the first seen from the end is that conversation's newest
    take[i] = (chat && id == chat) || (recent && (unsigned(i) >= from || newest));
  }
  unsigned n = 0;
  for(unsigned i = 0; i < historyCount; i++)
    if(take[i]) historyPicked[n++] = uint16_t(i);
  return n;
}
