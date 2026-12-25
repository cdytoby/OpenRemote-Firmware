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
- **To decide**: WebConfig also updates the dock (`dockUpdateFile`,
  `/api/dock/firmware`). Is that removed too, or only the remote's own update?

## Release only the factory file for the remote

`build-remote.ps1` releases a plain `.bin` and a `_factory.bin`. Only the factory
one is needed once WebConfig no longer updates the firmware, which is the only
thing that needs the plain one; do that first.

Studio's *Update Firmware* already accepts the factory file: it takes out the
application and writes only that, so settings are kept. Test this on a real
remote before dropping the plain file.

- `src/remote/build-remote.ps1`: release only the factory file, and decide
  whether it keeps `_factory` in its name.
- `tools/publish-bins.sh` and `tools/publish-release.sh`: publish only that file.
  The download link in the main `README.md` points to the plain one.
- Studio: *Update Firmware* and the messages in `require_complete_image()` tell
  the two files apart; simplify them. Keep refusing application-only files in
  *Setup New Remote*, because older releases have them.
- `src/studio/README.md`: the section "Which firmware file".

## Build scripts for the remote on Windows and Linux

Windows has `src/remote/build-remote.ps1`. Linux has none.

- Add `src/remote/build-remote.sh` with the same behaviour: its own PlatformIO
  tools folder, the same checks on the result, and the same files in
  `releases/remote/<version>/`.
- Consider moving the version from `OPENREMOTE_VERSION_STRING` in
  `OpenRemote_1.0.ino` to `src/remote/version.txt`, as in Studio and WebConfig,
  so both scripts read it the same way.
- Describe both in `src/remote/BUILDING.md`.
- Build once on Linux; WSL works, in a clone of its own.

## The sensor test should have its own ESP32 tools folder

`src/remote` and `src/sensor-test` use the same ESP32 platform version, and
PlatformIO keeps one copy of its framework libraries per tools folder. The
remote rebuilds those libraries with its own settings (`custom_sdkconfig` in
`src/remote/platformio.ini`); the sensor test uses the stock ones. In a shared
folder each build replaces the other's libraries, which works but is slow. This
is about the build environment only: the two share no source code.

`build-remote.ps1` already uses its own folder,
`%USERPROFILE%\.platformio\openremote`. The sensor test has no build script, so
it uses whatever folder PlatformIO is started with.

- Add a build script for the sensor test that sets `PLATFORMIO_CORE_DIR` to a
  different folder, for example `%USERPROFILE%\.platformio\openremote-sensor-test`.
  The tools are then downloaded and stored a second time.
- Build it once: the sensor test has not been built since the repository was
  reorganised.
- Add build instructions in `src/sensor-test`, and correct the comment above
  `custom_sdkconfig` in `src/remote/platformio.ini`.
