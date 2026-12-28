#pragma once

#include <Arduino.h>
#include <PubSubClient.h>

#include "model/device.h"

extern bool mqttEnabled;
extern String mqttHost;
extern uint16_t mqttPort;
extern String mqttUsername;
extern String mqttPassword;
extern String mqttClientId;
extern PubSubClient mqttClient;
extern uint32_t mqttNextConnectMs;

bool mqttConfigured();
void releaseMqttRadio();
bool mqttConnectDirect(String &error);
bool transmitMqttCommand(const DeviceCommand &command);
void serviceMqtt(uint32_t now);
