// Tests for the physical buttons, macros on them, entering and leaving activities, and the power memory. Run with run.py,
// which explains how the firmware's own code gets in here.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
#include "Arduino.h"
#include <ArduinoJson.h>
#include <functional>

int failures = 0;
void check(bool ok, const char *what) {
  printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) failures++;
}

// ---- The rest of the remote, as far as the button code touches it.
struct {
  template <class... Values> void printf(const char *, Values...) {}
  void println(const char *) {}
  void flush() {}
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
const uint8_t DEVICE_COMMAND_NOT_ON_PAGE = 0xFF;
struct DeviceCommand {
  char label[28];
  char id[48];
  uint8_t slot;
  bool repeatDefault, showText;
  enum Kind : uint8_t { NONE, PARSED, HOMEASSISTANT, POWER_ON, POWER_OFF, LEAVE_ACTIVITY } kind;
};
#include "structs.inc"
struct Device {
  char name[32];
  char id[48];
  DeviceCommand commands[8];
  PhysicalBinding physicalBindings[PHYSICAL_BUTTON_COUNT];
  uint8_t commandCount;
  int16_t powerOnCommandIndex, powerOffCommandIndex;
  bool powerTrackingConfigured, powerTrackingEnabled;
};
Device devices[MAX_RUNTIME_DEVICES];
Activity activities[2];
Macro macros[2];
Tile activityTiles[2][4];
uint8_t activityTileCounts[2];
int bluetoothDevice = -1;
bool runtimeDeviceNeedsBluetooth(uint8_t index) { return index == bluetoothDevice; }
int wifiDevice = -1;
bool runtimeDeviceNeedsWifi(uint8_t index) { return index == wifiDevice; }
uint8_t DEVICE_COUNT, ACTIVITY_COUNT, MACRO_COUNT;
int activeActivity, activeDevice, activeDeviceButton;
bool activitySequenceActive;
const uint8_t MAX_QUEUED_STEPS = 4 * MAX_ACTIVITY_STEPS;
ActivityStep queue[MAX_QUEUED_STEPS + 1], *queuedSteps = queue;
uint8_t queuedStepCount, queuedLeaveEnd, nextQueuedStep;
unsigned long activitySequenceNextMs;
uint32_t activitySequencePoweredOnMask, activitySequenceNetworkTicket;

std::string sent;   // the ids of the infrared commands, in order
bool transmitIrCommand(const DeviceCommand &command) {
  sent += (sent.empty() ? "" : " ") + std::string(command.id);
  return true;
}

// The keypad chip: it keeps 10 events, and loses any more until they are read.
const int LOW = 0, HIGH = 1, PIN_TCA_INT = 8;
bool tca8418Ready = true, powerDown;
std::vector<uint8_t> keyEvents;
void key(uint8_t event) {
  if ((event & 0x7F) == 102) powerDown = event & 0x80;
  if (keyEvents.size() < 10) keyEvents.push_back(event);
}
int digitalRead(int) { return keyEvents.empty() ? HIGH : LOW; }
bool tcaReadRegister(uint8_t reg, uint8_t &value) {
  value = 0;
  if (reg == 0x03) value = (uint8_t)keyEvents.size();
  if (reg == 0x14) value = powerDown ? 0xDF : 0xFF;
  if (reg == 0x04 && !keyEvents.empty()) {
    value = keyEvents.front();
    keyEvents.erase(keyEvents.begin());
  }
  return true;
}
void clearTca8418Interrupts() {}
int restarts;
struct { void restart() { restarts++; } } ESP;
void flushSettingsToCard() {}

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
int releases;
void endHeldIrCommand(DeviceCommand *command = nullptr) { if (command) releases++; }
const DeviceCommand *voiceCommand;
bool isVoiceSearchCommand(const DeviceCommand *command) { return command && command == voiceCommand; }
uint16_t buttonMinPressMs, buttonMaxPressMs;
template <class Value> Value constrain(Value value, int low, int high) {
  return value < low ? low : value > high ? high : value;
}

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

// Commands over Wi-Fi: one at a time, sent when networkDone() says so.
uint32_t networkTicket;
std::string networkPowerDevice;
bool networkPowerOn;
bool isNetworkCommand(const DeviceCommand &command) { return command.kind == DeviceCommand::HOMEASSISTANT; }
bool networkCommandPending(uint32_t ticket) { return ticket && ticket == networkTicket; }

#include "buttons.inc"

RuntimeCommandResult startNetworkCommand(const DeviceCommand &command, uint32_t *ticket,
                                         const char *powerDeviceId, bool on) {
  static uint32_t tickets = 0;
  if (networkTicket) return RUNTIME_COMMAND_BUSY;
  sent += (sent.empty() ? "" : " ") + std::string(command.id);
  networkTicket = ++tickets;
  if (ticket) *ticket = networkTicket;
  networkPowerDevice = powerDeviceId ? powerDeviceId : "";
  networkPowerOn = on;
  return RUNTIME_COMMAND_SENT;
}
void networkDone(bool ok = true) {
  networkTicket = 0;
  if (ok && !networkPowerDevice.empty()) {
    rememberDevicePower(*findRuntimeDevice(networkPowerDevice.c_str()), networkPowerOn);
  }
}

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
  deserializeJson(page, R"([
    {"deviceId":"tv","powerTracking":{"enabled":true,"onCommandId":"tv1","offCommandId":"tv2"}},
    {"deviceId":"bar","powerTracking":{"enabled":true,"onCommandId":"bar1","offCommandId":"bar1"}}])");
  loadExtraDeviceCommands(page.as<JsonArrayConst>());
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
  ::key(key | 0x80);
  serviceKeypad(clockMs);
  ::key(key);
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
  key(POWER | 0x80);
  serviceKeypad(clockMs);
  check(hardwarePowerHeld && hardwarePowerPressedMs == clockMs, "holding Power is still timed for the restart");
  key(POWER);
  serviceKeypad(clockMs);
  check(!hardwarePowerHeld, "until it is released");
  settingsShowing = true;
  check(press(POWER) == "", "buttons send nothing while Settings is open");
}

