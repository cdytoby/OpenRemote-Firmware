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
firmware, which erases that flash with every update. Since firmware 7.1.0 the settings,
Bluetooth pairings included, are on the SD card, with a copy of the battery history.
First finish [the tests](#settings-on-the-sd-card-what-is-not-tested-on-a-remote).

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

Settings are in `/config` on the SD card. A backup made on the remote contains them,
with Wi-Fi passwords and logins but without Bluetooth pairings, and stays on that card.
There is no way to save everything to the computer and put it back.

- **Studio**: *Back Up Settings* reads `runtime.json`, `settings.json`,
  `credentials.json` and `bluetooth.json` over USB into one file; firmware 7.1.0 allows
  that. *Restore Settings* writes them back, which needs a firmware change: USB may
  write only `runtime.json`, and pairings are read only at a start.
- Offer a backup before *Setup New Remote* and *Restore Factory Settings*.
- Check that a file belongs to a remote before writing it.
- The file holds passwords in readable form. Decided: show a warning when saving
  it, no encryption.
- Restoring on a different remote is fine: the pairings are stored per remote, and the
  other one ignores them.

## Warn when a backup is saved to the computer

Backups made by the remote contain the Wi-Fi passwords and logins in readable form.
WebConfig's hints say so since 4.0.1.

- **WebConfig**: also warn when a backup is saved to the computer. Raise its version.

## Correct the sensor test's monitor speed

`src/sensor-test/platformio.ini` sets `monitor_speed = 460800`, but the test prints at
115200, so PlatformIO's serial monitor shows unreadable text. Set it to 115200, and
remove the workaround under "Visual Studio Code and the command line" in
`src/sensor-test/README.md`.

## Settings on the SD card: what is not tested on a remote

Since firmware 7.1.0 all settings are in `/config` on the SD card; see "Settings on the
SD card" in `src/remote/README.md`. It builds and its tests pass on the computer, but it
has not run on a remote. To check:

- **Update from 7.0.0**: the first start creates `settings.json`, `credentials.json` and
  `bluetooth.json`, removes `settings` from `runtime.json`, and changes nothing else.
- ***Setup New Remote*** on a remote in use: Wi-Fi, logins, docks and display settings
  come back, the remote restarts once by itself if needed, and **a paired TV connects
  without pairing again**.
- A new Wi-Fi network, a forgotten one, a changed login and a new pairing survive
  switching off a few seconds later.
- A WebConfig sync, over Wi-Fi and through Studio, and restoring an old and a new backup.
- LCD driver, clock and buffering under Debug survive two restarts.
- The battery history on the Battery page is still there after *Setup New Remote*.
- **Studio 3.0.1**: after *Detect*, the remote restarts and its screen comes back. A
  remote that Studio 3.0.0 left dark comes back when Studio connects to it.
- Start without a card: the remote uses its internal copy. Without a card there are no
  devices, activities or WebConfig; paired docks and icon sizes are not in the copy.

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
