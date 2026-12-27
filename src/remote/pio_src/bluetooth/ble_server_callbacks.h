#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>

class OpenRemoteBleServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override;
#if defined(CONFIG_BLUEDROID_ENABLED)
  void onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
  void onConnParamsUpdate(esp_bd_addr_t remoteBda, uint16_t interval,
                          uint16_t latency, uint16_t timeout,
                          esp_bt_status_t status) override;
#endif
#if defined(CONFIG_NIMBLE_ENABLED)
  void onConnect(BLEServer *server, ble_gap_conn_desc *desc) override;
  void onConnParamsUpdate(uint16_t connHandle, uint16_t interval,
                          uint16_t latency, uint16_t timeout,
                          uint8_t status) override;
  void onMtuChanged(BLEServer *server, ble_gap_conn_desc *desc,
                    uint16_t mtu) override;
#endif
  void onDisconnect(BLEServer *server) override;
};

extern OpenRemoteBleServerCallbacks bleServerCallbacks;
