#include "bluetooth/bluetooth_connection.h"

#include <Arduino.h>
#include <BLEDevice.h>

#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "power/bluetooth_idle.h"

static const uint16_t BLE_CONN_ACTIVE_MIN_INTERVAL = 12;  // 15 ms.
static const uint16_t BLE_CONN_ACTIVE_MAX_INTERVAL = 24;  // 30 ms.
static const uint16_t BLE_CONN_IDLE_MIN_INTERVAL = 96;    // 120 ms.
static const uint16_t BLE_CONN_IDLE_MAX_INTERVAL = 120;   // 150 ms.
static const uint16_t BLE_CONN_IDLE_LATENCY = 3;
static const uint16_t BLE_CONN_SUPERVISION_TIMEOUT = 600; // 6 seconds.

// Voice streaming needs its own, much faster profile. ATVV sends a 20-byte
// frame every 5ms (4 kB/s); at the 15-30ms 'active' interval above the link
// cannot drain that, NimBLE's mbuf pool (MSYS1_BLOCK_COUNT=12) empties and
// every notify fails with BLE_HS_ENOMEM. Latency must be 0 - a non-zero
// latency lets the peer skip connection events entirely, which is fatal for
// a continuous stream.
static const uint16_t BLE_CONN_VOICE_MIN_INTERVAL = 6;   // 7.5 ms.
static const uint16_t BLE_CONN_VOICE_MAX_INTERVAL = 12;  // 15 ms.

volatile bool bleConnected = false;
#if defined(CONFIG_BLUEDROID_ENABLED)
esp_bd_addr_t blePeerAddress = {};
#endif
bool blePeerAddressValid = false;
bool bleIdleConnectionProfileRequested = false;

// A connection-parameter change is never issued from inside a sleep or wake
// transition - see scheduleBluetoothConnectionProfile(). These hold the
// pending request until loop() is back on its normal footing.
bool bleConnProfilePending = false;
static bool bleConnProfileTargetIdle = false;
static uint32_t bleConnProfileApplyAtMs = 0;

// The BleConnectionProfile last asked of the peer, 0xFF for none yet on this
// link. bleIdleConnectionProfileRequested alone could not tell "voice" from
// "responsive", so after link setup asked for voice a queued responsive
// request looked already done and was skipped.
uint8_t bleRequestedConnProfile = 0xFF;

// How long after link setup the fast voice interval is handed back. Voice
// capabilities are normally answered within a second or two of connecting.
static const uint32_t BLE_CONN_PROFILE_SETTLE_MS = 10000;

// The peer's real subscription state, taken from the GAP subscribe event.
//
// atvvRxCccd->getNotifications() reads the BLE2902's own stored value, which is
// only written when a client writes the descriptor - and it is never cleared on
// disconnect. That is why serial could print
//   ATVV subscriptions: connected=no RX=notify CTL=notify
// with no link at all. On a warm reconnect that stale "notify" let the audio
// gate pass, so the remote started a stream and pushed frames at a peer that
// had never subscribed on this connection: link up, buttons fine, no audio. It
// also meant the AUDIO_START refusal path never fired, so nothing was logged.
//
// Cleared on every disconnect and set only by an actual subscribe event, so
// these describe this connection and no other.
// NimBLE connection handle, needed to drive an MTU exchange ourselves.
volatile uint16_t bleConnHandle = 0;
volatile bool bleConnHandleValid = false;

// Whether Data Length Extension was accepted on this connection.
//
// MTU and DLE are different things and both matter. MTU 247 lets a 160 byte
// ATT notification exist; DLE decides how many link-layer packets it becomes.
// At the 27 byte LL default a 160 byte frame fragments into about seven
// packets, which takes longer to transmit than the 20ms in which the next
// frame is produced - so the mbuf pool (12 blocks on this build) drains and
// every notify returns BLE_HS_ENOMEM. With DLE the same frame fits in a single
// LL packet and the pool keeps up.
volatile bool bleDataLenExtended = false;
volatile bool bleLinkSetupPending = false;
volatile bool bleDataLenRequestPending = false;
unsigned long bleLinkSetupAtMs = 0;

// Actual negotiated connection parameters, in 1.25ms units. 0 = not yet
// reported by the peer.
volatile uint16_t bleConnIntervalUnits = 0;

void refreshBluetoothBondState() {
#if defined(CONFIG_BLUEDROID_ENABLED)
  // Retain the persisted host-known flag. Some Android TV hosts reconnect as
  // HID clients even when Bluedroid's bond count is briefly unavailable.
  bleBonded = bleBonded || esp_ble_get_bond_device_num() > 0;
#endif
}

