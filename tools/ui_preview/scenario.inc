// Screens rendered by the preview; the key codes are the production M9 codes.
// Selects an app's row on the M9 home list from the first one; an app in a folder: the folder's tile
// opens the folder, then the app's tile there is selected.
static void tile(const char* id){
 key(0x82);uint8_t o[AppEntriesMax];unsigned n=appsShown(o);int app=-1;for(uint8_t i=0;i<uiAppCount;i++)if(!strcmp(uiApps[i],id))app=i;
 auto pick=[](unsigned i){for(unsigned k=0;k<i;k++)key(0xb6);};
 for(unsigned i=0;i<n;i++)if(o[i]==app){pick(i);return;}
 int f=app<0?-1:appsFolderOf(uint8_t(app));
 for(unsigned i=0;i<n&&f>=0;i++)if(o[i]==(AppFolder|f)){pick(i);key(13);uint8_t in[AppEntriesMax];unsigned m=appsShown(in,f);for(unsigned j=0;j<m;j++)if(in[j]==app){pick(j);return;}}
 printf("FAIL no home tile %s\n",id);exit(1);}
static void scenario(){
 // Settings is always the menu's last item: also when a saved order puts it elsewhere or leaves new apps unnamed.
 {AppMenu m;appsParse("chats settings map {games chess}",m,false);uint8_t last=m.top[m.topCount-1];if((last&AppFolder)||strcmp(uiApps[last],"settings")){fprintf(stderr,"Settings is not the last menu item\n");exit(1);}
  appsParse("",m,false);last=m.top[m.topCount-1];if((last&AppFolder)||strcmp(uiApps[last],"settings")){fprintf(stderr,"Settings is not last in the default menu\n");exit(1);}
  // The default: About just above Settings, the games folder above it with the quick counter first; a saved order moves there once.
  uint8_t about=m.top[m.topCount-2],before=m.top[m.topCount-3];if((about&AppFolder)||strcmp(uiApps[about],"about")){fprintf(stderr,"default: About is not second last\n");exit(1);}
  if(!(before&AppFolder)||strcmp(m.folder[before&~AppFolder].name,"games")||strcmp(uiApps[m.folder[before&~AppFolder].apps[0]],"people")){fprintf(stderr,"default: games folder not above About or counter not in it\n");exit(1);}
  // A saved order from before About: it comes in just above Settings.
  appsParse("chats nodes {games chess} settings",m,false);about=m.top[m.topCount-2];if((about&AppFolder)||strcmp(uiApps[about],"about")){fprintf(stderr,"saved order: About is not second last\n");exit(1);}
  char t[sizeof config.apps]="chats -people {games chess -pet} nodes settings radar";appsCounterToGames(t,sizeof t);
  if(strncmp(t,"chats nodes radar ",18)||!strstr(t," {games -people chess -pet")||strcmp(strchr(t,'}'),"} about settings")){fprintf(stderr,"counter migration: %s\n",t);exit(1);}
  char u[64]="chats people nodes";appsCounterToGames(u,sizeof u);if(strcmp(u,"chats people nodes")){fprintf(stderr,"no folder, unchanged: %s\n",u);exit(1);}}
 // QR codes (channels::qr): the format information (ISO 18004 7.9) is a valid level-M BCH word, read back from the
 // modules. On the boards Arduino.h's bit(b) macro once made it all dark (the preview's Arduino.h defines it too).
 {String link="meshcore://channel/add?name=Public&secret=8b3387e9c5cdea6ac9e5edbaa115cd72";
  static uint8_t qm[channels::QrBytes];int n=channels::qr(link,qm);auto dk=[&](int x,int y){return unsigned(channels::qrDark(qm,n,x,y));};
  unsigned w=0;for(int i=0;i<=5;i++)w|=dk(8,i)<<i;w|=dk(8,7)<<6|dk(8,8)<<7|dk(7,8)<<8;for(int i=9;i<15;i++)w|=dk(14-i,8)<<i;
  unsigned v=w^0x5412,r=v;for(int i=14;i>=10;i--)if(r>>i&1)r^=0x537u<<(i-10);
  if(!n||r||v>>13){fprintf(stderr,"QR format information invalid: %04X\n",w);exit(1);}}
#if   defined(MM_HELTEC_V4)
 auto expect=[](const char* what,const char* part){if(uiStatus().indexOf(part)<0){printf("FAIL %s: %s\n",what,uiStatus().c_str());exit(1);}};
 shot("heltec-role");for(int i=0;i<5;i++)tick(); // the boot choice times out
 // Each screen is reached by name: an open menu times out first, then clicks step through the screens.
 auto go=[&](const char* n){char savedApps[sizeof config.apps];strlcpy(savedApps,config.apps,sizeof savedApps);strlcpy(config.apps,"-dice -quick -people",sizeof config.apps);std::string want=std::string("\"page\":\"")+n+"\"";for(int i=0;i<11&&uiStatus().indexOf("\"menu\":true")>=0;i++)tick();
  for(int i=0;i<60&&uiStatus().indexOf(want.c_str())<0;i++){if(uiStatus().indexOf("\"page\":\"quick\"")>=0||uiStatus().indexOf("\"page\":\"dice\"")>=0||uiStatus().indexOf("\"page\":\"people\"")>=0)key(0x86);else key(13);}expect(n,want.c_str());strlcpy(config.apps,savedApps,sizeof config.apps);};
 for(const char* n:{"home","messages","nodes","chess","radar","gps","wifi","ble","settings","modules","about"}){
  go(n);shot((std::string("heltec-")+n).c_str());if(!strcmp(n,"home")||!strcmp(n,"messages")||!strcmp(n,"gps")){config.hour12=true;tick();shot((std::string("heltec-")+n+"-12h").c_str());config.hour12=false;tick();}if(!strcmp(n,"radar")){key(0xa3);shot("heltec-radar-menu");key(13);key(13);key(0xa3);for(int i=0;i<4;i++)tick();shot("heltec-homing");key(0xa3);key(0xa3);}if(!strcmp(n,"messages")){key(0xa3);shot("heltec-messages-menu");key(13);key(13);key(0xa3);shot("heltec-messages-older");key(13);key(13);key(0xa3);}if(!strcmp(n,"wifi")){key(0xa3);shot("heltec-wifi-on");}
  if(!strcmp(n,"ble")){for(int i=0;i<2&&!bleActive();i++)key(0xa3);if(!bleActive()){printf("FAIL BLE on\n");exit(1);}if(uiStatus().indexOf("\"menu\":true")>=0)key(0x86);shot("heltec-ble-on");for(int i=0;i<2&&bleActive();i++)key(0xa3);if(uiStatus().indexOf("\"menu\":true")>=0)key(0x86);} // the MeshCore- name and the PIN
  key(13);}
 {ChatMessage m;m.source=0xA1B2C3D40000ULL;m.destination=meshRadio.nodeId;strcpy(m.name,"Heltec V4");strcpy(m.text,"How do you copy? 😀 Waiting at the spot in 5 minutes 👍❤️🔥");m.timestamp=time(nullptr);m.id=77;if(ChatMessage* s=meshRadio.historyPush())*s=m;notifications::incoming(m);}shot("heltec-popup");
 // Chess with one button: hold on the list opens the game; click steps through the pieces that can move,
 // hold picks one, click steps through its squares (then "Cancel"), hold plays. Each step checks the UI state.
 {auto sayId=[](unsigned id,const char* body){char t[64];snprintf(t,sizeof t,"\xe2\x99\x9f%04X %s",id,body);chessNet.receive(peerId(0),"Heltec V4",t);};
  auto clickTo=[&](const char* what,int sq){char want[32];snprintf(want,sizeof want,"\"chess_cursor\":%d,",sq);for(int i=0;i<40&&uiStatus().indexOf(want)<0;i++)key(13);expect(what,want);};
  key(13); // closes the message popup
  ChessMatch* g=chessNet.invite(peerId(0),chess::White);sayId(g->id,"yes");
  for(const char* u:{"e2e4","e7e5","g1f3","b8c6"}){if(g->myTurn()){chess::Move mv;if(g->game.pos.parseUci(u,mv))chessNet.move(*g,mv);}else{char b[16];snprintf(b,sizeof b,"%u %s",g->game.plies+1,u);sayId(g->id,b);}}
  chessNet.events=0;for(int i=0;i<9;i++)tick();if(uiStatus().indexOf("\"chess_popup\":true")>=0)key(13);
  go("chess");shot("heltec-chess-list");
  key(0xa3);expect("hold opens the only game","\"chess_game\"");shot("heltec-chess-board");
  clickTo("f1 bishop",5);shot("heltec-chess-piece");key(0xa3);expect("bishop picked","\"chess_held\":5,");shot("heltec-chess-targets");
  clickTo("Cancel after the squares",-1);shot("heltec-chess-cancel");key(0xa3);expect("put back","\"chess_held\":-1,");expect("cursor back on f1","\"chess_cursor\":5,");
  key(0xa3);clickTo("c4",26);shot("heltec-chess-move");key(0xa3);
  if(g->game.plies!=5){printf("FAIL Bc4 by the button: %u plies\n",g->game.plies);exit(1);}
  sayId(g->id,"6 g8f6");tick();expect("their move updates the board, no popup","\"chess_popup\":false");
  for(int i=0;i<40&&uiStatus().indexOf("\"chess_cursor\":-1,")<0;i++)key(13);expect("Game menu after the pieces","\"chess_cursor\":-1,");shot("heltec-chess-gamemenu");
  key(0xa3);expect("game menu","\"chess_menu\":true");shot("heltec-chess-menu");
  key(13);key(13);key(0xa3);expect("Game list","\"page\":\"chess\"");if(uiStatus().indexOf("chess_game")>=0){printf("FAIL game list: %s\n",uiStatus().c_str());exit(1);}
  key(13);expect("click leaves the list for the next game of its folder","\"page\":\"checkers\"");
  chessNet.remove(*g);}
#else
 uiSplash();save(outDir+"/boot.ppm");shot("role-boot");key(0x86);shot("home");key(0x81);shot("threads");
 // MNU on Chats: the list's menu (mark all read); BACK returns to the list.
 key(0x83);if(uiStatus().indexOf("\"page\":\"threads_menu\"")<0){fprintf(stderr,"MNU on Chats did not open its menu: %s\n",uiStatus().c_str());exit(1);}shot("threads-menu");
 key(0x86);if(uiStatus().indexOf("\"page\":\"threads\"")<0){fprintf(stderr,"BACK on the Chats menu left Chats: %s\n",uiStatus().c_str());exit(1);}
 key(13);shot("chat-public");
 // ^ picks a message (then older ones), MNU still opens the chat's menu and BACK returns to the pick, OK opens the message's menu, Details its info; BACK closes the info, the menu, then the pick.
 key(0xb5);key(0xb5);if(uiStatus().indexOf("\"chat_pick\"")<0){fprintf(stderr,"^ did not pick a message: %s\n",uiStatus().c_str());exit(1);}shot("chat-pick");
 key(0x83);if(uiStatus().indexOf("\"page\":\"chat_menu\"")<0||uiStatus().indexOf("\"message_info\"")>=0||uiStatus().indexOf("\"menu_row\":\"scope\"")<0){fprintf(stderr,"MNU with a picked message did not open the chat's menu: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);if(uiStatus().indexOf("\"page\":\"chat\"")<0||uiStatus().indexOf("\"chat_pick\"")<0){fprintf(stderr,"BACK from the chat's menu lost the pick: %s\n",uiStatus().c_str());exit(1);}
 key(13);if(uiStatus().indexOf("\"message_info\":false")<0){fprintf(stderr,"OK on a picked message did not open its menu: %s\n",uiStatus().c_str());exit(1);}shot("message-menu");
 for(int i=0;i<5&&uiStatus().indexOf("\"menu_row\":\"info\"")<0;i++)key(0xb6);key(13);shot("message-info");
 // Show path on map: the message's repeaters that shared a position on the map; BACK returns to the menu, on that row.
 key(0x86);for(int i=0;i<6&&uiStatus().indexOf("\"menu_row\":\"map\"")<0;i++)key(0xb6);if(uiStatus().indexOf("\"menu_row\":\"map\"")<0){fprintf(stderr,"The message menu has no map row: %s\n",uiStatus().c_str());exit(1);}shot("message-menu-map");
 key(13);if(uiStatus().indexOf("\"map_path\"")<0||uiStatus().indexOf("\"hops_located\":1")<0){fprintf(stderr,"Show path on map did not open the path: %s\n",uiStatus().c_str());exit(1);}shot("map-path");
 key(0x86);if(uiStatus().indexOf("\"page\":\"chat_menu\"")<0||uiStatus().indexOf("\"menu_row\":\"map\"")<0){fprintf(stderr,"BACK on the path did not return to the message menu: %s\n",uiStatus().c_str());exit(1);}for(int i=0;i<6&&uiStatus().indexOf("\"menu_row\":\"info\"")<0;i++)key(0xb5);key(13); // the details again, as the line below expects
 key(0x86);key(0x86);if(uiStatus().indexOf("\"page\":\"chat\"")<0||uiStatus().indexOf("\"chat_pick\"")<0){fprintf(stderr,"BACK from the message menu lost the pick: %s\n",uiStatus().c_str());exit(1);}
 // BACK with a message picked leaves the chat at once, letting go of the pick; OK opens the chat again.
 key(0x86);if(uiStatus().indexOf("\"page\":\"threads\"")<0){fprintf(stderr,"BACK with a picked message did not leave the chat: %s\n",uiStatus().c_str());exit(1);}
 key(13);if(uiStatus().indexOf("\"page\":\"chat\"")<0||uiStatus().indexOf("\"chat_pick\"")>=0){fprintf(stderr,"The chat opened again with a picked message: %s\n",uiStatus().c_str());exit(1);}
 // Reply writes the mention into the composer (after the chat's draft is restored); DEL empties it again.
 key(0xb5);key(0xb5);key(13);key(13);if(uiStatus().indexOf("\"page\":\"chat\"")<0||uiStatus().indexOf("\"composer\":\"@[")<0){fprintf(stderr,"Reply did not put the mention into the composer: %s\n",uiStatus().c_str());exit(1);}shot("chat-reply");
 for(int i=0;i<40&&uiStatus().indexOf("\"composer\":\"\"")<0;i++)key(8);
 // @ in a chat: its settings (scope, sound, QR, input language, erase); BACK closes the QR, then returns to the chat.
 key(0x83);if(uiStatus().indexOf("\"page\":\"chat_menu\"")<0){fprintf(stderr,"@ did not open the chat settings: %s\n",uiStatus().c_str());exit(1);}shot("chat-menu");key(0xb6);shot("chat-menu-sound");
 key(0xb6);key(0xb6);key(13);shot("chat-menu-qr");key(0x86);if(uiStatus().indexOf("\"page\":\"chat_menu\"")<0){fprintf(stderr,"BACK on the QR left the chat settings: %s\n",uiStatus().c_str());exit(1);}
 key(0xb6);key(13);shot("chat-menu-erase");key(0x86);if(uiStatus().indexOf("\"page\":\"chat\"")<0){fprintf(stderr,"BACK left the chat settings elsewhere: %s\n",uiStatus().c_str());exit(1);}key(0x86);
 // Channels: the list, a hashtag channel's card, a private channel and its card, adding one, an invitation.
 key(0xb6);shot("threads-channels");key(0xb7);shot("channel-hashtag");key(0x86);
 key(0xb6);key(0xb6);key(0xb7);shot("channel-private");key(0xb7);shot("channel-region");key(13);if(uiStatus().indexOf("\"pick\":\"scope\"")<0){fprintf(stderr,"OK on the card's region did not open the region list: %s\n",uiStatus().c_str());exit(1);}shot("channel-region-list");key(0x86);if(uiStatus().indexOf("\"page\":\"channel\"")<0){fprintf(stderr,"BACK on the region list left the card: %s\n",uiStatus().c_str());exit(1);}key(0xb4);key(0xb6);shot("channel-invite-row");key(13);shot("channel-invite");key(0x86);if(uiStatus().indexOf("\"page\":\"channel\"")<0){fprintf(stderr,"BACK on the card's invite list left the card: %s\n",uiStatus().c_str());exit(1);}key(0xb6);key(13);shot("channel-leave");key(0x86);
 // A private channel's chat: Left no longer opens the card; @ has its invite and leave rows.
 key(0xb6);key(0xb6);key(13);shot("chat-channel");key(0xb4);if(uiStatus().indexOf("\"page\":\"chat\"")<0){fprintf(stderr,"Left in a channel chat left it: %s\n",uiStatus().c_str());exit(1);}key(0x83);shot("chat-menu-private");key(13);if(uiStatus().indexOf("\"pick\":\"scope\"")<0){fprintf(stderr,"OK on Scope did not open the region list: %s\n",uiStatus().c_str());exit(1);}shot("chat-menu-scope-list");key(0x86);if(uiStatus().indexOf("\"page\":\"chat_menu\"")<0){fprintf(stderr,"BACK on the region list left the chat settings: %s\n",uiStatus().c_str());exit(1);}
 // Invite opens a list of the chat contacts; BACK closes it and stays on the Invite row.
 key(0xb6);key(0xb6);key(0xb6);key(0xb6);shot("chat-menu-invite-row");key(13);shot("chat-menu-invite");key(0xb6);shot("chat-menu-invite-next");key(0x86);if(uiStatus().indexOf("\"menu_row\":\"invite\"")<0){fprintf(stderr,"BACK on the invite list left the Invite row: %s\n",uiStatus().c_str());exit(1);}key(0x86);key(0x86);
 // Chats rows by what is highlighted ("add": "Add a channel", always the last row), not by counting.
 auto toThread=[](const String& id){String want="\"thread\":\""+id+"\"";for(int i=0;i<70&&uiStatus().indexOf(want)<0;i++)key(0xb6);if(uiStatus().indexOf(want)<0){printf("FAIL no Chats row %s\n",id.c_str());exit(1);}};
 toThread("add");key(13);shot("channel-add");key(13);key(0x83);for(char ch:std::string("test"))key(ch);shot("channel-add-tag");key(0x83);key(0x86);key(0x86);
 // A channel link in a message: the text is shown as sent, with a button under it. ^ selects the button, then the
 // message; OK on the button asks before joining, with the link's region; BACK returns to the chat with the link.
 {auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};auto must=[](bool ok,const char* why){if(!ok){printf("FAIL channel link: %s: %s\n",why,uiStatus().c_str());exit(1);}};
  String linda="\"recipient\":\""+meshRadio.idText(peerId(5))+"\"";unsigned before=meshRadio.channelCount;
  toThread(meshRadio.idText(peerId(5)));key(13);shot("chat-invite");key(0xb4);must(meshRadio.channelCount==before,"< joined without asking");
  key(0xb5);must(has("\"chat_link_button\":true"),"^ did not select the button");shot("chat-invite-button");
  key(0xb5);must(has("\"chat_link_button\":false"),"^ did not go on to the message");shot("chat-invite-pick");
  key(0xb6);must(has("\"chat_link_button\":true"),"v did not return to the button");
  key(13);must(has("\"join_card\":true")&&meshRadio.channelCount==before,"OK did not ask first");shot("join-card");
  key(0x86);must(has("\"page\":\"chat\"")&&has("\"chat_link_button\":true"),"BACK on the card did not return to the button");
  key(13);key(13);must(meshRadio.channelCount==before+1,"not joined");
  const auto& c=meshRadio.channelList[before];must(!strcmp(c.name,"Hiking")&&!strcmp(c.region,"nl-nh"),"name or region of the link");
  String joined="\"recipient\":\""+meshRadio.idText(c.id)+"\"";
  must(has("\"page\":\"chat\"")&&has(joined.c_str()),"the joined channel did not open");shot("chat-invite-joined");
  key(0x86);must(has("\"page\":\"chat\"")&&has(linda.c_str()),"BACK did not return to the chat with the link");shot("chat-invite-in");
  key(0xb5);key(13);must(has(joined.c_str()),"Open did not open the channel");
  key(0x86);key(0x86);must(has("\"page\":\"threads\""),"BACK in the first chat did not return to Chats");
  // A lookalike (#test with another key) and a full list are told on the card; a full list joins nothing.
  ChatMessage base=meshRadio.history[meshRadio.historyCount-1];base.outgoing=false;base.source=peerId(5);base.destination=meshRadio.nodeId;base.timestamp=time(nullptr);base.id=940;base.status=ChatMessage::Received;strcpy(base.name,"Linda");
  strcpy(base.text,"meshcore://channel/add?name=%23test&secret=aa6aed4006119600124e45601addbd80");if(ChatMessage* s=meshRadio.historyPush())*s=base;
  toThread(meshRadio.idText(peerId(5)));key(13);key(0xb5);key(13);must(has("\"join_card\":true"),"no card for the lookalike");shot("join-card-lookalike");
  unsigned n=meshRadio.channelCount;meshRadio.channelCount=channels::Max;key(0xb6);shot("join-card-full");key(13);must(meshRadio.channelCount==channels::Max&&has("\"join_card\":true"),"a full list joined");meshRadio.channelCount=n;
  key(0x86);key(0x86);
  // In a channel: the button, then the post with its usual menu, Reply first.
  base.destination=wire::Broadcast;base.id=941;if(ChatMessage* s=meshRadio.historyPush())*s=base;
  toThread("ALL");key(13);shot("chat-link-channel");key(0xb5);must(has("\"chat_link_button\":true"),"no button in a channel");key(0xb5);key(13);must(has("\"menu_row\":\"reply\""),"the post's menu does not start with Reply");key(0x86);key(0x86);
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id==940||m.id==941;},0);}
 toThread(meshRadio.idText(peerId(3)));key(13);shot("chat");
 // Merge messages: a sender's messages in a row share one header (config.mergeMessages, Screen & device).
 {String st=uiStatus();int at=st.indexOf("\"recipient\":\"")+13;uint64_t to=strtoull(st.substring(at,at+16).c_str(),nullptr,16);
  ChatMessage base=meshRadio.history[meshRadio.historyCount-1];
  const char* lines[][2]={{"in","Parking is full"},{"in","I'll take the bus 🚌"},{"in","There in 15"},{"out","OK"},{"out","Bring the map please, the one with the canals"},{"out","Found it at home, coming"}};
  const int ago[]={600,540,480,420,400,0}; // the last is 400 s after the one before it: a header of its own
  for(auto& l:lines){ChatMessage m=base;m.timestamp=time(nullptr)-ago[&l-lines];m.uptime=0;m.outgoing=l[0][0]=='o';m.source=m.outgoing?meshRadio.nodeId:to;m.destination=m.outgoing?to:meshRadio.nodeId;strcpy(m.name,m.outgoing?"M9":"John T-Deck");strcpy(m.text,l[1]);m.status=m.outgoing?ChatMessage::Delivered:ChatMessage::Received;m.id=900+(&l-lines);if(ChatMessage* s=meshRadio.historyPush())*s=m;}
  config.mergeMessages=true;key(0xb6);shot("chat-merged");config.mergeMessages=false;key(0xb6);shot("chat-unmerged");
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id>=900&&m.id<906;},0);}
 // Day lines: "Today", "Yesterday" and an older date above the first message of each day; the headers keep the time.
 {String st=uiStatus();int at=st.indexOf("\"recipient\":\"")+13;uint64_t to=strtoull(st.substring(at,at+16).c_str(),nullptr,16);
  ChatMessage base=meshRadio.history[meshRadio.historyCount-1];
  const char* lines[]={"See you at the market","Rain all day here","Back home"};
  const long ago[]={3*86400L,86400L,0};
  for(int k=0;k<3;k++){ChatMessage m=base;m.timestamp=time(nullptr)-ago[k]-60;m.uptime=0;m.outgoing=k==1;m.source=m.outgoing?meshRadio.nodeId:to;m.destination=m.outgoing?to:meshRadio.nodeId;strcpy(m.name,m.outgoing?"M9":"John T-Deck");strcpy(m.text,lines[k]);m.status=m.outgoing?ChatMessage::Delivered:ChatMessage::Received;m.id=920+k;if(ChatMessage* s=meshRadio.historyPush())*s=m;}
  key(0xb6);shot("chat-days");
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id>=920&&m.id<923;},0);}
 // A message nobody passed on (out of range?): a failed direct message without repeats says so in Details; our
 // channel post without a repeat after 30 s gets an orange tick and "no repeat".
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL no repeat: %s: %s\n",why,uiStatus().c_str());exit(1);}};
  String st=uiStatus();int at=st.indexOf("\"recipient\":\"")+13;String toHex=st.substring(at,at+16);uint64_t to=strtoull(toHex.c_str(),nullptr,16);
  ChatMessage base=meshRadio.history[meshRadio.historyCount-1];
  ChatMessage m=base;m.outgoing=true;m.source=meshRadio.nodeId;m.destination=to;m.session=config.bootCounter;m.status=ChatMessage::Failed;m.heard=0;m.tries=3;m.route=ChatMessage::RouteFlood;m.timestamp=time(nullptr)-120;m.uptime=0;m.id=910;strcpy(m.name,"M9");strcpy(m.text,"Are you at the station?");
  if(ChatMessage* s=meshRadio.historyPush())*s=m;
  key(0xb6);shot("chat-failed-alone");key(0xb5);key(13);
  must(uiStatus().indexOf("\"menu_row\":\"resend\"")>=0,"Send again first for a message not confirmed");shot("message-menu-failed");
  for(int i=0;i<4&&uiStatus().indexOf("\"menu_row\":\"info\"")<0;i++)key(0xb6);
  key(13);must(uiStatus().indexOf("\"message_info\":true")>=0,"Details open");shot("message-info-alone");
  for(int i=0;i<4&&uiStatus().indexOf("\"page\":\"chat\"")<0;i++)key(0x86); // not further: BACK there leaves the chat
  must(uiStatus().indexOf("\"page\":\"chat\"")>=0,"back in the chat");
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id==910;},0);
  ChatMessage c=base;c.outgoing=true;c.source=meshRadio.nodeId;c.destination=wire::Broadcast;c.status=ChatMessage::Sent;c.heard=0;c.timestamp=time(nullptr)-60;c.uptime=0;
  must(MeshRadio::notRepeated(c),"a post a minute old without a repeat");
  c.heard=1;must(!MeshRadio::notRepeated(c),"a post a repeater passed on");c.heard=0;
  c.timestamp=time(nullptr)-5;must(!MeshRadio::notRepeated(c),"a post still waiting for its repeat");
  c.timestamp=0;must(MeshRadio::notRepeated(c),"a post read back after a restart");
  // The channel post on screen: to Public, the post, back to this chat.
  key(0x86);key(13); // the chat list starts on its first row, Public
  must(uiStatus().indexOf("\"recipient\":\"ALL\"")>=0||uiStatus().indexOf("\"page\":\"chat\"")>=0,"Public open");
  c.timestamp=time(nullptr)-60;c.id=911;strcpy(c.name,"M9");strcpy(c.text,"Anyone near the harbour?");if(ChatMessage* s=meshRadio.historyPush())*s=c;
  key(0xb6);shot("chat-norepeat");
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id==911;},0);
  for(int row=0;row<20&&uiStatus().indexOf("\"recipient\":\""+toHex)<0;row++){key(0x86);for(int i=0;i<row;i++)key(0xb6);key(13);}
  must(uiStatus().indexOf("\"recipient\":\""+toHex)>=0&&uiStatus().indexOf("\"page\":\"chat\"")>=0,"back in the direct chat");}
 // MNU in a direct chat: its sounds, then Block, which blocks the contact; OK again unblocks; BACK returns to the chat.
 key(0x83);if(uiStatus().indexOf("\"menu_row\":\"sound\"")<0){fprintf(stderr,"A direct chat's menu does not start with its sound: %s\n",uiStatus().c_str());exit(1);}shot("chat-menu-dm");
 for(int i=0;i<6&&uiStatus().indexOf("\"menu_row\":\"block\"")<0;i++)key(0xb6);if(uiStatus().indexOf("\"menu_row\":\"block\"")<0){fprintf(stderr,"A direct chat's menu has no Block row: %s\n",uiStatus().c_str());exit(1);}
 key(13);shot("chat-menu-blocked");if(blocklist::count()!=1){fprintf(stderr,"Block did not block the contact\n");exit(1);}key(13);if(blocklist::count()){fprintf(stderr,"OK again did not unblock\n");exit(1);}
 key(0x86);if(uiStatus().indexOf("\"page\":\"chat\"")<0){fprintf(stderr,"BACK left the direct chat's menu elsewhere: %s\n",uiStatus().c_str());exit(1);}
 for(char ch:std::string("Hello! How are you? Anything new @ 5"))key(ch);key(0xb7);shot("compose");
 // The composer's cursor: < and > move it, typing and DEL work there; < at the start stays in the text.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL cursor: %s: %s\n",why,uiStatus().c_str());exit(1);}};auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  for(int i=0;i<60&&!has("\"composer\":\"\"");i++)key(8);for(char ch:std::string("Helo wrld"))key(ch);
  for(int i=0;i<3;i++)key(0xb4);key('o');must(has("\"composer\":\"Helo world\"")&&has("\"composer_cursor\":7"),"typed at the cursor");
  for(int i=0;i<12;i++)key(0xb4);must(has("\"page\":\"chat\"")&&has("\"composer_cursor\":0"),"< stops at the start, in the text");
  key(8);must(has("\"composer\":\"Helo world\""),"DEL at the start erases nothing");
  for(int i=0;i<3;i++)key(0xb7);key('l');must(has("\"composer\":\"Hello world\""),"> then a letter");
  shot("compose-cursor");
  for(int i=0;i<20;i++)key(0xb7);key(8);must(has("\"composer\":\"Hello worl\"")&&has("\"composer_cursor\":10"),"> to the end, DEL the last");
  for(int i=0;i<20;i++)key(8);must(has("\"composer\":\"\""),"emptied");
  // CTRL breaks the line in typed text (the field grows, up to 6 rows); with nothing typed it opens Settings.
  for(char ch:std::string("One"))key(ch);key(0x90);must(has("\"page\":\"chat\"")&&has("\"composer\":\"One\\n\"")&&has("\"composer_cursor\":4"),"CTRL breaks the line");shot("compose-newline");
  for(char ch:std::string("Two"))key(ch);for(int i=0;i<3;i++)key(0xb4);key(8);must(has("\"composer\":\"OneTwo\""),"DEL joins the lines");key(0x90);
  for(int i=0;i<3;i++)key(0xb7);for(char c='3';c<='6';c++){key(0x90);key(c);}shot("compose-six-rows");
  for(char c='7';c<='9';c++){key(0x90);key(c);}shot("compose-scrolled");
  for(int i=0;i<30;i++)key(0xb4);must(has("\"composer_cursor\":0"),"< to the start");shot("compose-scrolled-top");
  for(int i=0;i<30;i++)key(0xb7);for(int i=0;i<30;i++)key(8);must(has("\"composer\":\"\""),"emptied again");
  String chat=uiStatus();chat=chat.substring(chat.indexOf("\"recipient\":"));chat=chat.substring(0,chat.indexOf(","));
  key(0x90);must(has("\"page\":\"settings\""),"CTRL with nothing typed opens Settings");
  for(int row=0;row<20;row++){key(0x81);for(int i=0;i<row;i++)key(0xb6);key(13);if(has("\"page\":\"chat\"")&&has(chat.c_str()))break;}
  must(has("\"page\":\"chat\"")&&has(chat.c_str()),"back in the chat");}
 for(char ch:std::string("Hello! How are you? Anything new @ 5"))key(ch);key(0x86);key(0x86); // the draft again, as before
 key(0x85);shot("map");
 // MNU on the map lists the nodes with a position, nearest first; OK centres the map on one and rings it.
 key(0x83);if(uiStatus().indexOf("\"pick\":\"nodes\"")<0){fprintf(stderr,"MNU on the map did not open its node list: %s\n",uiStatus().c_str());exit(1);}shot("map-nodes");key(0xb6);key(13);if(uiStatus().indexOf("\"page\":\"map\"")<0){fprintf(stderr,"choosing a node left the map: %s\n",uiStatus().c_str());exit(1);}shot("map-node-focus");
