#!/usr/bin/env python3
"""Tests the firmware's settings and backup code on the computer, without a remote.

    python src/remote/test/run.py

Takes the functions that read, merge and save the files on the SD card out of
OpenRemote_1.0.ino, and compiles them with settings_test.cpp: a pretend SD card,
a pretend flash memory, and the tests. So the tests always run the real code.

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

# (from, up to but not including), in the order the test needs them.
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


def cut(source, start, end):
    if source.count(start) != 1:
        sys.exit(f"The firmware changed: {start!r} occurs {source.count(start)} times. Update SECTIONS in run.py.")
    begin = source.index(start)
    stop = source.find(end, begin + len(start))
    if stop < 0:
        sys.exit(f"The firmware changed: {end!r} not found. Update SECTIONS in run.py.")
    return source[begin:stop]


def compile_command(program):
    source = str(HERE / "settings_test.cpp")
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


def main():
    if not ARDUINOJSON.is_dir():
        sys.exit("ArduinoJson is missing. Build the firmware once first.")
    source = (REMOTE / "OpenRemote_1.0.ino").read_text(encoding="utf-8")
    code = [cut(source, *section) for section in SECTIONS]
    login = "void applyCredentials(JsonVariantConst settings) {\n" + cut(source, *CREDENTIALS) + "}\n"
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        (Path(folder) / "battery.inc").write_text(code[0], encoding="utf-8")
        (Path(folder) / "firmware.inc").write_text(login + "\n".join(code[1:]), encoding="utf-8")
        program = str(Path(folder) / "settings_test.exe")
        command, batch = compile_command(program)
        if batch:
            # cmd reads a batch file in the system's own code page.
            (Path(folder) / "compile.bat").write_text(batch, encoding="oem", newline="")
        if subprocess.run(command, cwd=folder).returncode:
            sys.exit("The test did not compile.")
        return subprocess.run([program], cwd=folder).returncode


if __name__ == "__main__":
    sys.exit(main())
