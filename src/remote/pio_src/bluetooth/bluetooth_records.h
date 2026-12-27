#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

static const char *const BLUETOOTH_PATH = "/config/bluetooth.json";

extern bool cardPairingsLoaded;

String remoteBoardId();
bool writeBluetoothRecords(JsonObjectConst records);
void loadBluetoothPairingsFromCard();
bool saveBluetoothPairingsToCard();