key(0xb7);key(0xb6);shot("map-browse");maps.webTiles=214;maps.webMinZoom=6;maps.webMaxZoom=16;key('L');shot("library");key(0xb6);key(0xb6);shot("library-web");key(0x86);previewAreas=false;key('L');shot("library-web-only");maps.webTiles=0;key(0xb6);shot("library-empty");maps.webCounting=true;key(0xb6);shot("library-counting");maps.webCounting=false;maps.webTiles=214;previewAreas=true;key(0x86);
 tile("nodes");key(13);shot("nodes-menu");key(13);shot("nodes");key(13);shot("node");for(int i=0;i<4;i++)key(0xb7);key(13);shot("node-forget");key(0x86);key(0x86);
 // Track on a repeater's card (a node heard through others): homing on it, asked every few seconds; BACK returns to the card.
 tile("nodes");key(13);key(0xb6);key(0xb6);key(13);key(13);key(0xb7);shot("node-repeater-track");key(13);shot("homing-repeater");key(0x86);shot("homing-repeater-back");
 // A repeater's card and its server page: login, status, CLI replies and the trace (fake answers of the preview).
 tile("nodes");key(13);key(0xb6);key(0xb6);key(13);
 {String want=String("\"selected_node\":\"")+meshRadio.idText(peerId(1))+"\"";for(int i=0;i<8&&uiStatus().indexOf(want)<0;i++)key(0xb6);
  if(uiStatus().indexOf(want)<0){printf("FAIL repeater not in the node list: %s\n",uiStatus().c_str());exit(1);}}
 key(13);shot("node-repeater");key(13);if(uiStatus().indexOf("\"page\":\"remote\"")<0){printf("FAIL server page: %s\n",uiStatus().c_str());exit(1);}shot("remote");key(0x86);key(0x86);key(0x86);
 // MNU on a node's card adds its telemetry permission: off by default, OK steps battery, + position, + sensors, off.
 tile("nodes");key(13);key(13);key(13);key(0x83);key(0xb6);key(0xb6);
 if(uiStatus().indexOf("\"menu_row\":\"telemetry\"")<0||uiStatus().indexOf("\"menu_telemetry\":0")<0){fprintf(stderr,"the card's menu has no telemetry row, off: %s\n",uiStatus().c_str());exit(1);}
 // Right steps up, Left steps down, wrapping; OK changes nothing.
 {int keys[]={0xb7,0xb7,13,0xb7,0xb7,0xb4,0xb4};const char* steps[]={"1","3","3","7","0","7","3"};for(int i=0;i<7;i++){key(keys[i]);if(uiStatus().indexOf(String("\"menu_telemetry\":")+steps[i])<0){fprintf(stderr,"telemetry step %d: %s\n",i,uiStatus().c_str());exit(1);}if(i==1)shot("node-telemetry");}
  key(0xb4);key(0xb4);if(uiStatus().indexOf("\"menu_telemetry\":0")<0){fprintf(stderr,"telemetry back to off: %s\n",uiStatus().c_str());exit(1);}}
 key(0x86);key(0x86);key(0x86);
 // The same row for the node highlighted in a list.
 tile("nodes");key(13);key(13);key(0x83);key(0xb6);key(0xb6);
 if(uiStatus().indexOf("\"menu_row\":\"telemetry\"")<0){fprintf(stderr,"MNU on a node list has no telemetry row: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);key(0x86);key(0x86);
 // Favourites: MNU on Linda (third of the users, heard longest ago) stars her; the list puts her first with a star.
 {auto has=[](const String& s){return uiStatus().indexOf(s)>=0;};
  auto fail=[](const char* what){fprintf(stderr,"%s: %s\n",what,uiStatus().c_str());exit(1);};
  String linda=String("\"selected_node\":\"")+meshRadio.idText(peerId(5))+"\"";
  tile("nodes");key(13);key(13);key(0xb6);key(0xb6);if(!has(linda))fail("Linda is not third of the users");
  key(0x83);key(0xb6);if(!has("\"menu_row\":\"favourite\"")||!has("\"menu_favourite\":false"))fail("no favourite row, off");
  key(13);if(!has("\"menu_favourite\":true")||!meshRadio.contact(peerId(5))->favourite)fail("OK did not star the node");shot("node-favourite-row");
  key(0x86);if(!has("\"page\":\"node_list\"")||!has(linda)||!has("\"selected\":0"))fail("the favourite is not first");shot("nodes-favourite");
  // Typing on Nodes searches every kind by name: "am" finds the repeater and the room; DEL corrects, past the last letter back to Nodes.
  key(0x86);key('a');key('m');if(!has("\"page\":\"node_list\"")||!has("\"node_search\":\"am\""))fail("typing did not search");shot("nodes-search");
  key('x');shot("nodes-search-none");key(8);key(8);if(!has("\"node_search\":\"a\""))fail("DEL did not correct the search");key(8);if(!has("\"page\":\"nodes\""))fail("DEL past the search did not return to Nodes");
  // The search bar above the kinds: Users is selected on entry, Up reaches the bar, OK lists every node, DEL returns to the bar.
  key(0x86);tile("nodes");key(13);if(!has("\"selected\":1"))fail("Users is not selected on entry");
  key(0xb5);if(!has("\"selected\":0"))fail("Up did not reach the search bar");shot("nodes-search-bar");
  key(13);if(!has("\"page\":\"node_list\"")||!has("\"node_search\":\"\""))fail("OK on the bar did not open the search");shot("nodes-search-empty");
  key(8);if(!has("\"page\":\"nodes\"")||!has("\"selected\":0"))fail("DEL on an empty search did not return to the bar");
  // The search finds Linda; P is typed, not "on map"; her card shows the star, BACK returns to the search.
  key('l');key('P');if(!has("\"node_search\":\"lP\""))fail("P was not typed into the search");key(8);key('i');
  if(!has("\"node_bar\":true"))fail("the search opened from the bar left the bar");key(13);if(!has("\"node_bar\":false")||!has(linda))fail("OK on the bar did not go to the best match");
  key(13);if(!has("\"page\":\"node\"")||!has("\"node_search\":\"li\""))fail("the card lost the search");shot("node-favourite");
  // Erase all keeps the favourite; undo brings the others back. Then MNU unstars her again.
  key(0x83);key(0xb6);key(0xb6);key(0xb6);{unsigned before=meshRadio.peerCount;key(13);key(13);if(meshRadio.peerCount!=1||!meshRadio.contact(peerId(5)))fail("erase all did not keep the favourite");
   key(13);if(meshRadio.peerCount!=before)fail("undo did not restore the nodes");}
  key(0x86);if(!has("\"page\":\"nodes\""))fail("BACK after the erase did not return to Nodes");
  key('l');key('i');key(13);key(0x83);key(0xb6);key(0xb7);if(meshRadio.contact(peerId(5))->favourite)fail("the arrow did not unstar the node");
  key(0x86);key(0x86);key(0x86);key(0x86);
  // A kind's list has the bar too: typing searches that kind ("am" is a repeater and a room, not a user), P included;
  // DEL corrects, the list stays. MNU on John (he shared his position) has "Show on map".
  String john=String("\"selected_node\":\"")+meshRadio.idText(peerId(3))+"\"";
  tile("nodes");key(13);key(13);shot("nodes-users");key('j');if(!has("\"page\":\"node_list\"")||!has("\"node_search\":\"j\"")||!has("\"node_kind\":0")||!has(john))fail("typing did not search the users");shot("nodes-users-search");
  key(8);key('a');key('m');if(!has("\"node_search\":\"am\"")||has("\"selected_node\""))fail("the users' search found another kind");shot("nodes-users-search-none");
  key(8);key(8);key(8);if(!has("\"page\":\"node_list\"")||has("\"node_search\""))fail("DEL left the users' list");
  key('p');if(!has("\"node_search\":\"p\""))fail("P was not typed on a kind's list");key(8);
  // The bar is a row above the nodes, as on Nodes: Up from the first node selects it, typing goes there, OK goes to the best match.
  key(0xb5);if(!has("\"node_bar\":true")||has("\"selected_node\""))fail("Up did not reach a kind's search bar");shot("nodes-users-bar");
  key('j');if(!has("\"node_bar\":true")||!has("\"node_search\":\"j\""))fail("typing on the bar");key(13);if(!has("\"node_bar\":false")||!has(john))fail("OK on the bar did not go to John");
  key(0xb5);key(0xb6);if(!has("\"node_bar\":false")||!has(john))fail("Down from the bar did not go to John");key(8);
  key('j');key(0x83);key(0xb6);key(0xb6);key(0xb6);if(!has("\"menu_row\":\"map\""))fail("no map row for a node with a position");shot("nodes-menu-map");
  key(13);if(!has("\"page\":\"map\""))fail("Show on map did not open the map");key(0x86);
  // A user renamed in Chats: the list shows that name after the hops, and the search finds it.
  if(!aliases::set(peerId(3),"Dad"))fail("renaming John");
  tile("nodes");key(13);key(13);shot("nodes-users-alias");key('d');key('a');key('d');if(!has("\"node_search\":\"dad\"")||!has(john))fail("the search did not find John by his name in Chats");
  key(8);key(8);key(8);key(0x86);key(0x86);aliases::set(peerId(3),"");}
 // Nodes: the row under Users opens the channels heard on air; BACK returns to that row, OK on an unknown one asks for its name.
 tile("nodes");key(13);key(0xb6);shot("nodes-air-row");key(13);if(uiStatus().indexOf("\"air_list\":true")<0){fprintf(stderr,"Channels on air did not open: %s\n",uiStatus().c_str());exit(1);}shot("nodes-air");
 // OK shows the details and never joins, however often it is pressed; MNU has the join, or the name to try.
 {auto has=[](const char* v){return uiStatus().indexOf(v)>=0;};auto must=[](bool ok,const char* what){if(!ok){fprintf(stderr,"channels on air: %s: %s\n",what,uiStatus().c_str());exit(1);}};unsigned joinedBefore=meshRadio.channelCount;
  key(13);must(has("\"air_card\":true"),"OK did not open the details");shot("nodes-air-card");key(13);key(13);must(has("\"air_card\":true")&&meshRadio.channelCount==joinedBefore,"OK on the details did something");
  key(0x83);must(has("\"air_menu\":true"),"MNU did not open the menu");shot("nodes-air-menu");key(0x86);must(has("\"air_menu\":false")&&has("\"air_card\":true"),"BACK did not close only the menu");
  key(0xb6);key(0xb6);must(has("\"selected\":2"),"Down on the details did not go to the next channel");shot("nodes-air-card-unknown");key(0x86);must(has("\"air_card\":false")&&has("\"page\":\"channel_add\""),"BACK did not return to the list");
  key(0x83);shot("nodes-air-menu-unknown");key(13);must(has("\"editing\":true"),"the menu did not ask for a name");shot("nodes-air-name");key(0x86);must(meshRadio.channelCount==joinedBefore,"cancelling joined");
  key(0xb5);key(0x83);{auto c=onair::list[0];onair::list[0]=onair::list[1];onair::list[1]=c;key(13);must(meshRadio.channelCount==joinedBefore,"OK joined a channel that had moved away");onair::list[1]=onair::list[0];onair::list[0]=c;}key(0x86);}
 {unsigned listed=onair::count;const char* more[]={"#zaanstreek-waterland","#west-friesland","","","",""};for(int i=0;i<6;i++){auto& c=onair::list[onair::count++];c=onair::Channel();c.hash=0x80+i;strcpy(c.name,more[i]);c.packets=128-i;c.live=true;c.at=fakeMillis-i*4000000;}
  for(int i=0;i<4;i++)key(0xb6);shot("nodes-air-many");onair::count=listed;key(0xb5);}
 key(0x86);if(uiStatus().indexOf("\"page\":\"nodes\"")<0||uiStatus().indexOf("\"selected\":2")<0){fprintf(stderr,"BACK from the channels on air did not return to their row: %s\n",uiStatus().c_str());exit(1);}key(0x86);
 // "Try a name" joins only the channel it was opened on: a name that does not open its packets is refused, also one of
 // a channel in the list; the right one joins.
 {auto must=[](bool ok,const char* what){if(!ok){fprintf(stderr,"trying a name: %s: %s\n",what,uiStatus().c_str());exit(1);}};auto has=[](const char* v){return uiStatus().indexOf(v)>=0;};
  std::vector<onair::Channel> listed(onair::list,onair::list+onair::count);unsigned before=meshRadio.channelCount;
  uint8_t k[32]={},plain[32]={1,2,3,4,0},packet[64];channels::hashtagSecret("#zqpreviewzq",k);memcpy(plain+5,"Ann: hello",10);packet[0]=channels::hashOf(k);int n=mesh::Utils::encryptThenMAC(k,packet+1,plain,15);
  onair::note(packet,n+1,false,-90,5);int at=-1;for(unsigned i=0;i<onair::count;i++)if(onair::list[i].hash==packet[0]&&!onair::list[i].name[0])at=i;must(at>=0,"the packet is not listed");
  auto type=[](const char* name){for(int i=0;i<20;i++)key(8);for(const char* c=name;*c;c++)key(*c);};
  tile("nodes");key(13);key(0xb6);key(13);for(int i=0;i<at;i++)key(0xb6);key(0x83);key(13);must(has("\"editing\":true"),"no name asked");
  type("wrong");key(13);must(has("\"editing\":true")&&meshRadio.channelCount==before,"a wrong name was not refused");shot("nodes-air-name-wrong");
  type("test");key(13);must(has("\"editing\":true")&&meshRadio.channelCount==before,"another channel's name was not refused");
  type("zqpreviewzq");shot("nodes-air-name-fits");key(13);must(has("\"page\":\"chat\"")&&meshRadio.channelCount==before+1,"the right name did not join");
  meshRadio.channelCount=before;onair::count=listed.size();for(unsigned i=0;i<listed.size();i++)onair::list[i]=listed[i];}
 // The Nodes menu (MNU): my contact as the MeshCore app's QR code, and erasing every node after a second OK.
 tile("nodes");key(13);key(0x83);if(uiStatus().indexOf("\"page\":\"nodes_menu\"")<0){fprintf(stderr,"MNU did not open the Nodes menu: %s\n",uiStatus().c_str());exit(1);}shot("nodes-tools");
 key(13);if(uiStatus().indexOf("\"menu_qr\":true")<0){fprintf(stderr,"OK did not show the contact QR: %s\n",uiStatus().c_str());exit(1);}shot("nodes-my-qr");
 key(0x86);if(uiStatus().indexOf("\"page\":\"nodes_menu\"")<0||uiStatus().indexOf("\"menu_qr\":false")<0){fprintf(stderr,"BACK on the QR left the Nodes menu: %s\n",uiStatus().c_str());exit(1);}
 {unsigned before=meshRadio.peerCount;key(0xb6);shot("nodes-erase-row");key(13);if(meshRadio.peerCount!=before||uiStatus().indexOf("\"menu_row\":\"erase\"")<0){fprintf(stderr,"the first OK erased nodes: %s\n",uiStatus().c_str());exit(1);}shot("nodes-erase");
  // The second OK erases; for a minute the button undoes it and puts every node back.
  key(13);if(meshRadio.peerCount||uiStatus().indexOf("\"undo\":0")>=0){fprintf(stderr,"the second OK did not erase with an undo: %s\n",uiStatus().c_str());exit(1);}shot("nodes-undo");
  key(13);if(meshRadio.peerCount!=before||uiStatus().indexOf("\"undo\":0")<0){fprintf(stderr,"undo did not restore the nodes: %u of %u %s\n",meshRadio.peerCount,before,uiStatus().c_str());exit(1);}
  key(0x86);if(uiStatus().indexOf("\"page\":\"nodes\"")<0||meshRadio.peerCount!=before){fprintf(stderr,"BACK did not return to Nodes untouched: %s\n",uiStatus().c_str());exit(1);}key(0x86);}
 {String link=channels::contactLink("M9 Test","5a1f0c9e77d24b0e8a41c3f2d9b6e0717a3c55e2b1d04f86c9e2a7b3d1f06e44");
  if(link!="meshcore://contact/add?name=M9%20Test&public_key=5a1f0c9e77d24b0e8a41c3f2d9b6e0717a3c55e2b1d04f86c9e2a7b3d1f06e44&type=1"){fprintf(stderr,"contact link: %s\n",link.c_str());exit(1);}}
 tile("nav");key(13);shot("sensors");
 // Navigation: the GPS switch, then BACK returns where the page was opened (the menu tile, the settings row).
 {bool gps=config.gps;key(13);if(config.gps==gps){printf("FAIL GPS switch in navigation\n");exit(1);}shot("sensors-gps");key(13);
  key(0x86);if(uiStatus().indexOf("\"page\":\"home\"")<0||uiStatus().indexOf("\"selected\":3,")<0){printf("FAIL back from navigation to the menu: %s\n",uiStatus().c_str());exit(1);}
  key(0x90);key(0xb6);key(0xb6);key(13);key(0x86);if(uiStatus().indexOf("\"page\":\"settings\"")<0||uiStatus().indexOf("\"selected\":2,")<0){printf("FAIL back from GPS to the settings: %s\n",uiStatus().c_str());exit(1);}}
 // Network of your city (site feature card): a catalogue profile under test, the saved one comes back on a restart.
 {RadioProfile saved=config.radio(),test;test.frequency=868.731f;test.bandwidth=62.5f;test.sf=7;test.cr=7;
  RadioProfile before;before.frequency=869.525f;before.bandwidth=250;before.sf=11;before.cr=5;
  config.trial=before;config.setRadio(test);key(0x90);key(13);for(int i=0;i<13;i++)key(0xb6);shot("radio-test");key(0xb6);if(uiStatus().indexOf("\"selected\":14")<0){fprintf(stderr,"The airtime row is not row 14: %s\n",uiStatus().c_str());exit(1);}shot("radio-airtime");key(0xb5);
  key(0x86);config.trial=RadioProfile();config.setRadio(saved);}
 // Radio area (mesh/RadioArea.h): OK on the row under the name opens the list; the boot flow shows it while none is
 // chosen. Choosing the United States moves the radio to the USA preset and opens the US presets (USA marked); the
 // choice there is saved at once and returns to the Radio page. BACK on that list keeps USA.
 {config.area=radioarea::Unset;key(0x90);key(13);key(0xb6);if(uiStatus().indexOf("\"selected\":1,")<0){fprintf(stderr,"The area row is not row 1: %s\n",uiStatus().c_str());exit(1);}
  shot("radio-area");key(13);if(uiStatus().indexOf("\"page\":\"area\"")<0){fprintf(stderr,"OK on Radio area did not open the list: %s\n",uiStatus().c_str());exit(1);}
  RadioProfile saved=config.radio();char was[sizeof config.preset];strcpy(was,config.preset);
  shot("area-pick");for(int i=0;i<3;i++)key(0xb5);shot("area-pick-us");key(13);if(config.area!=radioarea::UnitedStates||fabsf(config.frequency-910.525f)>.001f||uiStatus().indexOf("\"page\":\"radio\"")<0){fprintf(stderr,"United States did not apply the USA preset: %s %.3f\n",uiStatus().c_str(),config.frequency);exit(1);}
  if(uiStatus().indexOf("\"pick\":\"preset\"")<0){fprintf(stderr,"the US presets did not open after the country: %s\n",uiStatus().c_str());exit(1);}shot("radio-preset-list-us");
  key(0xb6);key(13);if(fabsf(config.frequency-927.875f)>.001f||strcmp(config.preset,"USA - Southern California")||uiStatus().indexOf("\"pick\"")>=0||uiStatus().indexOf("\"selected\":2,")<0){fprintf(stderr,"Southern California was not saved from the list: %s %.3f %s\n",uiStatus().c_str(),config.frequency,config.preset);exit(1);}
  key(0xb5);key(13);for(int i=0;i<12;i++)key(0xb5);key(13);if(uiStatus().indexOf("\"pick\":\"preset\"")>=0){fprintf(stderr,"Canada (one preset) opened a preset list: %s\n",uiStatus().c_str());exit(1);}
  if(config.area!=radioarea::Canada||strcmp(config.preset,"Canada")){fprintf(stderr,"Canada did not take its preset: %s %s\n",uiStatus().c_str(),config.preset);exit(1);}
  key(0x86);key(0x82);
  config.area=radioarea::Europe;config.setRadio(saved);strcpy(config.preset,was);}
 // Regional presets: the first row shows the preset the radio settings match; <> on it changes nothing (OK opens
 // the list, below); a changed CR leaves no preset (Custom).
 {key(0x90);key(13);key(0xb6);key(0xb6);if(uiStatus().indexOf("\"radio_preset\":\"Netherlands\"")<0){printf("FAIL default preset Netherlands: %s\n",uiStatus().c_str());exit(1);}key(0xb7);shot("radio-preset");
  if(uiStatus().indexOf("\"radio_preset\":\"Netherlands\"")<0){printf("FAIL <> changed the preset: %s\n",uiStatus().c_str());exit(1);}
  for(int i=0;i<4;i++)key(0xb6);key(0xb7);key(0xb7);if(uiStatus().indexOf(String("\"radio_preset\":\"")+tr("Custom")+"\"")<0){printf("FAIL preset after a changed CR: %s\n",uiStatus().c_str());exit(1);}key(0x86);key(0x86);}
 // OK on the preset opens the list of presets; the row below Netherlands is Netherlands (Limburg).
 {key(0x90);key(13);key(0xb6);key(0xb6);key(13);if(uiStatus().indexOf("\"pick\":\"preset\"")<0){fprintf(stderr,"OK on the preset did not open the preset list: %s\n",uiStatus().c_str());exit(1);}shot("radio-preset-list");key(0xb6);key(13);if(uiStatus().indexOf("\"radio_preset\":\"Netherlands (Limburg)\"")<0){fprintf(stderr,"the preset list did not choose the next preset: %s\n",uiStatus().c_str());exit(1);}
  // Netherlands sets the scope nl (Limburg has none: the region stays).
  if(uiStatus().indexOf("\"radio_region\":\"\"")<0){fprintf(stderr,"Limburg changed the region: %s\n",uiStatus().c_str());exit(1);}
  key(13);key(0xb5);key(13);if(uiStatus().indexOf("\"radio_preset\":\"Netherlands\"")<0||uiStatus().indexOf("\"radio_region\":\"nl\"")<0){fprintf(stderr,"Netherlands did not set the scope nl: %s\n",uiStatus().c_str());exit(1);}
  key(0x86);key(0x86);}
 // Custom, the first row of the preset list, types the frequency (any region: 150-960 MHz) and goes on to BW.
 {key(0x90);key(13);key(0xb6);key(0xb6);key(13);for(int i=0;i<40&&uiStatus().indexOf("\"selected\":0,")<0;i++)key(0xb5);shot("radio-preset-custom");key(13);
  if(uiStatus().indexOf("\"editing\":true")<0){fprintf(stderr,"Custom did not open the frequency editor: %s\n",uiStatus().c_str());exit(1);}
  for(int i=0;i<8;i++)key(8);key('9');key('9');key('9');key(13);if(uiStatus().indexOf("\"editing\":true")<0){fprintf(stderr,"999 MHz was taken: %s\n",uiStatus().c_str());exit(1);}
  for(int i=0;i<8;i++)key(8);for(char ch:std::string("915.8"))key(ch);key(13);if(uiStatus().indexOf("\"editing\":true")<0){fprintf(stderr,"915.8 MHz was taken in Europe: %s\n",uiStatus().c_str());exit(1);}
  for(int i=0;i<8;i++)key(8);for(char ch:std::string("868x,8"))key(ch);shot("radio-frequency-type");key(13);
  if(uiStatus().indexOf("\"editing\":false")<0||uiStatus().indexOf("\"selected\":4,")<0||uiStatus().indexOf("\"radio_frequency\":\"868.800\"")<0||uiStatus().indexOf(String("\"radio_preset\":\"")+tr("Custom")+"\"")<0){fprintf(stderr,"the typed frequency did not reach the draft: %s\n",uiStatus().c_str());exit(1);}
  shot("radio-custom");key(0x86);key(0x86);}
 key(0x90);shot("settings");key(13);key(0xb6);key(0xb6);key(0xb6);key(0xb7);shot("radio");for(int i=0;i<7;i++)key(0xb6);key(0xb7);shot("radio-hash");key(0xb6);key(0xb6);key(13);shot("radio-regions");key(0xb5);shot("radio-region");key(13);if(uiStatus().indexOf("\"pick\":\"region\"")<0){fprintf(stderr,"OK on Region did not open the region list: %s\n",uiStatus().c_str());exit(1);}shot("radio-region-list");key(0xb5);key(13);for(int i=0;i<3;i++)key(8);for(char ch:std::string("ams"))key(ch);shot("radio-region-type");key(0x86);key(0x86);key(0x86);if(uiStatus().indexOf("\"page\":\"settings\"")<0){fprintf(stderr,"BACK twice did not discard the radio changes: %s\n",uiStatus().c_str());exit(1);}key(0xb6);key(13);if(uiStatus().indexOf("\"page\":\"display\"")<0){fprintf(stderr,"Settings did not open Screen & device: %s\n",uiStatus().c_str());exit(1);}for(int i=0;i<11;i++)key(0xb6);key(0xb7);shot("display-battery");for(int i=0;i<11;i++)key(0xb5);shot("display");key(0x86);key(0x86);
 // The theme (ui/Theme.h), row 2 (checked by the line under the status bar, another colour in each): shown while it is being chosen, gone again when the draft is discarded, kept by Save.
 {auto corner=[]{return hardware.canvas->getPixel(2,20);};uint8_t was=config.theme;uint16_t page=corner();
  auto open=[]{key(0x90);key(0xb6);key(13);key(0xb6);key(0xb6);};
  open();key(0xb7);shot("display-theme");if(corner()==page){fprintf(stderr,"The chosen theme is not shown before Save\n");exit(1);}
  key(0x86);key(0x86);if(config.theme!=was||corner()!=page){fprintf(stderr,"BACK twice did not return the theme: %s\n",uiStatus().c_str());exit(1);}
  open();key(13);if(uiStatus().indexOf("\"selected\":2,")<0){fprintf(stderr,"OK with nothing changed left the row: %s\n",uiStatus().c_str());exit(1);}
  key(0xb7);key(13);if(uiStatus().indexOf("\"selected\":19,")<0||config.theme!=was){fprintf(stderr,"OK on a value did not go to Save: %s\n",uiStatus().c_str());exit(1);}shot("display-ok-save");key(13);if(config.theme!=(was+1)%themeCount||corner()==page){fprintf(stderr,"Save did not keep the theme (%d): %s\n",config.theme,uiStatus().c_str());exit(1);}
  config.theme=was;key(0x82);}
 // Time zone (core/TimeZone.h): row 7 steps through the zones (Fixed first, then west to east), row 8 is the UTC
 // offset, typed only with Fixed; a zone shows its offset now.
 {key(0x90);key(0xb6);key(13);for(int i=0;i<7;i++)key(0xb6);if(uiStatus().indexOf("\"selected\":7,")<0){fprintf(stderr,"Time zone is not row 7: %s\n",uiStatus().c_str());exit(1);}
  key(13);if(uiStatus().indexOf("\"pick\":\"zone\"")<0){fprintf(stderr,"OK on Time zone did not open the list: %s\n",uiStatus().c_str());exit(1);}
  for(int i=0;i<16;i++)key(0xb6);shot("display-timezone-list");key(13);if(uiStatus().indexOf("\"pick\"")>=0||uiStatus().indexOf("\"selected\":7,")<0){fprintf(stderr,"choosing a zone did not return to row 7: %s\n",uiStatus().c_str());exit(1);}shot("display-timezone");key(0xb6);int16_t was=config.utcOffset;key(0xb7);shot("display-timezone-offset");key(0xb6);key(0xb7);shot("display-time-format");for(int i=0;i<7;i++)key(0xb6);shot("display-quiet-12h");for(int i=0;i<6;i++)key(0xb5);if(uiStatus().indexOf("\"selected\":10,")<0){fprintf(stderr,"Units is not row 10: %s\n",uiStatus().c_str());exit(1);}key(0xb7);shot("display-units");
  for(int i=0;i<9;i++)key(0xb6);
  if(uiStatus().indexOf("\"selected\":19,")<0){fprintf(stderr,"Save is not row 19: %s\n",uiStatus().c_str());exit(1);}key(13);if(!config.imperial){fprintf(stderr,"Imperial was not saved\n");exit(1);}
  if(!config.hour12){fprintf(stderr,"The 12-hour format was not saved\n");exit(1);}
  if(config.zone!=zones::CentralEurope||config.utcOffset!=was){fprintf(stderr,"Central Europe was not saved (zone %d, offset %d): %s\n",config.zone,config.utcOffset,uiStatus().c_str());exit(1);}
  config.zone=zones::Fixed;key(0x82);
  // In feet and miles: a node's distance on its card and the map scale bar (both from ui/Units.h).
  key(0x85);shot("map-imperial");key(0x82);config.imperial=false;}
 // The 12-hour format (ui/TimeText.h): midnight, noon and an evening time, the status bar, the lists and a chat.
 {auto same=[](const String& got,const char* want){if(got!=want){fprintf(stderr,"12-hour text: %s, not %s\n",got.c_str(),want);exit(1);}};
  same(timetext::time(0,5),"12:05 AM");same(timetext::time(12,0),"12:00 PM");same(timetext::time(21,5,7),"9:05:07 PM");same(timetext::time(11,59),"11:59 AM");same(timetext::time(21,5,-1,false),"21:05");same(timetext::time(0,5,-1,false),"0:05");
  key(0x81);shot("threads-12h");key(13);shot("chat-12h");key(0x82);config.hour12=false;}
 // The device name: the first row of Radio (OK types it; a typed region still goes to the region, above).
 key(0x90);key(13);if(uiStatus().indexOf("\"page\":\"radio\"")<0||uiStatus().indexOf("\"selected\":0,")<0){fprintf(stderr,"Radio does not open on the name: %s\n",uiStatus().c_str());exit(1);}
 key(13);if(uiStatus().indexOf("\"editing\":true")<0){fprintf(stderr,"OK on the name did not open the editor: %s\n",uiStatus().c_str());exit(1);}
 key('Z');shot("radio-name");key(13);if(uiStatus().indexOf("\"editing\":false")<0||uiStatus().indexOf("Z\",\"radio_region")<0){fprintf(stderr,"the typed name did not reach the draft: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);key(0x86);if(uiStatus().indexOf("\"page\":\"settings\"")<0){fprintf(stderr,"BACK twice did not discard the name: %s\n",uiStatus().c_str());exit(1);}
 // Screen & device: quiet hours on, from 22:00 until 07:00; BACK twice discards the draft.
 key(0x90);key(0xb6);key(13);for(int i=0;i<14;i++)key(0xb6);key(0xb7);key(0xb6);if(uiStatus().indexOf("\"page\":\"display\"")<0){printf("FAIL Screen & device: %s\n",uiStatus().c_str());exit(1);}shot("display-quiet");key(0xb6);key(0xb6);shot("display-merge");key(0xb6);if(uiStatus().indexOf("\"selected\":18,")<0){fprintf(stderr,"Save is not row 18: %s\n",uiStatus().c_str());exit(1);}shot("display-save");key(0x86);key(0x86);
 key(0x90);key(0xb6);key(0xb6);key(13);if(uiStatus().indexOf("\"page\":\"gps_settings\"")<0){printf("FAIL Settings row 2 does not open GPS: %s\n",uiStatus().c_str());exit(1);}shot("gps-settings");key(0xb6);key(0xb6);key(0xb7);key(0xb7);shot("gps-precision");key(0xb6);if(uiStatus().indexOf("\"selected\":3,")<0){fprintf(stderr,"Save is not GPS row 3: %s\n",uiStatus().c_str());exit(1);}key(0x86);key(0x86);
 tile("battery");key(13);if(uiStatus().indexOf("\"page\":\"battery\"")<0){fprintf(stderr,"Home did not open Battery: %s\n",uiStatus().c_str());exit(1);}shot("battery");key(0xb7);shot("battery-48h");key(0x86);if(uiStatus().indexOf("\"page\":\"home\"")<0){fprintf(stderr,"BACK from Battery did not return home: %s\n",uiStatus().c_str());exit(1);}
 tile("packets");key(13);if(uiStatus().indexOf("\"page\":\"packets\"")<0){fprintf(stderr,"Home did not open Packets: %s\n",uiStatus().c_str());exit(1);}shot("packets");key(0xb6);key(0xb6);key(0x83);shot("packets-frozen");key(13);if(uiStatus().indexOf("\"packet_info\":true")<0){fprintf(stderr,"OK did not open the packet details: %s\n",uiStatus().c_str());exit(1);}shot("packets-info");key(0x86);if(uiStatus().indexOf("\"page\":\"packets\"")<0||uiStatus().indexOf("\"packet_info\":false")<0){fprintf(stderr,"BACK did not close the packet details: %s\n",uiStatus().c_str());exit(1);}key(0xb6);key(0xb6);key(0xb6);key(13);shot("packets-info-advert");key(0xb6);key(0xb6);key(0xb6);key(0xb6);shot("packets-info-advert-scrolled");key(0x86);key(0xb5);key(0xb5);key(13);shot("packets-info-trace");key(0x86);key(0xb6);key(0xb6);key(0xb6);key(0xb6);key(13);shot("packets-info-msg");key(0x86);key(0x83);
 // Scroll acceleration: quick keyboard presses step further (2 rows from the 4th, 4 from the 8th) and stop at the
 // end; keys from USB (uikey, these checks) keep one row each.
 for(int i=0;i<20;i++)key(0xb5);for(int i=0;i<10;i++)key(0xb6);if(uiStatus().indexOf("\"selected\":10,")<0){fprintf(stderr,"uikey Down accelerated: %s\n",uiStatus().c_str());exit(1);}
 for(int i=0;i<20;i++)key(0xb5);for(int i=0;i<6;i++)uiKeyboardKey(0xb6);if(uiStatus().indexOf("\"selected\":9,")<0){fprintf(stderr,"Quick keyboard Down did not accelerate (3x1 + 3x2 = 9): %s\n",uiStatus().c_str());exit(1);}
 for(int i=0;i<10;i++)uiKeyboardKey(0xb6);if(uiStatus().indexOf("\"selected\":13,")<0){fprintf(stderr,"A fast run did not stop at the last packet: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);
 tile("spectrum");key(13);if(uiStatus().indexOf("\"page\":\"spectrum\"")<0){fprintf(stderr,"Home did not open Spectrum: %s\n",uiStatus().c_str());exit(1);}shot("spectrum");key(0xb6);shot("spectrum-full");key(0x86);
 tile("connect");key(13);key(13);shot("wifi-ap");key(0xb7);shot("wifi-qr");key(0xb7);shot("wifi-qr-page");key(0x86);key(0xb6);key(13);shot("internet");key(13);key(0xb6);key(13);tile("health");key(13);if(uiStatus().indexOf("\"page\":\"diagnostics\"")<0){fprintf(stderr,"Home did not open Module health: %s\n",uiStatus().c_str());exit(1);}shot("diagnostics");{const bool gps=config.gps;config.gps=false;shot("diagnostics-gps-off");config.gps=gps;}tile("help");key(13);if(uiStatus().indexOf("\"page\":\"help\"")<0){fprintf(stderr,"Home did not open Keys & help: %s\n",uiStatus().c_str());exit(1);}shot("help");key(13);shot("help-layout");key(0x86);key(13);shot("help-layout");key(0x86);tile("about");key(13);if(uiStatus().indexOf("\"page\":\"about\"")<0){fprintf(stderr,"Home did not open About: %s\n",uiStatus().c_str());exit(1);}shot("about");key(13);shot("about-credits");key(0x86);
 // Connections with Bluetooth on: the MeshCore- name the phone apps see, then off again.
 key(0x90);for(int i=0;i<3;i++)key(0xb6);key(13);key(0xb6);key(0xb6);key(13);
 if(!bleActive()||uiStatus().indexOf("\"page\":\"network\"")<0){printf("FAIL Bluetooth on: %s\n",uiStatus().c_str());exit(1);}shot("network-ble");key(13);if(uiStatus().indexOf("Restart to save battery")<0){fprintf(stderr,"No restart notice after Bluetooth off: %s\n",uiStatus().c_str());exit(1);}shot("network-ble-off");key(0x86);key(0x86);
 config.hour12=true;key(0x88);shot("locked-12h");config.hour12=false;tick();shot("locked");
 // Two OK presses within a second unlock as the hold does; one OK, or two far apart, do not.
 key(13);if(uiStatus().indexOf("\"locked\":true")<0){printf("FAIL one OK unlocked\n");exit(1);} // key() ticks 1 s
 key(13);if(uiStatus().indexOf("\"locked\":true")<0){printf("FAIL slow OK presses unlocked\n");exit(1);}fakeMillis+=1500;
 uiKey(13);fakeMillis+=300;uiKey(13);tick();if(uiStatus().indexOf("\"locked\":false")<0){printf("FAIL two OK presses did not unlock: %s\n",uiStatus().c_str());exit(1);}
 key(0x88);key(0xa3);key(0x82);
 for(int i=0;i<5;i++)key(0xb6);shot("home-radar");for(int i=0;i<3;i++)key(0xb6);shot("home-scrolled");for(int i=0;i<3;i++)key(0xb5);key(13);shot("radar");key(0xb6);key(0xb6);shot("radar-select");key(0xb5);key(0xb5);key(0xb5);shot("radar-long");key(0xb6);key(13);shot("homing");key(0x86);shot("radar-back");key(0xb7);shot("motion");key('b');for(int i=0;i<4;i++)tick();shot("motion-beacon");key('b');key(0xb7);key(0x86);
 // Solitaire: the ninth home tile; hints, a held run and the key sheet.
 tile("solitaire");shot("home-solitaire");key(13);
 // A fixed game, the same on every computer and whatever came before (gameDeal: random() ^ millis()).
 nextRandom=1144246096L^long(fakeMillis);key('n');for(int i=0;i<5;i++)tick(); // the notice goes
 shot("solitaire");for(int i=0;i<12;i++){key('p');key(' ');}shot("solitaire-played");
 key(0xb5);key(0xb5);key(0xb6);key(0xb5);key(0xb6);key(0xb7);key(0xb5);key(0xb5);shot("solitaire-select"); // three cards of the second column
 key(13);if(uiStatus().indexOf("\"game_held_count\":3")<0){fprintf(stderr,"OK did not take the three selected cards: %s\n",uiStatus().c_str());exit(1);}shot("solitaire-taken");key(0xb7);shot("solitaire-held");key(0x86);key('h');shot("solitaire-help");key(0x86);key(0x86);
 // Chess: the tenth home tile, the list, a challenge, a game with a held piece, promotion and a won game.
 {auto sayId=[](int peer,const char* name,unsigned id,const char* body){char t[64];snprintf(t,sizeof t,"\xe2\x99\x9f%04X %s",id,body);chessNet.receive(peerId(peer),name,t);};
  auto play=[&](int peer,const char* name,ChessMatch* m,std::initializer_list<const char*> moves){for(const char* u:moves){if(m->myTurn()){chess::Move mv;if(m->game.pos.parseUci(u,mv))chessNet.move(*m,mv);}else{char b[16];snprintf(b,sizeof b,"%u %s",m->game.plies+1,u);sayId(peer,name,m->id,b);}}};
  tile("chess");shot("home-chess");key(13);shot("chess-empty");key(13);shot("chess-pick");key(0xb7);shot("chess-pick-white");key(13);shot("chess-inviting");
  ChessMatch* a=nullptr;for(auto& m:chessNet.matches)if(m.state==ChessMatch::Inviting)a=&m;
  sayId(0,"Heltec V4",a->id,"yes");play(0,"Heltec V4",a,{"e2e4","e7e5","g1f3","b8c6","f1c4","g8f6"});
  shot("chess-italian");key(0x86);key(13);for(int i=0;i<3;i++)key(0xb6);key(13);key(0xb7);key(0xb5);key(0xb5);shot("chess-held");key(0x86);key('h');shot("chess-help");key(0x86);key(0x86);
  ChessMatch* b=chessNet.invite(peerId(5),chess::White);sayId(5,"Linda",b->id,"yes");play(5,"Linda",b,{"e2e4","e7e5","d1h5","b8c6","f1c4","g8f6","h5f7"});
  ChessMatch* c=chessNet.invite(peerId(0),chess::White);sayId(0,"Heltec V4",c->id,"yes");play(0,"Heltec V4",c,{"a2a4","b7b5","a4b5","a7a6","b5a6","c8b7","a6b7","b8c6"});
  sayId(3,"John T-Deck",0x4B1D,"new w · Murmur chess");
  auto openList=[&](int row){tile("chess");key(13);for(int k=0;k<row;k++)key(0xb6);};
  openList(0);shot("chess-list");
  for(int i=1;i<=4;i++){openList(i);key(13);char n[32];snprintf(n,sizeof n,"chess-open%d",i);shot(n);}
  // An undelivered move and a draw offer from the other player.
  a->outStatus=ChatMessage::Failed;for(int i=1;i<=4;i++){openList(i);key(13);if(uiStatus().indexOf("\"chess_cursor\":\"f6\"")>=0){shot("chess-failed");break;}}
  a->outStatus=ChatMessage::Delivered;sayId(0,"Heltec V4",a->id,"draw?");shot("chess-draw-offer");
  // The game with the pawn on b7 opens with the cursor on c6: take b7, go to a8 and choose the piece.
  for(int i=1;i<=4;i++){openList(i);key(13);if(uiStatus().indexOf("\"chess_cursor\":\"c6\"")>=0){key(0xb4);key(0xb5);key(13);key(0xb4);key(0xb5);shot("chess-promo-target");key(13);key(0xb7);shot("chess-promotion");key(13);shot("chess-promoted");break;}}
  key(0x82);
  // Rated results: my signature (made in ChessNet::tick), theirs as a message, the change on the board and
  // the rating tab with two games.
  {auto sayLong=[](int peer,const char* name,unsigned id,const char* body){char t[160];snprintf(t,sizeof t,"\xe2\x99\x9f%04X %s",id,body);chessNet.receive(peerId(peer),name,t);};
   char sig[rating::SigTextSize+1],body[128];uint8_t raw[64];memset(raw,0x33,64);rating::sigText(raw,sig);
   ChessMatch* d=chessNet.invite(peerId(3),chess::White);sayId(3,"John T-Deck",d->id,"yes");play(3,"John T-Deck",d,{"f2f3","e7e5","g2g4","d8h4"});
   for(int i=0;i<2;i++){chessNet.tick();tick();}
   snprintf(body,sizeof body,"sig 1791140000 %s",sig);sayLong(5,"Linda",b->id,body);snprintf(body,sizeof body,"sig 1791150000 %s",sig);sayLong(3,"John T-Deck",d->id,body);
   for(int i=0;i<2;i++){chessNet.tick();tick();}
   if(b->sign!=ChessMatch::SignStored||d->sign!=ChessMatch::SignStored||rating::book.myElo()==rating::Start){printf("FAIL rated results: %d %d %d\n",b->sign,d->sign,rating::book.myElo());exit(1);}
   // PGN of the won game, and the archive on the SD card.
   {std::string pg=chessNet.pgn(*b).c_str();if(pg.find("1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6 4. Qxf7# {checkmate} 1-0")==std::string::npos||pg.find("[White \"M9\"]")==std::string::npos||pg.find("[Black \"Linda\"]")==std::string::npos||pg.find("[Result \"1-0\"]")==std::string::npos){printf("FAIL pgn:\n%s\n",pg.c_str());exit(1);}
    chessNet.tick();String list=chessArchiveList();char want[16];snprintf(want,sizeof want,"-%04X.pgn",b->id);int at=list.indexOf(want);
    if(at<0){printf("FAIL archive: %s\n",list.c_str());exit(1);}int from=at;while(from>0&&list[from-1]!='"')from--;String name=list.substring(from,at+9);
    StaticJsonDocument<4096> d;deserializeJson(d,chessNet.command("chess archive "+name));if(chessNet.pgn(*b)!=(d["pgn"]|"")){printf("FAIL archive read %s\n",name.c_str());exit(1);}}
   openList(0);key(0xb7);shot("chess-rating");key(0xb4);
   char want[32];snprintf(want,sizeof want,"\"chess_game\":\"%04X\"",b->id);
   for(int i=1;i<=5;i++){openList(i);key(13);if(uiStatus().indexOf(want)>=0){shot("chess-rated-result");break;}}
   key(0x82);tile("chess");key(13);key(13);shot("chess-pick-rated");key(0x86);key(0x82);}
  // Locked: a challenge arrives; its card stands above the messages, without names when details are off,
  // OK then MNU unlocks straight into the game; a hold and OK then MSG leave the game alone.
  key(0x88);sayId(5,"Linda",0x5C3E,"new b · Murmur chess");tick();shot("locked-chess");
  config.lockDetails=false;tick();shot("locked-chess-hidden");config.lockDetails=true;
  {auto want=[](const char* s,const char* what){if(uiStatus().indexOf(s)<0){printf("FAIL %s: %s\n",what,uiStatus().c_str());exit(1);}};
   auto pair=[](int k){fakeMillis+=1500;uiKey(13);fakeMillis+=300;uiKey(k);tick();};
   key(0x83);want("\"locked\":true","MNU alone unlocked");key(0x81);want("\"locked\":true","MSG alone unlocked");
   key(0xa3);want("\"locked\":false","hold with a game waiting");want("\"page\":\"home\"","hold left the page");
   key(0x88);pair(13);want("\"locked\":false","OK twice with a game waiting");want("\"page\":\"home\"","OK twice left the page");
   key(0x88);pair(0x81);want("\"locked\":false","OK then MSG");want("\"page\":\"threads\"","OK then MSG opens Chats");key(0x82);
   key(0x88);pair(0x83);want("\"locked\":false","OK then MNU");want("\"chess_game\":\"5C3E\"","OK then MNU opens the game");}
  key(0x86);key(0x82);
  // Swiss tournament, organiser side: the wizard with six contacts, everyone joins, the start comes by
  // itself; four rounds with the reports of both players, then the checks of the pairings and standings.
  // Boards: finished games nobody opened give their place to a new game, the oldest settled first; a finished
  // game still waiting for its rating signature stays, and six games in progress refuse a seventh.
  {auto fail=[](const char* what){printf("FAIL boards: %s\n",what);exit(1);};
   auto game=[&](int peer,const char* name,bool rated){ChessMatch* g=chessNet.invite(peerId(peer),chess::White,rated);if(!g)fail("a free board");char t[48];snprintf(t,sizeof t,"\xe2\x99\x9f%04X yes",g->id);chessNet.receive(peerId(peer),name,t);return g;};
   for(auto& m:chessNet.matches)m=ChessMatch();
   ChessMatch* old[6];for(int i=0;i<6;i++){old[i]=game(0,"Heltec V4",false);chessNet.resign(*old[i]);old[i]->unseen=true;old[i]->changedAt=1000+i;}
   old[0]->rated=true;old[0]->sign=ChessMatch::SignSent;old[0]->theirSigned=false; // the oldest waits for a signature
   uint16_t pendingId=old[0]->id,evicted=old[1]->id;
   ChessMatch* fresh=chessNet.invite(peerId(3),chess::White,false);if(!fresh)fail("a finished game gives its board");
   if(!chessNet.find(pendingId))fail("the game waiting for a signature stays");if(chessNet.find(evicted)&&chessNet.find(evicted)!=fresh)fail("the oldest settled game gives its board");
   for(auto& m:chessNet.matches)m=ChessMatch();
   for(int i=0;i<6;i++)game(i%2?3:0,i%2?"John T-Deck":"Heltec V4",false);
   if(chessNet.room()||chessNet.invite(peerId(5),chess::White,false))fail("six games in progress refuse a seventh");
   previewSent.clear();char t[64];snprintf(t,sizeof t,"\xe2\x99\x9f" "7777 new w r · Murmur chess");chessNet.receive(peerId(5),"Linda",t);
   if(chessNet.find(0x7777)||previewSent.empty()||previewSent.back().text.find("7777 no")==std::string::npos)fail("a challenge to a full device is declined");}
  {for(auto& m:chessNet.matches)m=ChessMatch(); // free boards for the tournament games
   const char* extra[]={"Sanne","Daan","Femke"};for(int i=0;i<3;i++){auto& p=meshRadio.peers[meshRadio.peerCount++];p=Peer();p.id=peerId(6+i);strcpy(p.name,extra[i]);p.type=1;p.heard=true;p.seen=fakeMillis-60000*(i+1);for(int k=0;k<8;k++)p.publicKey[k]=uint8_t(p.id>>(56-8*k));p.publicKey[8]=0x70+i;}
   auto fail=[](const char* what){printf("FAIL tournament: %s\n",what);exit(1);};
   tile("chess");key(13);key('2');shot("tour-empty");
   key(13);shot("tour-new-name");key(0xb7);for(int i=0;i<6;i++){key(' ');key(0xb6);}shot("tour-new-players");key(13);shot("tour-new-rules");key(13);shot("tour-new-check");
   previewSent.clear();key(13);if(uiStatus().indexOf("\"page\":\"chess_tour\"")<0)fail("the wizard did not open the tournament");shot("tour-gathering");
   tour::Tour* T=nullptr;for(auto& x:tour::net.tours)if(x.state==tour::Inviting)T=&x;if(!T||T->playerCount!=7)fail("seven players asked");
   unsigned invites=0;for(auto& m:previewSent)invites+=m.text.find(" inv ")!=std::string::npos;if(invites!=6)fail("six invitations");
   auto openTour=[&](uint16_t id){char want[24];snprintf(want,sizeof want,"\"tour\":\"%04X\"",id);for(int row=1;row<=3;row++){tile("chess");key(13);key('2');for(int k=0;k<row;k++)key(0xb6);key(13);if(uiStatus().indexOf(want)>=0)return;}fail("tournament page");};
   char cmd[200];auto say=[&](int peer,const char* name,const char* body){snprintf(cmd,sizeof cmd,"\xe2\x99\x9e%04X %s",T->id,body);tour::net.receive(peerId(peer),name,cmd);};
   const char* names[]={"Heltec V4","","","John T-Deck","","Linda","Sanne","Daan","Femke"};int who[]={0,3,5,6,7,8};
   for(int i=0;i<5;i++)say(who[i],names[who[i]],"yes");tour::net.tick();if(T->state!=tour::Inviting)fail("started before everyone answered");
   say(who[5],names[who[5]],"yes");if(T->state!=tour::Inviting)fail("started inside the radio callback");tour::net.tick();if(T->state!=tour::Running||T->round!=1)fail("automatic start");
   auto playerPeer=[&](uint8_t idx)->int{for(int w:who)if(T->players[idx].id==peerId(w))return w;return -1;};
   bool met[tour::MaxPlayers][tour::MaxPlayers]={};unsigned byes[tour::MaxPlayers]={},whites[tour::MaxPlayers]={},blacks[tour::MaxPlayers]={};
   for(unsigned round=1;round<=T->rounds;round++){
    if(T->round!=round)fail("round order");unsigned r=round-1,bye=0;
    for(unsigned k=0;k<T->pairCount[r];k++){const tour::Pair& p=T->pairs[r][k];
     if(p.black==tour::NoPlayer){bye++;byes[p.white]++;continue;}
     if(met[p.white][p.black]){printf("round %u: %s and %s again\n",round,T->players[p.white].name,T->players[p.black].name);fail("a repeated pairing");}
     met[p.white][p.black]=met[p.black][p.white]=true;whites[p.white]++;blacks[p.black]++;}
    if(bye!=1||T->pairCount[r]!=4)fail("three games and one bye a round");
    if(round==1){chessNet.tick();for(int i=0;i<2;i++)tick();shot("tour-round1");}
    // Results: White wins the first game, Black the second, a draw in the third; my own game ends by resigning.
    for(unsigned k=0;k<T->pairCount[r];k++){tour::Pair p=T->pairs[r][k];if(p.black==tour::NoPlayer)continue;const char* res=k%3==0?"w":k%3==1?"b":"d";
     if(T->players[p.white].id==meshRadio.nodeId||T->players[p.black].id==meshRadio.nodeId){ChessMatch* m=nullptr;for(auto& x:chessNet.matches)if(x.state==ChessMatch::Playing&&x.tour==T->id&&x.id==p.game)m=&x;if(!m)fail("my tournament game");
      bool white=T->players[p.white].id==meshRadio.nodeId;chessNet.resign(*m);chessNet.tick();
      char body[40];snprintf(body,sizeof body,"res %04X %s",p.game,white?"b":"w");int op=playerPeer(white?p.black:p.white);say(op,names[op],body);continue;}
     char body[40];snprintf(body,sizeof body,"res %04X %s",p.game,res);int pw=playerPeer(p.white),pb=playerPeer(p.black);say(pw,names[pw],body);if(round==2&&k==2)snprintf(body,sizeof body,"res %04X w",p.game); // a dispute
     say(pb,names[pb],body);}
    tour::net.tick();
    if(round==2&&T->round==2){openTour(T->id);key(0xb7);for(unsigned k=0;k<T->pairCount[1];k++)if(T->pairs[1][k].result==tour::Disputed){for(unsigned j=0;j<k;j++)key(0xb6);shot("tour-dispute");key('d');tour::net.tick();break;}
     if(T->round!=3)fail("the dispute settled by the organiser");key(0xb4);}
   }
   if(T->state!=tour::Over)fail("finished after the last round");
   for(unsigned i=0;i<T->playerCount;i++){if(byes[i]>1)fail("two byes for one player");if(abs(int(whites[i])-int(blacks[i]))>2)fail("colours not alternated");}
   tour::Row rows[tour::MaxPlayers];unsigned n=tour::net.standings(*T,rows),total=0;for(unsigned i=0;i<n;i++)total+=rows[i].half;if(n!=7||total!=2*4*4)fail("standings: 4 points a round");
   for(unsigned i=1;i<n;i++)if(rows[i].half>rows[i-1].half)fail("standings order");
   openTour(T->id);for(int i=0;i<3;i++)tick();shot("tour-final");key(0xb7);shot("tour-final-games");key(0x86);
   // Player side: an invitation from John, the player list, a pairing with Linda's key, the standings.
   uint16_t pid=0xA7C1;auto org=[&](const char* body){snprintf(cmd,sizeof cmd,"\xe2\x99\x9e%04X %s",pid,body);tour::net.receive(peerId(3),"John T-Deck",cmd);};
   org("inv 5 24 6 Autumn Swiss");tour::Tour* P=tour::net.find(pid);if(!P||P->state!=tour::Invited)fail("invitation received");
   openTour(pid);for(int i=0;i<2;i++)tick();shot("tour-invite");previewSent.clear();key(13);if(P->state!=tour::Running||previewSent.empty()||previewSent.back().text.find(" yes")==std::string::npos)fail("joined");
   char list[160];snprintf(list,sizeof list,"pl %06lX:John,%06lX:M9,%06lX:Linda,%06lX:Sanne",(unsigned long)(peerId(3)>>40),(unsigned long)(meshRadio.nodeId>>40),(unsigned long)(peerId(5)>>40),(unsigned long)(peerId(6)>>40));org(list);
   const Peer* linda=nullptr;for(unsigned i=0;i<meshRadio.peerCount;i++)if(meshRadio.peers[i].id==peerId(5))linda=&meshRadio.peers[i];
   const char* b64="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::string key64;
   for(int i=0;i<32;i+=3){uint32_t v=uint32_t(linda->publicKey[i])<<16|(i+1<32?linda->publicKey[i+1]<<8:0)|(i+2<32?linda->publicKey[i+2]:0);key64+=b64[v>>18&63];key64+=b64[v>>12&63];key64+=i+1<32?b64[v>>6&63]:'=';key64+=i+2<32?b64[v&63]:'=';}
   snprintf(list,sizeof list,"r1 w 6D21 %s Linda",key64.c_str());org(list);
   ChessMatch* g=chessNet.find(0x6D21);if(!g||g->tour!=pid||g->mine!=chess::White||g->state!=ChessMatch::Playing||g->peer!=peerId(5))fail("the pairing starts my game");
   snprintf(list,sizeof list,"st 1 %06lX:2:3,%06lX:1:4,%06lX:1:2,%06lX:0:3",(unsigned long)(peerId(6)>>40),(unsigned long)(meshRadio.nodeId>>40),(unsigned long)(peerId(3)>>40),(unsigned long)(peerId(5)>>40));org(list);
   for(int i=0;i<2;i++)tick();shot("tour-player");key(0x86);key('1');key(0x82);}
 }
 // Mark all read (MNU on Chats, OK): no unread left, back on the list.
 key(0x82);key(0x81);key(0x83);if(uiStatus().indexOf("\"unread\":0,\"menu_row\"")>=0){fprintf(stderr,"no unread messages to mark: %s\n",uiStatus().c_str());exit(1);}
 for(int i=0;i<3&&uiStatus().indexOf("\"menu_row\":\"read_all\"")<0;i++)key(0xb6);
 key(13);if(uiStatus().indexOf("\"page\":\"threads\"")<0){fprintf(stderr,"Mark all read did not return to Chats: %s\n",uiStatus().c_str());exit(1);}
 key(0x83);if(uiStatus().indexOf("\"unread\":0,\"menu_row\"")<0){fprintf(stderr,"Mark all read left unread messages: %s\n",uiStatus().c_str());exit(1);}shot("threads-menu-read");key(0x86);
 // A direct chat (the last one, above "Add a channel"): mark it unread, pin it to the top, unpin it, mark it read again.
 key(0xb5);key(0xb5);int dm=atoi(uiStatus().c_str()+uiStatus().indexOf("\"selected\":")+11);key(0x83);
 if(uiStatus().indexOf("\"menu_row\":\"unread\"")<0||uiStatus().indexOf("\"chat_unread\":0")<0){fprintf(stderr,"the Chats menu has no unread row for a read chat: %s\n",uiStatus().c_str());exit(1);}
 key(13);key(0x83);if(uiStatus().indexOf("\"chat_unread\":1")<0){fprintf(stderr,"Mark as unread did not leave one unread: %s\n",uiStatus().c_str());exit(1);}shot("threads-menu-chat");
 key(0xb6);key(13);if(uiStatus().indexOf("\"selected\":0,")<0){fprintf(stderr,"the pinned chat is not on top: %s\n",uiStatus().c_str());exit(1);}shot("threads-pinned");
 key(0x83);if(uiStatus().indexOf("\"pinned\":true")<0){fprintf(stderr,"the chat on top is not pinned: %s\n",uiStatus().c_str());exit(1);}key(0xb6);key(13);
 if(uiStatus().indexOf(("\"selected\":"+std::to_string(dm)+",").c_str())<0){fprintf(stderr,"Unpin did not put the chat back (row %d): %s\n",dm,uiStatus().c_str());exit(1);}
 key(0x83);key(13);key(0x83);if(uiStatus().indexOf("\"chat_unread\":0")<0){fprintf(stderr,"Mark as read left it unread: %s\n",uiStatus().c_str());exit(1);}key(0x86);
 // Pause a channel from the Chats menu, resume it from its own; a direct chat's menu has no such row.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL pause: %s: %s\n",why,uiStatus().c_str());exit(1);}};auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  key(0x83);must(!has("\"paused\""),"a direct chat has a pause row");key(0x86);
  for(int i=0;i<70&&!has("\"thread\":\"ALL\"");i++)key(0xb5);key(0x83);for(int i=0;i<4&&!has("\"menu_row\":\"pause\"");i++)key(0xb6);must(has("\"menu_row\":\"pause\"")&&has("\"paused\":false"),"no pause row");shot("threads-menu-pause");
  key(13);must(has("\"page\":\"threads\"")&&has("\"thread\":\"ALL\"")&&meshRadio.channelList[0].policy.paused,"OK did not pause");{ChatMessage m;m.source=0xA1B2C3D46666ULL;m.destination=wire::Broadcast;strcpy(m.name,"Linda");strcpy(m.text,"Before the pause");m.timestamp=time(nullptr)+60;m.id=942;if(ChatMessage* s=meshRadio.historyPush())*s=m;}shot("threads-paused");key(0xb6);shot("threads-paused-unselected");key(0xb5);
  key(13);shot("chat-paused");key(0x83);for(int i=0;i<8&&!has("\"menu_row\":\"pause\"");i++)key(0xb6);must(has("\"paused\":true"),"the chat menu does not show it");shot("chat-menu-paused");
  key(13);must(has("\"paused\":false")&&!meshRadio.channelList[0].policy.paused,"OK did not resume");meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id==942;},0);key(0x86);key(0x86);
  for(int i=0;i<70&&!has("\"thread\":\"add\"");i++)key(0xb6);key(0xb5);}
 // A chat with more unread posts than fit opens at the oldest of them, scrolled up; opened again, read, at the newest.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL open at unread: %s: %s\n",why,uiStatus().c_str());exit(1);}};auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  for(int k=0;k<12;k++){ChatMessage m;m.source=0xA1B2C3D47777ULL;m.destination=wire::Broadcast;strcpy(m.name,"Linda");snprintf(m.text,sizeof m.text,"Unread post %d",k+1);m.timestamp=time(nullptr)+120+k;m.id=950+k;if(ChatMessage* s=meshRadio.historyPush())*s=m;}
  for(int i=0;i<70&&!has("\"thread\":\"ALL\"");i++)key(0xb5);key(13);must(has("\"page\":\"chat\"")&&!has("\"chat_offset\":0,"),"opened at the newest post");shot("chat-unread-first");
  auto offset=[]{String s=uiStatus();int i=s.indexOf("\"chat_offset\":");return i<0?-1:atoi(s.c_str()+i+14);};
  must(has("\"chat_pick\":\"Unread post 1\""),"the oldest unread post is not picked");int was=offset();
  key(0xb6);must(has("\"chat_pick\":\"Unread post 2\""),"v did not pick the next post");
  for(int i=0;i<6&&offset()==was;i++)key(0xb6);must(offset()<was,"the view did not follow v past its bottom");
  for(int i=0;i<20&&has("\"chat_pick\"");i++)key(0xb6);must(has("\"chat_offset\":0,"),"v past the newest post did not reach the bottom");
  key(0x86);must(has("\"thread\":\"ALL\""),"back left the chat's row");key(13);must(has("\"chat_offset\":0,"),"a read chat did not open at the newest post");
  meshRadio.eraseHistory([](const ChatMessage& m,uint64_t){return m.id>=950&&m.id<962;},0);key(0x86);
  for(int i=0;i<70&&!has("\"thread\":\"add\"");i++)key(0xb6);key(0xb5);}
 // Rename the same chat (on this board only), then revert it to its original name; the menu has that row only while renamed.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL rename: %s: %s\n",why,uiStatus().c_str());exit(1);}};auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  key(0x83);must(!has("\"original_name\""),"a chat not renamed has no original name");
  for(int i=0;i<6&&!has("\"menu_row\":\"rename\"");i++)key(0xb6);must(has("\"menu_row\":\"rename\""),"the menu has a Rename row");shot("threads-menu-rename");
  key(13);must(has("\"editing\":true"),"Rename opens the editor");for(int i=0;i<30;i++)key(8);for(char ch:std::string("Bench Heltc"))key(ch);
  key(0xb4);must(has("\"edit_cursor\":10"),"< moves the cursor back a character");key('e');shot("threads-rename-edit"); // typed at the cursor: "Bench Heltec"
  key(13);must(has("\"page\":\"threads\"")&&has("\"editing\":false"),"OK saves and returns to Chats");shot("threads-renamed");
  key(0x83);must(has("\"chat_name\":\"Bench Heltec\"")&&has("\"original_name\":\"Heltec V4\""),"the chat has its new name");
  for(int i=0;i<6&&!has("\"menu_row\":\"original\"");i++)key(0xb6);must(has("\"menu_row\":\"original\""),"a renamed chat has Revert to original name");shot("threads-menu-original");
  key(13);key(0x83);must(has("\"chat_name\":\"Heltec V4\"")&&!has("\"original_name\""),"Revert to original name restores it");key(0x86);}
 // The same chat's sounds (MNU in the chat): a new message beeps by default, a delivery chimes once turned on; OK toggles.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL chat sound: %s: %s\n",why,uiStatus().c_str());exit(1);}};auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  key(13);key(0x83);must(has("\"page\":\"chat_menu\"")&&has("\"sound\":true")&&has("\"sound_delivered\":false"),"a direct chat's menu with the default sounds");
  for(int i=0;i<6&&!has("\"menu_row\":\"sound\"");i++)key(0xb6);must(has("\"menu_row\":\"sound\""),"the menu has the message sound");
  key(13);must(has("\"sound\":false"),"OK turns the message sound off");
  key(0xb6);must(has("\"menu_row\":\"delivered\""),"the delivery sound follows it");key(13);must(has("\"sound_delivered\":true"),"OK turns the delivery chime on");shot("chat-menu-direct-sound");
  key(13);key(0xb5);key(13);must(has("\"sound\":true")&&has("\"sound_delivered\":false"),"both back to the defaults");key(0x86);key(0x86);}
 // Copy to clipboard in one chat (the last direct one, above "Add a channel"), paste in another (Public, first) with
 // <, then with the chat menu's Paste.
 for(int i=0;i<70&&uiStatus().indexOf("\"selected\":0,")<0;i++)key(0xb5);key(0xb5);key(0xb5);key(13);key(0xb5);key(13);
 for(int i=0;i<6&&uiStatus().indexOf("\"menu_row\":\"clip\"")<0;i++)key(0xb6);shot("message-menu-clip");key(13);
 if(uiStatus().indexOf("\"page\":\"chat\"")<0){fprintf(stderr,"Copy to clipboard did not return to the chat: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);for(int i=0;i<70&&uiStatus().indexOf("\"selected\":0,")<0;i++)key(0xb5); // BACK keeps the chat's row: to the top
 key(0xb6);key(13);if(uiStatus().indexOf("\"composer\":\"\"")<0){fprintf(stderr,"the other chat has a draft: %s\n",uiStatus().c_str());exit(1);}shot("chat-paste-key");
 key(0xb4);if(uiStatus().indexOf("\"composer\":\"\"")>=0){fprintf(stderr,"< did not paste the clipboard: %s\n",uiStatus().c_str());exit(1);}shot("chat-pasted");
 for(int i=0;i<200&&uiStatus().indexOf("\"composer\":\"\"")<0;i++)key(8);
 key(0x83);if(uiStatus().indexOf("\"menu_row\":\"paste\"")<0){fprintf(stderr,"the chat menu has no Paste row first: %s\n",uiStatus().c_str());exit(1);}shot("chat-menu-paste");
 key(13);if(uiStatus().indexOf("\"page\":\"chat\"")<0||uiStatus().indexOf("\"composer\":\"\"")>=0){fprintf(stderr,"Paste did not fill the composer: %s\n",uiStatus().c_str());exit(1);}
 for(int i=0;i<200&&uiStatus().indexOf("\"composer\":\"\"")<0;i++)key(8);
 // Locking (as the screen going off) clears the clipboard: no Paste row after unlocking.
 key(0x88);tick();key(0xa3);key(0x83);if(uiStatus().indexOf("\"menu_row\":\"paste\"")>=0){fprintf(stderr,"the clipboard outlived the lock: %s\n",uiStatus().c_str());exit(1);}
 key(0x86);key(0x86);key(0x82);
