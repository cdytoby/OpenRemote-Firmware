# Sensor Test

Hardware self-test firmware for the remote. It checks every display bus pin, the
SD card and the microphone, prints a pass/fail report to the USB serial monitor
(115200 baud), and then shows live sensor readings on the screen.

It runs on OpenRemote Rev 6. It should also run on OMOTE Rev 5, but the microphone
check cannot pass there, because that board has none. See
[Hardware compatibility](../../docs/HARDWARE.md).

To install it, download `OpenRemote_SensorTest_<version>.bin` from the
[releases page](../../../../releases), or build it as described below. In Studio's
*Setup New Remote*, press **Detect**, then **Install Sensor Test**, and choose the
file. The SD card, with the remote's settings, is not
changed. Afterwards, choose the OpenRemote firmware on the same page and press
**Install** to have everything back, except Bluetooth pairings and battery
history.

## Build

Needs [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/),
and [Git](https://git-scm.com/downloads): the ESP32 platform this project uses
(pioarduino) refuses to build without it.
Run from the top of the repository.

Windows:

```powershell
.\src\sensor-test\build-windows.ps1
```

Linux:

```sh
./src/sensor-test/build-linux.sh
```

The result is
`releases/sensor-test/<version>/OpenRemote_SensorTest_<version>.bin`.

`pio run` in this folder, or the PlatformIO buttons in Visual Studio Code, build
the same firmware without copying it to `releases/`.

## Version

Change it in [`version.ini`](version.ini) only, and describe the change in
[`CHANGELOG.md`](CHANGELOG.md).

## ESP32 tools

The sensor test and the remote use the same version of the ESP32 platform but
not the same framework libraries: the remote compiles its own, with power
management on, and the sensor test uses the stock ones. PlatformIO keeps one
copy per tools folder, so each project has its own, set as `core_dir` in its
`platformio.ini`:

| Project | Tools folder |
|---|---|
| Remote | `src/remote/.platformio` |
| Sensor test | `src/sensor-test/.platformio` |

The first build downloads several GB. After that, building one never affects the
other. The folders are not in Git; deleting one only means downloading it again.
