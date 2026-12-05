#include "storage.h"

#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <time.h>

#include <algorithm>

namespace storage {

static SPIClass sdSpi(VSPI);
static bool sdMounted = false;
static SemaphoreHandle_t sdMutex = nullptr;
static std::vector<TxRecord> ram;  // recent sales (also used when there is no SD card)
static const char* TX_PATH = "/transactions.csv";

static String statsDate;
static double statsTotal = 0;
static uint32_t statsCount = 0;

void lock() {
  if (sdMutex) xSemaphoreTakeRecursive(sdMutex, portMAX_DELAY);
}
void unlock() {
  if (sdMutex) xSemaphoreGiveRecursive(sdMutex);
}

static void prepareCard() {
  if (!sdMounted) return;
  Serial.printf("[sd] card OK, %llu MB, type %d\n", SD.cardSize() / (1024 * 1024), SD.cardType());
  if (!SD.exists(TX_PATH)) {
    File f = SD.open(TX_PATH, FILE_WRITE);
    if (f) {
      f.println("time,ref,amount,status,method");
      f.close();
    }
  }
  if (!SD.exists("/gateways")) SD.mkdir("/gateways");
}

bool begin() {
  sdMutex = xSemaphoreCreateRecursiveMutex();
  Guard g;
  sdSpi.begin(18, 19, 23, 5);
  sdMounted = SD.begin(5, sdSpi, 20000000);
  if (sdMounted) prepareCard();
  else Serial.println("[sd] no card / not FAT32 - using internal flash only");

  Preferences p;
  p.begin("cydstats", false);
  statsDate = p.getString("date", "");
  statsTotal = p.getDouble("total", 0);
  statsCount = p.getUInt("count", 0);
  p.end();
  return sdMounted;
}

bool sdOk() { return sdMounted; }

// Creates a FAT32 volume on a card that has none (exFAT/NTFS/blank) - erases it.
// Only called after the owner confirms. A card that is already FAT32 is left untouched.
bool formatCard() {
  Guard g;
  if (sdMounted) return true;
  SD.end();
  sdMounted = SD.begin(5, sdSpi, 20000000, "/sd", 5, true);  // format_if_empty -> f_mkfs
  Serial.printf("[sd] format %s\n", sdMounted ? "OK" : "FAILED (no card?)");
  prepareCard();
  return sdMounted;
}

String readFile(const char* path) {
  Guard g;
  if (!sdMounted || !SD.exists(path)) return "";
  File f = SD.open(path, FILE_READ);
  if (!f) return "";
  String s = f.readString();
  f.close();
  return s;
}

bool writeFile(const char* path, const String& data) {
  Guard g;
  if (!sdMounted) return false;
  File f = SD.open(path, FILE_WRITE);
  if (!f) return false;
  f.print(data);
  f.close();
  return true;
}

bool removeFile(const char* path) {
  Guard g;
  return sdMounted && SD.remove(path);
}

std::vector<String> listDir(const char* dir, const char* ext) {
  Guard g;
  std::vector<String> out;
  if (!sdMounted) return out;
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) return out;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = f.name();
    if (!f.isDirectory() && n.endsWith(ext)) out.push_back(String(dir) + "/" + n.substring(n.lastIndexOf('/') + 1));
    f.close();
  }
  d.close();
  return out;
}

void logTx(const TxRecord& r) {
  Guard g;
  ram.insert(ram.begin(), r);
  if (ram.size() > 30) ram.pop_back();
  if (!sdMounted) return;
  File f = SD.open(TX_PATH, FILE_APPEND);
  if (!f) return;
  f.printf("%s,%s,%.2f,%s,%s\n", r.time.c_str(), r.ref.c_str(), r.amount, r.status.c_str(), r.method.c_str());
  f.close();
}

static bool parseLine(const String& line, TxRecord& r) {
  int c1 = line.indexOf(','), c2 = line.indexOf(',', c1 + 1), c3 = line.indexOf(',', c2 + 1),
      c4 = line.indexOf(',', c3 + 1);
  if (c1 < 0 || c2 < 0 || c3 < 0 || c4 < 0) return false;
  r.time = line.substring(0, c1);
  r.ref = line.substring(c1 + 1, c2);
  r.amount = line.substring(c2 + 1, c3).toDouble();
  r.status = line.substring(c3 + 1, c4);
  r.method = line.substring(c4 + 1);
  r.method.trim();
  return true;
}

std::vector<TxRecord> history(size_t maxItems) {
  Guard g;
  if (!sdMounted) return std::vector<TxRecord>(ram.begin(), ram.begin() + min(maxItems, ram.size()));
  std::vector<TxRecord> ring;
  File f = SD.open(TX_PATH, FILE_READ);
  if (!f) return ring;
  const size_t tailBytes = 64 * maxItems + 256;  // only scan the tail of big files
  if (f.size() > tailBytes) {
    f.seek(f.size() - tailBytes);
    f.readStringUntil('\n');
  }
  while (f.available()) {
    String line = f.readStringUntil('\n');
    TxRecord r;
    if (line.startsWith("time,") || !parseLine(line, r)) continue;
    ring.push_back(r);
    if (ring.size() > maxItems) ring.erase(ring.begin());
  }
  f.close();
  std::reverse(ring.begin(), ring.end());
  return ring;
}

void clearHistory() {
  Guard g;
  ram.clear();
  if (sdMounted) {
    SD.remove(TX_PATH);
    prepareCard();
  }
  statsTotal = 0;
  statsCount = 0;
  Preferences p;
  p.begin("cydstats", false);
  p.putDouble("total", 0);
  p.putUInt("count", 0);
  p.putUInt("seq", 0);
  p.end();
}

static void rollDate() {
  String today = todayString();
  if (today.length() && today != statsDate) {
    statsDate = today;
    statsTotal = 0;
    statsCount = 0;
  }
}

void addToToday(double amount) {
  rollDate();
  statsTotal += amount;
  statsCount++;
  Preferences p;
  p.begin("cydstats", false);
  p.putString("date", statsDate);
  p.putDouble("total", statsTotal);
  p.putUInt("count", statsCount);
  p.end();
}

double todayTotal() {
  rollDate();
  return statsTotal;
}
uint32_t todayCount() {
  rollDate();
  return statsCount;
}

static bool localTime(struct tm& t) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;  // clock not synced yet
  localtime_r(&now, &t);
  return true;
}

String nowString() {
  struct tm t;
  if (!localTime(t)) return "-";
  char b[20];
  strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &t);
  return b;
}

String todayString() {
  struct tm t;
  if (!localTime(t)) return "";
  char b[12];
  strftime(b, sizeof(b), "%Y-%m-%d", &t);
  return b;
}

uint32_t nextSeq() {
  Preferences p;
  p.begin("cydstats", false);
  uint32_t s = p.getUInt("seq", 0) + 1;
  p.putUInt("seq", s);
  p.end();
  return s;
}

}  // namespace storage
