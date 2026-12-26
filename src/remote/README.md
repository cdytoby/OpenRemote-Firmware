# Remote firmware

The firmware that runs on the remote: the touchscreen, the buttons, infrared,
Bluetooth, Wi-Fi and power management. It also serves
[WebConfig](../webconfig/README.md), where the remote is set up.

[Install](#install) · [Hardware](#hardware) · [Features](#features) ·
[Smart home](#smart-home) · [The dock](#the-dock) · [Building](#building)

---

## Install

You do not have to build it. Take `OpenRemote_<version>.bin` from the
[releases page](../../../../releases) and install it over USB with
[Studio](../studio/README.md).

---

## Hardware

It runs on **OpenRemote Rev 6**, and should run on **OMOTE Rev 5** without voice
search. It does not run on OMOTE Rev 4 or older. See
[Hardware compatibility](../../docs/HARDWARE.md).

It uses:

- ESP32-S3 with 16 MB flash and 8 MB PSRAM
- 240×320 colour LCD with capacitive touch
- Infrared transmitter and receiver
- microSD card for settings, WebConfig, themes, icons and the infrared database
- Motion sensor to wake up when lifted, and battery gauge
- I2S microphone for voice search (Rev 6)

---

## Features

- **Infrared**: send commands, and learn them from an existing remote
- **Bluetooth**: control Android TV and Chromecast like their own remote
- **Voice search**: hold the microphone button and speak; the audio goes to the TV
  over Bluetooth
- **Smart home**: Home Assistant, MQTT and Homebridge
- **Activities, devices and macros** as pages to swipe through
- **Infrared database** on the SD card, searched by the remote itself, offline
- **Backup and restore** on the SD card, from the remote or WebConfig. A backup
  contains Wi-Fi passwords and logins in readable form
- **Clock** set over the network once a day
- **Power saving**: sleeps when idle, wakes when lifted

<p align="center">
  <img src="../../docs/images/openremote-demo.gif" alt="Swiping between activities on the remote" width="270">
</p>

### On the screen

<table>
  <tr>
    <td align="center" width="33%"><img src="../../docs/images/screen-settings-home.png" alt="Settings home with the battery card and connection switches" width="100%"><br><sub><b>Settings</b> — battery at a glance, then every connection one tap away</sub></td>
    <td align="center" width="33%"><img src="../../docs/images/screen-display-settings.png" alt="Display settings with sliders, switches and dropdowns" width="100%"><br><sub><b>Display</b> — large slider knobs that are easy to grab</sub></td>
    <td align="center" width="33%"><img src="../../docs/images/screen-brightness-panel.png" alt="Brightness panel over the Activities page" width="100%"><br><sub><b>Brightness panel</b> — tap the status pill from any page</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="../../docs/images/screen-charging.png" alt="Charging animation showing 100 percent" width="100%"><br><sub><b>Charging</b> — shown for a few seconds when you plug in</sub></td>
    <td align="center"><img src="../../docs/images/screen-backup-restore.png" alt="Backup and Restore page listing saved backups" width="100%"><br><sub><b>Backup / Restore</b> — full backups saved to the SD card, restored with one tap</sub></td>
    <td align="center"><img src="../../docs/images/screen-backup-progress.png" alt="Backup progress started from Studio" width="100%"><br><sub><b>Progress</b> — shown on the remote, whether started from Studio, WebConfig or the remote itself</sub></td>
  </tr>
</table>

### Widgets

Live tiles that redraw themselves from real data: **Weather**, **Battery**,
**Power** and **Media** from the library, or widgets you build yourself. Every widget comes in
two sizes — **large**, three columns and two rows, or **slim**, a single row the
height of a button. A slim widget keeps each element's headline value and leaves
out media artwork. Tap any widget to open it full screen.

**Custom widgets.** Combine up to three elements — **time and date**,
**weather**, **battery** and **media** — into one widget, give it a name and a
Widget Wallpaper, and place it large or slim. The time element can put the date
before or after the time. A media element that shares a widget can:

- **show only while something is playing** — the other elements fill the widget
  until playback starts, then the media slides in beside them;
- **take over the whole widget while playing** — the media slides across to show
  the title, progress and artwork, and hands back when playback stops.

**Auto hiding.** A media-only widget can take up no rows at all while nothing is
playing. When playback starts it grows into place from its top edge and smoothly
pushes everything below it down by its one or two rows; when playback stops the
page closes up again. The screen designer always shows it at full size.

With a dock paired, the weather is fetched and kept by the dock, and the remote
only asks for it while a weather widget is on screen — so the remote's own Wi-Fi
stays off.

<table>
  <tr>
    <td align="center" width="33%"><img src="../../docs/images/screen-custom-widgets.png" alt="Custom widgets for time, weather and battery, large and slim" width="100%"><br><sub><b>Custom widgets</b> — time, weather and battery, large and slim</sub></td>
    <td align="center" width="33%"><img src="../../docs/images/screen-widget-media-idle.png" alt="A widget with media hidden while nothing plays" width="100%"><br><sub><b>Nothing playing</b> — weather and battery fill the widget</sub></td>
    <td align="center" width="33%"><img src="../../docs/images/screen-widget-media-playing.png" alt="Media taking over the widget while playing" width="100%"><br><sub><b>Playing</b> — media slides in and takes the widget over</sub></td>
  </tr>
</table>

<img src="../../docs/images/webconfig-custom-widget-editor.png" alt="The custom widget editor in WebConfig" width="100%">

<sub><b>Built in WebConfig</b> — pick the elements, name and wallpaper, and preview <i>Nothing playing</i> and <i>Playing</i> before you save.</sub>

### Button shortcuts

Two button combinations work from anywhere, whatever page the remote is showing
and whatever the buttons are bound to. Both also fire the buttons' own normal
commands, so use keys whose commands are harmless to send.

| Hold | Does |
|---|---|
| **Stop + Forward** together | Jumps straight into Settings and takes touch out of the way, so the D-pad and OK navigate the menus. Press Back from the Settings home to leave again. |
| **Red + Blue** for 7 seconds | Restores the safe Adafruit display settings and reboots immediately, with no confirmation. |

The Red + Blue reset exists for a screen you cannot read — the wrong panel
driver, inverted colours, a bus clock the fitted panel will not take. A
confirmation dialog on an unreadable screen would be no help, so there isn't
one; holding two specific keys for seven seconds is the confirmation. It restores
the Adafruit module, colour inversion off, the Arduino_GFX driver, a 20 MHz LCD
clock, double buffering and default pressure — the combination that works on
every supported panel. Nothing else is touched: your activities, devices, Wi-Fi
and pairings are all left alone.

If the screen is readable, **Settings > Display > LCD** is the better route. It
sets a whole matched configuration for Adafruit, BuyDisplay-ILI9341 or
BuyDisplay-ST7789V and asks before restarting, and cancelling changes nothing.

---

## Smart home

Three integrations. They are independent, and none requires the others.

### Home Assistant

OpenRemote reads your entity list straight from the server, so you tick the
lights, switches and scenes you want rather than typing anything. A light
arrives already knowing what it is and how to turn it on.

Tiles show **live state** — a light tile reads *on* or *off* from the server
rather than assuming your last press worked, and a cover reads *open*, because
Home Assistant does not use the same word for every kind of thing.

You need a **long-lived access token**, created at the bottom of your Home
Assistant profile page. The remote stores it in readable form, on its SD card too,
and it is part of every backup.

### MQTT

A broker is a message noticeboard on your network. OpenRemote publishes a topic
and a payload, and anything listening reacts. It reaches hardware no hub knows
about — a bare ESP32 in the shed, a Tasmota plug, an MQTT-native doorbell — and
needs no hub at all.

Give a button a **state topic** as well and its tile shows the last value the
broker reported, so a garage button can read *OPEN*.

### Homebridge

Import accessories from a Homebridge server on your network, the same way as
Home Assistant entities. Useful if Homebridge is already your hub.

### With or without the dock

Every one of these works without a dock. Each has a switch deciding whether the
**dock** or the **remote** does the talking, and the settings page tells you
what the choice costs in your particular setup:

| | Through the dock | From the remote |
|---|---|---|
| Sending a command | Immediate | A few seconds to wake Wi-Fi |
| Live tile state | Arrives the moment it changes, even while the remote sleeps | Polled every few seconds, only while the screen is awake |
| Battery | Costs nothing | Costs Wi-Fi time |

---

## The dock

The remote works with the OpenRemote dock, a mains-powered companion that sends
infrared and RF433 from another room and relays smart home commands over its own
Wi-Fi connection. Its firmware is not part of this repository; it comes from the
[original project](https://github.com/LORDSn1per/OpenRemote-Firmware/releases).

They talk over ESP-NOW in a format that both must match exactly. `static_assert`
pins the size of the structs; do not change them, or paired docks will misread the
remote.

---

## Building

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

---

## Credits

The hardware comes from the [OMOTE community](https://github.com/OMOTE-Community)
and [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Hardware).