// The remote's loop, as far as it concerns the keypad.
void runLoop(unsigned long ms) {
  for (unsigned long end = clockMs + ms; clockMs < end; clockMs += 10) {
    unsigned long now = clockMs;
    serviceKeypad(now);
    serviceHardwarePowerHold(now);
  }
}
void testPowerHold() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"command","deviceId":"bar","commandId":"bar1"},
                   "Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  restarts = 0;
  key(POWER | 0x80);
  runLoop(6500);
  check(restarts == 0, "holding Power for less than seven seconds does not restart");
  runLoop(1000);
  check(restarts == 1, "holding it for seven seconds does");
  key(POWER);
  runLoop(100);

  // Something else holds up the loop meanwhile, and the chip loses events.
  for (int more = 1; more <= 7; more++) {
    restarts = 0;
    key(POWER | 0x80);
    serviceKeypad(clockMs);
    key(POWER);
    for (int i = 0; i < more; i++) { key(POWER | 0x80); key(POWER); }
    clockMs += 10000;
    runLoop(20000);
    check(restarts == 0, ("pressing Power " + std::to_string(more) +
                          " more times while the remote is held up does not restart").c_str());
  }
  check(press(VOLUME_UP) == "bar2" && press(POWER) == "bar1", "the next press works again");

  restarts = 0;
  key(POWER | 0x80);
  serviceKeypad(clockMs);
  clockMs += 10000;
  runLoop(100);
  check(restarts == 1, "holding Power meanwhile still restarts");
  key(POWER);
  runLoop(100);
}

