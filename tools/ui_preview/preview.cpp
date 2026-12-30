#include <iostream>
// Host renderer for the production screen UI. It links the real src/ui/Ui.cpp
// (or src/ui/UiHeltec.cpp) against in-memory state and writes PPM frames, so
// layout can be reviewed without a device. It is not a hardware check.
#include "core/App.h"
#include "core/TimeZone.h"
#include "mesh/HistoryReply.h"
#include "ui/TimeText.h"
#include "ui/Theme.h"
#include "ui/Notifications.h"
#include "mesh/QuickSend.h"
#include "apps/People.h"
#include "core/BlobStore.h"
#include "hw/Hardware.h"
#include "hw/FastCanvas.h"
#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include <Utils.h>
#include "apps/Wardrive.h"
#include "apps/BatteryLog.h"
#include "mesh/Blocklist.h"
#include "mesh/Aliases.h"
#include "mesh/PacketLog.h"
#include "mesh/Remote.h"
#include "mesh/RadioPresets.h"
#include "apps/Maps.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#include "games/duel/Duel.h"
#include "ui/Navigation.h"
#include "Wire.h"
#include <time.h>
#include <string>
#include <vector>
HardwareSerialShim Serial;EspShim ESP;SPIClass SPI;TwoWire Wire,Wire1;
size_t Print::print(const String& s){return write((const uint8_t*)s.c_str(),s.length());}
static uint32_t fakeMillis=100000;
uint32_t millis(){return fakeMillis;}
Config config;Hardware hardware;MeshRadio meshRadio;Maps maps;Navigation navigation;
void Config::load(){}bool Config::save(){return true;}bool Config::valid() const{return true;}
bool Config::allowed() const{return radioarea::allows(area,frequency,bandwidth);}int Config::offsetAt(time_t at) const{return zones::offsetAt(zone,utcOffset,at);}bool Config::canTransmit() const{return area&&allowed();}

bool Config::quietNow() const{time_t at=time(nullptr);if(!quiet||quietFrom==quietUntil||at<1700000000)return false;unsigned m=(at+offsetAt(at)*60)/60%1440;return quietFrom<quietUntil?m>=quietFrom&&m<quietUntil:m>=quietFrom||m<quietUntil;} // as Config.cpp
static bool wifiOn=false,bleOn=false;
bool portalActive(){return wifiOn;}String portalPassword(){return "k7pm3xq9rt4w";}void portalToggle(){wifiOn=!wifiOn;}
bool bleEver=false;bool bleActive(){return bleOn;}void bleToggle(){bleOn=!bleOn;bleEver|=bleOn;}bool bleRestartSaves(){return !bleOn&&bleEver;}uint32_t blePin(){return 123456;}
// Repeater and room sessions (src/mesh/Remote.inc): fake answers, set up with the nodes below.
namespace remote{Session sessions[MaxSessions];Trace trace;
Session* find(uint64_t id){for(auto& x:sessions)if(x.id&&x.id==id)return &x;return nullptr;}
uint64_t passwordFor=0;uint32_t passwordAsks=0;
bool readOnly(uint64_t id){Session* s=find(id);return s&&s->login==Done&&s->readOnly;}
NoAnswer noAnswer(const Session& s){return s.login!=Silent?Answered:!s.nearby?Unreachable:s.password[0]?WrongPassword:Password;}
bool login(uint64_t,const String&,bool){return true;}bool status(uint64_t){return true;}bool command(uint64_t,const String&){return true;}bool traceTo(uint64_t){return true;}
bool traceable(uint64_t id){Peer* p=nullptr;for(unsigned i=0;i<meshRadio.peerCount;i++)if(meshRadio.peers[i].id==id)p=&meshRadio.peers[i];return p&&(p->type==2||(p->pathLength!=255&&(p->pathLength&63)));}
bool saved(uint64_t){return true;}void tick(){}String json(){return "{}";}String usbCommand(const String&){return "OK";}}
String bleName(){return String("MeshCore-")+config.name+" 5EA1";}void bleRename(){}
String configJson(){return "{}";}
// The switches the checks read back and the Screen & device values, so a save in the simulator keeps them.
String applySettings(JsonObjectConst v){if(v.containsKey("double_back"))config.doubleBack=v["double_back"];
 if(v.containsKey("sound"))config.sound=v["sound"];if(v.containsKey("quiet"))config.quiet=v["quiet"];
 if(v.containsKey("quiet_from"))config.quietFrom=v["quiet_from"];if(v.containsKey("quiet_until"))config.quietUntil=v["quiet_until"];
 if(v.containsKey("brightness"))config.brightness=v["brightness"];if(v.containsKey("auto_lock"))config.autoLock=v["auto_lock"];
 if(v.containsKey("dim_after"))config.dimAfter=v["dim_after"];if(v.containsKey("utc_offset"))config.utcOffset=v["utc_offset"];if(v.containsKey("units"))config.imperial=String(v["units"]|"")=="imperial";if(v.containsKey("time_format"))config.hour12=String(v["time_format"]|"")=="12h";if(v.containsKey("time_zone")){int z=zones::fromCode(v["time_zone"]|"");if(z<0)return "ERR time_zone";config.zone=z;}
 if(v.containsKey("battery_volts"))config.batteryVolts=v["battery_volts"];if(v.containsKey("lock_details"))config.lockDetails=v["lock_details"];
 if(v.containsKey("notify_wake"))config.notifyWake=v["notify_wake"];if(v.containsKey("notify_popup"))config.notifyPopup=v["notify_popup"];
 if(v.containsKey("key_light"))config.keyLight=v["key_light"];
 if(v.containsKey("theme"))for(unsigned i=0;i<themeCount;i++)if(String(v["theme"]|"")==themes[i]->code)config.theme=i;
 if(v.containsKey("area")){int a=radioarea::fromCode(v["area"]|"");if(a<0)return "ERR area";uint8_t from=config.area;config.area=a;radiopresets::areaChanged(config,from);}
 if(v.containsKey("frequency"))config.frequency=v["frequency"];if(v.containsKey("bandwidth"))config.bandwidth=v["bandwidth"];
 if(v.containsKey("sf"))config.sf=v["sf"];if(v.containsKey("cr"))config.cr=v["cr"];if(v.containsKey("path_hash"))config.pathHash=v["path_hash"];
 if(v.containsKey("preset"))strlcpy(config.preset,v["preset"]|"",sizeof config.preset);if(v.containsKey("region"))strlcpy(config.region,v["region"]|"",sizeof config.region);
 return "OK settings saved";}
