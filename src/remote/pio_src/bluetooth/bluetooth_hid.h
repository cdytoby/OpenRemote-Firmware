#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>

#include "model/device.h"

static const char *const BLE_HID_NAME = "OpenRemote HID";

extern const DeviceCommand *heldVoiceSearchCommand;
extern uint8_t heldVoiceSearchPhysicalKey;
extern bool heldVoiceSearchFromTouch;
extern BLEHIDDevice *bleHid;
extern BLECharacteristic *bleKeyboardInput;
extern BLECharacteristic *bleConsumerInput;
extern volatile bool bleKeySent;

bool isVoiceSearchCommand(const DeviceCommand *command);
bool sendBleHidState(const DeviceCommand &command, bool pressed);
bool beginVoiceSearchHold(const DeviceCommand *command, bool fromTouch = false);
void endVoiceSearchHold(const DeviceCommand *command = nullptr);
