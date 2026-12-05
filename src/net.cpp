#include "net.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>

#include "audio.h"
#include "config.h"
#include "gateway.h"
#include "payment.h"
#include "realtime.h"
#include "storage.h"
#include "ui.h"
#include "web_page.h"

namespace net {

static WebServer server(80);
static DNSServer dns;
static Mode curMode = Mode::Off;
static uint32_t connectStart = 0;
static bool apRunning = false;
static bool reconnectWanted = false;
static uint32_t restartAt = 0;
static String apName;
static const char* AP_PASS = "12345678";
static const uint32_t CONNECT_TIMEOUT_MS = 20000;

Mode mode() { return curMode; }
String apSsid() { return apName; }
String apPass() { return AP_PASS; }
String ip() {
  if (curMode == Mode::Online) return WiFi.localIP().toString();
  if (apRunning) return WiFi.softAPIP().toString();
  return "";
}
String webUrl() { return ip().length() ? "http://" + ip() + "/" : ""; }
String wifiJoinQr() { return "WIFI:T:WPA;S:" + apName + ";P:" + AP_PASS + ";;"; }
void requestReconnect() { reconnectWanted = true; }

static void startAP() {
  if (apRunning) return;
  WiFi.mode(cfg.wifiSsid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(apName.c_str(), AP_PASS);
  dns.start(53, "*", WiFi.softAPIP());
  apRunning = true;
  Serial.printf("[wifi] setup hotspot '%s' pass '%s' -> http://%s/\n", apName.c_str(), AP_PASS,
                WiFi.softAPIP().toString().c_str());
}

static void stopAP() {
  if (!apRunning) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apRunning = false;
}

static void startStation() {
  if (cfg.wifiSsid.isEmpty()) {
    curMode = Mode::SetupAP;
    startAP();
    return;
  }
  WiFi.mode(apRunning ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(cfg.wifiSsid.c_str(), cfg.wifiPass.c_str());
  connectStart = millis();
  curMode = Mode::Connecting;
  Serial.printf("[wifi] connecting to '%s'\n", cfg.wifiSsid.c_str());
}

// ---- HTTP helpers -----------------------------------------------------------
// Owner pages/settings: login admin / adminPass.
static bool auth() {
  if (server.authenticate("admin", cfg.adminPass.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "CYD Pay", "Login required");
  return false;
}

// Selling endpoints (sale, cancel, state, history): also open to other systems (POS, apps)
// with the API key in the "X-Api-Key" header or "?token=". They cannot change settings.
static bool authPos() {
  String k = server.header("X-Api-Key");
  if (k.isEmpty()) k = server.arg("token");
  if (cfg.apiToken.length() && k == cfg.apiToken) return true;
  return auth();
}

static void sendJson(int code, JsonDocument& d) {
  String s;
  serializeJson(d, s);
  server.send(code, "application/json", s);
}

static void sendErr(int code, const String& msg) {
  JsonDocument d;
  d["ok"] = false;
  d["error"] = msg;
  sendJson(code, d);
}

static void sendOk() {
  JsonDocument d;
  d["ok"] = true;
  sendJson(200, d);
}

// "35,000" / "35000.00" / "35 000" -> 35000
static double argAmount() {
  String a = server.arg("amount");
  String clean;
  for (char ch : a)
    if (isdigit(ch) || ch == '.') clean += ch;
  return clean.toDouble();
}

static void fillSale(JsonObject o) {
  payment::Sale s = payment::current();
  o["status"] = payment::statusName(s.status);
  o["ref"] = s.ref;
  o["amount"] = s.amount;
  o["secondsLeft"] = payment::secondsLeft();
  o["method"] = s.method;
  o["error"] = s.error;
  o["late"] = s.late;
  o["auto"] = s.autoConfirm;
  o["gatewayId"] = s.gatewayId;
  o["order"] = s.order;
}

static void handleState() {
  if (!authPos()) return;
  JsonDocument d;
  fillSale(d["sale"].to<JsonObject>());
  d["shop"] = cfg.shopName;
  d["todayTotal"] = storage::todayTotal();
  d["todayCount"] = storage::todayCount();
  d["sd"] = storage::sdOk();
  d["online"] = curMode == Mode::Online;
  d["ip"] = ip();
  d["time"] = storage::nowString();
  d["configured"] = payment::ready();
  d["currency"] = cfg.currency;
  d["voiceFiles"] = audio::voiceAvailable();
  d["gateway"] = cfg.gateway;
  d["heap"] = ESP.getFreeHeap();
  d["version"] = FW_VERSION;
  d["push"] = realtime::connected();
  d["ssid"] = cfg.wifiSsid;
  d["wifiMode"] = curMode == Mode::Online ? "online" : curMode == Mode::Connecting ? "connecting" : "hotspot";
  d["hotspot"] = apName;
  if (curMode == Mode::Online) d["rssi"] = WiFi.RSSI();
  sendJson(200, d);
}

static void handleSale() {
  if (!authPos()) return;
  double amount = argAmount();
  String err;
  if (!payment::start(amount, err, server.arg("order"))) return sendErr(400, err);
  JsonDocument d;
  d["ok"] = true;
  fillSale(d["sale"].to<JsonObject>());
  sendJson(200, d);
}

static void handleCancel() {
  if (!authPos()) return;
  payment::cancel();
  sendOk();
}

static void handleConfirm() {
  if (!authPos()) return;
  if (!payment::markPaid("web")) return sendErr(409, "No pending sale");
  sendOk();
}

// For automation (phone notification forwarder) or a gateway webhook relay.
// GET/POST /api/paid?token=XXX[&ref=000123][&amount=125.00]
static void handlePaid() {
  if (server.arg("token") != cfg.apiToken) return sendErr(403, "Bad token");
  double amount = server.arg("amount").length() ? argAmount() : -1;
  bool ok = payment::markPaid("api", server.arg("ref"), amount);
  JsonDocument d;
  d["ok"] = ok;
  d["matched"] = ok;
  fillSale(d["sale"].to<JsonObject>());
  sendJson(ok ? 200 : 409, d);
}

static void handleHistory() {
  if (!authPos()) return;
  JsonDocument d;
  JsonArray a = d["items"].to<JsonArray>();
  for (const TxRecord& r : storage::history(50)) {
    JsonObject o = a.add<JsonObject>();
    o["time"] = r.time;
    o["ref"] = r.ref;
    o["amount"] = r.amount;
    o["status"] = r.status;
    o["method"] = r.method;
  }
  sendJson(200, d);
}

static void handleCsv() {
  if (!authPos()) return;
  String csv = storage::readFile("/transactions.csv");
  if (csv.isEmpty()) return sendErr(404, "No SD card or no transactions yet");
  server.sendHeader("Content-Disposition", "attachment; filename=transactions.csv");
  server.send(200, "text/csv", csv);
}

static void handleGetConfig() {
  if (!auth()) return;
  server.send(200, "application/json", config::toJson(false));
}

static void handleSetConfig() {
  if (!auth()) return;
  String oldSsid = cfg.wifiSsid, oldPass = cfg.wifiPass;
  String err;
  if (!config::fromJson(server.arg("plain"), err)) return sendErr(400, err);
  config::save();
  bool wifiChanged = cfg.wifiSsid != oldSsid || cfg.wifiPass != oldPass;
  JsonDocument d;
  d["ok"] = true;
  d["restarting"] = wifiChanged;
  sendJson(200, d);
  ui::refresh();
  if (wifiChanged) restartAt = millis() + 1500;  // reboot to join the new WiFi cleanly
}

static void handleScan() {
  if (!auth()) return;
  int n = WiFi.scanNetworks();
  JsonDocument d;
  JsonArray a = d["networks"].to<JsonArray>();
  for (int i = 0; i < n && i < 20; i++) {
    bool dup = false;
    for (JsonVariant v : a)
      if (v["ssid"] == WiFi.SSID(i)) dup = true;
    if (dup || WiFi.SSID(i).isEmpty()) continue;
    JsonObject o = a.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  sendJson(200, d);
}

static void handleCalibrate() {
  if (!auth()) return;
  ui::startCalibration();
  sendOk();
}

static void handleTestVoice() {
  if (!auth()) return;
  sendOk();
  audio::sayPaid(server.arg("amount").length() ? argAmount() : 70000);
}

// ---- gateway profiles ----------------------------------------------------------
static void handleGateways() {
  if (!auth()) return;
  server.send(200, "application/json", gateway::listJson());
}

static void handleGatewayGet() {
  if (!auth()) return;
  JsonDocument d;
  if (!gateway::load(server.arg("id"), d)) return sendErr(404, "not found");
  String s;
  serializeJsonPretty(d, s);
  server.send(200, "application/json", s);
}

static void handleGatewaySave() {
  if (!auth()) return;
  String err;
  if (!gateway::saveProfile(server.arg("plain"), err)) return sendErr(400, err);
  sendOk();
}

static void handleGatewayDelete() {
  if (!auth()) return;
  if (!gateway::deleteProfile(server.arg("id"))) return sendErr(404, "only profiles saved on the SD card can be deleted");
  sendOk();
}

static void handleGatewayTest() {
  if (!auth()) return;
  double amount = server.arg("amount").length() ? argAmount() : 1000;
  server.send(200, "application/json", payment::testGateway(amount));
}

// ---- firmware update over WiFi (upload .pio/build/cyd/firmware.bin) -------------
static void handleOtaDone() {
  if (!auth()) return;
  bool ok = Update.isFinished() && !Update.hasError();
  server.send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"update failed\"}");
  if (ok) restartAt = millis() + 1000;
}

static void handleOtaUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    if (!server.authenticate("admin", cfg.adminPass.c_str())) return;
    Serial.printf("[ota] receiving %s\n", up.filename.c_str());
    Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.isRunning()) Update.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.isRunning()) Serial.printf("[ota] %s (%u bytes)\n", Update.end(true) ? "OK" : "FAILED", up.totalSize);
  }
}

