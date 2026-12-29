#include "bluetooth/bluetooth_stack.h"

#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include "bluetooth/bluetooth_cleanup.h"

#include "bluetooth/atvv_protocol.h"
#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/ble_key_callbacks.h"
#include "bluetooth/ble_security_callbacks.h"
#include "bluetooth/ble_server_callbacks.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/chromecast.h"
#include "clock/wall_clock.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "power/battery_gauge.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "ui/bluetooth_pairing_overlay.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "web/web_transfer.h"

static const uint8_t BLE_HID_REPORT_MAP[] = {
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00,
  0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x08, 0x81, 0x01,
  0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
  0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
  0xC0,
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01,
  0x15, 0x00, 0x26, 0xFF, 0x03, 0x19, 0x00, 0x2A,
  0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00,
  0xC0
};

bool bleReady = false;
bool bleShutdownInProgress = false;
volatile bool bleSuspended = false;
bool webConfigPausedBle = false;

BLEServer *bleServer = nullptr;
static BLESecurity *bleSecurity = nullptr;

volatile bool bleDeviceProvisionPending = false;
// The connection came from the pairing window, not from a TV that reconnects.
volatile bool bleNewPairing = false;

void stopBluetoothRadio(const char *reason) {
  if (!bleReady || bleSuspended) return;
  endVoiceSearchHold();
  bleShutdownInProgress = true;
  bleSuspended = true;
  BLEDevice::stopAdvertising();
  if (bleServer && bleConnected) bleServer->disconnect(bleServer->getConnId());
  bleShutdownInProgress = false;
  Serial.printf("BLE HID: suspended (%s) heap=%u\n", reason,
                (unsigned)ESP.getFreeHeap());
}