#endif
 // Device modes: the repeater and room pages, the mode choice from Settings.
#if   defined(MM_HELTEC_V4)
 auto home=[]{for(int i=0;i<11&&uiStatus().indexOf("\"menu\":true")>=0;i++)tick();for(int i=0;i<4&&uiStatus().indexOf("\"page\":\"home\"")<0;i++)key(0x86);};
 for(int i=0;i<9;i++)tick(); // the message popup closes
 config.role=RoleRepeater;home();shot("heltec-repeater");key(0xa3);shot("heltec-repeater-menu");key(0x82);key(0x82);key(0xa3);shot("heltec-role-menu");key(0xa3); // holding the current mode closes the list
 config.role=RoleRoom;home();tick();tick();shot("heltec-room");config.role=RoleNormal;
 // An invitation to a channel: its card in Messages, "Join" first in the menu; a channel message names its channel.
 {channels::Channel c{};strcpy(c.name,"Fishing");for(int i=0;i<16;i++)c.secret[i]=uint8_t(i*29+3);ChatMessage m;m.source=0xA1B2C3D40000ULL;m.destination=meshRadio.nodeId;strcpy(m.name,"Heltec V4");
  strcpy(m.text,channels::link(c).c_str());m.timestamp=time(nullptr);m.id=78;if(ChatMessage* s=meshRadio.historyPush())*s=m;}
 home();key(13);shot("heltec-invite");key(0xa3);shot("heltec-invite-menu");key(0xa3);
 if(!meshRadio.channel(channels::idOf(meshRadio.channelList[meshRadio.channelCount-1].secret))||strcmp(meshRadio.channelList[meshRadio.channelCount-1].name,"Fishing")){printf("FAIL heltec invitation not joined\n");exit(1);}
 {ChatMessage m;m.source=0xA1B2C3D45555ULL;m.destination=meshRadio.channelList[1].id;strcpy(m.name,"Linda");strcpy(m.text,"Is the ice on the canals holding?");m.timestamp=time(nullptr);m.id=79;if(ChatMessage* s=meshRadio.historyPush())*s=m;}
 home();key(13);shot("heltec-channel-message");
 // Storage left by another firmware: "Create storage..." heads the home menu, a second hold formats.
 hardware.fsOk=false;home();previewCommands="";key(0xa3);shot("heltec-format-menu");key(0xa3);shot("heltec-format-armed");key(0xa3);
 if(previewCommands!="fsformat;restart;"){printf("FAIL create storage: %s\n",previewCommands.c_str());exit(1);}hardware.fsOk=true;
 // Radio settings with one button: hold on "Radio...", the frequency digit by digit (click +1, hold next), SF, Save.
 // A fixed start below the band edge, so +1 MHz stays inside 863-870 whatever the default.
 config.frequency=868.731f;config.sf=8;config.cr=6;
 for(int i=0;i<11;i++)tick();go("settings");
 key(0xa3);expect("settings menu","\"menu\":true");key(0xa3);expect("radio screen","\"page\":\"radio\"");shot("heltec-radio-area");key(13);key(13);expect("Frequency row","\"radio_row\":2");shot("heltec-radio");
 key(0xa3);expect("hundreds digit first","\"radio_digit\":0");key(0xa3);key(0xa3);key(13);expect("MHz +1","\"radio_draft\":\"869.731\"");key(0xa3);key(0xa3);key(13);key(13);expect("10 kHz +2","\"radio_draft\":\"869.751\"");shot("heltec-radio-freq");
 key(0xa3);key(0xa3);expect("digits done","\"radio_editing\":false");key(13);key(13);key(0xa3);key(13);expect("SF9","\"radio_draft\":\"9\"");shot("heltec-radio-sf");key(0xa3);
 for(int i=0;i<7;i++)key(13);expect("Find row","\"radio_row\":11");key(0xa3);shot("heltec-radio-find");
 for(int i=0;i<14;i++)key(13);expect("Region row","\"radio_row\":10");key(0xa3);key(13);key(13);key(13);key(0xa3);shot("heltec-radio-region");
 for(int i=0;i<2;i++)key(13);expect("Previous row","\"radio_row\":12");shot("heltec-radio-prev");key(13);expect("Save row","\"radio_row\":13");shot("heltec-radio-save");key(0xa3);expect("saved and closed","\"page\":\"settings\"");
 // A country, then its presets: the Area edit goes on to Preset (the United States has two), the Preset edit to
 // Save; Cancel leaves the saved settings as they were.
 {RadioProfile before=config.radio();
  for(int i=0;i<3&&uiStatus().indexOf("\"page\":\"radio\"")<0;i++)key(0xa3);expect("radio again","\"radio_row\":0");key(0xa3);for(int i=0;i<3;i++)key(13);expect("United States","\"radio_draft\":\"United States\"");
  key(0xa3);expect("on to Preset","\"radio_row\":1");expect("USA preset","\"radio_draft\":\"USA\"");key(0xa3);key(13);expect("Southern California","\"radio_draft\":\"USA - Southern California\"");shot("heltec-radio-preset");
  key(0xa3);expect("on to Save","\"radio_row\":13");key(13);key(0xa3);expect("cancelled","\"page\":\"settings\"");
  if(!config.sameRadio(before)||config.area!=radioarea::Europe){printf("FAIL Cancel changed the radio\n");exit(1);}}
