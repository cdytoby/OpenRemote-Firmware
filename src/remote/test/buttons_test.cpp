// Tests for the physical buttons, macros on them, All Off, and the power memory. Run with run.py,
// which explains how the firmware's own code gets in here.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
#include "Arduino.h"
#include <ArduinoJson.h>

int failures = 0;
void check(bool ok, const char *what) {
  printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) failures++;
}

// ---- The rest of the remote, as far as the button code touches it.
struct {
  template <class... Values> void printf(const char *, Values...) {}
  void println(const char *) {}
} Serial;
bool locked = false;
int webControlMux;
void portENTER_CRITICAL(int *) {
  if (locked) { puts("FAIL locked twice"); exit(1); }
  locked = true;
}
void portEXIT_CRITICAL(int *) { locked = false; }
// Newer Linux systems have a strlcpy() of their own.
#define strlcpy copyText
size_t strlcpy(char *to, const char *from, size_t size) {
  snprintf(to, size, "%s", from);
  return strlen(from);
}
unsigned long clockMs = 1000;
unsigned long millis() { return clockMs; }
void delay(unsigned long ms) { clockMs += ms; }

const uint8_t MAX_RUNTIME_DEVICES = 24, PHYSICAL_BUTTON_COUNT = 24, MAX_ACTIVITY_STEPS = 32;
struct DeviceCommand {
  char label[28];
  char id[48];
  bool repeatDefault;
};
#include "structs.inc"
struct Device {
  char name[32];
  char id[48];
  DeviceCommand commands[8];
  PhysicalBinding physicalBindings[PHYSICAL_BUTTON_COUNT];
  uint8_t commandCount;
  int8_t powerOnCommandIndex, powerOffCommandIndex;
  bool powerTrackingConfigured, powerTrackingEnabled;
};
Device devices[MAX_RUNTIME_DEVICES];
Activity activities[2];
Macro macros[2];
Tile activityTiles[2][4];
uint8_t activityTileCounts[2];
int bluetoothDevice = -1;
bool runtimeDeviceNeedsBluetooth(uint8_t index) { return index == bluetoothDevice; }
uint8_t DEVICE_COUNT, ACTIVITY_COUNT, MACRO_COUNT;
int activeActivity, activeDevice, activeDeviceButton;
bool activitySequenceActive;
int8_t activitySequenceMacro;
uint8_t activitySequenceActivity, activitySequenceStep;
unsigned long activitySequenceNextMs;
uint32_t activitySequencePoweredOnMask;

std::string sent;   // the ids of the infrared commands, in order
bool transmitIrCommand(DeviceCommand &command) {
  sent += (sent.empty() ? "" : " ") + std::string(command.id);
  return true;
}

// The keypad: one event at a time.
const int LOW = 0, PIN_TCA_INT = 8;
bool tca8418Ready = true;
uint8_t keyEvent = 0;
int digitalRead(int) { return LOW; }
bool tcaReadRegister(uint8_t reg, uint8_t &value) {
  value = reg == 3 ? 1 : keyEvent;
  return true;
}
void clearTca8418Interrupts() {}

bool displaySleeping, settingsShowing;
bool hardwarePowerHeld, hardwarePowerLongTriggered;
bool physicalStopHeld, physicalForwardHeld, physicalRedHeld, physicalBlueHeld;
unsigned long hardwarePowerPressedMs, lastWakeMs, physicalNavLastKeyMs, physicalVoiceOverlayShowAfterMs;
uint32_t physicalNavCurrentKey;
bool physicalNavCurrentPressed;
enum { LV_KEY_UP, LV_KEY_DOWN, LV_KEY_LEFT, LV_KEY_RIGHT, LV_KEY_NEXT, LV_KEY_PREV, LV_KEY_ENTER };
enum { SETTINGS_HOME } settingsView;
void wakeDisplay() { displaySleeping = false; }
bool buttonTestModeActive() { return false; }
void beginButtonTest(int, const char *) {}
void endButtonTest(int) {}
void enterPhysicalSettingsNav() {}
void exitPhysicalSettingsNav() {}
bool physicalSettingsPageActive() { return settingsShowing; }
bool physicalNavFocusedDropdownOpen() { return false; }
bool physicalNavFocusedWantsLeftRight() { return false; }
void openSettingsView(int) {}

const DeviceCommand *heldVoiceSearchCommand;
bool heldVoiceSearchFromTouch;
uint8_t heldVoiceSearchPhysicalKey;
void endVoiceSearchHold() {}
void beginHeldIrCommand(DeviceCommand *command, bool);
void endHeldIrCommand(DeviceCommand *command = nullptr) {}

