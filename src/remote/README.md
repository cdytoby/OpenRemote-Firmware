<p align="center">
  <img src="../../docs/images/openremote-ecosystem.jpg" alt="OpenRemote — The Complete Open-Source Remote Ecosystem" width="100%">
</p>

<h1 align="center">OpenRemote</h1>

<p align="center">
  <strong>The universal remote that belongs to you.</strong><br>
  One remote. Three powerful tools. Total local control.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Remote-v6.12-2f8cff?style=flat-square" alt="Remote firmware v6.12">
  <img src="https://img.shields.io/badge/Studio-v2.88-2f8cff?style=flat-square" alt="Studio v2.88">
  <img src="https://img.shields.io/badge/WebConfig-v3.50-2f8cff?style=flat-square" alt="WebConfig v3.50">
  <img src="https://img.shields.io/badge/100%25-Local-30d158?style=flat-square" alt="100% Local">
  <img src="https://img.shields.io/badge/Cloud-None-30d158?style=flat-square" alt="No Cloud">
</p>

---

## Everything the Harmony was. Nothing it took away.

If you owned a Logitech Harmony, you know how it ended. Logitech discontinued the
hardware, and the whole experience depended on their servers — the setup software,
the device database, the account you had to make just to program a remote sitting
on your own coffee table.

**OpenRemote is what comes next, and it improves on the Harmony in the ways that
actually matter:**

|  | Logitech Harmony | OpenRemote |
|---|---|---|
| **Cloud dependency** | Required for setup | **None — 100% local** |
| **Account required** | Yes | **No** |
| **If the company disappears** | Remote becomes a paperweight | **Nothing changes. It's yours.** |
| **Configuration** | Desktop app tied to their service | **Any browser, on the remote itself** |
| **Screen** | Small mono / basic colour | **240×320 colour LCD, custom themes** |
| **Voice search** | No | **Yes — built-in mic over Bluetooth** |
| **Smart home** | Cloud-linked hubs | **Homebridge, on your own network** |
| **Source code** | Closed | **Fully open — this repo** |
| **Cost to keep using it** | Subscription era pricing | **Free, forever** |

Your remote never phones home, because there's no home to phone. Everything —
your devices, your activities, your layouts — lives on the SD card in your hand.

<p align="center">
  <img src="../../docs/images/openremote-demo.gif" alt="OpenRemote in use — swiping between activities on the remote" width="270">
</p>

<p align="center">
  <sub><em>Slide to activate — activities on the real hardware.</em></sub>
</p>

---

## No programming required. Ever.

This is the part that matters most, and it's what makes OpenRemote different from
most open-source remote projects — **including the one it's built on.**

