#pragma once
// Converts a number into the list of Lao word clips to play, e.g.
// 35000 -> {"3","10","5","1000"}  =  ສາມ ສິບ ຫ້າ ພັນ
// Clip names match the files in /voice/lo/ on the SD card.
// Pure C++ (no Arduino deps) so it can be unit-tested on a PC.
#include <cstdint>
#include <string>
#include <vector>

namespace lao {
std::vector<std::string> numberClips(uint64_t n);
}
