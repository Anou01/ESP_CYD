#include "lao_number.h"

namespace lao {

// 1..999   e.g. 125 -> ໜຶ່ງ ຮ້ອຍ ຊາວ ຫ້າ ; 21 -> ຊາວ ເອັດ ; 11 -> ສິບ ເອັດ
static void chunk(unsigned c, std::vector<std::string>& out) {
  unsigned h = c / 100, t = (c / 10) % 10, u = c % 10;
  if (h) {
    out.push_back(std::to_string(h));
    out.push_back("100");
  }
  if (t == 1) out.push_back("10");
  else if (t == 2) out.push_back("20");
  else if (t > 2) {
    out.push_back(std::to_string(t));
    out.push_back("10");
  }
  if (u) out.push_back(u == 1 && (t || h) ? "et" : std::to_string(u));
}

// Lao counts in thousands like English: 35,000 = ສາມສິບຫ້າພັນ, 250,000 = ສອງຮ້ອຍຫ້າສິບພັນ
std::vector<std::string> numberClips(uint64_t n) {
  std::vector<std::string> out;
  if (n == 0) {
    out.push_back("0");
    return out;
  }
  uint64_t millions = n / 1000000;
  unsigned thousands = (n / 1000) % 1000, rest = n % 1000;
  if (millions) {
    std::vector<std::string> m = numberClips(millions);
    out.insert(out.end(), m.begin(), m.end());
    out.push_back("1000000");
  }
  if (thousands) {
    chunk(thousands, out);
    out.push_back("1000");
  }
  if (rest) chunk(rest, out);
  return out;
}

}  // namespace lao
