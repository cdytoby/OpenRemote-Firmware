#include "bluetooth/bluetooth_pairing.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include "host/ble_store.h"
#include <nvs.h>

#include "bluetooth/atvv_protocol.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "ui/bluetooth_pairing_overlay.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

static const uint32_t BLE_PAIRING_WINDOW_MS = 3UL * 60UL * 1000UL;

volatile bool bleBonded = false;
bool blePairingMode = false;

// Set by forgetBluetoothPairing(), completed in serviceBluetooth().
static bool bleForgetPairingPending = false;
static unsigned long bleForgetPairingDeadlineMs = 0;
unsigned long blePairingUntilMs = 0;
bool blePairingSleepHeld = false;
volatile bool bleBondStateSavePending = false;

// Reports how many bonds NimBLE currently holds, or -1 if the stack is down.
// CONFIG_BT_NIMBLE_MAX_BONDS is 3 on this build, which is small enough that a
// few pair/unpair cycles reach it.
static int bluetoothStoredBondCount() {
#if defined(CONFIG_NIMBLE_ENABLED)
  if (!bleReady) return -1;
  int count = 0;
  if (ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &count) != 0) return -1;
  return count;
#else
  return -1;
#endif
}

#if defined(CONFIG_NIMBLE_ENABLED)
// Empties every bond-related record type, not just the three ble_store_clear()
// walks.
//
// ble_store_clear() iterates OUR_SEC, PEER_SEC and CCCD only. It leaves the RPA
// records (BLE_STORE_OBJ_TYPE_PEER_ADDR) in place, and those still occupy bond
// capacity. After enough pair/forget cycles the array fills, and the next
// pairing fails inside the host with
//   ble_store_config_write_rpa_rec rc=27   (BLE_HS_ESTORE_CAP)
// The bond is never persisted, the TV drops the link straight after "pairing
// complete", and pairing is stuck for good - while the remote cheerfully
// reports "0 bond(s) stored before pairing", because that count only ever
// looked at PEER_SEC. Forget pairing could not help either: it called
// ble_store_clear(), which is exactly the function that skips these.
//
// Counts are logged per type so the state is visible rather than assumed.
static int clearBluetoothStoreRecords(const char *reason) {
  static const int kTypes[] = {
    BLE_STORE_OBJ_TYPE_OUR_SEC,
    BLE_STORE_OBJ_TYPE_PEER_SEC,
    BLE_STORE_OBJ_TYPE_CCCD,
    BLE_STORE_OBJ_TYPE_PEER_ADDR,
  };
  static const char *kNames[] = { "our_sec", "peer_sec", "cccd", "peer_addr/rpa" };
  union ble_store_key key;
  memset(&key, 0, sizeof key);
  int worstRc = 0;
  for (unsigned i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); i++) {
    int before = 0;
    int after = 0;
    ble_store_util_count(kTypes[i], &before);
    int rc = ble_store_util_delete_all(kTypes[i], &key);
    ble_store_util_count(kTypes[i], &after);
    if (before || after || rc) {
      Serial.printf("BLE HID: %s store %s: %d -> %d (rc=%d)\n",
                    reason, kNames[i], before, after, rc);
    }
    if (rc != 0) worstRc = rc;
  }
  return worstRc;
}

// True when any record type is at the bond ceiling, so a new pairing could not
// be persisted even though PEER_SEC alone may look empty.
static bool bluetoothStoreAtCapacity() {
  int peerSec = 0;
  int rpa = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &peerSec);
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_ADDR, &rpa);
  return peerSec >= 3 || rpa >= 3;
}

#endif