#else
 config.role=RoleRepeater;key(0x82);shot("repeater");key(0x86);
 config.role=RoleRoom;key(0x82);shot("room");key(13);for(char ch:std::string("Meet at the gate after lunch"))key(ch);shot("room-post");key(0x86);
 key(0x90);for(int i=0;i<9&&uiStatus().indexOf("\"selected\":5,")<0;i++)key(0xb6);key(13);if(uiStatus().indexOf("\"page\":\"role\"")<0){fprintf(stderr,"Settings did not open Device mode: %s\n",uiStatus().c_str());exit(1);}key(0xb6);shot("role-pick");key(0x86);config.role=RoleNormal;key(0x82);
#endif
 // The pet: an egg, a happy kid with a new friend, a hungry adult, an ill teen and a grave with its memory.
 {auto look=[](uint8_t stage,uint16_t food,uint16_t joy,uint16_t health,uint32_t xp,const char* words,pet::Effect e){auto& s=creature.s;s.stage=stage;s.food=food;s.joy=joy;s.health=health;s.xp=xp;s.age=stage==pet::Egg?420:stage*86400+5*3600;
   s.snacks=3;s.friends=4;s.packets=1873;creature.speech=words?words:"";creature.speechAt=words?fakeMillis:0;creature.effect=e;creature.effectAt=fakeMillis;};
  strcpy(creature.s.name,"Ping");creature.s.species=0;uint16_t dim=config.dimAfter,lock=config.autoLock;config.dimAfter=config.autoLock=0; // dozens of shots outlast the screen timeout
  int16_t offset=config.utcOffset;{time_t now=time(nullptr);config.utcOffset=int16_t(((12-int(now/3600%24))+24)%24*60);} // noon: awake at any hour of the build
#if defined(MM_HELTEC_V4)
  for(int i=0;i<11;i++)tick(); // menus and popups close
  for(int i=0;i<20&&uiStatus().indexOf("\"page\":\"pet\"")<0;i++) // in the games folder: a hold (OK) enters it
   key(uiStatus().indexOf("\"page\":\"folder\"")>=0?0xa3:13);
  const char* prefix=
   "heltec-";
  auto snap=[&](const char* n){shot((std::string(prefix)+n).c_str());};
#else
  tile("pet");auto snap=[&](const char* n){shot(n);};snap("home-pet");key(13);
#endif
  if(uiStatus().indexOf("\"page\":\"pet\"")<0){printf("FAIL pet page: %s\n",uiStatus().c_str());exit(1);}
  // Every species, young and grown, awake at noon (the gallery of tools/gen/pet_sprites.py on the real screens).
  {for(unsigned i=0;i<pet::Species;i++){creature.s.species=i;char n[32];
    look(pet::Child,850,900,1000,190,nullptr,pet::NoEffect);snprintf(n,sizeof n,"pet-kind%02u-young",i);snap(n);
    look(pet::Adult,850,900,1000,2600,nullptr,pet::NoEffect);snprintf(n,sizeof n,"pet-kind%02u-grown",i);snap(n);}
   creature.s.species=0;}
  look(pet::Egg,700,700,1000,0,nullptr,pet::NoEffect);snap("pet-egg");
  look(pet::Child,820,900,1000,190,"New friend: Linda",pet::Hearts);snap("pet-happy");
  creature.speechAt=0;snap("pet-stats");
  creature.s.species=3;look(pet::Adult,120,520,700,2600,nullptr,pet::NoEffect);snap("pet-hungry");
  creature.s.species=5;look(pet::Teen,420,300,260,900,nullptr,pet::NoEffect);snap("pet-ill");
#if defined(MM_HELTEC_V4)
  key(0xa3);snap("pet-menu");
  for(int i=0;i<11;i++)tick();
#endif
  auto& s=creature.s;s.food=0;s.joy=0;s.health=0;creature.speech="";creature.command("pet skip 3600");
  if(creature.alive()){printf("FAIL the pet outlived zero health: %s\n",creature.json().c_str());exit(1);}
  snap("pet-dead");
  creature.command("pet egg");if(!creature.alive()||creature.s.stage!=pet::Egg||creature.s.graveCount!=1){printf("FAIL new egg: %s\n",creature.json().c_str());exit(1);}
  creature.command("pet skip 900");if(creature.s.stage!=pet::Baby){printf("FAIL hatching: %s\n",creature.json().c_str());exit(1);}
  creature.command("pet mortal off");s.food=0;s.joy=0;creature.command("pet skip 864000");if(!creature.alive()||creature.s.health!=1){printf("FAIL death switched off: %s\n",creature.json().c_str());exit(1);}
  creature.command("pet mortal on");s.food=s.joy=800;s.health=1000;
  // A pet is optional: letting it go leaves no pet (and no new grave), the page offers to start one.
  {uint8_t graves=creature.s.graveCount;creature.command("pet release");
   if(creature.has()||creature.s.graveCount!=graves){printf("FAIL release: %s\n",creature.json().c_str());exit(1);}
   snap("pet-none");creature.command("pet adopt");if(creature.s.stage!=pet::Egg){printf("FAIL adopt: %s\n",creature.json().c_str());exit(1);}}config.dimAfter=dim;config.autoLock=lock;config.utcOffset=offset;
  printf("pet checks passed\n");}
 // Dice (DIC3R, Dice.h): the rules of formulas, rolls, the grid, the sheet and the commands first, then the screens.
 {uint16_t dim=config.dimAfter,lock=config.autoLock;config.dimAfter=config.autoLock=0;srand(11);dicer.begin();
  auto must=[](bool v,const char* what){if(!v){printf("FAIL dice %s: %s\n",what,dicer.json().c_str());exit(1);}};
  using dice::Dicer;
  // A fresh device gets a D&D and a R.E.T. character once, the general set stays current.
  must(dicer.s.characters==3&&dicer.s.character==0&&String(dicer.s.list[1].name)=="D&D 5e"&&(dicer.s.flags&dice::ExamplesAdded),"the two systems by default");
  must(dicer.useCharacter(2)&&dicer.find("body")>=0&&dicer.useCharacter(1)&&dicer.find("dex")>=0,"the examples are full sheets");
  dicer.deleteCharacter();dicer.useCharacter(1);dicer.deleteCharacter();dicer.addExamples();
  must(dicer.s.characters==3,"added again only by addExamples");dicer.useCharacter(2);dicer.deleteCharacter();dicer.useCharacter(1);dicer.deleteCharacter();
  dicer.applyTemplate(dice::Blank);dicer.deleteBlock(0);
  must(Dicer::valid("2d6+1")&&Dicer::valid("d20")&&Dicer::valid("4к6-2")&&Dicer::valid("d%")&&Dicer::valid("3D8 + 2d4 - 1")&&Dicer::valid("-1d4+3")&&Dicer::valid("99d1000")&&Dicer::valid("r3+2")&&Dicer::valid("r0"),"good formulas");
  must(!Dicer::valid("")&&!Dicer::valid("2d")&&!Dicer::valid("d1")&&!Dicer::valid("100d6")&&!Dicer::valid("2d6+")&&!Dicer::valid("abc")&&!Dicer::valid("1+1+1+1+1+1+1+1+1")&&!Dicer::valid("2d6 3")&&!Dicer::valid("0d6")&&!Dicer::valid("r9")&&!Dicer::valid("2r3"),"bad formulas");
  for(int i=0;i<400;i++){must(dicer.roll("3d6+2"),"3d6+2");const dice::Result* r=dicer.last();must(r->total>=5&&r->total<=20&&r->parts==4&&!r->special,"3d6+2 range");}
  {bool ends=false;for(int i=0;i<400;i++){dicer.roll("d%");unsigned v=dicer.last()->value[0];must(v>=1&&v<=100&&dicer.last()->special,"d% range");ends|=v==1||v==100;
    dicer.roll("d66");v=dicer.last()->value[0];must(v/10>=1&&v/10<=6&&v%10>=1&&v%10<=6,"d66 digits");}must(ends,"d% reaches its ends");}
  {must(dicer.roll("2d6-1d4-1"),"subtraction");const dice::Result* r=dicer.last();must(r->negative[2]&&r->negative[3]&&r->total==int(r->value[0]+r->value[1])-int(r->value[2])-1,"subtraction sum");}
  must(dicer.roll("40d6")&&dicer.last()->more&&dicer.last()->parts==dice::Parts&&dicer.resultCount==dice::Results,"many dice, eight results kept");
  // R.E.T. dice: the top value adds the die of the next level; a 1 first is a failure that drops the bonus.
  {bool fail=false,chain=false,plain=false;for(int i=0;i<3000;i++){must(dicer.roll("r3+2"),"r3+2");const dice::Result& r=*dicer.last();
    if(r.fail){fail=true;must(r.fail>=1&&r.fail<=4&&r.total==1&&r.value[0]==1,"failure: the die alone");continue;}
    if(r.successes){chain=true;must(r.value[0]==6&&r.shape[1]==dice::D8&&r.total>=6+1+2,"success adds the d8");if(r.successes>=2)must(r.value[1]==8&&r.shape[2]==dice::D10,"a second success adds the d10");continue;}
    plain=true;must(r.value[0]>=2&&r.value[0]<=5&&r.total==int(r.value[0])+2,"ordinary r3");}
   must(fail&&chain&&plain,"failures, successes and ordinary rolls");
   for(int i=0;i<200;i++){dicer.roll("r0");const dice::Result& r=*dicer.last();if(r.fail)continue;must(r.kind[1]==dice::PartNumber&&r.negative[1]&&r.value[1]==3&&r.total>=-1,"d6-3");}
   for(int i=0;i<500;i++){dicer.roll("r8");const dice::Result& r=*dicer.last();must(r.parts==1||r.fail,"d100 adds no die");}}
  dicer.gridReset();dicer.gridChoose(12);dicer.gridRoll();for(unsigned i=0;i+1<12;i++)must(dicer.grid[i]>=dicer.grid[i+1],"grid from high to low");
  dicer.gridSetThreshold(true,4);{unsigned n=0;for(unsigned i=0;i<12;i++)n+=dicer.grid[i]>=4;must(dicer.gridSuccesses()==n,"successes");}
  dicer.gridSetThreshold(true,99);must(dicer.s.threshold==6,"threshold within the die");
  for(int i=0;i<8;i++)dicer.gridAddRow();must(dicer.s.gridSize==dice::GridMax,"50 dice at most");
  must(dicer.command("dice saved add 8d6 Fire ball").startsWith("OK")&&dicer.savedCount()==1&&String(dicer.sheet.block[dicer.savedBlock(0)].name)=="Fire ball","saved add");
  must(dicer.command("dice saved add 2d Bad").startsWith("ERR"),"a bad saved roll");
  must(dicer.command("dice saved roll 0").startsWith("OK")&&String(dicer.last()->label)=="Fire ball","saved roll");
  must(dicer.command("dice char add Hero").startsWith("OK")&&dicer.s.character==1&&dicer.sheet.count==1&&dicer.sheet.block[0].kind==dice::Track&&!dicer.savedCount(),"character: one counter");
  must(dicer.command("dice sheet 0 -3").startsWith("OK")&&dicer.value(0)==17,"counter -3");
  must(dicer.command("dice char use 0").startsWith("OK")&&dicer.savedCount()==1,"general set: its sheet comes back");
  must(dicer.command("dice char use 1").startsWith("OK")&&dicer.value(0)==17,"the character's sheet comes back");
  must(dicer.command("dice pool 3 d8 -2").startsWith("OK")&&dicer.poolText()=="3d8-2","pool");
  // D&D: modifiers, derived values, skills, spending.

  must(dicer.command("dice char new dnd Arwen").startsWith("OK")&&dicer.sheet.count>=40,"D&D template");
  int dex=dicer.find("dex"),ac=dicer.find("ac"),init=dicer.find("init"),sl1=dicer.find("sl1");must(dex>=0&&ac>=0&&init>=0&&sl1>=0,"D&D codes");
  must(dicer.value(ac)==10&&dicer.badge(dex)=="+0","AC 10 at DEX 10");
  dicer.setValue(dex,16);must(dicer.value(ac)==13&&dicer.badge(dex)=="+3"&&dicer.rollFormula(init)=="d20+3"&&dicer.rollFormula(dex)=="d20+3","DEX 16: +3 everywhere");
  dicer.setValue(dex,7);must(dicer.badge(dex)=="-2"&&dicer.value(ac)==8&&dicer.rollFormula(dex)=="d20-2","DEX 7: -2, rounded down");
  {int stealth=-1;for(unsigned i=0;i<dicer.sheet.count;i++)if(String(dicer.sheet.block[i].formula)=="d20+@dex"&&dicer.sheet.block[i].kind==dice::Ability)stealth=i;must(stealth>=0&&dicer.rollFormula(stealth)=="d20-2","a DEX skill");
   must(dicer.setField(stealth,"formula","d20+@dex+@pb")&&dicer.rollFormula(stealth)=="d20","a proficient skill");
   must(dicer.setField(stealth,"use","sl1")&&dicer.setField(stealth,"spend","1"),"a cost");int slots=dicer.value(sl1);
   must(dicer.act(stealth)&&dicer.value(sl1)==slots-1&&dicer.act(stealth)&&dicer.value(sl1)==slots-2&&!dicer.act(stealth)&&dicer.why.length(),"spending until none is left");}
  must(!dicer.setField(ac,"formula","10+(@dex")&&!dicer.setField(0,"code","dex")&&!dicer.setField(0,"code","1x"),"bad formula and codes refused");
  // A loop of references does not hang: the values show as wrong.
  {int a=dicer.addBlock(dice::Stat),b=dicer.addBlock(dice::Stat);must(dicer.setField(a,"code","la")&&dicer.setField(b,"code","lb")&&dicer.setField(a,"formula","@lb+1")&&dicer.setField(b,"formula","@la+1"),"a loop is accepted");
   must(!dicer.derivedOk(a)&&dicer.badge(a)=="?"&&dicer.sheetJson().indexOf("\"bad\":true")>0,"a loop shows as wrong");dicer.deleteBlock(b);dicer.deleteBlock(a);}
  {DynamicJsonDocument d(32768);DeserializationError e=deserializeJson(d,dicer.sheetJson());if(e)printf("%s\n%s\n",e.c_str(),dicer.sheetJson().c_str());must(!e&&d["blocks"].size()==dicer.sheet.count,"sheet JSON parses");}
  // R.E.T.: the tree halves upwards, dice by level, derived tracks.
  must(dicer.command("dice char new ret Yan").startsWith("OK"),"R.E.T. template");
  int body=dicer.find("body"),hp=dicer.find("hp"),phys=dicer.find("phys"),endu=dicer.find("endu"),lvl=dicer.find("lvl");must(body>=0&&hp>=0&&phys>=0&&endu>=0&&lvl>=0,"R.E.T. codes");
  must(dicer.value(body)==3&&dicer.maxOf(hp)==6&&dicer.badge(body)=="d6"&&dicer.rollFormula(body)=="r3","R.E.T. start");
  dicer.setValue(phys,5);dicer.setValue(endu,5);must(dicer.value(dicer.find("str"))==5&&dicer.value(body)==4&&dicer.badge(body)=="d8"&&dicer.maxOf(hp)==8,"R.E.T. halves upwards");
  dicer.setValue(phys,0);dicer.setValue(endu,1);must(dicer.badge(dicer.find("str"))=="d6-3"&&dicer.rollFormula(dicer.find("str"))=="r0","a penalty level");
  {int skill=-1;for(unsigned i=0;i<dicer.sheet.count;i++)if(String(dicer.sheet.block[i].formula)=="@cha+3")skill=i;must(skill>=0&&dicer.rollFormula(skill)=="r3+3","a R.E.T. skill");
   int talent=-1;for(unsigned i=0;i<dicer.sheet.count;i++)if(String(dicer.sheet.block[i].formula)=="r3+@fine!")talent=i;must(talent>=0&&dicer.rollFormula(talent)=="r3+3","a R.E.T. talent");}
  must(dicer.sheet.block[dicer.find("luck")].noteLen>0,"notes kept");
  // The sheet as one line and back: names, notes, escapes.
  {must(dicer.setField(0,"name","A|B~C\\D")&&dicer.setField(0,"note","line 1\nline | 2 ~ end"),"escaped fields");String text=dicer.exportText();unsigned count=dicer.sheet.count;String note=dicer.noteText(0);
   must(text.indexOf('\n')<0&&text.startsWith("MMS1~N|Yan~"),"one line");
   must(dicer.command("dice sheet import "+text).startsWith("OK")&&dicer.sheet.count==count&&String(dicer.sheet.block[0].name)=="A|B~C\\D"&&dicer.noteText(0)==note&&dicer.exportText()==text,"import gives the same sheet");
   {int cut=text.indexOf(' ',60);String a=text.substring(0,cut),b=text.substring(cut);must(dicer.command("dice sheet put 1/2 "+a).startsWith("OK put 1/2")&&dicer.command("dice sheet put 2/2 "+b).startsWith("OK")&&dicer.exportText()==text,"import in pieces");dicer.command("dice char del");dicer.useCharacter(dicer.s.characters-1);
    must(dicer.command("dice sheet put 2/2 x").startsWith("ERR"),"a piece out of order");}
   must(dicer.command("dice sheet import MMS1~N|X~9|0").startsWith("ERR")&&dicer.command("dice sheet import hello").startsWith("ERR"),"bad text refused");
   must(dicer.command("dice char del").startsWith("OK"),"delete the copy");}
  // Sending to a contact: acknowledged parts in order; the contact gets it as an offer.
  {dicer.useCharacter(3);previewSent.clear();String sent=dicer.exportText();must(dicer.command("dice sheet send "+meshRadio.idText(peerId(0))).startsWith("OK"),"send starts");size_t done=0;unsigned parts=0;
   for(int guard=0;guard<200&&done<previewSent.size();guard++){PreviewSent p=previewSent[done++];must(p.text.size()<=151&&wire::validUtf8((const uint8_t*)p.text.data(),p.text.size())&&p.text.rfind("\xf0\x9f\x8e\xb2S ",0)==0,"a part fits a message");
    parts++;must(dicer.delivery(p.id,ChatMessage::Delivered),"its ACK");must(dicer.receive(peerId(0),"Heltec V4",p.text.c_str()),"taken as a sheet part");}
   dicer.tick();must(dicer.out.done&&parts==dicer.out.parts&&parts>1&&dicer.offered&&String(dicer.offer.name)=="Yan"&&dicer.offer.text==sent,"delivered and offered");
   uint8_t before=dicer.s.characters;must(dicer.command("dice sheet offer accept").startsWith("OK")&&dicer.s.characters==before+1&&dicer.exportText()==sent&&!dicer.offered,"accepted as a new character");
   dicer.command("dice char del");previewSent.clear();
   must(dicer.receive(peerId(0),"x","\xf0\x9f\x8e\xb2S 1234 1/2 MMS1~N|half")&&!dicer.offered,"half a sheet is not offered");dicer.tick();
   must(!dicer.receive(peerId(0),"x","hello")&&!dicer.receive(peerId(0),"x","\xe2\x99\x9f""1234 1"),"other messages pass");}
  // dice.bin of 0.7-0.24: counters become tracks, saved rolls abilities.
  {struct R{char name[24];char formula[28];uint8_t color;};struct C{char name[24];int16_t value;uint8_t color;};struct H{char name[24];uint8_t rolls,counters;R roll[10];C counter[6];};
   struct V{uint32_t version;uint8_t character,characters,mode;uint8_t type,count;int8_t mod;uint8_t gridType,gridSize,gridChosen,threshold;bool thresholdOn;H list[6];uint32_t check;};
   V* v=new V();v->version=1;v->characters=2;v->character=1;v->mode=2;v->type=dice::D20;v->count=1;v->gridType=dice::D6;v->gridSize=20;v->threshold=4;
   strcpy(v->list[0].roll[0].name,"Fireball");strcpy(v->list[0].roll[0].formula,"8d6");v->list[0].rolls=1;
   strcpy(v->list[1].name,"Hero");strcpy(v->list[1].counter[0].name,"Life");v->list[1].counter[0].value=17;v->list[1].counter[0].color=3;v->list[1].counters=1;
   uint32_t h=2166136261u;const uint8_t* p=(const uint8_t*)v;for(size_t k=0;k<offsetof(V,check);k++)h=(h^p[k])*16777619u;v->check=h;
   must(sizeof(V)==4304||sizeof(V)>4000,"V1 layout");must(dicer.migrate((const uint8_t*)v,sizeof(V)),"V1 migrates");delete v;
   must(dicer.s.characters==2&&dicer.s.character==1&&dicer.s.mode==dice::Sheet&&dicer.sheet.count==1&&dicer.sheet.block[0].kind==dice::Track&&dicer.value(0)==17&&!dicer.maxOf(0),"counters become tracks");
   must(dicer.command("dice char use 0").startsWith("OK")&&dicer.savedCount()==1&&dicer.rollFormula(dicer.savedBlock(0))=="8d6","saved rolls become abilities");}
  must(dicer.json().indexOf("\"overflowed\"")<0,"the reply fits");
  // The screens: the general set with saved rolls, a D&D and a R.E.T. character.
  dicer.s=dice::State();dicer.clearResults();dicer.gridReset();dicer.applyTemplate(dice::Blank);dicer.deleteBlock(0);
  dicer.addRoll("8d6","Fireball");dicer.addRoll("d20+5","Sword attack");dicer.addRoll("2d6+3","Damage");dicer.addRoll("d20+7","Stealth");
  dicer.colorRoll(1,1);dicer.colorRoll(2,6);dicer.colorRoll(3,9);
  {int k=dicer.addBlock(dice::Track,0);dicer.setField(k,"name","Life");dicer.setValue(k,24);dicer.setField(k,"max","30");}
  dicer.addCharacter("Arwen",dice::DndTemplate);
  {const char* v[6]={"8","16","14","12","13","10"};const char* c[6]={"str","dex","con","int","wis","cha"};for(int k=0;k<6;k++)dicer.setValue(dicer.find(c[k]),atoi(v[k]));
   dicer.setValue(dicer.find("hp"),19);dicer.setField(dicer.find("hp"),"max","27");dicer.setValue(dicer.find("dss"),1);dicer.setValue(dicer.find("sl1"),1);}
  dicer.addCharacter("Yan",dice::RetTemplate);dicer.setValue(dicer.find("cha"),5);dicer.setValue(dicer.find("insp"),4);dicer.setValue(dicer.find("hp"),4);
  dicer.useCharacter(0);
#if defined(MM_HELTEC_V4)
  const int next=13,hold=0xa3,run=0xa3;const char* prefix="heltec-";
  auto snap=[&](const char* n){shot((std::string(prefix)+n).c_str());};
  for(int i=0;i<11;i++)tick();for(int i=0;i<20&&uiStatus().indexOf("\"page\":\"dice\"")<0;i++)key(uiStatus().indexOf("\"page\":\"folder\"")>=0?hold:next); // in the games folder
  if(uiStatus().indexOf("\"page\":\"dice\"")<0){printf("FAIL dice page: %s\n",uiStatus().c_str());exit(1);}
  snap("dice-closed");key(hold);must(uiStatus().indexOf("\"app_open\":true")>=0,"hold opens dice");
  snap("dice-empty");key(hold);snap("dice-menu");key(run);must(dicer.resultCount==1&&uiStatus().indexOf("\"menu\":false")>=0,"hold, hold rolls the pool");snap("dice-rpg");
  dicer.roll("d20+5","Sword attack");snap("dice-saved");dicer.roll("d4+d6+d8+d10+d12");snap("dice-shapes");
  dicer.setMode(dice::Grid);dicer.gridChoose(10);dicer.gridSetThreshold(true,4);dicer.gridRoll();snap("dice-grid");
  dicer.setMode(dice::Sheet);tick();snap("dice-counters");key(hold);
  // Count with button: click +1, hold -1, a 5 s hold leaves and takes that hold's -1 back.
  key(run);must(uiStatus().indexOf("\"dice_tapping\":true")>=0,"count with button opens");snap("dice-counting");
  key(13);key(13);must(dicer.value(0)==26,"click +1");key(0xa3);must(dicer.value(0)==25,"hold -1");
  key(0xa4);must(dicer.value(0)==26&&uiStatus().indexOf("\"dice_tapping\":false")>=0,"5 s hold leaves, -1 taken back");
  for(int i=0;i<11;i++)tick();
  // The D&D sheet: a click goes to the next block, the menu rolls the shown stat's check.
  dicer.useCharacter(1);tick();snap("dice-sheet");
  key(13);must(uiStatus().indexOf("\"sheet_block\":1")>=0,"a click: the next block");
  {uint32_t rolls=dicer.rolls;key(hold);key(run);must(dicer.rolls==rolls+1&&String(dicer.last()->formula).startsWith("d20"),"the menu rolls the check");snap("dice-sheet-roll");}
  dicer.useCharacter(2);for(int i=0;i<11;i++)tick();snap("dice-sheet-ret");
  {int want=dicer.find("cha");for(int k=0;k<80&&uiStatus().indexOf((std::string("\"sheet_block\":")+std::to_string(want)+",").c_str())<0;k++)key(13);}
  dicer.roll("r5+3",dicer.sheet.block[dicer.find("cha")].name);snap("dice-sheet-ret-roll");
  dicer.useCharacter(0);dicer.setMode(dice::Rpg);
#else
  tile("dice");shot("home-dice");key(13);
  if(uiStatus().indexOf("\"page\":\"dice\"")<0){printf("FAIL dice page: %s\n",uiStatus().c_str());exit(1);}
  shot("dice-empty");key(13);shot("dice-rpg");must(dicer.resultCount==1&&dicer.last()->parts==2,"OK rolls the pool");
  dicer.roll("d4+d6+d8+d10+d12+d20");shot("dice-shapes");
  dicer.roll("d66+d%+d66");shot("dice-d66");
  key('s');shot("dice-saved");key(0xb6);key(13);must(String(dicer.last()->label)==("Sword attack"),"saved roll from the list");shot("dice-saved-roll");
  key('e');for(int i=0;i<5;i++)key(8);for(char ch:std::string("4d6-2"))key(ch);shot("dice-formula");key(13);must(String(dicer.last()->formula)=="4d6-2","typed formula");
  key('m');for(int i=0;i<10;i++)key(0xb7);key('t');key(13);must(dicer.gridRolled&&dicer.s.gridChosen==10&&dicer.s.thresholdOn,"grid roll");shot("dice-grid");
  key('m');shot("dice-counters");key('+');must(dicer.value(0)==25,"+ on the sheet");key('v');for(int i=0;i<3;i++)key(8);key('-');key('7');key(13);must(dicer.value(0)==18,"V: -7");
  // Characters: a new one from the R.E.T. template; the D&D sheet: arrows, OK rolls a check.
  key('p');shot("dice-characters");key(0xb6);key(13);must(dicer.s.character==1,"choose Arwen");shot("dice-sheet");
  key(0xb7);{uint32_t rolls=dicer.rolls;key(13);must(dicer.rolls==rolls+1&&String(dicer.last()->formula)=="d20+3"&&String(dicer.last()->label)==dicer.sheet.block[1].name,"OK rolls the DEX check");}shot("dice-sheet-roll");
  for(int i=0;i<4;i++)tick();key(0xb6);key(0xb6);shot("dice-sheet-down");
  auto choose=[&](int want){for(int k=0;k<80&&uiStatus().indexOf((std::string("\"sheet_block\":")+std::to_string(want)+",").c_str())<0;k++)key(0xb7);must(uiStatus().indexOf((std::string("\"sheet_block\":")+std::to_string(want)+",").c_str())>=0,"choose a block");};
  {int atk=-1;for(unsigned i=0;i<dicer.sheet.count;i++)if(String(dicer.sheet.block[i].formula)=="d20+@str+@pb")atk=i;choose(atk);key('i');must(uiStatus().indexOf("\"sheet_note\":true")>=0,"I opens the note");shot("dice-sheet-note");key('i');}
  // The builder: E on a block, the arrows change its kind/rule/shape, OK types a formula, A adds a block, DEL twice deletes.
  {choose(0);unsigned blocks=dicer.sheet.count;key('e');must(uiStatus().indexOf("\"dice_sheet\":\"block\"")>=0,"E opens the builder");
   for(int k=0;k<6;k++)key(0xb6);key(0xb7);must(dicer.sheet.block[0].rule==dice::Bonus,"the rule by the arrow");key(0xb4);
   key(0xb5);key(0xb7);must(dicer.sheet.block[0].shape==dice::Square,"the shape by the arrow");shot("dice-builder");key(0xb4);
   for(int k=0;k<3;k++)key(0xb6);key(13);must(uiStatus().indexOf("\"editing\":true")>=0,"OK types the formula");for(char ch:std::string("10+@dex"))key(ch);shot("dice-builder-formula");key(13);
   must(String(dicer.sheet.block[0].formula)=="10+@dex"&&dicer.value(0)==13,"a typed formula computes");
   key(13);for(int k=0;k<10;k++)key(8);key(13);must(!dicer.sheet.block[0].formula[0],"the formula cleared");
   key('a');must(dicer.sheet.count==blocks+1&&uiStatus().indexOf("\"sheet_block\":1,")>=0,"A adds a block after it");key(0xb7);key(0xb7);must(dicer.sheet.block[1].kind==dice::Pips&&dicer.fresh(1)&&dicer.sheet.block[1].max==3,"a new block takes the defaults of its kind");shot("dice-builder-new");
   key(8);key(8);must(dicer.sheet.count==blocks&&uiStatus().indexOf("\"dice_sheet\":\"main\"")>=0,"DEL twice deletes");}
  key('p');key(0xb6);key(13);must(dicer.s.character==2,"choose Yan");choose(0);dicer.roll("r5+3",dicer.sheet.block[dicer.find("cha")].name);shot("dice-sheet-ret");
  choose(dicer.find("insp"));for(int k=0;k<3;k++)tick();shot("dice-sheet-ret-low");
  key('p');key('a');for(char ch:std::string("Mira"))key(ch);key(13);must(uiStatus().indexOf("\"dice_sheet\":\"templates\"")>=0,"name, then the template");shot("dice-templates");
  key(0xb6);key(0xb6);key(13);must(dicer.s.characters==4&&dicer.find("mind")>=0,"a R.E.T. character from the screen");
  dicer.command("dice char del");
  // A sheet from a contact: the mark by the name, the offer page.
  {dicer.useCharacter(1);previewSent.clear();dicer.command("dice sheet send "+meshRadio.idText(peerId(0)));size_t done=0;
   while(done<previewSent.size()){PreviewSent p=previewSent[done++];dicer.delivery(p.id,ChatMessage::Delivered);dicer.receive(peerId(0),"Heltec V4",p.text.c_str());}dicer.tick();
   key('p');shot("dice-characters-offer");key('o');shot("dice-offer");key(13);must(dicer.s.characters==4&&!dicer.offered,"accepted from the screen");dicer.command("dice char del");
   dicer.useCharacter(1);key('p');key('s');shot("dice-send");key(0x86);key(0x86);}
  dicer.useCharacter(0);key('1');
#endif
  config.dimAfter=dim;config.autoLock=lock;printf("dice checks passed\n");}
