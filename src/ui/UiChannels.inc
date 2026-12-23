// Group channels on the 320x240 screen (included by Ui.cpp): joining by hashtag, by name and key,
// creating a private one, joining one heard on air or invited to, and a channel card with its QR code.
Page infoReturn = Threads;
enum AddStep { AddNone,
               AddTag,
               AddName,
               AddKey,
               AddCreate,
               AddTry } addStep = AddNone; // AddTry: the name of an unknown channel heard on air
String addName;
bool invitePick = false; // the contact list of Invite is open on the card or the chat menu
int invitePickReturn = 0;
bool privateChannel(const channels::Channel& c) { return !channels::isPublic(c.secret) && !channels::isHashtag(c); }
String channelKind(const channels::Channel& c) { return channels::isPublic(c.secret) ? t("Public channel of MeshCore") : privateChannel(c) ? t("Private channel")
                                                                                                                                           : t("Hashtag channel"); }
String resultText(MeshRadio::ChannelResult r) {
  switch(r) {
  case MeshRadio::ChannelAdded: return t("Channel added");
  case MeshRadio::ChannelExists: return t("Already in this channel");
  case MeshRadio::ChannelFull: return t("8 channels at most");
  case MeshRadio::ChannelBadName: return t("Name: 1-31 bytes");
  case MeshRadio::ChannelBadKey: return t("Key: 32 hex or base64");
  case MeshRadio::ChannelBadLink: return t("Not a channel link");
  case MeshRadio::ChannelUnavailable: return t("Not in this mode");
  default: return t("Channel not saved");
  }
}
void openChannelInfo(uint64_t id, Page from) {
  focusChannel = id;
  infoReturn = from;
  invitePick = false;
  change(ChannelInfo);
}
// After joining: the chat of the channel; a created one opens its card, whose QR the others scan.
void joined(MeshRadio::ChannelResult r, uint64_t id, bool card = false) {
  bool in = r == MeshRadio::ChannelAdded || r == MeshRadio::ChannelExists;
  notice(resultText(r), in ? ok : bad);
  if(!in) return;
  editing = false;
  addStep = AddNone;
  if(card) {
    openChannelInfo(id, Threads);
    return;
  }
  recipient = id;
  chatReturn = Threads;
  composer = "";
  change(Chat);
}
// A picked post by someone else in a channel or room can be replied to: its menu's first row, or < in the chat.
const ChatMessage* replyable() {
  const ChatMessage* m = chatPicked ? pickedMessage() : nullptr;
  bool group = channels::isChannel(recipient) || isRoom(recipient);
  return m && !m->outgoing && group && m->name[0] ? m : nullptr;
}
// Left in a chat: reply to the picked message, or paste the copied one. A channel link is joined with the button under its message.
String chatLeftAction() { return chatPicked && linkFocus ? String() : replyable()        ? t("Reply")
                                                                    : clipboard.length() ? t("Paste")
                                                                                         : String(); }
bool intoComposer(const String& before, const String& after);
void chatLeft() {
  if(chatPicked && linkFocus) return; // a channel link's button has no reply
  if(const ChatMessage* m = replyable()) intoComposer("@[" + String(m->name) + "] ", "");
  else if(clipboard.length()) intoComposer("", clipboard);
}
// The channel a message's link leads to, unless it is the open chat itself: the chat shows a button under the message.
bool messageLink(const ChatMessage& m, String& name, uint8_t key[16], String* region) { return channels::parseLink(m.text, name, key, region) && channels::idOf(key) != recipient; }