static void handleFormatSd() {
  if (!auth()) return;
  if (!storage::formatCard()) return sendErr(500, "Format failed - is a micro SD card inserted?");
  audio::installVoiceFiles();
  config::save();
  ui::refresh();
  sendOk();
}

static void handleRestart() {
  if (!auth()) return;
  sendOk();
  restartAt = millis() + 800;
}

static void handleRoot() {
  if (!auth()) return;
  server.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
}

static void handleNotFound() {
  if (server.method() == HTTP_OPTIONS) {  // CORS preflight from a web POS on another address
    server.sendHeader("Access-Control-Max-Age", "600");  // enableCORS adds Allow-Origin/Methods/Headers: *
    server.send(204);
    return;
  }
  // Captive portal: send phones that join the setup hotspot to the settings page.
  if (apRunning) {
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "Not found");
}

void begin() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char name[20];
  snprintf(name, sizeof(name), "CYD-Pay-%02X%02X", mac[4], mac[5]);
  apName = name;

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setHostname("cydpay");
  configTzTime("ICT-7", "pool.ntp.org", "time.google.com");  // Laos / Thailand UTC+7

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/sale", HTTP_POST, handleSale);
  server.on("/api/cancel", HTTP_POST, handleCancel);
  server.on("/api/confirm", HTTP_POST, handleConfirm);
  server.on("/api/paid", handlePaid);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/transactions.csv", HTTP_GET, handleCsv);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handleSetConfig);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/calibrate", HTTP_POST, handleCalibrate);
  server.on("/api/restart", HTTP_POST, handleRestart);
  server.on("/api/testvoice", HTTP_POST, handleTestVoice);
  server.on("/api/formatsd", HTTP_POST, handleFormatSd);
  server.on("/api/gateways", HTTP_GET, handleGateways);
  server.on("/api/gateway", HTTP_GET, handleGatewayGet);
  server.on("/api/gateway", HTTP_POST, handleGatewaySave);
  server.on("/api/gateway/delete", HTTP_POST, handleGatewayDelete);
  server.on("/api/gateway/test", HTTP_POST, handleGatewayTest);
  server.on("/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  server.onNotFound(handleNotFound);
  static const char* headers[] = {"X-Api-Key"};
  server.collectHeaders(headers, 1);
  server.enableCORS(true);  // lets a web POS on another address call the API (with the API key)
  server.begin();

  startStation();
}

