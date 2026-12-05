// Touchscreen UI - 320x240 landscape, Lao labels, big buttons for elderly users.
//
//  Keypad (home) -> [ສະແດງ QR] -> Creating -> QR + countdown -> Paid / Expired / Cancelled / Error
//  Owner settings: hold the top-left corner (WiFi icon) for 3 seconds.
#include "ui.h"

#include <TFT_eSPI.h>
#include <WiFi.h>

#include "audio.h"
#include "config.h"
#include "gateway.h"
#include "lao_text.h"
#include "net.h"
#include "payment.h"
#include "qrcodegen.h"
#include "storage.h"
#include "touch.h"

namespace ui {

static TFT_eSPI tft;

#define RGB(r, g, b) (uint16_t)((((r)&0xF8) << 8) | (((g)&0xFC) << 3) | ((b) >> 3))
static const uint16_t C_NAVY = RGB(17, 45, 90);
static const uint16_t C_NAVY_L = RGB(40, 80, 140);
static const uint16_t C_BG = RGB(236, 240, 245);
static const uint16_t C_WHITE = TFT_WHITE;
static const uint16_t C_TEXT = RGB(17, 24, 39);
static const uint16_t C_MUTED = RGB(110, 120, 135);
static const uint16_t C_SKY = RGB(191, 219, 254);
static const uint16_t C_GREEN = RGB(22, 163, 74);
static const uint16_t C_GREEN_D = RGB(20, 110, 55);
static const uint16_t C_RED = RGB(220, 38, 38);
static const uint16_t C_ORANGE = RGB(217, 119, 6);
static const uint16_t C_KEY = RGB(255, 255, 255);
static const uint16_t C_KEY2 = RGB(219, 226, 236);
static const uint16_t C_GRAY = RGB(75, 85, 99);
static const uint16_t C_PRESS = RGB(150, 165, 185);

static const int W = 320, H = 240;
static const int PIN_LED_R = 4, PIN_LED_G = 16, PIN_LED_B = 17;

enum class Scr { Keypad, Creating, Qr, Checking, Result, Settings, Setup, Calibrate, FormatAsk, Busy };
static Scr scr = Scr::Keypad;
static bool needRefresh = false;

// ---------------------------------------------------------------- buttons
enum BtnId : uint8_t {
  B_NONE, B_K0, B_K1, B_K2, B_K3, B_K4, B_K5, B_K6, B_K7, B_K8, B_K9, B_K000, B_KDEL,
  B_SHOWQR, B_CANCEL, B_HOLDPAID, B_RESULT, B_CORNER,
  B_BACK, B_VOLDN, B_VOLUP, B_CAL, B_FORMAT, B_FORMAT_YES
};
struct Btn {
  int16_t x, y, w, h;
  uint8_t id;
  String text;
  const LaoBmp* lao;
  uint16_t bg, fg, border;
  const GFXfont* font;
};
static Btn btns[24];
static int nBtns = 0;
static int pressedIdx = -1;
static uint32_t pressedSince = 0;
static bool waitRelease = false;
static bool holdFired = false;

// ---------------------------------------------------------------- drawing helpers
static void led(bool r, bool g, bool b) {  // CYD RGB LED is active-low
  digitalWrite(PIN_LED_R, !r);
  digitalWrite(PIN_LED_G, !g);
  digitalWrite(PIN_LED_B, !b);
}

static bool lak() { return cfg.currency != "THB"; }

static void text(const String& s, int x, int y, const GFXfont* f, uint16_t fg, uint8_t datum = MC_DATUM) {
  if (f) tft.setFreeFont(f);
  else tft.setTextFont(2);
  tft.setTextColor(fg);
  tft.setTextDatum(datum);
  tft.drawString(s, x, y);
}

static int textW(const String& s, const GFXfont* f) {
  if (f) tft.setFreeFont(f);
  else tft.setTextFont(2);
  return tft.textWidth(s);
}

// Anti-aliased Lao label (4-bit alpha) centred on (cx, cy), blended onto bg
static void lao(const LaoBmp& b, int cx, int cy, uint16_t fg, uint16_t bg) {
  static uint16_t line[320];
  int x0 = cx - b.w / 2, y0 = cy - b.h / 2;
  int bpr = b.w / 2;
  for (int r = 0; r < b.h; r++) {
    for (int c = 0; c < b.w; c++) {
      uint8_t v = pgm_read_byte(b.data + r * bpr + c / 2);
      uint8_t a = (c & 1) ? (v & 0x0F) : (v >> 4);
      line[c] = a == 0 ? bg : a == 15 ? fg : tft.alphaBlend(a * 17, fg, bg);
    }
    tft.pushImage(x0, y0 + r, b.w, 1, line);
  }
}

static String money(double v) {
  char raw[24];
  snprintf(raw, sizeof(raw), currencyDecimals() ? "%.2f" : "%.0f", v);
  String s(raw);
  int dot = s.indexOf('.');
  if (dot < 0) dot = s.length();
  for (int i = dot - 3; i > 0; i -= 3) s = s.substring(0, i) + "," + s.substring(i);
  return s;
}

// amount + currency, centred on cx; picks the biggest font that fits maxW
static void amountLine(double v, int cx, int cy, int maxW, uint16_t fg, uint16_t bg, bool big) {
  String num = money(v);
  const LaoBmp& k = big ? LAO_kip_xl : LAO_kip_l;
  const GFXfont* fonts[] = {&FreeSansBold24pt7b, &FreeSansBold18pt7b, &FreeSansBold12pt7b};
  int unitW = lak() ? k.w : textW("THB", &FreeSansBold12pt7b);
  const GFXfont* f = fonts[2];
  for (const GFXfont* c : fonts)
    if (textW(num, c) + 10 + unitW <= maxW) {
      f = c;
      break;
    }
  int tw = textW(num, f);
  int x0 = cx - (tw + 10 + unitW) / 2;
  text(num, x0, cy, f, fg, ML_DATUM);
  if (lak()) lao(k, x0 + tw + 10 + k.w / 2, cy + 2, fg, bg);
  else text("THB", x0 + tw + 10, cy, &FreeSansBold12pt7b, fg, ML_DATUM);
}

static void drawBtn(const Btn& b, bool pressed) {
  if (b.w == 0) return;
  uint16_t bg = pressed ? C_PRESS : b.bg;
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 10, bg);
  if (b.border != b.bg) {
    tft.drawRoundRect(b.x, b.y, b.w, b.h, 10, b.border);
    tft.drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 9, b.border);
  }
  int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
  if (b.lao) {
    lao(*b.lao, cx, cy, b.fg, bg);
  } else if (b.id == B_SHOWQR) {  // tall button: QR symbol, "ສະແດງ", "QR"
    int s = 9;                     // three QR "finder" squares
    for (int k = 0; k < 3; k++) {
      int qx = cx - 2 * s + (k == 1 ? 2 * s : 0) - 1, qy = cy - 64 + (k == 2 ? 2 * s : 0);
      tft.fillRect(qx, qy, s + 3, s + 3, b.fg);
      tft.fillRect(qx + 2, qy + 2, s - 1, s - 1, bg);
      tft.fillRect(qx + 4, qy + 4, s - 5, s - 5, b.fg);
    }
    lao(LAO_show, cx, cy + 4, b.fg, bg);
    text("QR", cx, cy + 40, &FreeSansBold18pt7b, b.fg);
  } else if (b.id == B_KDEL) {  // backspace icon
    uint16_t c = b.fg;
    tft.fillTriangle(cx - 20, cy, cx - 8, cy - 12, cx - 8, cy + 12, c);
    tft.fillRect(cx - 8, cy - 12, 28, 25, c);
    tft.drawWideLine(cx - 1, cy - 6, cx + 11, cy + 6, 3, bg, c);
    tft.drawWideLine(cx + 11, cy - 6, cx - 1, cy + 6, 3, bg, c);
  } else {
    text(b.text, cx, cy + 1, b.font, b.fg);
  }
}

