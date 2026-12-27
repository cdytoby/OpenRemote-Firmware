#pragma once

#include <Arduino.h>

#include "model/device.h"

extern String homebridgeAddress;
extern String homebridgeUsername;
extern String homebridgePassword;
extern String homebridgeToken;

String normaliseHomebridgeAddress(String address);
bool homebridgeLogin(const String &address, const String &username,
                     const String &password, String &token, String &error);
bool homebridgeAuthorizedRequest(const char *method, const String &path,
                                 const String &payload, String &response,
                                 int &status, String &error);
bool transmitHomebridgeCommand(const DeviceCommand &command);