// Add channel: three ways, then the channels heard on air that this node has not joined; opened from Nodes
// (airList) only those.
int addFixed() { return airList ? 0 : 3; }
int addRows() { return addFixed() + onair::count; }
void startEdit(AddStep step, const String& initial) {
  addStep = step;
  edit = initial;
  editing = true;
}
// The highlighted channel heard on air: its row can move (a name found puts it higher, the oldest one drops out), so
// the screen remembers which channel it showed.
uint8_t airHash = 0;
String airName;
uint8_t tryHash = 0; // the channel whose name AddTry asks for
int airRow() { return selected - addFixed(); } // its index in onair::list; negative: one of the ways to add
bool airSelected() { return airRow() >= 0 && airRow() < int(onair::count); }
bool airSame() { return airSelected() && onair::list[airRow()].hash == airHash && airName == onair::list[airRow()].name; }
// Puts the selection back on the channel shown before: the same one, or one without a name that got it since. False:
// it is no longer listed.
bool airFollow() {
  if(airSame()) return true;
  for(unsigned pass = 0; pass < 2; pass++)
    for(unsigned i = 0; i < onair::count; i++)
      if(onair::list[i].hash == airHash && (pass ? !airName.length() : airName == onair::list[i].name)) {
        selected = addFixed() + i;
        airName = onair::list[i].name;
        return true;
      }
  return false;
}
void airRemember() {
  airShown = airSelected() ? selected : -1;
  if(!airSelected()) return;
  airHash = onair::list[airRow()].hash;
  airName = onair::list[airRow()].name;
}
String airTitle(const onair::Channel& c) {
  char hash[3];
  snprintf(hash, 3, "%02X", c.hash);
  return c.name[0] ? String(c.name) : t("Unknown channel ") + hash;
}
String airAge(uint32_t age) {
  return age == UINT32_MAX ? t("saved") : age < 3600  ? ago(age * 1000)
                                        : age < 86400 ? String(age / 3600) + t(" h")
                                                      : String(age / 86400) + t(" d");
}
// The details of a channel heard on air (OK on its row); joining is in its menu (MNU), not on OK.
void drawAirCard() {
  const onair::Channel& c = onair::list[airRow()];
  icon(IcRadio, 36, 50, 13, c.name[0] ? ok : iconSubtle, surfacePage);
  text(66, 48, fit(airTitle(c), 240, big), textPrimary, big);
  text(66, 64, c.name[0] ? t("Hashtag channel") : t("Name and key unknown"), c.name[0] ? ok : textMuted, small);
  char hash[3];
  snprintf(hash, 3, "%02X", c.hash);
  uint32_t age = onair::age(c);
  const String rows[][2] = {
    {t("Last heard"), age == UINT32_MAX ? t("before the restart") : age < 60 ? ago(0)
                                                                             : airAge(age) + t(" ago")},
    {t("Packets heard"), String(c.packets)},
    {t("Signal"), String(c.rssi) + " dBm · SNR " + String(c.snr4 / 4.0f, 1)},
    {t("Hash in packets"), hash}};
  for(int i = 0; i < 4; i++) {
    int y = 90 + i * 18;
    text(14, y, rows[i][0], textMuted);
    textRight(306, y, rows[i][1], textPrimary);
    g().drawFastHLine(14, y + 5, 292, surfaceCard);
  }
  text(14, 178, c.name[0] ? t("An open channel: anyone who knows the") : t("A private channel, or a hashtag that is not"), textMuted, small);
  text(14, 192, c.name[0] ? t("name can read it. Join it from the menu.") : t("in the list. Try names from the menu."), textMuted, small);
  footer({{"MNU", t("Menu")}, {"^v", t("Select")}, {"BACK", t("List")}});
}
// The menu of a channel heard on air (MNU on its row or its details), a page as the Chats and Nodes menus.
void drawAirMenu() {
  const onair::Channel& c = onair::list[airRow()];
  const int y = 25;
  const String label = c.name[0] ? t("Join channel") : t("Try a name");
  target(8, y, 304, 23, -Enter);
  listRow(y, 23, true);
  text(24, y + 16, label, textPrimary);
  textRight(300, y + 16, fit(airTitle(c), 290 - 24 - measure(label), small), textSubtle, small);
  text(10, 207, fit(c.name[0] ? t("Adds it to your chats and opens it") : t("Joins when you enter its #name"), 300, small), textSubtle, small);
  footer({{"OK", c.name[0] ? t("Join") : t("Enter name")}, {"BACK", t("Back")}});
}
// The keys of a channel heard on air; false: not one, or a key for the page.
bool airKey(int key) {
  if(!airCard && !airMenu && !airSelected()) return false;
  bool choose = key == Enter || key == KeyHold, back = key == KeyBack || key == Erase;
  if(airMenu) {
    if(back) airMenu = false;
    else if(choose && airSame()) { // otherwise it changed since it was drawn: shown again first
      airMenu = false;
      if(airName.length()) {
        uint64_t id = 0;
        joined(meshRadio.joinHashtag(airName, &id), id);
      } else {
        tryHash = airHash;
        startEdit(AddTry, "#");
      }
    }
    return choose || back || key == KeyAt || key == KeyUp || key == KeyDown || key == KeyLeft || key == KeyRight;
  }
  if(key == KeyAt) {
    airMenu = airSame();
    return true;
  }
  if(airCard && back) {
    airCard = false;
    return true;
  }
  if(airCard && (key == KeyUp || key == KeyDown)) {
    selected = addFixed() + listMove(airRow(), onair::count, key);
    airRemember();
    return true;
  }
  if(choose) {
    if(airSame()) airCard = true;
    return true;
  }
  return false;
}
void drawChannelAdd() {
  const int total = addRows(), fixed = addFixed();
  bool open = airCard || airMenu;
  if((open || (airShown >= 0 && airShown == selected)) && !airFollow()) airCard = airMenu = false;
  selected = constrain(selected, 0, max(0, total - 1));
  airRemember();
  if(airMenu || airCard) {
    if(airMenu) drawAirMenu();
    else drawAirCard();
    return;
  }
  const int top = 24, shown = 7; // single-line rows, as in Settings
  int first = menuFirst(total, shown);
  bool full = meshRadio.channelCount >= channels::Max;
  for(int i = first; i < total && i < first + shown; i++) {
    int y = top + (i - first) * tileRowH;
    if(i < fixed) {
      const Icon icons[] = {IcHash, IcKey, IcLock};
      const uint16_t hues[] = {accent, warn, secondary};
      const String names[] = {t("Join by hashtag"), t("Name and key"), t("New private channel")};
      const String details[] = {t("open to all"), t("from another app"), t("random key")};
      menuRow(y, i, icons[i], hues[i], names[i], full ? t("8 channels at most") : details[i]);
      continue;
    }
    const auto& h = onair::list[i - fixed];
    String name = airTitle(h), age = " · " + airAge(onair::age(h)), detail = count(h.packets, "packet", "packets") + age;
    if(measure(name, card) + measure(detail) > 306 - 33 - 10) detail = String(h.packets) + "×" + age; // a long name
    menuRow(y, i, IcRadio, h.name[0] ? ok : iconSubtle, name, detail);
    if(fixed && i == fixed && i > first) g().drawFastHLine(8, y - 1, 304, border);
  }
  if(total == fixed) textCenter(160, fixed ? 150 : 110, t("Channels heard on air will appear here"), textSubtle, small);
  scrollbar(first, shown, total, top, shown * tileRowH - 1);
  const String from = airList ? t("Nodes") : t("Chats");
  if(airSelected()) footer({{"OK", t("Details")}, {"MNU", t("Menu")}, {"BACK", from}});
  else if(airList) footer({{"BACK", from}});
  else footer({{"OK", t("Choose")}, {"^v", t("Select")}, {"BACK", from}});
}
void channelAddEnter() { // a way to add a channel; a channel heard on air has its own keys (airKey)
  if(airRow() >= 0) return;
  if(selected == 0) startEdit(AddTag, "#");
  else if(selected == 1) {
    addName = "";
    startEdit(AddName, "");
  } else startEdit(AddCreate, "");
}
// The kept packets of the unknown channel that this name opens; 0: it is another channel's name, -1: not a name.
int tryPackets(const String& raw) {
  String tag = channels::hashtag(raw);
  if(!tag.length()) return -1;
  uint8_t key[16];
  channels::hashtagSecret(tag, key);
  return channels::hashOf(key) == tryHash ? onair::probe(tag) : 0;
}
// The editor dialog of Ui.cpp asks these for its title, limit, hints and OK.
String channelEditTitle() {
  switch(addStep) {
  case AddTag: return t("Hashtag channel");
  case AddName: return t("Channel name");
  case AddKey: return fit(t("Key of ") + addName, 268, bold);
  case AddTry: {
    char hash[3];
    snprintf(hash, 3, "%02X", tryHash);
    return t("Name of unknown channel ") + hash;
  }
  default: return t("New private channel");
  }
}
unsigned channelEditLimit() { return addStep == AddKey ? 44 : channels::NameBytes; }
String channelEditHint() {
  if(addStep == AddKey) return t("32 hex digits or base64 (16 bytes)");
  if(addStep == AddTag) {
    int n = onair::probe(edit);
    if(n > 0) return t("Heard on air: ") + count(n, "message", "messages");
    return t("Same channel as in MeshCore apps");
  }
  if(addStep == AddTry) {
    int n = tryPackets(edit);
    return n > 0 ? t("It fits: ") + count(n, "message", "messages") : String(t("Checked against its packets"));
  }
  if(addStep == AddCreate) return t("The key is made on this device");
  return t("Then the key");
}
String channelEditOk() { return addStep == AddName ? t("OK: next   BACK: cancel") : addStep == AddCreate ? t("OK: create   BACK: cancel")
                                                                                                         : t("OK: join   BACK: cancel"); }
