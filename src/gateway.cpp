#include "gateway.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <mbedtls/base64.h>

#include "config.h"
#include "storage.h"

namespace gateway {

// ---------------------------------------------------------------- built-in profiles
// PhaJay docs: https://payment-doc.phajay.co/v1
//  - generate QR:  POST /v1/api/payment/generate-<bank>-qr   header secretKey
//                  sandbox: /v1/api/test/payment/generate-<bank>-qr
//  - status:       GET /v1/api/payment/check-transaction/status/<transactionId>  Basic base64(key)
//                  -> data.isPaid / data.status (WAITING, EXPIRED, PAYMENT_COMPLETED, ...)
static const char* BUILTIN[] = {
    R"JSON({"id":"phajay-sandbox","name":"PhaJay - Sandbox (ທົດລອງ)","type":"http",
 "fields":{"key":{"label":"Secret key (test key)"},"extra":{"label":"ທະນາຄານ / Bank (bcel, jdb, ldb, ib, stb)","default":"bcel"}},
 "create":{"method":"POST","url":"https://payment-gateway.phajay.co/v1/api/test/payment/generate-{extra}-qr",
  "headers":{"secretKey":"{key}","Content-Type":"application/json"},
  "body":"{\"amount\":{amount},\"description\":\"{desc}\",\"orderNo\":\"{ref}\"}",
  "qr":"qrCode","id":"transactionId","error":"message"},
 "status":{"method":"GET","url":"https://payment-gateway.phajay.co/v1/api/payment/check-transaction/status/{id}",
  "headers":{"Authorization":"Basic {key_b64}"},"every":3,
  "paid":{"path":"data.isPaid","is":true},
  "expired":{"path":"data.status","is":"EXPIRED"},
  "failed":{"path":"data.status","is":["REFUNDED","DISPUTED"]},
  "pending":{"path":"message","is":"PAYMENT_NOT_FOUND"}},
 "realtime":{"url":"https://payment-gateway.phajay.co","event":"join::{key}","id":"transactionId","amount":"txnAmount"}})JSON",

    R"JSON({"id":"phajay","name":"PhaJay - Production (ໃຊ້ງານຈິງ)","type":"http",
 "fields":{"key":{"label":"Secret key"},"extra":{"label":"ທະນາຄານ / Bank (bcel, jdb, ldb, ib, stb)","default":"bcel"}},
 "create":{"method":"POST","url":"https://payment-gateway.phajay.co/v1/api/payment/generate-{extra}-qr",
  "headers":{"secretKey":"{key}","Content-Type":"application/json"},
  "body":"{\"amount\":{amount},\"description\":\"{desc}\",\"orderNo\":\"{ref}\"}",
  "qr":"qrCode","id":"transactionId","error":"message"},
 "status":{"method":"GET","url":"https://payment-gateway.phajay.co/v1/api/payment/check-transaction/status/{id}",
  "headers":{"Authorization":"Basic {key_b64}"},"every":3,
  "paid":{"path":"data.isPaid","is":true},
  "expired":{"path":"data.status","is":"EXPIRED"},
  "failed":{"path":"data.status","is":["REFUNDED","DISPUTED"]},
  "pending":{"path":"message","is":"PAYMENT_NOT_FOUND"}},
 "realtime":{"url":"https://payment-gateway.phajay.co","event":"join::{key}","id":"transactionId","amount":"txnAmount"}})JSON",

    R"JSON({"id":"bank-qr","name":"QR ຂອງຮ້ານ (ບໍ່ມີ gateway, ຢືນຢັນເອງ)","type":"static","fields":{}})JSON",
};

static bool fromBuiltin(const String& id, JsonDocument& out) {
  for (const char* p : BUILTIN) {
    JsonDocument d;
    if (deserializeJson(d, p)) {
      Serial.println("[gw] BUG: built-in profile JSON invalid");
      continue;
    }
    if (d["id"] == id) {
      out = d;
      return true;
    }
  }
  return false;
}

static String sdPath(const String& id) { return "/gateways/" + id + ".json"; }

static bool validId(const String& id) {
  if (id.isEmpty() || id.length() > 40) return false;
  for (char c : id)
    if (!isalnum(c) && c != '-' && c != '_') return false;
  return true;
}

