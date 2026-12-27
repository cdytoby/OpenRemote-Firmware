#include "backup/backup_files.h"

#include <Arduino.h>
#include <SD.h>

#include "storage/sd_tree.h"
#include "ui/backup_progress.h"

/*
  Paths that must never enter a backup, whatever asks.

  /irdb holds the infrared database, which is over 200MB. It is not user
  configuration - it is a redistributable asset rebuilt by OpenRemote Studio at
  any time - and putting it in a backup would produce a file no phone could
  download, no SD card could spare room for, and no restore could finish. One
  accidental "/irdb" in a folder list would do it.

  So this is enforced in the two functions that actually walk the card rather
  than in the lists that call them. A future caller cannot reintroduce it by
  naming the wrong folder, because the copy and the encoder both refuse.
*/
bool isBackupExcludedPath(const String &path) {
  if (path == "/irdb" || path.startsWith("/irdb/")) return true;
  // Scratch space, and the staged copies backups themselves live in - copying
  // either into a backup would nest a backup inside a backup.
  if (path == "/tmp" || path.startsWith("/tmp/")) return true;
  if (path == "/backups" || path.startsWith("/backups/")) return true;
  return false;
}

bool copySdTree(const String &sourcePath, const String &destinationPath) {
  if (isBackupExcludedPath(sourcePath)) {
    Serial.printf("Backup: refusing to copy %s - excluded from backups\n",
                  sourcePath.c_str());
    return true;   // Not an error: the caller asked for something deliberately skipped.
  }
  File source = SD.open(sourcePath);
  if (!source) return false;
  if (!source.isDirectory()) {
    source.close();
    return copySdFile(sourcePath, destinationPath);
  }
  if (!SD.exists(destinationPath) && !SD.mkdir(destinationPath)) {
    source.close();
    return false;
  }
  bool ok = true;
  while (true) {
    File entry = source.openNextFile();
    if (!entry) break;
    String entryPath = entry.path();
    String name = entryPath.substring(entryPath.lastIndexOf('/') + 1);
    bool directory = entry.isDirectory();
    entry.close();
    if (!name.length()) continue;
    String destination = destinationPath + "/" + name;
    ok = (directory ? copySdTree(entryPath, destination)
                    : copySdFile(entryPath, destination)) && ok;
    advanceLcdBackupProgress();
  }
  source.close();
  return ok;
}

uint16_t countSdFiles(const String &path) {
  File root = SD.open(path);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return 0;
  }
  uint16_t count = 0;
  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    String child = entry.path();
    bool directory = entry.isDirectory();
    entry.close();
    count += directory ? countSdFiles(child) : 1;
  }
  root.close();
  return count;
}
