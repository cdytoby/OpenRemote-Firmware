# OpenRemote Sensor Test

Firmware that checks the remote's hardware, for a newly built board or to find a
fault. It takes the place of the remote firmware while you test.

It is made for OpenRemote Rev 6.

OMOTE Rev 5 should work too, but is untested. It has no microphone, so that check
fails there. See [Hardware compatibility](../../docs/HARDWARE.md).

[Install](#install) · [Features](#features) · [For developers](#for-developers) ·
[Credits](#credits)

## Install

Download `OpenRemote_SensorTest_<version>.bin` from the
[releases page](../../../../releases). In [Studio](../studio/README.md), open *Setup New
Remote*, press **Detect**, then **Install Sensor Test**, and choose the file.

**To go back**, [install the remote firmware](../studio/README.md#setting-up-a-brand-new-remote)
again. The settings on the SD card are kept, with firmware 7.1 or newer also Bluetooth
pairings and battery history.

## Features

**Checks once at every start**, and reports pass or fail over USB:

- Display connection: every pin, and shorts between them
- Display power control
- SD card: writes, reads and deletes a small file
- Microphone

To read the report, open a serial monitor at 115200 baud and press Reset on the remote.

**Shows live on the screen:**

- Whether the motion sensor, keypad chip, battery gauge and touch controller respond
- Movement, microphone level, battery and touch position

The infrared LED blinks every few seconds. Button presses are not shown.

## For developers

### What you need

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/),
  or the pioarduino extension for Visual Studio Code, which includes it.
- [Git](https://git-scm.com/downloads). The ESP32 platform this project uses
  (pioarduino) refuses to build without it.

### Build scripts

Run from the top of the repository. No IDE is needed.

| Windows | Linux |
|---|---|
| `.\src\sensor-test\build-windows.ps1` | `./src/sensor-test/build-linux.sh` |

The script builds the firmware, checks it, and puts
`OpenRemote_SensorTest_<version>.bin` in `releases/sensor-test/<version>/`.

The first build downloads the ESP32 tools (several GB). They are kept in
`src/sensor-test/.platformio` (not in Git), apart from the remote's: the remote
compiles its own ESP32 framework libraries, while the sensor test uses the standard
ones.

### Visual Studio Code and the command line

Open this folder (`src/sensor-test`) in Visual Studio Code, or run the commands in it:

| Toolbar | Command | Does |
|---|---|---|
| Checkmark | `pio run` | Compiles the firmware |
| Right arrow | `pio run --target upload` | Compiles and uploads over USB |
| - | `pio device monitor --baud 115200` | Opens the serial monitor |

The toolbar's serial monitor (plug) uses the wrong speed, 460800, and shows unreadable
text. Use the command instead.

If the wrong serial port is used, add `--upload-port` or `--port` with the right one.

### Project layout

- `pio_src/` is the source. `main.cpp` holds `setup()` and `loop()`; the rest is in
  folders by subject, each file with one class or one job:

| Folder | What is in it |
|---|---|
| `core` | The version |
| `hardware`, `display`, `sensors`, `audio` | The board: pins, I2C and infrared LED, screen, sensors and touch, microphone |
| `selftest` | The checks at every start, and their report |
| `dashboard` | The live screen, one file per panel |

- `platformio.ini` holds the settings for the hardware and pins the display library.
- `partitions.csv` divides the flash. It is a copy of the remote's; keep the two the
  same.

### Version

Change it in [`version.ini`](version.ini) only, and describe the change in
[`CHANGELOG.md`](CHANGELOG.md), which holds the version history.

## Credits

This is a fork of [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, based on its Sensor Test 2.10.
