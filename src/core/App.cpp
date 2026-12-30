#include "mesh/HistoryJson.h"
#include "core/JsonText.h"
#include "core/Commands.h"
#include "core/Version.h"
#include <Utils.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "core/App.h"
#include "mesh/Companion.h"
#include "mesh/Remote.h"
#include "mesh/MeshRadio.h"
#include "mesh/OnAir.h"
#include "hw/Hardware.h"
#include "apps/Maps.h"
#include "ui/Navigation.h"
#include "apps/Radar.h"
#include "net/Internet.h"
#include "games/chess/ChessNet.h"
#include "games/duel/Duel.h"
#include "games/chess/ChessTour.h"
#include "mesh/MeshServer.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#include "core/Power.h"
#include "mesh/Regions.h"
#include "mesh/RadioPresets.h"
#include "core/TimeZone.h"
#include "ui/Notifications.h"
#include "ui/Theme.h"
#include "mesh/ChannelPolicy.h"
#include "mesh/QuickSend.h"
#include "mesh/Position.h"
#include "apps/People.h"
#include "apps/Wardrive.h"
#include "apps/BatteryLog.h"
#include "apps/Spectrum.h"
#include "mesh/Blocklist.h"
#include "mesh/Aliases.h"
#include "mesh/ChatSound.h"
#include "mesh/Airtime.h"
#include "mesh/PacketLog.h"
#include <LittleFS.h>
#include <nvs.h>
#include "core/Storage.h"
#include "core/Power.h"
#if !defined(MM_COMPACT)
#include "net/Updater.h"
#endif
#include <time.h>
const char* firmwareRevision() { return MESHMM_REVISION; } // defined for App.cpp only (pio_version.py)
unsigned firmwareBuild() { return MESHMM_BUILD; }
String statusJson() {
  JsonDocument d;
  d["version"] = MESHMM_VERSION;
  d["build"] = MESHMM_BUILD;
  d["revision"] = MESHMM_REVISION;
  d["board"] = MM_BOARD_ID;
  d["board_name"] = hardware.boardName;
  d["max_power"] = MM_MAX_POWER;
#if defined(MM_COMPACT)
  d["family"] = "compact";
  d["button"] = MM_BUTTON;
#else
  d["family"] = "full";
  d["mic_key"] = hardware.micKey;
#endif
  {
    static const int absent[] = {MM_ABSENT - 1};
    JsonArray a = d["absent"].to<JsonArray>();
    for(int i : absent)
      if(i >= 0) a.add(i);
  }
  d["firmware"] = MESHMM_FIRMWARE;
  d["role"] = roleName(config.role);
  d["node"] = meshRadio.idText(meshRadio.nodeId);
  d["name"] = config.name;
  d["network"] = meshRadio.networkId;
  char buildHash[65];
  mesh::Utils::toHex(buildHash, esp_app_get_description()->app_elf_sha256, 32);
  d["build_sha256"] = buildHash;
  d["protocol"] = "MeshCore";
  d["public_key"] = meshRadio.publicKeyText();
  d["channel"] = "Public";
  d["channels"] = meshRadio.channelCount;
  unsigned paused = 0; // a bit per channel in list order: the page reads the list again when it changes
  for(unsigned i = 0; i < meshRadio.channelCount; i++) paused |= unsigned(meshRadio.channelList[i].policy.paused) << i;
  d["channels_paused"] = paused;
  d["public_message_limit"] = meshRadio.messageLimit();
  d["unix_time"] = int64_t(time(nullptr));
  d["clock_source"] = hardware.clockSource;
  d["clock_age_seconds"] = hardware.clockAge() / 1000;
  d["clock_conflict"] = hardware.clockConflict;
  d["uptime"] = millis() / 1000;
  d["boot"] = config.bootCounter;
  d["area"] = radioarea::list[radioarea::known(config.area) ? config.area : 0].code; // "": not chosen, listening only
  d["tx_allowed"] = config.canTransmit();
  d["time_zone"] = zones::list[config.zone].code; // "": the fixed UTC offset
  d["local_offset"] = config.offsetAt(time(nullptr)); // minutes east of UTC now, summer time included
  d["reset_reason"] = int(esp_reset_reason());
  d["heap"] = ESP.getFreeHeap();
  d["psram"] = ESP.getFreePsram();
  d["cpu_mhz"] = powerMhz();
  if(const char* held = powerHeldBy()) d["cpu_held_by"] = held; // what keeps 240 MHz with the screen off; absent: 80 MHz
  d["sleeps"] = powerSleeps();
  d["sleep_ms"] = powerSleptMs();
  d["slow_ms"] = powerSlowMs();
  d["heap_max_block"] = ESP.getMaxAllocHeap(); // the largest internal-RAM allocation: what a board without PSRAM can still answer
  d["history_count"] = meshRadio.historyCount;
  { // the length of a plain "messages" reply: the newest and the newest of every older conversation
    const uint16_t* picked;
    d["messages_listed"] = meshRadio.historySelect(picked, 0);
  }
  d["idle_waits"] = powerIdleWaits();
  d["idle_wait_ms"] = powerIdleMs();
  d["idle_radio_events"] = powerRadioEvents();
  {
    int way = powerOnWay();
    d["power_on"] = way >= 0 ? "button" : "reset";
    if(way >= 0) d["power_button"] = MM_BUTTON;
  } // "poweroff": what turns the board on again
  d["radio"] = meshRadio.ready;
  d["radio_error"] = meshRadio.radioError;
  d["tx"] = meshRadio.txCount;
  d["radio_recal"] = meshRadio.recalibrations;
  d["rx"] = meshRadio.rxCount;
  d["rejected"] = meshRadio.rejected;
  d["relayed"] = meshRadio.relayed;
  d["telemetry_served"] = meshRadio.telemetryServed;
  d["airtime_tx_percent"] = airtime::txPercent(); // the last hour (mesh/Airtime.h)
  d["airtime_rx_percent"] = airtime::rxPercent();
  if(float lim = airtime::limitPercent()) d["airtime_limit_percent"] = lim;
  d["contacts_replaced"] = meshRadio.replaced;
  d["contacts_saved"] = meshRadio.contactsSaved;
  d["diagnostic_rx"] = meshRadio.diagnosticRx;
  d["rssi"] = meshRadio.lastRssi;
  d["snr"] = meshRadio.lastSnr;
  d["keyboard"] = hardware.keyboardOk;
  d["key_count"] = hardware.keyCount;
  d["last_key"] = hardware.lastKey;
  d["battery_mv"] = hardware.batteryMv;
  if(hardware.batteryRawMv != hardware.batteryMv) d["battery_measured_mv"] = hardware.batteryRawMv; // charger's lift
  if(hardware.usbPower >= 0) d["usb_power"] = hardware.usbPower > 0;
  d["sd"] = hardware.sdOk;
  d["storage"] = hardware.fsOk;
  d["rtc"] = hardware.rtcOk;
  d["rtc_valid"] = hardware.rtcValid;
  d["compass"] = hardware.compassOk;
  d["compass_sample"] = hardware.compassSample;
  d["imu"] = hardware.imuOk;
  d["imu_sample"] = hardware.imuSample;
  d["gps_on"] = config.gps;
  d["gps_bytes"] = hardware.gpsBytes;
  d["gps_sentences"] = hardware.gps.passedChecksum();
  d["gps_fix"] = hardware.gpsFix();
  d["gps_held"] = hardware.gpsHeld();
  d["gps_resting"] = hardware.gpsResting();
  d["gps_wakes"] = hardware.gpsWakes;
#if !defined(MM_COMPACT)
  d["gps_still_rests"] = hardware.gpsStillRests;
  d["moved_s"] = hardware.movedAt ? long((millis() - hardware.movedAt) / 1000) : -1L;
#endif
  d["satellites"] = hardware.gps.satellites.value();
  if(d["gps_fix"].as<bool>()) {
    d["latitude"] = hardware.gps.location.lat();
    d["longitude"] = hardware.gps.location.lng();
  }
  JsonArray a = d["mag"].to<JsonArray>();
  for(float n : hardware.mag) a.add(n);
  a = d["accel"].to<JsonArray>();
  for(float n : hardware.accel) a.add(n);
  d["clock_trusted"] = hardware.clockTrusted;
  d["busy"] = meshRadio.busy();
  if(meshRadio.lastRxAt) d["rx_age"] = (millis() - meshRadio.lastRxAt) / 1000;
  {
    nvs_stats_t nvs;
    if(nvs_get_stats(nullptr, &nvs) == ESP_OK) {
      d["nvs_used"] = nvs.used_entries;
      d["nvs_free"] = nvs.free_entries;
    }
  } // 32-byte entries; the contacts no longer live there
  d["quick_send"] = true;
  d["people_counter"] = true;
  d["wardrive"] = bool(MM_WARDRIVE);
  d["notification_dropped"] = notifications::dropped();
#if defined(MM_COMPACT)
  d["notification_led"] = pins::led >= 0;
#else
  d["notification_led"] = false;
#endif
  d["event"] = meshRadio.event;
  d["wifi"] = portalActive();
  d["internet"] = internet.online();
  d["ble"] = bleActive();
  d["ble_restart"] = bleRestartSaves();
  d["companion"] = companion::connected();
  return jsonText(d);
}
// The newest messages and the newest of every older conversation, or only one conversation's (chat): as HistoryReply.
String messagesJson(uint64_t chat) {
  // Do not reserve a 32 KB JSON pool in addition to the serialized history.
  // Measure first so allocation failure is an explicit error, never a misleading empty array.
  const uint16_t* picked;
  unsigned n = meshRadio.historySelect(picked, chat, chat ? 0 : 128);
  JsonDocument d;
  auto record = [&](unsigned i) { historyJsonRecord(d, meshRadio.history[picked[i]]); };
  size_t bytes = 2;
  for(unsigned i = 0; i < n; i++) {
    record(i);
    if(d.overflowed()) return "ERR history JSON capacity";
    bytes += measureJson(d) + (i ? 1 : 0);
  }
  String s;
  if(!s.reserve(bytes)) return "ERR history response memory";
  // ArduinoJson 7 replaces a String's content: append each record through a Print.
  struct Append : Print {
    String& to;
    explicit Append(String& s) : to(s) {}
    size_t write(uint8_t c) override { return to.concat(char(c)) ? 1 : 0; }
    size_t write(const uint8_t* b, size_t n) override { return to.concat(b, n) ? n : 0; }
  } append(s);
  s += '[';
  for(unsigned i = 0; i < n; i++) {
    record(i);
    if(i) s += ',';
    serializeJson(d, append);
  }
  s += ']';
  if(s.length() != bytes) return "ERR history response truncated";
  return s;
}
// The contacts, one at a time (as the history): a single document for up to 192 of them would need ~65 KB, and a
// fixed 16 KB one cut the list after about 47.
String nodesJson() {
  String s = "[";
  s.reserve(meshRadio.peerCount * 330 + 2);
  JsonDocument j;
  for(unsigned i = 0; i < meshRadio.peerCount; i++) {
    auto& p = meshRadio.peers[i];
    j.clear();
    char key[65];
    mesh::Utils::toHex(key, p.publicKey, 32);
    j["public_key"] = key;
    j["type"] = p.type;
    j["heard"] = p.heard;
    j["path_length"] = p.pathLength;
    j["telemetry"] = p.telemetry; // MeshRadio::Telemetry* bits this contact may request
    j["favourite"] = p.favourite;
    j["id"] = meshRadio.idText(p.id);
    j["name"] = p.name;
    j["rssi"] = p.rssi;
    j["snr"] = p.snr;
    if(p.heard) j["age_seconds"] = (millis() - p.seen) / 1000;
    else j["age_seconds"] = nullptr;
    j["near"] = p.near(millis());
    j["hops"] = p.hops;
    j["position"] = p.position;
    if(p.position) {
      j["latitude"] = p.latitude;
      j["longitude"] = p.longitude;
    }
    String one;
    serializeJson(j, one);
    if(j.overflowed() || !s.concat(i ? "," : "") || !s.concat(one)) return "ERR nodes: out of memory";
  }
  s += ']';
  return s;
}
String channelsJson(bool secrets) {
  JsonDocument d;
  d["max"] = channels::Max;
  JsonArray a = d["channels"].to<JsonArray>();
  for(unsigned i = 0; i < meshRadio.channelCount; i++) {
    const auto& c = meshRadio.channelList[i];
    JsonObject j = a.add<JsonObject>();
    bool open = !i || channels::isHashtag(c);
    j["id"] = meshRadio.idText(c.id);
    j["name"] = c.name;
    j["kind"] = !i ? "public" : open ? "hashtag"
                                     : "private";
    char hash[3];
    snprintf(hash, 3, "%02X", channels::hashOf(c.secret));
    j["hash"] = hash;
    if(secrets || open) j["link"] = channels::link(c);
    j["region"] = c.region;
    JsonObject policy = j["policy"].to<JsonObject>();
    policy["led"] = c.policy.led;
    policy["wake"] = c.policy.wake;
    policy["popup"] = c.policy.popup;
    policy["priority"] = c.policy.priority;
    policy["device_limit"] = c.policy.deviceLimit;
    policy["sound"] = c.policy.sound;
    policy["paused"] = c.policy.paused;
  }
  a = d["heard"].to<JsonArray>();
  for(unsigned i = 0; i < onair::count; i++) {
    const auto& h = onair::list[i];
    JsonObject j = a.add<JsonObject>();
    char hash[3];
    snprintf(hash, 3, "%02X", h.hash);
    j["hash"] = hash;
    j["packets"] = h.packets;
    uint32_t age = onair::age(h);
    if(age != UINT32_MAX) j["age"] = age; // left out: before the restart, the clock not set
    j["rssi"] = h.rssi;
    j["snr"] = h.snr4 / 4.0f;
    if(h.name[0]) j["name"] = h.name;
  }
  d["samples"] = onair::count;
  d["region"] = config.region;
  {
    JsonDocument r;
    if(!deserializeJson(r, regions::json())) d["regions"] = r.as<JsonObjectConst>();
  } // the last region search
  return jsonText(d);
}
// Replies: "OK channel added|exists ID", "OK ..." or "ERR <reason>: ..." (the page translates the reason).
String channelCommand(JsonObjectConst v) {
  String action = v["action"] | "";
  auto id = [](const char* text, uint64_t& out) {String s=text?text:"";if(s=="ALL"){out=wire::Broadcast;return true;}char* e=nullptr;out=strtoull(s.c_str(),&e,16);return s.length()&&s.length()<=16&&e&&!*e&&out; };
  if(action == "add") {
    if(config.role != RoleNormal || !meshRadio.ready) return "ERR mode: channels need the normal mode and a working radio";
    MeshRadio::ChannelResult r;
    uint64_t added = 0;
    if(!v["hashtag"].isUnbound()) r = meshRadio.joinHashtag(v["hashtag"] | "", &added);
    else if(!v["link"].isUnbound()) r = meshRadio.joinLink(v["link"] | "", &added);
    else if(!v["create"].isUnbound()) r = meshRadio.createChannel(v["create"] | "", &added);
    else if(!v["key"].isUnbound()) {
      uint8_t key[16];
      if(!channels::parseKey(v["key"] | "", key)) return "ERR key: 32 hexadecimal digits or base64 of 16 bytes";
      r = meshRadio.addChannel(v["name"] | "", key, &added);
      memset(key, 0, 16);
    } else return "ERR channel add: hashtag, link, create or name+key";
    switch(r) {
    case MeshRadio::ChannelAdded: return "OK channel added " + meshRadio.idText(added);
    case MeshRadio::ChannelExists: return "OK channel exists " + meshRadio.idText(added);
    case MeshRadio::ChannelFull: return "ERR full: " + String(channels::Max) + " channels at most, Public included";
    case MeshRadio::ChannelBadName: return "ERR name: 1-31 bytes of UTF-8";
    case MeshRadio::ChannelBadKey: return "ERR key: 32 hexadecimal digits or base64 of 16 bytes";
    case MeshRadio::ChannelBadLink: return "ERR link: meshcore://channel/add?name=...&secret=<32 hex>";
    case MeshRadio::ChannelUnavailable: return "ERR mode: channels need the normal mode and a working radio";
    default: return "ERR storage: channel not saved";
    }
  }
  if(action == "policy") {
    uint64_t c;
    if(!id(v["channel"], c)) return "ERR channel ID";
    return channelPolicy::set(c, v);
  }
  if(action == "remove") {
    uint64_t c;
    if(!id(v["channel"], c)) return "ERR channel ID";
    if(c == wire::Broadcast) return "ERR public: Public stays";
    if(!meshRadio.channel(c)) return "ERR unknown channel";
    if(meshRadio.sending(c)) return "ERR busy: a message to this channel is being sent";
    return meshRadio.removeChannel(c) ? "OK channel removed" : "ERR storage: channel list not saved";
  }
  if(action == "invite") {
    uint64_t c, to;
    if(!id(v["channel"], c) || !meshRadio.channel(c)) return "ERR unknown channel";
    if(!id(v["to"], to) || channels::isChannel(to)) return "ERR node ID";
    if(channels::link(*meshRadio.channel(c), true).length() > meshRadio.messageLimit(to)) return "ERR long: the channel name is too long for an invitation";
    return meshRadio.sendInvite(to, c) ? "OK invitation queued" : "ERR send: contact unknown, queue full or radio offline";
  }
  if(action == "probe") {
    String tag = channels::hashtag(v["hashtag"] | "");
    if(!tag.length()) return "ERR name: 1-31 bytes of UTF-8";
    int n = onair::probe(tag);
    uint8_t key[16];
    channels::hashtagSecret(tag, key);
    JsonDocument d;
    d["name"] = tag;
    char hash[3];
    snprintf(hash, 3, "%02X", channels::hashOf(key));
    d["hash"] = hash;
    d["opened"] = n;
    d["samples"] = onair::count;
    d["joined"] = meshRadio.channel(channels::idOf(key)) != nullptr;
    return jsonText(d);
  }
  if(action == "region") {
    uint64_t c;
    if(!id(v["channel"], c) || !meshRadio.channel(c)) return "ERR unknown channel";
    return meshRadio.setChannelRegion(c, v["region"] | "") ? "OK channel region saved" : "ERR region: letters, digits and '-', up to 30 bytes; \"\" default, \"*\" none";
  }
  if(action == "regions") {
    if(config.role != RoleNormal) return "ERR mode: the region search needs the normal mode";
    return regions::find() ? "OK region search started" : "ERR radio: the region search needs a working radio";
  }
  return "ERR channel action add|remove|invite|probe|policy|region|regions";
}
namespace {
// How applySettings treats a change of the shared radio parameters: an ordinary change remembers the profile
// before it (config.previous); a test (radio try) keeps the saved one in config.trial; a revert ends the test.
enum RadioWrite : uint8_t { WriteNormal,
                            WriteTry,
                            WriteRevert } radioWrite = WriteNormal;
void profileJson(JsonObject o, const RadioProfile& r) {
  o["frequency"] = r.frequency;
  o["bandwidth"] = r.bandwidth;
  o["sf"] = r.sf;
  o["cr"] = r.cr;
}
}
String configJson() {
  JsonDocument d;
  d["name"] = config.name;
  d["frequency"] = config.frequency;
  d["bandwidth"] = config.bandwidth;
  d["sf"] = config.sf;
  d["cr"] = config.cr;
  d["power"] = config.power;
  d["hops"] = config.hops;
  d["path_hash"] = config.pathHash;
  d["relay"] = config.relay;
  d["gps"] = config.gps;
  d["sound"] = config.sound;
  d["battery_volts"] = config.batteryVolts;
  d["lang"] = langCodes[config.lang < LangCount ? config.lang : 0];
  d["brightness"] = config.brightness;
#if !defined(MM_COMPACT)
  d["key_light"] = config.keyLight; // the page shows it only where the board has a keyboard light
  d["theme"] = themeAt(config.theme).code;
#endif
  d["auto_lock"] = config.autoLock;
  d["dim_after"] = config.dimAfter;
  d["lock_details"] = config.lockDetails;
  d["pos_advert"] = config.posAdvert;
  d["merge_messages"] = config.mergeMessages;
  d["units"] = config.imperial ? "imperial" : "metric";
  d["time_format"] = config.hour12 ? "12h" : "24h";
  d["pos_precision"] = position::Codes[config.posPrecision < 4 ? config.posPrecision : 0];
  d["notify_led"] = config.notifyLed;
  d["notify_wake"] = config.notifyWake;
  d["notify_popup"] = config.notifyPopup;
  d["notify_failed"] = config.notifyFailed;
  d["notify_words"] = config.notifyWords;
  d["utc_offset"] = config.utcOffset;
  d["time_zone"] = zones::list[config.zone].code;
  d["quiet"] = config.quiet;
  d["quiet_from"] = config.quietFrom;
  d["quiet_until"] = config.quietUntil;
  d["apps"] = appsText(config.apps);
  d["region"] = config.region;
  d["preset"] = config.preset;
  d["area"] = radioarea::list[radioarea::known(config.area) ? config.area : 0].code;
#if defined(MM_COMPACT)
  d["double_back"] = config.doubleBack; // the page shows the switch only where the board has it
#endif
  if(config.previous.set()) profileJson(d["radio_prev"].to<JsonObject>(), config.previous);
  if(config.trial.set()) profileJson(d["radio_trial"].to<JsonObject>(), config.trial);
  return jsonText(d);
}
String applySettings(JsonObjectConst v) {

  Config next = config;
  for(JsonPairConst kv : v) {
    String name = kv.key().c_str();
    JsonVariantConst value = kv.value();
    if(name == "radio_prev" || name == "radio_trial") continue; // read-only (configJson): radio previous / radio try
    else if(name == "name") {
      const char* v = value.as<const char*>();
      size_t n = v ? strlen(v) : 0;
      if(!value.is<const char*>() || n > 24 || n < 1 || !wire::validName(v, n)) return "ERR name: 1..24 UTF-8 bytes";
      strlcpy(next.name, value.as<const char*>(), sizeof(next.name));
    } else if(name == "frequency" || name == "bandwidth") {
      if(!value.is<float>() && !value.is<int>()) return "ERR numeric value required";
      if(name == "frequency") next.frequency = value.as<float>();
      else next.bandwidth = value.as<float>();
    } else if(name == "sf" || name == "cr" || name == "power" || name == "hops" || name == "path_hash" || name == "brightness" || name == "key_light") {
      if(!value.is<int>()) return "ERR integer value required";
      int n = value.as<int>();
      if(name == "sf") {
        if(n < 7 || n > 12) return "ERR SF 7..12";
        next.sf = n;
      }
      if(name == "cr") {
        if(n < 5 || n > 8) return "ERR CR 5..8";
        next.cr = n;
      }
      if(name == "power") {
        if(n < 0 || n > MM_MAX_POWER) return "ERR power 0.." + String(MM_MAX_POWER) + " dBm";
        next.power = n;
      }
      if(name == "hops") {
        if(n < 0 || n > 7) return "ERR hops 0..7";
        next.hops = n;
      }
      if(name == "path_hash") {
        if(n < 1 || n > 3) return "ERR path_hash 1..3 bytes";
        next.pathHash = n;
      }
      if(name == "brightness") {
        if(n < 10 || n > 255) return "ERR brightness 10..255";
        next.brightness = n;
      }
      if(name == "key_light") {
        if(n < 0 || n > 100) return "ERR key_light 0..100";
        next.keyLight = n;
      }
    } else if(name == "notify_led" || name == "notify_wake" || name == "notify_popup") {
      if(!value.is<int>() || value.as<int>() < 0 || value.as<int>() > 2) return "ERR notification mode 0 off, 1 all, 2 mentions";
      if(name == "notify_led") next.notifyLed = value.as<int>();
      if(name == "notify_wake") next.notifyWake = value.as<int>();
      if(name == "notify_popup") next.notifyPopup = value.as<int>();
    } else if(name == "notify_words") {
      if(!value.is<const char*>() || value.as<String>().length() > 96) return "ERR notify_words: up to 96 UTF-8 bytes";
      strlcpy(next.notifyWords, value.as<const char*>(), sizeof next.notifyWords);
    } else if(name == "utc_offset") {
      if(!value.is<int>()) return "ERR integer UTC offset required";
      int n = value.as<int>();
      if(n < -720 || n > 840 || n % 15) return "ERR UTC offset minutes: -720..840, step 15";
      next.utcOffset = n;
    } else if(name == "units") { // ui/Units.h: how distances read; values stay metres
      String u = value.is<const char*>() ? value.as<String>() : String();
      if(u != "metric" && u != "imperial") return "ERR units: metric or imperial";
      next.imperial = u == "imperial";
#if !defined(MM_COMPACT)
    } else if(name == "theme") { // ui/Theme.h: the colours of the M9's screen
      String code = value.is<const char*>() ? value.as<String>() : String(), codes;
      unsigned i = 0;
      while(i < themeCount && code != themes[i]->code) codes += String(i ? ", " : "") + themes[i]->code, i++;
      if(i == themeCount) return "ERR theme: " + codes;
      next.theme = i;
#endif
    } else if(name == "time_format") { // ui/TimeText.h: how hours read on the screens and the page
      String f = value.is<const char*>() ? value.as<String>() : String();
      if(f != "24h" && f != "12h") return "ERR time_format: 24h or 12h";
      next.hour12 = f == "12h";
    } else if(name == "time_zone") { // core/TimeZone.h: an IANA name of the list ("timezone list"), "" - the fixed offset
      int z = value.is<const char*>() ? zones::fromCode(value.as<const char*>()) : -1;
      if(z < 0) return "ERR time_zone: a code of \"timezone list\", \"\" for the fixed UTC offset";
      next.zone = z;
    } else if(name == "quiet_from" || name == "quiet_until") {
      if(!value.is<int>()) return "ERR integer minutes required";
      int n = value.as<int>();
      if(n < 0 || n >= 1440 || n % 30) return "ERR quiet hours: minutes after midnight 0..1410, step 30";
      if(name == "quiet_from") next.quietFrom = n;
      else next.quietUntil = n;
    } else if(name == "auto_lock" || name == "dim_after") {
      if(!value.is<int>()) return "ERR integer value required";
      int n = value.as<int>();
      if(n != 0 && (n < (name == "auto_lock" ? 30 : 10) || n > 600)) return "ERR timeout 0 or 30..600 (dim: 10..600)";
      if(name == "auto_lock") next.autoLock = n;
      else next.dimAfter = n;
    } else if(name == "apps") {
      AppMenu menu;
      if(!value.is<const char*>() || !appsParse(value.as<const char*>(), menu, true)) {
        String all;
        for(uint8_t i = 0; i < uiAppCount; i++) all += String(i ? " " : "") + uiApps[i];
        return "ERR apps: IDs separated by spaces, -ID hides, {NAME ID ...} is a folder (up to 6): " + all;
      }
      String text = appsText(value.as<const char*>());
      if(text.length() >= sizeof next.apps) return "ERR apps: too long";
      strlcpy(next.apps, text.c_str(), sizeof next.apps);
    } else if(name == "region") { // "" or "*": none; the same name keeps its key (an app may have set a private one)
      if(!value.is<const char*>()) return "ERR region: text";
      String raw = value.as<String>();
      raw.trim();
      if(!raw.length() || raw == regions::Unscoped) {
        next.region[0] = 0;
        memset(next.regionKey, 0, 16);
      } else if(raw != config.region) {
        String r = regions::normalize(raw);
        if(!r.length()) return "ERR region: letters, digits and '-', up to 30 bytes";
        strlcpy(next.region, r.c_str(), sizeof next.region);
        regions::keyOf(r, next.regionKey);
      }
    } else if(name == "area") { // mesh/RadioArea.h; the radio change it brings is worked out after the loop
      int a = value.is<const char*>() ? radioarea::fromCode(value.as<const char*>()) : -1;
      if(a < 0) return "ERR area: a code of \"area list\"";
      next.area = a;
    } else if(name == "preset") { // the regional preset chosen last, by name (RadioPresets.h); "" - Custom (own values)
      if(!value.is<const char*>() || value.as<String>().length() >= sizeof next.preset) return "ERR preset: up to 31 bytes";
      strlcpy(next.preset, value.as<const char*>(), sizeof next.preset);
    } else if(name == "lang") {
      int l = value.is<const char*>() ? langFromCode(value.as<String>()) : -1;
      if(l < 0 || !langAvailable(l)) {
        String all;
        for(int i = 0; i < LangCount; i++)
          if(langAvailable(i)) all += String(all.length() ? "|" : "") + langCodes[i];
        return "ERR lang: " + all;
      }
      next.lang = l;
    } else if(name == "pos_precision") { // the grid of every position we send (mesh/Position.h)
      int k = -1;
      for(int i = 0; i < 4; i++)
        if(value.is<const char*>() && value.as<String>() == position::Codes[i]) k = i;
      if(k < 0) return "ERR pos_precision: exact|100m|1km|5km";
      next.posPrecision = k;
    } else if(name == "relay" || name == "gps" || name == "sound" || name == "quiet" || name == "battery_volts" || name == "lock_details" || name == "notify_failed" || name == "double_back" || name == "pos_advert" || name == "merge_messages") {
      if(!value.is<bool>()) return "ERR boolean required";
      bool n = value.as<bool>();
      if(name == "double_back") next.doubleBack = n;
      if(name == "notify_failed") next.notifyFailed = n;
      if(name == "relay") next.relay = n;
      if(name == "gps") next.gps = n;
      if(name == "sound") next.sound = n;
      if(name == "quiet") next.quiet = n;
      if(name == "battery_volts") next.batteryVolts = n;
      if(name == "lock_details") next.lockDetails = n;
      if(name == "pos_advert") next.posAdvert = n;
      if(name == "merge_messages") next.mergeMessages = n;
    } else return "ERR unknown setting: " + name;
  }
  // A new radio area may bring its preset (radiopresets::areaChanged), unless the same request sets the channel.
  if(v["frequency"].isUnbound()) {
    String region = next.region;
    radiopresets::areaChanged(next, config.area);
    if(region != next.region && next.region[0]) regions::keyOf(next.region, next.regionKey); // a preset's scope
  }
  // The first area chosen also sets the time zone when the country has one (zones::ofArea) and none was chosen.
  if(config.area == radioarea::Unset && next.area != radioarea::Unset && next.zone == zones::Fixed && v["time_zone"].isUnbound())
    next.zone = zones::ofArea(next.area);
  // ... and the United States, the first area chosen, brings feet and miles and the 12-hour clock.
  if(config.area == radioarea::Unset && next.area == radioarea::UnitedStates) {
    if(v["units"].isUnbound()) next.imperial = true;
    if(v["time_format"].isUnbound()) next.hour12 = true;
  }
  if(!next.valid()) return "ERR invalid settings; frequency 150..960 MHz";
  if(!next.allowed()) return "ERR frequency outside the radio area (" + String(radioarea::list[next.area].name) + ": " + radioarea::bandsText(next.area) + ")";
  if(!next.sameRadio(config.radio())) {
    if(radioWrite == WriteTry) {
      if(!config.trial.set()) next.trial = config.radio();
      if(next.sameRadio(next.trial)) next.trial = RadioProfile();
    } else if(radioWrite == WriteRevert) next.trial = RadioProfile();
    else if(config.trial.set()) {
      next.previous = config.trial;
      next.trial = RadioProfile();
    } // a change during a test: the saved one was the last
    else
      next.previous = config.radio();
  }
  Config old = config;
  config = next;
  bool radioChanged = old.frequency != config.frequency || old.bandwidth != config.bandwidth || old.sf != config.sf || old.cr != config.cr || old.power != config.power || old.hops != config.hops || old.pathHash != config.pathHash || old.relay != config.relay || memcmp(old.regionKey, config.regionKey, sizeof old.regionKey);
  if(radioChanged && meshRadio.busy()) {
    config = old;
    return "ERR radio busy; retry";
  }
  if(radioChanged && !meshRadio.applyConfig()) {
    config = old;
    meshRadio.applyConfig();
    return "ERR radio rejected settings; restored previous";
  }
  if(!config.save()) {
    config = old;
    if(radioChanged) meshRadio.applyConfig();
    return "ERR settings storage; restored previous";
  }
  meshServer.configChanged();
  if(strcmp(old.name, config.name)) bleRename();
  if(old.brightness != config.brightness) hardware.brightness(uiScreenOff() ? 0 : config.brightness);
  if(old.gps != config.gps) hardware.setGps(config.gps);
  meshRadio.event = "Settings saved";
  meshRadio.dirty = true;
  return "OK settings saved";
}
// Radio profiles of the networks catalogue: "radio try {frequency,bandwidth,sf,cr}" applies one for a test (not saved:
// a restart returns the saved one), "radio keep" saves the test, "radio revert" ends it, "radio previous" goes back to
// the profile before the last change (and keeps the current one as the previous). "radio presets": the regional
// presets this board's radio takes (RadioPresets.h) and the one the settings are ("" - Custom), for the web page.
String radioCommand(const String& line) {
  const Config& c = config;
  String reply;
  const char* usage = "ERR radio try {frequency,bandwidth,sf,cr}|keep|revert|previous|presets [AREA]";
  if(line == "radio presets" || line.startsWith("radio presets ")) { // AREA: the presets another radio area offers
    Config c = config;
    if(line.length() > 14) {
      int a = radioarea::fromCode(line.substring(14).c_str());
      if(a < 0) return "ERR area: a code of \"area list\"";
      c.area = a;
    }
    JsonDocument d;
    int now = radiopresets::match(c);
    d["current"] = now < 0 ? "" : radiopresets::list[now].name;
    JsonArray a = d["presets"].to<JsonArray>();
    for(int i = 0; i < radiopresets::Count; i++) {
      if(!radiopresets::usable(c, i)) continue;
      const auto& p = radiopresets::list[i];
      JsonObject o = a.add<JsonObject>();
      o["name"] = p.name;
      o["frequency"] = p.frequency;
      o["bandwidth"] = p.bandwidth;
      o["sf"] = p.sf;
      o["cr"] = p.cr;
      if(p.hash) o["path_hash"] = p.hash;
      if(p.scope) o["region"] = p.scope;
    }
    serializeJson(d, reply);
    return reply;
  }
  if(line.startsWith("radio try ")) {
    JsonDocument d;
    if(deserializeJson(d, line.substring(10)) || !d.is<JsonObject>() || d.size() != 4) return usage;
    for(const char* k : {"frequency", "bandwidth", "sf", "cr"})
      if(d[k].isUnbound()) return usage;
    radioWrite = WriteTry;
    reply = applySettings(d.as<JsonObjectConst>());
    radioWrite = WriteNormal;
    return reply.startsWith("OK") ? (c.trial.set() ? "OK radio test" : "OK radio saved settings") : reply;
  }
  if(line == "radio keep") {
    if(!c.trial.set()) return "ERR radio: no test";
    RadioProfile saved = c.trial;
    config.previous = saved;
    config.trial = RadioProfile();
    if(!config.save()) {
      config.trial = saved;
      return "ERR settings storage";
    }
    meshRadio.dirty = true;
    return "OK radio test saved";
  }
  bool test = c.trial.set(), back = line == "radio revert";
  if(!back && line != "radio previous") return usage;
  if(back != test) return test ? "ERR radio: test running" : "ERR radio: no test";
  if(!test && !c.previous.set()) return "ERR radio: no previous settings";
  JsonDocument j;
  profileJson(j.to<JsonObject>(), test ? c.trial : c.previous);
  radioWrite = test ? WriteRevert : WriteNormal;
  reply = applySettings(j.as<JsonObjectConst>());
  radioWrite = WriteNormal;
  return reply.startsWith("OK") ? "OK radio restored" : reply;
}
namespace {
uint32_t restartAt = 0;
}
const char* roleName(uint8_t role) { return role == RoleRepeater ? "repeater" : role == RoleRoom ? "room"
                                                                                                 : "normal"; }