void channelEditSave() {
  uint64_t id = 0;
  switch(addStep) {
  case AddTag: joined(meshRadio.joinHashtag(edit, &id), id); break;
  case AddTry: { // only the channel it was asked for: any other is joined from "Add a channel"
    int n = tryPackets(edit);
    if(n > 0) joined(meshRadio.joinHashtag(edit, &id), id);
    else notice(n < 0 ? resultText(MeshRadio::ChannelBadName) : String(t("Not this channel's name")), bad);
    break;
  }
  case AddName:
    if(!channels::validName(edit)) {
      notice(resultText(MeshRadio::ChannelBadName), bad);
      break;
    }
    addName = edit;
    startEdit(AddKey, "");
    break;
  case AddKey: {
    uint8_t key[16];
    if(!channels::parseKey(edit, key)) {
      notice(resultText(MeshRadio::ChannelBadKey), bad);
      break;
    }
    joined(meshRadio.addChannel(addName, key, &id), id);
    memset(key, 0, 16);
    break;
  }
  case AddCreate: joined(meshRadio.createChannel(edit, &id), id, true); break;
  default: editing = false;
  }
}

// Channel card: QR of its link on white, name, kind, key of a private channel; its region; invite a chat contact; leave.
int chatContacts(Peer** out) {
  int n = 0;
  for(unsigned i = 0; i < meshRadio.peerCount; i++)
    if(meshRadio.peers[i].type == 1) out[n++] = &meshRadio.peers[i];
  return n;
}
// The invitation picker of the card and the chat menu: every chat contact by name, ^v choose, OK sends the channel's
// link, BACK closes it. It borrows `selected` (touch picks a row by it) and gives the card or menu its row back.
int inviteContacts(Peer** out) {
  int n = chatContacts(out);
  std::sort(out, out + n, [](Peer* a, Peer* b) { return strcasecmp(a->name, b->name) < 0; });
  return n;
}
void openInvitePick() {
  Peer* list[MAX_CONTACTS];
  if(!chatContacts(list)) {
    notice(t("Discover a chat contact first: hold GPS"), warn);
    return;
  }
  invitePickReturn = selected;
  selected = 0;
  invitePick = true;
}
bool closeInvitePick() {
  if(!invitePick) return false;
  invitePick = false;
  selected = invitePickReturn;
  dirty = true;
  return true;
}
void drawInvitePick(const channels::Channel& c) {
  Peer* list[MAX_CONTACTS];
  int people = inviteContacts(list);
  if(!people) {
    closeInvitePick();
    return;
  }
  selected = constrain(selected, 0, people - 1);
  text(10, 38, fit(t("Invite to ") + c.name, 300, bold), textPrimary, bold);
  const int shown = 6;
  int first = constrain(selected - shown / 2, 0, max(0, people - shown));
  uint32_t now = millis();
  for(int i = first; i < people && i < first + shown; i++) {
    int y = 46 + (i - first) * 26;
    bool focus = selected == i;
    Peer& p = *list[i];
    listRow(y, 24, focus);
    target(8, y, 304, 24, i);
    avatar(24, y + 12, 8, p.id, p.name, p.type);
    text(40, y + 17, fit(p.name, 190, focus ? bold : body), focus ? textPrimary : textMuted, focus ? bold : body);
    textRight(300, y + 17, p.heard ? ago(now - p.seen) : String(t("saved")), textSubtle, small);
  }
  scrollbar(first, shown, people, 46, shown * 26 - 2);
  footer({{"OK", t("Send invitation")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
bool invitePickKey(int key, uint64_t channel) {
  if(!invitePick) return false;
  Peer* list[MAX_CONTACTS];
  int people = inviteContacts(list);
  if(!people) {
    closeInvitePick();
    return true;
  }
  if(key == KeyUp || key == KeyDown) selected = listMove(selected, people, key);
  else if(key == Enter || key == KeyHold) {
    Peer* p = list[constrain(selected, 0, people - 1)];
    bool sent = meshRadio.sendInvite(p->id, channel);
    notice(sent ? t("Invitation queued to ") + p->name : t("Invitation not sent"), sent ? ok : bad);
    if(sent) closeInvitePick();
  }
  return true;
}
enum InfoAction { InfoRegion,
                  InfoInvite,
                  InfoLeave };
int infoActions() {
  const channels::Channel* c = meshRadio.channel(focusChannel);
  return !c ? 0 : channels::isPublic(c->secret) ? 1
                                                : 3;
} // Public: its region only
String channelRegionText(const String& r) {
  if(r == regions::Unscoped) return t("None");
  if(r.length()) return r;
  return config.region[0] ? t("Default: ") + String(config.region) : String(t("Default: none"));
}
// A text as a QR code on white at x0, y0, at most 186 pixels with its quiet zone; its side, 0 when too long. The code of
// the last text is kept (one code is on screen at a time: a channel's or this node's contact).
int drawQr(const String& text, int x0, int y0) {
  auto& d = g();
  static uint8_t modules[channels::QrBytes];
  static String coded;
  static int size = 0;
  if(coded != text) {
    size = channels::qr(text, modules);
    coded = text;
  }
  if(!size) return 0;
  int s = constrain(186 / (size + 6), 2, 4), side = (size + 6) * s;
  d.fillRoundRect(x0, y0, side, side, 4, 0xffff);
  for(int y = 0; y < size; y++)
    for(int x = 0; x < size; x++)
      if(channels::qrDark(modules, size, x, y)) d.fillRect(x0 + (x + 3) * s, y0 + (y + 3) * s, s, s, 0);
  return side;
}
// A channel's link as a QR code on white, beside it the name, kind, hash, a private channel's key and up to `lines`
// rows of a note; x, w: the column right of the code (the card puts its actions there).
void drawChannelQr(const channels::Channel& ch, unsigned lines, int& x, int& w) {
  const channels::Channel* c = &ch;
  int side = drawQr(channels::link(*c), 8, 27), x0 = 8;
  int y = 40;
  bool priv = privateChannel(*c);
  x = x0 + side + 10;
  w = 312 - x;
  text(x, y, fit(c->name, w, bold), textPrimary, bold);
  y += 14;
  text(x, y, fit(channelKind(*c), w, small), priv ? secondary : accent, small);
  y += 12;
  char hash[3];
  snprintf(hash, 3, "%02X", channels::hashOf(c->secret));
  text(x, y, t("Hash ") + hash, textSubtle, small);
  y += 16;
  if(priv) {
    String key = channels::keyHex(c->secret);
    text(x, y, t("Key:"), textMuted, small);
    y += 10;
    for(int k = 0; k < 32; k += 16) {
      text(x, y, key.substring(k, k + 16), textPrimary, small);
      y += 10;
    }
    y += 4;
  }
  String rows[3];
  unsigned n = wrap(channels::isPublic(c->secret) ? t("Every MeshCore node has it") : t("Scan with the MeshCore app"), rows, lines, w, small);
  for(unsigned i = 0; i < n; i++) {
    text(x, y, rows[i], textMuted, small);
    y += 10;
  }
}
void drawChannelInfo() {
  const channels::Channel* c = meshRadio.channel(focusChannel);
  if(!c) {
    textCenter(160, 110, t("Channel removed"), textMuted);
    footer({{"BACK", t("Back")}});
    return;
  }
  if(invitePick) {
    drawInvitePick(*c);
    if(invitePick) return;
  }
  bool priv = privateChannel(*c);
  int actions = infoActions(), x, w;
  drawChannelQr(*c, priv && actions > 1 ? 0 : actions > 1 ? 2
                                                          : 3,
                x, w);
  Peer* list[MAX_CONTACTS];
  int people = chatContacts(list);
  selected = constrain(selected, 0, actions - 1);
  for(int i = 0; i < actions; i++) {
    int ry = 218 - (actions - i) * 26, cx = x - 2 + (w + 2) / 2;
    bool focus = selected == i, danger = i == InfoLeave;
    target(x - 2, ry, w + 2, 24, i);
    panel(x - 2, ry, w + 2, 24, focus ? (danger && deleteArmed ? bad : surfaceFocus) : surfaceCard, radiusRow);
    if(focus) ring(x - 2, ry, w + 2, 24, radiusRow, danger ? bad : accent);
    if(i == InfoRegion) {
      textCenter(cx, ry + 9, t("Region"), textMuted, small);
      textCenter(cx, ry + 20, fit(channelRegionText(c->region), w - 20, small), textPrimary, small);
      continue;
    }
    String label = i == InfoInvite ? (people ? t("Invite...") : t("No chat contacts")) : deleteArmed ? t("Sure? OK again")
                                                                                                     : t("Leave channel");
    textCenter(cx, ry + 16, fit(label, w - 6), danger ? (focus ? textPrimary : bad) : i == InfoInvite && people ? textPrimary
                                                                                                                : textMuted);
  }
  if(selected == InfoRegion) footer({{"OK", t("Choose region")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(selected == InfoInvite) footer({{"OK", t("Choose contact")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else footer({{"OK", deleteArmed ? t("Leave") : t("Confirm...")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
void saveChannelRegion(const String& r) {
  if(meshRadio.setChannelRegion(focusChannel, r)) {
    notice(t("Region saved"), ok);
  } else notice(t("Region: letters, digits, '-'"), bad);
}
void channelInfoKey(int key) {
  int actions = infoActions();
  if(!actions) return;
  if(invitePickKey(key, focusChannel)) return;
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, actions, key);
    deleteArmed = false;
    return;
  }
  if(key == KeyLeft || key == KeyRight) return;
  if(key != Enter && key != KeyHold) return;
  if(selected == InfoRegion) {
    deleteArmed = false;
    openPick(PickScope);
    return;
  }
  if(selected == InfoInvite) {
    deleteArmed = false;
    openInvitePick();
    return;
  }
  if(!deleteArmed) {
    deleteArmed = true;
    notice(t("History stays; joining again shows it"), warn);
    return;
  }
  deleteArmed = false;
  uint64_t id = focusChannel;
  String name = meshRadio.channel(id) ? meshRadio.channel(id)->name : "";
  if(meshRadio.removeChannel(id)) {
    notice(t("Left ") + name, ok);
    change(Threads);
  } else notice(t("Cannot leave while sending"), bad);
}
// The region typed on the card (the editor dialog of Ui.cpp): empty - the default region.
void channelRegionSave() {
  String r = regions::normalize(edit);
  if(edit.length() && !r.length()) {
    notice(t("Region: letters, digits, '-'"), bad);
    return;
  }
  editing = false;
  saveChannelRegion(r);
}
// Chat settings (MNU in a chat). A channel: its scope (region), the beep of its new messages, its QR code, inviting a
// chat contact and leaving it (not Public); a direct chat: blocking or unblocking the contact (mesh/Blocklist.h);
// a room: its password, typed into the Login editor of the room's page (UiRemote.inc); every chat: erasing its
// messages. The scope opens the same region list as the card (UiPick.inc), whose "Type a region" row opens the card's
// region editor.
enum ChatMenuRow { MenuPaste,
                   MenuScope,
                   MenuSound,
                   MenuDelivered,
                   MenuQr,
                   MenuInvite,
                   MenuErase,
                   MenuLeave,
                   MenuBlock,
                   MenuRoomPassword,
                   MenuPause };
bool menuQr = false; // the channel's QR code fills the menu; BACK or OK closes it
// The ChatMenu page also holds the menu of a picked message (msgMenu, opened by OK or MNU on it); msgInfo fills it with
// the message's details, BACK closes them; joinCard asks before joining the
// channel of its link (the button under it in the chat), BACK returns to the chat.
bool msgMenu = false, msgInfo = false, joinCard = false;
void drawMessageMenu();
void messageMenuKey(int key);
void messageMenuStatus(JsonDocument& d);
const channels::Channel* menuChannel() { return channels::isChannel(recipient) ? meshRadio.channel(recipient) : nullptr; }
// The direct chat's contact with its key (a room or repeater too), nullptr in a channel.
Peer* menuPeer() {
  if(channels::isChannel(recipient)) return nullptr;
  Peer* p = meshRadio.contact(recipient);
  if(!p) return nullptr;
  for(uint8_t b : p->publicKey)
    if(b) return p;
  return nullptr;
}
// The chat menu of a room: its editor is the room password's, not a channel's region.
bool roomPasswordPage() {
  if(page != ChatMenu || msgMenu) return false;
  Peer* p = menuPeer();
  return p && p->type == 3;
}
bool regionEditPage() { return page == ChannelInfo || (page == ChatMenu && !roomPasswordPage()); }
void openRoomPassword(); // UiRemote.inc
String roomLoginText(uint64_t id); // UiRemote.inc
int chatMenuList(ChatMenuRow* out) {
  int n = 0;
  const channels::Channel* c = menuChannel();
  bool own = c && !channels::isPublic(c->secret);
  if(clipboard.length()) out[n++] = MenuPaste; // a copied message, first while there is one
  if(Peer* p = menuPeer())
    if(p->type == 3) out[n++] = MenuRoomPassword; // what one needs to post in a room
  if(c) {
    out[n++] = MenuScope;
    out[n++] = MenuSound;
    out[n++] = MenuPause;
    out[n++] = MenuQr;
  } else if(recipient) { // a direct chat: its own sounds (mesh/ChatSound.h)
    out[n++] = MenuSound;
    out[n++] = MenuDelivered;
  }
  if(own) {
    out[n++] = MenuInvite;
    out[n++] = MenuLeave;
  }
  if(menuPeer()) out[n++] = MenuBlock;
  out[n++] = MenuErase;
  return n;
} // erase: the button below, as Save in the settings
int chatMenuRows() {
  ChatMenuRow r[8];
  return chatMenuList(r);
}
ChatMenuRow chatMenuRow(int i) {
  ChatMenuRow r[8];
  int n = chatMenuList(r);
  return r[constrain(i, 0, n - 1)];
}
unsigned chatMessages() {
  unsigned n = 0;
  for(unsigned i = 0; i < meshRadio.historyCount; i++)
    if(belongs(meshRadio.history[i], recipient)) n++;
  return n;
}
void openChatMenu() {
  focusChannel = recipient;
  invitePick = false;
  menuQr = false;
  msgMenu = false;
  change(ChatMenu);
}
void openMessageMenu() {
  if(!pickedMessage()) return;
  focusChannel = recipient;
  invitePick = false;
  menuQr = false;
  msgMenu = true;
  msgInfo = joinCard = false;
  change(ChatMenu);
}
bool chatMenuBack() {
  if(msgMenu) {
    if(!msgInfo) return false;
    msgInfo = false;
    dirty = true;
    return true;
  } // BACK first closes the details
  if(closeInvitePick()) return true;
  if(!menuQr) return false;
  menuQr = false;
  dirty = true;
  return true;
} // BACK first closes the QR code
void chatMenuStatus(JsonDocument& d) {
  if(msgMenu) {
    messageMenuStatus(d);
    return;
  }
  const char* rows[] = {"paste", "scope", "sound", "delivered", "qr", "invite", "erase", "leave", "block", "room_password", "pause"}; // in ChatMenuRow order
  d["menu_row"] = rows[chatMenuRow(selected)];
  d["menu_qr"] = menuQr;
  if(auto* c = menuChannel()) {
    d["channel"] = meshRadio.idText(c->id);
    d["scope"] = c->region;
    d["sound"] = bool(c->policy.sound);
    d["paused"] = bool(c->policy.paused);
  } else if(recipient) {
    d["sound"] = chatSound::message(recipient);
    d["sound_delivered"] = chatSound::delivered(recipient);
    if(Peer* p = menuPeer())
      if(p->type == 3) d["read_only"] = remote::readOnly(recipient);
  }
  d["messages"] = chatMessages();
}
void drawChatMenu() {
  if(msgMenu) {
    drawMessageMenu();
    return;
  }
  const channels::Channel* c = menuChannel();
  if(!c) menuQr = false;
  if(menuQr) {
    int x, w;
    drawChannelQr(*c, 6, x, w);
    footer({{"BACK", t("Back")}});
    return;
  }
  if(!c) invitePick = false;
  if(invitePick) {
    drawInvitePick(*c);
    if(invitePick) return;
  }
  Peer* list[MAX_CONTACTS];
  int people = chatContacts(list);
  int rows = chatMenuRows(), first = max(0, selected - 5); // six rows and the erase gap fit above the hint
  selected = constrain(selected, 0, rows - 1);
  for(int i = first; i < rows && i < first + 6; i++) {
    ChatMenuRow row = chatMenuRow(i);
    int y = 25 + (i - first) * 25 + (row == MenuErase ? buttonGap : 0);
    bool focus = selected == i;
    target(8, y, 304, 23, i);
    if(row == MenuErase) {
      unsigned n = chatMessages();
      buttonRow(y, 23, !n ? t("No messages") : deleteArmed ? t("Sure? OK again")
                                                           : t("Erase messages") + " (" + String(n) + ")",
                focus, bad, badDeep, n);
      continue;
    }
    String name, value;
    bool pick = false;
    uint16_t color = focus ? textPrimary : textMuted;
    switch(row) {
    case MenuPaste:
      name = t("Paste");
      value = clipboard;
      value.replace("\n", " ");
      break;
    case MenuScope:
      name = t("Scope");
      value = channelRegionText(c->region);
      break;
    case MenuSound:
      name = t("Sound on new messages");
      value = flag(c ? c->policy.sound : chatSound::message(recipient));
      pick = true;
      break;
    case MenuDelivered:
      name = t("Sound on delivery confirmed");
      value = flag(chatSound::delivered(recipient));
      pick = true;
      break;
    case MenuPause:
      name = t("Pause channel");
      value = flag(c->policy.paused);
      pick = true;
      if(!focus && c->policy.paused) color = warn;
      break;
    case MenuQr: name = t("Show channel QR"); break;
    case MenuRoomPassword:
      name = t("Room password");
      value = roomLoginText(recipient);
      if(!focus && remote::readOnly(recipient)) color = warn;
      break;
    case MenuInvite:
      name = t("Invite a contact");
      value = people ? count(people, "contact", "contacts") : String(t("No chat contacts"));
      break;
    case MenuBlock: {
      bool blocked = blocklist::keyBlocked(menuPeer()->publicKey);
      name = blocked ? t("Unblock") : t("Block");
      value = blocked ? t("Blocked") : String();
      color = focus ? textPrimary : blocked ? warn
                                            : textMuted;
      break;
    }
    default: break;
    case MenuLeave:
      name = deleteArmed ? t("Sure? OK again") : t("Leave channel");
      color = focus ? (deleteArmed ? bad : textPrimary) : bad;
      break;
    }
    settingRow(y, 23, name, color, focus);
    if(focus && pick) stepValue(y, 23, fit(value, 140, bold));
    else if(value.length()) textRight(300, rowBaseline(y, 23), fit(value, 140), focus ? textPrimary : textMuted, focus ? bold : body);
  }
  scrollbar(first, 6, rows, 25, 158);
  ChatMenuRow row = chatMenuRow(selected);
  String hint = row == MenuPaste ? t("The copied message into the composer") : row == MenuScope        ? t("Repeaters relay this channel within this region")
                                                                             : row == MenuSound        ? (c ? t("Beep when a message arrives in this channel") : t("Beep when a message arrives in this chat"))
                                                                             : row == MenuDelivered    ? t("Chime when the other side confirms your message")
                                                                             : row == MenuPause        ? t("Stays in Chats; new messages are not kept")
                                                                             : row == MenuQr           ? t("Others join by scanning it")
                                                                             : row == MenuInvite       ? t("Sends the channel link in a direct message")
                                                                             : row == MenuLeave        ? t("History stays; joining again shows it")
                                                                             : row == MenuBlock        ? t("Drops its messages and adverts on this device")
                                                                             : row == MenuRoomPassword ? t("Logs in with it: without it a room may let you read only")
                                                                                                       : t("This chat only, on this device");
  text(10, 207, fit(hint, 300, small), textSubtle, small);
  if(row == MenuPaste) footer({{"OK", t("Paste")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuScope) footer({{"OK", t("Choose region")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuErase || row == MenuLeave) footer({{"OK", deleteArmed ? (row == MenuErase ? t("Erase") : t("Leave")) : t("Confirm...")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuQr) footer({{"OK", t("Show")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuRoomPassword) footer({{"OK", t("Enter")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuInvite) footer({{"OK", t("Choose contact")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else if(row == MenuBlock) footer({{"OK", blocklist::keyBlocked(menuPeer()->publicKey) ? t("Unblock") : t("Block")}, {"^v", t("Select")}, {"BACK", t("Back")}});
  else footer({{"<>", t("Change")}, {"OK", t("Change")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
void chatSoundToggle(const channels::Channel* c) {
  if(!c) { // a direct chat
    bool on = !chatSound::message(recipient);
    int done = chatSound::set(recipient, on, chatSound::delivered(recipient));
    notice(!done ? String(t("Too many chats with their own sound")) : done == 2 ? String(t("Not saved: kept until restart"))
                                                                    : on        ? t("Sound on")
                                                                                : t("Sound off"),
           done == 1 ? ok : warn);
    return;
  }
  JsonDocument d;
  d["sound"] = c->policy.sound ? 0 : 1;
  String r = channelPolicy::set(c->id, d.as<JsonObjectConst>());
  bool saved = r.startsWith("OK");
  notice(saved ? (c->policy.sound ? t("Sound on") : t("Sound off")) : r, saved ? ok : bad);
}
// Pauses a channel or lets its messages in again; also from the Chats menu (UiChat.inc).
void channelPauseToggle(const channels::Channel& c) {
  JsonDocument d;
  d["paused"] = c.policy.paused ? 0 : 1;
  String r = channelPolicy::set(c.id, d.as<JsonObjectConst>());
  bool saved = r.startsWith("OK");
  notice(saved ? (c.policy.paused ? t("Channel paused") : t("Channel resumed")) : r, saved ? ok : bad);
}
void chatMenuKey(int key) {
  if(msgMenu) {
    messageMenuKey(key);
    return;
  }
  if(menuQr) {
    if(key == Enter || key == KeyHold) { menuQr = false; }
    return;
  }
  int rows = chatMenuRows();
  const channels::Channel* c = menuChannel();
  if(c && invitePickKey(key, c->id)) return;
  ChatMenuRow row = chatMenuRow(selected);
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, rows, key);
    deleteArmed = false;
    return;
  }
  bool left = key == KeyLeft, side = left || key == KeyRight;
  if(!side && key != Enter && key != KeyHold) return;
  if(row != MenuErase && row != MenuLeave) deleteArmed = false;
  switch(row) {
  case MenuPaste:
    if(!side) intoComposer("", clipboard);
    return;
  case MenuScope:
    if(!side) openPick(PickScope);
    return;
  case MenuSound: chatSoundToggle(c); return;
  case MenuPause: channelPauseToggle(*c); return;
  case MenuDelivered: {
    bool on = !chatSound::delivered(recipient);
    int done = chatSound::set(recipient, chatSound::message(recipient), on);
    notice(!done ? String(t("Too many chats with their own sound")) : done == 2 ? String(t("Not saved: kept until restart"))
                                                                    : on        ? t("Chime on delivery")
                                                                                : t("No chime on delivery"),
           done == 1 ? ok : warn);
    if(on && done) { // a sample of the chime
      hardware.ping(2600, 40);
      hardware.ping(3300, 70);
    }
    return;
  }
  case MenuQr:
    if(!side) menuQr = true;
    return;
  case MenuRoomPassword:
    if(!side) openRoomPassword();
    return;
  case MenuInvite:
    if(!side) openInvitePick();
    return;
  case MenuBlock: {
    if(side) return;
    Peer* p = menuPeer();
    bool blocked = blocklist::keyBlocked(p->publicKey);
    bool done = blocked ? blocklist::removeKey(p->publicKey) : blocklist::add(p->publicKey, p->name);
    notice(!done ? (blocked ? t("Could not unblock") : t("Block list full")) : blocked ? t("Unblocked: ") + String(p->name)
                                                                                       : t("Blocked: ") + String(p->name),
           done ? (blocked ? ok : warn) : bad);
    return;
  }
  default: break;
  }
  if(side) return;
  if(row == MenuErase && !chatMessages()) {
    notice(t("No messages"), graphicMuted);
    return;
  }
  if(!deleteArmed) {
    deleteArmed = true;
    notice(row == MenuErase ? t("OK again: erase this chat's messages") : t("OK again: leave the channel"), warn);
    return;
  }
  deleteArmed = false;
  if(row == MenuLeave) {
    String name = c->name;
    if(meshRadio.removeChannel(c->id)) {
      notice(t("Left ") + name, ok);
      change(Threads);
    } else notice(t("Cannot leave while sending"), bad);
    return;
  }
  unsigned n = meshRadio.eraseHistory(belongs, recipient);
  chatOffset = 0;
  notice(n ? t("Messages erased: ") + String(n) : t("Messages being sent stay"), n ? ok : warn);
}
// The picked message's menu. Reply (a channel or room post by someone else) puts "@[name] " before the composer, the
// mention MeshCore apps write; copy puts its text into the composer, or onto the clipboard to paste in any chat
// (< or the chat menu's first row there); send again (ours, once settled) queues a new copy;
// details shows time, delivery, route, signal and the repeaters that passed it on; the path on the map (when a
// sender, repeater or receiver of it shared a position, UiMap.inc); delete removes it on this device.
enum MessageRow { MsgReply,
                  MsgInfo,
                  MsgMap,
                  MsgCopy,
                  MsgClip,
                  MsgResend,
                  MsgDelete };
int messageMenuList(MessageRow* out) {
  const ChatMessage* m = pickedMessage();
  if(!m) return 0;
  int n = 0;
  // Ours, not confirmed or passed on by no repeater: sending it again comes first, it is what one wants then.
  bool retry = m->outgoing && (m->status == ChatMessage::Failed || notRepeated(*m));
  if(retry) out[n++] = MsgResend;
  if(replyable()) out[n++] = MsgReply;
  out[n++] = MsgInfo;
  if(mapPathBuild(*m, recipient)) out[n++] = MsgMap;
  out[n++] = MsgCopy;
  out[n++] = MsgClip;
  // A direct message waiting for its ACK is still being sent (up to 3 tries); a channel post is done once sent.
  if(!retry && m->outgoing && (m->status == ChatMessage::Delivered || m->status == ChatMessage::Failed || (m->status == ChatMessage::Sent && channels::isChannel(recipient)))) out[n++] = MsgResend;
  out[n++] = MsgDelete;
  return n;
}
MessageRow messageMenuRow(int i) {
  MessageRow r[7];
  int n = messageMenuList(r);
  return n ? r[constrain(i, 0, n - 1)] : MsgInfo;
}
// BACK on a message's path: its menu again, on the map row.
void mapPathBack() {
  change(ChatMenu, true);
  MessageRow list[7];
  int rows = messageMenuList(list);
  for(int i = 0; i < rows; i++)
    if(list[i] == MsgMap) selected = i;
}
String fullTime(uint32_t at) {
  tm v;
  if(!at || !localTime(at, v)) return t("Clock not set");
  char b[40]; // GCC sizes the worst case of every tm field; the real text is 11 bytes
  snprintf(b, sizeof b, "%02d-%02d-%04d ", v.tm_mday, v.tm_mon + 1, v.tm_year + 1900);
  return String(b) + timetext::time(v.tm_hour, v.tm_min, v.tm_sec);
}
String deliveryText(const ChatMessage& m) {
  switch(m.status) {
  case ChatMessage::Queued: return t("Waiting to send");
  case ChatMessage::Sent: return notRepeated(m) ? t("Sent, no repeater passed it on") : channels::isChannel(m.destination) ? t("Sent (channels have no ACK)")
                                                                                                                           : t("Sent, waiting for ACK");
  case ChatMessage::Delivered: return t("Delivered");
  case ChatMessage::Failed: return t("Not confirmed");
  default: return t("Received");
  }
}
void drawMessageInfo(const ChatMessage& m) {
  struct Row {
    String name, value;
  } rows[12];
  int n = 0;
  bool group = channels::isChannel(recipient) || isRoom(recipient);
  rows[n++] = {t("From"), m.outgoing ? String(t("You")) : group && m.name[0] ? String(m.name)
                                                                             : nameOf(m.source)};
  if(!m.outgoing && !channels::isChannel(recipient)) rows[n++] = {t("Node"), meshRadio.idText(m.source)};
  rows[n++] = {t("Time"), fullTime(m.timestamp)};
  rows[n++] = {t("State"), deliveryText(m)};
  // Why a direct message got no ACK: a repeater passing one of its attempts on shows it left the board's range.
  if(m.outgoing && m.status == ChatMessage::Failed && !channels::isChannel(m.destination)) rows[n++] = {t("Reason"), m.heard ? t("Passed on, no reply from the node") : t("No repeater heard it: out of range?")};
  else if(notRepeated(m)) rows[n++] = {t("Reason"), t("No repeater heard it: out of range?")};
  String route = hopText(m);
  if(route.length() && m.status != ChatMessage::Failed && !notRepeated(m)) rows[n++] = {t("Route"), route}; // those say it in State and Reason
  if(m.signal) rows[n++] = {t("Signal"), String(m.snr / 4.0f, 1) + " dB SNR · " + String(m.rssi) + " dBm"};
  if(m.heard) rows[n++] = {m.outgoing ? t("Repeated") : t("Copies heard"), String(m.heard) + "×"};
  uint8_t size = (m.pathLen >> 6) + 1, hops = m.pathLen & 63;
  if(m.pathLen != 255 && hops) {
    String path;
    for(uint8_t k = 0; k < hops && (k + 1u) * size <= sizeof(m.path); k++) {
      if(k) path += " ";
      path += hashText(m.path + k * size, size);
    }
    rows[n++] = {t("Path"), path};
  }
  if(m.echoes) {
    String echo;
    for(uint8_t k = 0; k < m.echoes && k < 4; k++) {
      if(k) echo += ", ";
      echo += hashText(m.echo[k].hash, m.echo[k].size) + " " + String(m.echo[k].snr / 4.0f, 1);
    }
    rows[n++] = {t("Repeaters"), echo};
  }
  rows[n++] = {t("Size"), String(strlen(m.text)) + " / " + String(meshRadio.messageLimit(recipient)) + " " + t("bytes")};
  for(int i = 0; i < n && i < 10; i++) { // ten rows fit above the key bar
    int y = 25 + i * 18;
    text(12, y + 13, rows[i].name, textMuted, small);
    textRight(308, y + 13, fit(rows[i].value, 210), textPrimary);
  }
  footer({{"BACK", t("Back")}});
}
void messageMenuStatus(JsonDocument& d) {
  const char* rows[] = {"reply", "info", "map", "copy", "clip", "resend", "delete"}; // in MessageRow order
  d["menu_row"] = rows[messageMenuRow(selected)];
  d["message_info"] = msgInfo;
  d["join_card"] = joinCard;
}
// Joining asks first: anyone can post a link in an open channel, and there is room for a few channels only. The card
// shows what the link is, and warns of a name that promises another channel than its key opens.
void drawJoinCard(const ChatMessage& m) {
  String name, region;
  channels::Channel c;
  if(!messageLink(m, name, c.secret, &region)) return;
  strlcpy(c.name, name.c_str(), sizeof c.name);
  text(12, 42, t("Join this channel?"), textMuted);
  panel(8, 50, 304, 28, surfaceCard, radiusCard);
  icon(privateChannel(c) ? IcLock : IcHash, 24, 64, 7, iconMuted, surfaceCard);
  text(40, 69, fit(name, 264, bold), textPrimary, bold);
  String key = channels::keyHex(c.secret);
  struct {
    String name, value;
  } rows[] = {{t("Type"), channelKind(c)},
              {t("Key"), key.substring(0, 4) + "..." + key.substring(28)},
              {t("Region"), channelRegionText(regions::normalize(region))},
              {t("Your channels"), String(meshRadio.channelCount) + " / " + String(channels::Max)}};
  int y = 97;
  for(auto& r : rows) {
    text(12, y, r.name, textMuted, small);
    textRight(308, y, fit(r.value, 210), textPrimary);
    y += 18;
  }
  bool full = meshRadio.channelCount >= channels::Max, twin = false;
  for(unsigned i = 0; i < meshRadio.channelCount; i++) twin |= !strcasecmp(meshRadio.channelList[i].name, c.name);
  String warning;
  if(full) warning = t("No room for another channel: leave one first");
  else if(name[0] == '#' && !channels::isHashtag(c)) warning = t("Not the open channel of this name: the link has another key");
  else if(twin) warning = t("You are in another channel with this name");
  String lines[2];
  unsigned n = wrap(warning, lines, 2, 296);
  for(unsigned k = 0; k < n; k++) text(12, y + 6 + k * 16, lines[k], full ? bad : warn);
  if(full) footer({{"BACK", t("Cancel")}});
  else footer({{"OK", t("Join")}, {"BACK", t("Cancel")}});
}
// The linked channel's chat; BACK there returns to the chat with the link (linkedBack).
void openLinked(uint64_t id) {
  uint64_t from = recipient;
  chatPicked = msgMenu = joinCard = false;
  recipient = id;
  change(Chat);
  linkedFrom = from;
  linkedTo = id;
}
bool linkedBack() {
  if(page != Chat || !linkedTo || recipient != linkedTo) return false;
  rememberComposer();
  recipient = linkedFrom;
  linkedTo = 0;
  change(Chat, true);
  return true;
}
// The button under a message with a channel link: the channel's chat, or the card that asks before joining.
void openLink(const ChatMessage& m) {
  String name;
  uint8_t key[16];
  if(!messageLink(m, name, key)) return;
  uint64_t id = channels::idOf(key);
  if(meshRadio.channel(id)) {
    openLinked(id);
    return;
  }
  openMessageMenu();
  joinCard = true;
}
void joinLinked(const ChatMessage& m) {
  uint64_t id = 0;
  auto r = meshRadio.joinLink(m.text, &id); // with the link's region
  if(r != MeshRadio::ChannelAdded && r != MeshRadio::ChannelExists) {
    notice(resultText(r), bad);
    return;
  }
  openLinked(id);
  notice(r == MeshRadio::ChannelAdded ? t("Joined ") + nameOf(id) : resultText(r), ok);
}
void drawMessageMenu() {
  const ChatMessage* m = pickedMessage();
  if(!m) {
    textCenter(160, 110, t("The message is no longer here"), textMuted);
    footer({{"BACK", t("Back")}});
    return;
  }
  if(msgInfo) {
    drawMessageInfo(*m);
    return;
  }
  if(joinCard) {
    drawJoinCard(*m);
    return;
  }
  // The message itself on a card above its actions, cut to two lines (one with five actions, to fit above the hint;
  // six get lower rows).
  MessageRow list[7];
  int rows = messageMenuList(list), lineCount = rows > 4 ? 1 : 2, top = 32 + lineCount * 16 + 12, pitch = rows > 5 ? 22 : 25, h = pitch - 2, base = rows > 5 ? 14 : 16;
  String lines[2];
  unsigned shown = wrap(m->text, lines, lineCount, 284);
  panel(8, 25, 304, top - 32, surfaceCard, radiusCard);
  for(unsigned k = 0; k < shown; k++) text(16, 42 + k * 16, lines[k], textMuted);
  selected = constrain(selected, 0, rows - 1);
  for(int i = 0; i < rows; i++) {
    MessageRow row = list[i];
    int y = top + i * pitch + (row == MsgDelete ? buttonGap : 0);
    bool focus = selected == i;
    target(8, y, 304, h, i);
    listRow(y, h, focus);
    if(row == MsgDelete) {
      panel(8, y, 304, h, focus ? bad : badDeep, radiusRowCompact);
      textCenter(160, y + base, deleteArmed ? t("Sure? OK again") : t("Delete message"), focus ? onFill : textPrimary, bold);
      continue;
    }
    String name = row == MsgReply ? t("Reply to ") + String(m->name) : row == MsgInfo ? t("Details")
                                                                     : row == MsgMap  ? t("Show path on map")
                                                                     : row == MsgCopy ? t("Copy into message")
                                                                     : row == MsgClip ? t("Copy to clipboard")
                                                                                      : t("Send again");
    text(24, y + base, fit(name, 270), focus ? textPrimary : textMuted);
  }
  MessageRow row = list[selected];
  String hint = row == MsgReply ? t("Mentions them in your reply") : row == MsgInfo   ? t("Time, delivery, route and signal")
                                                                   : row == MsgMap    ? t("Sender, repeaters and receiver that shared a position")
                                                                   : row == MsgCopy   ? t("Its text into the composer, to edit or forward")
                                                                   : row == MsgClip   ? t("Paste it in any chat: < or MNU there")
                                                                   : row == MsgResend ? t("Sends it once more as a new message")
                                                                                      : t("From this device only");
  text(10, 207, fit(hint, 300, small), textSubtle, small);
  footer({{"OK", row == MsgDelete ? (deleteArmed ? t("Delete") : t("Confirm...")) : t("Choose")}, {"^v", t("Select")}, {"BACK", t("Back")}});
}
// Puts text before (a mention) or after the composer's, within the chat's byte limit; then back to the chat.
bool intoComposer(const String& before, const String& after) {
  String s = before + composer + (composer.length() && after.length() ? " " : "") + after;
  if(s.length() > meshRadio.messageLimit(recipient)) {
    notice(t("UTF-8 byte limit: ") + String(meshRadio.messageLimit(recipient)), warn);
    return false;
  }
  chatPicked = false;
  msgMenu = false;
  change(Chat); // restores the chat's draft (the composer as left), so the text goes in after it
  composer = s;
  return true;
}
// The messages a delete matches: the picked one (UiChat.inc's pickMark) in the open chat.
bool pickedMatch(const ChatMessage& m, uint64_t id) { return belongs(m, id) && sameMessage(m, pickMark); }
void messageMenuKey(int key) {
  if(msgInfo) {
    if(key == Enter || key == KeyHold) msgInfo = false;
    return;
  }
  ChatMessage* m = pickedMessage();
  if(joinCard) {
    if(m && (key == Enter || key == KeyHold)) joinLinked(*m);
    return;
  }
  MessageRow list[7];
  int rows = messageMenuList(list);
  if(!m || !rows) return;
  if(key == KeyUp || key == KeyDown) {
    selected = listMove(selected, rows, key);
    deleteArmed = false;
    return;
  }
  if(key != Enter && key != KeyHold) return;
  MessageRow row = list[constrain(selected, 0, rows - 1)];
  if(row != MsgDelete) deleteArmed = false;
  switch(row) {
  case MsgReply: intoComposer("@[" + String(m->name) + "] ", ""); return;
  case MsgInfo: msgInfo = true; return;
  case MsgMap:
    mapPathBuild(*m, recipient);
    change(Map);
    mapPathShown = true;
    mapPathFit();
    return;
  case MsgCopy: intoComposer("", m->text); return; // an invitation copies as its link
  case MsgClip:
    clipboard = m->text;
    chatPicked = false;
    msgMenu = false;
    change(Chat);
    notice(t("Copied: paste with < or MNU in any chat"), ok);
    return;
  case MsgResend: {
    String text = m->text;
    if(meshRadio.sendMessage(text, recipient)) {
      chatPicked = false;
      msgMenu = false;
      change(Chat);
      notice(t("Message queued"));
    } else notice(t("Cannot send: empty, full queue or radio"), bad);
    return;
  }
  case MsgDelete:
    if(!deleteArmed) {
      deleteArmed = true;
      notice(t("OK again: delete this message"), warn);
      return;
    }
    deleteArmed = false;
    if(meshRadio.eraseHistory(pickedMatch, recipient)) {
      chatPicked = false;
      msgMenu = false;
      change(Chat);
      notice(t("Message deleted"), ok);
    } else notice(t("Messages being sent stay"), warn);
    return;
  }
}
