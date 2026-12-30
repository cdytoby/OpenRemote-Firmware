# OpenRemote WebConfig

The web page where you set up the remote: devices, activities, screens and settings.
It is a single HTML file on the remote's SD card, served by the remote over your
Wi-Fi. It works in any browser, on a computer or phone, without an app or account.

[Install](#install) · [Features](#features) ·
[Home Assistant](#home-assistant) ·
[Automatic button assignment](#automatic-button-assignment) ·
[Supported firmware](#supported-firmware) · [For developers](#for-developers) ·
[Credits](#credits)

## Install

WebConfig is installed together with the firmware, when you
[set up the remote in Studio](../studio/README.md#setting-up-a-brand-new-remote).

**To open it**, scan the QR code in *Settings → Wi-Fi Config* on the remote, or type
the address shown there into a browser on the same network.

**To update it**, download `OpenRemote_WebConfig_<version>.html` from the
[releases page](../../../../releases) and choose it in WebConfig under *Settings →
WebConfig*. If the page no longer opens, use *Recovery → Install WebConfig* in
[Studio](../studio/README.md#recovery).

## Features

**New in this fork**

- **Device buttons:** place a button on an activity's page that hands the physical
  buttons to one device
- **Auto-active:** the button beside an activity makes it start when the remote starts.
  Only one can; click it again to turn that off. Needs remote firmware 7.3.0. It does not
  apply to waking up, which continues where the remote was
- **Activate a device:** the button in the device list opens the device in the Screen
  Designer, to edit its page and physical buttons without an activity
- **Power button:** assign it like the other physical buttons
- **Home Assistant commands:** put scripts, scenes and other entities on one device, as
  [its commands](#home-assistant)
- **Add command** keeps the device's other commands, and can add learned infrared commands
  to a Bluetooth, MQTT or Homebridge device
- **Enter and leave sequence:** an activity chooses one macro for each, instead of having
  its own steps. Without one, nothing is sent; leaving no longer turns off devices by
  itself. Entering another activity runs the leave sequence of the old one, then the enter
  sequence of the new one. A *Power Off* is left out if the new activity has *Power On* for
  the same device, so shared devices stay on
- **Older configurations:** when you first open one, the steps of its activities become
  macros, with *Power On* and *Power Off* in place of the power commands chosen under *Power
  memory*. Links to other activities are removed. Update the remote to 7.3.0 before you
  sync, because older firmware ignores *Power On* and *Power Off*
- **Activities page:** in the Screen Designer it always matches the list of activities, as on
  the remote. Moving, renaming or deleting a tile there does the same to the activity
- **Leave activity:** an action for physical buttons and buttons on the screen, under
  *Remote*. It replaces *All Off*
- **Wi-Fi Commands:** under *Settings*, how long the remote tries to send a command to Home
  Assistant, Homebridge or MQTT; 10 seconds by default. Needs remote firmware 7.3.0
- **Touchscreen and Buttons:** under *Settings*, which presses the remote ignores. Needs
  remote firmware 7.4.0
  - **Minimum touch time:** ignores shorter presses on the screen. Off by default. If buttons
    are pressed by themselves (ghost touches), start with about 50 ms and raise it if needed;
    quick taps are often only 50 to 100 ms long. Swipes and sliders are not affected
  - **Maximum touch time:** buttons and activities on the screen ignore longer presses;
    420 ms by default
  - **Minimum press time** and **Maximum press time:** the same for the physical buttons, both
    off by default. With a maximum, a button acts when you let go and does not repeat while
    held. Voice search has no maximum
- **Power On and Power Off:** two extra commands for each device with *Power memory*. They
  send the command chosen there, but only if the device is not already on or off

Updating the firmware and *Format SD Card* were removed; both are now in
[Studio](../studio/README.md#how-to-use).
Everything about the dock was removed too.

**All features**

- Screen Designer, with changes shown live on the remote
- Activities, macros, and assignment of the physical buttons
- Devices: learn commands from an existing remote, or find them in the infrared
  database and test them first
- Home Assistant, MQTT and Homebridge
- Own icons, themes and widgets. The Media widget
  [does not work at the moment](../remote/README.md#media-widget)
- Export and import of single devices
- Backup and restore of everything, settings included. A backup contains your Wi-Fi
  passwords and logins in readable form, so keep it private. Use remote firmware 7.1.0
  or newer to restore: older firmware loses the layout of device pages
- SD card file manager, and update of the infrared database
- Wi-Fi, Bluetooth, display, sleep and clock settings

WebConfig needs only your own network, with one exception: searching for a city, for the
clock or the weather, asks OpenStreetMap and timeapi.io on the internet.

## Home Assistant

*Add device → Home Assistant → Connect & discover* lists the entities of your server.
Filter the list by name or type, such as `script kitchen`, tick what you want, and choose
what it becomes:

- **Commands of one new device**, best for scripts and scenes
- **Commands of** a Home Assistant device you already have. *Add command* on that device
  opens the same list
- **A separate device for each**

The remote loads 24 devices, with up to 200 commands each. It shows the first 27
characters of a name; rename commands with *Edit commands*.

| Entity | Commands |
|---|---|
| Script, scene, button | One, which runs it |
| Cover | On opens, Off closes |
| Lock | On unlocks, Off locks |
| Automation | On enables it, Off disables it. Neither runs it |
| Everything else, such as lights, switches, fans, media players and climate | On and Off, if Home Assistant can turn it on and off |

Sensors and other entities that cannot be controlled are not listed. For anything beyond
on and off, such as brightness, temperature, volume or running an automation, make a script
in Home Assistant and add that.

## Automatic button assignment

When you add a device, its commands are put on the physical buttons by name. For each
button, the first name in its row that the device has is used:

| Button | Command names, best match first |
|---|---|
| Stop | stop, mediastop |
| Rewind | rewind, fastback, fastbackward, fastreverse, reverse, skipback, skipprevious, previous, prevtrack |
| Play | playpause, mediaplaypause, play, pause |
| Forward | fastforward, fastfo, forward, skipforward, skipnext, next, nexttrack |
| Menu | menu, home, homemenu, options, option, settings |
| Info | info, display, details |
| D-pad Up | up, dpadup, arrowup, cursorup, navigationup, navup |
| D-pad Down | down, dpaddown, arrowdown, cursordown, navigationdown, navdown |
| D-pad Left | left, dpadleft, arrowleft, cursorleft, navigationleft, navleft |
| D-pad Right | right, dpadright, arrowright, cursorright, navigationright, navright |
| OK | ok, okay, select, enter, confirm |
| Back | back, menuback, goback |
| Return | return, exit |
| Volume Up | volumeup, volup, volumeplus, volplus, audioup |
| Volume Down | volumedown, voldown, volumedn, voldn, volumeminus, volminus, audiodown |
| Mute | mute, audiomute, volumemute |
| Channel Up | channelup, chup, channelnext, chnext, channelplus, chanup |
| Channel Down | channeldown, chdown, channelprev, chprev, channelminus, chandown |
| Record | record, rec |
| Red | red, redbutton |
| Green | green, greenbutton |
| Yellow | yellow, yellowbutton |
| Blue | blue, bluebutton |
| Power | power, powertoggle, poweronoff, onoff |

- Upper and lower case, spaces and most symbols are ignored, `+` is read as "plus" and
  `-` as "minus": "Vol +" is `volplus`, "On/Off" is `onoff`.
- The whole name must match. "TV Volume Up" and "Play-Pause" (`playminuspause`) match
  nothing.
- "Power On" and "Power Off" are not put on the Power button, as each does only half of
  what it is for.

This happens once per device and never replaces a button you assigned yourself. Change
the buttons on the device's page. The buttons of an activity are never assigned
automatically.

## Supported firmware

| Firmware | Works? |
|---|---|
| This fork's | Yes. Leave sequences, *Leave activity* on the screen, *Power On* and *Power Off* need 7.3.0, *Touchscreen and Buttons* 7.4.0. Assigning the Power button, *Leave activity* on physical buttons, and the ON/OFF state under *Power memory* need 7.1.0 |
| The original's 6.12 | Yes, except device buttons, which need 6.14, and everything listed above |

The infrared database needs firmware 5.86 or newer. More in
[Compare to the original](../../README.md#compare-to-the-original).

## For developers

The table under [Automatic button assignment](#automatic-button-assignment) is in the
code twice: `smartPhysicalBindingRules` in `WebConfig.html` and `SMART_BINDING_ALIASES`
in the firmware. Change both, and the table.

WebConfig is one HTML file with no external libraries. Markup, styles, scripts and
images are together because the remote serves it from an SD card over a small web
server, where every extra request is slow.

    WebConfig.html               the source, always the newest
    version.txt                  the version it is released as
    release-webconfig.ps1        makes a release on Windows
    release-webconfig.sh         makes a release on Linux
    test-webconfig-upload.cjs    tests the upload code, with Node.js
    test-webconfig-sync.cjs      tests which settings a sync sends, with Node.js
    test-webconfig-browser.cjs   clicks through WebConfig in a hidden browser

### Making a release

Set the version in `version.txt`, then run from the repository root:

| Windows | Linux |
|---|---|
| `.\src\webconfig\release-webconfig.ps1` | `./src/webconfig/release-webconfig.sh` |

Both put the same `OpenRemote_WebConfig_<version>.html` in
`releases/webconfig/<version>/`, with the version written into it. Install that file,
not the source, which calls itself version "dev". Leave that "dev" alone: the scripts
look for it.

### Testing

| You need | Windows | Linux |
|---|---|---|
| Node.js 22 or newer, no extra packages | [nodejs.org](https://nodejs.org) | [nodejs.org](https://nodejs.org); the version in `apt` can be too old |
| A browser, only for the last test | Edge, which Windows has, or Chrome | Chrome, Chromium or Edge |

Then run from the repository root, with the same commands on both:

```sh
node src/webconfig/test-webconfig-upload.cjs src/webconfig/WebConfig.html
node src/webconfig/test-webconfig-sync.cjs src/webconfig/WebConfig.html
node src/webconfig/test-webconfig-browser.cjs src/webconfig/WebConfig.html
```

The last one opens WebConfig in a hidden browser against a pretend remote, and never
contacts a real one. It tests opening an activity, assigning buttons, the device list and
*Power memory*, and that the table for automatic button assignment is the same in the
firmware. A new test is an entry in `tests` in that file.

If it finds no browser, put the path of one in the environment variable `BROWSER`. It has
not been run on Linux yet. There, Chrome does not start as root, and a Chromium installed
as a snap may not be able to use the test's temporary folder.

### Editing with scripts

About half of the file is embedded images. When a script edits it, replace exact text
only, not patterns: a pattern can match inside an image and damage it.

## Credits

This is a fork of [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, based on its WebConfig 3.50.