/*
  Looking for a TV that knows the remote.

  It advertises once a second, and after two minutes only every 10 seconds: the
  TV is probably off, and this may go on for as long as the activity is open.
  Bluetooth allows 10.24 seconds at most. Waking the remote starts again from the
  beginning. Pairing always uses the fast interval; the user is waiting for it.

  Only the loop starts and stops this, so it cannot meet a connection callback
  halfway.
*/
static const uint16_t BLE_PAIRING_MIN_INTERVAL = 160;    // 100 ms, in 0.625 ms units.
static const uint16_t BLE_PAIRING_MAX_INTERVAL = 320;    // 200 ms.
static const uint16_t BLE_SEARCH_INTERVAL = 1600;        // 1 second.
static const uint16_t BLE_SLOW_SEARCH_INTERVAL = 16000;  // 10 seconds.
static const uint32_t BLE_SLOW_SEARCH_AFTER_MS = 2UL * 60UL * 1000UL;
static volatile bool bleSearchRestart = false;

static void startAdvertisingEvery(uint16_t minInterval, uint16_t maxInterval) {
  BLEDevice::stopAdvertising();   // A new interval only counts from a new start.
  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->setMinInterval(minInterval);
  advertising->setMaxInterval(maxInterval);
  BLEDevice::startAdvertising();
}

void advertiseBluetoothHid() {
  if (!bleReady || bleConnected || bleSuspended) return;
  if (!blePairingMode) {
    bleSearchRestart = true;   // serviceBluetoothSearch() does the rest.
    return;
  }
  startAdvertisingEvery(BLE_PAIRING_MIN_INTERVAL, BLE_PAIRING_MAX_INTERVAL);
  Serial.printf("BLE HID: advertising %s for pairing\n", BLE_HID_NAME);
}

void serviceBluetoothSearch(unsigned long now) {
  static bool searching = false;
  static bool slow = false;
  static unsigned long startedMs = 0;
  if (!bleReady || bleConnected || bleSuspended || bleShutdownInProgress ||
      bleForgetPairingPending || !bleBonded || blePairingMode ||
      !bluetoothRuntimeRequired()) {
    searching = false;
    return;
  }
  if (!searching || bleSearchRestart) {
    bleSearchRestart = false;
    searching = true;
    slow = false;
    startedMs = now;
    startAdvertisingEvery(BLE_SEARCH_INTERVAL, BLE_SEARCH_INTERVAL);
    Serial.printf("BLE HID: advertising %s for reconnect\n", BLE_HID_NAME);
  } else if (!slow && (uint32_t)(now - startedMs) >= BLE_SLOW_SEARCH_AFTER_MS) {
    slow = true;
    startAdvertisingEvery(BLE_SLOW_SEARCH_INTERVAL, BLE_SLOW_SEARCH_INTERVAL);
    Serial.println("BLE HID: TV not found, advertising less often");
  }
}

void requestBluetoothConnectionProfileMode(BleConnectionProfile profile) {
  if (!bleConnected || !bleServer) return;
  uint16_t minInterval = profile == BLE_PROFILE_IDLE ? BLE_CONN_IDLE_MIN_INTERVAL
                       : profile == BLE_PROFILE_VOICE ? BLE_CONN_VOICE_MIN_INTERVAL
                       : BLE_CONN_ACTIVE_MIN_INTERVAL;
  uint16_t maxInterval = profile == BLE_PROFILE_IDLE ? BLE_CONN_IDLE_MAX_INTERVAL
                       : profile == BLE_PROFILE_VOICE ? BLE_CONN_VOICE_MAX_INTERVAL
                       : BLE_CONN_ACTIVE_MAX_INTERVAL;
  uint16_t latency = profile == BLE_PROFILE_IDLE ? BLE_CONN_IDLE_LATENCY : 0;
  const char *name = profile == BLE_PROFILE_IDLE ? "idle"
                   : profile == BLE_PROFILE_VOICE ? "voice" : "responsive";

  // This whole function used to be wrapped in #if defined(CONFIG_BLUEDROID_ENABLED),
  // with a bare (void)idle in the #else. This build is NimBLE
  // (CONFIG_BT_NIMBLE_ENABLED=y in the framework's sdkconfig), so that guard was
  // never true and connection-parameter management silently did nothing at all -
  // the link ran at whatever interval the peer happened to choose. A Google TV
  // Streamer picks something fast enough that ATVV audio worked by luck; the
  // 2020 Chromecast with Google TV picks a slower one, and every audio notify
  // then failed with ble_gatts_notify_custom rc=6 (BLE_HS_ENOMEM), so the peer
  // received nothing at all. Confirmed from a serial capture on real hardware.
#if defined(CONFIG_NIMBLE_ENABLED)
  bleServer->requestConnParams(bleServer->getConnId(), minInterval, maxInterval,
                               latency, BLE_CONN_SUPERVISION_TIMEOUT);
#elif defined(CONFIG_BLUEDROID_ENABLED)
  if (!blePeerAddressValid) return;
  bleServer->requestConnParams(blePeerAddress, minInterval, maxInterval,
                               latency, BLE_CONN_SUPERVISION_TIMEOUT);
#else
#error "No supported BLE stack: connection parameters cannot be negotiated"
#endif
  bleIdleConnectionProfileRequested = (profile == BLE_PROFILE_IDLE);
  bleRequestedConnProfile = (uint8_t)profile;
  Serial.printf("BLE HID: %s connection profile requested (%u.%u-%u.%u ms, latency %u)\n",
                name, minInterval * 5 / 4, (minInterval * 5 % 4) * 25,
                maxInterval * 5 / 4, (maxInterval * 5 % 4) * 25, latency);
}

