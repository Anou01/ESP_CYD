#include "config.h"

#include <ArduinoJson.h>
#include <Preferences.h>

#include "promptpay.h"
#include "storage.h"

Config cfg;

namespace config {

static const char* CFG_PATH = "/config.json";

#define STR(k)                                         \
  if (d[#k].is<const char*>()) {                       \
    cfg.k = d[#k].as<String>();                        \
    cfg.k.trim();                                      \
  }
#define SECRET(k) \
  if (d[#k].is<const char*>() && d[#k].as<String>().length()) cfg.k = d[#k].as<String>();
#define BOOL(k) \
  if (d[#k].is<bool>()) cfg.k = d[#k];

static void apply(JsonDocument& d) {
  STR(shopName);
  if (d["currency"].is<const char*>()) cfg.currency = d["currency"].as<String>() == "THB" ? "THB" : "LAK";
  STR(quickAmounts);
  STR(gateway);
  SECRET(gatewayKey);
  STR(gatewayExtra);
  STR(qrTemplate);
  STR(accountName);
  STR(wifiSsid);
  if (d["wifiPass"].is<const char*>()) cfg.wifiPass = d["wifiPass"].as<String>();
  SECRET(adminPass);
  SECRET(apiToken);
  STR(notifyUrl);
  if (d["qrTimeoutSec"].is<int>()) cfg.qrTimeoutSec = constrain(d["qrTimeoutSec"].as<int>(), 30, 1800);
  BOOL(allowManualConfirm);
  BOOL(sound);
  BOOL(voice);
  if (d["voicePack"].is<const char*>()) cfg.voicePack = d["voicePack"].as<String>() == "ai" ? "ai" : "my";
  if (d["volume"].is<int>()) cfg.volume = constrain(d["volume"].as<int>(), 0, 100);
  // settings from the first firmware version
  if (d["gatewayMode"] == "emv" && !d["gateway"].is<const char*>()) cfg.gateway = "bank-qr";
}

String toJson(bool includeSecrets) {
  JsonDocument d;
  d["shopName"] = cfg.shopName;
  d["currency"] = cfg.currency;
  d["quickAmounts"] = cfg.quickAmounts;
  d["gateway"] = cfg.gateway;
  d["gatewayExtra"] = cfg.gatewayExtra;
  d["qrTemplate"] = cfg.qrTemplate;
  d["accountName"] = cfg.accountName;
  d["wifiSsid"] = cfg.wifiSsid;
  d["qrTimeoutSec"] = cfg.qrTimeoutSec;
  d["allowManualConfirm"] = cfg.allowManualConfirm;
  d["sound"] = cfg.sound;
  d["voice"] = cfg.voice;
  d["voicePack"] = cfg.voicePack;
  d["volume"] = cfg.volume;
  d["apiToken"] = cfg.apiToken;
  d["notifyUrl"] = cfg.notifyUrl;
  if (includeSecrets) {
    d["gatewayKey"] = cfg.gatewayKey;
    d["wifiPass"] = cfg.wifiPass;
    d["adminPass"] = cfg.adminPass;
  } else {
    d["hasGatewayKey"] = cfg.gatewayKey.length() > 0;
    d["hasWifiPass"] = cfg.wifiPass.length() > 0;
  }
  String out;
  serializeJsonPretty(d, out);
  return out;
}

bool fromJson(const String& json, String& err) {
  JsonDocument d;
  DeserializationError e = deserializeJson(d, json);
  if (e) {
    err = String("JSON error: ") + e.c_str();
    return false;
  }
  if (d["qrTemplate"].is<const char*>()) {
    String t = d["qrTemplate"].as<String>();
    t.trim();
    if (t.length() && !emv::isValid(t.c_str())) {
      err = "QR text is not a valid bank QR (must start with 000201)";
      return false;
    }
  }
  apply(d);
  return true;
}

static String randomToken() {
  char buf[17];
  snprintf(buf, sizeof(buf), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
  return String(buf);
}

void load() {
  bool loaded = false;
  String json = storage::readFile(CFG_PATH);
  if (json.length()) {
    String err;
    loaded = fromJson(json, err);
    Serial.printf("[cfg] SD config.json %s %s\n", loaded ? "loaded" : "INVALID:", err.c_str());
  }
  if (!loaded) {
    Preferences p;
    p.begin("cydpay", false);
    json = p.getString("cfg", "");
    p.end();
    if (json.length()) {
      String err;
      loaded = fromJson(json, err);
      Serial.printf("[cfg] flash config %s\n", loaded ? "loaded" : "invalid");
    }
  }
  bool dirty = !loaded;
  if (cfg.apiToken.isEmpty()) {
    cfg.apiToken = randomToken();
    dirty = true;
  }
  if (dirty || !storage::readFile(CFG_PATH).length()) save();
}

bool save() {
  String json = toJson(true);
  Preferences p;
  p.begin("cydpay", false);
  p.putString("cfg", json);
  p.end();
  bool sdOk = storage::writeFile(CFG_PATH, json);
  Serial.printf("[cfg] saved (flash ok, SD %s)\n", sdOk ? "ok" : "not available");
  return true;
}

}  // namespace config