void begin() {
  // nothing cached: profiles are small, read on demand so SD edits apply immediately
}

bool load(const String& id, JsonDocument& out) {
  if (validId(id)) {
    String s = storage::readFile(sdPath(id).c_str());
    if (s.length() && !deserializeJson(out, s)) return true;
  }
  return fromBuiltin(id, out);
}

bool isStatic(const String& id) {
  JsonDocument d;
  return load(id, d) && d["type"] == "static";
}

bool hasStatusCheck(const String& id) {
  JsonDocument d;
  return load(id, d) && d["status"]["url"].is<const char*>();
}

String listJson() {
  JsonDocument out;
  JsonArray a = out.to<JsonArray>();
  auto add = [&](JsonDocument& d, const char* source) {
    for (JsonVariant v : a)
      if (v["id"] == d["id"]) {  // SD overrides built-in with the same id
        v["source"] = "sd+builtin";
        return;
      }
    JsonObject o = a.add<JsonObject>();
    o["id"] = d["id"];
    o["name"] = d["name"];
    o["type"] = d["type"];
    o["fields"] = d["fields"];
    o["source"] = source;
  };
  for (const String& path : storage::listDir("/gateways", ".json")) {
    JsonDocument d;
    if (!deserializeJson(d, storage::readFile(path.c_str())) && d["id"].is<const char*>()) add(d, "sd");
  }
  for (const char* p : BUILTIN) {
    JsonDocument d;
    if (!deserializeJson(d, p)) add(d, "builtin");
  }
  String s;
  serializeJson(out, s);
  return s;
}

bool saveProfile(const String& json, String& err) {
  JsonDocument d;
  if (DeserializationError e = deserializeJson(d, json)) {
    err = String("JSON error: ") + e.c_str();
    return false;
  }
  String id = d["id"] | "";
  if (!validId(id)) {
    err = "\"id\" must be letters, digits, - or _";
    return false;
  }
  if (d["type"] != "static" && !d["create"]["url"].is<const char*>()) {
    err = "missing create.url";
    return false;
  }
  if (!storage::sdOk()) {
    err = "SD card not ready";
    return false;
  }
  String pretty;
  serializeJsonPretty(d, pretty);
  return storage::writeFile(sdPath(id).c_str(), pretty) || (err = "write failed", false);
}

bool deleteProfile(const String& id) { return validId(id) && storage::removeFile(sdPath(id).c_str()); }

// ---------------------------------------------------------------- templating
static String b64(const String& s) {
  unsigned char out[256];
  size_t n = 0;
  if (mbedtls_base64_encode(out, sizeof(out) - 1, &n, (const unsigned char*)s.c_str(), s.length())) return "";
  out[n] = 0;
  return String((char*)out);
}

String fill(const String& tpl, double amount, const String& ref, const String& id) {
  String s = tpl;
  char amt[24], minor[24];
  snprintf(amt, sizeof(amt), currencyDecimals() ? "%.2f" : "%.0f", amount);
  snprintf(minor, sizeof(minor), "%.0f", amount * 100);
  String cur = cfg.currency;
  String curLc = cur;
  curLc.toLowerCase();
  s.replace("{amount_minor}", minor);
  s.replace("{amount}", amt);
  s.replace("{currency_lc}", curLc);
  s.replace("{currency}", cur);
  s.replace("{ref}", ref);
  s.replace("{desc}", "Order " + ref);  // ASCII only: BCEL rejects Lao/Thai descriptions
  s.replace("{key_b64}", b64(cfg.gatewayKey));
  s.replace("{key}", cfg.gatewayKey);
  s.replace("{extra}", cfg.gatewayExtra);
  s.replace("{id}", id);
  return s;
}

JsonVariantConst path(JsonVariantConst v, const String& p) {
  int start = 0;
  while (start <= (int)p.length() && !v.isNull()) {
    int dot = p.indexOf('.', start);
    String key = p.substring(start, dot < 0 ? p.length() : dot);
    if (key.length()) {
      bool numeric = true;
      for (char c : key) numeric &= isdigit(c);
      v = (numeric && v.is<JsonArrayConst>()) ? v[key.toInt()] : v[key];
    }
    if (dot < 0) break;
    start = dot + 1;
  }
  return v;
}

