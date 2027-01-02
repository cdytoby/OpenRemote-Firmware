#!/usr/bin/env python3
"""Tests parts of the firmware on the computer, without a remote.

    python src/remote/test/run.py

Takes the functions to test out of pio_src and compiles them with a
pretend remote and the tests, so the tests always run the real code:

    settings_test.cpp   the files on the SD card, backups, and the device of a
                        paired TV
    buttons_test.cpp    physical buttons, macros on them, entering and leaving
                        activities, power memory,
                        which activities need Bluetooth or Wi-Fi, the device limit
    display_test.cpp    which display driver starts, and what reaches its bus
    battery_test.cpp    when connections give way to deep sleep, the search for a
                        TV, which Home Assistant tiles are read

Needs a C++ compiler (g++, clang++ or Visual Studio) and one finished firmware
build, which downloads the ArduinoJson library.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REMOTE = HERE.parent
SOURCE = REMOTE / "pio_src"
ARDUINOJSON = REMOTE / ".pio/libdeps/openremote_rev5/ArduinoJson/src"

# (file, the definitions to take from it), in the order settings_test.cpp needs them.
BATTERY = [("power/battery_history.h", ["BatteryHistorySample", "BatteryHistoryStore"])]
SETTINGS = [
    ("settings/config_file_lock.h", ["ConfigFileLock"]),
    ("settings/config_file.cpp", ["readConfigFile", "previousConfigPath", "loadConfigFile", "saveConfigFile"]),
    ("settings/settings_store.cpp", ["loadCardSettings", "mergeIncomingSettings"]),
    ("model/runtime_config.cpp", ["loadRuntimeConfig"]),
    ("settings/settings_store.cpp", ["describeCredentials", "saveSettingsToCard", "composeSettings"]),
    ("bluetooth/bluetooth_records.cpp", [
        "BLUETOOTH_BOND_NAMESPACE", "remoteBoardId", "readBluetoothRecords", "sameBluetoothRecords",
        "writeBluetoothRecords", "loadBluetoothPairingsFromCard", "saveBluetoothPairingsToCard"]),
    ("power/battery_history.cpp", [
        "batteryHistoryEmpty", "loadBatteryHistoryFromCard", "saveBatteryHistoryToCard"]),
    ("backup/remote_records.cpp", ["addRemoteRecordsToBackup", "hasBluetoothPairing", "restoreRemoteRecords"]),
    ("bluetooth/chromecast.h", ["BluetoothPresetCommand"]),
    ("bluetooth/chromecast.cpp", [
        "CHROMECAST_COMMANDS", "CHROMECAST_COMMAND_COUNT", "addDefaultPage", "ensureBluetoothRuntimeDevice"]),
    ("settings/settings_scheduler.cpp", [
        "scheduleBatteryHistorySave", "savePendingBatteryHistory", "scheduleSettingsSave",
        "scheduleBluetoothPairingsSave", "savePendingSettings", "savePendingPairings", "flushSettingsToCard"]),
    ("backup/backup_conversion.cpp", [
        "runtimeAssetPath", "runtimeThemePathForId", "normaliseRuntimeItemIcons",
        "rebuildRuntimeDerivedPages", "convertWebBackupToRuntime"]),
    ("backup/backup_restore.cpp", [
        "backupCategoryIsRestorable", "mergeRuntimeItemsById", "restoreCategoryBackup"]),
    ("backup/backup_progress_writer.h", ["BackupProgressWriter"]),
    ("backup/backup_create.cpp", ["createLcdFullBackup"]),
    ("backup/backup_restore.cpp", ["restoreLcdFullBackup"]),
]

# The same for buttons_test.cpp.
STRUCTS = [
    ("model/physical_binding.h", ["PhysicalBinding"]),
    ("model/activity.h", ["ActivityStep", "Activity"]),
    ("model/macro.h", ["Macro"]),
    ("model/tile.h", ["Tile"]),
    ("settings/user_settings.h", ["PRESS_MIN_MS_LIMIT", "PRESS_MAX_MS_LIMIT", "PRESS_WINDOW_MS"]),
    ("control/power_memory.h", ["PowerMemoryEntry"]),
    ("control/power_memory.cpp", ["powerMemory", "powerMemoryCount"]),
]
BUTTONS = [
    ("model/device_lookup.cpp", ["findRuntimeDevice", "findRuntimeCommand"]),
    ("model/activity_lookup.cpp", ["findRuntimeMacroIndex", "findAutoStartActivity"]),
    ("input/physical_buttons.cpp", [
        "PHYSICAL_BUTTON_NAMES", "PHYSICAL_SWITCH_NUMBERS", "physicalButtonIndex", "physicalButtonIndexForSwitch"]),
    ("input/smart_bindings.cpp", [
        "SmartBindingAlias", "SMART_BINDING_ALIASES", "normaliseSmartCommandName", "smartBindingRepeats",
        "applySmartRuntimeBindings"]),
    ("control/command_dispatch.h", ["RuntimePowerRole", "RuntimeCommandResult", "transmitRuntimeCommand"]),
    ("integrations/network_commands.h", ["startNetworkCommand"]),
    ("control/power_memory.cpp", [
        "powerMemoryIndex", "rememberedDeviceOn", "rememberDevicePower"]),
    ("control/command_dispatch.cpp", [
        "locateRuntimeCommand", "isPowerMemoryCommand", "runtimePowerRole", "transmitRuntimeCommand"]),
    ("control/activity_sequence.cpp", [
        "serviceActivitySequence", "queueSteps", "stepSends", "keepSharedDevicesOn", "startQueue",
        "queueActivitySequences", "activateMacro"]),
    ("input/keypad.cpp", [
        "POWER_SWITCH_NUMBER", "serviceHardwarePowerHold", "activePhysicalBinding", "boundCommand",
        "startButtonAction", "WaitingPress", "waitingPresses", "actsOnRelease", "serviceWaitingPresses",
        "releasedInTime", "serviceKeypad"]),
    ("settings/user_settings.cpp", ["setPressTimes"]),
    ("control/leave_activity.cpp", ["leaveActivity"]),
    ("bluetooth/bluetooth_demand.cpp", [
        "DeviceTest", "stepsUse", "bindingsUse", "activityUses", "findActivityConnections",
        "openPageNeedsWifi"]),
    ("infrared/ir_device_files.cpp", ["irFileDeviceLimit"]),
    ("web/command_api.cpp", ["handleDevicePowerApi"]),
    ("model/page_loader.cpp", [
        "leavesActivity", "loadPowerTracking", "LEAVE_COMMAND_ID", "addExtraCommand", "loadExtraDeviceCommands",
        "loadDeviceBindings"]),
    ("model/activity_loader.cpp", ["loadActivityBindings"]),
]

# The same for display_test.cpp.
DISPLAY = [
    ("display/lcd_panel.h", [
        "DISPLAY_MODULE_ST7789", "ST7789_BUS_HZ", "DISPLAY_DRIVER_LOVYAN", "DISPLAY_DRIVER_ARDUINO",
        "DISPLAY_DRIVER_ARDUINO_DMA"]),
    ("display/lcd_panel.cpp", ["effectiveLcdBusHz", "arduinoDmaBusHz"]),
    ("display/display_drivers.cpp", ["waitForArduinoDma", "drawArduinoBitmap"]),
    ("display/display_startup.cpp", [
        "UNFINISHED_STARTS_KEY", "MAX_UNFINISHED_STARTS", "displayDriverFellBack", "saveUnfinishedStarts",
        "beginDisplayStart", "finishDisplayStart", "keepFallbackDisplayDriver"]),
]

# The same for battery_test.cpp.
BATTERY_SAVING = [
    ("model/runtime_pages.h", ["PageKind", "RuntimePage"]),
    ("model/tile.h", ["Tile"]),
    ("network/wifi_profiles.cpp", ["wifiKeepAliveWanted"]),
    ("power/idle_power.cpp", ["CONNECTED_BLE_HOLD_MS", "WIFI_KEEP_ALIVE_HOLD_MS", "connectionsHeldLongEnough"]),
    ("bluetooth/bluetooth_connection.cpp", [
        "BLE_PAIRING_MIN_INTERVAL", "BLE_PAIRING_MAX_INTERVAL", "BLE_SEARCH_INTERVAL",
        "BLE_SLOW_SEARCH_INTERVAL", "BLE_SLOW_SEARCH_AFTER_MS", "bleSearchRestart",
        "startAdvertisingEvery", "advertiseBluetoothHid", "serviceBluetoothSearch"]),
    ("integrations/home_assistant.cpp", ["addShownEntity", "collectHomeAssistantEntities"]),
]

# Parts of a function whose rest needs the whole remote. Each becomes a function
# of its own: (its signature, file, from, up to but not including).
CREDENTIALS = [
    ("void applyCredentials(JsonVariantConst settings)", "settings/settings_json.cpp",
     '  JsonObjectConst credentials = settings["credentials"].as<JsonObjectConst>();\n'
     '  if (!credentials.isNull()) {', '  const char *configuredName = settings["remoteName"]'),
]
BUTTON_PARTS = [
    ("void reportPoweredOn(JsonDocument &doc)", "web/status_api.cpp",
     '  JsonArray poweredOn = doc["poweredOn"]', '  doc["activityCount"]'),
]


def read(file):
    path = SOURCE / file
    if not path.is_file():
        sys.exit(f"The firmware changed: there is no {file}. Update run.py.")
    return path.read_text(encoding="utf-8")


def definition(file, name):
    """A function, type or variable at the top level of a file."""
    lines = read(file).split("\n")
    for first, line in enumerate(lines):
        if not re.match(rf"(?!//|/?\*|#)\S.*\b{name}\b(?!\.)", line):
            continue
        last = first
        while not lines[last].split("  //")[0].rstrip().endswith((";", "{", "}")):
            last += 1
        if lines[last].endswith("{"):
            while not lines[last].startswith("}"):
                last += 1
        elif file.endswith(".cpp") and lines[last].endswith(");") and "=" not in line:
            continue   # only a declaration
        return "\n".join(lines[first:last + 1]) + "\n"
    sys.exit(f"The firmware changed: {name} is not in {file}. Update run.py.")


def take(sections):
    return "\n".join(definition(file, name) for file, names in sections for name in names)


def cut(signature, file, start, end):
    source = read(file)
    if source.count(start) != 1:
        sys.exit(f"The firmware changed: {start!r} occurs {source.count(start)} times in {file}. Update run.py.")
    begin = source.index(start)
    stop = source.find(end, begin + len(start))
    if stop < 0:
        sys.exit(f"The firmware changed: {end!r} not found in {file}. Update run.py.")
    return f"{signature} {{\n{source[begin:stop]}}}\n"


def take_parts(parts):
    return "".join(cut(*part) for part in parts)


def compile_command(test, program):
    source = str(HERE / test)
    for name in ("g++", "clang++", "c++"):
        if shutil.which(name):
            return [name, "-std=c++17", "-I.", f"-I{HERE}", f"-I{ARDUINOJSON}", source, "-o", program], None
    vswhere = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.is_file():
        found = subprocess.run([str(vswhere), "-latest", "-products", "*", "-requires",
                                "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                "-property", "installationPath"], capture_output=True, text=True).stdout.strip()
        if found:
            batch = (f'@call "{found}\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul 2>&1\r\n'
                     f'@cl /nologo /std:c++17 /Zc:__cplusplus /utf-8 /EHsc /I. "/I{HERE}" "/I{ARDUINOJSON}" '
                     f'"{source}" "/Fe:{program}"\r\n')
            return ["cmd", "/c", ".\\compile.bat"], batch
    sys.exit("No C++ compiler found. Install g++, clang++, or Visual Studio with C++.")


def run(test, includes):
    print(test, flush=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        for name, code in includes.items():
            (Path(folder) / name).write_text(code, encoding="utf-8")
        program = str(Path(folder) / "test.exe")
        command, batch = compile_command(test, program)
        if batch:
            # cmd reads a batch file in the system's own code page.
            (Path(folder) / "compile.bat").write_text(batch, encoding="oem", newline="")
        if subprocess.run(command, cwd=folder).returncode:
            print("The test did not compile.")
            return 1
        return subprocess.run([program], cwd=folder).returncode


def main():
    if not ARDUINOJSON.is_dir():
        sys.exit("ArduinoJson is missing. Build the firmware once first.")
    results = [
        run("settings_test.cpp", {"battery.inc": take(BATTERY),
                                  "firmware.inc": take_parts(CREDENTIALS) + take(SETTINGS)}),
        run("buttons_test.cpp", {"structs.inc": take(STRUCTS),
                                 "buttons.inc": "void leaveActivity();\n" + take(BUTTONS) +
                                                take_parts(BUTTON_PARTS)}),
        run("display_test.cpp", {"display.inc": take(DISPLAY)}),
        run("battery_test.cpp", {"battery.inc": take(BATTERY_SAVING)}),
    ]
    return 1 if any(results) else 0


if __name__ == "__main__":
    sys.exit(main())
