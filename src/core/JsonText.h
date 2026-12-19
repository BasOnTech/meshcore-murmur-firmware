#pragma once
// A JSON document, array or object as text: the reply of most USB, BLE and web commands.
#include <Arduino.h>
#include <ArduinoJson.h>

template <typename T>
String jsonText(const T& doc) {
  String s;
  serializeJson(doc, s);
  return s;
}
