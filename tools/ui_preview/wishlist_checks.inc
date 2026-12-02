// Exercise the production modules with in-memory storage and a deterministic clock.
static void wishlistChecks(){
 auto must=[](bool ok,const char* what){if(!ok){printf("FAIL wishlist %s\n",what);exit(1);}};
 auto runQuick=[](const char* action,int index=-1,const char* text=nullptr,const char* to=nullptr){StaticJsonDocument<512>d;d["action"]=action;if(index>=0)d["index"]=index;if(text)d["text"]=text;if(to)d["to"]=to;return quickSend::command(d.as<JsonObjectConst>());};
 auto runPeople=[](const char* action,const char* key=nullptr,int value=0){StaticJsonDocument<128>d;d["action"]=action;if(key)d[key]=value;return people::command(d.as<JsonObjectConst>());};
 bool fs=hardware.fsOk;hardware.fsOk=true;
 struct Value {uint32_t number;};Value value{};
 must(blob::save("/meshmesh/check",7,Value{1})&&blob::save("/meshmesh/check",7,Value{2}),"two verified writes");
 previewFs::files()["/meshmesh/check.0"][4]^=0x80;
 must(blob::load("/meshmesh/check",7,value)&&value.number==1,"corrupt generation recovers the previous slot");
 must(blob::save("/meshmesh/check",7,Value{3})&&blob::load("/meshmesh/check",7,value)&&value.number==3,"write after interrupted slot");
 must(notifications::mentioned("@[ИГОРЬ] приём","Игорь","")&&!notifications::mentioned("Игорь пришёл","Игорь",""),"Cyrillic explicit mention");
 must(notifications::mentioned("Еду в КАЗАНЬ","Игорь","самара, Казань"),"configured words fold case");
 must(!notifications::enabled(0,true)&&notifications::enabled(2,true)&&!notifications::enabled(2,false),"notification modes");
 std::vector<ChatMessage> history;for(unsigned i=0;i<meshRadio.historyCount;i++)history.push_back(meshRadio.history[i]);
 auto originalPolicy=meshRadio.channelList[0].policy;meshRadio.channelList[0].policy.priority=0;meshRadio.channelList[0].policy.deviceLimit=8;
 meshRadio.historyClear();for(unsigned i=0;i<20;i++)meshRadio.sendMessage("retention "+String(i));
 must(meshRadio.historyCount==8&&String(meshRadio.history[0].text)=="retention 12","per-channel cap removes oldest rows");
 // Every conversation keeps up to 64 of its own; another conversation's traffic never pushes them out.
 meshRadio.historyClear();for(unsigned i=0;i<100;i++)meshRadio.sendMessage("direct "+String(i),peerId(0));
 must(meshRadio.historyCount==64&&String(meshRadio.history[0].text)=="direct 36","a direct chat keeps its newest 64");
 for(unsigned i=0;i<20;i++)meshRadio.sendMessage("low priority "+String(i));
 unsigned low=0,direct=0;for(unsigned i=0;i<meshRadio.historyCount;i++){low+=meshRadio.history[i].destination==meshmesh::Broadcast;direct+=meshRadio.history[i].destination==peerId(0);}
 must(meshRadio.historyCount==72&&low==8&&direct==64,"a busy bounded channel keeps its eight and leaves the direct chat its 64");
 // The board's room full: the oldest direct message gives up its slot; a channel keeps its own.
 meshRadio.historyClear();
 for(unsigned c=0;c<MM_HISTORY_CHATS;c++)for(unsigned i=0;i<64;i++){ChatMessage* s=meshRadio.historyPush();must(s,"a free slot");s->source=meshRadio.nodeId;s->destination=0x10000+c;s->outgoing=true;s->id=c*64+i;}
 must(meshRadio.historyCount==MeshRadio::HistoryCap,"the board's room fills");
 meshRadio.sendMessage("channel on a full board");
 must(meshRadio.historyCount==MeshRadio::HistoryCap&&meshRadio.history[0].id==1&&String(meshRadio.history[MeshRadio::HistoryCap-1].text)=="channel on a full board","a full board takes the oldest direct message");
 meshRadio.sendMessage("one more",0x10000+5);
 unsigned five=0;for(unsigned i=0;i<meshRadio.historyCount;i++)five+=meshRadio.history[i].destination==0x10000+5;
 must(meshRadio.historyCount==MeshRadio::HistoryCap&&five==64,"a full direct chat replaces its own oldest");
 // The web page's selection: the newest, the newest of each older conversation, and one chat in full.
 {const uint16_t* pick;unsigned n=meshRadio.historySelect(pick,0);
  must(n>=128&&n<=128+MM_HISTORY_CHATS+1&&pick[n-1]==meshRadio.historyCount-1,"default selection: newest plus one per conversation");
  unsigned m=meshRadio.historySelect(pick,0x10000+3,0);bool all=m==64;for(unsigned i=0;i<m&&all;i++)all=meshRadio.history[pick[i]].destination==0x10000+3;
  must(all,"one conversation alone");}
 meshRadio.historyClear();for(unsigned i=0;i<10;i++)meshRadio.sendMessage("snapshot "+String(i));
 {HistoryReply reply;must(reply.begin(),"stream snapshot allocated");String expected=meshRadio.history[7].text;strcpy(meshRadio.history[7].text,"changed after snapshot");String output;
  while(!reply.finished()){size_t size=0;const uint8_t* bytes=reply.peek(size);must(size&&bytes&&reply.okay(),"stream prepared");size=std::min(size,size_t(7));for(size_t i=0;i<size;i++)output+=char(bytes[i]);reply.advance(size);}
  DynamicJsonDocument decoded(65536);must(!deserializeJson(decoded,output)&&decoded.as<JsonArray>().size()==8&&decoded[7]["text"]==expected,"partial writes keep a complete immutable snapshot");}
 // The same production compactor survives both a partial file and a failed rename.
 previewFs::files().erase("/meshmesh/history.jsonl");previewFs::files().erase("/meshmesh/history.previous.jsonl");previewFs::files().erase("/meshmesh/history.next.jsonl");
 meshRadio.historyClear();nextId=0;for(unsigned i=0;i<20;i++)meshRadio.sendMessage("storage check");
 must(meshRadio.historyCount==8,"storage retains cap");meshRadio.trimHistory();meshRadio.compactHistory();for(unsigned i=0;i<4;i++)meshRadio.tick();meshRadio.historyClear();meshRadio.restoreHistory();must(meshRadio.historyCount==8&&meshRadio.history[0].id==13,"partial snapshot recovers old complete log");
 for(unsigned i=0;i<8;i++)meshRadio.tick();previewFs::renameFailures=1;meshRadio.tick();
 meshRadio.sendMessage("after rename failure");for(unsigned i=0;i<70;i++)meshRadio.tick();meshRadio.historyClear();meshRadio.restoreHistory();must(meshRadio.historyCount==8&&meshRadio.history[0].id==14&&meshRadio.history[7].id==21,"failed commit retries without losing a new message");
 // A start whose history is within its limits writes nothing back (no rewrite per boot).
 for(unsigned i=0;i<200;i++)meshRadio.tick();meshRadio.historyClear();
 {unsigned long before=previewFs::written;meshRadio.restoreHistory();for(unsigned i=0;i<40;i++)meshRadio.tick();must(previewFs::written==before,"a start within the limits writes nothing back");}
 for(const char* path:{"/meshmesh/history.jsonl","/meshmesh/history.previous.jsonl","/meshmesh/history.next.jsonl"})previewFs::files().erase(path);
 meshRadio.channelList[0].policy=originalPolicy;meshRadio.historyClear();for(auto& m:history)if(ChatMessage* s=meshRadio.historyPush())*s=m;
 auto quick=quickSend::state;
 must(runQuick("set",0,"Got it\nOn site").startsWith("OK"),"multiline template saved");quickSend::begin();must(String(quickSend::state.text[0])=="Got it\nOn site","template survives reload");
 must(runQuick("target",-1,nullptr,"1122334455667788").startsWith("ERR"),"missing target rejected");
 unsigned before=meshRadio.historyCount;must(quickSend::send(0,0x1122334455667788ULL).startsWith("ERR")&&meshRadio.historyCount==before,"missing target never broadcasts");
 std::string longText(161,'x');must(runQuick("set",0,longText.c_str()).startsWith("ERR"),"template UTF-8 byte cap");
 must(runQuick("set",0,std::string(160,'x').c_str()).startsWith("OK")&&quickSend::send(0).startsWith("ERR"),"recipient limit enforced at send");
 quickSend::state=quick;
 auto gps=hardware.gps;bool trust=hardware.clockTrusted,conflict=hardware.clockConflict;String source=hardware.clockSource;
 hardware.gps.location.valid=true;hardware.gps.date.valid=true;hardware.gps.time.valid=true;hardware.gps.satellites.v=10;
 must(hardware.setUtc(uint32_t(time(nullptr)),"phone",true)&&hardware.clockConflict,"phone time does not trust a conflicting GPS fix");
 hardware.gps.date.valid=false;must(hardware.setUtc(uint32_t(time(nullptr)),"phone",true)&&!hardware.clockConflict,"phone time with no GPS conflict");
 hardware.gps=gps;hardware.clockTrusted=trust;hardware.clockConflict=conflict;hardware.clockSource=source;
 auto peopleSettings=people::settings;people::settings.ble=true;people::settings.rssi=-85;people::settings.window=30;people::resetWindow();
 people::hear(false,1,-60);people::hear(false,1,-55);people::hear(false,2,-99);must(people::count(false)==1,"BLE duplicates and RSSI threshold");
 for(unsigned i=2;i<140;i++)people::hear(false,i,-60);must(people::count(false)==128&&people::saturated(false)&&people::dropped(false)>0,"bounded device table reports saturation");
 fakeMillis+=30001;must(people::count(false)==0,"device window expires");
 must(runPeople("settings","window",-1).startsWith("ERR"),"window validation");
 auto tally=people::tally;people::tally=people::Tally{};must(!people::change(-1)&&people::change(1)&&people::value()==1,"counter independent and bounded");
 must(people::add("Coffee")&&people::tally.count==2&&people::tally.current==1&&people::value()==0,"a new card opens at zero");must(!people::add(std::string(24,'x').c_str()),"card name byte cap");
 must(people::change(3)&&people::select(0)&&people::value()==1,"cards count apart");people::flush();people::tally=people::Tally{};people::begin();must(people::tally.count==2&&people::tally.list[1].value==3&&people::name(1)=="Coffee","cards survive reload");
 must(runPeople("delete","index",1).startsWith("OK")&&runPeople("delete","index",0).startsWith("ERR"),"the last card stays");must(people::name(0)==String(tr("Counter "))+"1","an unnamed card is numbered");
 people::tally=tally;people::flush();
 people::settings=peopleSettings;people::resetWindow();hardware.fsOk=fs;
 notifications::Event event;while(notifications::take(event)){}
 ChatMessage sent;sent.destination=meshmesh::Broadcast;sent.packet=12345;notifications::emit(notifications::Transmitted,sent);notifications::repeatPacket(12345);fakeMillis+=30001;notifications::tick();while(notifications::take(event))must(event.kind!=notifications::Unconfirmed,"repeat outside retained history cancels timeout");
 must(appsOldDefault("chats nodes chess pet dice quick people radar gps ble settings health wardrive")&&appsOldDefault("chats map nodes nav connect radar health settings solitaire chess pet dice quick people wardrive"),"old default orders reset");
 must(!appsOldDefault("")&&!appsOldDefault("settings chats nodes")&&!appsOldDefault("chats map nodes -pet")&&!appsOldDefault("chats quick nodes nav map radar"),"chosen orders stay");
 printf("wishlist module checks passed\n");
}
