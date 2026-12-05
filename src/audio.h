#pragma once
#include <Arduino.h>

// Speaker on the CYD "SPEAK" connector (GPIO26, internal DAC -> on-board amp).
// Playback runs from a timer interrupt + background task: calls return immediately.
//
// Voice packs: /voice/<pack>/<word>.wav on the SD card, one word per file:
//   0..9, 10, 20, et (ເອັດ), 100, 1000, 1000000, kip, received, scan, timeout, thanks
// Sentences are built from words: 70,000 -> received 7 10 1000 kip
namespace audio {
void begin();
void installVoiceFiles();            // copy built-in packs to SD (missing files only)
void beep(int freq, int ms);         // key click / alerts
void click();
void sayPaid(double amount);         // "ໄດ້ຮັບເງິນໂອນ ເຈັດ ສິບ ພັນ ກີບ"
void sayScan();                      // "ກະລຸນາສະແກນ"
void sayTimeout();                   // "ໝົດເວລາ"
void sayThanks();
void stop();
bool busy();
bool voiceAvailable();
}
