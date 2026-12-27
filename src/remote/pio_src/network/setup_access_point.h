#pragma once

#include <Arduino.h>
#include <DNSServer.h>

extern DNSServer dnsServer;
extern bool dnsServerStarted;
extern bool setupApActive;
extern bool setupApPausedBle;
extern String setupApSsid;
extern String setupToken;

void ensureSetupIdentity();
void startSetupAccessPoint();
void stopSetupAccessPoint(bool resumeStation = true);
