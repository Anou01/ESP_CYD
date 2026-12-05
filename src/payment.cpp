#include "payment.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "config.h"
#include "gateway.h"
#include "promptpay.h"
#include "realtime.h"
#include "storage.h"

namespace payment {

static Sale sale;
static SemaphoreHandle_t mtx;
static uint32_t lastPoll = 0;
static uint32_t graceUntil = 0;     // keep checking for late payments until this time
static uint32_t checkingSince = 0;
static uint8_t errStreak = 0;       // consecutive failed status polls (worker task only)
static const uint32_t GRACE_MS = 90000;
static const uint32_t FINAL_CHECK_MAX_MS = 15000;

struct Lock {
  Lock() { xSemaphoreTakeRecursive(mtx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(mtx); }
};

Sale current() {
  Lock l;
  return sale;
}

const char* statusName(Status s) {
  switch (s) {
    case Status::Creating: return "creating";
    case Status::Pending: return "pending";
    case Status::Checking: return "checking";
    case Status::Paid: return "paid";
    case Status::Cancelled: return "cancelled";
    case Status::Expired: return "expired";
    case Status::Failed: return "failed";
    default: return "idle";
  }
}

static bool terminal(Status s) {
  return s == Status::Paid || s == Status::Cancelled || s == Status::Expired || s == Status::Failed;
}

static void setStatus(Status s, const String& method = "") {
  sale.status = s;
  if (method.length()) sale.method = method;
  sale.version++;
}

bool ready() {
  if (gateway::isStatic(cfg.gateway)) return emv::isValid(cfg.qrTemplate.c_str());
  JsonDocument p;
  return gateway::load(cfg.gateway, p) && cfg.gatewayKey.length() > 0;
}

uint32_t secondsLeft() {
  Lock l;
  if (sale.status != Status::Pending) return 0;
  uint32_t el = (millis() - sale.startMs) / 1000;
  return el >= cfg.qrTimeoutSec ? 0 : cfg.qrTimeoutSec - el;
}

bool start(double amount, String& err, const String& order) {
  if (currencyDecimals() == 0) amount = round(amount);
  if (amount <= 0 || amount > 999999999) {
    err = "Invalid amount";
    return false;
  }
  if (!ready()) {
    err = "Payment not set up";
    return false;
  }
  bool isStatic = gateway::isStatic(cfg.gateway);
  char ref[12];
  snprintf(ref, sizeof(ref), "%06lu", (unsigned long)storage::nextSeq());

  Lock l;
  if (sale.status == Status::Pending || sale.status == Status::Creating) setStatus(Status::Cancelled, "replaced");
  uint32_t ver = sale.version;
  sale = Sale();
  sale.version = ver;
  sale.ref = ref;
  sale.order = order.substring(0, 40);
  sale.amount = amount;
  sale.autoConfirm = !isStatic && gateway::hasStatusCheck(cfg.gateway);
  graceUntil = 0;
  if (isStatic) {  // no network needed: shop's bank QR + amount
    sale.qr = emv::withAmount(cfg.qrTemplate.c_str(), amount, currencyDecimals()).c_str();
    sale.startMs = millis();
    setStatus(Status::Pending);
  } else {
    setStatus(Status::Creating);  // the worker task calls the gateway
  }
  Serial.printf("[pay] new sale %s %.2f via %s\n", ref, amount, cfg.gateway.c_str());
  return true;
}

void cancel() {
  Lock l;
  if (sale.status == Status::Pending || sale.status == Status::Creating || sale.status == Status::Checking) {
    bool hadQr = sale.status != Status::Creating;
    setStatus(Status::Cancelled, "owner");
    // customer may have paid just before the owner pressed cancel
    if (hadQr && sale.autoConfirm && sale.gatewayId.length()) graceUntil = millis() + GRACE_MS;
  }
}

bool markPaid(const String& method, const String& ref, double amount) {
  Lock l;
  bool open = sale.status == Status::Pending || sale.status == Status::Checking;
  bool inGrace = (sale.status == Status::Expired || sale.status == Status::Cancelled) &&
                 (int32_t)(graceUntil - millis()) > 0;
  if (!open && !inGrace) return false;
  if (ref.length() && ref != sale.ref && ref != sale.gatewayId) return false;
  if (amount >= 0 && fabs(amount - sale.amount) > 0.005) return false;
  sale.late = inGrace;
  graceUntil = 0;
  setStatus(Status::Paid, inGrace ? "late-" + method : method);
  return true;
}

// ---------------------------------------------------------------- worker task
static void worker(void*) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(100));
    Sale s = current();

