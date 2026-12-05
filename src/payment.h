#pragma once
#include <Arduino.h>

// Sale lifecycle. Network calls run in a background task so the UI never freezes.
//
//   Idle -> Creating -> Pending -(timeout)-> Checking -> Expired
//                         |                     |
//                         +-> Paid <------------+   (also "late": paid shortly after
//                         +-> Cancelled / Failed      timeout/cancel is still detected)
namespace payment {

enum class Status { Idle, Creating, Pending, Checking, Paid, Cancelled, Expired, Failed };

struct Sale {
  String ref;            // our order number "000123"
  String order;          // order number from another system (POS), optional
  double amount = 0;
  String qr;             // EMV payload to render
  String gatewayId;      // transaction id at the gateway
  Status status = Status::Idle;
  uint32_t startMs = 0;  // when the QR was shown
  String method;         // how it was confirmed: gateway / manual / web / api / late
  String error;
  bool late = false;     // paid after timeout/cancel
  bool autoConfirm = false;  // gateway reports payments by itself
  uint32_t version = 0;  // bumps on every change
};

void begin();
Sale current();        // thread-safe copy
bool ready();          // gateway / bank QR configured
bool start(double amount, String& err, const String& order = "");  // order: POS order number (optional)
void cancel();
// Mark paid by hand or by API. If ref/amount are given they must match.
bool markPaid(const String& method, const String& ref = "", double amount = -1);
void loop();           // timeout handling + logging (call from the main loop)
uint32_t secondsLeft();
const char* statusName(Status s);

// Test the configured gateway: creates a small QR and checks its status once.
String testGateway(double amount);

}  // namespace payment
