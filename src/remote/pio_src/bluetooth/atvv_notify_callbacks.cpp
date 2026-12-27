#include "bluetooth/atvv_notify_callbacks.h"

#include <Arduino.h>
#include <BLEDevice.h>

#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"

#if defined(CONFIG_NIMBLE_ENABLED)
void OpenRemoteAtvvNotifyCallbacks::onSubscribe(BLECharacteristic *characteristic, ble_gap_conn_desc *desc,
                                                uint16_t subValue) {
  (void)desc;
  bool notify = (subValue & 0x0001) != 0;
  bool isRx = characteristic == atvvRx;
  if (isRx) atvvRxPeerSubscribed = notify;
  else atvvCtlPeerSubscribed = notify;
  Serial.printf("ATVV peer subscribe: %s -> %s (subValue=0x%04X)\n",
                isRx ? "RX/audio" : "CTL", notify ? "notify ON" : "OFF",
                subValue);
}
#endif

// Catches the case the flags above cannot: a notify that the host stack
// itself refuses. Rate limited because audio runs at ~50 frames a second.
void OpenRemoteAtvvNotifyCallbacks::onStatus(BLECharacteristic *characteristic, Status status,
                                             uint32_t code) {
  if (status == SUCCESS_NOTIFY || status == SUCCESS_INDICATE) return;
  if (characteristic == atvvRx) atvvNotifyFailures++;
  static unsigned long lastReportMs = 0;
  static uint32_t suppressed = 0;
  unsigned long now = millis();
  if (lastReportMs && (now - lastReportMs) < 500UL) {
    suppressed++;
    return;
  }
  Serial.printf("ATVV notify failed on %s: status=%d code=%u",
                characteristic == atvvRx ? "RX/audio" : "CTL",
                (int)status, (unsigned)code);
  if (suppressed) Serial.printf(" (+%u more suppressed)", suppressed);
  Serial.println();
  suppressed = 0;
  lastReportMs = now;
}

OpenRemoteAtvvNotifyCallbacks atvvNotifyCallbacks;