OpenRemote is a fork of the excellent [OMOTE](https://github.com/OMOTE-Community)
project, which provides the open hardware design this runs on. But stock OMOTE is
a *developer's* firmware: adding a device, changing a button, or tweaking a layout
means editing C++ source and reflashing the remote.

**OpenRemote replaces that entirely.** Every part of your remote is configured
visually — point, click, done:

- ✅ **Add a TV** — search a built-in database of thousands of devices
- ✅ **Design your screens** — drag buttons onto a live canvas and see it on the remote
- ✅ **Build activities** — "Watch TV" turns on three devices in the right order
- ✅ **Custom icons and themes** — upload your own artwork
- ✅ **Remap physical buttons** — per device, per activity
- ❌ **Write code** — never

No IDE. No compiler. No terminal. If you can use a web page, you can build your
own universal remote.

---

## Features

### 🎛️ Control anything
- **Infrared (IR)** — TVs, amplifiers, Blu-ray, projectors, anything with an IR receiver
- **Bluetooth LE** — control a Chromecast / Android TV as a native remote, no IR line-of-sight needed
- **Wi-Fi** — network control on your local network
- **Homebridge** — trigger lights, switches and scenes on your own smart home, locally

### 🎤 Voice search over Bluetooth
Hold the mic button and speak straight into your Chromecast or Android TV.
Audio streams over Bluetooth LE using the native Android TV Voice protocol — the
same way a genuine Google remote does it. No cloud, no third-party service.

### 🎨 A screen worth looking at
- **240×320 colour LCD** with custom wallpapers and themes
- **Activities** as full swipeable pages, not cramped button lists
- **Custom icons** — upload your own artwork per device or button
- **Adjustable gamma, saturation and brightness** to suit the panel

### 📚 Massive offline IR database
Build a searchable IR code database from four community sources — over 100,000
codes — and load it onto the remote's SD card. It works **completely offline**,
forever, with no lookup service to shut down.

### 🔄 Backup and restore, two ways
- **On the remote** — back up and restore straight from the LCD menu to the SD card
- **From WebConfig** — full backup/restore in the browser, including embedded icons and themes

Your entire configuration is a file you own. Copy it, archive it, move it to
another remote.

### 🕐 Set-and-forget conveniences
- **Network time sync (NTP)** — the clock is always right, syncing once a day
- **Motion wake** — lifts to life when you pick it up
- **Deep sleep power management** — tuned for real battery life
- **USB recovery** — a rescue path even if the remote's own web page is unreachable

---

## The three pieces

<table>
<tr>
<td width="33%" valign="top">

### 📟 Firmware
**On-device control**

Runs on the remote itself. IR, Bluetooth, Wi-Fi, the LCD interface, activities,
macros and sleep management.

*This folder.*

</td>
<td width="33%" valign="top">

### 🖥️ [Studio](../studio/)
**Desktop toolkit**

Windows and Linux app. Builds the IR database, flashes firmware, prepares a new SD
card, and recovers a remote over USB.

[→ Studio](../studio/)

</td>
<td width="33%" valign="top">

### 🌐 [WebConfig](../webconfig/)
**Design from any screen**

Served by the remote itself. Configure everything from a browser on your phone or
computer. No app to install.

[→ WebConfig](../webconfig/)

</td>
</tr>
</table>

---

<p align="center">
  <img src="../../docs/images/openremote-firmware.jpg" alt="OpenRemote Firmware — The Open-Source Universal Remote" width="100%">
</p>

## Firmware

The ESP32-S3 firmware — a PlatformIO / Arduino project. This is what runs on the
remote: the LCD interface, IR and Bluetooth transmission, activities and macros,
Wi-Fi, Homebridge, voice capture, sleep management and the SD-card configuration
system.

You do not have to build it: take a finished `.bin` from
[Releases](https://github.com/LORDSn1per/OpenRemote-Firmware/releases/latest) and
install it over USB with [OpenRemote Studio](../studio/README.md).

---

## Hardware

The remote is built on the open **OMOTE Rev 5** hardware platform:

- **ESP32-S3** — 16 MB flash, 8 MB PSRAM
- **240×320 colour LCD** with capacitive touch
- **IR transmitter and receiver**
- **I²S microphone** for voice search
- **Accelerometer** for motion wake
- **microSD** for configuration, themes, icons and the IR database
- **USB-C** charging with battery fuel gauge

Hardware files: [OpenRemote-Hardware](https://github.com/LORDSn1per/OpenRemote-Hardware)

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
| `OpenRemote_<version>.bin` | Updates a remote that already works |
| `OpenRemote_<version>_factory.bin` | Sets up a new remote |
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

Built on the open hardware platform created by the
[OMOTE Community](https://github.com/OMOTE-Community) — full credit to that
project for the design this runs on. OpenRemote is an independent fork with
substantial additions: the configuration system, Studio, WebConfig, Bluetooth
voice, Homebridge support, and the no-code workflow that ties it together.

---

<p align="center">
  <strong>Open. Powerful. Yours.</strong><br>
  <sub>No cloud · No accounts · No subscriptions · No compromises</sub>
</p>
