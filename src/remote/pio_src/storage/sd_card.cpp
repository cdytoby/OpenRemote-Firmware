#include "storage/sd_card.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>

#include "hardware/pins.h"
#include "irdb/irdb_metadata.h"
#include "model/runtime_config.h"

bool sdReady = false;

char sdStatusText[64] = "Not checked";

SPIClass sdSpi(FSPI);

const char *sdFolders[] = {
  "/www",
  "/config",
  "/themes",
  "/themes/Default",
  "/themes/Custom",
  "/widgets",
  "/widgets/Wallpapers",
  "/icons",
  "/icons/Default",
  "/icons/Custom",
  "/devices",
  "/activities",
  "/macros",
  "/irdb",
  "/firmware",
  "/backups",
  "/logs",
  "/tmp"
};
const uint8_t SD_FOLDER_COUNT = sizeof(sdFolders) / sizeof(sdFolders[0]);

bool createSdFolderIfMissing(const char *path) {
  if (SD.exists(path)) return true;
  if (SD.mkdir(path)) {
    Serial.printf("SD folder created: %s\n", path);
    return true;
  }
  Serial.printf("SD folder failed: %s\n", path);
  return false;
}

bool initSdStorage() {
  strlcpy(sdStatusText, "Powering card", sizeof(sdStatusText));
  pinMode(PIN_SD_EN, OUTPUT);
  digitalWrite(PIN_SD_EN, LOW);
  delay(120);

  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  const uint32_t mountSpeeds[] = {20000000, 10000000, 4000000, 1000000};
  bool mounted = false;
  for (uint8_t i = 0; i < sizeof(mountSpeeds) / sizeof(mountSpeeds[0]); i++) {
    SD.end();
    delay(20);
    if (SD.begin(PIN_SD_CS, sdSpi, mountSpeeds[i])) {
      Serial.printf("SD card: mounted at %lu Hz\n", (unsigned long)mountSpeeds[i]);
      snprintf(sdStatusText, sizeof(sdStatusText), "Mounted at %lu MHz",
               (unsigned long)(mountSpeeds[i] / 1000000UL));
      mounted = true;
      break;
    }
    Serial.printf("SD card: mount failed at %lu Hz\n", (unsigned long)mountSpeeds[i]);
  }
  if (!mounted) {
    Serial.println("SD card: not mounted (use FAT32/MS-DOS FAT, not exFAT)");
    strlcpy(sdStatusText, "Mount failed at all SPI speeds", sizeof(sdStatusText));
    digitalWrite(PIN_SD_EN, HIGH);
    return false;
  }

  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("SD card: no card detected");
    strlcpy(sdStatusText, "Mounted bus, no card detected", sizeof(sdStatusText));
    SD.end();
    digitalWrite(PIN_SD_EN, HIGH);
    return false;
  }

  uint64_t cardSizeMb = SD.cardSize() / (1024ULL * 1024ULL);
  Serial.printf("SD card: mounted, %llu MB\n", cardSizeMb);
  snprintf(sdStatusText, sizeof(sdStatusText), "%llu MB mounted", cardSizeMb);

  bool foldersReady = true;
  for (uint8_t i = 0; i < SD_FOLDER_COUNT; i++) {
    foldersReady = createSdFolderIfMissing(sdFolders[i]) && foldersReady;
  }

  Serial.printf("SD folder bootstrap: %s\n", foldersReady ? "ready" : "incomplete");
  if (!foldersReady) strlcpy(sdStatusText, "Mounted, folder setup failed", sizeof(sdStatusText));
  return foldersReady;
}

