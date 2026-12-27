#!/usr/bin/env python3
"""Tests parts of the firmware on the computer, without a remote.

    python src/remote/test/run.py

Takes the functions to test out of OpenRemote_1.0.ino and compiles them with a
pretend remote and the tests, so the tests always run the real code:

    settings_test.cpp   the files on the SD card, and backups
    buttons_test.cpp    physical buttons, macros on them, All Off, power memory,
                        which activities need Bluetooth, the device limit

Needs a C++ compiler (g++, clang++ or Visual Studio) and one finished firmware
build, which downloads the ArduinoJson library.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REMOTE = HERE.parent
ARDUINOJSON = REMOTE / ".pio/libdeps/openremote_rev5/ArduinoJson/src"

# (from, up to but not including), in the order settings_test.cpp needs them.
SECTIONS = [
    ("struct BatteryHistorySample {", "static const uint32_t BATTERY_HISTORY_MAGIC"),
    ("struct ConfigFileLock {", "// Leaves an empty object when neither"),
    ("bool readConfigFile(", "// Uploading an .ir file reloads"),
    ("// Leaves an empty object when neither", "/*\n  Writes the whole configuration to a temporary file"),
    ("void describeCredentials(JsonDocument &credentials) {", "// runtime.json as Studio expects it over USB"),
    ("static const char *BLUETOOTH_BOND_NAMESPACE", "void serviceSettingsSave("),
    ("String runtimeAssetPath(", "// A full backup previously only ever recorded"),
    ("// Rebuilds everything in runtime.json that is *derived*", "// Backups need *some* date"),
    ("struct BackupProgressWriter", "bool restoreNativeBackupAssets("),
    ("bool restoreLcdFullBackup(const char *name, String &error, bool reloadNow) {", "void formatBackupDisplayDate("),
]
# Only the part of applySettingsJson() that handles logins; the rest needs the
# whole remote.
CREDENTIALS = ('  JsonObjectConst credentials = settings["credentials"].as<JsonObjectConst>();\n'
               '  if (!credentials.isNull()) {', '  const char *configuredName = settings["remoteName"]')

# The same for buttons_test.cpp. With a name in front: only a part of a function,
# which becomes a function of its own.
STRUCTS = [
    ("struct PhysicalBinding {", "static const uint8_t MAX_DEVICE_WIDGETS"),
    ("struct Activity {", "struct Tile {"),
    ("struct Tile {", "/* ---"),
    ("struct PowerMemoryEntry {", "struct DeepSleepRuntimeState {"),
]
BUTTONS = [
    ("Device *findRuntimeDevice(const char *id) {", "int8_t findPowerCommandIndex("),
    ("int8_t findRuntimeMacroIndex(const char *macroId) {", "void activateMacro("),
    ("static const char *PHYSICAL_BUTTON_NAMES[", "// Starts or resumes Bluetooth if it is not running"),
    ("void serviceActivitySequence(unsigned long now) {", "void serviceHardwarePowerHold("),
    ("void activateMacro(uint8_t index) {", "void makeNestedActivityCard("),
    ("PhysicalBinding *activePhysicalBinding(", "uint32_t currentLcdOnDuty("),
    ("bool stepsNeedBluetooth(", "bool bluetoothActivitySessionRequired() {"),
    ("uint8_t irFileDeviceLimit(", "void loadIrDeviceFilesIntoRuntime("),
    ("void handleDevicePowerApi() {", "void handleCommandTest() {"),
    ("void reportPoweredOn(JsonDocument &doc)",
     '  JsonArray poweredOn = doc["poweredOn"]', '  doc["activityCount"]'),
    ("void loadPowerTracking(Device *device, JsonObjectConst page)",
     '    JsonObjectConst powerTracking = page["powerTracking"]', "    /*\n      A designed page shows"),
    ("void loadDeviceBindings(Device *device, JsonObjectConst page)",
     '    JsonObjectConst bindings = page["physicalBindings"]', "  }\n\n  for (uint8_t deviceIndex"),
    ("void loadActivityBindings(Activity &activity, JsonObjectConst source)",
     '    JsonObjectConst bindings = source["physicalBindings"]', '    for (JsonObjectConst step : source["steps"]'),
]


def cut(source, start, end):
    if source.count(start) != 1:
        sys.exit(f"The firmware changed: {start!r} occurs {source.count(start)} times. Update run.py.")
    begin = source.index(start)
    stop = source.find(end, begin + len(start))
    if stop < 0:
        sys.exit(f"The firmware changed: {end!r} not found. Update run.py.")
    return source[begin:stop]


def extract(source, sections):
    code = ""
    for *function, start, end in sections:
        part = cut(source, start, end)
        code += f"{function[0]} {{\n{part}}}\n" if function else part
    return code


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
    source = (REMOTE / "OpenRemote_1.0.ino").read_text(encoding="utf-8")
    login = "void applyCredentials(JsonVariantConst settings) {\n" + cut(source, *CREDENTIALS) + "}\n"
    results = [
        run("settings_test.cpp", {"battery.inc": extract(source, SECTIONS[:1]),
                                  "firmware.inc": login + extract(source, SECTIONS[1:])}),
        run("buttons_test.cpp", {"structs.inc": extract(source, STRUCTS),
                                 "buttons.inc": "void handleHardwareAllOff();\n" + extract(source, BUTTONS)}),
    ]
    return 1 if any(results) else 0


if __name__ == "__main__":
    sys.exit(main())
