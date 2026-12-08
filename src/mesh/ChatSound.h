#pragma once
#include <Arduino.h>
// The sounds of a direct chat (M9 chat MNU; channels keep theirs in their policy): a beep on a new message (on by
// default, as before) and a chime when a message of ours is confirmed delivered (its ACK; off by default). Only chats
// that differ from the defaults are kept, up to Max, in LittleFS (/meshmesh/chatsound.0|1). The Heltec has no buzzer.
namespace chatSound {
constexpr unsigned Max = 32;
void begin();
bool message(uint64_t id);   // beep on a new message from this contact
bool delivered(uint64_t id); // chime when our message to it is confirmed
// 0: the table is full, 1: saved, 2: kept until a restart (the storage failed).
int set(uint64_t id, bool message, bool delivered);
String json();                       // {"max":32,"chats":[{"id":"…","message":false,"delivered":true}]}
String command(const String& line); // "chatsound", "chatsound ID [message on|off] [delivered on|off]"
}