/*
  Removes staging files an interrupted transfer left behind.

  Every large upload writes to /tmp and is only moved into place once it has
  arrived whole, which is what keeps a failed transfer from destroying the file
  it was replacing. The cost is that an abandoned one leaves its staged bytes on
  the card - a cancelled database upload was found sitting there at 19.9MB, and
  nothing would ever have removed it, because the session that owned it died
  with the reboot.

  Cleared at boot rather than on the next upload: the next upload might be a
  different target, and until then the space is simply gone. Only this
  directory, and only files, so nothing a user put on the card is at risk.
*/
void clearStaleUploadStaging() {
  if (!sdReady || !SD.exists("/tmp")) return;
  File directory = SD.open("/tmp");
  if (!directory || !directory.isDirectory()) {
    if (directory) directory.close();
    return;
  }
  uint32_t removed = 0;
  uint64_t freed = 0;
  while (true) {
    File entry = directory.openNextFile();
    if (!entry) break;
    String childPath = entry.path();
    bool regular = !entry.isDirectory();
    uint64_t size = regular ? (uint64_t)entry.size() : 0;
    entry.close();
    if (regular && SD.remove(childPath)) {
      removed++;
      freed += size;
    }
  }
  directory.close();
  if (removed) {
    Serial.printf("Startup: cleared %lu stale staging file(s) from /tmp, %.1f MB freed\n",
                  (unsigned long)removed, freed / 1048576.0);
  }

  /*
    Move a rollback database left by an older firmware into /irdb/Rollback.

    Two earlier locations existed, and one of them - /backups - put a 114MB
    file among the user's own backups, where it looked like one and quietly
    accounted for most of an SD card that had "only small backups" on it.
    Moved rather than deleted: it is still a usable rollback, it is just in the
    wrong place. Renames on the same volume, so nothing is copied.
  */
  const char *legacyRollbacks[] = {
    "/backups/OpenRemote.previous.irdb", "/irdb/OpenRemote.previous.irdb"
  };
  for (const char *legacy : legacyRollbacks) {
    if (!SD.exists(legacy)) continue;
    uint64_t size = 0;
    File probe = SD.open(legacy, FILE_READ);
    if (probe) { size = (uint64_t)probe.size(); probe.close(); }
    if (!SD.exists(IRDB_ROLLBACK_DIR)) SD.mkdir(IRDB_ROLLBACK_DIR);
    bool moved = !SD.exists(IRDB_ROLLBACK_PATH) && SD.rename(legacy, IRDB_ROLLBACK_PATH);
    if (!moved) moved = SD.remove(legacy);   // A newer rollback already exists.
    Serial.printf("Startup: %s rollback database from %s (%.1f MB)\n",
                  moved ? "relocated" : "could not relocate", legacy, size / 1048576.0);
  }
}

// One-shot boot diagnostic: reports card type/size/free space, the exact
// size of runtime.json, and how long a plain sequential read of it actually
// takes on THIS card. If the card itself has gone slow or marginal (worn,
// failing contacts, near-full filesystem), that would explain a watchdog
// trip regardless of firmware version or how the JSON is parsed afterwards -
// added after 2.45 (predates every JSON/backlight change this session)
// reproduced the same crash, which rules out this session's edits as the
// sole cause and points back at the card/file itself.
void diagnoseSdCardHealth() {
  const char *cardTypeName = "UNKNOWN";
  switch (SD.cardType()) {
    case CARD_NONE: cardTypeName = "NONE"; break;
    case CARD_MMC: cardTypeName = "MMC"; break;
    case CARD_SD: cardTypeName = "SDSC"; break;
    case CARD_SDHC: cardTypeName = "SDHC/SDXC"; break;
    default: break;
  }
  uint64_t cardSizeMb = SD.cardSize() / (1024ULL * 1024ULL);
  uint64_t totalMb = SD.totalBytes() / (1024ULL * 1024ULL);
  uint64_t usedMb = SD.usedBytes() / (1024ULL * 1024ULL);
  Serial.printf("SD health: type=%s size=%lluMB fsTotal=%lluMB fsUsed=%lluMB (%.1f%% full)\n",
                cardTypeName, cardSizeMb, totalMb, usedMb,
                totalMb ? (100.0 * usedMb / totalMb) : 0.0);

  if (!SD.exists(RUNTIME_CONFIG_PATH)) {
    Serial.println("SD health: runtime.json does not exist yet");
    return;
  }
  File file = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
  if (!file) {
    Serial.println("SD health: runtime.json exists but could not be opened");
    return;
  }
  size_t fileSize = file.size();
  uint8_t probe[4096];
  unsigned long start = millis();
  size_t totalRead = 0;
  size_t worstChunkMs = 0;
  while (totalRead < fileSize) {
    unsigned long chunkStart = millis();
    int chunk = file.read(probe, min(sizeof(probe), fileSize - totalRead));
    unsigned long chunkMs = millis() - chunkStart;
    if (chunkMs > worstChunkMs) worstChunkMs = chunkMs;
    if (chunk <= 0) break;
    totalRead += (size_t)chunk;
  }
  unsigned long elapsedMs = millis() - start;
  file.close();
  Serial.printf("SD health: runtime.json is %u bytes, read %u bytes in %lu ms "
                "(worst single 4KB read: %lu ms)%s\n",
                (unsigned)fileSize, (unsigned)totalRead, elapsedMs, worstChunkMs,
                totalRead != fileSize ? " -- SHORT READ, possible bad sector" : "");
}
