#include "bluetooth/atvv_service.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>

#include "bluetooth/atvv_notify_callbacks.h"
#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/atvv_tx_callbacks.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_stack.h"

BLEService *atvvService = nullptr;
BLECharacteristic *atvvTx = nullptr;
BLECharacteristic *atvvRx = nullptr;
BLECharacteristic *atvvCtl = nullptr;
BLE2902 *atvvRxCccd = nullptr;
BLE2902 *atvvCtlCccd = nullptr;

bool atvvRxSubscribed = false;
bool atvvCtlSubscribed = false;
unsigned long nextAtvvDebugMs = 0;
volatile bool atvvRxPeerSubscribed = false;
volatile bool atvvCtlPeerSubscribed = false;

void serviceAtvvVoice(unsigned long now) {
  if (atvvCapsRequestPending) {
    // Do not answer GET_CAPS until the MTU and data length are settled.
    //
    // CAPS_RESP is a commitment: it tells the host the codec and frame size it
    // should expect for the rest of the session. On a reconnect the host asked
    // before our deferred MTU exchange had run, so the remote answered from a
    // 23 byte MTU - "codec=0x01 8kHz, frame=20" - and then, once the MTU came
    // up to 247, quietly switched itself to 160 byte 16kHz frames. The host was
    // still expecting 20 byte 8kHz ones. On the first connection of a session
    // the MTU happened to be up before GET_CAPS arrived, the two agreed, and
    // voice worked - which is exactly why this only ever failed on reconnects.
    if (atvvCapsHoldUntilMs == 0) atvvCapsHoldUntilMs = now + ATVV_CAPS_HOLD_MAX_MS;
    bool linkBusy = bleLinkSetupPending || bleDataLenRequestPending;
    bool timedOut = (int32_t)(now - atvvCapsHoldUntilMs) >= 0;
    // Hold only this block; the microphone handling below still has to run.
    if (!linkBusy || timedOut) {
      atvvCapsRequestPending = false;
      atvvCapsHoldUntilMs = 0;
      if (timedOut && linkBusy) {
        Serial.println("ATVV capabilities: link tuning did not finish in time, "
                       "answering with the format available now");
      }
      if (!atvvSendCapabilities()) {
        Serial.println("ATVV capabilities response failed");
      }
    }
  }

  if (atvvMicOpenPending) {
    atvvMicOpenPending = false;
    if (bleConnected && !bleSuspended) {
      if (atvvAudioStarted &&
          atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK) {
        const uint8_t errorPacket[] = {ATVV_MIC_OPEN, 0x0F, 0x80};
        atvvNotifyControlPacket(errorPacket, sizeof(errorPacket));
        Serial.println("Voice Search: MIC_OPEN rejected during active hold-to-talk stream");
      } else if (atvvStartAudio(ATVV_AUDIO_START_MIC_OPEN, 0x00)) {
        if (atvvVoiceReleasePending || !heldVoiceSearchCommand) {
          atvvVoiceReleasePending = true;
          atvvStopAfterMs = now + ATVV_RELEASE_SETTLE_MS;
        }
        Serial.println("Voice Search: MIC_OPEN acknowledged with complete AUDIO_START");
      } else {
        Serial.println("Voice Search: MIC_OPEN received but AUDIO_START failed");
      }
    }
  }

  if (atvvMicClosePending) {
    atvvMicClosePending = false;
    uint8_t closeStreamId = atvvMicCloseStreamId;
    if (atvvAudioStarted && bleConnected && !bleSuspended &&
        (closeStreamId == atvvStreamId || closeStreamId == 0xFF)) {
      atvvStopAudio(ATVV_AUDIO_STOP_MIC_CLOSE);
      Serial.println("Voice Search: MIC_CLOSE acknowledged with complete AUDIO_STOP");
      resetAtvvVoiceSession();
      return;
    }
    Serial.printf("Voice Search: ignored MIC_CLOSE for stream %u (active %u)\n",
                  closeStreamId, atvvStreamId);
  }

  if (atvvVoiceReleasePending && atvvAudioStarted &&
      (int32_t)(now - atvvStopAfterMs) >= 0) {
    uint8_t reason = atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK
      ? ATVV_AUDIO_STOP_BUTTON_RELEASE
      : ATVV_AUDIO_STOP_OTHER;
    atvvStopAudio(reason);
    Serial.println("Voice Search: physical release sent complete AUDIO_STOP");
    resetAtvvVoiceSession();
    return;
  }

  uint32_t audioTimeoutMs = heldVoiceSearchCommand
    ? ATVV_HELD_AUDIO_TIMEOUT_MS : ATVV_AUDIO_TIMEOUT_MS;
  if (atvvAudioStarted &&
      (int32_t)(now - atvvAudioStartedMs) >= (int32_t)audioTimeoutMs) {
    atvvStopAudio(ATVV_AUDIO_STOP_TIMEOUT);
    Serial.println("Voice Search: audio safety timeout sent AUDIO_STOP");
    resetAtvvVoiceSession();
    return;
  }

  if (atvvVoiceState == ATVV_VOICE_SEARCH_REQUESTED &&
      (uint32_t)(now - atvvSearchRequestedMs) >= ATVV_SEARCH_TIMEOUT_MS) {
    // Naming the model matters: this timeout is what an on-request session
    // looks like when the host never asks for the microphone.
    Serial.printf("Voice Search: timed out waiting for MIC_OPEN "
                  "(model=%s, host %s sent GET_CAPS this connection)\n",
                  atvvInteractionModel == ATVV_INTERACTION_HOLD_TO_TALK
                    ? "hold-to-talk" : "on-request",
                  atvvCapsSeenThisConnection ? "has" : "has NOT");
    resetAtvvVoiceSession();
  }
}