    if (s.status == Status::Creating) {
      JsonDocument prof;
      gateway::CreateResult r;
      if (!gateway::load(cfg.gateway, prof)) r.error = "Gateway profile not found";
      else r = gateway::create(prof, s.amount, s.ref);
      if (!r.ok && r.error.startsWith("HTTP -")) {  // TLS/connection hiccup (e.g. memory): retry once
        vTaskDelay(pdMS_TO_TICKS(1500));
        if (current().status == Status::Creating) r = gateway::create(prof, s.amount, s.ref);
      }
      Lock l;
      if (sale.ref != s.ref || sale.status != Status::Creating) continue;  // cancelled meanwhile
      if (r.ok) {
        sale.qr = r.qr;
        sale.gatewayId = r.id;
        sale.startMs = millis();
        lastPoll = millis();
        errStreak = 0;
        setStatus(Status::Pending);
      } else {
        sale.error = r.error;
        setStatus(Status::Failed, "gateway");
      }
      continue;
    }

    bool grace = (s.status == Status::Expired || s.status == Status::Cancelled) &&
                 (int32_t)(graceUntil - millis()) > 0;
    bool active = s.status == Status::Pending || s.status == Status::Checking || grace;
    if (!active || !s.autoConfirm || s.gatewayId.isEmpty()) continue;

    JsonDocument prof;
    if (!gateway::load(cfg.gateway, prof)) continue;
    uint32_t every = gateway::pollEveryMs(prof);
    if (grace) every = max<uint32_t>(every, 5000);
    // the push channel already reports payments instantly: polling is only the backup then
    if (realtime::connected()) every = max<uint32_t>(every, 10000);
    // gateway errors (403/429/5xx, no internet): back off 2x per error, so we never hammer it
    every <<= min<uint8_t>(errStreak, 3);
    if (s.status != Status::Checking && millis() - lastPoll < every) continue;
    lastPoll = millis();

    String raw;
    gateway::Poll p = gateway::status(prof, s.gatewayId, raw);
    errStreak = p == gateway::Poll::Error ? min<uint8_t>(errStreak + 1, 10) : 0;
    Lock l;
    if (sale.ref != s.ref) continue;
    if (p == gateway::Poll::Paid) {
      bool late = sale.status == Status::Expired || sale.status == Status::Cancelled;
      sale.late = late;
      graceUntil = 0;
      if (sale.status != Status::Paid) setStatus(Status::Paid, late ? "late" : "gateway");
    } else if (sale.status == Status::Checking && p != gateway::Poll::Error) {
      // final check after the countdown: not paid -> expired, keep watching a little longer
      setStatus(p == gateway::Poll::Failed ? Status::Failed : Status::Expired, "timeout");
      graceUntil = millis() + GRACE_MS;
    } else if (sale.status == Status::Pending && p == gateway::Poll::Expired) {
      setStatus(Status::Expired, "gateway");
      graceUntil = millis() + GRACE_MS;
    } else if (sale.status == Status::Pending && p == gateway::Poll::Failed) {
      sale.error = "Payment failed";
      setStatus(Status::Failed, "gateway");
    }
  }
}

void begin() {
  mtx = xSemaphoreCreateRecursiveMutex();
  // HTTPS needs a big stack; core 0 keeps the UI loop (core 1) smooth
  xTaskCreatePinnedToCore(worker, "payment", 12288, nullptr, 1, nullptr, 0);
}

