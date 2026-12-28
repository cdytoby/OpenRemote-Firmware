#include "backup/backup_list.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <ctype.h>

#include "backup/backup_restore.h"
#include "settings/user_settings.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_files.h"

LcdBackupEntry lcdBackupEntries[MAX_LCD_BACKUPS] = {};
uint8_t lcdBackupCount = 0;

static void formatBackupDisplayDate(const char *exportedAt, char *output, size_t outputSize) {
  int year = 0, month = 0, day = 0, hour = 0, minute = 0;
  if (exportedAt && sscanf(exportedAt, "%d-%d-%dT%d:%d", &year, &month, &day, &hour, &minute) == 5) {
    static const char *months[] = {
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    if (clock24Hour) {
      snprintf(output, outputSize, "%02d %s %04d  %02d:%02d",
               day, months[constrain(month, 1, 12) - 1], year, hour, minute);
    } else {
      int displayHour = hour % 12;
      if (!displayHour) displayHour = 12;
      snprintf(output, outputSize, "%02d %s %04d  %d:%02d %s",
               day, months[constrain(month, 1, 12) - 1], year,
               displayHour, minute, hour >= 12 ? "PM" : "AM");
    }
  } else {
    strlcpy(output, "Date unavailable", outputSize);
  }
}

/*
  Pulls one short "key":"value" out of the start of a backup file.

  Listing backups used to read every file into PSRAM in full and parse it, to
  recover two short strings that sit in the first two hundred bytes. On this
  card that meant reading 13MB to draw a list of three - about ten seconds
  before the Backup/Restore screen would even appear - and worse, a file big
  enough that the PSRAM allocation failed was silently dropped from the list.
  That is why a 6.78MB backup and a freshly created one were both missing while
  two smaller ones showed: the backup had been written correctly, the listing
  simply could not read it back.

  Both writers - createLcdFullBackup() here and backupAllCategories() in
  WebConfig - put format, version, appVersion, category and exportedAt at the
  very top of the object, so a fixed head is always enough. Deliberately a
  plain scan rather than a JSON parse: a truncated prefix is not valid JSON and
  cannot be parsed, which is the whole reason the file was being read whole.
*/
bool backupHeadValue(const char *head, const char *key, char *out, size_t outSize) {
  if (!head || !key || !out || outSize < 2) return false;
  char needle[32];
  snprintf(needle, sizeof(needle), "\"%s\"", key);
  const char *at = strstr(head, needle);
  if (!at) return false;
  at = strchr(at + strlen(needle), ':');
  if (!at) return false;
  at++;
  while (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n') at++;
  if (*at != '"') return false;
  at++;
  size_t i = 0;
  while (*at && *at != '"' && i + 1 < outSize) out[i++] = *at++;
  out[i] = '\0';
  return i > 0;
}

/*
  The numeric counterpart, scoped to a section.

  Needed because the counts are what the restore list shows - "9 devices,
  4 activities" - and 5.02 stopped reading them the moment it stopped parsing
  whole files, so every backup reported zero of everything. The block sits at
  byte 155 of a real backup and ends before 300, well inside the head that is
  already being read, so nothing extra is fetched to recover it.

  `section` anchors the search: "devices" appears again further down the file in
  data and deviceFiles, and without the anchor the first match after the start
  would not reliably be the one in counts.
*/
long backupHeadNumber(const char *head, const char *section, const char *key) {
  if (!head || !key) return 0;
  const char *from = head;
  if (section) {
    from = strstr(head, section);
    if (!from) return 0;
  }
  char needle[32];
  snprintf(needle, sizeof(needle), "\"%s\"", key);
  const char *at = strstr(from, needle);
  if (!at) return 0;
  at = strchr(at + strlen(needle), ':');
  if (!at) return 0;
  at++;
  while (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n') at++;
  if (*at < '0' || *at > '9') return 0;
  return strtol(at, nullptr, 10);
}

// Reads the first bytes of an open file into a caller-owned buffer.
size_t readFileHead(File &file, char *buffer, size_t capacity) {
  if (!file || capacity < 2) return 0;
  file.seek(0);
  int got = file.read((uint8_t *)buffer, capacity - 1);
  if (got < 0) got = 0;
  buffer[got] = '\0';
  return (size_t)got;
}

void loadLcdBackupEntries() {
  lcdBackupCount = 0;
  File root = SD.open("/backups");
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return;
  }
  while (lcdBackupCount < MAX_LCD_BACKUPS) {
    File entry = root.openNextFile();
    if (!entry) break;
    if (!entry.isDirectory()) {
      String path = entry.path();
      String name = path.substring(path.lastIndexOf('/') + 1);
      String lower = name;
      lower.toLowerCase();
      if (lower.endsWith(".json") || lower.endsWith(".ir")) {
        char head[768];
        readFileHead(entry, head, sizeof(head));
        char category[40] = "";
        char exportedAt[48] = "";
        bool read = backupHeadValue(head, "category", category, sizeof(category)) &&
                    backupHeadValue(head, "exportedAt", exportedAt, sizeof(exportedAt));
        if (!read) {
          // Something this firmware did not write, or a shape it does not know.
          // Small enough to parse properly is worth one full read; anything
          // larger is skipped rather than risking the allocation that used to
          // drop big backups from the list without a word.
          size_t fileSize = (size_t)entry.size();
          if (fileSize && fileSize < 512UL * 1024UL) {
            JsonDocument filter;
            filter["category"] = true;
            filter["exportedAt"] = true;
            size_t rawSize = 0;
            entry.seek(0);
            uint8_t *raw = readSdFileToPsramBuffer(entry, rawSize);
            JsonDocument summary(&psramJsonAllocator);
            DeserializationError jsonError = raw
              ? deserializeJson(summary, raw, rawSize, DeserializationOption::Filter(filter))
              : DeserializationError::EmptyInput;
            if (raw) free(raw);
            if (!jsonError) {
              strlcpy(category, summary["category"] | "", sizeof(category));
              strlcpy(exportedAt, summary["exportedAt"] | "", sizeof(exportedAt));
              read = category[0] != '\0';
            }
          }
        }
        // Category exports are now restorable, so listing only full backups
        // here would leave them invisible on the remote itself.
        if (read && (strcmp(category, "full-backup") == 0 ||
                     backupCategoryIsRestorable(category))) {
          LcdBackupEntry &backup = lcdBackupEntries[lcdBackupCount++];
          strlcpy(backup.name, name.c_str(), sizeof(backup.name));
          strlcpy(backup.exportedAt, exportedAt, sizeof(backup.exportedAt));
          formatBackupDisplayDate(backup.exportedAt, backup.displayDate, sizeof(backup.displayDate));
          strlcpy(backup.category, category, sizeof(backup.category));
        }
      }
    }
    entry.close();
  }
  root.close();

  for (uint8_t i = 0; i < lcdBackupCount; i++) {
    for (uint8_t j = i + 1; j < lcdBackupCount; j++) {
      if (strcmp(lcdBackupEntries[j].exportedAt, lcdBackupEntries[i].exportedAt) > 0) {
        LcdBackupEntry temporary = lcdBackupEntries[i];
        lcdBackupEntries[i] = lcdBackupEntries[j];
        lcdBackupEntries[j] = temporary;
      }
    }
  }
}

String sanitizeBackupFileName(String name) {
  int slash = max(name.lastIndexOf('/'), name.lastIndexOf('\\'));
  if (slash >= 0) name = name.substring(slash + 1);
  String output;
  output.reserve(64);
  for (size_t i = 0; i < name.length() && output.length() < 60; i++) {
    char c = name[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') output += c;
  }
  String lower = output;
  lower.toLowerCase();
  bool allowed = lower.endsWith(".json") || lower.endsWith(".ir") ||
                 lower.endsWith(".txt") || lower.endsWith(".gc") ||
                 lower.endsWith(".gcir");
  return allowed ? output : "";
}
