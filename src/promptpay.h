#pragma once
// Thai PromptPay QR payload builder (EMVCo merchant-presented QR, BOT spec).
// Pure C++ (no Arduino deps) so it can be unit-tested on a PC.
#include <cstddef>
#include <cstdint>
#include <string>

namespace promptpay {

// target: phone number (10 digits, e.g. 0812345678), national/tax ID (13 digits)
//         or e-wallet ID (15 digits). Dashes/spaces are ignored.
// amount: > 0 for a fixed-amount (dynamic) QR, <= 0 for "customer types amount" (static) QR.
// Returns empty string if the target is invalid.
std::string buildPayload(const std::string& target, double amount);

// true if target looks like a valid PromptPay ID (10, 13 or 15 digits)
bool isValidTarget(const std::string& target);

uint16_t crc16(const char* data, size_t len);

}  // namespace promptpay

namespace emv {
// Takes the text of a shop's static bank QR (any EMVCo QR: LaoQR / BCEL OnePay,
// PromptPay, ...) and returns a dynamic QR with the amount filled in.
// decimals: 0 for LAK, 2 for THB. Returns "" if the text is not a valid EMV QR.
std::string withAmount(const std::string& tpl, double amount, int decimals);
bool isValid(const std::string& tpl);
// value of a top-level tag (e.g. "53" currency, "59" merchant name), "" if absent
std::string tag(const std::string& tpl, const char* id);
}  // namespace emv
