#include "audio.h"

#include <SD.h>
#include <driver/dac.h>
#include <soc/rtc_io_struct.h>

#include "config.h"
#include "lao_number.h"
#include "storage.h"
#include "voice_data.h"

namespace audio {

// ---------------------------------------------------------------- ISR player
static hw_timer_t* timer = nullptr;
static volatile const uint8_t* isrBuf = nullptr;
static volatile uint32_t isrLen = 0, isrPos = 0;
static volatile bool isrDone = true;
static volatile uint8_t isrLast = 0;

static void IRAM_ATTR onTimer() {
  if (isrPos < isrLen) {
    isrLast = isrBuf[isrPos++];
    RTCIO.pad_dac[DAC_CHANNEL_2].dac = isrLast;  // GPIO26
  } else {
    isrDone = true;
  }
}

// Plays an 8-bit unsigned buffer at `rate` Hz; blocks the calling (audio) task only.
static void playRaw(const uint8_t* buf, uint32_t len, uint32_t rate) {
  if (!len) return;
  timerAlarmDisable(timer);
  isrBuf = buf;
  isrLen = len;
  isrPos = 0;
  isrDone = false;
  timerAlarmWrite(timer, 1000000UL / rate, true);
  timerWrite(timer, 0);
  timerAlarmEnable(timer);
  while (!isrDone) vTaskDelay(pdMS_TO_TICKS(5));
  timerAlarmDisable(timer);
}

static uint8_t level = 0;  // DAC idles at 0; ramp to mid-level before sound to avoid pops
static void rampTo(uint8_t target) {
  if (level == target) return;
  int n = abs((int)target - level);
  uint8_t* r = (uint8_t*)malloc(n);
  if (!r) return;
  for (int i = 0; i < n; i++) r[i] = level < target ? level + i + 1 : level - i - 1;
  playRaw(r, n, 8000);
  free(r);
  level = target;
}

static inline uint8_t scaleSample(int centered) {
  int v = 128 + centered * (int)cfg.volume / 100;
  return (uint8_t)constrain(v, 0, 255);
}

// ---------------------------------------------------------------- queue + task
enum Type : uint8_t { T_TONE, T_CLIP, T_PAUSE };
struct Item {
  Type type;
  uint16_t freq, ms;
  char name[16];
};
static QueueHandle_t queue;
static volatile bool playing = false;

static bool parseWav(const uint8_t* d, size_t n, const uint8_t*& data, uint32_t& len, uint32_t& rate,
                     uint16_t& bits, uint16_t& ch) {
  if (n < 44 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return false;
  size_t p = 12;
  bits = 8;
  ch = 1;
  rate = 16000;
  data = nullptr;
  while (p + 8 <= n) {
    uint32_t l = d[p + 4] | d[p + 5] << 8 | d[p + 6] << 16 | (uint32_t)d[p + 7] << 24;
    if (!memcmp(d + p, "fmt ", 4) && l >= 16) {
      ch = d[p + 10] | d[p + 11] << 8;
      rate = d[p + 12] | d[p + 13] << 8 | d[p + 14] << 16 | (uint32_t)d[p + 15] << 24;
      bits = d[p + 22] | d[p + 23] << 8;
    } else if (!memcmp(d + p, "data", 4)) {
      data = d + p + 8;
      len = min<uint32_t>(l, n - (p + 8));
      break;
    }
    p += 8 + l + (l & 1);
  }
  return data && (bits == 8 || bits == 16) && rate >= 4000 && rate <= 48000 && ch >= 1;
}

static void playClip(const char* name) {
  String path = "/voice/" + cfg.voicePack + "/" + name + ".wav";
  uint8_t* file = nullptr;
  size_t n = 0;
  {
    storage::Guard g;
    if (!storage::sdOk()) return;
    File f = SD.open(path, FILE_READ);
    if (!f) {
      Serial.printf("[audio] missing %s\n", path.c_str());
      return;
    }
    n = min<size_t>(f.size(), 200 * 1024);
    file = (uint8_t*)malloc(n);
    if (file) f.read(file, n);
    f.close();
  }
  if (!file) return;
  const uint8_t* data;
  uint32_t len, rate;
  uint16_t bits, ch;
  if (parseWav(file, n, data, len, rate, bits, ch)) {
    uint32_t frame = ch * bits / 8, frames = len / frame;
    uint8_t* out = (uint8_t*)malloc(frames);
    if (out) {
      for (uint32_t i = 0; i < frames; i++) {
        const uint8_t* s = data + i * frame;
        int c = bits == 8 ? (int)s[0] - 128 : (int16_t)(s[0] | s[1] << 8) >> 8;
        out[i] = scaleSample(c);
      }
      free(file);
      file = nullptr;
      rampTo(128);
      playRaw(out, frames, rate);
      free(out);
    }
  } else {
    Serial.printf("[audio] unsupported WAV %s\n", path.c_str());
  }
  free(file);
}

static void playTone(int freq, int ms) {
  const uint32_t rate = 16000;
  uint32_t n = rate * ms / 1000;
  uint8_t* b = (uint8_t*)malloc(n);
  if (!b) return;
  uint32_t half = rate / (2 * max(freq, 50));
  for (uint32_t i = 0; i < n; i++) {
    int env = min<uint32_t>(min<uint32_t>(i, n - i), 80);  // short fade in/out: no clicks
    b[i] = scaleSample(((i / half) & 1 ? 55 : -55) * env / 80);
  }
  rampTo(128);
  playRaw(b, n, rate);
  free(b);
}

static void task(void*) {
  Item it;
  for (;;) {
    if (xQueueReceive(queue, &it, pdMS_TO_TICKS(150)) != pdTRUE) {
      if (level) rampTo(0);  // idle: bring the DAC down quietly
      playing = false;
      continue;
    }
    playing = true;
    if (it.type == T_TONE) playTone(it.freq, it.ms);
    else if (it.type == T_CLIP) playClip(it.name);
    else vTaskDelay(pdMS_TO_TICKS(it.ms));
  }
}

static void push(Type t, const char* name = "", int freq = 0, int ms = 0) {
  if (!queue) return;
  Item it{t, (uint16_t)freq, (uint16_t)ms, {0}};
  strlcpy(it.name, name, sizeof(it.name));
  xQueueSend(queue, &it, 0);
}

// ---------------------------------------------------------------- public
void begin() {
  dac_output_enable(DAC_CHANNEL_2);
  dac_output_voltage(DAC_CHANNEL_2, 0);
  timer = timerBegin(1, 80, true);  // 1 MHz tick
  timerAttachInterrupt(timer, &onTimer, true);
  queue = xQueueCreate(40, sizeof(Item));
  xTaskCreatePinnedToCore(task, "audio", 4096, nullptr, 3, nullptr, 1);
}

void installVoiceFiles() {
  storage::Guard g;
  if (!storage::sdOk()) return;
  int written = 0;
  for (const VoiceClip& v : VOICE_CLIPS) {
    if (SD.exists(v.path)) continue;
    String dir = String(v.path).substring(0, String(v.path).lastIndexOf('/'));
    if (!SD.exists("/voice")) SD.mkdir("/voice");
    if (!SD.exists(dir)) SD.mkdir(dir);
    File f = SD.open(v.path, FILE_WRITE);
    if (!f) continue;
    f.write(v.data, v.len);
    f.close();
    written++;
  }
  if (written) Serial.printf("[audio] installed %d voice files to SD\n", written);
}

void beep(int freq, int ms) {
  if (cfg.sound) push(T_TONE, "", freq, ms);
}
void click() { beep(1400, 18); }

bool voiceAvailable() {
  storage::Guard g;
  return storage::sdOk() && SD.exists("/voice/" + cfg.voicePack + "/1000.wav");
}

static bool voiceOn() { return cfg.sound && cfg.voice && voiceAvailable(); }

void sayPaid(double amount) {
  if (!cfg.sound) return;
  push(T_TONE, "", 1568, 90);
  push(T_TONE, "", 2093, 140);
  if (!voiceOn()) {
    push(T_TONE, "", 2637, 200);
    return;
  }
  push(T_PAUSE, "", 0, 120);
  push(T_CLIP, "received");
  push(T_PAUSE, "", 0, 60);
  for (const std::string& w : lao::numberClips((uint64_t)(amount + 0.5))) push(T_CLIP, w.c_str());
  push(T_CLIP, cfg.currency == "THB" ? "baht" : "kip");
}

void sayScan() {
  if (voiceOn()) push(T_CLIP, "scan");
  else beep(1200, 60);
}

void sayTimeout() {
  if (!cfg.sound) return;
  push(T_TONE, "", 440, 160);
  if (voiceOn()) push(T_CLIP, "timeout");
}

void sayThanks() {
  if (voiceOn()) push(T_CLIP, "thanks");
}

void stop() {
  if (queue) xQueueReset(queue);
}

bool busy() { return playing || (queue && uxQueueMessagesWaiting(queue)); }

}  // namespace audio
