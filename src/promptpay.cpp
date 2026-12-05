#include "promptpay.h"

#include <cstdint>
#include <cstdio>
#include <cctype>
#include <vector>

namespace promptpay {

static std::string digitsOnly(const std::string& s) {
  std::string out;
  for (char c : s)
    if (c >= '0' && c <= '9') out += c;
  return out;
}

static std::string field(const char* id, const std::string& value) {
  char len[3];
  snprintf(len, sizeof(len), "%02u", (unsigned)value.size());
  return std::string(id) + len + value;
}

uint16_t crc16(const char* data, size_t len) {
  // CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) as required by EMVCo
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= (uint16_t)(uint8_t)data[i] << 8;
    for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : (crc << 1);
  }
  return crc;
}

bool isValidTarget(const std::string& target) {
  size_t n = digitsOnly(target).size();
  return n == 10 || n == 13 || n == 15;
}

std::string buildPayload(const std::string& target, double amount) {
  std::string id = digitsOnly(target);
  if (!isValidTarget(id)) return "";

  const char* subTag;
  std::string acct;
  if (id.size() >= 15) {
    subTag = "03";  // e-wallet
    acct = id;
  } else if (id.size() >= 13) {
    subTag = "02";  // national ID / tax ID
    acct = id;
  } else {
    subTag = "01";  // mobile: 0812345678 -> 0066812345678
    std::string intl = "66" + id.substr(1);
    acct = std::string(13 - intl.size(), '0') + intl;
  }

  bool hasAmount = amount > 0.0;
  std::string p;
  p += field("00", "01");
  p += field("01", hasAmount ? "12" : "11");
  p += field("29", field("00", "A000000677010111") + field(subTag, acct));
  p += field("58", "TH");
  p += field("53", "764");
  if (hasAmount) {
    char amt[24];
    snprintf(amt, sizeof(amt), "%.2f", amount);
    p += field("54", amt);
  }
  p += "6304";
  char crc[5];
  snprintf(crc, sizeof(crc), "%04X", crc16(p.data(), p.size()));
  return p + crc;
}

}  // namespace promptpay

namespace emv {

struct Tlv {
  std::string tag, val;
};

static std::string clean(const std::string& s) {
  std::string out;
  for (char c : s)
    if (c != '\r' && c != '\n' && c != '\t') out += c;
  while (!out.empty() && out.back() == ' ') out.pop_back();
  while (!out.empty() && out.front() == ' ') out.erase(0, 1);
  return out;
}

static bool parse(const std::string& s, std::vector<Tlv>& out) {
  size_t i = 0;
  while (i + 4 <= s.size()) {
    if (!isdigit((unsigned char)s[i + 2]) || !isdigit((unsigned char)s[i + 3])) return false;
    size_t len = (s[i + 2] - '0') * 10 + (s[i + 3] - '0');
    if (i + 4 + len > s.size()) return false;
    out.push_back(Tlv{s.substr(i, 2), s.substr(i + 4, len)});
    i += 4 + len;
  }
  return i == s.size() && !out.empty() && out[0].tag == "00";
}

bool isValid(const std::string& tpl) {
  std::vector<Tlv> t;
  return parse(clean(tpl), t);
}

std::string tag(const std::string& tpl, const char* id) {
  std::vector<Tlv> t;
  if (!parse(clean(tpl), t)) return "";
  for (auto& x : t)
    if (x.tag == id) return x.val;
  return "";
}

std::string withAmount(const std::string& tplIn, double amount, int decimals) {
  std::vector<Tlv> t;
  if (!parse(clean(tplIn), t)) return "";
  bool hasAmount = amount > 0;
  char amt[24];
  snprintf(amt, sizeof(amt), decimals ? "%.2f" : "%.0f", amount);

  auto f = [](const std::string& id, const std::string& v) {
    char len[3];
    snprintf(len, sizeof(len), "%02u", (unsigned)v.size());
    return id + len + v;
  };
  std::string p;
  bool amountDone = !hasAmount;
  bool has53 = false;
  for (auto& x : t) has53 |= x.tag == "53";
  for (auto& x : t) {
    if (x.tag == "54" || x.tag == "63") continue;
    // amount goes after currency (53), or before country (58) / merchant name (59) if no 53
    if (!amountDone && !has53 && x.tag > "54") {
      p += f("54", amt);
      amountDone = true;
    }
    p += f(x.tag, x.tag == "01" ? (hasAmount ? "12" : "11") : x.val);
    if (!amountDone && x.tag == "53") {
      p += f("54", amt);
      amountDone = true;
    }
  }
  if (!amountDone) p += f("54", amt);
  p += "6304";
  char crc[5];
  snprintf(crc, sizeof(crc), "%04X", promptpay::crc16(p.data(), p.size()));
  return p + crc;
}

}  // namespace emv
