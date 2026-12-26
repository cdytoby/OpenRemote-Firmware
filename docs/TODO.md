# To do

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
- **Texts**: the note on Studio's *Set Up a New Dock* page, which says later dock updates go
  over the air: without this they need USB and Studio.

## Split the embedded images out of WebConfig.html

`src/webconfig/WebConfig.html` holds 11 images as base64 text, 0.9 of its 2 MB. That
makes the file hard to read, search and compare, and a careless search-and-replace
can damage an image.

- Move the images to files of their own, such as `src/webconfig/images/`.
- Studio, the remote and WebConfig's own update all install one `.html`. Simplest is
  to keep that: both release scripts put the images back in, so the released file
  stays the same. The source then no longer works on its own; check how to open it
  while developing.
- Check that the released file is identical to one made before the change.
- Texts: "For developers" in `src/webconfig/README.md`; its warning about editing with
  scripts can go.

## Remove Update Firmware from Studio

*Recovery → Update Firmware* writes only the firmware and keeps the remote's
internal flash. Without it, *Setup New Remote* would be the only way to install
firmware, which erases that flash with every update. So first finish
[Keep settings in one place, the SD card](#keep-settings-in-one-place-the-sd-card):
Bluetooth pairings are lost today, and a Wi-Fi network or login that was just saved
may not be on the card yet.

- Studio: remove the step in Recovery, `flashFirmwareOverUsb()`,
  `/usb/flash-firmware` and `flash_remote_application()`; say on *Setup New Remote*
  that it also updates.
- Texts: "Supported firmware" and "How to use" in `src/studio/README.md`,
  "Updating" and the compatibility table in the main `README.md`, and
  `require_complete_image()`.

## Next release: warn about installing over Wi-Fi

From 6.17 the remote's only file is the complete image. Firmware before 6.15 accepts
it from an older WebConfig over Wi-Fi and writes it to the wrong place. Say in the
release notes that it must be installed over USB with Studio, as the main
`README.md` does.

Also say that firmware 7.0.0 needs Studio 3.0.0. Older ones, the original's included,
install it but then refuse to set up or change the SD card.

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
- Offer a backup before *Setup New Remote* and *Restore Factory Settings*.
- Check that a file belongs to a remote, and to this partition layout, before
  writing it.
- The file holds passwords in readable form. Decided: show a warning when saving
  it, no encryption.
- **To decide**: restore on a different remote? Bluetooth pairings may not work
  there, and the radio calibration belongs to one board.

## Correct WebConfig's hints about backups

WebConfig says below the Home Assistant token and the MQTT password "Kept on the
remote itself, never written into a backup file" (`haTokenHint`,
`mqttPasswordHint`). That is wrong: the firmware writes both, the Wi-Fi passwords
and the Homebridge login into `runtime.json` and so into every backup.

- **WebConfig**: say so in both hints, and warn when a backup is saved to the
  computer. Raise its version.

## Correct the sensor test's monitor speed

`src/sensor-test/platformio.ini` sets `monitor_speed = 460800`, but the test prints at
115200, so PlatformIO's serial monitor shows unreadable text. Set it to 115200, and
remove the workaround under "Visual Studio Code and the command line" in
`src/sensor-test/README.md`.

## Keep settings in one place, the SD card

The firmware loads its settings from `/config/runtime.json` on the SD card at
every start. Studio relies on that: *Setup New Remote* and the sensor test write
the complete image, which erases the copy in internal flash.

- **Only in internal flash**, so lost then (compared in the source, 2026-12-26):
  Bluetooth pairings, battery history, and small things the remote finds out
  again. Also four switches, unless WebConfig has synced since they were set:
  Home Assistant and MQTT on or off, and *via dock* for each.
- Saving a Wi-Fi network or a Homebridge, MQTT or Home Assistant login writes
  internal flash at once, but the SD card only with the next change to another
  setting.
- **Wi-Fi networks can be on the card only**: seen on a remote on 2026-12-26.
  `applySettingsJson()` reads them from the card but does not call
  `saveWifiProfiles()`, so after a full flash the internal copy stays empty, and
  formatting the card then loses them.
- **Check** on a remote that everything works after erasing only the internal
  copy, and what happens without an SD card.
- **Make it obvious where settings are**: say in Studio, WebConfig and on the
  remote that they are on the SD card and move with it, and that the card holds
  passwords in readable form. Perhaps give them their own file, such as
  `/config/settings.json`, instead of a part of `runtime.json`.
- This also simplifies the backup item above: a copy of the card would be enough.
- Afterwards, *Update Firmware* can go; see "Remove Update Firmware from Studio".

## Formatting the SD card: what is not tested on a remote

Tested on a remote with an 8 GB FAT32 card (2026-12-26, firmware 6.16, Studio
2.91): *Setup New Remote* with **Format SD card** on. Formatting took 2 seconds,
the remote restarted, Studio reconnected and installed everything. `ORUSB FORMATSD
UNREADABLE` left the readable card alone.

Only simulated: a card the remote cannot read (exFAT, or none), and the question
Studio then asks. Not tried: a large card, where formatting takes longer, and
whether a computer reads the formatted card.

## OMOTE Rev 5 and Rev 4

What is known about both boards is in [HARDWARE.md](HARDWARE.md).

- [ ] **Rev 5** should work without voice search. Run the sensor test and the
      remote firmware on one, then update `HARDWARE.md` and the main `README.md`.
- [ ] **Rev 4** does not work. Decide whether a port is worth it; it would be close
      to a rewrite.
