#pragma once

#include <Arduino.h>

#include "model/device.h"

extern String homebridgeAddress;
extern String homebridgeUsername;
extern String homebridgePassword;

String normaliseHomebridgeAddress(String address);
bool homebridgeLogin(const String &address, const String &username,
                     const String &password, String &token, String &error,
                     unsigned long deadlineMs = 0);

struct HomebridgeLogin {
  String address;
  String username;
  String password;
};

HomebridgeLogin savedHomebridgeLogin();
// The session token, used by both the web server and the network task.
void setHomebridgeToken(const String &token);
// Wi-Fi has to be connected. limitMs 0: only the limits of each request.
bool homebridgeAuthorizedRequest(const HomebridgeLogin &login, const char *method,
                                 const String &path, const String &payload, String &response,
                                 int &status, String &error, uint32_t limitMs = 0);
bool sendHomebridgeCommand(const HomebridgeLogin &login, const DeviceCommand &command,
                           uint32_t limitMs, String &error);
