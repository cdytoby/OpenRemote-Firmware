# To do

## Remove the firmware update from WebConfig

The remote's firmware should only be updated over USB, with Studio's
*Recovery > Update Firmware*. Updating WebConfig's own `.html` from WebConfig
stays.

- **WebConfig**: remove the firmware card (`firmwareUpdateFile`,
  `firmwareUpdateBtn`, `firmwareInstallBtn`) and its code. Raise its version.
- **Remote**: remove `/api/firmware`, `/api/firmware/stage` and
  `/api/firmware/install` with their handlers, and the `firmware` target of
  `/api/upload/*`. Without this, an older WebConfig can still update the remote.
  Also check the USB upload path that accepts `/firmware/*.bin`. Raise the
  version.
- **Texts**: "Updating" in `src/webconfig/README.md`, "Which firmware file" in
  `src/studio/README.md`, the main `README.md`, and the release notes in
  `tools/publish-release.sh`.
- The dock's firmware update goes as well, with everything else about the dock:
  see the next item.

## Remove the dock from WebConfig

Decided: WebConfig contains nothing about the dock. Studio keeps its ability to
flash the dock's firmware (*Set Up a New Dock*) exactly as it is.

- **WebConfig**: remove the dock update (`dockUpdateFile`), status, infrared
  route, RF433, LED and radio power controls, dock pairing (`espNow...`), and
  *via dock* for Homebridge, Home Assistant and MQTT. Raise its version.
- WebConfig sends the whole configuration back when it syncs. The dock settings
  in it must pass through unchanged, or a sync breaks a paired dock.
- **Remote**: remove `/api/dock/*`, which only WebConfig uses; check that first.
  Pairing and using a dock from the remote itself stay. Check that every dock
  setting that is still needed can be reached on the remote's own screen, since
  WebConfig no longer offers it. Raise the version.
- **Texts**: "The dock" and other mentions in `src/webconfig/README.md`, and
  "Set Up a New Dock" in `src/studio/README.md`, which says later dock updates go
  over the air: without this they need USB and Studio.

## Release only the factory file for the remote

The remote's build scripts release a plain `.bin` and a `_factory.bin`. Only the
factory one is needed once WebConfig no longer updates the firmware, which is the
only thing that needs the plain one; do that first.

Studio's *Update Firmware* already accepts the factory file: it takes out the
application and writes only that, so settings are kept. Test this on a real
remote before dropping the plain file.

- `build-windows.ps1` and `build-linux.sh` in `src/remote`: release only the
  factory file, and decide whether it keeps `_factory` in its name.
- `tools/publish-bins.sh` and `tools/publish-release.sh`: publish only that file.
  The download link in the main `README.md` points to the plain one.
- Studio: *Update Firmware* and the messages in `require_complete_image()` tell
  the two files apart; simplify them. Keep refusing application-only files in
  *Setup New Remote*, because older releases have them.
- `src/studio/README.md`: the section "Which firmware file".

## Back up and restore the remote's settings

Settings are in two places: the flash partition `nvs` (0x9000, 20 KB) and a copy
in `/config/runtime.json` on the SD card, which the firmware loads at every
start. A backup made on the remote contains the copy, with Wi-Fi passwords and
logins but without Bluetooth pairings, and stays on that card. There is no way to
save everything to the computer and put it back.

- **Studio**: *Back Up Settings* reads the partition and `runtime.json` over USB
  into one file, *Restore Settings* writes both back. Neither needs a firmware
  change; both were done by hand on 2026-12-26 with esptool and Studio's USB
  functions.
- Offer a backup before *Clear settings* and *Restore Factory Settings*.
- Check that a file belongs to a remote, and to this partition layout, before
  writing it.
- Let *Clear settings* also delete `/config/runtime.previous.json`. The firmware
  does not allow that over USB yet.
- The file holds passwords in readable form. Decided: show a warning when saving
  it, no encryption.
- **To decide**: restore on a different remote? Bluetooth pairings may not work
  there, and the radio calibration belongs to one board.

## Keep settings in one place, the SD card

