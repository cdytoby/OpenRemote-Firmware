// Tests for what lets the remote sleep and keeps its radios quiet. Run with run.py,
// which explains how the firmware's own code gets in here.
#include "Arduino.h"

int failures = 0;
void check(bool ok, const char *what) {
  printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) failures++;
}

// ---- The rest of the remote, as far as the tested code touches it.
struct {
  template <class... Values> void printf(const char *, Values...) {}
  void println(const char *) {}
} Serial;

const uint8_t DEVICE_COMMAND_NOT_ON_PAGE = 0xFF;
struct DeviceCommand {
  enum Kind : uint8_t { NONE, PARSED, HOMEASSISTANT } kind;
  uint8_t slot;
  const char *haEntityId;
  bool haShowState;
};
struct Device {
  DeviceCommand commands[4];
  uint8_t commandCount;
};
Device devices[2];
uint8_t DEVICE_COUNT = 2, ACTIVITY_COUNT = 1, activityTileCounts[1], currentPage;
int activeActivity, activeDevice;

bool idleConnectionsReleased, keepWifiConnected, wifiOn = true, wifiKnown = true;
bool hasAnyWifiProfile() { return wifiKnown; }

bool bleConnected, bleReady, bleSuspended, bleShutdownInProgress, bleForgetPairingPending;
bool bleBonded, blePairingMode, activityNeedsTv, bluetoothSleepEnabled;
unsigned long displaySleepStartedMs;
uint8_t deepSleepMinutes = 10;
bool bluetoothActivitySessionRequired() { return activityNeedsTv; }
bool bluetoothRuntimeRequired() { return activityNeedsTv || blePairingMode; }
#define BLE_HID_NAME "OpenRemote"

struct BLEAdvertising {
  uint16_t least = 0, most = 0;
  void setMinInterval(uint16_t value) { least = value; }
  void setMaxInterval(uint16_t value) { most = value; }
} radio;
int onAir;   // the longest interval it was started with, 0 while off
int starts;
struct BLEDevice {
  static BLEAdvertising *getAdvertising() { return &radio; }
  static void stopAdvertising() { onAir = 0; }
  // Like the library: starting again changes nothing while it is on.
  static void startAdvertising() { if (!onAir) { onAir = radio.most; starts++; } }
};

extern struct RuntimePage pages[4];
extern struct Tile activityTiles[1][4];
#include "battery.inc"
RuntimePage pages[4];
Tile activityTiles[1][4];

const unsigned long SECOND = 1000, MINUTE = 60 * SECOND, HOUR = 60 * MINUTE;

void testDeepSleep() {
  unsigned long dark = 5 * HOUR;
  displaySleepStartedMs = dark;
  activityNeedsTv = false;
  check(!connectionsHeldLongEnough(dark + 9 * MINUTE), "Wi-Fi is kept until the Deep Sleep time");
  check(connectionsHeldLongEnough(dark + 10 * MINUTE), "and gives way to deep sleep then");

  activityNeedsTv = true;
  check(connectionsHeldLongEnough(dark + 10 * MINUTE), "so does a TV that was not connected");
  bleConnected = true;
  check(!connectionsHeldLongEnough(dark + 10 * MINUTE), "a connected TV does not");
  check(!connectionsHeldLongEnough(dark + 4 * HOUR - 1), "for four hours");
  check(connectionsHeldLongEnough(dark + 4 * HOUR), "but no longer");
  bluetoothSleepEnabled = true;
  check(connectionsHeldLongEnough(dark + 10 * MINUTE), "with Bluetooth Sleep on it does at once");
  bluetoothSleepEnabled = false;

  connectionsHeldLongEnough(dark + 2 * HOUR);
  bleConnected = false;
  check(!connectionsHeldLongEnough(dark + 2 * HOUR + 9 * MINUTE), "a TV that is lost has the Deep Sleep time to return");
  check(connectionsHeldLongEnough(dark + 2 * HOUR + 10 * MINUTE), "and no longer");
  displaySleepStartedMs = 0;
  check(!connectionsHeldLongEnough(dark + 9 * HOUR), "never while the screen is on");

  keepWifiConnected = true;
  check(wifiKeepAliveWanted(), "Stay connected keeps Wi-Fi");
  idleConnectionsReleased = true;
  check(!wifiKeepAliveWanted(), "until the connections are released");

  // "Stay connected" has its own four-hour hold, like a connected Bluetooth
  // device does.
  idleConnectionsReleased = false;
  activityNeedsTv = false;
  unsigned long lit = 50 * HOUR;
  displaySleepStartedMs = lit;
  check(!connectionsHeldLongEnough(lit + 10 * MINUTE), "it keeps Wi-Fi past the Deep Sleep time");
  check(!connectionsHeldLongEnough(lit + 4 * HOUR - 1), "for four hours");
  check(connectionsHeldLongEnough(lit + 4 * HOUR), "and gives way then");
  bluetoothSleepEnabled = true;
  check(connectionsHeldLongEnough(lit + 10 * MINUTE), "Debug Bluetooth Sleep gives up the hold");
  bluetoothSleepEnabled = false;
  activityNeedsTv = true;
  bleConnected = true;
  connectionsHeldLongEnough(lit + 10 * MINUTE);
  bleConnected = false;
  check(!connectionsHeldLongEnough(lit + 20 * MINUTE),
        "a TV lost just now does not end the Stay connected hold");
  activityNeedsTv = false;
  idleConnectionsReleased = true;
  check(connectionsHeldLongEnough(lit + 10 * MINUTE), "once released, nothing holds any more");
}