// Apps in the chosen order ("apps" setting): hidden ones get no tile and no click; Settings comes last even when the
// setting names it first.
 {auto page=[](const char* want){std::string w=std::string("\"page\":\"")+want+"\"";if(uiStatus().indexOf(w.c_str())<0){printf("FAIL apps order, want %s: %s\n",want,uiStatus().c_str());exit(1);}};
  strlcpy(config.apps,"settings -chats -nodes map -dice -quick -people",sizeof config.apps);
#if defined(MM_HELTEC_V4)
  const int next=
   13;
  for(int i=0;i<4&&uiStatus().indexOf("\"page\":\"home\"")<0;i++)key(0x86);page("home");shot("heltec-apps-home");key(next);page("gps"); // the apps the setting does not name follow in the default order, Settings last
  for(int i=0;i<14&&uiStatus().indexOf("\"page\":\"home\"")<0;i++){key(next);if(uiStatus().indexOf("\"page\":\"messages\"")>=0||uiStatus().indexOf("\"page\":\"nodes\"")>=0){printf("FAIL hidden page shown\n");exit(1);}}page("home");
#else
  key(0x82);shot("home-apps");key(13);page("map");key(0x82);key(0xb5);key(13);page("settings");key(0x82);
#endif
  config.apps[0]=0;printf("apps order checks passed\n");}
 // Full history: a busy channel recycles its own oldest rows; a quiet private chat keeps its messages.
 {uint64_t pub=0,priv=0;for(unsigned i=0;i<meshRadio.channelCount;i++){if(channels::isPublic(meshRadio.channelList[i].secret))pub=meshRadio.channelList[i].id;if(!strcmp(meshRadio.channelList[i].name,"Friends"))priv=meshRadio.channelList[i].id;}
  auto rows=[](uint64_t to){unsigned n=0;for(unsigned i=0;i<meshRadio.historyCount;i++)n+=meshRadio.history[i].destination==to;return n;};
  std::vector<ChatMessage> keep;for(unsigned i=0;i<meshRadio.historyCount;i++)keep.push_back(meshRadio.history[i]); // the later checks count on this history
  meshRadio.sendMessage("see you at the gate",priv); // the preview's sendMessage stores through addMessage
  unsigned before=rows(priv);
  for(int i=0;i<150;i++)meshRadio.sendMessage("public "+String(i),pub);
  if(!pub||!priv||!before||rows(priv)!=before){printf("FAIL busy Public pushed out the private channel: %u of %u private messages left\n",rows(priv),before);exit(1);}
  printf("history fairness: %u private messages kept through 150 public ones\n",before);
  meshRadio.historyClear();for(auto& m:keep)if(ChatMessage* s=meshRadio.historyPush())*s=m;}
