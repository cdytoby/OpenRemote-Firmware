#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

/*
  Custom names for .ir-file devices.

  A device imported from Studio or the IR database lives only as
  /devices/<name>_<hash>.ir, and its display name was always derived from that
  filename by irDeviceDisplayName(). Renaming it in WebConfig changed nothing on
  the remote: buildRuntimePayload() strips fileBacked devices from runtime.json
  by design, so the new name lived in one browser tab and nowhere else. It
  looked like it had stuck - until a restore rebuilt the model from the files
  and every device came back with its original filename, which is exactly how it
  was reported ("Fetch TV" returning as "etch Fetch TV Box AUS").

  So the name is stored as its own small map, keyed by file path, inside
  settings - which means the 4.33 post-sync rewrite protects it from being
  dropped on every sync, and it travels
  inside runtimeConfig in every backup without any further work.

  Keyed by path rather than by the derived name, because the filename carries a
  hash suffix and two devices can share a display name.
*/
static const uint8_t MAX_IR_NAME_OVERRIDES = 24;

struct IrDeviceNameOverride {
  char path[72];
  char name[32];
};

extern IrDeviceNameOverride irNameOverrides[MAX_IR_NAME_OVERRIDES];
extern uint8_t irNameOverrideCount;

String stableIrFileId(const char *prefix, const String &text);
String normaliseIrDevicePath(const String &name);
bool setIrDeviceNameOverride(const String &path, const String &name);
void loadIrDeviceNameOverrides(JsonObjectConst map);
String irDeviceDisplayName(const String &path);
uint8_t irFileDeviceLimit(JsonArrayConst configured);
void loadIrDeviceFilesIntoRuntime(uint8_t limit);
void appendIrDeviceFileSummaries(JsonArray target);