// The minimum and maximum press time.
void testPressTimes() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"macro","macroId":"m1"},
                   "Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  auto hold = [](unsigned long ms) {
    runLoop(100);
    sent.clear();
    releases = 0;
    key(VOLUME_UP | 0x80);
    runLoop(ms);
    std::string whileDown = sent;
    key(VOLUME_UP);
    runLoop(50);
    return whileDown + "/" + sent;
  };
  check(hold(10) == "bar2/bar2" && releases == 1, "without press times a button acts at once");
  check(hold(5000) == "bar2/bar2", "however long it is held");

  buttonMinPressMs = 100;
  check(hold(50) == "/", "a press shorter than the minimum does nothing");
  check(hold(150) == "bar2/bar2" && releases == 1, "a longer one acts once, while the button is down");
  check(press(VOLUME_UP) == "", "a press and release read together count as short");
  clockMs += 500;
  check(press(VOLUME_UP) == "bar2", "unless the remote did not look at the keypad for longer than that");
  runLoop(100);
  sent.clear();
  key(VOLUME_UP | 0x80);
  runLoop(50);
  key(POWER | 0x80);
  runLoop(70);
  check(sent == "bar2", "each of two buttons has its own time");
  settingsShowing = true;
  runLoop(200);
  settingsShowing = false;
  key(VOLUME_UP);
  key(POWER);
  runLoop(50);
  check(sent == "bar2" && !activitySequenceActive, "one that is still waiting when Settings opens does nothing");

  buttonMaxPressMs = 400;
  check(hold(50) == "/", "with a maximum too, a short press does nothing");
  check(hold(200) == "/bar2" && releases == 1, "a press in between acts when the button is released");
  check(hold(500) == "/", "a press longer than the maximum does nothing");
  voiceCommand = &devices[1].commands[1];
  check(hold(1000) == "bar2/bar2", "voice search starts while the button is down, and has no maximum");
  voiceCommand = nullptr;
  buttonMinPressMs = 0;
  check(hold(10) == "/bar2", "a maximum works without a minimum");
  restarts = 0;
  runLoop(100);
  sent.clear();
  key(POWER | 0x80);
  runLoop(7500);
  key(POWER);
  runLoop(50);
  check(restarts == 1 && !activitySequenceActive, "holding Power still restarts, without its own action");
  buttonMaxPressMs = 0;

  uint16_t low, high;
  auto times = [&](int newLow, int newHigh) {
    setPressTimes(low, high, newLow, newHigh);
    return std::to_string(low) + " " + std::to_string(high);
  };
  check(times(0, 0) == "0 0" && times(50, 420) == "50 420", "valid press times are kept");
  check(times(500, 300) == "500 700" && times(-5, 99999) == "0 2000" && times(9999, -1) == "500 0",
        "others are corrected, and the maximum stays above the minimum");
}

// The TV's commands go over Wi-Fi, the soundbar's are infrared.
void testNetworkCommands() {
  setUp();
  networkTicket = 0;
  for (int i = 0; i < 3; i++) devices[0].commands[i].kind = DeviceCommand::HOMEASSISTANT;
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"command","deviceId":"tv","commandId":"tv3"},
                   "Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  check(press(POWER) == "tv3", "a command over Wi-Fi is started");
  check(press(POWER) == "" && press(POWER) == "", "pressing it again is ignored while it is being sent");
  check(press(VOLUME_UP) == "bar2", "infrared works meanwhile");
  networkDone(false);
  check(press(POWER) == "tv3", "and once it is done, or has failed, the button works again");

  sent.clear();
  activateMacro(0);   // tv3, then bar2
  auto wait = [](unsigned long ms) {
    for (unsigned long end = clockMs + ms; clockMs < end; clockMs += 50) serviceActivitySequence(clockMs);
  };
  wait(3000);
  check(sent == "", "a macro waits for the command that is being sent, instead of skipping its step");
  networkDone();
  wait(3000);
  check(sent == "tv3", "then sends its own, and waits until that is sent");
  networkDone();
  wait(3000);
  check(sent == "tv3 bar2" && !activitySequenceActive, "before it continues");

  macros[0].steps[0] = {ActivityStep::COMMAND, 0, 2, 0, false};
  macros[0].steps[1] = {ActivityStep::DELAY, 0, 0xFF, 2000, false};
  macros[0].steps[2] = {ActivityStep::COMMAND, 1, 1, 0, false};
  macros[0].stepCount = 3;
  sent.clear();
  activateMacro(0);
  wait(5000);
  networkDone();
  wait(1500);
  check(sent == "tv3", "a delay starts when the command is sent");
  wait(1000);
  check(sent == "tv3 bar2", "and then the macro goes on");

  sent.clear();
  activateMacro(0);
  wait(100);
  macros[0].steps[0] = {ActivityStep::COMMAND, 1, 0, 0, false};
  macros[0].stepCount = 1;
  activateMacro(0);
  check(sent == "tv3 bar1", "a new macro does not wait for the one it replaces");
  networkDone();

  DeviceCommand *powerOn = findRuntimeCommand(&devices[0], "power:on");
  sent.clear();
  transmitRuntimeCommand(powerOn);
  check(sent == "tv1" && !rememberedDeviceOn(devices[0]), "Power On over Wi-Fi is remembered only once it is sent");
  networkDone(false);
  check(!rememberedDeviceOn(devices[0]), "and not if that fails");
  transmitRuntimeCommand(powerOn);
  networkDone();
  check(rememberedDeviceOn(devices[0]), "but if it works, it is");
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
  activities[1].steps[0] = {ActivityStep::COMMAND, 0, 3, 0, false};   // Power On
  activities[1].stepCount = 1;
  queueActivitySequences(-1, 1);
  serviceActivitySequence(clockMs);
  check(sent == "tv1" && rememberedDeviceOn(devices[0]), "and turns its devices on");
}