// ---------------------------------------------------------------- POS notification
// POST {"event":"sale",...} to cfg.notifyUrl when a sale ends. Runs in its own short-lived
// task so a slow POS server never freezes the screen. Header X-Api-Key = our API key, so
// the receiver can check the message really comes from this device.
static void notifyTask(void* arg) {
  String* body = (String*)arg;
  String url = cfg.notifyUrl;
  WiFiClientSecure secure;
  WiFiClient plain;
  secure.setInsecure();
  HTTPClient http;
  http.setTimeout(8000);
  int code = -1;
  if (url.startsWith("https") ? http.begin(secure, url) : http.begin(plain, url)) {
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-Api-Key", cfg.apiToken);
    code = http.POST(*body);
    http.end();
  }
  Serial.printf("[notify] POST %s -> %d\n", url.c_str(), code);
  delete body;
  vTaskDelete(nullptr);
}

static void notifyPos(const Sale& s, const TxRecord& r) {
  if (cfg.notifyUrl.isEmpty() || WiFi.status() != WL_CONNECTED) return;
  JsonDocument d;
  d["event"] = "sale";
  d["status"] = r.status;
  d["ref"] = s.ref;
  d["order"] = s.order;
  d["amount"] = s.amount;
  d["currency"] = cfg.currency;
  d["method"] = s.method;
  d["late"] = s.late;
  d["gateway"] = cfg.gateway;
  d["gatewayId"] = s.gatewayId;
  d["error"] = s.error;
  d["time"] = r.time;
  String* body = new String();
  serializeJson(d, *body);
  if (xTaskCreate(notifyTask, "notify", 12288, body, 1, nullptr) != pdPASS) delete body;
}

// ---------------------------------------------------------------- main-loop side
void loop() {
  static String loggedKey;
  Sale s = current();

  // countdown finished
  if (s.status == Status::Pending && secondsLeft() == 0) {
    Lock l;
    if (sale.status == Status::Pending) {
      if (sale.autoConfirm && sale.gatewayId.length()) {
        setStatus(Status::Checking);  // one last check with the gateway before giving up
        checkingSince = millis();
      } else {
        setStatus(Status::Expired, "timeout");
        graceUntil = millis() + GRACE_MS;  // /api/paid can still confirm a late payment
      }
    }
  }
  if (s.status == Status::Checking && millis() - checkingSince > FINAL_CHECK_MAX_MS) {
    Lock l;  // gateway unreachable: give up, but keep watching in the background
    if (sale.status == Status::Checking) {
      setStatus(Status::Expired, "timeout");
      graceUntil = millis() + GRACE_MS;
    }
  }

  // log every final state once (a late payment logs a second line)
  if (terminal(s.status) && s.ref.length()) {
    String key = s.ref + statusName(s.status);
    if (key != loggedKey) {
      loggedKey = key;
      TxRecord r;
      r.time = storage::nowString();
      r.ref = s.ref;
      r.amount = s.amount;
      r.status = statusName(s.status);
      r.method = s.method;
      storage::logTx(r);
      if (s.status == Status::Paid) storage::addToToday(s.amount);
      notifyPos(s, r);
      Serial.printf("[pay] %s %s %.0f (%s)%s\n", s.ref.c_str(), r.status.c_str(), s.amount, s.method.c_str(),
                    s.error.length() ? (" - " + s.error).c_str() : "");
    }
  }
}

String testGateway(double amount) {
  JsonDocument prof, out;
  if (!gateway::load(cfg.gateway, prof)) return "{\"ok\":false,\"error\":\"profile not found\"}";
  if (prof["type"] == "static") {
    out["ok"] = emv::isValid(cfg.qrTemplate.c_str());
    out["note"] = "static bank QR - no gateway to test";
  } else {
    gateway::CreateResult r = gateway::create(prof, amount, "TEST" + String(millis() % 100000));
    out["ok"] = r.ok;
    out["error"] = r.error;
    out["createReply"] = r.raw.substring(0, 600);
    out["transactionId"] = r.id;
    if (r.ok && prof["status"]["url"].is<const char*>()) {
      String raw;
      gateway::Poll p = gateway::status(prof, r.id, raw);
      const char* names[] = {"pending", "paid", "expired", "failed", "error"};
      out["statusResult"] = names[(int)p];
      out["statusReply"] = raw.substring(0, 600);
    }
  }
  String s;
  serializeJson(out, s);
  return s;
}

}  // namespace payment
