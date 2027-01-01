# OpenRemote Firmware

Firmware and tools for an open-source universal remote with a touchscreen and
physical buttons. It controls TVs, amplifiers, media players and smart home
devices over infrared, Bluetooth and Wi-Fi.

- Set up by point and click; no programming.
- Runs locally: no cloud, no account.
- Settings, screens and the infrared database are on the remote's own SD card.

This is a fork of the [original OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware).
See [Compare to the original](#compare-to-the-original) before
mixing files from both.

This project is adjusted after my personal requirements. So it's not a 100% replacement or continuation to original firmware. 
And I also know that I won't maintain it for long.
Also, if you need dock feature, stay on the original.

[Hardware](#hardware) · [Components](#components) · [Features](#features) ·
[Getting started](#getting-started) · [Updating](#updating) ·
[Compare to the original](#compare-to-the-original) · [Development](#development)

## Hardware

| Board | Works? | Hardware files |
|---|---|---|
| **OpenRemote Rev 6** | Yes; the board this firmware is made for | [OpenRemote Hardware](https://github.com/LORDSn1per/OpenRemote-Hardware) |
| **OMOTE Rev 5** | Should work, without voice search: it has no microphone. Not tested with the current versions | [OMOTE Hardware](https://github.com/OMOTE-Community/OMOTE-Hardware) |
| **OMOTE Rev 1 to 4** | No: different processor, no SD card | Use the [OMOTE firmware](https://github.com/OMOTE-Community/OMOTE-Firmware) |

> **Battery:** the plus and minus pins of the battery connector are swapped
> between Rev 5 and Rev 6. Check the polarity before moving a battery from one to
> the other.

The remote also needs a microSD card. More in [Hardware compatibility](docs/HARDWARE.md)
and [Display hardware](docs/DISPLAY.md), which screens fit and what to do about ghost touches.

## Components

| Component | What it is |
|---|---|
| [Remote firmware](src/remote/README.md) | Runs on the remote: screen, buttons, infrared, Bluetooth, Wi-Fi |
| [Studio](src/studio/README.md) | Desktop app for Windows and Linux. Installs the firmware over USB, builds the infrared database, repairs a remote |
| [WebConfig](src/webconfig/README.md) | Web page served by the remote. Everyday setup from a computer or phone |
| [Sensor Test](src/sensor-test/README.md) | Optional firmware that checks the hardware of a new board |

    Studio (computer) ──USB──► Remote ◄──Wi-Fi──► WebConfig (browser)
                                 │
                                 ├── infrared ──► TV, amplifier, ...
                                 ├── Bluetooth ─► Android TV, Chromecast
                                 └── Wi-Fi ─────► Home Assistant, MQTT, Homebridge

## Features

### Remote firmware

- Activities, devices and macros on a colour touchscreen
- Infrared sending, and learning from an existing remote
- Bluetooth control of Android TV and Chromecast, with voice search
- Home Assistant, MQTT and Homebridge, with live state on the buttons
- Widgets for time, weather, battery and power use. The Media widget
  [does not work at the moment](src/remote/README.md#media-widget)
- [Button shortcuts](src/remote/README.md#button-shortcuts) to restart the remote, open
  Settings, or rescue an unreadable screen
- Backup and restore on the SD card
- Wakes when picked up, sleeps to save the battery

### Studio

- Sets up a new remote: firmware, SD card, WebConfig and icons
- Updates the firmware of a remote in use; the settings stay on its SD card
- Builds an infrared database of many devices from five sources, Logitech Harmony
  included
- Repairs a remote that does not start, and formats its SD card
- Backs up the whole remote to one file, and restores it, also a backup from WebConfig
- Restores factory settings

### WebConfig

- Screen designer with a live preview on the remote
- Activities, macros and physical button assignment
- Search in the infrared database, and test commands before adding them
- Own icons, themes and widgets
- Backup and restore, and export of single devices
- SD card file manager

### Sensor Test

- Checks the display connection, SD card and microphone
- Shows live sensor, battery and touch readings

## Getting started

You need an assembled remote, a microSD card, a USB cable, and a Windows (10 or
11) or Linux (x86_64) computer.

**1. Download** the newest of each from the [releases page](../../releases):

| File | What it is |
|---|---|
| `OpenRemote-Studio-<version>-Windows.zip` or `-Linux.tar.gz` | Studio |
| `OpenRemote_<version>.bin` | Remote firmware |
| `OpenRemote_WebConfig_<version>.html` | WebConfig |

**2. Start Studio.** Extract the whole folder and start `OpenRemote Studio`. It
opens in your browser.

**3. Install.** Put the SD card in the remote and connect it over USB. In *Setup
Remote*, choose the USB port, press **Detect**, choose the firmware and
WebConfig files, and press **Install**.

**4. Connect to Wi-Fi.** On the remote, open *Settings → Wi-Fi* and join your
network.

**5. Open WebConfig.** Scan the QR code in *Settings → Wi-Fi Config*, or type the
address shown there into a browser. Add your devices and design your screens.

**6. Add the infrared database** (optional). Build it in Studio's *IRDB Builder*,
then copy it to the remote with WebConfig.

Details and help: [Studio](src/studio/README.md) ·
[WebConfig](src/webconfig/README.md)

## Updating

- **Firmware:** in Studio, *Setup Remote*, over USB, as in step 3 above. The WebConfig
  file is optional here; without it, the remote keeps the one it has. The SD card keeps all settings; leave *Format SD card* off.
  From firmware before 7.1, Bluetooth devices have to be paired again and the battery
  history starts over.
- **WebConfig:** in WebConfig, *Settings → WebConfig*, and choose the new `.html`.
- **Studio:** replace its folder with the new one.

Make a backup before larger changes, in WebConfig or with *Recovery → Backup* in
Studio. Keep the file private: it contains
your Wi-Fi passwords and logins in readable form.

## Compare to the original

This fork is based on these versions of the original:

| Component | Based on |
|---|---|
| Remote firmware | 6.12 |
| Studio | 2.88 |
| WebConfig | 3.50 |
| Sensor Test | 2.10 |

### What changed

**New**

- Device buttons: a button on an activity's page that hands the physical buttons to
  one device, and back
- Auto-active: one activity can start together with the remote
- An activity can run a macro when you leave it, and a button on the screen can leave it.
  Leaving no longer turns off devices by itself
- *Power On* and *Power Off* for each device, which send nothing if it is already on or off
- Home Assistant scripts, scenes and other entities can be the commands of one device.
  Before, each became a device of its own
- *Stay connected* in the remote's Wi-Fi settings keeps Wi-Fi on for up to four hours
  with the screen off, the same hold a connected TV gets, at the cost of battery life
- Minimum and maximum press times in WebConfig, for the screen and for the physical buttons,
  ignore presses that are too short, such as ghost touches, or too long
- Wi-Fi and Bluetooth symbols in the remote's status bar
- Studio can format the SD card inside the remote
- Studio can save a backup of the remote to your computer
- Backups include Bluetooth pairings and battery history, and a restore brings back
  the page layouts and button assignments too
- *Power memory* in WebConfig keeps its settings, and shows and corrects what the remote
  remembers as on. Before, its settings were lost when the page loaded
- Macros work on physical buttons. WebConfig already offered them, but the remote ignored
  them
- *Add command* keeps the device's other commands. Before, it made MQTT, Homebridge,
  Bluetooth and Home Assistant commands useless

**Different**

- An activity starts with a tap, no longer by sliding its icon
- An activity has no steps of its own; it chooses a macro for entering and one for leaving
- An activity's page can no longer link to another activity
- The Power button is assigned in WebConfig like the other buttons. Before, it always
  turned everything off and left the activity. The action *Leave activity* now leaves it
  and runs its leave sequence
- Firmware is one file, for new remotes and for updates
- Firmware is installed over USB with Studio only, no longer over Wi-Fi
- All settings are on the SD card, Bluetooth pairings and logins included. The card
  holds your passwords in readable form
- Studio shows a console window on Windows, and is a `.tar.gz` instead of an AppImage
  on Linux
- Sensor Test is a separate download, no longer included in Studio

**Removed**

- Studio for macOS
- *Format SD Card* in WebConfig, which only deleted folders; use Studio instead
- *Update Firmware* in Studio; *Setup Remote* now does both
- Everything about the dock, in the firmware and in WebConfig: pairing it, sending infrared
  or RF433 commands and smart home commands through it, and updating it
- Titles, progress and posters in the Media widget, which only the dock could supply. The
  widget is still there, but always shows *Nothing playing*; making it work with Chromecast
  is on the [to-do list](docs/TODO.md#make-the-media-widget-work-with-chromecast)

The project was also restructured for easier maintenance: one folder per component,
each with its own build scripts and version.

### Mixing files from both

Best use the firmware, Studio and WebConfig from the same project. If you mix them:

| | Original firmware | This firmware |
|---|---|---|
| **Original Studio** | Works | Only installs the firmware; refuses everything on the SD card, because it cannot read a version such as 7.0.0 |
| **This Studio** | Cannot install it, or format the SD card | Works |
| **Original WebConfig** | Works | Works, except *Install Firmware*, *Format SD Card* and everything about the dock; no device buttons, and the Power button cannot be assigned |
| **This WebConfig** | Works, except device buttons, *Auto-active*, leave sequences, *Leave activity*, *Power On* and *Power Off*, and assigning the Power button | Works |

This comes from comparing the source code with the versions above; not every
combination was tried on a remote. The infrared database is the same in both
projects.

### Backups

Both projects use the same kind of backup file, so you can take yours with you:

| Backup from | Restored on | Result |
|---|---|---|
| Original | This firmware | Works, page layouts included. Pair Bluetooth devices again if needed |
| This firmware | Original | Works, but page layouts and button assignments are lost |

A backup saved by an old WebConfig may not contain the page layouts. This too comes from
comparing the source code.

> **Coming from the original:** install this firmware over USB with Studio, never
> over Wi-Fi with the original WebConfig. The original firmware accepts the file but
> writes it to the wrong place.

## Development

    src/          the components; each README explains how to build it
    docs/         hardware notes, to-do list
    releases/     finished builds (not in Git)

The remote firmware, WebConfig and Studio have tests that run without a remote; see
"Testing" in each README.

Each component has its own version, following [semantic versioning](https://semver.org):
`major.minor.patch`, such as `7.0.0`. Raise

- **major** when it no longer works with an older version of another component, or
  with existing settings
- **minor** for new features
- **patch** for fixes

Versions before 7.0.0 (firmware), 3.0.0 (Studio and Sensor Test) and 4.0.0 (WebConfig)
had two numbers.

Open tasks are in the [to-do list](docs/TODO.md).

## Credits

Based on [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, which grew out of [OMOTE](https://github.com/OMOTE-Community), an open
universal remote. OMOTE's license is in [docs/OMOTE-LICENSE](docs/OMOTE-LICENSE).