// Fully releases the BLE stack instead of merely parking it.
//
// stopBluetoothRadio() stops advertising and drops the link, but the NimBLE
// host and the BT controller stay initialised and keep their internal-RAM
// allocations. That is why WebConfig died after a BLE activity: free internal
// heap sat at ~8.8kB and dipped to ~5.1kB, so lwIP would accept the TCP
// connection while the HTTP server could not allocate a thing to answer with -
// the browser saw a socket open and then zero bytes. Wi-Fi and the web server
// can only allocate from internal RAM, so the memory has to genuinely come
// back, not just go idle.
//
// deinit(false) is deliberate. Passing true calls btMemRelease(BT_MODE_BLE),
// which hands the controller's static region to the heap permanently and makes
// re-init impossible until a reboot - fine for deep sleep, fatal here, because
// leaving the WebConfig page has to bring BLE back.
//
// BLEDevice::deinit() deletes the BLEServer, so every pointer hanging off it
// dangles the moment this returns. They are all cleared below;
// applyBluetoothState() sees bleReady == false and rebuilds the server, the HID
// device and the ATVV service from scratch.
void shutdownBluetoothStack(const char *reason) {
  if (!bleReady) return;
  bool wasConnected = bleConnected;
  stopBluetoothRadio(reason);
  unsigned heapBefore = ESP.getFreeHeap();

  // BLEServer::disconnect() only *requests* the link drop. The disconnect
  // completes later on the NimBLE host task, which calls straight back into
  // BLEServer::removePeerDevice(), then onDisconnect(), then
  // BLESecurity::resetSecurity() - and may restart advertising on the way out.
  //
  // 3.44 tore the stack down without waiting and panicked with a corrupted
  // heap: the host task was erasing from the server's peer map while
  // BLEDevice::deinit() was deleting that very server underneath it. deinit()
  // cannot fence this itself - it deletes m_pServer *before* it calls
  // nimble_port_stop() - so the wait has to happen here, before deinit is
  // called at all.
  //
  // removePeerDevice() runs before onDisconnect(), so bleConnected going false
  // proves the map erase has already finished. The settle delay then covers the
  // rest of the event handler, which still touches the server after that.
  if (wasConnected) {
    unsigned long waitStart = millis();
    while (bleConnected && (millis() - waitStart) < 600UL) delay(10);
    if (bleConnected) {
      Serial.println("BLE HID: disconnect did not complete in 600ms");
    } else {
      Serial.printf("BLE HID: disconnect completed in %lu ms\n",
                    millis() - waitStart);
    }
  }
  delay(150);
  BLEDevice::stopAdvertising();  // the disconnect handler may have restarted it

  // The voice worker on the other core may still be sending a frame through the
  // objects deleted below. Once it has let go of the mutex it does not start
  // another.
  atvvAudioStarted = false;
  if (atvvNotifyMutex) {
    xSemaphoreTake(atvvNotifyMutex, portMAX_DELAY);
    xSemaphoreGive(atvvNotifyMutex);
  }
  std::vector<BLEService *> services = bluetoothServicesOf(bleServer);

  // Host task first: nimble_port_stop() inside deinit() is what guarantees
  // nothing can call into any of this again, so everything below it is then
  // unambiguously safe to free.
  BLEDevice::deinit(false);
  deleteBluetoothServices(services);
  // NimBLE makes these descriptors itself, so the library does not list ours.
  delete atvvRxCccd;
  delete atvvCtlCccd;

  // Ours, not the library's: BLEDevice::deinit() never sees these. The HID
  // destructor is empty and BLESecurity owns nothing, so neither dereferences
  // the services deinit() just destroyed - and leaking one of each per
  // WebConfig session would defeat the point of the exercise.
  delete bleHid;
  bleHid = nullptr;
  delete bleSecurity;
  bleSecurity = nullptr;

  // Deleted by deinit() (bleServer) or owned by the server it just destroyed
  // (everything else). Null them together so nothing can dereference freed
  // memory between here and the rebuild.
  bleServer = nullptr;
  bleKeyboardInput = nullptr;
  bleConsumerInput = nullptr;
  atvvService = nullptr;
  atvvTx = nullptr;
  atvvRx = nullptr;
  atvvCtl = nullptr;
  atvvRxCccd = nullptr;
  atvvCtlCccd = nullptr;

  // Per-connection ATVV state, invalid without the characteristics above.
  atvvRxSubscribed = false;
  atvvCtlSubscribed = false;
  atvvAudioStarted = false;

  bleReady = false;
  bleSuspended = false;
  bleConnected = false;

  unsigned heapAfter = ESP.getFreeHeap();
  Serial.printf("BLE HID: stack released (%s) heap %u -> %u (+%d bytes)\n",
                reason, heapBefore, heapAfter, (int)heapAfter - (int)heapBefore);
}

/*
  The Bluetooth stack takes about 72 KB of internal RAM to start, and Wi-Fi
  holds about 40 KB while it is up. 6.05 crashed on exactly that: Chromecast
  started a few seconds after a cold boot, while Wi-Fi was still up for the
  boot NTP sync, left 11 KB, and the stack asserted creating a queue
  (xQueueGenericSend, pxQueue). So when internal RAM is short and Wi-Fi is
  only doing background work, Bluetooth waits for a clock sync in progress
  (it is usually a few seconds; abandoning it leaves the clock untrusted
  until 3am) and then stops Wi-Fi before starting. Returns false while
  waiting; loop() retries through serviceDeferredBleStart().

  Since 7.2 the host's buffers are in PSRAM (custom_sdkconfig in
  platformio.ini), at least 20 KB of those 72, so the limit is lower too: it
  still leaves about 28 KB. A pairing the user is waiting for does not wait
  for the clock.
*/
#if !defined(CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL)
#error "NimBLE must use PSRAM: see custom_sdkconfig in platformio.ini"
#endif
static const size_t BLE_START_MIN_INTERNAL_HEAP = 80UL * 1024UL;
static const uint32_t BLE_START_NTP_WAIT_MS = 10000UL;
bool bleStartDeferred = false;

