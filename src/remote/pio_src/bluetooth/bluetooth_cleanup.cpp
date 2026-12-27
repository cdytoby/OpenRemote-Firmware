// Deletes what the Bluetooth library leaves behind.
//
// BLEDevice::deinit() deletes the server but none of its services. Every restart
// of Bluetooth lost about 10 KB of internal RAM that way, until WebConfig, Wi-Fi
// or Bluetooth could not start any more.
//
// The library keeps the lists and the destructor private, so this file, and only
// this one, opens them up. Access does not change how the classes are compiled.
#include <Arduino.h>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define private public
#include <BLEDevice.h>
#include <BLEServer.h>
#undef private

#include "bluetooth/bluetooth_cleanup.h"

std::vector<BLEService *> bluetoothServicesOf(BLEServer *server) {
  std::vector<BLEService *> services;
  if (server) {
    for (auto &service : server->m_serviceMap.m_uuidMap) services.push_back(service.first);
  }
  return services;
}

void deleteBluetoothServices(const std::vector<BLEService *> &services) {
  for (BLEService *service : services) {
    for (auto &characteristic : service->m_characteristicMap.m_uuidMap) {
      for (auto &descriptor : characteristic.first->m_descriptorMap.m_uuidMap) {
        delete descriptor.first;
      }
      delete characteristic.first;
    }
    delete service;
  }
}