void startBluetoothPairing() {
  /*
    Make room before advertising, rather than discovering there is none
    half way through a pairing attempt.

    NimBLE holds at most CONFIG_BT_NIMBLE_MAX_BONDS (3) peers. When that fills,
    a new peer's record cannot be written and the host reports
    ble_store_config_write_rpa_rec rc=27 (BLE_HS_ESTORE_CAP) - which was seen
    on hardware. The visible effect is not an error message: HID may still work
    while the voice service never starts, or pairing simply never completes.

    The old Forget pairing button could not help, because it is only rendered
    when bleBonded is true. Delete the pairing from the remote's UI and the
    stale NVS records became unreachable - exactly the state reported as
    "I deleted it and now I cannot re-pair".
  */
  /*
    The store can only be inspected once the host is running, so the check
    that used to live here has moved below applyBluetoothState().

    It never ran. bluetoothStoredBondCount() needs the NimBLE host, and with
    Bluetooth idle the stack is down when Pair is pressed - the count came back
    -1, the "bonds >= 0" guard skipped the whole block, and no room was ever
    made. The result on hardware was a pairing that negotiated fully and then
    died at the last step:
      E NimBLE: ble_store_config_write_rpa_rec rc=27
      BLE HID: pairing complete
      BLE HID/ATVV: host disconnected
    rc=27 is BLE_HS_ESTORE_CAP. No device could pair - not a Chromecast, not a
    Mac - while the remote advertised perfectly and looked entirely healthy.
  */
  bluetoothOn = true;
  blePairingMode = true;
  bleKeepAliveUntilMs = millis() + BLE_PAIRING_WINDOW_MS;
  blePairingUntilMs = millis() + BLE_PAIRING_WINDOW_MS;
  saveSettings();
  requestBlePairingOverlay(BLE_PAIR_UI_ADVERTISING, BLE_PAIR_FAIL_NONE);
  applyBluetoothState();
  // applyBluetoothState() reports an init failure to serial and returns, which
  // used to leave the user watching a pairing screen that was never going to
  // do anything.
  if (!bleReady) {
    requestBlePairingOverlay(BLE_PAIR_UI_FAILED, BLE_PAIR_FAIL_STACK);
    pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
    return;
  }
#if defined(CONFIG_NIMBLE_ENABLED)
  /*
    Make room now that the host is up, before anything is allowed to connect.

    Deliberately not "bond count >= 3" alone: the RPA records fill
    independently of PEER_SEC, and it is the RPA array overflowing that
    actually blocks a new bond. The failure reads as "0 bond(s) stored"
    followed immediately by rc=27, which is why counting bonds alone was never
    going to catch it.

    Asking to pair is an unambiguous statement that the user wants this remote
    on a new host, so clearing a full store here needs no further permission -
    and leaving it full guarantees the pairing they just asked for cannot
    complete.
  */
  int bonds = bluetoothStoredBondCount();
  if (bonds >= 0) {
    Serial.printf("BLE HID: %d bond(s) stored before pairing (max %d)\n", bonds, 3);
  }
  if (bluetoothStoreAtCapacity()) {
    Serial.println("BLE HID: bond store is full - clearing it so this pairing can complete");
    clearBluetoothStoreRecords("full at pairing -");
    bleBonded = false;
    bleBondStateSavePending = true;
  }
#endif
  advertiseBluetoothHid();
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
}

void forgetBluetoothPairing() {
  // This runs from an LVGL event callback (UI task, core 1) and from the HTTP
  // Bluetooth action handler (web server task, core 0). Neither is a safe place
  // to touch the NimBLE bond store: 3.28's first attempt called
  // ble_store_clear() straight from here and the ESP32 rebooted every time.
  //
  // The keys also must not be deleted while the link is still up - NimBLE will
  // not remove a bond that an active connection is using. So this only asks:
  // stop advertising, drop the link, and let serviceBluetooth() finish the job
  // from loop() once the disconnect has actually landed. That mirrors how
  // bleBondStateSavePending and bleDeviceProvisionPending already defer work
  // out of callback context in this firmware.
  blePairingMode = false;
  // Only touch the BLE API at all if the stack is actually up. With Bluetooth
  // off (or the radio torn down for a WebConfig session) BLEDevice is not
  // initialised, and calling into it logs "BLE is not initialized" at best.
  if (bleReady) {
    BLEDevice::stopAdvertising();
    if (bleServer && bleConnected) bleServer->disconnect(bleServer->getConnId());
  }
  bleForgetPairingPending = true;
  // Bounded, and generous enough to cover BLEDevice::init() when the stack has
  // to be started from cold below - 1.5s was not.
  bleForgetPairingDeadlineMs = millis() + 6000UL;
  Serial.printf("BLE HID: forget pairing requested (stack %s)\n",
                bleReady ? "up" : "down - clearing bond records from NVS");
}

