#include "touch.h"

#include <Preferences.h>

namespace touch {

static const int PIN_CLK = 25, PIN_MOSI = 32, PIN_MISO = 39, PIN_CS = 33, PIN_IRQ = 36;
// v2.0.3: new key -> one fresh calibration (older ones could be stored mirrored)
static const char* CAL_KEY = "cal_l2";
static const int Z_THRESHOLD = 200;  // lower = lighter touch is enough (was 350)

// screen = k * raw + c, with optional axis swap
struct Cal {
  bool swap;
  float kx, cx, ky, cy;
};
// Placeholder until the first-boot calibration (landscape, rotation 1) is done.
static Cal cal = {true, -0.0674f, 256.0f, 0.0914f, -18.0f};
static bool calibrated = false;

static uint16_t xfer(uint8_t cmd) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_MOSI, (cmd >> i) & 1);
    digitalWrite(PIN_CLK, HIGH);
    delayMicroseconds(1);
    digitalWrite(PIN_CLK, LOW);
  }
  digitalWrite(PIN_MOSI, LOW);
  uint16_t v = 0;
  for (int i = 0; i < 16; i++) {
    digitalWrite(PIN_CLK, HIGH);
    delayMicroseconds(1);
    v = (v << 1) | digitalRead(PIN_MISO);
    digitalWrite(PIN_CLK, LOW);
    delayMicroseconds(1);
  }
  return (v >> 3) & 0x0FFF;
}

void begin() {
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_MOSI, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  pinMode(PIN_MISO, INPUT);
  pinMode(PIN_IRQ, INPUT);
  digitalWrite(PIN_CS, HIGH);
  digitalWrite(PIN_CLK, LOW);

  Preferences p;
  p.begin("cydtouch", true);
  if (p.isKey(CAL_KEY)) {
    p.getBytes(CAL_KEY, &cal, sizeof(cal));
    calibrated = true;
  }
  p.end();
  Serial.printf("[touch] %s\n", calibrated ? "calibration loaded" : "not calibrated");
}

static void sort3(uint16_t* a) {
  if (a[0] > a[1]) std::swap(a[0], a[1]);
  if (a[1] > a[2]) std::swap(a[1], a[2]);
  if (a[0] > a[1]) std::swap(a[0], a[1]);
}

bool raw(uint16_t& rx, uint16_t& ry) {
  if (digitalRead(PIN_IRQ) == HIGH) return false;  // nothing touching the panel
  digitalWrite(PIN_CS, LOW);
  int z = (int)xfer(0xB1) + 4095 - (int)xfer(0xC1);
  bool pressed = z >= Z_THRESHOLD;
  if (pressed) {
    uint16_t xs[3], ys[3];
    xfer(0xD1);  // first conversion is noisy, discard
    for (int i = 0; i < 3; i++) {
      xs[i] = xfer(0xD1);
      ys[i] = xfer(0x91);
    }
    sort3(xs);
    sort3(ys);
    rx = xs[1];
    ry = ys[1];
  }
  xfer(0x90);
  xfer(0xD0);  // power down, re-enable IRQ
  digitalWrite(PIN_CS, HIGH);
  return pressed;
}

void map(uint16_t rx, uint16_t ry, int16_t& x, int16_t& y) {
  float a = cal.swap ? ry : rx;
  float b = cal.swap ? rx : ry;
  x = constrain((int)(cal.kx * a + cal.cx), 0, 319);
  y = constrain((int)(cal.ky * b + cal.cy), 0, 239);
}

bool read(int16_t& x, int16_t& y) {
  uint16_t rx, ry;
  if (!raw(rx, ry)) return false;
  map(rx, ry, x, y);
  return true;
}

bool isCalibrated() { return calibrated; }

bool calibrate(const int16_t sx[3], const int16_t sy[3], const uint16_t rx[3], const uint16_t ry[3]) {
  // point 0 -> 1 moves along screen X; point 0 -> 2 moves along screen Y
  int dRx = abs((int)rx[1] - (int)rx[0]);
  int dRy = abs((int)ry[1] - (int)ry[0]);
  Cal c;
  c.swap = dRy > dRx;
  float a0 = c.swap ? ry[0] : rx[0], a1 = c.swap ? ry[1] : rx[1];
  float b0 = c.swap ? rx[0] : ry[0], b2 = c.swap ? rx[2] : ry[2];
  if (fabsf(a1 - a0) < 100 || fabsf(b2 - b0) < 100) {
    Serial.println("[touch] calibration rejected (points too close)");
    return false;
  }
  c.kx = (sx[1] - sx[0]) / (a1 - a0);
  c.cx = sx[0] - c.kx * a0;
  c.ky = (sy[2] - sy[0]) / (b2 - b0);
  c.cy = sy[0] - c.ky * b0;
  cal = c;
  calibrated = true;
  Preferences p;
  p.begin("cydtouch", false);
  p.putBytes(CAL_KEY, &cal, sizeof(cal));
  p.end();
  Serial.printf("[touch] calibrated swap=%d kx=%.4f cx=%.1f ky=%.4f cy=%.1f\n", c.swap, c.kx, c.cx, c.ky, c.cy);
  return true;
}

// After the 4th (check) point passed: use all four corners, averaging opposite edges
// (left = points 0+2, right = 1+3, top = 0+1, bottom = 2+3) for a more even result.
bool refine(const int16_t sx[4], const int16_t sy[4], const uint16_t rx[4], const uint16_t ry[4]) {
  auto A = [&](int i) { return (float)(cal.swap ? ry[i] : rx[i]); };
  auto B = [&](int i) { return (float)(cal.swap ? rx[i] : ry[i]); };
  float aL = (A(0) + A(2)) / 2, aR = (A(1) + A(3)) / 2, bT = (B(0) + B(1)) / 2, bB = (B(2) + B(3)) / 2;
  if (fabsf(aR - aL) < 100 || fabsf(bB - bT) < 100) return false;
  Cal c = cal;
  c.kx = (sx[1] - sx[0]) / (aR - aL);
  c.cx = sx[0] - c.kx * aL;
  c.ky = (sy[2] - sy[0]) / (bB - bT);
  c.cy = sy[0] - c.ky * bT;
  cal = c;
  Preferences p;
  p.begin("cydtouch", false);
  p.putBytes(CAL_KEY, &cal, sizeof(cal));
  p.end();
  Serial.printf("[touch] refined kx=%.4f cx=%.1f ky=%.4f cy=%.1f\n", c.kx, c.cx, c.ky, c.cy);
  return true;
}

void clearCalibration() {
  Preferences p;
  p.begin("cydtouch", false);
  p.remove(CAL_KEY);
  p.end();
  calibrated = false;
}

}  // namespace touch