// Hardware
const char* firmwareRevision(){return "0123456789abcdef0123456789abcdef01234567-dirty";}
void Hardware::brightness(uint8_t){}void Hardware::keyLight(uint8_t){}void Hardware::beep(){}void Hardware::setGps(bool){}
void Hardware::flush(){}
void Hardware::text(int x,int y,const String& v,uint16_t color){font.setForegroundColor(color);font.setCursor(x,y);font.print(v);}
void Hardware::line(int y,const String& v,uint16_t color){text(
#if defined(MM_HELTEC_V4)
0
#else
12
#endif
,y,v,color);}
// Radio
static uint32_t nextId=900;
bool MeshRadio::sendMessage(const String& text,uint64_t destination){ChatMessage m;m.source=nodeId;m.destination=destination;m.outgoing=true;m.status=ChatMessage::Queued;m.timestamp=time(nullptr);m.id=++nextId;strncpy(m.name,"M9",24);strncpy(m.text,text.c_str(),160);addMessage(m,true);event="Queued: waiting for delivery";return true;}
bool MeshRadio::sendHello(){txCount++;return true;}
static uint32_t previewProbe=0;
uint32_t MeshRadio::sendProbe(const String&,uint64_t channel){txCount++;return channels::isChannel(channel)?++previewProbe:0;}
bool MeshRadio::sendPosition(){return hardware.gpsFix();}
bool MeshRadio::selfTest(){return true;}
bool MeshRadio::busy() const{return false;}
String MeshRadio::idText(uint64_t id) const{if(id==wire::Broadcast)return "ALL";char b[17];snprintf(b,sizeof b,"%012llX",(unsigned long long)id);return b;}
String MeshRadio::publicKeyText() const{return "5a1f0c9e77d24b0e8a41c3f2d9b6e0717a3c55e2b1d04f86c9e2a7b3d1f06e44";}
unsigned MeshRadio::messageLimit(uint64_t d) const{return d==wire::Broadcast?151-4:151;}
void MeshRadio::tick(){compactHistoryTick();}
void MeshRadio::pathJson(JsonObject,const ChatMessage&){}
void MeshRadio::pathRead(JsonObjectConst,ChatMessage&){}
#include "preview_hooks.inc"
// Maps: a synthetic street grid instead of SD tiles.
void Maps::begin(){}void Maps::tick(){}
void Maps::center(double lat,double lon){latitude=lat;longitude=lon;haveCenter=true;dirty=true;}
void Maps::pan(int dx,int dy){follow=false;double scale=256.0*(1<<zoom);longitude+=dx*360.0/scale;latitude-=dy*360.0/scale*cos(latitude*M_PI/180);dirty=true;}
void Maps::changeZoom(int d){zoom=constrain(int(zoom)+d,10,17);dirty=true;}
bool previewAreas=true;
String Maps::areas(){if(!previewAreas)return "[]";return "[{\"id\":\"amsterdam\",\"name\":\"Amsterdam\",\"tiles\":1022},{\"id\":\"center\",\"name\":\"Centre 4×4 km\",\"tiles\":218}]";}
bool Maps::selectArea(const String&){title="Amsterdam";return true;}
String Maps::info(){return "{}";}
void Maps::draw(int x,int y,int w,int h){
 auto& c=*hardware.canvas;visibleTiles=available&&haveCenter?4:0;waiting=false;if(!visibleTiles)return;
 c.fillRect(x,y,w,h,0xef5b);
 for(int i=0;i<14;i++){int ry=i*29+(zoom*7)%29,rx=i*37+(zoom*5)%37;if(ry<h-4)c.fillRect(x,y+ry,w,4,0xffff);if(rx<w-3)c.fillRect(x+rx,y,3,h,0xffff);}
 c.fillRect(x+40,y+60,70,40,0xb7d6);c.fillRect(x+180,y+20,60,90,0xc618);c.fillRect(x+220,y+110,90,30,0x9e7f);
 c.fillRect(x,y+h-40,w,14,0xfee0);
}
void Navigation::begin(){}void Navigation::tick(){}void Navigation::start(){calibrating=true;}bool Navigation::finish(){calibrating=false;return true;}String Navigation::info(){return "{}";}
static void save(const std::string& path){
 auto& c=*hardware.canvas;FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 %d %d 255\n",c.width(),c.height());
 for(int y=0;y<c.height();y++)for(int x=0;x<c.width();x++){uint16_t p=c.getPixel(x,y);
#if defined(MM_HELTEC_V4)
  uint8_t v=p?255:0;uint8_t rgb[3]={v,v,v};
#else
  uint8_t rgb[3]={uint8_t((p>>11&31)*255/31),uint8_t((p>>5&63)*255/63),uint8_t((p&31)*255/31)};
#endif
  fwrite(rgb,1,3,f);}
 fclose(f);
}
static std::string outDir;
static void tick(){fakeMillis+=1000;radar.tick();uiTick();}
// Wardrive along a street: packets heard through repeater 3A and a zero-hop advert, pings repeated by C7 and 3A,
// the middle one by nobody.
static void wardriveData(){
 const double track[][2]={{52.3731,4.8926},{52.3736,4.8950},{52.3741,4.8975},{52.3747,4.8999},{52.3752,4.9024}};
 const uint8_t viaA[]={0x3A},viaB[]={0x3A,0xC7},advert[]={0xB2,0x41,0x09};auto saved=hardware.gps.location;
 for(unsigned i=0;i<5;i++){hardware.gps.location.la=track[i][0];hardware.gps.location.lo=track[i][1];
  wardrive::heard(0x1000+i,5,true,1,viaA,nullptr,0,6.5f-i*3,-92-int(i)*4);wardrive::heard(0x2000+i,4,true,0,nullptr,advert,3,-2.0f,-104);
  fakeMillis+=130000;
  if(wardrive::ping()){wardrive::probeSent(previewProbe,0x5000+i);if(i!=2)wardrive::echo(0x5000+i,2,viaB,9.0f-i*3);if(i!=2&&i!=3)wardrive::echo(0x5000+i,1,viaA,3.0f);fakeMillis+=31000;wardrive::tick();}}
 hardware.gps.location=saved;
}
static void key(int k){uiKey(k);tick();}
static void shot(const char* name){tick();std::string n=name;
 save(outDir+"/"+n+".ppm");printf("%s\n",n.c_str());}
