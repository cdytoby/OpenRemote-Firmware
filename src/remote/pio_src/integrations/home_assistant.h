#pragma once

#include <Arduino.h>

#include "model/device.h"

extern bool haDirectOwnsRadio;
extern bool haEnabled;
extern String haBaseUrl;
extern String haToken;

String normaliseHomeAssistantUrl(const String &raw);
bool homeAssistantConfigured();
int homeAssistantRequest(const char *method, const String &path, const String &body,
                         String &response, String &error);
void serviceHomeAssistantLive(uint32_t now);
bool transmitHomeAssistantCommand(const DeviceCommand &command);
