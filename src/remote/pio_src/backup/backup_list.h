#pragma once

#include <Arduino.h>
#include <SD.h>

static const uint8_t MAX_LCD_BACKUPS = 16;

struct LcdBackupEntry {
  char name[64];
  char exportedAt[32];
  char displayDate[40];
  // The list is no longer full backups only, and "Restore full backup?" over
  // a devices-only export would describe the wrong thing entirely.
  char category[20];
};

extern LcdBackupEntry lcdBackupEntries[MAX_LCD_BACKUPS];
extern uint8_t lcdBackupCount;

bool backupHeadValue(const char *head, const char *key, char *out, size_t outSize);
long backupHeadNumber(const char *head, const char *section, const char *key);
size_t readFileHead(File &file, char *buffer, size_t capacity);
void loadLcdBackupEntries();
String sanitizeBackupFileName(String name);
