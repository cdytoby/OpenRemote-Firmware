# OpenRemote WebConfig

The web page where you set up the remote: devices, activities, screens and settings.
It is a single HTML file on the remote's SD card, served by the remote over your
Wi-Fi. It works in any browser, on a computer or phone, without an app or account.

[Install](#install) · [Features](#features) ·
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

- **Device buttons:** place a button on an activity's page that hands all physical
  buttons to one device

Updating the firmware and *Format SD Card* were removed; both are now in
[Studio](../studio/README.md#how-to-use).
Everything about the dock was removed too.

**All features**

- Screen designer, with changes shown live on the remote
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

## Supported firmware

| Firmware | Works? |
|---|---|
| This fork's | Yes |
| The original's 6.12 | Yes, except device buttons, which need 6.14 |

The infrared database needs firmware 5.86 or newer. More in
[Compare to the original](../../README.md#compare-to-the-original).

## For developers

WebConfig is one HTML file with no external libraries. Markup, styles, scripts and
images are together because the remote serves it from an SD card over a small web
server, where every extra request is slow.

    WebConfig.html               the source, always the newest
    version.txt                  the version it is released as
    release-webconfig.ps1        makes a release on Windows
    release-webconfig.sh         makes a release on Linux
    test-webconfig-upload.cjs    tests the upload code, with Node.js
    test-webconfig-sync.cjs      tests which settings a sync sends, with Node.js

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

With [Node.js](https://nodejs.org) installed, run from the repository root:

```sh
node src/webconfig/test-webconfig-upload.cjs src/webconfig/WebConfig.html
node src/webconfig/test-webconfig-sync.cjs src/webconfig/WebConfig.html
```

### Editing with scripts

About half of the file is embedded images. When a script edits it, replace exact text
only, not patterns: a pattern can match inside an image and damage it.

## Credits

This is a fork of [OpenRemote](https://github.com/LORDSn1per/OpenRemote-Firmware) by
LORDSn1per, based on its WebConfig 3.50.
