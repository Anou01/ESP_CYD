#pragma once
#include <Arduino.h>

namespace net {
enum class Mode { Off, Connecting, Online, SetupAP };

void begin();
void loop();
Mode mode();
String ip();          // address to open in a browser
String apSsid();
String apPass();
String webUrl();      // http://<ip>/
String wifiJoinQr();  // "WIFI:T:WPA;S:..;P:..;;" for the setup hotspot
void requestReconnect();
}
