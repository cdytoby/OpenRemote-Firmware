#include "storage/sd_tree.h"

#include <Arduino.h>
#include <SD.h>

void deleteSdTree(const String &path) {
  File root = SD.open(path);
  if (!root) return;
  if (!root.isDirectory()) {
    root.close();
    SD.remove(path);
    return;
  }
  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    String child = entry.path();
    bool directory = entry.isDirectory();
    entry.close();
    if (directory) deleteSdTree(child);
    else SD.remove(child);
  }
  root.close();
  if (path != "/") SD.rmdir(path);
}

bool copySdFile(const String &sourcePath, const String &destinationPath) {
  File source = SD.open(sourcePath, FILE_READ);
  if (!source || source.isDirectory()) {
    if (source) source.close();
    return false;
  }
  SD.remove(destinationPath);
  File destination = SD.open(destinationPath, FILE_WRITE);
  if (!destination) {
    source.close();
    return false;
  }
  uint8_t buffer[1024];
  bool ok = true;
  while (source.available()) {
    size_t count = source.read(buffer, sizeof(buffer));
    if (!count || destination.write(buffer, count) != count) {
      ok = false;
      break;
    }
    delay(1);
  }
  source.close();
  destination.close();
  if (!ok) SD.remove(destinationPath);
  return ok;
}