static bool makeInternalRamForBle() {
  size_t internalFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  bool backgroundWifi = WiFi.getMode() != WIFI_OFF && !webConfigQrPageActive() &&
                        !webConfigTransferBusy();
  if (internalFree >= BLE_START_MIN_INTERNAL_HEAP || !backgroundWifi) {
    bleStartDeferred = false;
    return true;
  }
  if (ntpSyncPending && !blePairingMode &&
      (uint32_t)(millis() - ntpSyncStartedMs) < BLE_START_NTP_WAIT_MS) {
    if (!bleStartDeferred) {
      Serial.printf("BLE HID: waiting for the clock sync before starting (internal heap %u)\n",
                    (unsigned)internalFree);
    }
    bleStartDeferred = true;
    return false;
  }
  bleStartDeferred = false;
  Serial.printf("BLE HID: internal heap %u - stopping background Wi-Fi first\n",
                (unsigned)internalFree);
  parkNetworkStackForBle();
  return true;
}

void serviceDeferredBleStart() {
  if (!bleStartDeferred) return;
  if (ntpSyncPending && (uint32_t)(millis() - ntpSyncStartedMs) < BLE_START_NTP_WAIT_MS) return;
  applyBluetoothState();
}

void applyBluetoothState() {
  bool shouldRun = bluetoothOn && (blePairingMode || bleBonded) &&
                   bluetoothRuntimeRequired() && !scheduledNtpWake &&
                   !setupApActive && !setupApPausedBle &&
                   !webConfigPausedBle;
  // Pairing that "just gets stuck" has two silent failure modes, and neither
  // used to print anything at all. One is this function deciding shouldRun is
  // false and returning without doing a thing, leaving the pairing spinner up
  // for ever. The other is BLEDevice::init() blocking: it ends with an
  // untimed `while (!m_synced)` spin, and deinit() clears m_synced, so since
  // 3.44 made init/deinit a repeating cycle rather than a once-per-boot event,
  // a host that does not resync parks the UI task there permanently.
  if (!shouldRun && !bleReady) {
    Serial.printf("BLE HID: not started - on=%d pairing=%d bonded=%d required=%d "
                  "webConfigPaused=%d setupAp=%d ntpWake=%d\n",
                  (int)bluetoothOn, (int)blePairingMode, (int)bleBonded,
                  (int)bluetoothRuntimeRequired(), (int)webConfigPausedBle,
                  (int)setupApActive, (int)scheduledNtpWake);
  }
  if (shouldRun && !bleReady && !setupApActive && !setupApPausedBle &&
      !makeInternalRamForBle()) return;
  if (shouldRun && !bleReady && !setupApActive && !setupApPausedBle) {
    unsigned long initStart = millis();
    // Before Bluetooth joins it on the radio, Wi-Fi has to leave it gaps.
    if (WiFi.getMode() != WIFI_OFF) WiFi.setSleep(true);
    Serial.printf("BLE HID: initialising stack (internal heap %u)...\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (!BLEDevice::init(BLE_HID_NAME)) {
      Serial.println("BLE HID: init failed");
      return;
    }
    Serial.printf("BLE HID: stack init took %lu ms (internal heap %u)\n", millis() - initStart,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    // ATVV's preferred framing is a 160-byte audio notification, which needs
    // an ATT MTU of at least 163. The default is 23 (20 bytes of payload), and
    // nothing here ever asked for more - so a 160-byte frame could never have
    // fitted and 16kHz would always have fallen back to 8kHz. 247 is the
    // common negotiated ceiling; the peer settles on whatever it can support,
    // and atvvChooseStreamFormat() reads the result rather than assuming it.
    BLEDevice::setMTU(247);

    bleSecurity = new BLESecurity();
    bleSecurity->setCapability(ESP_IO_CAP_NONE);
    bleSecurity->setAuthenticationMode(true, false, true);
    bleSecurity->setForceAuthentication(true);
    BLEDevice::setSecurityCallbacks(&bleSecurityCallbacks);

    bleServer = BLEDevice::createServer();
    bleServer->setCallbacks(&bleServerCallbacks);
    bleHid = new BLEHIDDevice(bleServer);
    bleHid->manufacturer()->setValue("OpenRemote");
    bleHid->pnp(0x02, 0x303A, 0x4001, 0x0135);
    bleHid->hidInfo(0x00, 0x01);
    bleHid->reportMap((uint8_t *)BLE_HID_REPORT_MAP, sizeof(BLE_HID_REPORT_MAP));
    // ESP32 BLE 3.3.10 mis-associates same-UUID HID Report characteristics.
    // One combined keyboard/consumer report provides both command families
    // without recreating the duplicate characteristic that caused the panic.
    bleKeyboardInput = bleHid->inputReport(1);
    bleKeyboardInput->setCallbacks(&bleKeyCallbacks);
    bleConsumerInput = bleKeyboardInput;
    bool atvvReady = setupAtvvService(bleServer);
    float batteryPercent = readBatteryPercent();
    bleHid->setBatteryLevel(batteryPercent >= 0.0f
      ? (uint8_t)constrain((int)roundf(batteryPercent), 0, 100) : 100);
    bleHid->startServices();

    BLEAdvertising *advertising = BLEDevice::getAdvertising();
    advertising->setAppearance(HID_KEYBOARD);
    advertising->addServiceUUID(bleHid->hidService()->getUUID());
    if (atvvReady) advertising->addServiceUUID(BLEUUID(String(ATVV_SERVICE_UUID)));
    advertising->setScanResponse(true);
    // Only affects the disconnected pairing/reconnect window (never the
    // active-connection interval, which stays untouched to keep Chromecast
    // HID responsive) - 100-200ms is plenty fast for a host to find us while
    // costing less radio-on time than the library's fast default.
    advertising->setMinInterval(160);
    advertising->setMaxInterval(320);
    advertising->setMinPreferred(0x06);
    advertising->setMaxPreferred(0x12);
    bleReady = true;
    bleSuspended = false;
    refreshBluetoothBondState();
    if (bleBonded) bleDeviceProvisionPending = true;
    if (blePairingMode || bleBonded) advertiseBluetoothHid();
    Serial.printf("BLE HID: ready, bonded=%s ATVV=%s\n",
                  bleBonded ? "yes" : "no", atvvReady ? "ready" : "failed");
  } else if (shouldRun && bleReady && !webConfigPausedBle) {
    if (bleSuspended) {
      bleSuspended = false;
      Serial.println("BLE HID: resumed");
    }
    if (!bleConnected) advertiseBluetoothHid();
  } else if (!shouldRun && bleReady) {
    if (!bluetoothOn) blePairingMode = false;
    stopBluetoothRadio(bluetoothOn ? "not required by active device" : "switch");
  }
}

void serviceBluetooth(unsigned long now) {
  serviceBluetoothLinkSetup(now);
  serviceForgetBluetoothPairing(now);
  static bool wasConnected = false;
  if (wasConnected != bleConnected) {
    wasConnected = bleConnected;
    scheduleBluetoothPairingsSave(bleConnected ? 30000 : 1000);
  }
  if (bleBondStateSavePending) {
    bleBondStateSavePending = false;
    saveSettings();
    // The host stores the last records shortly after this.
    scheduleBluetoothPairingsSave(3000);
  }
  if (bleDeviceProvisionPending) {
    bleDeviceProvisionPending = false;
    // Only pairing completes the commands of a device that exists. This also
    // runs at every start and reconnect, which must not bring back the ones
    // removed in WebConfig.
    bool newPairing = bleNewPairing;
    bleNewPairing = false;
    if (!ensureBluetoothRuntimeDevice(newPairing)) {
      Serial.println("BLE HID: could not provision Chromecast runtime device");
    }
  }
  if (!blePairingMode || bleConnected || (int32_t)(now - blePairingUntilMs) < 0) return;
  blePairingMode = false;
  if (!bleBonded && bleReady) BLEDevice::stopAdvertising();
  if (blePairUiRequest == BLE_PAIR_UI_ADVERTISING) {
    requestBlePairingOverlay(BLE_PAIR_UI_FAILED, BLE_PAIR_FAIL_TIMEOUT);
  }
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  Serial.println("BLE HID: pairing window expired");
}
