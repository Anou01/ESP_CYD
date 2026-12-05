#include "realtime.h"

#include <ArduinoJson.h>
#include <SocketIOclient.h>
#include <WiFi.h>

#include "config.h"
#include "gateway.h"
#include "payment.h"

namespace realtime {

static SocketIOclient io;
static volatile bool isUp = false;
static String eventName;  // filled "event" of the active profile
static String idPath, amountPath;
static bool matchAmount = false;      // profile "matchAmount": true -> events without an id match by amount
static volatile uint32_t othersSeen;  // events for other merchants (ignored)
static String lastRaw;
static SemaphoreHandle_t mtx;

bool connected() { return isUp; }

String lastEvent() {
  xSemaphoreTake(mtx, portMAX_DELAY);
  String s = lastRaw;
  xSemaphoreGive(mtx);
  return s;
}

static String text(JsonVariantConst v) {
  if (v.isNull()) return "";
  if (v.is<const char*>()) return v.as<const char*>();
  return gateway::jsonText(v);
}

// Some gateways only send the event when paid, others send status changes:
// accept events without a status, or with a status that means "paid".
static bool looksPaid(JsonVariantConst data) {
  String st = text(data["status"]);
  if (st.isEmpty()) st = text(data["data"]["status"]);
  if (st.isEmpty()) return true;
  st.toUpperCase();
  return st.indexOf("COMPLET") >= 0 || st.indexOf("SUCCESS") >= 0 || st.indexOf("PAID") >= 0;
}

static void onEvent(JsonVariantConst data) {
  String id = idPath.length() ? text(gateway::path(data, idPath)) : "";
  JsonVariantConst a = amountPath.length() ? gateway::path(data, amountPath) : JsonVariantConst();
  double amount = a.isNull() ? -1 : a.is<const char*>() ? String(a.as<const char*>()).toDouble() : a.as<double>();
  if (!looksPaid(data)) {
    Serial.println("[rt] event is not a completed payment - ignored");
    return;
  }
  payment::Sale s = payment::current();
  // Only the gateway's transaction id is trusted. Matching by amount is off unless the
  // profile asks for it: a payment for someone else with the same amount must never count.
  bool ok = false;
  if (id.length()) ok = payment::markPaid("push", id, -1);
  else if (matchAmount && amount > 0) ok = payment::markPaid("push", "", amount);
  Serial.printf("[rt] payment id=%s amount=%.0f -> %s (open sale %s / %s)\n", id.c_str(), amount,
                ok ? "MARKED PAID" : "no matching sale", s.ref.c_str(), s.gatewayId.c_str());
}

static void handler(socketIOmessageType_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case sIOtype_CONNECT:
      // Socket.IO v4: the client has to join the default namespace itself
      io.send(sIOtype_CONNECT, "/");
      isUp = true;
      Serial.println("[rt] connected");
      break;
    case sIOtype_DISCONNECT:
      if (isUp) Serial.println("[rt] disconnected");
      isUp = false;
      break;
    case sIOtype_EVENT: {
      // PhaJay sends every merchant's events to every client. Events that are not ours are
      // dropped here without being logged or stored: they carry other people's data.
      JsonDocument d;  // ["eventName", data]
      if (deserializeJson(d, (const char*)payload, length)) return;
      if (d[0].as<String>() != eventName) {
        othersSeen++;
        return;
      }
      String raw((const char*)payload, length);
      int cut = raw.indexOf(',');  // drop the event name: it contains the secret key
      xSemaphoreTake(mtx, portMAX_DELAY);
      lastRaw = raw.substring(cut + 1, cut + 1 + 600);
      xSemaphoreGive(mtx);
      Serial.printf("[rt] our event: %.300s\n", lastRaw.c_str());
      JsonVariantConst data = d[1];
      JsonDocument inner;  // some servers send the data as a JSON string
      if (data.is<const char*>() && !deserializeJson(inner, data.as<const char*>())) data = inner.as<JsonVariantConst>();
      onEvent(data);
    } break;
    default:
      break;
  }
}

// host + path from "https://host[:port]/path"
static bool parseUrl(const String& url, String& host, uint16_t& port, bool& ssl) {
  ssl = url.startsWith("https://") || url.startsWith("wss://");
  int start = url.indexOf("://");
  if (start < 0) return false;
  start += 3;
  int slash = url.indexOf('/', start);
  String hp = url.substring(start, slash < 0 ? url.length() : slash);
  int colon = hp.indexOf(':');
  host = colon < 0 ? hp : hp.substring(0, colon);
  port = colon < 0 ? (ssl ? 443 : 80) : hp.substring(colon + 1).toInt();
  return host.length() > 0;
}

static void task(void*) {
  String active;  // what we are connected for: url|event
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20));
    static uint32_t lastCheck = 0;
    if (millis() - lastCheck > 3000) {  // config / WiFi may change at any time
      lastCheck = millis();
      String want;
      JsonDocument prof;
      String url, ev;
      if (WiFi.status() == WL_CONNECTED && cfg.gatewayKey.length() && gateway::load(cfg.gateway, prof) &&
          prof["realtime"]["url"].is<const char*>()) {
        url = prof["realtime"]["url"].as<String>();
        ev = gateway::fill(prof["realtime"]["event"] | "", 0, "", "");
        idPath = prof["realtime"]["id"] | "";
        amountPath = prof["realtime"]["amount"] | "";
        matchAmount = prof["realtime"]["matchAmount"] | false;
        want = url + "|" + ev;
      }
      if (want != active) {
        if (active.length()) {
          io.disconnect();
          isUp = false;
          Serial.println("[rt] stopped");
        }
        active = want;
        if (active.length()) {
          String host;
          uint16_t port;
          bool ssl;
          if (parseUrl(url, host, port, ssl)) {
            eventName = ev;
            Serial.printf("[rt] connecting to %s:%u\n", host.c_str(), port);
            if (ssl) io.beginSSL(host.c_str(), port, "/socket.io/?EIO=4");
            else io.begin(host.c_str(), port, "/socket.io/?EIO=4");
            io.setReconnectInterval(10000);
          } else {
            Serial.println("[rt] bad realtime url");
            active = "";
          }
        }
      }
    }
    if (active.length()) io.loop();
  }
}

void begin() {
  mtx = xSemaphoreCreateMutex();
  io.onEvent(handler);
  // TLS needs a big stack; core 0, next to the payment worker
  xTaskCreatePinnedToCore(task, "realtime", 10240, nullptr, 1, nullptr, 0);
}

}  // namespace realtime
