# Building the remote firmware

## What you need

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/),
  or the pioarduino extension for Visual Studio Code, which includes it.
- [Git](https://git-scm.com/downloads). The ESP32 platform this project uses
  (pioarduino) refuses to build without it.

For the IDE, open this folder (`src/remote`) in Visual Studio Code.

The PlatformIO project builds the existing `OpenRemote_1.0.ino`; the INO file
remains the authoritative firmware source.

## PlatformIO toolbar

- Checkmark: compile the firmware.
- Right arrow: compile and upload over USB.
- Plug icon: open the serial monitor at 460800 baud.

The project is configured for the OpenRemote Rev 6 hardware (ESP32-S3 N16R8):

- 16 MB flash
- OPI PSRAM using the `qio_opi` memory configuration
- Existing dual-OTA 8 MB partition layout
- 460800 baud upload
- Timestamped serial output with automatic ESP32 crash decoding

The libraries are pinned in `platformio.ini`. PlatformIO installs them into the
project automatically; Arduino IDE's global library folder is not used.

The single `openremote_rev5` environment is the tested release target. Its
`custom_sdkconfig` rebuilds the ESP32 framework libraries with power management
on, so the first build takes much longer than later ones.

## Command-line equivalents

```sh
pio run
pio run --target upload
pio device monitor
```

Run the build script for your system (below) once before using these or the
toolbar. It corrects a version conflict between this ESP32 platform release and
PlatformIO 6.2, which otherwise stops the build with "No module named
'SCons...'". The correction stays in `src/remote/.platformio`; the script
explains it.

## Build scripts

Run from the top of the repository. No IDE is needed.

| Windows | Linux |
|---|---|
| `.\src\remote\build-windows.ps1` | `./src/remote/build-linux.sh` |

The script builds the firmware, checks it, and puts it in
`releases/remote/<version>/`. To compile everything again, add `-Clean` on
Windows or `--clean` on Linux. The ESP32 tools are kept apart from other
PlatformIO projects, in `src/remote/.platformio` (not in Git, several GB).

## Version

Change it in [`version.ini`](version.ini) only, and describe the change in
[`CHANGELOG.md`](CHANGELOG.md).
