#include "integrations/mqtt.h"

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

#include "integrations/live_state.h"
#include "model/device.h"
#include "model/runtime_storage.h"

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
// PubSubClient waits for the broker in a loop without a pause. On core 0 that
// would starve the idle task, and its watchdog restarts the remote.
class PausingClient : public WiFiClient {
 public:
  int available() override {
    int bytes = WiFiClient::available();
    if (bytes <= 0) delay(1);
    return bytes;
  }
};
static PausingClient mqttNetClient;
static PubSubClient mqttClient(mqttNetClient);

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
uint8_t collectMqttStateTopics(const char *topics[], uint8_t maximum) {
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

MqttLogin savedMqttLogin() {
  MqttLogin login;
  login.host = mqttHost;
  login.port = mqttPort;
  login.username = mqttUsername;
  login.password = mqttPassword;
  login.clientId = mqttEffectiveClientId();
  const char *topics[MAX_LIVE_STATES];
  login.topicCount = collectMqttStateTopics(topics, MAX_LIVE_STATES);
  for (uint8_t i = 0; i < login.topicCount; i++) login.topics[i] = topics[i];
  return login;
}

bool connectMqtt(const MqttLogin &login, uint32_t limitMs, String &error) {
  if (mqttClient.connected()) return true;
  static String host;   // PubSubClient keeps only the pointer
  host = login.host;
  mqttNetClient.stop();
  mqttNetClient.setConnectionTimeout(limitMs);
  mqttClient.setSocketTimeout(max(1UL, (unsigned long)limitMs / 1000UL));
  mqttClient.setBufferSize(512);
  mqttClient.setServer(host.c_str(), login.port);
  mqttClient.setCallback(mqttMessageArrived);
  bool connected = login.username.length()
    ? mqttClient.connect(login.clientId.c_str(), login.username.c_str(), login.password.c_str())
    : mqttClient.connect(login.clientId.c_str());
  if (!connected) {
    int state = mqttClient.state();
    error = state < 0 ? String("MQTT broker not reached (state ") + state + ")"
                      : String("The MQTT broker refused the connection (state ") + state + ")";
    return false;
  }
  Serial.printf("MQTT: connected to %s:%u as %s\n", host.c_str(),
                (unsigned)login.port, login.clientId.c_str());
  for (uint8_t i = 0; i < login.topicCount; i++) mqttClient.subscribe(login.topics[i].c_str());
  if (login.topicCount) Serial.printf("MQTT: subscribed to %u state topic(s)\n", login.topicCount);
  return true;
}

bool publishMqtt(const String &topic, const String &payload, bool retain, String &error) {
  bool ok = mqttClient.publish(topic.c_str(), payload.c_str(), retain);
  Serial.printf("MQTT: publish %s = %s %s\n", topic.c_str(), payload.c_str(), ok ? "ok" : "FAILED");
  if (!ok) error = "Could not publish to the MQTT broker";
  return ok;
}

void disconnectMqtt() {
  if (!mqttClient.connected()) return;
  mqttClient.disconnect();
  Serial.println("MQTT: disconnected");
}

bool serviceMqttSession() {
  return mqttClient.connected() && mqttClient.loop();
}