static void addBtn(uint8_t id, int x, int y, int w, int h, uint16_t bg, uint16_t fg, const String& txt,
                   const GFXfont* font = &FreeSansBold18pt7b, const LaoBmp* laoLabel = nullptr,
                   int border = -1) {
  if (nBtns >= 24) return;
  Btn& b = btns[nBtns++];
  b = Btn{(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, id, txt, laoLabel, bg, fg,
          (uint16_t)(border < 0 ? bg : border), font};
  drawBtn(b, false);
}

static void clear(uint16_t color) {
  nBtns = 0;
  pressedIdx = -1;
  waitRelease = true;
  tft.fillScreen(color);
}

static bool drawQr(const String& data, int cx, int cy, int maxPx) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(20)];
  static uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(20)];
  if (!qrcodegen_encodeText(data.c_str(), tmp, qr, qrcodegen_Ecc_LOW, 1, 20, qrcodegen_Mask_AUTO, true)) {
    text("QR error", cx, cy, nullptr, C_RED);
    return false;
  }
  int size = qrcodegen_getSize(qr);
  int scale = max(1, maxPx / (size + 4));  // 2-module quiet zone
  int px = (size + 4) * scale;
  int x0 = cx - px / 2, y0 = cy - px / 2;
  tft.fillRect(x0, y0, px, px, TFT_WHITE);
  for (int y = 0; y < size; y++) {
    int x = 0;
    while (x < size) {
      if (!qrcodegen_getModule(qr, x, y)) {
        x++;
        continue;
      }
      int s = x;
      while (x < size && qrcodegen_getModule(qr, x, y)) x++;
      tft.fillRect(x0 + (s + 2) * scale, y0 + (y + 2) * scale, (x - s) * scale, scale, TFT_BLACK);
    }
  }
  return true;
}