void requestBluetoothConnectionProfile(bool idle) {
  requestBluetoothConnectionProfileMode(idle ? BLE_PROFILE_IDLE : BLE_PROFILE_RESPONSIVE);
}

// Queue a connection-parameter change instead of issuing it immediately.
//
// The idle profile is the only lever left that saves radio power without
// dropping the HID link - which 2.93 proved is not acceptable, because the
// disconnect pauses Chromecast playback and the deep-sleep wake that follows
// is a ~3 second cold boot. The link stays up here; only its cadence changes.
//
// It is queued rather than applied on the spot because the existing note in
// leaveBleConnectedIdle() records that asking Bluedroid to renegotiate at the
// same instant modem sleep starts can block its GAP task. Deferring puts every
// renegotiation in normal loop() context, clear of both transitions.
void scheduleBluetoothConnectionProfile(bool idle, uint32_t delayMs) {
  bleConnProfilePending = true;
  bleConnProfileTargetIdle = idle;
  bleConnProfileApplyAtMs = millis() + delayMs;
}

void serviceBluetoothConnectionProfile(unsigned long now) {
  if (!bleConnProfilePending) return;
  if ((int32_t)(now - bleConnProfileApplyAtMs) < 0) return;
  bleConnProfilePending = false;
  // A link that dropped or re-formed in the meantime gets its parameters from
  // whichever path brought it up, not from a request queued for the old one.
  // Before 5.87 this also required blePeerAddressValid, which only the
  // Bluedroid onConnect sets - on this NimBLE build it was always false, so
  // not one queued request was ever sent.
#if defined(CONFIG_NIMBLE_ENABLED)
  if (!bleConnected || !bleServer || !bleConnHandleValid) return;
#else
  if (!bleConnected || !bleServer || !blePeerAddressValid) return;
#endif
  // A voice stream owns the interval until atvvStopAudio() hands it back.
  if (atvvAudioStarted) return;
  // What the remote is doing now decides, not what it was doing when the
  // request was queued: link setup queues one before the screen may sleep.
  bool idle = bleConnectedIdleActive;
  BleConnectionProfile wanted = idle ? BLE_PROFILE_IDLE : BLE_PROFILE_RESPONSIVE;
  if (bleRequestedConnProfile == (uint8_t)wanted) return;
  requestBluetoothConnectionProfile(idle);
}

// Raises the MTU and the link-layer packet size once the connection has
// settled. Runs on the main task, never from a GAP callback.
void serviceBluetoothLinkSetup(unsigned long now) {
#if defined(CONFIG_NIMBLE_ENABLED)
  if (!bleConnected || !bleConnHandleValid) {
    bleLinkSetupPending = false;
    bleDataLenRequestPending = false;
    return;
  }
  if (bleLinkSetupPending && (int32_t)(now - bleLinkSetupAtMs) >= 0) {
    bleLinkSetupPending = false;
    uint16_t mtu = ble_att_mtu(bleConnHandle);
    if (mtu <= BLE_ATT_MTU_DFLT) {
      int rc = ble_gattc_exchange_mtu(bleConnHandle, nullptr, nullptr);
      Serial.printf("BLE HID: MTU still at the %u byte default - requested "
                    "exchange (rc=%d)\n", (unsigned)BLE_ATT_MTU_DFLT, rc);
    } else {
      Serial.printf("BLE HID: peer already raised the MTU to %u\n", (unsigned)mtu);
    }
    bleDataLenRequestPending = true;
  }
  if (bleDataLenRequestPending) {
    bleDataLenRequestPending = false;
    // Ask for the voice interval now rather than when the button is pressed.
    // By capabilities time the peer has usually answered, so the format can be
    // chosen against the interval we actually got instead of the one we hoped
    // for.
    requestBluetoothConnectionProfileMode(BLE_PROFILE_VOICE);
    // ...and hand it back once capabilities have had time to be answered.
    // Nothing did before 5.87, so the link stayed at 7.5-15 ms, latency 0,
    // from connection to the next voice stream - or for ever.
    scheduleBluetoothConnectionProfile(bleConnectedIdleActive, BLE_CONN_PROFILE_SETTLE_MS);
    // 251 octets is the LL maximum; 2120us is its air time on the 1M PHY.
    int rc = ble_gap_set_data_len(bleConnHandle, 251, 2120);
    bleDataLenExtended = (rc == 0);
    Serial.printf("BLE HID: data length extension %s (rc=%d)%s\n",
                  rc == 0 ? "enabled, 251 byte LL packets" : "REFUSED", rc,
                  rc == 0 ? "" : " - 16kHz will be declined, 8kHz fits anyway");
  }
#else
  (void)now;
#endif
}
