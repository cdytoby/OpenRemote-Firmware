#include "irdb/irdb_metadata.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "storage/sd_card.h"
#include "storage/sd_files.h"

static const size_t IRDB_INDEX_FOOTER_SIZE = 64;

char irdbBuildDate[28] = "Not installed";
uint32_t irdbDeviceCount = 0;

void loadIrdbMetadata() {
  strlcpy(irdbBuildDate, sdReady && SD.exists(IRDB_PATH) ? "Unknown build" : "Not installed",
          sizeof(irdbBuildDate));
  irdbDeviceCount = 0;
  if (!sdReady) return;

  /*
    Prefer the copy inside OpenRemote.irdb.

    Studio writes a Database Manifest.json beside the database, but the whole
    point of embedding the index is that one file is enough - and someone who
    copies only OpenRemote.irdb would otherwise see "Unknown build" and no
    device count, on a database that is perfectly complete. Read it from the
    file itself and fall back to a manifest only when this database predates
    the embedded form.
  */
  IrdbEmbeddedIndex embedded;
  if (readIrdbEmbeddedIndex(embedded)) {
    if (embedded.deviceCount) irdbDeviceCount = embedded.deviceCount;
    if (embedded.metaLength && embedded.metaLength < 4096) {
      File dbFile = SD.open(IRDB_PATH, FILE_READ);
      if (dbFile && dbFile.seek((uint32_t)embedded.metaOffset)) {
        String blob;
        blob.reserve(embedded.metaLength + 1);
        for (uint32_t i = 0; i < embedded.metaLength; i++) {
          int c = dbFile.read();
          if (c < 0) break;
          blob += (char)c;
        }
        JsonDocument metaDoc;
        if (!deserializeJson(metaDoc, blob)) {
          const char *when = metaDoc["created_date"] | metaDoc["scrape_date_local"]
                           | metaDoc["database_version"] | "";
          if (when[0]) strlcpy(irdbBuildDate, when, sizeof(irdbBuildDate));
          uint32_t count = metaDoc["device_count"] | 0;
          if (count) irdbDeviceCount = count;
        }
      }
      if (dbFile) dbFile.close();
    }
    Serial.printf("IRDB metadata: %s, %lu devices (embedded)\n",
                  irdbBuildDate, (unsigned long)irdbDeviceCount);
    if (irdbDeviceCount) return;
  }

  const char *manifestPath = SD.exists(IRDB_MANIFEST_PATH)
    ? IRDB_MANIFEST_PATH
    : (SD.exists(IRDB_ALT_MANIFEST_PATH) ? IRDB_ALT_MANIFEST_PATH : nullptr);
  if (!manifestPath) return;

  File file = SD.open(manifestPath, FILE_READ);
  if (!file) return;
  size_t rawSize = 0;
  uint8_t *raw = readSdFileToPsramBuffer(file, rawSize);
  file.close();
  if (!raw) return;
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, raw, rawSize);
  free(raw);
  if (error) {
    Serial.printf("IRDB manifest parse failed: %s\n", error.c_str());
    return;
  }

  const char *created = doc["created_date"] | doc["scrape_date_local"] | doc["database_version"] | "";
  if (created[0]) strlcpy(irdbBuildDate, created, sizeof(irdbBuildDate));
  irdbDeviceCount = doc["device_count"] | 0;
  Serial.printf("IRDB metadata: %s, %lu devices\n", irdbBuildDate, (unsigned long)irdbDeviceCount);
}

/*
  Moves the database now on the card into the rollback folder.

  Also sweeps up the two legacy locations, so a card that has been through an
  older firmware stops carrying a stray 114MB copy - the /backups one in
  particular, which shows up among the user's own backups.
*/
bool rollbackExistingIrdb() {
  if (!SD.exists(IRDB_ROLLBACK_DIR)) SD.mkdir(IRDB_ROLLBACK_DIR);
  SD.remove("/backups/OpenRemote.previous.irdb");
  SD.remove("/irdb/OpenRemote.previous.irdb");
  SD.remove(IRDB_ROLLBACK_PATH);
  if (!SD.exists(IRDB_PATH)) return true;
  bool moved = SD.rename(IRDB_PATH, IRDB_ROLLBACK_PATH);
  Serial.printf("IRDB: previous database %s %s\n",
                moved ? "kept at" : "could NOT be moved to", IRDB_ROLLBACK_PATH);
  return moved;
}

