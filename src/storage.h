#pragma once
#include <Arduino.h>
#include <vector>

struct TxRecord {
  String time;    // "2026-12-04 14:03" or "-" if clock not synced
  String ref;
  double amount;
  String status;  // paid / cancelled / expired / failed
  String method;  // gateway / manual / web / api / late
};

namespace storage {
bool begin();          // mounts SD card (VSPI pins 18/19/23/5)
bool sdOk();
bool formatCard();     // FAT32-format a card that has no FAT volume (erases it!)

// The SD card is used by several tasks (UI, audio, web) - hold this while touching it.
void lock();
void unlock();
struct Guard {
  Guard() { lock(); }
  ~Guard() { unlock(); }
};

String readFile(const char* path);
bool writeFile(const char* path, const String& data);
bool removeFile(const char* path);
std::vector<String> listDir(const char* dir, const char* ext);

void logTx(const TxRecord& r);                       // SD csv + RAM ring
std::vector<TxRecord> history(size_t maxItems);      // newest first
void clearHistory();                                // delete all sales + today's totals

// Daily totals (kept in flash, reset when the date changes)
void addToToday(double amount);
double todayTotal();
uint32_t todayCount();

String nowString();   // local time or "-"
String todayString(); // "2026-12-04" or "" if clock unknown
uint32_t nextSeq();
}
