#include "web/bluetooth_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "settings/user_settings.h"
#include "web/status_api.h"
#include "web/web_request.h"
#include "web/web_server.h"

void handleBluetoothApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  String action = doc["action"] | "";
  if (error || !action.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Choose start or forget\"}");
    return;
  }
  if (action == "start") {
    startBluetoothPairing();
  } else if (action == "forget") {
    bluetoothOn = true;
    applyBluetoothState();
    forgetBluetoothPairing();
  } else {
    sendJson(400, "{\"ok\":false,\"error\":\"Unknown Bluetooth action\"}");
    return;
  }
  sendJson(200, buildStatusJson());
}
