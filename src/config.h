#pragma once
#include <Arduino.h>

// All owner-editable settings. Stored as JSON on the SD card (/config.json)
// and mirrored into flash (NVS) so the device still works without a card.
struct Config {
  String shopName = "My Shop";
  String currency = "LAK";            // "LAK" (kip, no decimals) or "THB"
  String quickAmounts = "10000,20000,50000";

  // Payment: which gateway profile to use (built-in or /gateways/*.json on SD)
  String gateway = "phajay-sandbox";
  String gatewayKey;                  // secret key for the profile ({key})
  String gatewayExtra = "bcel";       // extra value for the profile ({extra}), e.g. bank code
  String qrTemplate;                  // "bank-qr" profile: text of the shop's static bank QR
  String accountName;                 // optional name under the QR

  String wifiSsid;
  String wifiPass;
  String adminPass = "1234";          // web page login: user "admin"
  String apiToken;                    // API key for other systems (POS, apps): X-Api-Key header / ?token=
  String notifyUrl;                   // optional: POST sale results here (POS webhook)

  uint16_t qrTimeoutSec = 180;
  bool allowManualConfirm = true;     // "hold = paid" button (only for profiles without auto-confirm)
  bool sound = true;
  bool voice = true;                  // speak the amount
  String voicePack = "my";            // /voice/<pack>/ on SD: "my" (owner's voice) or "ai"
  uint8_t volume = 80;                // 0-100
};

extern Config cfg;

inline int currencyDecimals() { return cfg.currency == "THB" ? 2 : 0; }

namespace config {
void load();                       // SD -> NVS fallback -> defaults
bool save();                       // writes both SD and NVS
String toJson(bool includeSecrets);
bool fromJson(const String& json, String& err);  // partial update allowed
}