// Lets a running sequence finish.
std::string rest() {
  while (activitySequenceActive) {
    clockMs += 200;
    serviceActivitySequence(clockMs);
  }
  return sent;
}
uint8_t commandIndex(int device, const char *id) {
  return (uint8_t)(findRuntimeCommand(&devices[device], id) - devices[device].commands);
}
void testPowerCommands() {
  setUp();
  check(devices[0].commandCount == 5 && commandIndex(0, "power:on") == 3 && commandIndex(0, "power:off") == 4,
        "a device with power memory has Power On and Power Off");
  check(devices[0].commands[3].slot == DEVICE_COMMAND_NOT_ON_PAGE, "which its page shows only if they are placed there");
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"command","deviceId":"bar","commandId":"power:on"},
                   "Volume Up":{"type":"command","deviceId":"bar","commandId":"power:off"}})");
  check(press(POWER) == "bar1" && rememberedDeviceOn(devices[1]), "Power On sends the chosen command and remembers it");
  check(press(POWER) == "", "and sends nothing while the device is on");
  check(press(VOLUME_UP) == "bar1" && !rememberedDeviceOn(devices[1]), "Power Off turns it off with the same command");
  check(press(VOLUME_UP) == "", "and sends nothing while the device is off");
  macros[0].steps[0] = {ActivityStep::COMMAND, 0, commandIndex(0, "power:on"), 0, false};
  macros[0].steps[1] = {ActivityStep::DELAY, 0, 0xFF, 5000, true};
  macros[0].steps[2] = {ActivityStep::COMMAND, 1, 1, 0, false};
  macros[0].stepCount = 3;
  sent.clear();
  unsigned long start = clockMs;
  activateMacro(0);
  check(rest() == "tv1 bar2" && clockMs - start >= 5000, "they work in a macro, which then waits for the device");
  sent.clear();
  start = clockMs;
  activateMacro(0);
  check(rest() == "bar2" && clockMs - start < 5000, "and does not send or wait if it was already on");

  setUp();
  DEVICE_COUNT = 0;
  addDevice("tv", {"On", "Off"});
  JsonDocument pages;
  deserializeJson(pages, R"([{"deviceId":"tv","powerTracking":{"enabled":true,"onCommandId":"tv1","offCommandId":""},
    "items":[{"type":"button","action":"allOff"},{"type":"button","action":"allOff"}]}])");
  loadExtraDeviceCommands(pages.as<JsonArrayConst>());
  check(devices[0].commandCount == 4 && !findRuntimeCommand(&devices[0], "power:off") &&
        findRuntimeCommand(&devices[0], "leave:activity"), "a device gets only the extra commands it can use");
  DEVICE_COUNT = 0;
  addDevice("tv", {"On", "Off"});
  deserializeJson(pages, R"([{"deviceId":"tv","powerTracking":{"enabled":false,"onCommandId":"tv1","offCommandId":"tv2"}}])");
  loadExtraDeviceCommands(pages.as<JsonArrayConst>());
  check(devices[0].commandCount == 2, "and none without power memory");
}

ActivityStep sends(int device, const char *id) {
  return {ActivityStep::COMMAND, (uint8_t)device, commandIndex(device, id), 0, false};
}
void change(int from, int to) {
  queueActivitySequences(from, to);
  serviceActivitySequence(clockMs);
}
void testLeaveSequence() {
  setUp();
  activeActivity = 0;
  bindActivity(R"({"Power":{"type":"allOff"}})");
  rememberDevicePower(devices[0], true);
  check(press(POWER) == "" && activeActivity == -1, "without a leave sequence, leaving sends nothing");
  check(rememberedDeviceOn(devices[0]), "and leaves the devices on");
  activeActivity = 0;
  activities[0].leaveSteps[0] = sends(0, "power:off");
  activities[0].leaveSteps[1] = sends(1, "power:off");
  activities[0].leaveSteps[2] = sends(1, "bar1");
  activities[0].leaveStepCount = 3;
  check(press(POWER) == "tv2 bar1" && activeActivity == -1, "a leave sequence runs, Power Off only where it is needed");
  check(!rememberedDeviceOn(devices[0]), "and is remembered");
  check(press(POWER) == "", "with no activity open, there is nothing to leave");
}