#if defined(MM_ONE_BUTTON)
// Double click = back (config.doubleBack): a click waits for a second one; counting keeps its clicks immediate.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL double click %s: %s\n",why,uiStatus().c_str());exit(1);}};
  auto has=[](const char* s){return uiStatus().indexOf(s)>=0;};
  auto twice=[](){uiKey(13);fakeMillis+=200;uiKey(13);tick();};
  strlcpy(config.apps,"quick people dice",sizeof config.apps);config.dimAfter=0;config.autoLock=0;
  key(0x86);twice();must(has("\"page\":\"people\""),"off: two quick clicks are two clicks");
  key(0x86);config.doubleBack=true;
  uiKey(13);must(has("\"page\":\"home\"")&&has("\"click_wait\":true"),"a click waits for a second one");
  tick();must(has("\"page\":\"quick\"")&&has("\"click_wait\":false"),"a single click acts after the wait");
  key(0xa3);key(0xa3);must(has("\"app_open\":true")&&has("\"quick_targets\":true"),"hold opens Quick Send and its recipients");
  twice();must(has("\"quick_targets\":false")&&has("\"app_open\":true"),"back closes the recipients");
  twice();must(has("\"page\":\"quick\"")&&has("\"app_open\":false"),"back closes the app");
  twice();must(has("\"page\":\"home\""),"back: the previous page");
  uiKey(13);fakeMillis+=200;uiKey(0xa3);tick();must(has("\"page\":\"quick\"")&&has("\"app_open\":true"),"a hold after a click: the click first");
  key(0x86);key(13);key(13);must(has("\"page\":\"people\""),"people");key(0xa3);int32_t before=people::value();
  uiKey(13);must(people::value()==before+1&&has("\"click_wait\":false"),"counting: a click counts at once");
  twice();must(people::value()==before+3&&has("\"app_open\":true"),"counting: two quick clicks count twice");
  people::change(-3);config.doubleBack=false;key(0x86);config.apps[0]=0;
  for(int i=0;i<20&&!has("\"page\":\"settings\"");i++)key(13);key(0xa3);for(int i=0;i<5;i++)key(13);shot("heltec-settings-double");
  key(0xa3);must(config.doubleBack&&has("\"menu\":true"),"the settings menu switches it on");shot("heltec-settings-double-on");key(0xa3);
  must(!config.doubleBack,"and off");for(int i=0;i<11;i++)tick();key(0x86);printf("double click checks passed\n");}