int8_t pendingDeviceOpen;
uint8_t deviceReturnPage, currentPage, pageCount = 2;
void *deviceModal;
void lv_obj_del(void *) {}
void rebuildPages() {}
void renderAllPageSlots() {}
void applyBluetoothState() {}

String requestBody;
bool authorized = true;
int answered;
struct { String arg(const char *) { return requestBody; } } webServer;
bool requestAuthorized() { return authorized; }
void sendJson(int code, const char *) { answered = code; }

#include "buttons.inc"

void beginHeldIrCommand(DeviceCommand *command, bool) {
  if (command) transmitRuntimeCommand(command);
}

// ---- The tests.
void addDevice(const char *id, std::vector<const char *> labels) {
  Device &device = devices[DEVICE_COUNT++];
  device = {};
  strlcpy(device.id, id, sizeof(device.id));
  for (const char *label : labels) {
    DeviceCommand &command = device.commands[device.commandCount];
    strlcpy(command.label, label, sizeof(command.label));
    snprintf(command.id, sizeof(command.id), "%s%d", id, ++device.commandCount);
  }
  device.powerOnCommandIndex = device.powerOffCommandIndex = -1;
  for (PhysicalBinding &binding : device.physicalBindings) binding = {0xFF, 0xFF, false, 0xFF, false};
}

// A TV with separate ON and OFF, and a soundbar with one Power command. Nothing is on.
void setUp() {
  DEVICE_COUNT = ACTIVITY_COUNT = MACRO_COUNT = powerMemoryCount = 0;
  activeActivity = activeDevice = activeDeviceButton = -1;
  settingsShowing = activitySequenceActive = false;
  sent.clear();
  addDevice("tv", {"On", "Off", "Volume Up"});
  addDevice("bar", {"Power", "Vol+"});
  JsonDocument page;
  deserializeJson(page, R"({"powerTracking":{"enabled":true,"onCommandId":"tv1","offCommandId":"tv2"}})");
  loadPowerTracking(&devices[0], page.as<JsonObjectConst>());
  deserializeJson(page, R"({"powerTracking":{"enabled":true,"onCommandId":"bar1","offCommandId":"bar1"}})");
  loadPowerTracking(&devices[1], page.as<JsonObjectConst>());
  ACTIVITY_COUNT = MACRO_COUNT = 1;
  activities[0] = {};
  for (PhysicalBinding &binding : activities[0].physicalBindings) binding = {0xFF, 0xFF, false, 0xFF, false};
  macros[0] = {};
  strlcpy(macros[0].id, "m1", sizeof(macros[0].id));
  macros[0].steps[0] = {ActivityStep::COMMAND, 0, 2, 0, false};
  macros[0].steps[1] = {ActivityStep::COMMAND, 1, 1, 0, false};
  macros[0].stepCount = 2;
}
void bindActivity(const char *bindings) {
  JsonDocument source;
  deserializeJson(source["physicalBindings"], bindings);
  loadActivityBindings(activities[0], source.as<JsonObjectConst>());
}
void bindDevice(int index, const char *bindings) {
  JsonDocument page;
  deserializeJson(page["physicalBindings"], bindings);
  loadDeviceBindings(&devices[index], page.as<JsonObjectConst>());
}
const uint8_t POWER = 102, VOLUME_UP = 33;   // what the keypad chip calls them
std::string press(uint8_t key) {
  sent.clear();
  keyEvent = key | 0x80;
  serviceKeypad(clockMs);
  keyEvent = key;
  serviceKeypad(clockMs);
  while (activitySequenceActive) {
    clockMs += 200;
    serviceActivitySequence(clockMs);
  }
  return sent;
}

void testButtons() {
  setUp();
  check(press(POWER) == "", "Power does nothing when nothing is open");
  activeActivity = 0;
  check(press(POWER) == "" && activeActivity == 0, "an unassigned Power button leaves the activity open");
  bindActivity(R"({"Power":{"type":"command","deviceId":"bar","commandId":"bar1"}})");
  check(press(POWER) == "bar1" && activeActivity == 0, "Power sends the command it is assigned to");
  hardwarePowerHeld = false;
  keyEvent = POWER | 0x80;
  serviceKeypad(clockMs);
  check(hardwarePowerHeld && hardwarePowerPressedMs == clockMs, "holding Power is still timed for the restart");
  keyEvent = POWER;
  serviceKeypad(clockMs);
  check(!hardwarePowerHeld, "until it is released");
  settingsShowing = true;
  check(press(POWER) == "", "buttons send nothing while Settings is open");
}