String setRole(uint8_t role) {
  if(role >= RoleCount) return "ERR role normal|repeater|room";
  if(role == config.role) return String("OK role ") + roleName(role) + " already running";
  if(!config.saveRole(role)) return "ERR role not saved";
  restartAt = millis() + 1500;
  return String("OK role ") + roleName(role) + "; restarting";
}
void restartTick() {
  if(restartAt && int32_t(millis() - restartAt) >= 0) {
#if !defined(MM_COMPACT)
    updater::confirm(); // a restart asked for, not a failed start: an updated firmware is not rolled back
#endif
    flushAll();
    ESP.restart();
  }
} // what is saved a moment later (contacts, counters, games) is written first
namespace {
using commands::Args;
using commands::Exact;
using commands::Family;
using commands::Prefix;

// A node ID of hex digits ("resetpath", "forget", "send"): 0 when it is not one.
uint64_t nodeId(const String& hex) {
  char* end = nullptr;
  uint64_t id = strtoull(hex.c_str(), &end, 16);
  return !id || !end || *end || hex.length() > 16 ? 0 : id;
}
// "NODE_ID [WHAT]" of "favourite" and "telemetry": the ID's hex and what follows it.
void idAndRest(const String& args, String& hex, String& what) {
  String rest = args;
  rest.trim();
  int at = rest.indexOf(' ');
  hex = at < 0 ? rest : rest.substring(0, at);
  what = at < 0 ? String() : rest.substring(at + 1);
}
String clockSet(const Args& a) {
  JsonDocument d;
  if(deserializeJson(d, a.rest) || !d["unix"].is<uint32_t>()) return "ERR clock JSON unix seconds";
  return hardware.setUtc(d["unix"], d["source"] == "phone" ? "phone" : "manual", true) ? "OK UTC clock synchronized" : "ERR clock range 2025..2038";
}
String roleSet(const Args& a) {
  const String& r = a.rest;
  return setRole(r == "normal" ? RoleNormal : r == "repeater" ? RoleRepeater
                                            : r == "room"     ? RoleRoom
                                                              : RoleCount);
}
// The server's MeshCore CLI as the local admin. Untrimmed: "set guest.password " clears it.
String serverCli(const Args& a) {
  if(!meshServer.running()) return "ERR server role is not running";
  int at = a.input.indexOf("server cli ");
  return meshServer.command(a.input.substring(at + 11));
}
String serverPost(const Args& a) {
  if(!meshServer.room()) return "ERR room server role is not running";
  return meshServer.post(a.rest) ? "OK post stored" : "ERR post: 1-151 UTF-8 bytes";
}
// core/TimeZone.h: "timezone" shows the zone, "timezone list" lists them, "timezone CODE" sets it ("fixed": none).
String timezoneCommand(const Args& a) {
  const String& line = a.line;
  JsonDocument d;
  if(line == "timezone list") {
    JsonArray l = d.to<JsonArray>();
    time_t now = time(nullptr);
    for(int i = 0; i < zones::Count; i++) {
      uint8_t z = zones::order[i];
      JsonObject o = l.add<JsonObject>();
      o["code"] = zones::list[z].code;
      o["name"] = zones::list[z].name;
      o["offset"] = zones::list[z].offset; // standard time
      o["dst"] = zones::list[z].rule != zones::NoDst;
      o["now"] = zones::offsetAt(z, config.utcOffset, now);
    }
  } else if(line == "timezone") {
    d["time_zone"] = zones::list[config.zone].code;
    d["name"] = zones::list[config.zone].name;
    d["utc_offset"] = config.utcOffset;
    d["local_offset"] = config.offsetAt(time(nullptr));
  } else {
    String code = line.substring(9);
    d["time_zone"] = code == "fixed" ? "" : code;
    String r = applySettings(d.as<JsonObjectConst>());
    return r.startsWith("OK") ? "OK timezone " + String(zones::list[config.zone].code) + " " + String(config.offsetAt(time(nullptr))) + " min" : r;
  }
  return jsonText(d);
}
// mesh/RadioArea.h: "area" shows it, "area list" lists them (in the lists' order, for the web page), "area CODE" sets it.
String areaCommand(const Args& a) {
  const String& line = a.line;
  JsonDocument d;
  if(line == "area list") {
    JsonArray l = d.to<JsonArray>();
    for(uint8_t i : radioarea::order) {
      JsonObject o = l.add<JsonObject>();
      o["code"] = radioarea::list[i].code;
      o["name"] = radioarea::list[i].name;
      o["bands"] = radioarea::bandsText(i);
      if(radioarea::list[i].preset) o["preset"] = radioarea::list[i].preset;
    }
    return jsonText(d);
  }
  if(line == "area") {
    uint8_t i = radioarea::known(config.area) ? config.area : 0;
    d["area"] = radioarea::list[i].code;
    d["name"] = radioarea::list[i].name;
    d["bands"] = radioarea::bandsText(i);
    d["tx_allowed"] = config.canTransmit();
    return jsonText(d);
  }
  d["area"] = line.substring(5);
  String r = applySettings(d.as<JsonObjectConst>());
  return r.startsWith("OK") ? "OK area " + String(radioarea::list[config.area].code) + " " + String(config.frequency, 3) + " MHz" : r;
}
String identityShow(const Args&) {
  String k = meshRadio.privateKeyText();
  return k.length() ? "{\"private_key\":\"" + k + "\",\"public_key\":\"" + meshRadio.publicKeyText() + "\"}" : "ERR identity unavailable";
}
String identitySet(const Args& a) {
  int r = meshRadio.restoreKey(a.rest);
  if(r == 1) restartAt = millis() + 1500;
  return r == 1 ? "OK identity saved; restarting" : r == 0  ? "OK identity unchanged"
                                                  : r == -1 ? "ERR identity: 128 hexadecimal digits of a MeshCore private key"
                                                            : "ERR identity storage";
}
String contactAdd(const Args& a) {
  JsonDocument d;
  uint8_t key[32];
  const char* k = nullptr;
  bool ok = !deserializeJson(d, a.rest) && (k = d["key"]) && strlen(k) == 64;
  for(int i = 0; ok && i < 64; i++) ok = isxdigit((unsigned char)k[i]);
  if(!ok || !mesh::Utils::fromHex(key, 32, k)) return "ERR contact add {key,name[,type,lat,lon,telemetry,favourite]}";
  return meshRadio.learnContact(key, d["name"] | "", d["type"] | 1, lroundf((d["lat"] | 0.0f) * 1e6f), lroundf((d["lon"] | 0.0f) * 1e6f), d["telemetry"] | 0, d["favourite"] | false) ? "OK contact saved" : "ERR contact: the normal mode, type 1..4";
}
// "X do {JSON}" of wardrive, people, quick send and channels: the object, or `usage` when it is not one.
template <String (*run)(JsonObjectConst)>
String jsonDo(const String& text, const char* usage) {
  JsonDocument d;
  if(deserializeJson(d, text) || !d.is<JsonObject>()) return usage;
  return run(d.as<JsonObjectConst>());
}
// One message off this device (the web page's message page, as the M9's message menu): its source, session and id
// as "messages" gives them. A message still being sent stays.
String messageDelete(const Args& a) {
  static uint64_t source;
  static uint32_t session, id;
  char* end = nullptr;
  const char* s = a.rest.c_str();
  source = strtoull(s, &end, 16);
  bool ok = end != s && *end == ' ';
  if(ok) session = strtoul(s = end + 1, &end, 10), ok = end != s && *end == ' ';
  if(ok) id = strtoul(s = end + 1, &end, 10), ok = end != s && !*end;
  if(!ok) return "ERR message delete SOURCE SESSION ID";
  unsigned n = meshRadio.eraseHistory([](const ChatMessage& m, uint64_t) { return m.source == source && m.session == session && m.id == id; }, 0);
  return n ? "OK message deleted" : "ERR no such message, or it is still being sent";
}
String fsFormat(const Args&) {
  if(hardware.fsOk) return "ERR filesystem already mounted; no format";
  if(meshRadio.busy()) return "ERR radio busy";
  String reply = formatStorage();
  hardware.fsOk = reply.startsWith("OK");
  return reply;
}
// The Nodes menu's "Erase all but favourites" (M9 MNU on Nodes); "forget undo" within a minute puts them back.
String forgetAll(const Args&) {
  unsigned kept, n = meshRadio.removeAllContacts(kept);
  return "OK contacts removed: " + String(n) + (kept ? ", kept (favourites, chats, sending): " + String(kept) : String()) + "; adverts add them again" + (meshRadio.undoSeconds() ? "; \"forget undo\" within " + String(meshRadio.undoSeconds()) + " s puts them back" : String());
}
// A favourite contact: "favourite NODE_ID" shows it, "on" or "off" sets it (MeshRadio::setFavourite).
String favouriteSet(const Args& a) {
  String hex, what;
  idAndRest(a.rest, hex, what);
  what.trim();
  uint64_t id = nodeId(hex);
  if(!id || (what.length() && what != "on" && what != "off")) return "ERR favourite NODE_ID [on|off]";
  Peer* p = meshRadio.contact(id);
  if(!p) return "ERR no such contact";
  if(what.length() && !meshRadio.setFavourite(id, what == "on")) return "ERR favourite not saved";
  return "OK favourite " + meshRadio.idText(id) + ": " + (p->favourite ? "on" : "off");
}
// What a contact may request of this node's telemetry: "telemetry NODE_ID" shows it, then "none", "all" or a
// comma-separated list of battery, position and sensors (position and sensors include the battery).
String telemetrySet(const Args& a) {
  String hex, what;
  idAndRest(a.rest, hex, what);
  uint64_t id = nodeId(hex);
  if(!id) return "ERR telemetry NODE_ID [none|all|battery,position,sensors]";
  Peer* p = meshRadio.contact(id);
  if(!p) return "ERR no such contact";
  if(what.length()) {
    uint8_t bits = 0;
    what.trim();
    what.toLowerCase();
    if(what == "all") bits = MeshRadio::TelemetryAll;
    else if(what != "none" && what != "off")
      for(int from = 0; from <= int(what.length());) {
        int comma = what.indexOf(',', from);
        if(comma < 0) comma = what.length();
        String part = what.substring(from, comma);
        part.trim();
        if(part == "battery") bits |= MeshRadio::TelemetryBattery;
        else if(part == "position") bits |= MeshRadio::TelemetryPosition | MeshRadio::TelemetryBattery;
        else if(part == "sensors") bits |= MeshRadio::TelemetrySensors | MeshRadio::TelemetryBattery;
        else return "ERR telemetry: none, all or battery,position,sensors";
        from = comma + 1;
      }
    if(!meshRadio.setTelemetry(id, bits)) return "ERR telemetry not saved";
  }
  String shown;
  const char* names[] = {"battery", "position", "sensors"};
  for(int i = 0; i < 3; i++)
    if(p->telemetry & (1 << i)) shown += (shown.length() ? "," : "") + String(names[i]);
  return "OK telemetry " + meshRadio.idText(id) + ": " + (shown.length() ? shown : String("none"));
}
// The app over USB or BLE: text with line breaks, which a command line cannot carry.
String sendJson(const Args& a) {
  JsonDocument d;
  if(deserializeJson(d, a.rest) || !d["to"].is<const char*>() || !d["text"].is<const char*>()) return "ERR sendjson {\"to\":\"ALL|NODE_ID\",\"text\":\"...\"}";
  return executeCommand("send " + d["to"].as<String>() + " " + d["text"].as<String>());
}
String sendText(const Args& a) {
  int at = a.rest.indexOf(' ');
  if(at < 0) return "ERR send ALL|NODE_ID text";
  String to = a.rest.substring(0, at);
  uint64_t id = wire::Broadcast;
  if(to != "ALL" && !(id = nodeId(to))) return "ERR node ID";
  return meshRadio.sendMessage(a.rest.substring(at + 1), id) ? "OK message queued" : "ERR message rejected";
}
String setJson(const Args& a) {
  JsonDocument d;
  if(deserializeJson(d, a.rest) || !d.is<JsonObject>()) return "ERR set {JSON object}";
  return applySettings(d.as<JsonObjectConst>());
}

// In the order they are tried: an entry a later one would also match comes first.
const commands::Command table[] = {
  {"map", Prefix, [](const Args& a) { return maps.command(a.line); }},
  {"internet", Family, [](const Args& a) { return internet.command(a.line); }},
#if !defined(MM_COMPACT)
  {"update", Family, [](const Args& a) { return updater::command(a.line); }},
#endif
  {"chess", Family, [](const Args& a) { return chessNet.command(a.line); }},
  {"pet", Family, [](const Args& a) { return creature.command(a.line); }},
  {"dice", Family, [](const Args& a) { return dicer.command(a.line); }},
  {"duel", Family, [](const Args& a) { return duels.command(a.line); }},
  {"tour", Family, [](const Args& a) { return tour::net.command(a.line); }},
  {"ui", Exact, [](const Args&) { return uiStatus(); }},
  {"navigation", Exact, [](const Args&) { return navigation.info(); }},
  {"radar", Exact, [](const Args&) { return radar.json(); }},
  {"radar web", Exact, [](const Args& a) { return webRadarCommand(a.line); }},
  {"radar do", Prefix, [](const Args& a) { return webRadarCommand(a.line); }},
  {"connections", Exact, [](const Args&) { return connectionCredentials(); }}, // Wi-Fi password and BLE PIN: USB or a paired BLE client
  {"calibrate start", Exact, [](const Args&) -> String {
     if(!hardware.compassOk) return "ERR compass unavailable";
     navigation.start();
     return "OK rotate device in all directions for at least 20 seconds";
   }},
  {"calibrate finish", Exact, [](const Args&) -> String { return navigation.finish() ? "OK compass calibration saved" : "ERR calibration needs 20 samples and wider rotation"; }},
  {"clock", Exact, [](const Args&) { return hardware.clockInfo(); }},
  {"clock", Prefix, clockSet},
  {"status", Exact, [](const Args&) { return statusJson(); }},
  {"battery log", Exact, [](const Args&) { return battlog::json(); }},
  {"block", Family, [](const Args& a) { return blocklist::command(a.line); }},
  {"alias", Family, [](const Args& a) { return aliases::command(a.line); }},
  {"chatsound", Family, [](const Args& a) { return chatSound::command(a.line); }},
  {"airtime", Exact, [](const Args&) { return airtime::json(); }},
  {"packets", Family, [](const Args& a) { return packetlog::json(a.line.length() > 8 ? constrain(a.line.substring(8).toInt(), 1, int(packetlog::Max)) : packetlog::Max); }},
  {"battery simulate", Prefix, [](const Args& a) { return battlog::simulate(a.rest); }},
  {"battery guard", Exact, [](const Args&) { return battlog::guardJson(); }},
#if !defined(MM_COMPACT)
  {"spectrum", Exact, [](const Args&) { return spectrum::json(); }},
#endif
  {"role", Exact, [](const Args&) -> String { return String("{\"role\":\"") + roleName(config.role) + "\",\"roles\":[\"normal\",\"repeater\",\"room\"]}"; }},
  {"role", Prefix, roleSet},
  // Repeater or room server: status (no passwords), its passwords, its MeshCore CLI as the local admin, a room post.
  {"server", Exact, [](const Args&) { return meshServer.json(); }},
  {"server secrets", Exact, [](const Args&) { return meshServer.json(true); }},
  {"server cli", Prefix, serverCli},
  {"server post", Prefix, serverPost},
  {"config", Exact, [](const Args&) { return configJson(); }},
  {"radio", Prefix, [](const Args& a) { return radioCommand(a.line); }},
  {"timezone", Family, timezoneCommand},
  {"area", Family, areaCommand},
  // Backup (docs/backup.md): the node key (USB, a paired BLE client, the access point: Portal.cpp) and a contact of a backup.
  {"identity", Exact, identityShow},
  {"identity set", Prefix, identitySet},
  {"contact add", Prefix, contactAdd},
  {"wardrive", Exact, [](const Args&) { return wardrive::json(); }},
  {"wardrive do", Prefix, [](const Args& a) { return jsonDo<wardrive::command>(a.rest, "ERR wardrive do {JSON}"); }},
  {"wardrive log", Prefix, [](const Args& a) { return wardrive::log(a.rest); }},
  {"people", Exact, [](const Args&) { return people::json(); }},
  {"people do", Prefix, [](const Args& a) { return jsonDo<people::command>(a.rest, "ERR people JSON"); }},
  {"quick", Exact, [](const Args&) { return quickSend::json(); }},
  {"quick do", Prefix, [](const Args& a) { return jsonDo<quickSend::command>(a.rest, "ERR quick do {JSON}"); }},
  {"messages", Exact, [](const Args&) { return messagesJson(); }},
  {"message delete", Prefix, messageDelete},
  {"messages", Prefix, [](const Args& a) { return messagesJson(MeshRadio::chatId(a.rest.c_str())); }}, // one conversation
  {"nodes", Exact, [](const Args&) { return nodesJson(); }},
  {"channels", Exact, [](const Args&) { return channelsJson(true); }}, // USB and a paired BLE client: the private links too
  {"regions", Exact, [](const Args&) { return regions::json(); }},
  {"regions find", Exact, [](const Args&) -> String { return config.role != RoleNormal ? "ERR mode: the region search needs the normal mode" : regions::find() ? "OK region search started"
                                                                                                                                                               : "ERR radio offline"; }},
  {"channel do", Prefix, [](const Args& a) { return jsonDo<channelCommand>(a.rest, "ERR channel do {JSON}"); }},
  {"hello", Exact, [](const Args&) -> String { return meshRadio.sendHello() ? "OK hello queued" : "ERR hello failed"; }},
  {"position", Exact, [](const Args&) -> String { return meshRadio.sendPosition() ? "OK position queued" : "ERR position needs GPS fix"; }},
  {"txframe", Exact, [](const Args&) { return meshRadio.diagnosticFrame(); }},
  {"recalibrate", Exact, [](const Args&) -> String { return meshRadio.recalibrate() ? "OK radio set up again" : "ERR radio busy with a packet"; }},
  {"selftest", Exact, [](const Args&) -> String { return meshRadio.selfTest() ? "OK crypto/UTF-8/tamper selftest" : "ERR selftest"; }},
  {"wifi", Exact, [](const Args&) -> String {
     portalToggle();
     return portalActive() ? "OK Wi-Fi portal on; credentials on device" : "OK Wi-Fi off";
   }},
  {"remote", Family, [](const Args& a) { return remote::usbCommand(a.line); }},
  {"ble", Exact, [](const Args&) -> String {
     bleToggle();
     return bleActive() ? "OK BLE on" : bleRestartSaves() ? "OK BLE off; restart to save battery"
                                                          : "OK BLE off";
   }},
  {"restart", Exact, [](const Args&) -> String {
     restartAt = millis() + 1000;
     return "OK restarting";
   }},
  {"power usbsleep on", Exact, [](const Args&) -> String {
     powerSleepOnUsb(true);
     return powerSleepOnUsb() ? "OK normal mode sleeps on USB power until restart; send CR first" : "OK normal mode stays awake on USB power";
   }},
  {"power usbsleep off", Exact, [](const Args&) -> String {
     powerSleepOnUsb(false);
     return powerSleepOnUsb() ? "OK normal mode sleeps on USB power until restart; send CR first" : "OK normal mode stays awake on USB power";
   }},
  {"power fast 160", Exact, [](const Args&) -> String { return powerSetFast(160) ? "OK clock in use 160 MHz until restart" : "ERR Wi-Fi or Bluetooth is up: the clock must not change"; }},
  {"power fast 240", Exact, [](const Args&) -> String { return powerSetFast(240) ? "OK clock in use 240 MHz until restart" : "ERR Wi-Fi or Bluetooth is up: the clock must not change"; }},
  {"poweroff", Exact, [](const Args&) { return powerOff(); }}, // e.g. after fsformat: the settings are read at boot
  {"flashstatus", Exact, [](const Args&) { return flashInfo(); }},
  {"flashprobe", Exact, [](const Args&) -> String { return meshRadio.busy() ? String("ERR radio busy") : flashProbe(hardware.fsOk); }},
  {"fsformat", Exact, fsFormat},
  {"forget all", Exact, forgetAll},
  {"forget undo", Exact, [](const Args&) -> String {
     int n = meshRadio.undoErase();
     return n < 0 ? String("ERR nothing to undo (a minute after erasing)") : "OK contacts restored: " + String(n);
   }},
  {"favourite", Prefix, favouriteSet},
  {"telemetry", Prefix, telemetrySet},
  // Node card actions, as on the M9 screen.
  {"resetpath", Prefix, [](const Args& a) -> String {
     uint64_t id = nodeId(a.rest);
     if(!id) return "ERR node ID";
     return meshRadio.resetPath(id) ? "OK path reset; next message floods" : "ERR path reset failed";
   }},
  {"forget", Prefix, [](const Args& a) -> String {
     uint64_t id = nodeId(a.rest);
     if(!id) return "ERR node ID";
     return meshRadio.removeContact(id) ? "OK contact removed; its next advert adds it again" : "ERR contact not removed";
   }},
  {"sendjson", Prefix, sendJson},
  {"send", Prefix, sendText},
  {"set", Prefix, setJson},
};
} // namespace
String executeCommand(const String& input) {
  String line = input;
  line.trim();
  if(const commands::Command* c = commands::find(table, sizeof table / sizeof *table, line)) return commands::run(*c, line, input);
  return "Commands: status, role, role normal|repeater|room, server, server secrets, server cli TEXT, server post TEXT, config, identity, identity set HEX, contact add {JSON}, connections, messages, message delete SOURCE SESSION ID, quick, quick do {JSON}, people, people do {JSON}, wardrive, wardrive do {JSON}, wardrive log mesh|nets FROM, radar, radar web, radar do {JSON}, set {JSON}, radio try {JSON}|keep|revert|previous, area [list|CODE], timezone [list|CODE], send ALL|NODE_ID|CHANNEL_ID text, sendjson {JSON}, channels, channel do {JSON}, regions, regions find, chess, duel, duel invite NODE_ID checkers|sea, pet, pet adopt|release|cuddle|feed|heal|mortal on|off|name NAME|skip SECONDS, hello, position, resetpath NODE_ID, forget NODE_ID, telemetry NODE_ID [none|all|battery,position,sensors], favourite NODE_ID [on|off], selftest, wifi, internet, update [check|start|cancel] (M9), ble, remote, remote login|status|cli|trace NODE_ID [text], recalibrate, fsformat, restart, poweroff";
}