String jsonText(JsonVariantConst v) {
  String s;
  serializeJson(v, s);
  return s;
}

// rule = {"path":"data.status","is":"EXPIRED"} or "is":[...]
static bool matches(JsonVariantConst doc, JsonVariantConst rule) {
  if (!rule["path"].is<const char*>()) return false;
  String got = jsonText(path(doc, rule["path"].as<String>()));
  JsonVariantConst want = rule["is"];
  if (want.is<JsonArrayConst>()) {
    for (JsonVariantConst w : want.as<JsonArrayConst>())
      if (jsonText(w) == got) return true;
    return false;
  }
  return jsonText(want) == got;
}

// ---------------------------------------------------------------- HTTP
static int request(JsonVariantConst spec, double amount, const String& ref, const String& id, String& resp) {
  if (WiFi.status() != WL_CONNECTED) {
    resp = "No WiFi";
    return -100;
  }
  String url = fill(spec["url"] | "", amount, ref, id);
  String method = spec["method"] | "GET";
  WiFiClientSecure secure;
  WiFiClient plain;
  secure.setInsecure();  // TODO pin the gateway's CA certificate for production use
  HTTPClient http;
  http.setTimeout(12000);
  http.setConnectTimeout(8000);
  if (!(url.startsWith("https") ? http.begin(secure, url) : http.begin(plain, url))) {
    resp = "Bad URL";
    return -101;
  }
  for (JsonPairConst kv : spec["headers"].as<JsonObjectConst>())
    http.addHeader(kv.key().c_str(), fill(kv.value().as<String>(), amount, ref, id));
  String body = fill(spec["body"] | "", amount, ref, id);
  int code = method == "POST" ? http.POST(body) : method == "PUT" ? http.PUT(body) : http.GET();
  resp = code > 0 ? http.getString() : http.errorToString(code);
  http.end();
  return code;
}

CreateResult create(const JsonDocument& prof, double amount, const String& ref) {
  CreateResult r;
  JsonVariantConst spec = prof["create"];
  int code = request(spec, amount, ref, "", r.raw);
  Serial.printf("[gw] create HTTP %d: %.300s\n", code, r.raw.c_str());
  JsonDocument d;
  bool json = !deserializeJson(d, r.raw);
  if (code < 200 || code >= 300 || !json) {
    String msg = json ? path(d, spec["error"] | "message").as<String>() : "";
    r.error = code == -100 ? "No WiFi / internet" : "HTTP " + String(code) + (msg.length() && msg != "null" ? ": " + msg : "");
    return r;
  }
  r.qr = path(d, spec["qr"] | "qr").as<String>();
  r.id = path(d, spec["id"] | "id").as<String>();
  if (r.qr.isEmpty() || r.qr == "null") {
    String msg = path(d, spec["error"] | "message").as<String>();
    r.error = "No QR in reply" + (msg.length() && msg != "null" ? ": " + msg : String(""));
    return r;
  }
  r.ok = true;
  return r;
}

Poll status(const JsonDocument& prof, const String& id, String& raw) {
  JsonVariantConst spec = prof["status"];
  if (!spec["url"].is<const char*>()) return Poll::Pending;
  int code = request(spec, 0, "", id, raw);
  JsonDocument d;
  bool json = !deserializeJson(d, raw);
  static String lastLog;  // log each different reply once (shows what the gateway says over time)
  String log = String(code) + raw.substring(0, 200);
  if (log != lastLog) {
    lastLog = log;
    Serial.printf("[gw] status HTTP %d: %.200s\n", code, raw.c_str());
  }
  // "pending" rule: replies that mean "not paid yet" even with an error code
  // (PhaJay answers 404 PAYMENT_NOT_FOUND until a sandbox payment exists)
  if (json && matches(d, spec["pending"])) return Poll::Pending;
  if (code < 200 || code >= 300 || !json) return Poll::Error;
  if (matches(d, spec["paid"])) return Poll::Paid;
  if (matches(d, spec["expired"])) return Poll::Expired;
  if (matches(d, spec["failed"])) return Poll::Failed;
  return Poll::Pending;
}

uint32_t pollEveryMs(const JsonDocument& prof) {
  int s = prof["status"]["every"] | 3;
  return (uint32_t)constrain(s, 1, 60) * 1000;
}

}  // namespace gateway