/*
  The searchable index that OpenRemote Studio appends to OpenRemote.irdb.

  The remote used to need three things copied to its SD card - the database,
  search.jsonl, and a details/ folder holding one file per device, fourteen
  thousand of them. Studio's release notes only ever mentioned the database, so
  in practice the other two were never copied and WebConfig's IRDB search had
  nothing to read at all.

  Studio now appends the index to the end of the .irdb itself. SQLite takes its
  size from the page count in its own header and ignores anything after it, so
  the file remains a valid database that Studio opens exactly as before, while
  the remote - which does not parse SQLite - reads a fixed 64-byte footer at the
  very end to find the two appended sections.

      [ SQLite database       ]
      [ search section, JSONL ]  one compact line per device
      [ detail section, JSON  ]  full records, concatenated
      [ 64-byte footer        ]

  Each search line carries "o" and "l", the offset and length of that device's
  detail record within the detail section, so importing is one scan of the small
  section and then a single seek - never a walk of the whole database.
*/
bool readIrdbEmbeddedIndex(IrdbEmbeddedIndex &out) {
  if (!sdReady || !SD.exists(IRDB_PATH)) return false;
  File file = SD.open(IRDB_PATH, FILE_READ);
  if (!file) return false;
  uint64_t size = (uint64_t)file.size();
  if (size < IRDB_INDEX_FOOTER_SIZE) { file.close(); return false; }
  if (!file.seek((uint32_t)(size - IRDB_INDEX_FOOTER_SIZE))) { file.close(); return false; }
  uint8_t footer[IRDB_INDEX_FOOTER_SIZE];
  int got = file.read(footer, sizeof(footer));
  file.close();
  if (got != (int)sizeof(footer)) return false;
  static const uint8_t magic[8] = {'O','R','I','D','X','1',0,0};
  if (memcmp(footer, magic, sizeof(magic)) != 0) return false;
  memcpy(&out.searchOffset, footer + 8, 8);
  memcpy(&out.searchLength, footer + 16, 8);
  memcpy(&out.detailOffset, footer + 24, 8);
  memcpy(&out.detailLength, footer + 32, 8);
  memcpy(&out.deviceCount, footer + 40, 4);
  memcpy(&out.formatVersion, footer + 44, 4);
  if (out.formatVersion >= 2) {
    memcpy(&out.metaOffset, footer + 52, 8);
    memcpy(&out.metaLength, footer + 60, 4);
  }
  // Every section must lie inside the file and before the footer. A truncated
  // or half-copied database would otherwise send the reader seeking into
  // nothing, and an index that cannot be trusted is worse than no index.
  uint64_t limit = size - IRDB_INDEX_FOOTER_SIZE;
  if (out.formatVersion < 1 || out.formatVersion > 3) return false;
  if (out.searchOffset > limit || out.searchLength > limit - out.searchOffset) return false;
  if (out.detailOffset > limit || out.detailLength > limit - out.detailOffset) return false;
  if (out.metaLength && (out.metaOffset > limit || out.metaLength > limit - out.metaOffset)) {
    // A bad metadata pointer costs only the description, so drop it and keep
    // the index rather than refusing a database that is otherwise fine.
    out.metaOffset = 0;
    out.metaLength = 0;
  }
  out.present = out.searchLength > 0;
  return out.present;
}

bool irdbSearchAvailable() {
  IrdbEmbeddedIndex index;
  if (readIrdbEmbeddedIndex(index)) return true;
  return sdReady && SD.exists(IRDB_SEARCH_INDEX_PATH);
}

bool irdbDetailAvailable() {
  IrdbEmbeddedIndex index;
  if (readIrdbEmbeddedIndex(index)) return index.detailLength > 0;
  return sdReady && SD.exists(IRDB_DETAIL_DIR);
}
