# Remote firmware

The firmware that runs on the remote. It draws the touchscreen, reads the buttons,
and sends commands over infrared, Bluetooth and Wi-Fi. It also serves
[WebConfig](../webconfig/README.md), the web page where you set the remote up.

It runs on OpenRemote Rev 6, and should run on OMOTE Rev 5 without voice search. See
[Hardware compatibility](../../docs/HARDWARE.md).

[Install](#install) · [Features](#features) · [Integrations](#integrations) ·
[Save a log](#save-a-log-over-usb) ·
[For developers](#for-developers) · [Credits](#credits)

## Install

1. Download `OpenRemote_<version>.bin` from the [releases page](../../../../releases).
2. Connect the remote to your computer over USB and start
   [Studio](../studio/README.md).
3. Install the file with *Setup Remote*, both on a new remote and to update one. It also
   prepares the SD card. A new remote needs the WebConfig file too; it is optional if the
   remote already has it. Settings already on the card are
   kept.

If the remote runs the original project's firmware, do not install this file over
Wi-Fi with the original WebConfig. It would be written to the wrong place.

## Settings on the SD card

All settings are on the SD card, in the folder `/config`, and move with it to another
remote. Internal flash only has a copy, for the moment before the card is read and for a
start without a card.

| File | Holds |
|---|---|
| `settings.json` | Display, clock, sleep, buttons and all other settings |
| `credentials.json` | Wi-Fi networks and the Homebridge, MQTT and Home Assistant logins |
| `bluetooth.json` | Bluetooth pairings, per remote: they only work with the remote that made them |
| `runtime.json` | Not settings: devices, activities, macros and pages |

`credentials.json` and `bluetooth.json` are readable for anyone who has the card. If a
file is damaged, the remote uses the version before, `….previous.json`.

Battery history is not a setting: it is kept in internal flash. The remote copies it to
`/logs/battery-history.json` when a charger or USB cable is connected, once a day and
before deep sleep, and reads that copy only when its flash has been erased.

## Features

**New in this fork**

- **Device buttons**: a button on an activity's page that hands the physical buttons
  to one device; tap it again to hand them back. Buttons without an assignment on the
  device's page stay with the activity
- **Auto-active**: one activity can start together with the remote
- **Leave sequence**: an activity can run a macro when you leave it, also by entering
  another one. Devices that the new activity turns on stay on
- **Power On and Power Off**: commands that send nothing if the device is already on or off
- **Tap to enter**: an activity starts with a tap instead of a slide
- **Power button**: assignable like the other buttons, instead of always turning
  everything off and leaving the activity
- **Stay connected**: an option in *Settings → Wi-Fi* that keeps Wi-Fi on for up to four
  hours with the screen off, the same hold a connected TV gets, at the cost of battery life
- **Minimum and maximum press time**, for the screen and for the physical buttons: ignores
  presses that are too short, such as ghost touches, or too long. Set them in WebConfig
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
- Widgets for time, weather, battery and power use; [Media](#media-widget) does not work
  at the moment
- Brightness panel: tap the status bar on any page
- Settings for Adafruit and BuyDisplay screens

**Everyday use**

- Wakes when picked up, sleeps to save the battery
- Clock set over the network
- Backup and restore of everything, settings and Bluetooth pairings included, on the
  SD card. A backup contains your Wi-Fi passwords and logins in readable form, so keep
  it private

### Button shortcuts

These work from any page:

| Hold | Does |
|---|---|
| Power for 7 seconds | Restarts the remote |
| Stop + Forward | Opens Settings and turns touch off, to navigate with the buttons. Back leaves it |
| Red + Blue for 7 seconds | Resets the display settings and restarts, without asking. For a screen you cannot read; nothing else is changed. More in [Display hardware](../../docs/DISPLAY.md#if-the-screen-stays-dark-or-unreadable) |

All three also send the buttons' normal commands, except while Settings is open.

### Media widget

The Media widget always shows *Nothing playing*. Only the dock could tell the remote what is
playing, and support for the dock was removed. Controlling a Chromecast over Bluetooth still
works. Making the widget work with Chromecast directly is on the
[to-do list](../../docs/TODO.md#make-the-media-widget-work-with-chromecast).

## Integrations

Each is optional and works on its own. Set them up in WebConfig.

- **Home Assistant**: choose lights, switches, scenes and more from your server's
  list, as commands of one device or as a device each. Buttons show the
  live state. Needs a long-lived access token from your Home Assistant profile page.
- **MQTT**: a button publishes a message to a topic on your broker, and can show the
  last value of a state topic.
- **Homebridge**: choose accessories from your Homebridge server and control them.

Commands need Wi-Fi. If it is asleep, the first one takes a few seconds; *Stay
connected* avoids that.

## Save a log over USB

If something goes wrong, the log usually shows why. The remote does not store it: it only
sends it over USB, so what happened before you connect is not in it.

1. Do not restart the remote. Some problems only appear after hours, and a restart hides
   them.
2. Connect it over USB and close Studio, which uses the same port.
3. Find the port. On Windows it is the *USB-SERIAL CH340* entry in the Device Manager
   under *Ports*, such as `COM3`; on Linux usually `/dev/ttyUSB0`.
4. Start the log from the top of the repository, with your port. This needs one finished
   [build](#build-scripts), which installs the tool.

   Windows:

   ```powershell
   .\src\remote\.platformio\penv\Scripts\pio.exe device monitor -d src\remote -p COM3 --dtr 0 --rts 0 -f time -f esp32_exception_decoder -f log2file
   ```

   Linux:

   ```sh
   src/remote/.platformio/penv/bin/pio device monitor -d src/remote -p /dev/ttyUSB0 --dtr 0 --rts 0 -f time -f esp32_exception_decoder -f log2file
   ```

5. Do on the remote what goes wrong, then press Ctrl+C.

The log is in `src/remote/logs/`. `--dtr 0 --rts 0` keep the remote from restarting when
the port is opened. Crashes are decoded with the last build on this computer, so that has
to be the version on the remote.

A log can contain the name of your Wi-Fi network and your devices. Look through it before
you share it.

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

If both the pioarduino and the PlatformIO IDE extension are installed, Visual Studio
Code asks which one to keep active when you open this folder. Choose one: they do not
work together.

If the wrong serial port is used, add `--upload-port` or `--port` with the right
one.

### Testing

This tests parts of the firmware on the computer, without a remote. It compiles the
functions out of `pio_src/` with a pretend remote.

| You need | Windows | Linux |
|---|---|---|
| Python 3.10 or newer, no extra packages | [python.org](https://www.python.org) | usually installed, as `python3` |
| A C++ compiler | Visual Studio or its Build Tools, with *Desktop development with C++*; or g++ or clang++ | g++ or clang++, such as `sudo apt install g++` |
| One finished build, which downloads ArduinoJson | `.\src\remote\build-windows.ps1` | `./src/remote/build-linux.sh` |

Then run from the repository root. Only the name of Python differs, because many Linux
systems have no `python`:

| Windows | Linux |
|---|---|
| `python src/remote/test/run.py` | `python3 src/remote/test/run.py` |

It tests:

- `test/settings_test.cpp`: how settings, Bluetooth pairings, battery history and backups
  are read from and written to the SD card, and the device a paired TV gets
- `test/buttons_test.cpp`: what the physical buttons send, macros on them, entering
  and leaving activities, automatic assignment, and the power memory

The screen and touch are not tested. A new test is a `check(...)` in one of these files. If
a tested function is renamed or moved, `run.py` says which one to update.

### Project layout

- `pio_src/` is the firmware source. `main.cpp` holds `setup()` and `loop()`; the rest is
  in folders by subject, each file with one class or one job:

| Folder | What is in it |
|---|---|
| `core` | The version |
| `hardware`, `display`, `sensors`, `audio`, `power` | The board: pins and I2C, screen and backlight, motion, microphone, battery and sleep |
| `input` | Touch, the physical buttons and what they are assigned to |
| `infrared`, `irdb` | Sending and learning infrared, and searching the code database |
| `bluetooth` | Keyboard and voice remote over Bluetooth, and pairings |
| `network`, `integrations`, `weather`, `clock` | Wi-Fi, devices controlled over the network, weather and time |
| `model` | Devices, activities, macros and tiles, and loading them from the SD card |
| `control` | Sending commands, entering and leaving activities, and the power memory |
| `storage`, `settings`, `backup` | The SD card, the settings files, and backups |
| `ui`, `ui/settings`, `widgets` | Pages, settings pages and tiles on the screen |
| `web`, `usb` | The API for WebConfig, over Wi-Fi and USB |
| `util` | Small helpers |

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
