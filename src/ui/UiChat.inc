// Chats (included by Ui.cpp): the conversation list and a chat with its composer; the read marks and drafts
// they use are in Ui.cpp (home, the status bar and the lock screen count unread messages too).
bool isRoom(uint64_t id) {
  Peer* p = id && !channels::isChannel(id) ? peerOf(id) : nullptr;
  return p && p->type == 3;
} // a MeshCore room server
bool messageLink(const ChatMessage& m, String& name, uint8_t key[16], String* region = nullptr);
void openLink(const ChatMessage& m);
bool privateChannel(const channels::Channel& c);
String chatLeftAction();
// One line a chat, as the home menu's rows: the avatar, the name, then on the right the pin, the last message's time
// and the unread count. Seven rows fit between the status bar and the footer.
const int threadTop = 24, threadRowsShown = 7;
void drawThreads() {
  threads();
  if(selected >= int(conversationCount)) selected = conversationCount - 1;
  int first = menuFirst(conversationCount, threadRowsShown);
  const int h = tileRowH - 1;
  for(int i = first; i < int(conversationCount) && i < first + threadRowsShown; i++) {
    uint64_t id = conversations[i];
    int y = threadTop + (i - first) * tileRowH, mid = y + h / 2;
    listRow(y, h, selected == i);
    target(8, y, 304, h, i);
    Peer* p = id ? peerOf(id) : nullptr;
    avatar(21, mid, 11, id, nameOf(id), p ? p->type : -1);
    if(!id) {
      text(40, mid + 5, t("Add a channel"), accent, card);
      continue;
    }
    const ChatMessage* last = nullptr;
    for(int j = meshRadio.historyCount - 1; j >= 0; j--)
      if(belongs(meshRadio.history[j], id)) {
        last = &meshRadio.history[j];
        break;
      }
    const channels::Channel* ch = meshRadio.channel(id);
    bool paused = ch && ch->policy.paused; // its row has no colour: a grey pause sign, count and name
    int right = 306;
    if(unsigned n = unread(id)) {
      String b = n > 99 ? "99+" : String(n);
      int w = max(18, measure(b, small) + 10);
      bool sel = inSelect(right - w / 2, mid);
      g().fillRoundRect(right - w, mid - 7, w, 14, radiusPill, paused ? surfaceCard : sel ? badgeOnSelect
                                                                                          : accent);
      SelectHold hold;
      textCenter(right - w / 2, mid + 3, b, paused ? textMuted : sel ? textPrimary
                                                                     : onFill,
                 small);
      right -= w + 6;
    }
    String when = last ? timeText(last->timestamp) : "";
    if(when.length()) {
      textRight(right, mid + 4, when, textMuted, small);
      right -= measure(when, small) + 6;
    }
    if(isPinned(id)) { // a thumbtack, as tall as the time's digits: cap, rim, needle
      int px = right - 2;
      g().fillRect(px - 1, mid - 3, 3, 3, iconMuted);
      g().drawFastHLine(px - 2, mid, 5, iconMuted);
      g().drawFastVLine(px, mid + 1, 3, iconMuted);
      right -= 8;
    }
    text(40, mid + 5, fit(nameOf(id), right - 40 - 4, card), paused && selected != i ? textMuted : textPrimary, card);
  }
  scrollbar(first, threadRowsShown, conversationCount, threadTop, threadRowsShown * tileRowH - 1);
  if(channels::isChannel(conversations[selected])) footer({{"OK", t("Open")}, {"<>", t("Channel")}, {"MNU", t("Menu")}});
  else footer({{"OK", t("Open")}, {"MNU", t("Menu")}, {tr("hold GPS"), t("Announce")}});
}
bool notRepeated(const ChatMessage& m) { return MeshRadio::notRepeated(m); }
void statusMark(int x, int y, const ChatMessage& m) {
  auto& d = g();
  if(notRepeated(m)) { // the failure mark in the warning colour: sent, but nothing heard back (perhaps out of range)
    d.fillCircle(x + 3, y - 4, 4, warn); // centred on the digits (y-7..y-1), like the ticks
    d.drawFastVLine(x + 3, y - 6, 3, onFill);
    d.drawPixel(x + 3, y - 2, onFill);
    return;
  }
  const uint16_t muted = onRow(graphicMuted, x, y - 4); // dark on a picked message's highlight
  switch(m.status) {
  case ChatMessage::Queued:
    d.drawCircle(x + 3, y - 4, 3, muted);
    d.drawFastVLine(x + 3, y - 6, 3, muted);
    d.drawFastHLine(x + 3, y - 4, 2, muted);
    break;
  case ChatMessage::Sent:
    d.drawLine(x, y - 3, x + 2, y - 1, muted);
    d.drawLine(x + 2, y - 1, x + 6, y - 6, muted);
    break;
  case ChatMessage::Delivered: { // in the ok colour: apart from the accent stripe that marks our own messages
    const uint16_t c = onRow(ok, x, y - 4);
    for(int k : {0, 4}) {
      d.drawLine(x + k, y - 3, x + k + 2, y - 1, c);
      d.drawLine(x + k + 2, y - 1, x + k + 6, y - 6, c);
    }
  } break;
  case ChatMessage::Failed:
    d.fillCircle(x + 3, y - 4, 4, bad);
    d.drawFastVLine(x + 3, y - 6, 3, graphicPrimary);
    d.drawPixel(x + 3, y - 2, graphicPrimary);
    break;
  default: break;
  }
}
// How far a message travelled, short for its header: "direct", "2 hops", "flood"; our channel posts get no ACK, so
// they show how many repeaters passed them on.
String hopText(const ChatMessage& m) {
  if(m.status == ChatMessage::Failed) return t("not confirmed");
  String s;
  if(m.outgoing && channels::isChannel(m.destination)) {
    if(m.heard) s = String(t("heard ")) + String(m.heard) + "×";
    else if(notRepeated(m)) s = t("no repeat");
  } else if(m.protocol == 2 && m.route != ChatMessage::RouteNone) {
    s = m.hops == 255 ? (m.route == ChatMessage::RouteDirect ? String(t("routed")) : String("flood")) : !m.hops ? String(t("direct"))
                                                                                                                : count(m.hops, "hop", "hops");
    if(m.outgoing && m.tries > 1) s += m.status == ChatMessage::Delivered ? String(t(" · try ")) + String(m.tries) : " " + String(m.tries) + "/3";
  }
  return s;
}
// A picked message (^v in a chat; OK opens its menu, MNU the chat's as always, UiChannels.inc). It is held by what it is, not by its
// place in the history, so a message arriving or the oldest one leaving does not move the pick to another message.
// Incoming messages all have id 0: the sender's timestamp (session) tells a repeated text from the same sender (a
// channel bot) apart, or ^ would land back on the newest copy and stop there.
struct PickMark {
  uint64_t source = 0;
  uint32_t id = 0, session = 0;
  bool outgoing = false;
  char text[sizeof(ChatMessage::text)] = {};
} pickMark;
bool sameMessage(const ChatMessage& m, const PickMark& k) { return m.source == k.source && m.id == k.id && m.session == k.session && m.outgoing == k.outgoing && !strcmp(m.text, k.text); }
void markMessage(const ChatMessage& m, PickMark& k) {
  k.source = m.source;
  k.id = m.id;
  k.session = m.session;
  k.outgoing = m.outgoing;
  strlcpy(k.text, m.text, sizeof k.text);
}
void pickMessage(const ChatMessage& m) {
  markMessage(m, pickMark);
  chatPicked = true;
  linkFocus = false;
}
// A chat opens at its oldest unread message (picked, at the top of the view), not at the newest; drawChat picks it once.
PickMark unreadMark;
bool unreadScroll = false;
void openAtUnread() {
  int i = firstUnread(recipient);
  unreadScroll = i >= 0;
  if(unreadScroll) markMessage(meshRadio.history[i], unreadMark);
}
bool hasLinkButton(const ChatMessage& m) {
  String name;
  uint8_t key[16];
  return messageLink(m, name, key);
}
const int linkButtonH = 20, linkButtonArea = linkButtonH + 5; // the button under a message with a channel link, and its gap
// The open chat's messages, oldest first, as history indices (the history holds 64).
int chatList(int* out) {
  int n = 0;
  for(unsigned i = 0; i < meshRadio.historyCount && n < 64; i++)
    if(belongs(meshRadio.history[i], recipient)) out[n++] = i;
  return n;
}
int pickedIn(const int* list, int total) {
  if(!chatPicked) return -1;
  for(int j = total - 1; j >= 0; j--)
    if(sameMessage(meshRadio.history[list[j]], pickMark)) return j;
  return -1;
}
ChatMessage* pickedMessage() {
  int list[64], total = chatList(list), j = pickedIn(list, total);
  return j < 0 ? nullptr : &meshRadio.history[list[j]];
}
void openMessageMenu(); // UiChannels.inc
// The lines of a message's text at a width, remembered by a hash of the text as shown and the width: placing the
// chat wrapped all its messages (up to 64) on every frame, not only those in view. Another text
// hashes differently, so nothing needs clearing.
unsigned bubbleRows(const ChatMessage& m, int px) {
  static struct {
    uint32_t key;
    uint8_t rows;
  } seen[128] = {};
  const String s = m.text;
  uint32_t h = 2166136261u ^ uint32_t(px);
  for(unsigned i = 0; i < s.length(); i++) h = (h ^ uint8_t(s[i])) * 16777619u;
  h |= 1; // 0 marks an empty slot
  auto& e = seen[(h ^ h >> 16) & 127];
  if(e.key == h) return e.rows;
  String lines[7];
  e.rows = wrap(s, lines, 7, px);
  e.key = h;
  return e.rows;
}
void drawChat() {
  auto& d = g();
  Peer* p = peerOf(recipient);
  const channels::Channel* ch = meshRadio.channel(recipient);
  String sub = channels::isChannel(recipient) ? (ch && !channels::isPublic(ch->secret) && !channels::isHashtag(*ch) ? t("Private channel · senders unverified · no ACK") : t("Open channel · senders unverified · no ACK")) : p && p->type == 3 ? typeText(p->type) + " · " + (remote::find(p->id) && remote::find(p->id)->login == remote::Done ? t("logged in") : t("log in: node card > Server"))
                                                                                                                                                                                                                            : p                 ? typeText(p->type) + " · " + pathText(*p) + (p->heard ? " · " + ago(millis() - p->seen) : String())
                                                                                                                                                                                                                                                : t("Not in contacts");
  // The composer grows with its text up to composerRows rows, then scrolls; a line break at the end opens an empty row.
  const unsigned composerRows = 6, wrapRows = 24;
  String rows[wrapRows];
  unsigned inputRows = wrap(composer, rows, wrapRows, 276);
  if(inputRows < wrapRows && (!inputRows || composer.endsWith("\n"))) inputRows++;
  unsigned shown = min(inputRows, composerRows);
  int boxH = shown * 13 + 11, boxY = 216 - boxH;
  int indices[64], total = chatList(indices);
  // Full-width messages: a header (author left; hops, ticks and time right) over the text, a rule between them;
  // ours are marked by an accent stripe. They scroll by pixels: chatOffset is how far the view is above the newest.
  const int top = 41, textX = 10, right = 312, pitch = 15, gap = 7; // pitch: the body's line height, 2 px over the font for legibility
  // Merge messages (config.mergeMessages): a message right after one of the same sender, within 5 minutes of it,
  // continues it, without a header or a rule and close under it; our own keeps its ticks at the end of its first
  // line. A message without a clock time compares its second of this boot; a gap that cannot be told is not merged.
  const int mergedGap = 2;
  bool cont[64] = {};
  auto close = [](const ChatMessage& a, const ChatMessage& b) {
    if(a.timestamp && b.timestamp) return (a.timestamp > b.timestamp ? a.timestamp - b.timestamp : b.timestamp - a.timestamp) <= 300;
    if(!a.timestamp && !b.timestamp && a.uptime && b.uptime) return (a.uptime > b.uptime ? a.uptime - b.uptime : b.uptime - a.uptime) <= 300;
    return false;
  };
  auto sameSender = [&](const ChatMessage& a, const ChatMessage& b) { return a.outgoing == b.outgoing && (a.outgoing || (a.source == b.source && !strcmp(a.name, b.name))) && close(a, b); };
  auto textWidth = [&](int j) { return right - textX - (cont[j] && meshRadio.history[indices[j]].outgoing ? 16 : 0); };
  // A day pill ("Today", "Yesterday", a date) above the first message of each day; it ends a merge.
  const int dayH = 24; // the pill (14 px) sits 6 px under the gap above and 4 px over its first message
  bool newDay[64] = {}, button[64] = {};
  int heights[64], content = 0;
  for(int j = 0; j < total; j++) {
    long day = dayNumber(meshRadio.history[indices[j]].timestamp);
    newDay[j] = day >= 0 && (!j || dayNumber(meshRadio.history[indices[j - 1]].timestamp) != day);
    cont[j] = !newDay[j] && config.mergeMessages && j && sameSender(meshRadio.history[indices[j]], meshRadio.history[indices[j - 1]]);
    button[j] = hasLinkButton(meshRadio.history[indices[j]]);
    heights[j] = (newDay[j] ? dayH : 0) + (cont[j] ? 0 : 11) + bubbleRows(meshRadio.history[indices[j]], textWidth(j)) * pitch + (button[j] ? linkButtonArea : 0);
    content += heights[j] + (j ? (cont[j] ? mergedGap : gap) : 0);
  }
  int floor = boxY - 5, view = floor - top - 8, range = max(0, content - view); // 4 px clear of the bars at either end
  // Unread messages that do not all fit: the oldest of them is picked, so the view starts there and ^v go on from it
  // (the view only moves with the pick).
  if(unreadScroll) {
    unreadScroll = false;
    int below = 0; // from the newest message's bottom to the unread one's
    for(int j = total - 1; j >= 0; j--) {
      if(sameMessage(meshRadio.history[indices[j]], unreadMark)) {
        if(below + heights[j] > view) pickMessage(meshRadio.history[indices[j]]);
        break;
      }
      below += heights[j] + (cont[j] ? mergedGap : gap);
    }
  }
  // The view follows the picked message: all of it in view, its top if it is taller than the view.
  int pick = pickedIn(indices, total);
  if(chatPicked && pick < 0) chatPicked = false; // erased, or gone from the history
  if(pick >= 0) {
    int below = 0; // from the newest message's bottom to the picked one's
    for(int j = total - 1; j > pick; j--) below += heights[j] + (cont[j] ? mergedGap : gap);
    chatOffset = max(min(chatOffset, below), below + heights[pick] - view);
    if(linkFocus && !button[pick]) linkFocus = false;
    if(linkFocus) chatOffset = min(chatOffset, below); // the button, at the message's end
  }
  chatOffset = constrain(chatOffset, 0, range);
  int bottom = floor - 4 + chatOffset;
  bool group = channels::isChannel(recipient) || isRoom(recipient); // a channel or room post names its author
  // The picked message is highlighted as a list's selected row (surfaceSelect, its text turned dark by onRow); the
  // mapping ends with that message, so nothing drawn later over its area (the bars) turns dark.
  auto pickRow = [&](int y, int h) {
    if(!linkFocus) selectRow(2, y - 3, 316, h + 5, radiusRowCompact);
  };
  // Join or open the channel a message links to; ^v stops on the button and on the message apart.
  auto linkButton = [&](int j, int y) {
    auto& m = meshRadio.history[indices[j]];
    channels::Channel c;
    String name;
    if(!messageLink(m, name, c.secret)) return;
    strlcpy(c.name, name.c_str(), sizeof c.name);
    bool in = meshRadio.channel(channels::idOf(c.secret)), focus = j == pick && linkFocus;
    String label = fit((in ? t("Open ") : t("Join ")) + name, 260, bold);
    int w = measure(label, bold) + 36;
    selRow.on = false;
    if(focus) selectRow(textX, y, w, linkButtonH, radiusRowCompact);
    else {
      panel(textX, y, w, linkButtonH, surfaceCard, radiusRowCompact);
      d.drawRoundRect(textX, y, w, linkButtonH, radiusRowCompact, accent);
    }
    icon(privateChannel(c) ? IcLock : IcHash, textX + 14, y + linkButtonH / 2, 6, accent, focus ? surfaceSelect : surfaceCard);
    text(textX + 26, y + 14, label, accent, bold);
    selRow.on = false;
    if(y >= top && y + linkButtonH <= floor) target(textX, y, w, linkButtonH, j);
  };
  for(int j = total - 1; j >= 0 && bottom > 21; j--) {
    selRow.on = false;
    int h = heights[j], y = bottom - h, hy = y + 8;
    bottom = y - (cont[j] ? mergedGap : gap);
    if(y > floor) continue; // under the composer
    auto& m = meshRadio.history[indices[j]];
    if(newDay[j]) {
      // A pill rather than a rule: rules already part the messages, the pill heads the day under it.
      String day = dayText(m.timestamp);
      int w = measure(day, small) + 16;
      d.fillRoundRect(160 - w / 2, y + 6, w, 14, 7, surfaceCard); // round ends: half its height
      d.drawRoundRect(160 - w / 2, y + 6, w, 14, 7, border);
      textCenter(160, y + 16, day, textMuted, small);
      y += dayH;
      h -= dayH;
      hy = y + 8;
    }
    String lines[7];
    unsigned n = wrap(m.text, lines, 7, textWidth(j));
    int body = h - (button[j] ? linkButtonArea : 0); // the message without its button
    if(cont[j]) { // no header: the text from the top, our ticks beside its first line
      if(j == pick) pickRow(y, body);
      if(j != total - 1 && !cont[j + 1] && !newDay[j + 1]) d.drawFastHLine(4, y + h + 3, right - 4, gridLine); // a day line parts them itself
      if(m.outgoing) {
        d.fillRoundRect(4, y - mergedGap, 2, h + mergedGap, radiusStripe, onRow(accent, 4, y)); // the stripe runs on from the one above
        statusMark(right - 10, y + 12, m);
      }
      for(unsigned k = 0; k < n; k++) text(textX, y + 12 + k * pitch, lines[k]);
      if(button[j]) linkButton(j, y + h - linkButtonH);
      continue;
    }
    String when = hourText(m.timestamp), state = hopText(m); // the day is on the day line
    int metaW = measure(when, small) + (m.outgoing ? 14 : 0) + (state.length() ? measure(state, small) + 4 : 0);
    if(j == pick) pickRow(y, body);
    if(j != total - 1 && !cont[j + 1] && !newDay[j + 1]) d.drawFastHLine(4, y + h + 3, right - 4, gridLine); // a day line parts them itself
    if(m.outgoing) d.fillRoundRect(4, y, 2, h, radiusStripe, onRow(accent, 4, y));
    String name = m.outgoing ? String(t("You")) : group && m.name[0] ? String(m.name)
                                                                     : nameOf(recipient);
    text(textX, hy, fit(name, right - textX - metaW - 8, small), m.outgoing ? accent : authorHues[(m.source ^ m.source >> 17 ^ m.source >> 41) % 8], small);
    int mx = right;
    textRight(mx, hy, when, textMuted, small);
    mx -= measure(when, small) + 4;
    if(m.outgoing) {
      statusMark(mx - 10, hy, m);
      mx -= 14;
    }
    if(state.length()) textRight(mx, hy, state, m.status == ChatMessage::Failed ? bad : notRepeated(m) ? warn
                                                                                                       : textSubtle,
                                 small);
    for(unsigned k = 0; k < n; k++) text(textX, hy + 15 + k * pitch, lines[k]);
    if(button[j]) linkButton(j, y + h - linkButtonH);
  }
  selRow.on = false;
  // The subtitle and the composer sit on bars of their own; messages scrolled past the edges go under them (the status
  // bar is drawn over the page).
  d.fillRect(0, 21, 320, top - 21, surfaceSubbar);
  d.fillRect(0, floor, 320, 240 - floor, surfaceSubbar);
  d.drawFastHLine(0, top - 1, 320, surfaceBar); // a dark edge towards the messages
  d.drawFastHLine(0, floor, 320, surfaceBar);
  bool paused = ch && ch->policy.paused;
  text(8, 33, paused ? fit(t("Paused: new messages are not kept"), 270, small) : fit(sub, 270, small), paused ? warn : textMuted, small);
  scrollbar(range - chatOffset, view, content, top, floor - top);
  if(!total) {
    icon(ch && !channels::isPublic(ch->secret) && !channels::isHashtag(*ch) ? IcLock : channels::isChannel(recipient) ? IcHash
                                                                                                                      : IcChat,
         160, 86, 14, iconSubtle);
    textCenter(160, 124, t("No messages yet"), textMuted);
    textCenter(160, 142, t("Type and press OK to send"), textSubtle, small);
  }
  panel(8, boxY, 304, boxH, surfaceCard, radiusField);
  d.drawRoundRect(8, boxY, 304, boxH, radiusField, composer.length() ? accent : border);
  if(composer.length()) {
    unsigned row = 0, bytes = 0;
    caretSpot(composer, rows, inputRows, composerCaret.at(composer), row, bytes);
    unsigned firstRow = min(inputRows - shown, row); // the end, or the row with the cursor
    for(unsigned i = firstRow; i < firstRow + shown; i++) text(14, boxY + 14 + (i - firstRow) * 13, rows[i], textPrimary);
    caretBar(14 + measure(rows[row].substring(0, bytes)), boxY + 4 + int(row - firstRow) * 13, composerCaret.at(composer) == composer.length());
  } else {
    d.fillRect(14, boxY + 5, 2, 12, accent);
    bool readOnly = remote::readOnly(recipient); // a room that lets us read only ignores our posts
    text(20, boxY + 15, readOnly ? fit(t("Read only: MNU > Room password to post"), 230) : String(t("Message...")), readOnly ? warn : textSubtle);
  }
  unsigned used = composer.length(), limit = meshRadio.messageLimit(recipient);
  String counter = String(used) + "/" + String(limit);
  textRight(306, boxY + boxH - 3, counter, used * 10 >= limit * 9 ? (used >= limit ? bad : warn) : textSubtle, small);
  String left = chatPicked || !composer.length() ? chatLeftAction() : String(); // in text < moves the cursor
  String linked;
  uint8_t linkKey[16];
  if(pick >= 0 && linkFocus && messageLink(meshRadio.history[indices[pick]], linked, linkKey)) footer({{"OK", meshRadio.channel(channels::idOf(linkKey)) ? t("Open") : t("Join")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(chatPicked && left == t("Reply")) footer({{"OK", t("Options")}, {"<", left}, {"MNU", t("Settings")}, {"BACK", t("Back")}});
  else if(chatPicked) footer({{"OK", t("Options")}, {"^v", t("Select")}, {"MNU", t("Settings")}, {"BACK", t("Back")}});
  else if(left.length()) footer({{"OK", t("Send")}, {"<", left}, {"BACK", t("Back")}});
  else footer({{"OK", t("Send")}, {"CTRL", t("New line")}, {"MNU", t("Settings")}, {"BACK", t("Back")}});
}
void openChannelInfo(uint64_t id, Page from); // UiChannels.inc
void chatLeft(); // UiChannels.inc
void channelPauseToggle(const channels::Channel& c); // UiChannels.inc
// Chats: <> on a channel opens its card, OK the conversation (or "add a channel").
bool threadsKey(int key) {
  if(key == KeyLeft || key == KeyRight) {
    threads();
    if(selected < int(conversationCount) && channels::isChannel(conversations[selected])) openChannelInfo(conversations[selected], Threads);
    return true;
  }
  if(key != Enter && key != KeyHold) return false;
  threads();
  if(!conversations[selected]) {
    change(ChannelAdd);
    return true;
  }
  recipient = conversations[selected];
  chatReturn = Threads;
  composer = "";
  change(Chat);
  return true;
}
// The Chats menu (MNU on Chats), drawn like the Nodes menu: for the highlighted chat, mark it unread (or read) and
// pin it to the top of the list (or unpin it); a chat with a user can be renamed on this board, and a renamed one
// shows its original name again; for the whole list, mark everything read. BACK, and every action, return to the
// highlighted chat (where pinning moved it).
enum ThreadsMenuRow { ThreadsUnread,
                      ThreadsPin,
                      ThreadsPause,
                      ThreadsRename,
                      ThreadsOriginal,
                      ThreadsReadAll };
uint64_t threadsMenuChat = 0; // the highlighted chat; 0: "Add a channel"
bool renamable(uint64_t id) { return id && !channels::isChannel(id) && !isRoom(id); }
int threadsMenuList(ThreadsMenuRow* out) {
  int n = 0;
  if(threadsMenuChat) {
    out[n++] = ThreadsUnread;
    out[n++] = ThreadsPin;
    if(meshRadio.channel(threadsMenuChat)) out[n++] = ThreadsPause;
    if(renamable(threadsMenuChat)) {
      out[n++] = ThreadsRename;
      if(aliasOf(threadsMenuChat)) out[n++] = ThreadsOriginal;
    }
  }
  out[n++] = ThreadsReadAll;
  return n;
}
int threadsMenuRows() {
  ThreadsMenuRow rows[5];
  return threadsMenuList(rows);
}
ThreadsMenuRow threadsMenuRow(int i) {
  ThreadsMenuRow rows[5];
  int n = threadsMenuList(rows);
  return rows[constrain(i, 0, n - 1)];
}
void openThreadsMenu() {
  threads();
  threadsMenuChat = selected >= 0 && selected < int(conversationCount) ? conversations[selected] : 0;
  change(ThreadsMenu);
}
void closeThreadsMenu() {
  change(Threads, true);
  threads();
  for(unsigned i = 0; i < conversationCount; i++)
    if(conversations[i] == threadsMenuChat) selected = i;
}
void drawThreadsMenu() {
  int rows = threadsMenuRows();
  selected = constrain(selected, 0, rows - 1);
  unsigned all = unreadTotal(), mine = threadsMenuChat ? unread(threadsMenuChat) : 0;
  bool pin = threadsMenuChat && isPinned(threadsMenuChat);
  const channels::Channel* ch = meshRadio.channel(threadsMenuChat);
  bool paused = ch && ch->policy.paused;
  String name = threadsMenuChat ? nameOf(threadsMenuChat) : String();
  for(int k = 0; k < rows; k++) {
    ThreadsMenuRow row = threadsMenuRow(k);
    int y = 25 + k * 25;
    bool focus = selected == k;
    target(8, y, 304, 23, k);
    listRow(y, 23, focus);
    if(row == ThreadsReadAll) {
      text(24, y + 16, t("Mark all as read"), all ? (focus ? textPrimary : textMuted) : textSubtle);
      textRight(300, y + 16, all ? String(all) : String(t("None unread")), all ? accent : textSubtle, all ? bold : small);
      continue;
    }
    String label = row == ThreadsPin        ? (pin ? t("Unpin") : t("Pin to top"))
                   : row == ThreadsPause    ? (paused ? t("Resume channel") : t("Pause channel"))
                   : row == ThreadsRename   ? t("Rename")
                   : row == ThreadsOriginal ? t("Revert to original name")
                   : mine                   ? t("Mark as read")
                                            : t("Mark as unread");
    String right = row == ThreadsOriginal ? advertisedName(threadsMenuChat) : name;
    text(24, y + 16, label, focus ? textPrimary : textMuted);
    textRight(300, y + 16, fit(right, 290 - 24 - measure(label), small), textSubtle, small);
  }
  ThreadsMenuRow row = threadsMenuRow(selected);
  String hint = row == ThreadsReadAll    ? t("Clears the unread counts of every chat and channel")
                : row == ThreadsPin      ? (pin ? t("Back to its place by the newest message") : t("Pinned chats stay above the others, up to 8"))
                : row == ThreadsPause    ? (paused ? t("New messages are kept again") : t("Stays in Chats; new messages are not kept"))
                : row == ThreadsRename   ? t("A name of your own, on this board only")
                : row == ThreadsOriginal ? t("Back to the name the node gives itself")
                : mine                   ? t("Clears this chat's unread count")
                                         : t("Its newest message counts as unread again");
  text(10, 207, fit(hint, 300, small), textSubtle, small);
  String action = row == ThreadsReadAll    ? t("Mark read")
                  : row == ThreadsPin      ? (pin ? t("Unpin") : t("Pin"))
                  : row == ThreadsPause    ? (paused ? t("Resume") : t("Pause"))
                  : row == ThreadsRename   ? t("Rename")
                  : row == ThreadsOriginal ? t("Revert")
                  : mine                   ? t("Mark read")
                                           : t("Mark unread");
  footer({{"OK", action}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
void threadsMenuStatus(JsonDocument& d) {
  ThreadsMenuRow row = threadsMenuRow(selected);
  d["unread"] = unreadTotal();
  d["menu_row"] = row == ThreadsReadAll    ? "read_all"
                  : row == ThreadsPin      ? "pin"
                  : row == ThreadsPause    ? "pause"
                  : row == ThreadsRename   ? "rename"
                  : row == ThreadsOriginal ? "original"
                                           : "unread";
  if(threadsMenuChat) {
    d["chat_unread"] = unread(threadsMenuChat);
    d["pinned"] = isPinned(threadsMenuChat);
    if(const channels::Channel* c = meshRadio.channel(threadsMenuChat)) d["paused"] = bool(c->policy.paused);
    d["chat_name"] = nameOf(threadsMenuChat);
    if(aliasOf(threadsMenuChat)) d["original_name"] = advertisedName(threadsMenuChat);
  }
}
void threadsMenuKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, threadsMenuRows(), key);
    return;
  }
  if(key != Enter && key != KeyHold) return;
  ThreadsMenuRow row = threadsMenuRow(selected);
  if(row == ThreadsRename) { // the editor over the menu; threadsRenameSave() closes both
    edit = nameOf(threadsMenuChat);
    editing = true;
    return;
  }
  if(row == ThreadsOriginal) {
    bool saved = setAlias(threadsMenuChat, "") == 1;
    notice(saved ? t("Reverted to original name") : t("Not saved: kept until restart"), saved ? ok : warn);
    closeThreadsMenu();
    return;
  }
  if(row == ThreadsPause) {
    if(const channels::Channel* c = meshRadio.channel(threadsMenuChat)) channelPauseToggle(*c);
    closeThreadsMenu();
    return;
  }
  if(row == ThreadsPin) {
    bool was = isPinned(threadsMenuChat);
    int done = togglePin(threadsMenuChat);
    if(!done) {
      notice(t("Up to 8 pinned chats: unpin one first"), warn);
      return;
    }
    if(done == 2) notice(t("Not saved: kept until restart"), warn);
    else notice(was ? t("Unpinned") : t("Pinned to top"), ok);
  } else if(row == ThreadsUnread && unread(threadsMenuChat)) {
    if(markSeen(threadsMenuChat)) storeMarks(&threadsMenuChat, 1);
    notice(t("Marked read"), ok);
  } else if(row == ThreadsUnread) {
    if(!markUnread(threadsMenuChat)) {
      notice(t("Nothing received in this chat"), graphicMuted);
      return;
    }
    notice(t("Marked unread"), ok);
  } else {
    unsigned n = markAllRead();
    notice(n ? t("Marked read: ") + count(n, "message", "messages") : String(t("Nothing unread")), n ? ok : graphicMuted);
  }
  closeThreadsMenu();
}
// OK in the Rename editor: an empty name or the original one drops the chat's own name.
void threadsRenameSave() {
  if(!wire::validUtf8((const uint8_t*)edit.c_str(), edit.length())) {
    notice(t("Name: 1-24 UTF-8 bytes"), bad);
    return;
  }
  int done = setAlias(threadsMenuChat, edit);
  if(!done) {
    notice(t("Up to 16 renamed chats: restore one first"), warn);
    return;
  }
  editing = false;
  if(done == 2) notice(t("Not saved: kept until restart"), warn);
  else notice(aliasOf(threadsMenuChat) ? t("Renamed") : t("Reverted to original name"), ok);
  closeThreadsMenu();
}
// A chat takes every key that reaches it: OK sends, ^v pick a message (^ from the composer the newest, then older
// ones; v past the newest back to the composer) and OK opens the picked one's menu (MNU the chat's), > on an empty composer
// opens the quick replies, < replies to a picked post by someone else in a channel or room, else pastes the copied message;
// in typed text < and > move the cursor and CTRL breaks the line (uiKey() passes it on as '\n'); letters go in at the
// cursor and let go of the pick.
bool chatTyping() { return page == Chat && composer.length() && !chatPicked; }
void chatTap(int j) { // a tap on the button under a message
  int list[64], total = chatList(list);
  if(j < 0 || j >= total) return;
  pickMessage(meshRadio.history[list[j]]);
  linkFocus = true;
  openLink(meshRadio.history[list[j]]);
  dirty = true;
}
void chatKey(int key) {
  if(key == KeyUp || key == KeyDown) {
    int list[64], total = chatList(list), j = pickedIn(list, total);
    if(!total) return;
    int s = listStep(key, total); // quick presses skip messages, as in every list
    auto button = [&](int k) { return hasLinkButton(meshRadio.history[list[k]]); };
    if(key == KeyUp && j >= 0 && (linkFocus || !j)) { // from a message's button to the message
      linkFocus = false;
      return;
    }
    if(key == KeyDown && j >= 0 && !linkFocus && button(j)) { // and down to it again
      linkFocus = true;
      return;
    }
    if(key == KeyUp) j = j < 0 ? total - 1 : max(0, j - s);
    else if(j < 0) return;
    else if(j == total - 1) {
      chatPicked = false;
      chatOffset = 0;
      return;
    } else j = min(total - 1, j + s);
    pickMessage(meshRadio.history[list[j]]);
    linkFocus = key == KeyUp && button(j); // from below one meets the button first
    return;
  }
  if(key == Enter && chatPicked && linkFocus) {
    if(const ChatMessage* m = pickedMessage()) openLink(*m);
    return;
  }
  if(key == Enter && chatPicked) {
    openMessageMenu();
    return;
  }
  if(key == Erase || (key >= 32 && key < 127)) chatPicked = false;
  if(key == Enter) {
    if(meshRadio.sendMessage(composer, recipient)) {
      composer = "";
      chatOffset = 0;
      notice(t("Message queued"));
    } else notice(t("Cannot send: empty, full queue or radio"), bad);
    return;
  }
  if(key == Erase) {
    caretErase(composer, composerCaret);
    return;
  }
  if(key == KeyRight) {
    if(!composer.length()) {
      quickReplyTo = recipient;
      quickTargets = false;
      change(QuickView);
    } else caretMove(composer, composerCaret, true);
    return;
  }
  if(key == KeyLeft) { // a picked message's reply, or with nothing typed the chat's action; in text the cursor
    if(chatPicked || !composer.length()) chatLeft();
    else caretMove(composer, composerCaret, false);
    return;
  }
  if(key == '\n' || (key >= 32 && key < 127)) {
    String ch = String(char(key));
    if(composer.length() + ch.length() <= meshRadio.messageLimit(recipient)) caretInsert(composer, composerCaret, ch);
    else notice(t("UTF-8 byte limit: ") + String(meshRadio.messageLimit(recipient)), warn);
  }
}