#endif
// Quick Send, manual counting and a persistent roll mode: the production key paths.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL wishlist UI %s: %s\n",why,uiStatus().c_str());exit(1);}};
  strlcpy(config.apps,"quick people dice",sizeof config.apps);config.dimAfter=0;config.autoLock=0;
#if defined(MM_HELTEC_V4)
  const int step=13,hold=0xa3,choose=13;
  key(0x86);key(step);must(uiStatus().indexOf("\"page\":\"quick\"")>=0&&uiStatus().indexOf("\"app_open\":false")>=0,"Quick Send waits for a hold");shot("heltec-quick-closed");unsigned passed=meshRadio.historyCount;key(step);
  must(uiStatus().indexOf("\"page\":\"people\"")>=0&&uiStatus().indexOf("\"app_open\":false")>=0,"click passes Quick Send");int32_t untouched=people::value();key(step);must(uiStatus().indexOf("\"page\":\"dice\"")>=0&&people::value()==untouched,"click passes the counter without counting");
  unsigned unrolled=dicer.rolls;key(step);must(uiStatus().indexOf("\"page\":\"dice\"")<0&&dicer.rolls==unrolled&&meshRadio.historyCount==passed,"click passes dice without rolling");
  key(0x86);key(step);key(hold);
  must(uiStatus().indexOf("\"page\":\"quick\"")>=0&&uiStatus().indexOf("\"quick_row\":0")>=0,"open Quick Send on recipient card");shot("heltec-quick");unsigned sent=meshRadio.historyCount;key(hold);
  must(uiStatus().indexOf("\"quick_targets\":true")>=0&&meshRadio.historyCount==sent,"recipient card opens chooser without sending");shot("heltec-quick-targets");key(0x86);
  must(uiStatus().indexOf("\"page\":\"quick\"")>=0&&uiStatus().indexOf("\"quick_row\":0")>=0,"cancel returns to recipient card");key(hold);key(choose);uint64_t to=quickSend::target(1);key(hold);
  must(quickSend::state.to==to&&uiStatus().indexOf("\"quick_index\":0")>=0&&meshRadio.historyCount==sent,"recipient confirmation selects first preset without sending");for(int i=0;i<4;i++)tick();shot("heltec-quick-preset");key(hold);
  must(meshRadio.historyCount==sent+1&&String(meshRadio.history[sent].text)==quickSend::state.text[0]&&meshRadio.history[sent].destination==to,"first preset still sends its own text to chosen recipient");
  for(unsigned i=1;i<quickSend::Count;i++)key(choose);for(int i=0;i<4;i++)tick();shot("heltec-quick-last");key(hold);
  must(meshRadio.historyCount==sent+2&&String(meshRadio.history[sent+1].text)==quickSend::state.text[quickSend::Count-1]&&meshRadio.history[sent+1].destination==to,"last preset remains reachable and sends its own text");
  key(13);key(hold);must(uiStatus().indexOf("\"page\":\"people\"")>=0,"Quick exit advances to counter");shot("heltec-people-closed");key(hold);must(uiStatus().indexOf("\"app_open\":true")>=0,"hold opens the counter");int32_t manual=people::value();key(13);must(people::value()==manual+1,"manual +1");key(hold);shot("heltec-people-menu");key(hold);must(people::value()==manual,"manual -1 menu");
  key(hold);key(13);key(hold);must(people::tally.count==2&&people::tally.current==1,"menu adds a card and opens it");key(13);key(13);must(people::value()==2,"the new card counts");
  people::rename(1,"Coffee");fakeMillis+=4000;tick();shot("heltec-people-two");key(hold);key(13);key(hold);must(people::tally.current==0&&people::value()==manual,"menu turns to the next card");
  people::select(1);key(hold);for(int i=0;i<4;i++)key(13);key(hold);must(people::tally.count==2,"delete asks again");shot("heltec-people-delete");key(hold);must(people::tally.count==1,"second hold deletes");
  shot("heltec-people");
  key(hold);StaticJsonDocument<768>d;deserializeJson(d,uiStatus());unsigned n=d["menu_count"]|0;must(n>=3,"counter exit menu");for(unsigned i=0;i<n-2;i++)key(13);key(hold);must(uiStatus().indexOf("\"page\":\"dice\"")>=0,"counter exit advances to dice");key(hold);
  dicer.setMode(dice::Rpg);unsigned rolls=dicer.rolls;key(13);must(dicer.rolls==rolls+1,"short press rolls");ChatMessage m;m.source=peerId(0);strcpy(m.name,"Preview");strcpy(m.text,"message while rolling");notifications::incoming(m);tick();must(uiStatus().indexOf("\"popup\":false")>=0,"message does not take the roll button");key(13);must(dicer.rolls==rolls+2,"next short press rolls again");config.dimAfter=10;fakeMillis+=12000;tick();must(uiScreenOff(),"dice screen dims");key(13);must(!uiScreenOff()&&dicer.rolls==rolls+3,"dark press wakes and rolls");key(hold);deserializeJson(d,uiStatus());n=d["menu_count"]|0;for(unsigned i=0;i<n-2;i++)key(13);key(hold);must(uiStatus().indexOf("\"page\":\"dice\"")<0,"exit through menu");
