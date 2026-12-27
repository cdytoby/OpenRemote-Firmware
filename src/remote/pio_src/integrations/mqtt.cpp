#include "integrations/mqtt.h"

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

#include "integrations/live_state.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"

/*
  MQTT broker.

  Configured from WebConfig rather than compiled in the way OMOTE's
  secrets.h was, so it can be changed without a rebuild and is covered by
  backup and restore. The credentials are in /config/credentials.json on the
  SD card, beside the Homebridge ones.
*/
bool mqttEnabled = false;
String mqttHost;
uint16_t mqttPort = 1883;
String mqttUsername;
String mqttPassword;
String mqttClientId;

/* ====================================================================== *
   MQTT

   OMOTE published a topic and a payload from a button and that was the whole
   feature; this keeps that shape but configures the broker from WebConfig
   rather than compiling it into secrets.h.

   The important difference is where the connection lives. OMOTE calls
   WiFi.begin() at boot and never lets go, which a mains powered board can
   afford. This remote turns its radio off whenever nothing needs it, so a
   publish has to associate first - seconds, on a button press - and the
   session is then held briefly for the presses that follow.
 * ====================================================================== */
static WiFiClient mqttNetClient;
PubSubClient mqttClient(mqttNetClient);
static bool mqttOwnsRadio = false;
static uint32_t mqttIdleReleaseAtMs = 0;
uint32_t mqttNextConnectMs = 0;

static String mqttEffectiveClientId() {
  if (mqttClientId.length()) return mqttClientId;
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  return String("OpenRemote-") + mac;
}

bool mqttConfigured() {
  return mqttEnabled && mqttHost.length();
}

/* Walks the model for every state topic a command asks to watch. */
static uint8_t collectMqttStateTopics(const char *topics[], uint8_t maximum) {
  uint8_t count = 0;
  for (uint8_t d = 0; d < DEVICE_COUNT && count < maximum; d++) {
    for (uint16_t c = 0; c < devices[d].commandCount && count < maximum; c++) {
      const DeviceCommand &command = devices[d].commands[c];
      if (command.kind != DeviceCommand::MQTT) continue;
      if (!command.mqttStateTopic || !command.mqttStateTopic[0]) continue;
      bool seen = false;
      for (uint8_t i = 0; i < count; i++) {
        if (strcmp(topics[i], command.mqttStateTopic) == 0) { seen = true; break; }
      }
      if (!seen) topics[count++] = command.mqttStateTopic;
    }
  }
  return count;
}

static void mqttMessageArrived(char *topic, byte *payload, unsigned int length) {
  char value[48];
  unsigned int copy = length < sizeof(value) - 1 ? length : sizeof(value) - 1;
  memcpy(value, payload, copy);
  value[copy] = '\0';
  setLiveState(topic, value);
  Serial.printf("MQTT: %s = %s\n", topic, value);
}

void releaseMqttRadio() {
  if (!mqttOwnsRadio) return;
  mqttOwnsRadio = false;
  scheduleNetworkShutdown();
}

/*
  Brings the station up and logs in to the broker.
*/
bool mqttConnectDirect(String &error) {
  if (!mqttConfigured()) {
    error = "MQTT is not configured";
    return false;
  }
  if (mqttClient.connected()) return true;

  if (WiFi.status() != WL_CONNECTED) {
    if (!hasAnyWifiProfile()) {
      error = "No saved Wi-Fi network";
      return false;
    }
    wifiOn = true;
    ensureSelectedWifiProfile();
    mqttOwnsRadio = true;
    networkShutdownAtMs = 0;
    if (!ensureStationConnected(12000UL)) {
      error = "Could not connect OpenRemote to its saved Wi-Fi network";
      releaseMqttRadio();
      return false;
    }
  }

  mqttClient.setBufferSize(512);
  mqttClient.setServer(mqttHost.c_str(), mqttPort);
  mqttClient.setCallback(mqttMessageArrived);
  String clientId = mqttEffectiveClientId();
  bool connected = mqttUsername.length()
    ? mqttClient.connect(clientId.c_str(), mqttUsername.c_str(), mqttPassword.c_str())
    : mqttClient.connect(clientId.c_str());
  if (!connected) {
    error = String("Broker refused the connection (state ") + mqttClient.state() + ")";
    return false;
  }
  Serial.printf("MQTT: connected to %s:%u as %s\n", mqttHost.c_str(),
                (unsigned)mqttPort, clientId.c_str());

  const char *topics[MAX_LIVE_STATES];
  uint8_t count = collectMqttStateTopics(topics, MAX_LIVE_STATES);
  for (uint8_t i = 0; i < count; i++) mqttClient.subscribe(topics[i]);
  if (count) Serial.printf("MQTT: subscribed to %u state topic(s)\n", count);
  return true;
}

static bool publishMqttDirect(const DeviceCommand &command) {
  String error;
  if (!mqttConnectDirect(error)) {
    Serial.printf("MQTT: %s\n", error.c_str());
    return false;
  }
  bool ok = mqttClient.publish(command.mqttTopic,
                               command.mqttPayload ? command.mqttPayload : "",
                               command.mqttRetain);
  Serial.printf("MQTT: publish %s = %s %s\n", command.mqttTopic,
                command.mqttPayload ? command.mqttPayload : "",
                ok ? "ok" : "FAILED");
  // Hold the session briefly: a user pressing several buttons should not pay
  // for a reconnect each time.
  mqttIdleReleaseAtMs = millis() + 20000UL;
  return ok;
}

bool transmitMqttCommand(const DeviceCommand &command) {
  if (!mqttConfigured()) {
    Serial.println("MQTT: no broker configured");
    return false;
  }
  if (!command.mqttTopic || !command.mqttTopic[0]) {
    // A state-only tile is an indicator, not a button; nothing to send.
    return false;
  }
  return publishMqttDirect(command);
}

void serviceMqtt(uint32_t now) {
  if (!mqttConfigured()) return;

  if (mqttClient.connected()) {
    mqttClient.loop();
    if (mqttIdleReleaseAtMs && (int32_t)(now - mqttIdleReleaseAtMs) >= 0) {
      mqttIdleReleaseAtMs = 0;
      mqttClient.disconnect();
      releaseMqttRadio();
      Serial.println("MQTT: session idle, radio released");
    }
    return;
  }

  /* The subscriptions can only live while the screen is awake and the radio
     is up. Reconnect on that basis rather than holding the radio up. */
  bool wantSubscriptions = false;
  const char *topics[MAX_LIVE_STATES];
  if (!displaySleeping && collectMqttStateTopics(topics, MAX_LIVE_STATES)) {
    wantSubscriptions = true;
  }
  if (!wantSubscriptions) {
    releaseMqttRadio();
    return;
  }
  if (mqttNextConnectMs && (int32_t)(now - mqttNextConnectMs) < 0) return;
  String error;
  if (!mqttConnectDirect(error)) {
    mqttNextConnectMs = now + 30000UL;
    return;
  }
  mqttNextConnectMs = 0;
  mqttIdleReleaseAtMs = 0;
}
