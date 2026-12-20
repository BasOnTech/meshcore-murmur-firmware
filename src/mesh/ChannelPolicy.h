#pragma once
#include <ArduinoJson.h>
namespace channelPolicy {
void load();
String set(uint64_t id, JsonObjectConst values);
bool save(); // the policies of the channels now joined: one left is forgotten, so it comes back with the defaults
}
