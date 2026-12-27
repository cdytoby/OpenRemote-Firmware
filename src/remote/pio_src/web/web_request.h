#pragma once

#include <Arduino.h>

bool requestFromSetupAp();
bool requestAuthorized();
void sendJson(int status, const String &body);
String webConfigUrl();