void testSearch() {
  bleReady = bleBonded = activityNeedsTv = true;
  bleConnected = false;
  unsigned long now = HOUR;
  advertiseBluetoothHid();
  serviceBluetoothSearch(now);
  check(onAir == 1600, "a known TV is searched once a second");
  serviceBluetoothSearch(now + 2 * MINUTE - 1);
  check(onAir == 1600, "for two minutes");
  serviceBluetoothSearch(now + 2 * MINUTE);
  check(onAir == 16000, "and then every 10 seconds");
  starts = 0;
  for (int i = 1; i < 1000; i++) serviceBluetoothSearch(now + 2 * MINUTE + i * SECOND);
  check(starts == 0 && onAir == 16000, "without starting again");
  now += HOUR;
  advertiseBluetoothHid();
  serviceBluetoothSearch(now);
  check(onAir == 1600, "waking the remote goes back to once a second");

  blePairingMode = true;
  advertiseBluetoothHid();
  serviceBluetoothSearch(now);
  check(onAir == 320 && radio.least == 160, "pairing is fast");
  blePairingMode = false;
  serviceBluetoothSearch(now);
  check(onAir == 1600, "and the search goes on after it");

  onAir = 0;
  bleConnected = true;
  serviceBluetoothSearch(now);
  check(!onAir, "a connected TV ends the search");
  bleConnected = false;
  serviceBluetoothSearch(now + HOUR);
  check(onAir == 1600, "and a lost one starts it anew");
  onAir = 0;
  activityNeedsTv = false;
  serviceBluetoothSearch(now + HOUR);
  check(!onAir, "nothing is searched without an activity that needs it");
}

void testTiles() {
  auto entity = [](const char *id, uint8_t slot, bool state) {
    return DeviceCommand{DeviceCommand::HOMEASSISTANT, slot, id, state};
  };
  devices[0].commands[0] = entity("light.a", 0, true);
  devices[0].commands[1] = entity("light.a", 1, true);
  devices[0].commands[2] = entity("light.hidden", DEVICE_COMMAND_NOT_ON_PAGE, true);
  devices[0].commands[3] = entity("light.quiet", 2, false);
  devices[0].commandCount = 4;
  devices[1].commands[0] = entity("light.b", 0, true);
  devices[1].commandCount = 1;
  activityTiles[0][0].kind = Tile::COMMAND;
  activityTiles[0][0].deviceIndex = 1;
  activityTiles[0][1].kind = Tile::DEVICE;
  activityTiles[0][1].commandIndex = 0xFF;
  activityTileCounts[0] = 2;
  pages[0].kind = PAGE_REMOTE_SETTINGS;
  pages[1].kind = PAGE_ACTIVITIES;
  pages[2].kind = PAGE_ACTIVITY;
  pages[3].kind = PAGE_DEVICE;
  const char *entities[16];
  currentPage = 1;
  check(collectHomeAssistantEntities(entities, 16) == 0, "the Activities page reads no states");
  currentPage = 2;
  check(collectHomeAssistantEntities(entities, 16) == 1 && !strcmp(entities[0], "light.b"),
        "an activity's page reads those of its own tiles");
  currentPage = 3;
  check(collectHomeAssistantEntities(entities, 16) == 1 && !strcmp(entities[0], "light.a"),
        "a device's page reads each shown state once");
  activeDevice = -1;
  check(collectHomeAssistantEntities(entities, 16) == 0, "and none without a device");
}

int main() {
  testDeepSleep();
  testSearch();
  testTiles();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