void loop() {
  server.handleClient();
  if (apRunning) dns.processNextRequest();

  if (restartAt && (int32_t)(millis() - restartAt) > 0) ESP.restart();

  if (reconnectWanted) {
    reconnectWanted = false;
    WiFi.disconnect();
    startStation();
  }

  bool connected = WiFi.status() == WL_CONNECTED;
  switch (curMode) {
    case Mode::Connecting:
      if (connected) {
        curMode = Mode::Online;
        Serial.printf("[wifi] online: http://%s/  (or http://cydpay.local/)\n", WiFi.localIP().toString().c_str());
        MDNS.begin("cydpay");
        MDNS.addService("http", "tcp", 80);
        stopAP();
        ui::refresh();
      } else if (millis() - connectStart > CONNECT_TIMEOUT_MS) {
        // Stop the station from channel-hopping (that would kick phones off the hotspot)
        Serial.println("[wifi] cannot connect - opening setup hotspot");
        WiFi.disconnect();
        curMode = Mode::SetupAP;
        connectStart = millis();
        startAP();
        ui::refresh();
      }
      break;
    case Mode::SetupAP:
      // Retry the saved WiFi every 2 min, but only while nobody is using the hotspot
      if (cfg.wifiSsid.length() && millis() - connectStart > 120000 && WiFi.softAPgetStationNum() == 0) {
        startStation();
      }
      break;
    case Mode::Online:
      if (!connected) {
        curMode = Mode::Connecting;
        connectStart = millis();
        ui::refresh();
      }
      break;
    default:
      break;
  }
}

}  // namespace net