static uint64_t peerId(int i){return (uint64_t(0x1F+i*0x2B)<<56)|0xB2C3D4E5F600ULL|uint64_t(i*0x1111);} // 8-byte IDs as MeshCore keys give
static void scenario();
#include "wishlist_checks.inc"
#if defined(MM_UI_SIM)
#include "live.inc"
#endif
int main(int argc,char** argv){
 outDir=argc>1?argv[1]:".";
 config.lang=argc>2?max(0,langFromCode(argv[2])):LangEn; // a language code, English by default
 if(const char* t=getenv("THEME")){unsigned i=0;while(i<themeCount&&strcmp(t,themes[i]->code))i++;if(i==themeCount){fprintf(stderr,"No theme %s\n",t);return 1;}config.theme=i;} // THEME=daylight: a code of src/ui/themes/
 config.area=radioarea::Europe; // a board in use: the area picker has its own shot
#if   defined(MM_HELTEC_V4)
 hardware.canvas=new FastCanvas16(128,64);strcpy(config.name,"Heltec V4");
#else
 hardware.canvas=new FastCanvas16(320,240);strcpy(config.name,"M9");
#endif
 hardware.font.begin(*hardware.canvas);hardware.font.setFont(u8g2_font_6x13_t_cyrillic);hardware.font.setFontMode(1);
 hardware.keyboardOk=hardware.sdOk=hardware.fsOk=hardware.rtcOk=hardware.rtcValid=hardware.compassOk=hardware.imuOk=hardware.compassSample=hardware.imuSample=true;
 hardware.batteryMv=3980;hardware.gps.location={true,52.3731,4.8926};hardware.gps.satellites.v=9;hardware.gps.hdop.v=1.1;hardware.gps.date.valid=true;hardware.gps.sentences=1200;
 meshRadio.ready=true;meshRadio.nodeId=0x5A1F0C9E77D2A1B3ULL;meshRadio.rxCount=148;meshRadio.txCount=37;meshRadio.relayed=12;meshRadio.rejected=2;meshRadio.lastRssi=-71;meshRadio.lastSnr=9.5;meshRadio.lastRxAt=fakeMillis-20000;
 // Node names fit Peer::name (24 bytes, as the firmware allows).
 const char* names[]={"Heltec V4","Amsterdam RPT-1","Room Amsterdam","John T-Deck","Sensor-12","Linda"};uint8_t types[]={1,2,3,1,4,1};
 for(int i=0;i<6;i++){auto& p=meshRadio.peers[meshRadio.peerCount++];p.id=peerId(i);strcpy(p.name,names[i]);p.type=types[i];p.heard=i!=4;p.seen=fakeMillis-(i*47000+3000);p.rssi=-58-i*11;p.snr=11-i*3.5f;p.hops=i==0?0:i;p.direct=i<3;p.directAt=p.seen;p.pathLength=i==0?0:i==2?255:i;p.position=i==0||i==1||i==3;p.latitude=52.3731+0.0011*(i+1)*(i%2?1:-1);p.longitude=4.8926+0.0013*(i+1)*(i%3?1:-1);for(int k=0;k<8;k++)p.publicKey[k]=uint8_t(p.id>>(56-8*k));p.publicKey[8]=0x10*i+3;}
 {auto& r=remote::sessions[0];r.id=peerId(1);r.login=r.status=r.command=remote::Done;r.admin=true;r.battery=4170;r.uptime=93780;r.received=1520;r.sent=611;r.airtime=4210;r.noise=-112;r.rssi=-79;r.snr=38;
  strcpy(r.reply[0],"> Amsterdam RPT-1");strcpy(r.reply[1],"v1.17.1-meshmesh (Build: Oct  8 2026)");r.replies=2;
  auto& tr=remote::trace;tr.id=peerId(1);tr.state=remote::Done;tr.hops=1;tr.hashes[0]=uint8_t(peerId(1)>>56);tr.snr[0]=49;tr.snr[1]=34;}
 time_t now=time(nullptr);
 auto add=[&](uint64_t src,uint64_t dst,const char* name,const char* text,bool out,ChatMessage::Status st,int ago){ChatMessage m;m.source=src;m.destination=dst;strcpy(m.name,name);strcpy(m.text,text);m.outgoing=out;m.status=st;m.timestamp=now-ago;m.id=++nextId;if(ChatMessage* s=meshRadio.historyPush())*s=m;};
 // How the last added message travelled: hop count (255 unknown), route, repeats heard
 auto via=[&](uint8_t hops,ChatMessage::Route r,uint8_t heard=0){auto& m=meshRadio.history[meshRadio.historyCount-1];m.hops=hops;m.route=r;m.heard=heard;};
 uint64_t B=wire::Broadcast;
 add(peerId(5),B,"Linda","Hi all! 👋 Anyone on air near the Dam?",false,ChatMessage::Received,5400);via(2,ChatMessage::RouteFlood);
 {auto& m=meshRadio.history[meshRadio.historyCount-1];m.pathLen=2;m.path[0]=uint8_t(peerId(1)>>56);m.path[1]=0x77;m.echoes=1;m.echo[0]={{uint8_t(peerId(1)>>56)},1,22};} // via Amsterdam RPT-1 and a repeater not in the contacts
 add(meshRadio.nodeId,B,"M9","On air, M9 near the Dam",true,ChatMessage::Sent,5300);via(255,ChatMessage::RouteFlood,3);
 add(peerId(0),meshRadio.nodeId,"Heltec V4","Radio test V4 → M9: 1790746076",false,ChatMessage::Received,3600);via(0,ChatMessage::RouteFlood);
 add(meshRadio.nodeId,peerId(0),"M9","Copy, loud and clear. SNR about 9 dB",true,ChatMessage::Delivered,3500);via(0,ChatMessage::RouteDirect);
 add(meshRadio.nodeId,peerId(0),"M9","Long message check: wrapped lines must use the full width of the screen",true,ChatMessage::Failed,1200);
 add(peerId(0),meshRadio.nodeId,"Heltec V4","OK 👍🏽",false,ChatMessage::Received,300);via(0,ChatMessage::RouteDirect);
 add(peerId(3),meshRadio.nodeId,"John T-Deck","Be there in 10 minutes 🚗💨",false,ChatMessage::Received,120);via(3,ChatMessage::RouteFlood);
 add(meshRadio.nodeId,peerId(3),"M9","Waiting at the entrance 😊☕️",true,ChatMessage::Sent,60);via(255,ChatMessage::RouteFlood);
 // Channels: Public, a hashtag and a private one with messages; two more heard on air.
 meshRadio.channelCount=1;strcpy(meshRadio.channelList[0].name,"Public");memcpy(meshRadio.channelList[0].secret,channels::publicSecret,16);meshRadio.channelList[0].id=wire::Broadcast;
 {uint64_t tag,priv;meshRadio.joinHashtag("amsterdam",&tag);uint8_t k[16];for(int i=0;i<16;i++)k[i]=uint8_t(200-i*9);meshRadio.addChannel("Friends",k,&priv);
  add(peerId(3),tag,"John T-Deck","Who is going to the Vondelpark on Saturday?",false,ChatMessage::Received,2400);via(2,ChatMessage::RouteFlood);
  add(peerId(5),priv,"Linda","Meeting at 19:00 🔥🎉 🇳🇱🦖",false,ChatMessage::Received,900);via(1,ChatMessage::RouteFlood);
  auto air=[](unsigned i,uint8_t hash,const char* name,unsigned packets,int rssi,uint32_t seconds){auto& c=onair::list[i];c=onair::Channel();c.hash=hash;strcpy(c.name,name);c.packets=packets;c.rssi=rssi;c.live=seconds!=0;c.at=fakeMillis-seconds*1000;onair::count=i+1;};
  air(0,0xD9,"#test",41,-84,600);air(1,0x5A,"#nl",3,-97,120);air(2,0x1F,"",6,-108,0);air(3,0x07,"",1,-113,600);
  channels::Channel invite{};strcpy(invite.name,"Hiking");for(int i=0;i<16;i++)invite.secret[i]=uint8_t(i*13+5);
  add(peerId(5),meshRadio.nodeId,"Linda",("Join us on Saturday! "+channels::link(invite)+"&region_scope=nl-nh see you there").c_str(),false,ChatMessage::Received,200);}
 maps.available=true;maps.tileCount=1240;maps.title="Amsterdam";maps.zoom=15;maps.center(52.3731,4.8926);
 navigation.headingValid=true;navigation.heading=37;navigation.calibrated=true;
 // "--dice LANG": the dice of src/games/dice/Dice.cpp as a server for the web page checks: a command a line on stdin, its answer
 // a line on stdout. "loopback" delivers the sheet parts sent so far and hands them back as if the contact sent them;
 // "recv PEER TEXT" hands TEXT to the dice as a direct message from contact PEER (hex) and answers "OK recv" with
 // whether it was a sheet part.
 if(std::string(outDir)=="--dice"){dicer.begin();std::string line;size_t done=0;
  while(std::getline(std::cin,line)){fakeMillis+=2500;
   if(line.rfind("recv ",0)==0){size_t sp=line.find(' ',5);if(sp==std::string::npos){printf("ERR recv PEER TEXT\n");fflush(stdout);continue;}
    uint64_t from=strtoull(line.substr(5,sp-5).c_str(),nullptr,16);const Peer* p=meshRadio.findContact(from);
    bool part=dicer.receive(from,p?p->name:"",line.c_str()+sp+1);dicer.tick();printf("OK recv %d\n",part);fflush(stdout);continue;}
   if(line=="loopback"){while(done<previewSent.size()){PreviewSent p=previewSent[done++];if(p.text.rfind("\xf0\x9f\x8e\xb2",0)!=0)continue;dicer.delivery(p.id,ChatMessage::Delivered);
     const Peer* from=meshRadio.findContact(p.peer);dicer.receive(p.peer,from?from->name:"",p.text.c_str());}dicer.tick();printf("OK loopback\n");fflush(stdout);continue;}
   String r=dicer.command(String(line.c_str()));dicer.tick();printf("%s\n",r.c_str());fflush(stdout);}
  return 0;}
 // "--duel": checkers and sea battle (src/games/duel/Duel.cpp) as a server for the protocol and web page checks: a line on stdin,
 // a line on stdout. "recv PEER TEXT" - a direct message from a contact; "ack ID" / "fail ID" - the delivery of a sent
 // message; "sent" - the messages sent since the last "sent" as JSON; "wait SECONDS" - time passes; anything else is a
 // "duel ..." command. tests/duel_check.py runs two of them against each other.
 if(std::string(outDir)=="--duel"){duels.begin();std::string line;size_t done=0;
  while(std::getline(std::cin,line)){fakeMillis+=500;String r;
   if(line.rfind("recv ",0)==0){size_t sp=line.find(' ',5);uint64_t from=strtoull(line.substr(5,sp-5).c_str(),nullptr,16);const Peer* p=meshRadio.findContact(from);
    r=duels.receive(from,p?p->name:"?",line.substr(sp+1).c_str())?"OK game":"OK chat";}
   else if(line.rfind("ack ",0)==0||line.rfind("fail ",0)==0){bool ack=line[0]=='a';uint32_t id=strtoul(line.c_str()+(ack?4:5),nullptr,10);r=duels.delivery(id,ack?ChatMessage::Delivered:ChatMessage::Failed)?"OK":"OK unknown";}
   else if(line=="sent"){DynamicJsonDocument d(8192);JsonArray a=d.to<JsonArray>();for(;done<previewSent.size();done++){JsonObject o=a.createNestedObject();o["id"]=previewSent[done].id;o["peer"]=meshRadio.idText(previewSent[done].peer);o["text"]=previewSent[done].text.c_str();}serializeJson(d,r);}
   else if(line.rfind("wait ",0)==0){fakeMillis+=strtoul(line.c_str()+5,nullptr,10)*1000;r="OK";}
   else r=duels.command(String(line.c_str()));
   duels.tick();printf("%s\n",r.c_str());fflush(stdout);}
  return 0;}
#if defined(MM_UI_SIM)
 // "--live LANG": the interactive simulator (tools/ui_preview/live.inc), without the scripted checks.
 if(std::string(outDir)=="--live"){quickSend::begin();people::begin();wardrive::begin();battlog::demo();uiBegin();return live();}
#endif
 quickSend::begin();people::begin();wardrive::begin();battlog::demo();packetlog::demo();wishlistChecks();uiBegin();scenario();return 0;
}
#include "scenario.inc"

namespace people {void wifiTick(){}void releaseWifi(){}bool wifiRunning(){return false;}const char* wifiState(){return "off";}}