void testChangeActivity() {
  setUp();
  ACTIVITY_COUNT = 2;
  activities[1] = activities[0];
  activities[0].leaveSteps[0] = sends(0, "power:off");
  activities[0].leaveSteps[1] = sends(1, "power:off");
  activities[0].leaveSteps[2] = sends(0, "tv3");
  activities[0].leaveStepCount = 3;
  activities[1].steps[0] = sends(0, "power:on");
  activities[1].steps[1] = sends(1, "bar2");
  activities[1].stepCount = 2;
  rememberDevicePower(devices[0], true);
  rememberDevicePower(devices[1], true);
  change(0, 1);
  check(rest() == "bar1 tv3 bar2", "changing the activity leaves the old one, then enters the new one");
  check(rememberedDeviceOn(devices[0]) && !rememberedDeviceOn(devices[1]), "a device both use stays on");
  rememberDevicePower(devices[0], false);
  sent.clear();
  change(0, 1);
  check(rest() == "tv3 tv1 bar2", "and is turned on if it was off");

  rememberDevicePower(devices[1], true);
  sent.clear();
  change(0, 1);   // sends the first step, the soundbar's Power Off
  change(1, -1);
  check(rest() == "bar1 tv3", "a quick second change finishes leaving, and does not finish entering");
  sent.clear();
  change(0, 1);
  activateMacro(0);
  check(rest() == "tv3 tv3 bar2", "and so does a macro");

  activities[0].leaveStepCount = activities[1].stepCount = MAX_ACTIVITY_STEPS;
  for (ActivityStep &step : activities[0].leaveSteps) step = sends(1, "bar2");
  for (ActivityStep &step : activities[1].steps) step = sends(1, "bar2");
  for (int i = 0; i < 10; i++) queueActivitySequences(0, 1);
  check(queuedStepCount == MAX_QUEUED_STEPS, "too many quick changes do not write past the end");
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
  check(press(POWER) == "" && activeDevice == -1, "or leaves the activity");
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
  check(transmitRuntimeCommand(&devices[0].commands[3]) == RUNTIME_COMMAND_SKIPPED,
        "Power On then does not turn it on again");
  check(correct(R"({"deviceId":"tv","on":false})") == 200 && poweredOn() == "[]", "Mark OFF is remembered");
  check(transmitRuntimeCommand(&devices[0].commands[3]) == RUNTIME_COMMAND_SENT && poweredOn() == R"(["tv"])",
        "Power On then turns it on");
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
  findActivityConnections();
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
  activities[0].leaveSteps[0] = {ActivityStep::COMMAND, 1, 1, 0, false};
  activities[0].leaveStepCount = 1;
  check(needsBluetooth(), "and one that runs on leaving");
  start();
  addTile(Tile::DEVICE, 0);
  check(!needsBluetooth(), "a device button for an infrared device does not");
  bindDevice(0, R"({"Volume Up":{"type":"command","deviceId":"bar","commandId":"bar2"}})");
  check(needsBluetooth(), "unless one of its buttons controls the Bluetooth device");
}
void testWifiActivities() {
  setUp();
  activityTileCounts[0] = 0;
  bluetoothDevice = -1;
  wifiDevice = 1;
  activeActivity = 0;
  activeDevice = -1;
  activities[0].deviceMask = 1;
  findActivityConnections();
  check(!openPageNeedsWifi(), "an activity without Wi-Fi commands does not connect on waking");
  activities[0].deviceMask = 2;
  findActivityConnections();
  check(openPageNeedsWifi() && !activities[0].needsBluetooth, "one with them does, and needs no Bluetooth");
  activeActivity = -1;
  check(!openPageNeedsWifi(), "only while it is open");
  activeDevice = 1;
  check(openPageNeedsWifi(), "and so does the page of such a device");
  activeDevice = -1;
  wifiDevice = -1;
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
  testWifiActivities();
  testButtons();
  testPowerHold();
  testPressTimes();
  testNetworkCommands();
  testMacros();
  testDeviceButton();
  testAutoStart();
  testPowerCommands();
  testLeaveSequence();
  testChangeActivity();
  testAutomaticAssignment();
  testPowerMemory();
  testPowerSettings();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
