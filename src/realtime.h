#pragma once
// Realtime payment push over Socket.IO v4 (e.g. PhaJay "join::<secretKey>").
// The device connects out to the gateway, so it works behind a home/shop router
// (a webhook could not reach it). Configured by the profile's "realtime" section.
#include <Arduino.h>

namespace realtime {
void begin();          // starts its own task; (re)connects when WiFi / gateway / key change
bool connected();
String lastEvent();    // last raw event (for the web page / debugging)
}