void testMacros() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Volume Up":{"type":"macro","macroId":"m1"},"Power":{"type":"macro","macroId":"gone"}})");
  check(press(VOLUME_UP) == "tv3 bar2", "a macro on a button of an activity runs all its steps");
  check(press(POWER) == "", "a macro that no longer exists does nothing");
  activeDevice = 1;
  bindDevice(1, R"({"Power":{"type":"macro","macroId":"m1"}})");
  check(press(POWER) == "tv3 bar2", "a macro works on a button of a device too");
}

void testDeviceButton() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"command","deviceId":"bar","commandId":"bar1"},
                   "Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  bindDevice(0, R"({"Power":{"type":"command","deviceId":"tv","commandId":"tv2"}})");
  activeDeviceButton = 0;
  check(press(POWER) == "tv2", "an active device button takes over the buttons its device has assigned");
  check(press(VOLUME_UP) == "bar2", "and leaves the others to the activity");
  bindDevice(0, R"({"Volume Up":{"type":"macro","macroId":"m1"}})");
  check(press(VOLUME_UP) == "tv3 bar2", "a macro on the device counts as assigned");
  activeDeviceButton = -1;
  check(press(POWER) == "bar1", "tapping it again gives the activity its buttons back");
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  bindDevice(0, R"({"Volume Up":{"type":"command","deviceId":"tv","commandId":"removed"}})");
  activeDeviceButton = 0;
  check(press(VOLUME_UP) == "bar2", "a button whose command was removed counts as unassigned");
  activeDevice = 0;
  check(press(VOLUME_UP) == "", "an open device page never uses the activity's buttons");
}

void testAutoStart() {
  setUp();
  check(findAutoStartActivity() == -1, "no activity starts with the remote unless one is marked");
  activities[1] = activities[0];
  ACTIVITY_COUNT = 2;
  activities[1].autoStart = true;
  check(findAutoStartActivity() == 1, "the marked one does");
  activities[1].steps[0] = {ActivityStep::COMMAND, 0, 0, 0, false};
  activities[1].stepCount = 1;
  startActivitySequence(1);
  check(sent == "tv1" && rememberedDeviceOn(devices[0]), "and turns its devices on");
}

void testAllOff() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"allOff"}})");
  rememberDevicePower(devices[0], true);
  check(press(POWER) == "tv2", "All Off turns off only the devices that are on");
  check(activeActivity == -1 && !anyRememberedDeviceOn(), "leaves the activity, and remembers them as off");
}

void testAutomaticAssignment() {
  setUp();
  applySmartRuntimeBindings(devices[1]);
  activeDevice = 1;
  check(press(POWER) == "bar1" && press(VOLUME_UP) == "bar2", "buttons get the commands with a matching name");
  setUp();
  bindDevice(1, R"({"Power":{"type":"allOff"},"Volume Up":{"type":"macro","macroId":"m1"}})");
  applySmartRuntimeBindings(devices[1]);
  activeDevice = 1;
  check(press(VOLUME_UP) == "tv3 bar2", "but not a button that has a macro");
  rememberDevicePower(devices[0], true);
  check(press(POWER) == "tv2", "or All Off");
}

int correct(const char *body) {
  requestBody = body;
  answered = 0;
  handleDevicePowerApi();
  return answered;
}
std::string poweredOn() {
  JsonDocument doc;
  reportPoweredOn(doc);
  std::string text;
  serializeJson(doc["poweredOn"], text);
  return text;
}
void testPowerMemory() {
  setUp();
  check(poweredOn() == "[]", "the status lists no device while none is on");
  check(correct(R"({"deviceId":"tv","on":true})") == 200 && poweredOn() == R"(["tv"])", "Mark ON is remembered");
  check(sent == "", "and sends nothing to the device");
  check(transmitRuntimeCommand(&devices[0].commands[0], 1) == RUNTIME_COMMAND_SKIPPED,
        "an activity then does not turn it on again");
  check(correct(R"({"deviceId":"tv","on":false})") == 200 && poweredOn() == "[]", "Mark OFF is remembered");
  check(transmitRuntimeCommand(&devices[0].commands[0], 1) == RUNTIME_COMMAND_SENT && poweredOn() == R"(["tv"])",
        "an activity then turns it on");
  check(correct(R"({"deviceId":"new","on":true})") == 404, "an unknown device is refused");
  check(correct(R"({"deviceId":"tv"})") == 400 && correct("no JSON") == 400, "and so is an invalid request");
  authorized = false;
  check(correct(R"({"deviceId":"bar","on":true})") == 403 && poweredOn() == R"(["tv"])", "and one without access");
  authorized = true;
  for (powerMemoryCount = 1; powerMemoryCount < MAX_RUNTIME_DEVICES; powerMemoryCount++) {
    snprintf(powerMemory[powerMemoryCount].deviceId, 48, "removed%d", powerMemoryCount);
  }
  check(correct(R"({"deviceId":"bar","on":true})") == 507 && !locked, "a full power memory is reported");
}