static void drawWifiIcon(int x, int y, uint16_t bg) {
  bool online = net::mode() == net::Mode::Online;
  uint16_t c = online ? RGB(74, 222, 128)
               : net::mode() == net::Mode::Connecting ? RGB(251, 191, 36)
                                                       : RGB(248, 113, 113);
  tft.fillRect(x, y, 30, 24, bg);
  for (int i = 0; i < 4; i++) tft.fillRect(x + i * 7, y + 17 - i * 5, 5, 6 + i * 5, online || i < 1 ? c : C_NAVY_L);
  if (!online) tft.drawWideLine(x + 1, y + 2, x + 26, y + 22, 3, RGB(248, 113, 113), bg);
}

static void circleIcon(int cx, int cy, int r, uint16_t bg, bool check) {
  tft.fillCircle(cx, cy, r, TFT_WHITE);
  if (check) {
    tft.drawWideLine(cx - r / 2, cy + 1, cx - r / 7, cy + r / 2 - 4, 8, bg, TFT_WHITE);
    tft.drawWideLine(cx - r / 7, cy + r / 2 - 4, cx + r / 2 + 2, cy - r / 3, 8, bg, TFT_WHITE);
  } else {
    int d = r * 4 / 10;
    tft.drawWideLine(cx - d, cy - d, cx + d, cy + d, 8, bg, TFT_WHITE);
    tft.drawWideLine(cx + d, cy - d, cx - d, cy + d, 8, bg, TFT_WHITE);
  }
}

static void spinner(int cx, int cy, int r, uint16_t fg, uint16_t bg) {
  static uint8_t step = 0;
  step = (step + 1) % 8;
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4;
    int x = cx + cos(a) * r, y = cy + sin(a) * r;
    uint8_t k = (step - i + 8) % 8;
    tft.fillCircle(x, y, 5, tft.alphaBlend(255 - k * 30, fg, bg));
  }
}

// ---------------------------------------------------------------- screens
static String keyInput;
static uint32_t resultAt = 0, resultHoldMs = 0;
static uint32_t lastSecondsShown = 0xFFFFFFFF;
static int setupStations = -1;
static int calStep = 0;
static uint16_t calRx[4], calRy[4];
static const int16_t calSx[4] = {24, 296, 24, 296}, calSy[4] = {24, 24, 216, 216};
static bool settingsDirty = false;

static void showKeypad();
static void showSetup();
static void showSettings();

// Keypad screen geometry (landscape 320x240): amount bar on top, 3x4 keys left, tall QR button right
static const int BAR_H = 52;
static const int KEY_X = 3, KEY_Y = 56, KEY_W = 72, KEY_H = 43, KEY_DX = 76, KEY_DY = 46;
static const int QR_X = 231, QR_W = 86;

static void drawKeyInput() {
  tft.fillRect(44, 0, W - 44, BAR_H, C_NAVY);
  if (keyInput.isEmpty()) {
    lao(LAO_enter_amt, 312 - LAO_enter_amt.w / 2, BAR_H / 2, C_SKY, C_NAVY);
    return;
  }
  String num = keyInput;
  if (lak()) num = money(keyInput.toDouble());
  else {  // THB: show what is typed (keeps "12." visible)
    int dot = num.indexOf('.');
    int end = dot < 0 ? num.length() : dot;
    for (int i = end - 3; i > 0; i -= 3) num = num.substring(0, i) + "," + num.substring(i);
  }
  int unitW = lak() ? LAO_kip_l.w : textW("THB", &FreeSansBold12pt7b);
  const GFXfont* f = textW(num, &FreeSansBold24pt7b) + unitW + 18 < 262 ? &FreeSansBold24pt7b : &FreeSansBold18pt7b;
  text(num, 312 - unitW - 10, BAR_H / 2 + 1, f, TFT_WHITE, MR_DATUM);
  if (lak()) lao(LAO_kip_l, 312 - unitW / 2, BAR_H / 2 + 3, TFT_WHITE, C_NAVY);
  else text("THB", 312, BAR_H / 2 + 1, &FreeSansBold12pt7b, TFT_WHITE, MR_DATUM);
}

