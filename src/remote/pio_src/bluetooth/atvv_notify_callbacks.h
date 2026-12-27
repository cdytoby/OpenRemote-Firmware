#pragma once

#include <Arduino.h>
#include <BLEDevice.h>

// The peer's real subscription state, taken from the GAP subscribe event.
//
// atvvRxCccd->getNotifications() reads the BLE2902's own stored value, which is
// only written when a client writes the descriptor - and it is never cleared on
// disconnect. That is why serial could print
//   ATVV subscriptions: connected=no RX=notify CTL=notify
// with no link at all. On a warm reconnect that stale "notify" made the audio
// gate pass, so the remote happily started a stream and pushed frames at a peer
// that had never subscribed on this connection: the link is up, the buttons
// work, and no audio arrives. It also meant the AUDIO_START refusal path never
// fired, so nothing was logged.
//
// These flags are cleared on every disconnect and set only by an actual
// subscribe event from the peer, so they describe this connection and no other.
class OpenRemoteAtvvNotifyCallbacks : public BLECharacteristicCallbacks {
#if defined(CONFIG_NIMBLE_ENABLED)
  void onSubscribe(BLECharacteristic *characteristic, ble_gap_conn_desc *desc,
                   uint16_t subValue) override;
#endif
  void onStatus(BLECharacteristic *characteristic, Status status,
                uint32_t code) override;
};

extern OpenRemoteAtvvNotifyCallbacks atvvNotifyCallbacks;
