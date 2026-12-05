#pragma once
#include <Arduino.h>

// XPT2046 resistive touch on the CYD, bit-banged on its own pins
// (CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36) so the SD card can use VSPI.
namespace touch {
void begin();
bool raw(uint16_t& rx, uint16_t& ry);          // true while pressed
bool read(int16_t& x, int16_t& y);             // screen coordinates (calibrated)
void map(uint16_t rx, uint16_t ry, int16_t& x, int16_t& y);  // raw -> screen with current calibration
bool isCalibrated();
// three screen points + their raw readings
bool calibrate(const int16_t sx[3], const int16_t sy[3], const uint16_t rx[3], const uint16_t ry[3]);
bool refine(const int16_t sx[4], const int16_t sy[4], const uint16_t rx[4], const uint16_t ry[4]);  // 4-corner average
void clearCalibration();
}