bool setupAtvvService(BLEServer *server) {
  if (!server) return false;
  atvvService = server->createService(BLEUUID(String(ATVV_SERVICE_UUID)), 15);
  if (!atvvService) return false;
  atvvTx = atvvService->createCharacteristic(
    BLEUUID(String(ATVV_TX_UUID)),
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  atvvRx = atvvService->createCharacteristic(
    BLEUUID(String(ATVV_RX_UUID)), BLECharacteristic::PROPERTY_NOTIFY);
  atvvCtl = atvvService->createCharacteristic(
    BLEUUID(String(ATVV_CTL_UUID)), BLECharacteristic::PROPERTY_NOTIFY);
  if (!atvvTx || !atvvRx || !atvvCtl) return false;

  atvvTx->setCallbacks(&atvvTxCallbacks);
  atvvRx->setCallbacks(&atvvNotifyCallbacks);
  atvvCtl->setCallbacks(&atvvNotifyCallbacks);
  atvvRxCccd = new BLE2902();
  atvvCtlCccd = new BLE2902();
  atvvRx->addDescriptor(atvvRxCccd);
  atvvCtl->addDescriptor(atvvCtlCccd);
  atvvService->start();
  atvvRxSubscribed = false;
  atvvCtlSubscribed = false;
  atvvRxPeerSubscribed = false;
  atvvCtlPeerSubscribed = false;
  nextAtvvDebugMs = millis();
  Serial.println("ATVV: service and TX/RX/CTL characteristics ready");
  return true;
}

void serviceAtvvDebug(unsigned long now) {
#if OPENREMOTE_ATVV_DEBUG
  if (!atvvService || (int32_t)(now - nextAtvvDebugMs) < 0) return;
  nextAtvvDebugMs = now + 1000UL;
  bool rxSubscribed = atvvRxCccd && atvvRxCccd->getNotifications();
  bool ctlSubscribed = atvvCtlCccd && atvvCtlCccd->getNotifications();
  if (rxSubscribed != atvvRxSubscribed || ctlSubscribed != atvvCtlSubscribed) {
    atvvRxSubscribed = rxSubscribed;
    atvvCtlSubscribed = ctlSubscribed;
    Serial.printf("ATVV subscriptions: connected=%s RX=%s CTL=%s "
                  "(peer this connection: RX=%s CTL=%s)\n",
                  bleConnected ? "yes" : "no",
                  atvvRxSubscribed ? "notify" : "off",
                  atvvCtlSubscribed ? "notify" : "off",
                  atvvRxPeerSubscribed ? "yes" : "no",
                  atvvCtlPeerSubscribed ? "yes" : "no");
  }
#else
  (void)now;
#endif
}