void testPowerSettings() {
  setUp();
  check(devices[0].powerOnCommandIndex == 0 && devices[0].powerOffCommandIndex == 1 && devices[0].powerTrackingEnabled,
        "the ON and OFF commands chosen in WebConfig are used");
  JsonDocument page;
  deserializeJson(page, R"({"powerTracking":{"enabled":false,"onCommandId":"tv1","offCommandId":"tv2"}})");
  loadPowerTracking(&devices[0], page.as<JsonObjectConst>());
  check(!devices[0].powerTrackingEnabled && devices[0].powerTrackingConfigured, "and so is switching it off");
}

bool needsBluetooth() {
  findActivitiesUsingBluetooth();
  return activities[0].needsBluetooth;
}
void addTile(Tile::Kind kind, uint8_t device, const char *macro = "") {
  Tile &tile = activityTiles[0][activityTileCounts[0]++];
  tile = {};
  tile.kind = kind;
  tile.deviceIndex = device;
  strlcpy(tile.targetMacroId, macro, sizeof(tile.targetMacroId));
}
// The macro m1 uses both devices. The soundbar, device 1, is the Bluetooth one.
void testBluetoothActivities() {
  auto start = [] { setUp(); activityTileCounts[0] = 0; bluetoothDevice = 1; };
  start();
  check(!needsBluetooth(), "an activity without a Bluetooth device does not need Bluetooth");
  activities[0].deviceMask = 1;
  check(!needsBluetooth(), "nor does one with only an infrared device");
  activities[0].deviceMask = 2;
  check(needsBluetooth(), "one with a Bluetooth device does");
  start();
  addTile(Tile::MACRO, 0xFF, "gone");
  check(!needsBluetooth(), "a macro that no longer exists needs nothing");
  addTile(Tile::MACRO, 0xFF, "m1");
  check(needsBluetooth(), "a macro on the page that uses a Bluetooth device does");
  start();
  bindActivity(R"({"Power":{"type":"macro","macroId":"m1"}})");
  check(needsBluetooth(), "and so does one on a physical button");
  start();
  addTile(Tile::DEVICE, 0);
  check(!needsBluetooth(), "a device button for an infrared device does not");
  bindDevice(0, R"({"Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  check(needsBluetooth(), "unless one of its buttons controls the Bluetooth device");
}

// The .ir files are loaded first and must leave room for the other devices.
void testDeviceLimit() {
  JsonDocument doc;
  auto limit = [&](const char *devices) {
    deserializeJson(doc, devices);
    return irFileDeviceLimit(doc.as<JsonArrayConst>());
  };
  check(limit("[]") == MAX_RUNTIME_DEVICES, "infrared files may take every place if there is nothing else");
  check(limit(R"([{"id":"ble_chromecast"},{"id":"irf_1","fileBacked":true}])") == MAX_RUNTIME_DEVICES - 1,
        "a Bluetooth device keeps its place");
  std::string many = "[{}";
  for (int i = 0; i < 40; i++) many += ",{}";
  check(limit((many + "]").c_str()) == 0, "more devices than places leave none for files");

  setUp();
  while (DEVICE_COUNT < MAX_RUNTIME_DEVICES) {
    addDevice(("d" + std::to_string(DEVICE_COUNT)).c_str(), {"On", "Off"});
  }
  bluetoothDevice = MAX_RUNTIME_DEVICES - 1;
  activityTileCounts[0] = 0;
  bindActivity(R"({"Power":{"type":"command","deviceId":"d23","commandId":"d231"}})");
  check(activities[0].deviceMask == 1UL << 23, "an activity can use the last device");
  check(needsBluetooth(), "and connects Bluetooth for it");
}

int main() {
  testDeviceLimit();
  testBluetoothActivities();
  testButtons();
  testMacros();
  testDeviceButton();
  testAutoStart();
  testAllOff();
  testAutomaticAssignment();
  testPowerMemory();
  testPowerSettings();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