static void showKeypad() {
  scr = Scr::Keypad;
  led(false, false, false);
  clear(C_BG);
  tft.fillRect(0, 0, W, BAR_H, C_NAVY);
  drawWifiIcon(8, 14, C_NAVY);
  addBtn(B_CORNER, 0, 0, 0, 0, C_NAVY, C_NAVY, "");  // hidden: hold 3 s for settings
  drawKeyInput();

  const char* labels[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", lak() ? "000" : ".", "0", ""};
  const uint8_t ids[12] = {B_K1, B_K2, B_K3, B_K4, B_K5, B_K6, B_K7, B_K8, B_K9, B_K000, B_K0, B_KDEL};
  for (int i = 0; i < 12; i++) {
    int r = i / 3, c = i % 3;
    bool special = i == 9 || i == 11;
    addBtn(ids[i], KEY_X + c * KEY_DX, KEY_Y + r * KEY_DY, KEY_W, KEY_H, special ? C_KEY2 : C_KEY, C_TEXT,
           labels[i], i == 9 ? &FreeSansBold18pt7b : &FreeSansBold24pt7b);
  }
  // one big green button: "ສະແດງ" + "QR" (drawn in drawBtn)
  addBtn(B_SHOWQR, QR_X, KEY_Y, QR_W, 3 * KEY_DY + KEY_H, C_GREEN, TFT_WHITE, "", nullptr);
}

static void keypadPress(uint8_t id) {
  int dot = keyInput.indexOf('.');
  if (id == B_KDEL) {
    if (keyInput.length()) keyInput.remove(keyInput.length() - 1);
  } else if (id == B_K000) {
    if (lak()) {
      if (keyInput.length() && keyInput.length() <= 6) keyInput += "000";
    } else if (dot < 0) {
      keyInput += keyInput.length() ? "." : "0.";
    }
  } else {
    char d = '0' + (id - B_K0);
    if (dot >= 0 && (int)keyInput.length() - dot > 2) return;
    if (dot < 0 && keyInput.length() >= (lak() ? 9u : 7u)) return;
    if (keyInput.isEmpty() && d == '0') return;  // no leading zero
    keyInput += d;
  }
  drawKeyInput();
}

static void showCreating(bool checking) {
  scr = checking ? Scr::Checking : Scr::Creating;
  payment::Sale s = payment::current();
  led(false, false, true);
  clear(C_NAVY);
  lao(checking ? LAO_checking : LAO_creating, W / 2, 124, TFT_WHITE, C_NAVY);
  amountLine(s.amount, W / 2, 164, 300, C_SKY, C_NAVY, false);
  if (!checking) addBtn(B_CANCEL, 100, 192, 120, 42, C_NAVY, TFT_WHITE, "", nullptr, &LAO_cancel, C_SKY);
}

static void drawCountdown() {
  uint32_t left = payment::secondsLeft();
  if (left == lastSecondsShown) return;
  lastSecondsShown = left;
  bool manual = !payment::current().autoConfirm;
  int y = manual ? 108 : 146;
  tft.fillRect(229, y - 16, 91, 30, C_WHITE);
  char b[12];
  snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
  uint16_t col = left <= 30 ? C_RED : C_NAVY;
  text(b, 274, y, manual ? &FreeSansBold12pt7b : &FreeSansBold18pt7b, col);
  int barW = (int)(84 * (float)left / max<uint32_t>(1, cfg.qrTimeoutSec));
  tft.fillRect(232, y + 16, 84, 5, C_KEY2);
  tft.fillRect(232, y + 16, barW, 5, col);
  if (left == 30) audio::beep(880, 120);  // gentle warning: 30 s left
}

static void showQr() {
  scr = Scr::Qr;
  payment::Sale s = payment::current();
  led(false, false, true);
  clear(C_WHITE);
  drawQr(s.qr, 113, 120, 230);
  tft.drawFastVLine(227, 8, 224, C_KEY2);
  lao(LAO_scan1, 274, 14, C_NAVY, C_WHITE);
  lao(LAO_scan2, 274, 34, C_NAVY, C_WHITE);
  String num = money(s.amount);  // fit into the 90 px side panel
  const GFXfont* f = textW(num, &FreeSansBold18pt7b) <= 88   ? &FreeSansBold18pt7b
                     : textW(num, &FreeSansBold12pt7b) <= 88 ? &FreeSansBold12pt7b
                                                             : &FreeSansBold9pt7b;
  text(num, 274, 66, f, C_TEXT);
  if (lak()) lao(LAO_kip_m, 274, 90, C_TEXT, C_WHITE);
  else text("THB", 274, 90, &FreeSansBold9pt7b, C_TEXT);
  lastSecondsShown = 0xFFFFFFFF;
  if (s.autoConfirm) lao(LAO_time_left, 274, 118, C_MUTED, C_WHITE);
  else if (cfg.allowManualConfirm) addBtn(B_HOLDPAID, 230, 132, 88, 48, C_GREEN, TFT_WHITE, "", nullptr, &LAO_hold_paid);
  drawCountdown();
  addBtn(B_CANCEL, 230, 186, 88, 50, C_WHITE, C_RED, "", nullptr, &LAO_cancel, C_RED);
  audio::sayScan();
}

static void showResult(payment::Status st, const String& err) {
  scr = Scr::Result;
  payment::Sale s = payment::current();
  uint16_t bg;
  switch (st) {
    case payment::Status::Paid: bg = C_GREEN; break;
    case payment::Status::Expired: bg = C_ORANGE; break;
    case payment::Status::Cancelled: bg = C_GRAY; break;
    default: bg = C_RED; break;
  }
  clear(bg);
  addBtn(B_RESULT, 0, 0, 0, 0, bg, bg, "");  // whole screen
  if (st == payment::Status::Paid) {
    circleIcon(W / 2, 50, 36, bg, true);
    lao(LAO_paid, W / 2, 116, TFT_WHITE, bg);
    amountLine(s.amount, W / 2, 166, 310, TFT_WHITE, bg, true);
    lao(LAO_thanks, W / 2, 214, TFT_WHITE, bg);
    led(false, true, false);
    audio::sayPaid(s.amount);
    resultHoldMs = 10000;
  } else if (st == payment::Status::Expired) {
    circleIcon(W / 2, 54, 36, bg, false);
    lao(LAO_timeout, W / 2, 122, TFT_WHITE, bg);
    lao(LAO_try_again, W / 2, 170, TFT_WHITE, bg);
    lao(LAO_tap_cont, W / 2, 218, TFT_WHITE, bg);
    led(true, true, false);
    audio::sayTimeout();
    resultHoldMs = 8000;
  } else if (st == payment::Status::Cancelled) {
    circleIcon(W / 2, 60, 36, bg, false);
    lao(LAO_cancelled, W / 2, 140, TFT_WHITE, bg);
    led(false, false, false);
    resultHoldMs = 2500;
  } else {
    circleIcon(W / 2, 46, 32, bg, false);
    lao(LAO_error, W / 2, 106, TFT_WHITE, bg);
    if (err.startsWith("No WiFi")) lao(LAO_no_net, W / 2, 146, TFT_WHITE, bg);
    else text(err.substring(0, 42), W / 2, 146, nullptr, TFT_WHITE);
    lao(LAO_try_again, W / 2, 182, TFT_WHITE, bg);
    lao(LAO_tap_cont, W / 2, 220, TFT_WHITE, bg);
    led(true, false, false);
    audio::beep(300, 250);
    resultHoldMs = 12000;
  }
  resultAt = millis();
}

static void showSetup() {
  scr = Scr::Setup;
  led(false, false, false);
  clear(C_WHITE);
  tft.fillRect(0, 0, W, 44, C_NAVY);
  lao(LAO_setup_title, W / 2, 22, TFT_WHITE, C_NAVY);
  drawWifiIcon(8, 10, C_NAVY);
  addBtn(B_CORNER, 0, 0, 0, 0, C_NAVY, C_NAVY, "");
  bool ap = net::mode() == net::Mode::SetupAP;
  setupStations = ap ? WiFi.softAPgetStationNum() : -1;
  const int tx = 238;
  if (ap && setupStations == 0) {
    drawQr(net::wifiJoinQr(), 78, 142, 150);
    lao(LAO_setup_wifi, tx, 70, C_TEXT, C_WHITE);
    text("WiFi: " + net::apSsid(), tx, 100, &FreeSansBold9pt7b, C_NAVY);
    text("Pass: " + net::apPass(), tx, 124, &FreeSansBold9pt7b, C_NAVY);
    lao(LAO_setup_open, tx, 160, C_MUTED, C_WHITE);
    text(net::webUrl(), tx, 190, nullptr, C_MUTED);
  } else {
    String url = net::webUrl();
    if (url.length()) {
      drawQr(url, 78, 142, 150);
      lao(LAO_setup_web, tx, 70, C_TEXT, C_WHITE);
      text(url, tx, 104, &FreeSansBold9pt7b, C_NAVY);
      text("admin / " + String(cfg.adminPass == "1234" ? "1234" : "****"), tx, 132, &FreeSansBold9pt7b, C_NAVY);
    } else {
      lao(LAO_connecting, W / 2, 140, C_MUTED, C_WHITE);
    }
  }
  if (!storage::sdOk()) lao(LAO_sd_bad, tx, 224, C_RED, C_WHITE);
}

static void drawVolume() {
  tft.fillRect(204, 84, 60, 42, C_WHITE);
  text(String(cfg.sound ? cfg.volume : 0), 234, 106, &FreeSansBold12pt7b, C_TEXT);
}

static void showSettings() {
  scr = Scr::Settings;
  led(false, false, false);
  clear(C_WHITE);
  tft.fillRect(0, 0, W, 40, C_NAVY);
  lao(LAO_settings, 50, 20, TFT_WHITE, C_NAVY);
  String net = net::mode() == net::Mode::Online    ? WiFi.SSID()
               : net::mode() == net::Mode::SetupAP ? net::apSsid()
                                                    : String("WiFi ...");
  text(net, 312, 20, nullptr, C_SKY, MR_DATUM);
  String url = net::webUrl();
  if (url.length()) {
    drawQr(url, 72, 120, 128);
    text(net::ip(), 72, 198, &FreeSansBold9pt7b, C_NAVY);
    text("admin", 72, 220, nullptr, C_MUTED);
  }
  lao(LAO_volume, 234, 62, C_TEXT, C_WHITE);
  addBtn(B_VOLDN, 150, 84, 52, 42, C_KEY2, C_TEXT, "-");
  addBtn(B_VOLUP, 266, 84, 52, 42, C_KEY2, C_TEXT, "+");
  drawVolume();
  if (storage::sdOk()) {
    addBtn(B_CAL, 150, 132, 168, 42, C_KEY2, C_TEXT, "", nullptr, &LAO_calibrate);
  } else {
    addBtn(B_FORMAT, 150, 132, 82, 42, C_ORANGE, TFT_WHITE, "", nullptr, &LAO_format_sd);
    addBtn(B_CAL, 236, 132, 82, 42, C_KEY2, C_TEXT, "", nullptr, &LAO_calibrate);
  }
  addBtn(B_BACK, 150, 182, 168, 52, C_NAVY, TFT_WHITE, "", nullptr, &LAO_back);
}

static void showFormatAsk() {
  scr = Scr::FormatAsk;
  clear(C_WHITE);
  lao(LAO_format_warn, W / 2, 80, C_RED, C_WHITE);
  addBtn(B_BACK, 20, 150, 130, 60, C_KEY2, C_TEXT, "", nullptr, &LAO_back);
  addBtn(B_FORMAT_YES, 170, 150, 130, 60, C_RED, TFT_WHITE, "", nullptr, &LAO_format_yes);
}

static void doFormat() {
  scr = Scr::Busy;
  clear(C_WHITE);
  lao(LAO_formatting, W / 2, 110, C_TEXT, C_WHITE);
  bool ok = storage::formatCard();
  if (ok) {
    audio::installVoiceFiles();
    config::save();
  }
  tft.fillRect(0, 85, W, 50, C_WHITE);
  lao(ok ? LAO_done : LAO_failed, W / 2, 110, ok ? C_GREEN : C_RED, C_WHITE);
  audio::beep(ok ? 1800 : 300, 150);
  delay(1500);
  showSettings();
}

static void drawCalTarget() {
  tft.fillScreen(TFT_WHITE);
  lao(LAO_cal_tap, W / 2, 110, C_TEXT, C_WHITE);
  text(String(calStep + 1) + " / 4", W / 2, 142, &FreeSansBold12pt7b, C_MUTED);
  int x = calSx[calStep], y = calSy[calStep];
  tft.drawWideLine(x - 16, y, x + 16, y, 3, C_RED, TFT_WHITE);
  tft.drawWideLine(x, y - 16, x, y + 16, 3, C_RED, TFT_WHITE);
  tft.drawCircle(x, y, 9, C_RED);
}

static bool calArmed = false;      // panel has been fully released since the last point
static uint32_t calQuietSince = 0;

void startCalibration() {
  scr = Scr::Calibrate;
  nBtns = 0;
  calStep = 0;
  calArmed = false;  // a finger still on the screen (e.g. from the button that opened this) is ignored
  calQuietSince = millis();
  drawCalTarget();
}

static void home() { payment::ready() ? showKeypad() : showSetup(); }

// 3 crosses set the calibration, the 4th (bottom-right) checks it; a bad result starts over.
static void calibrationLoop() {
  static uint32_t sumX, sumY, n, lastPoll;
  static int skip, ups;
  static bool down = false;
  if (millis() - lastPoll < 10) return;
  lastPoll = millis();
  uint16_t rx, ry;
  bool pressed = touch::raw(rx, ry);

  if (!calArmed) {  // wait until nothing touches the panel for 400 ms
    if (pressed) calQuietSince = millis();
    else if (millis() - calQuietSince > 400) calArmed = true;
    down = false;
    return;
  }
  if (pressed) {
    ups = 0;
    if (!down) {
      down = true;
      sumX = sumY = n = 0;
      skip = 0;
    }
    if (++skip <= 3) return;  // finger still landing: readings are off
    sumX += rx;
    sumY += ry;
    n++;
    return;
  }
  if (!down || ++ups < 4) return;  // released for 40 ms
  down = false;
  if (n < 4) return;  // too short: noise, not a tap
  calRx[calStep] = sumX / n;
  calRy[calStep] = sumY / n;
  Serial.printf("[touch] point %d raw %u,%u\n", calStep + 1, calRx[calStep], calRy[calStep]);
  audio::beep(1800, 40);
  calArmed = false;
  calQuietSince = millis();

  if (++calStep < 3) return drawCalTarget();
  if (calStep == 3) {
    if (!touch::calibrate(calSx, calSy, calRx, calRy)) return startCalibration();
    return drawCalTarget();  // 4th cross: check
  }
  int16_t x, y;
  touch::map(calRx[3], calRy[3], x, y);
  int err = max(abs(x - calSx[3]), abs(y - calSy[3]));
  Serial.printf("[touch] check point -> %d,%d (error %d px)\n", x, y, err);
  if (err > 30) {
    touch::clearCalibration();
    audio::beep(300, 300);
    tft.fillScreen(TFT_WHITE);
    lao(LAO_failed, W / 2, 110, C_RED, C_WHITE);
    delay(1200);
    return startCalibration();
  }
  touch::refine(calSx, calSy, calRx, calRy);  // check passed: average all 4 corners
  home();
}

// ---------------------------------------------------------------- input
static void onTap(uint8_t id) {
  switch (id) {
    case B_SHOWQR: {
      double amount = keyInput.toDouble();
      if (amount <= 0) {
        audio::beep(300, 150);
        return;
      }
      String err;
      if (!payment::start(amount, err)) showResult(payment::Status::Failed, err);
      else keyInput = "";
      break;  // the payment state change switches the screen
    }
    case B_CANCEL: payment::cancel(); break;
    case B_RESULT:
      if (millis() - resultAt > 1500) {
        audio::stop();
        home();
      }
      break;
    case B_BACK:
      if (settingsDirty) {
        config::save();
        settingsDirty = false;
      }
      home();
      break;
    case B_VOLDN:
    case B_VOLUP:
      cfg.volume = constrain((int)cfg.volume + (id == B_VOLUP ? 10 : -10), 0, 100);
      cfg.sound = cfg.volume > 0;
      settingsDirty = true;
      drawVolume();
      audio::beep(1200, 120);
      break;
    case B_CAL: startCalibration(); break;
    case B_FORMAT: showFormatAsk(); break;
    case B_FORMAT_YES: doFormat(); break;
    default:
      if (id >= B_K0 && id <= B_KDEL) keypadPress(id);
  }
}

// Exact hit first; otherwise the nearest button within SNAP px, so taps on the gaps
// between keys (or slightly off after calibration drift) still count.
static int hitTest(int16_t x, int16_t y) {
  const int SNAP = 14;
  int best = -1, bestD = SNAP * SNAP + 1;
  for (int i = 0; i < nBtns; i++) {
    const Btn& b = btns[i];
    if (b.id == B_RESULT) return i;
    if (b.id == B_CORNER) {
      if (x < 60 && y < 50) return i;
      continue;
    }
    if (b.w == 0) continue;
    int dx = x < b.x ? b.x - x : x >= b.x + b.w ? x - (b.x + b.w - 1) : 0;
    int dy = y < b.y ? b.y - y : y >= b.y + b.h ? y - (b.y + b.h - 1) : 0;
    int d = dx * dx + dy * dy;
    if (d == 0) return i;
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}

static void drawHold(const Btn& b, float p) {
  int w = (int)(b.w * min(1.0f, p));
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 10, C_GREEN);
  if (w > 0) tft.fillRoundRect(b.x, b.y, max(w, 20), b.h, 10, C_GREEN_D);
  lao(LAO_hold_paid, b.x + b.w / 2, b.y + b.h / 2, TFT_WHITE, p > 0.5f ? C_GREEN_D : C_GREEN);
}

static void touchLoop() {
  static uint32_t lastPoll = 0;
  static int releaseCount = 0;
  static int downCount = 0;
  if (millis() - lastPoll < 10) return;
  lastPoll = millis();
  int16_t x, y;
  bool down = touch::read(x, y);
  downCount = down ? downCount + 1 : 0;

  if (waitRelease) {
    if (!down) waitRelease = false;
    return;
  }

  if (down) {
    releaseCount = 0;
    if (pressedIdx < 0) {
      // the very first reading of a resistive panel is the least accurate (finger still
      // landing): pick the button from the 2nd reading, ~10 ms later
      if (downCount < 2) return;
      pressedIdx = hitTest(x, y);
      pressedSince = millis();
      holdFired = false;
      if (pressedIdx >= 0) {
        uint8_t id = btns[pressedIdx].id;
        if (id != B_RESULT && id != B_CORNER) drawBtn(btns[pressedIdx], true);
        if (id != B_HOLDPAID && id != B_CORNER && id != B_RESULT) audio::click();
      }
      return;
    }
    const Btn& b = btns[pressedIdx];
    uint32_t held = millis() - pressedSince;
    if (b.id == B_HOLDPAID && !holdFired) {
      float p = held / 1500.0f;
      drawHold(b, p);
      if (p >= 1.0f) {
        holdFired = true;
        payment::markPaid("manual");
      }
    } else if (b.id == B_CORNER && !holdFired && held > 3000) {
      holdFired = true;
      audio::beep(1800, 80);
      showSettings();
    } else if (b.id == B_KDEL && !holdFired && held > 700) {  // hold delete = clear all
      holdFired = true;
      keyInput = "";
      drawKeyInput();
    }
    return;
  }

  if (pressedIdx < 0 || ++releaseCount < 3) return;  // 3 "up" reads (30 ms) = released
  int idx = pressedIdx;
  pressedIdx = -1;
  Btn b = btns[idx];
  if (b.id == B_CORNER) return;
  if (b.id == B_HOLDPAID) {
    if (!holdFired && scr == Scr::Qr) drawBtn(b, false);
    return;
  }
  if (b.id != B_RESULT) drawBtn(b, false);
  if (b.id == B_KDEL && holdFired) return;
  onTap(b.id);
}

// ---------------------------------------------------------------- public
void begin() {
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  led(false, false, false);
  tft.init();
  tft.setRotation(1);  // landscape
  tft.setSwapBytes(true);
  tft.fillScreen(C_NAVY);
  text("CYD Pay", W / 2, 110, &FreeSansBold18pt7b, TFT_WHITE);
  text("starting...", W / 2, 145, nullptr, C_SKY);
}

void refresh() { needRefresh = true; }

void loop() {
  static uint32_t seenVersion = 0;
  static uint32_t lastTick = 0;
  static bool started = false;

  if (scr == Scr::Calibrate) return calibrationLoop();
  if (!touch::isCalibrated()) return startCalibration();
  if (!started) {
    started = true;
    seenVersion = payment::current().version;
    home();
  }

  // follow the payment state (changes come from touch, web, gateway task or API)
  payment::Sale s = payment::current();
  if (s.version != seenVersion) {
    seenVersion = s.version;
    bool inSettings = scr == Scr::Settings || scr == Scr::FormatAsk || scr == Scr::Busy;
    switch (s.status) {
      case payment::Status::Creating: showCreating(false); break;
      case payment::Status::Checking: showCreating(true); break;
      case payment::Status::Pending: showQr(); break;
      case payment::Status::Idle: break;
      case payment::Status::Cancelled:
        if (!inSettings) showResult(s.status, "");
        break;
      default: showResult(s.status, s.error); break;  // paid (also late), expired, failed
    }
  }

  touchLoop();

  if (millis() - lastTick > 120) {
    lastTick = millis();
    if (scr == Scr::Qr) drawCountdown();
    if (scr == Scr::Creating || scr == Scr::Checking) spinner(W / 2, 66, 22, TFT_WHITE, C_NAVY);
    if (scr == Scr::Result && pressedIdx < 0 && millis() - resultAt > resultHoldMs && !audio::busy()) home();
    if (scr == Scr::Setup && net::mode() == net::Mode::SetupAP && (int)WiFi.softAPgetStationNum() != setupStations)
      showSetup();
  }

  if (needRefresh) {
    needRefresh = false;
    if (scr == Scr::Keypad) {
      if (!payment::ready()) showSetup();
      else drawWifiIcon(8, 17, C_NAVY);
    } else if (scr == Scr::Setup) {
      home();
    } else if (scr == Scr::Settings) {
      showSettings();
    }
  }
}

}  // namespace ui
