# Remote firmware

The firmware that runs on the remote. It draws the touchscreen, reads the buttons,
and sends commands over infrared, Bluetooth and Wi-Fi. It also serves
[WebConfig](../webconfig/README.md), the web page where you set the remote up.

It runs on OpenRemote Rev 6, and should run on OMOTE Rev 5 without voice search. See
[Hardware compatibility](../../docs/HARDWARE.md).

[Install](#install) · [Features](#features) · [Integrations](#integrations) ·
[For developers](#for-developers) · [Credits](#credits)

## Install

1. Download `OpenRemote_<version>.bin` from the [releases page](../../../../releases).
2. Connect the remote to your computer over USB and start
   [Studio](../studio/README.md).
3. Install the file:
   - **New remote:** *Setup New Remote*. It also asks for the WebConfig file and
     prepares the SD card.
   - **Update:** *Recovery → Update Firmware*. All settings are kept.

If the remote runs the original project's firmware, do not install this file over
Wi-Fi with the original WebConfig. It would be written to the wrong place.

## Features

**New in this fork**

- **Device buttons**: a button on an activity's page that hands all physical buttons
  to one device; tap it again to hand them back
- **Stay connected**: an option in *Settings → Wi-Fi* that keeps Wi-Fi on all the
  time, at the cost of battery life
- **Wi-Fi symbol** in the status bar while connected
- **SD card formatting** inside the remote, started from Studio

**Control**

- Infrared: send commands, and learn them from an existing remote
- Bluetooth: control Android TV and Chromecast like their own remote
- Voice search on the TV through the built-in microphone
- Activities, devices and macros, with every physical button assignable
- Infrared database on the SD card, searched by the remote itself, offline

**Screen**

- Swipeable pages, designed in WebConfig, with your own icons and themes
- Widgets for time, weather, battery, power use and media
- Brightness panel: tap the status bar on any page
- Settings for Adafruit and BuyDisplay screens

**Everyday use**

- Wakes when picked up, sleeps to save the battery
- Clock set over the network
- Backup and restore on the SD card. A backup contains your Wi-Fi passwords and
  logins in readable form, so keep it private

**Button shortcuts**, from any page:

| Hold | Does |
|---|---|
| Stop + Forward | Opens Settings and turns touch off, to navigate with the buttons. Back leaves it |
| Red + Blue for 7 seconds | Resets the display settings and restarts, without asking. For a screen you cannot read; nothing else is changed |

Both also send the buttons' normal commands.

## Integrations

Each is optional and works on its own. Set them up in WebConfig.

- **Home Assistant**: choose lights, switches, scenes and more from your server's
  list. Buttons show the live state. Needs a long-lived access token from your Home
  Assistant profile page.
- **MQTT**: a button publishes a message to a topic on your broker, and can show the
  last value of a state topic.
- **Homebridge**: choose accessories from your Homebridge server and control them.

Commands need Wi-Fi. If it is asleep, the first one takes a few seconds; *Stay
connected* avoids that.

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
| `.\src\remote\build-windows.ps1` | `./src/remote/build-linux.sh` |

The script builds the firmware, checks it, and puts it in
`releases/remote/<version>/`:

| File | Use |
|---|---|
| `OpenRemote_<version>.bin` | Sets up or updates a remote, with Studio |
| `OpenRemote_<version>.elf` | Decodes this version's crash logs |

To compile everything again, add `-Clean` on Windows or `--clean` on Linux.

The first build downloads the ESP32 tools (several GB) and rebuilds the ESP32
framework libraries with power management on, so it takes much longer than later
ones. The tools are kept apart from other PlatformIO projects, in
`src/remote/.platformio` (not in Git).

### Visual Studio Code and the command line

Run the build script once first. It corrects a version conflict between this
ESP32 platform release and PlatformIO 6.2, which otherwise stops the build with
"No module named 'SCons...'". The correction stays in `src/remote/.platformio`;
the script explains it.

Then open this folder (`src/remote`) in Visual Studio Code, or run the commands
in it:

| Toolbar | Command | Does |
|---|---|---|
| Checkmark | `pio run` | Compiles the firmware |
| Right arrow | `pio run --target upload` | Compiles and uploads over USB |
| Plug | `pio device monitor` | Opens the serial monitor, with timestamps and decoded crashes |

If the wrong serial port is used, add `--upload-port` or `--port` with the right
one.

### Project layout

- `OpenRemote_1.0.ino` is the firmware source. `pio_src/` only wraps it for
  PlatformIO.
- `platformio.ini` holds the settings for the hardware (ESP32-S3 N16R8: 16 MB
  flash, 8 MB OPI PSRAM) and pins the libraries, which PlatformIO installs into
  the project. The Arduino IDE's library folder is not used.
- `openremote_rev5` is the only environment, and the tested release target.
- `partitions.csv` divides the flash.

### Version

Change it in [`version.ini`](version.ini) only, and describe the change in
[`CHANGELOG.md`](CHANGELOG.md), which holds the full version history.

## Credits

This is a fork of [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, based on its remote firmware 6.12. OpenRemote grew out of
[OMOTE](https://github.com/OMOTE-Community), the open universal remote whose hardware
it builds on.
