#pragma once

#include <Arduino.h>

#include "web/remote_web_server.h"

extern RemoteWebServer webServer;
extern volatile bool webServerStarted;
extern bool webServerStartFailed;

void requestWebServerListen(bool rebind = false);
bool requestWebServerStopAndWait(uint32_t timeoutMs = 1800UL);
void endWebServer(uint32_t timeoutMs);
