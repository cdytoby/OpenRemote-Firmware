#pragma once

#include <Arduino.h>
#include <Preferences.h>

static const char *const PREFERENCES_NAMESPACE = "openremote";

extern Preferences preferences;

void loadSettings();
void saveHomeAssistantCredentials(const String &baseUrl, const String &token);
void saveMqttCredentials(const String &host, uint16_t port, const String &username,
                         const String &password, const String &clientId);
void saveHomebridgeCredentials(const String &address, const String &username,
                               const String &password);
void saveSettings();
void cacheSettings();
