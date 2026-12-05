// CYD Pay - payment QR terminal for the ESP32 "Cheap Yellow Display" (ESP32-2432S028R)
//
//  * Owner types the amount -> QR from the payment gateway (PhaJay, ...) or the shop's bank QR
//  * Customer scans on the screen -> gateway confirms -> "ໄດ້ຮັບເງິນແລ້ວ" + spoken amount (Lao)
//  * Countdown with timeout, late-payment detection, history on the micro SD card
//  * Settings from a phone browser; gateways are JSON profiles (no code changes needed)
#include <Arduino.h>

#include "audio.h"
#include "config.h"
#include "gateway.h"
#include "net.h"
#include "payment.h"
#include "realtime.h"
#include "storage.h"
#include "touch.h"
#include "ui.h"

// Serial console (115200): handy for setup and testing from a PC
static void serialCommands() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (line.length() < 200) line += c;
      continue;
    }
    line.trim();
    if (line.isEmpty()) continue;
    String cmd = line, arg;
    int sp = line.indexOf(' ');
    if (sp > 0) {
      cmd = line.substring(0, sp);
      arg = line.substring(sp + 1);
    }
    line = "";
    if (cmd == "status") {
      payment::Sale s = payment::current();
      Serial.printf("sd=%d ready=%d gateway=%s wifi=%d ip=%s push=%d heap=%u sale=%s %s %.0f\n", storage::sdOk(),
                    payment::ready(), cfg.gateway.c_str(), (int)net::mode(), net::ip().c_str(), realtime::connected(),
                    ESP.getFreeHeap(), s.ref.c_str(), payment::statusName(s.status), s.amount);
    } else if (cmd == "format-sd") {
      Serial.printf("format: %s\n", storage::formatCard() ? "OK" : "FAILED");
      if (storage::sdOk()) {
        audio::installVoiceFiles();
        config::save();
      }
    } else if (cmd == "say") {
      audio::sayPaid(arg.length() ? arg.toDouble() : 70000);
    } else if (cmd == "sale") {
      String err;
      Serial.println(payment::start(arg.toDouble(), err) ? "sale started" : "error: " + err);
    } else if (cmd == "paid") {
      Serial.println(payment::markPaid("serial") ? "marked paid" : "no open sale");
    } else if (cmd == "cancel") {
      payment::cancel();
    } else if (cmd == "test-gateway") {
      Serial.println(payment::testGateway(arg.length() ? arg.toDouble() : 1000));
    } else if (cmd == "config") {
      Serial.println(config::toJson(false));
    } else if (cmd == "set") {  // set {"gatewayKey":"..."}  (partial JSON)
      String err;
      if (config::fromJson(arg, err)) {
        config::save();
        ui::refresh();
        Serial.println("saved");
      } else {
        Serial.println("error: " + err);
      }
    } else if (cmd == "clear-history") {
      storage::clearHistory();
      Serial.println("history cleared");
    } else if (cmd == "touch-test") {  // prints where each touch lands, for 20 s
      Serial.println("touch the screen for 20 s...");
      uint32_t t0 = millis(), last = 0;
      while (millis() - t0 < 20000) {
        uint16_t rx, ry;
        int16_t x, y;
        if (touch::raw(rx, ry) && touch::read(x, y) && millis() - last > 150) {
          last = millis();
          Serial.printf("raw %4u,%4u -> screen %3d,%3d\n", rx, ry, x, y);
        }
        delay(10);
      }
      Serial.println("touch-test done");
    } else if (cmd == "calibrate") {
      ui::startCalibration();
    } else if (cmd == "reboot") {
      ESP.restart();
    } else {
      Serial.println("commands: status | format-sd | say <amount> | sale <amount> | paid | cancel |");
      Serial.println("          test-gateway [amount] | config | set {json} | clear-history | calibrate |");
      Serial.println("          touch-test | reboot");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.printf("\n=== CYD Pay %s ===\n", FW_VERSION);

  ui::begin();        // display first so the owner sees something immediately
  storage::begin();   // SD card (config, history, voice files, gateway profiles)
  config::load();
  audio::begin();
  audio::installVoiceFiles();
  touch::begin();
  gateway::begin();
  payment::begin();
  realtime::begin();  // payment push from the gateway (Socket.IO), if the profile has one
  net::begin();

  Serial.printf("[boot] gateway %s, ready=%d, voice pack %s (%s), heap %u\n", cfg.gateway.c_str(),
                payment::ready(), cfg.voicePack.c_str(), audio::voiceAvailable() ? "ok" : "missing",
                ESP.getFreeHeap());
}

void loop() {
  serialCommands();
  net::loop();
  payment::loop();
  ui::loop();
}
