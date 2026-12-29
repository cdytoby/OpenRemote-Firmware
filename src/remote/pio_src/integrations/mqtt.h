#pragma once

#include <Arduino.h>

#include "integrations/live_state.h"
#include "model/device.h"

extern bool mqttEnabled;
extern String mqttHost;
extern uint16_t mqttPort;
extern String mqttUsername;
extern String mqttPassword;
extern String mqttClientId;

bool mqttConfigured();

// The network task's own copy of the broker settings, and what to subscribe to.
struct MqttLogin {
  String host;
  uint16_t port = 1883;
  String username;
  String password;
  String clientId;
  String topics[MAX_LIVE_STATES];
  uint8_t topicCount = 0;
};

MqttLogin savedMqttLogin();
uint8_t collectMqttStateTopics(const char *topics[], uint8_t maximum);

// Only the network task may call these; see network_commands.h.
bool connectMqtt(const MqttLogin &login, uint32_t limitMs, String &error);
bool publishMqtt(const String &topic, const String &payload, bool retain, String &error);
void disconnectMqtt();
bool serviceMqttSession();   // whether it is still connected
