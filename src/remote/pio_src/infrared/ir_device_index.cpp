#include "infrared/ir_device_index.h"

#include <Arduino.h>
#include <SD.h>

#include "storage/sd_card.h"

uint16_t countSavedIrDeviceFiles() {
  if (!sdReady) return 0;
  uint16_t count = 0;
  if (SD.exists(DEVICE_INDEX_PATH)) {
    File index = SD.open(DEVICE_INDEX_PATH, FILE_READ);
    while (index && index.available()) {
      String path = index.readStringUntil('\n');
      path.trim();
      if (path.endsWith(".ir") && SD.exists(path)) count++;
    }
    if (index) index.close();
    if (count) return count;
  }

  File root = SD.open("/devices");
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return 0;
  }
  File entry = root.openNextFile();
  while (entry) {
    String name = entry.name();
    name.toLowerCase();
    if (!entry.isDirectory() && name.endsWith(".ir")) count++;
    entry.close();
    entry = root.openNextFile();
  }
  root.close();
  return count;
}

void rememberSavedIrDeviceFile(const String &path) {
  if (!sdReady || !path.endsWith(".ir")) return;
  bool found = false;
  String existing;
  if (SD.exists(DEVICE_INDEX_PATH)) {
    File index = SD.open(DEVICE_INDEX_PATH, FILE_READ);
    while (index && index.available()) {
      String line = index.readStringUntil('\n');
      line.trim();
      if (!line.length()) continue;
      if (line == path) found = true;
      existing += line + "\n";
    }
    if (index) index.close();
  }
  if (!found) existing += path + "\n";
  SD.remove(DEVICE_INDEX_PATH);
  File index = SD.open(DEVICE_INDEX_PATH, FILE_WRITE);
  if (index) {
    index.print(existing);
    index.close();
  }
}

void forgetSavedIrDeviceFile(const String &path) {
  if (!sdReady || !SD.exists(DEVICE_INDEX_PATH)) return;
  String remaining;
  File index = SD.open(DEVICE_INDEX_PATH, FILE_READ);
  while (index && index.available()) {
    String line = index.readStringUntil('\n');
    line.trim();
    if (line.length() && line != path) remaining += line + "\n";
  }
  if (index) index.close();
  SD.remove(DEVICE_INDEX_PATH);
  File replacement = SD.open(DEVICE_INDEX_PATH, FILE_WRITE);
  if (replacement) {
    replacement.print(remaining);
    replacement.close();
  }
}
