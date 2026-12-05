#pragma once
// Payment gateway "profiles": a JSON description of how to talk to a gateway, so the
// owner can switch gateway (PhaJay, Stripe, a bank API, own server...) without code changes.
//
// Built-in profiles live in gateway.cpp; extra/override profiles are /gateways/*.json on
// the SD card (or added from the web page). Profile format:
//
// {
//   "id": "phajay-sandbox", "name": "PhaJay (Sandbox)",
//   "type": "http",                      // "http" = gateway API, "static" = shop bank QR, confirm by hand
//   "fields": {"key": {"label": "Secret key"}, "extra": {"label": "Bank", "default": "bcel"}},
//   "create": {
//     "method": "POST", "url": "https://.../generate-{extra}-qr",
//     "headers": {"secretKey": "{key}", "Content-Type": "application/json"},
//     "body": "{\"amount\":{amount},\"description\":\"{desc}\",\"orderNo\":\"{ref}\"}",
//     "qr": "qrCode", "id": "transactionId", "error": "message"
//   },
//   "status": {
//     "method": "GET", "url": "https://.../status/{id}", "headers": {...}, "every": 3,
//     "paid":    {"path": "data.isPaid", "is": true},
//     "expired": {"path": "data.status", "is": "EXPIRED"},
//     "failed":  {"path": "data.status", "is": ["FAILED", "REFUNDED"]},
//     "pending": {"path": "message", "is": "NOT_FOUND"}   // optional: error replies meaning "not paid yet"
//   },
//   "realtime": {                         // optional: Socket.IO v4 push (works behind NAT)
//     "url": "https://host", "event": "join::{key}",   // event the server emits on payment
//     "id": "transactionId", "amount": "txnAmount"      // paths in the event data
//   }
// }
// Placeholders: {amount} {amount_minor} {currency} {currency_lc} {ref} {desc} {key}
//               {key_b64} {extra} {id}.  JSON paths use dots: "data.items.0.status".
#include <Arduino.h>
#include <ArduinoJson.h>

namespace gateway {

void begin();                                   // loads built-in + SD profiles
String listJson();                              // [{id,name,type,fields,source}] for the web page
bool load(const String& id, JsonDocument& out);  // profile by id (SD overrides built-in)
bool isStatic(const String& id);                // no API: QR from cfg.qrTemplate, confirm manually
bool hasStatusCheck(const String& id);
bool saveProfile(const String& json, String& err);  // writes /gateways/<id>.json
bool deleteProfile(const String& id);

struct CreateResult {
  bool ok = false;
  String qr, id, error, raw;
};
enum class Poll { Pending, Paid, Expired, Failed, Error };

// Blocking HTTPS calls - run them from the payment worker task, not the UI loop.
CreateResult create(const JsonDocument& prof, double amount, const String& ref);
Poll status(const JsonDocument& prof, const String& id, String& raw);
uint32_t pollEveryMs(const JsonDocument& prof);

// exposed for unit tests / other modules
String fill(const String& tpl, double amount, const String& ref, const String& id);
JsonVariantConst path(JsonVariantConst v, const String& p);  // "data.items.0.id"
String jsonText(JsonVariantConst v);                         // value as text ("" if missing)
}  // namespace gateway
