#pragma once

#include <Arduino.h>

#include "model/device.h"

extern bool haEnabled;
extern String haBaseUrl;
extern String haToken;

String normaliseHomeAssistantUrl(const String &raw);
bool homeAssistantConfigured();
int homeAssistantRequest(const char *method, const String &path, const String &body,
                         String &response, String &error);

// One request, with its own copy of the login: the network task sends it while
// the settings may change.
struct HomeAssistantCall {
  String url;
  String token;
  String body;
};

bool prepareHomeAssistantCall(const DeviceCommand &command, HomeAssistantCall &call);
HomeAssistantCall homeAssistantStateCall(const String &entityId);
// Does not wait until Home Assistant is done; true once it has the command.
bool sendHomeAssistantCall(const HomeAssistantCall &call, uint32_t limitMs, String &error);
bool readHomeAssistantState(const HomeAssistantCall &call, const String &entityId, String &error);
uint8_t collectHomeAssistantEntities(const char *entities[], uint8_t maximum);