// Completes the request above from loop(). Runs only when the link is really
// down (or the bounded wait expired).
void serviceForgetBluetoothPairing(unsigned long now) {
  if (!bleForgetPairingPending) return;
  if (bleConnected && (int32_t)(now - bleForgetPairingDeadlineMs) < 0) return;

  bleForgetPairingPending = false;

  // Two ways to remove a bond, chosen by whether the NimBLE host actually
  // exists right now.
  //
  // 3.29 crashed because it always used the first. 3.30 tried to fix that by
  // starting the stack, which cannot work: applyBluetoothState() only starts
  // BLE when bluetoothRuntimeRequired() is true - a live BLE activity or an
  // active pairing window - and refuses outright while webConfigPausedBle is
  // set. Wanting to delete a bond satisfies none of those, so it timed out and
  // gave up, which is why Forget appeared to do nothing at all.
  //
  // Bonds are NVS records and outlive the radio completely, so with the stack
  // down they can simply be erased in place. NimBLE's bond store lives in the
  // "nimble_bond" namespace.
  bool cleared = false;
  if (bleReady) {
#if defined(CONFIG_NIMBLE_ENABLED)
    // Not ble_store_clear(): it skips the RPA records, so repeatedly using
    // Forget was itself filling the store that pairing later needed.
    int rc = clearBluetoothStoreRecords("forget -");
    cleared = (rc == 0);
    Serial.printf("BLE HID: bond store cleared through NimBLE (rc=%d)\n", rc);
#elif defined(CONFIG_BLUEDROID_ENABLED)
    int count = esp_ble_get_bond_device_num();
    if (count > 0) {
      esp_ble_bond_dev_t *bonds = new esp_ble_bond_dev_t[count];
      if (bonds && esp_ble_get_bond_device_list(&count, bonds) == ESP_OK) {
        for (int i = 0; i < count; i++) esp_ble_remove_bond_device(bonds[i].bd_addr);
      }
      delete[] bonds;
    }
    cleared = true;
#else
#error "No supported BLE stack: bonds cannot be removed"
#endif
  } else {
    // begin() returning false means the namespace does not exist - either
    // there was nothing bonded, or this name is wrong on some future core.
    // Reported either way rather than assumed, because a silent success here
    // is exactly the failure this whole sequence started with.
    // Uses the NVS API directly rather than Preferences. Preferences::begin()
    // in read-write mode CREATES a missing namespace and returns true, so it
    // can never tell you whether anything was actually there - 3.31 logged
    // "erased (ok)" on that basis and proved nothing. nvs_open() with
    // NVS_READONLY returns ESP_ERR_NVS_NOT_FOUND for a namespace that does not
    // exist, which is a real answer.
    //
    // This matters more than it looks: CONFIG_BT_NIMBLE_MAX_BONDS is 3, and a
    // store that is not really being emptied fills up. Once full, NimBLE
    // cannot write a peer's RPA record and reports
    // ble_store_config_write_rpa_rec rc=27 (BLE_HS_ESTORE_CAP), which is
    // exactly what appeared on hardware after several pair/forget cycles.
    nvs_handle_t bondHandle;
    esp_err_t probe = nvs_open("nimble_bond", NVS_READONLY, &bondHandle);
    if (probe == ESP_ERR_NVS_NOT_FOUND) {
      Serial.println("BLE HID: no nimble_bond namespace - nothing stored to erase");
      cleared = true;                       // nothing to remove is a real forget
    } else if (probe != ESP_OK) {
      Serial.printf("BLE HID: could not open bond store (%s)\n", esp_err_to_name(probe));
    } else {
      nvs_close(bondHandle);
      esp_err_t rc = nvs_open("nimble_bond", NVS_READWRITE, &bondHandle);
      if (rc == ESP_OK) {
        rc = nvs_erase_all(bondHandle);
        if (rc == ESP_OK) rc = nvs_commit(bondHandle);
        nvs_close(bondHandle);
      }
      // Verify rather than trust: reopen read-only and confirm the namespace
      // is gone or empty. An erase that silently did nothing is the whole
      // reason this code has been rewritten three times.
      esp_err_t after = nvs_open("nimble_bond", NVS_READONLY, &bondHandle);
      if (after == ESP_OK) nvs_close(bondHandle);
      cleared = (rc == ESP_OK);
      Serial.printf("BLE HID: bond store erase %s (%s), namespace now %s\n",
                    cleared ? "ok" : "FAILED", esp_err_to_name(rc),
                    after == ESP_ERR_NVS_NOT_FOUND ? "gone" : "present/empty");
    }
  }
  (void)cleared;

  blePeerAddressValid = false;
  bleBonded = false;
  bleBondStateSavePending = true;
  if (bleReady) BLEDevice::stopAdvertising();
  pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  atvvRememberedInteractionModel = ATVV_INTERACTION_ON_REQUEST;
  atvv16kConsecutiveFailures = 0;
  bleBondStateSavePending = true;
  Serial.println("BLE HID: pairing forgotten");
}