#else
  key(0x82);key(13);must(uiStatus().indexOf("\"page\":\"quick\"")>=0,"open Quick Send");shot("quick");
  unsigned sent=meshRadio.historyCount;key(13);must(uiStatus().indexOf("\"quick_targets\":true")>=0&&meshRadio.historyCount==sent,"first row opens recipients without sending");shot("quick-targets");
  key(0x86);must(uiStatus().indexOf("\"selected\":0")>=0,"cancel returns to recipient card");key(13);key(13);
  must(uiStatus().indexOf("\"quick_index\":0")>=0,"recipient confirmation selects first preset");shot("quick-preset");key(13);
  must(meshRadio.historyCount==sent+1&&String(meshRadio.history[sent].text)==quickSend::state.text[0],"first preset still sends its own text");
  key(0xb5);key(0xb5);shot("quick-last");key(13);
  must(meshRadio.historyCount==sent+2&&String(meshRadio.history[sent+1].text)==quickSend::state.text[quickSend::Count-1],"last preset remains reachable and sends its own text");
  key(0x86);tile("people");key(13);int32_t manual=people::value();key(13);must(people::value()==manual+1,"counter +1");key(0xb6);must(people::value()==manual,"counter -1");
  people::rename(0,"Guests");people::set(0,27);shot("people");
  key(0xb7);must(uiStatus().indexOf("\"tally_new\":true")>=0,"right of the last card: a new one");shot("people-new");key(13);must(people::tally.count==2&&people::tally.current==1,"OK adds a card");
  key('n');for(char ch:std::string("Coffee"))key(ch);shot("people-name");key(13);key(13);key(13);must(people::value()==2,"the new card counts on its own");
  key(0xb4);must(people::tally.current==0&&people::value()==27,"left turns back to the first card");key(0xb7);key(0x08);key(0x08);must(people::tally.count==1,"DEL twice deletes");
  people::add("Laps");people::set(1,12);people::recolor(1,7);people::add("Sets");people::set(2,4);people::recolor(2,5);people::select(0);fakeMillis+=4000;tick();shot("people-cards");
  people::remove(2);people::remove(1);key(0x86);
#endif
  config.apps[0]=0;printf("wishlist UI checks passed\n");}
// Wardrive: off, then listening and pings along a street; its points on the map.
 {auto must=[](bool ok,const char* why){if(!ok){printf("FAIL wardrive UI %s: %s\n",why,uiStatus().c_str());exit(1);}};
  strlcpy(config.apps,"wardrive",sizeof config.apps);config.dimAfter=0;config.autoLock=0;
#if defined(MM_HELTEC_V4)
  for(int i=0;i<4&&uiStatus().indexOf("\"page\":\"home\"")<0;i++)key(0x86);key(13);must(uiStatus().indexOf("\"page\":\"wardrive\"")>=0,"open wardrive");shot("heltec-wardrive-off");
  key(0xa3);shot("heltec-wardrive-menu");key(0xa3);must(wardrive::running(),"menu starts it");wardriveData();tick();shot("heltec-wardrive");
  key(0xa3);key(13);key(13);key(0xa3);shot("heltec-wardrive-repeaters");key(0xa3);key(13);key(13);key(0xa3);key(0x86);
#else
  key(0x86);key(0x82);key(13);must(uiStatus().indexOf("\"page\":\"wardrive\"")>=0,"open wardrive");shot("wardrive-off");
  key(13);must(wardrive::settings.passive&&wardrive::settings.ping,"OK starts listening and pings");wardriveData();tick();shot("wardrive");
  key(0x85);bool follow=maps.follow;maps.follow=false;maps.center(52.3743,4.8975);shot("wardrive-map");maps.follow=follow;key(0x82);
#endif
  {StaticJsonDocument<64>d;d["action"]="stop";wardrive::command(d.as<JsonObjectConst>());}config.apps[0]=0;printf("wardrive UI checks passed\n");}
// Power off last: the screens stop taking keys once it is requested.
#if defined(MM_HELTEC_V4)
 powerOff();shot("heltec-poweroff");uiFarewell();shot("heltec-poweroff-done");
#else
 // Firmware update: its row above the first app of Home, which stays the selected one; the page with and without
 // Wi-Fi, the download, which keeps every key but BACK, and the page from Settings with nothing newer.
 {auto at=[](const char* what,const char* part){if(uiStatus().indexOf(part)<0){fprintf(stderr,"FAIL update, %s: %s\n",what,uiStatus().c_str());exit(1);}};
  auto wasState=internet.state;internet.state=Internet::Off;key(0x82);at("Home without the row","\"selected\":0,");
  updater::previewNew=true;tick();key(0x90);for(int i=0;i<6;i++)key(0xb6);shot("settings-update-new");key(0x82);key(0xb5);key(0xb6);at("the row came: still on Chats","\"selected\":1,");shot("home-update");
  key(0x81);key(0x82);at("Home opens on Chats","\"selected\":1,");key(13);at("row 1 is Chats","\"page\":\"threads\"");key(0x82);
  key(0xb5);key(13);at("row 0 opens the page","\"page\":\"update\"");shot("update-offline");
  key(13);at("no Wi-Fi: OK opens the networks","\"page\":\"internet\"");
  {bool was=internet.enabled;unsigned seen=internet.seenCount;internet.enabled=false;internet.seenCount=0;for(unsigned n:{1u,5u}){previewSaved=n;key(0xb6);key(0xb5);shot(("internet-off-"+String(n)).c_str());}previewSaved=0;internet.enabled=was;internet.seenCount=seen;} // the hint stays clear of the list
  key(0x86);at("and BACK returns","\"page\":\"update\"");
  internet.state=Internet::Online;shot("update");
  {auto cut=[&](const char* what,const char* in,const char* want){char b[200];strcpy(b,in);size_t n=notes::keepNewer(b,strlen(b),"1.13.0");if(strcmp(b,want)||n!=strlen(want)){fprintf(stderr,"FAIL changes, %s: %s\n",what,b);exit(1);}};
   cut("only newer","# 1.14.0 d\n+ a\n# 1.13.0 d\n+ b\n","# 1.14.0 d\n+ a\n");cut("nothing newer","# 1.13.0 d\n+ b\n","");cut("an error page","<html>\n","");cut("empty","","");
   cut("cut off in a line","# 1.14.0 d\n+ a\n+ bro","# 1.14.0 d\n+ a\n");cut("no line end","# 1.14.0","");cut("a broken version","# 1.14.0 d\n+ a\n# x\n+ b\n","# 1.14.0 d\n+ a\n");}
  key(0xb7);at("Right: the second button","\"selected\":1,");shot("update-second");key(0xb4);at("Left: install","\"selected\":0,");key(0xb7);key(13);at("OK opens what is new","\"page\":\"changes\"");shot("update-changes");key(0xb6);at("it scrolls","\"selected\":1,");
  for(int i=0;i<60;i++)key(0xb6);shot("update-changes-end");{auto first=[]{String s=uiStatus();return atoi(s.c_str()+s.indexOf("\"selected\":")+11);};int end=first();key(0xb6);if(end<2||end>20||first()!=end){fprintf(stderr,"FAIL changes: the end, row %d\n",first());exit(1);}}
  if(strstr(updater::changeList(),"1.13.0")||!strstr(updater::changeList(),"1.14.0")){fprintf(stderr,"FAIL changes: which versions\n");exit(1);}
  updater::previewNotes=false;updater::previewChanges++;tick();shot("update-changes-none");updater::previewNotes=true;updater::previewChanges++;tick();
  key(0x86);at("BACK to the update","\"page\":\"update\"");at("on Install again","\"selected\":0,");
  key(13);updater::previewPercent=42;shot("update-loading");
  key(0x82);at("HOME does not leave the download","\"page\":\"update\"");key(0x86);shot("update-cancelled");at("BACK cancels first","\"page\":\"update\"");
  key(0x86);at("BACK to Home's row","\"page\":\"home\"");at("BACK to Home's row","\"selected\":0,");
  updater::previewNew=false;updater::previewError="";updater::previewPercent=0;tick();at("the row went","\"selected\":0,");
  key(0x90);for(int i=0;i<6;i++)key(0xb6);shot("settings-update");key(13);at("Settings row 6","\"page\":\"update\"");shot("update-none");
  {auto was=internet.state;internet.state=Internet::Off;shot("update-none-offline");key(0xb7);key(13);at("what is new without Wi-Fi","\"page\":\"changes\"");shot("changes-installed");if(strncmp(updater::changeList(),"# 1.13.0",8)){fprintf(stderr,"FAIL changes: the installed version first\n");exit(1);}key(0x86);internet.state=was;}
  key(0x86);at("BACK to Settings","\"page\":\"settings\"");
  updater::previewBack=true;key(13);shot("update-back");updater::previewBack=false;internet.state=wasState;key(0x82);}
 key(0x90);key(0xb5);shot("settings-poweroff");key(13);key(13);
 if(!powerOffPending()){printf("FAIL Turn off needs two OK\n");exit(1);}
 shot("poweroff");uiFarewell();shot("poweroff-done");
#endif
// Checkers, sea battle and the app folders: their own files (statements of this function).
#if defined(MM_HELTEC_V4)
#include "scenario_games_compact.inc"
#else
#include "scenario_games_m9.inc"
#endif
}
