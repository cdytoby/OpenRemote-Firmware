#pragma once

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLESecurity.h>

class OpenRemoteBleSecurityCallbacks : public BLESecurityCallbacks {
  bool onSecurityRequest() override;
  uint32_t onPassKeyRequest() override;
  void onPassKeyNotify(uint32_t passKey) override;
  bool onConfirmPIN(uint32_t passKey) override;
#if defined(CONFIG_BLUEDROID_ENABLED)
  void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override;
#elif defined(CONFIG_NIMBLE_ENABLED)
  void onAuthenticationComplete(ble_gap_conn_desc *result) override;
#endif
};

extern OpenRemoteBleSecurityCallbacks bleSecurityCallbacks;