The firmware loads its settings from `/config/runtime.json` on the SD card at
every start, so erasing the copy in internal flash should lose nothing important.
Then Studio can always write the complete image, and does not need to care about
settings.

- **Check first** what exists only in internal flash and would be lost. Known:
  Bluetooth pairings and battery history. Compare the names in `loadSettings()`
  with those in `persistSettingsToRuntimeConfig()`. Move what matters to the SD
  card, or accept losing it.
- **Check** on a remote that everything works after erasing only the internal
  copy, and what happens without an SD card.
- **Studio**: remove the *Clear settings* option and `clear_sd_settings()`, and
  write the image in one piece, for the sensor test too. *Recovery → Restore
  Factory Settings* remains for starting over; it also erases devices and
  activities.
- **Make it obvious where settings are**: say in Studio, WebConfig and on the
  remote that they are on the SD card and move with it, and that the card holds
  passwords in readable form. Perhaps give them their own file, such as
  `/config/settings.json`, instead of a part of `runtime.json`.
- This also simplifies the backup item above: a copy of the card would be enough.

## OMOTE Rev 4 support

**Finding (2026-12-26): the firmware in this repository does not run on an OMOTE
Rev 4.** Neither the remote firmware nor the sensor test does. They are built for
the ESP32-S3; Rev 4 has an original ESP32, a different processor. Studio also
refuses that chip. Compared from the KiCad board files and parts lists of
[OMOTE Rev 4](https://github.com/OMOTE-Community/OMOTE-Hardware) and
[OpenRemote Rev 6](https://github.com/LORDSn1per/OpenRemote-Hardware), not on
real boards:

| | OMOTE Rev 4 | OpenRemote Rev 6 |
|---|---|---|
| Processor | ESP32-PICO-D4 | ESP32-S3-WROOM-1-N16R8 |
| Flash | 4 MB | 16 MB |
| Extra memory (PSRAM) | none | 8 MB |
| Display connection | SPI: SCK 18, MOSI 23, CS 5, DC 9 | 8-bit parallel: data 48, 47, 21, 14, 13, 12, 11, 10; WR 41, RD 42, CS 39, DC 40 |
| Display power, backlight | GPIO 10, 4 | GPIO 38, 9 |
| Buttons | matrix wired directly to 10 GPIOs | TCA8418 keypad chip on I2C, interrupt on GPIO 8 |
| Button backlight | none | GPIO 46 |
| microSD card | none | yes |
| Microphone | none | yes, shares the SD card's pins |
| I2C (SDA, SCL) | GPIO 19, 22 | GPIO 20, 19 |
| Infrared: LED, receiver, receiver power | GPIO 33, 15, 25 | GPIO 5, 4, 6 |
| Motion interrupt, charge status | GPIO 13, 21 | GPIO 2, 1 |
| Same on both | 2.8" 240x320 touchscreen, LIS3DH motion sensor, MAX17048 battery gauge, TP4056 charger, CH340C USB | |

What stands in the way of a port:

- **Flash**: the firmware is 2.8 MB, with two 3.2 MB slots for updates. In 4 MB
  only one fits, so no updates over Wi-Fi.
- **Memory**: the firmware counts on PSRAM for the screen, web server and
  backups.
- **No SD card**: configuration, WebConfig, icons, themes and the infrared
  database all live on it. This alone would mean a different design.

To do, only if Rev 4 is ever to be supported:

- [ ] Decide whether it is worth it. The
      [OMOTE firmware](https://github.com/OMOTE-Community/OMOTE-Firmware) already
      supports Rev 1 to 4 and is the sensible choice for that board.
- [ ] Find out how much works without an SD card and PSRAM.
- [ ] Move the pins, display and keypad code behind a board selection, and add a
      PlatformIO environment for the ESP32.
- [ ] Teach Studio about the chip and a 4 MB flash layout.

**OMOTE Rev 5** is a different matter: same ESP32-S3 module, and every GPIO the
firmware uses is wired the same, except that Rev 5 has no microphone (GPIO 45
only drives an LED). The firmware should run there without voice search.

- [ ] Test the sensor test and the remote firmware on an OMOTE Rev 5.
