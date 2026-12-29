#pragma once

#include <Arduino.h>

#include "control/command_dispatch.h"
#include "model/device.h"

/*
  Commands for Home Assistant, MQTT and Homebridge.

  Another device has to answer them, so a task of its own sends them, one at a
  time. The remote itself does not wait: buttons, screen and infrared go on. A
  command that is started while another is being sent is not sent.

  The loop keeps everything the rest of the remote uses: Wi-Fi, the screen and
  the devices. The task only gets copies.
*/

bool allocateNetworkCommands();
bool isNetworkCommand(const DeviceCommand &command);

// Gives RUNTIME_COMMAND_BUSY if another command is being sent. powerDeviceId is
// the device to remember as on or off once the command is sent. Any task.
RuntimeCommandResult startNetworkCommand(const DeviceCommand &command, uint32_t *ticket = nullptr,
                                         const char *powerDeviceId = nullptr, bool powerOn = false);
// Only connects to the broker, to test the settings.
RuntimeCommandResult startMqttConnectTest(uint32_t *ticket);

// Whether the command of that ticket is still being sent.
bool networkCommandPending(uint32_t ticket);
// For the web server's task only; the loop would wait for itself.
bool waitForNetworkCommand(uint32_t ticket, String &error);

// Whether sleep and switching Wi-Fi off have to wait.
bool networkTaskBusy();
bool networkCommandsNeedRadio();

// The MQTT settings changed.
void restartMqttSession();
bool mqttSessionConnected();

void serviceNetworkCommands(unsigned long now);
