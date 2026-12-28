#pragma once

#include <Arduino.h>

static const char *const WEB_CONFIG_PATH = "/www/index.html";

extern bool webConfigUploadOk;

String installedWebConfigVersion();
void serveWebConfig();
bool uploadedWebConfigLooksValid(const String &path);
void recoverWebConfigIfIncomplete();
void handleWebConfigUploadData();
