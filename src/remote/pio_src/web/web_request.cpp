#include "web/web_request.h"

#include <Arduino.h>
#include <WiFi.h>

#include "network/setup_access_point.h"
#include "web/web_server.h"

bool requestFromSetupAp() {
  IPAddress remote = webServer.client().remoteIP();
  IPAddress ap = WiFi.softAPIP();
  return remote[0] == ap[0] && remote[1] == ap[1] && remote[2] == ap[2];
}

bool requestAuthorized() {
  if (requestFromSetupAp()) return true;
  if (webServer.hasHeader("X-OpenRemote-Token") &&
      webServer.header("X-OpenRemote-Token") == setupToken) return true;
  return webServer.hasArg("token") && webServer.arg("token") == setupToken;
}

void sendJson(int status, const String &body) {
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.send(status, "application/json", body);
}

String webConfigUrl() {
  IPAddress ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP();
  return String("http://") + ip.toString() + "/?token=" + setupToken;
}
