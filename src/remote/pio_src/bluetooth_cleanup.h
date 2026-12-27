#pragma once
#include <vector>

class BLEServer;
class BLEService;

// The services of a server, to be deleted once the server is gone.
std::vector<BLEService *> bluetoothServicesOf(BLEServer *server);

// With their characteristics and descriptors. Only after BLEDevice::deinit(): the
// Bluetooth host keeps pointers into them.
void deleteBluetoothServices(const std::vector<BLEService *> &services);
