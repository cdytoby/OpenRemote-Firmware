# To do

## Studio should not depend on bundled firmware images

`src/studio/app/factory/` holds three `.bin` files copied from the released
Studio 2.88. Nothing in this repository rebuilds them, so they can go out of
step with the sources. Remove each one:

- **`OpenRemote_2.03_factory.bin`** (Setup New Remote). Studio only uses its
  first 64 KB, the bootloader and partition table, and only when the user
  chooses an application-only `.bin`. It already installs a complete image
  without it, and PlatformIO already makes one with every remote build:
  `src/remote/.pio/build/openremote_rev5/firmware.factory.bin`. Idea: have
  `build-remote.ps1` release that file too, and have Setup New Remote ask for
  it. Used in `selected_factory_image()`.
- **`OpenRemote_Sensor_Test_2.10_factory.bin`** (Install Sensor Test). Built from
  `src/sensor-test/`. Idea: let the user choose the file, as for the firmware, or
  have the build scripts take it from a sensor test build. Used in
  `flash_sensor_test_board()`.
- **`OpenRemote_Dock_bootstrap.bin`** (Set Up a New Dock). The dock's source was
  removed from this repository. Decide whether Studio keeps dock support; if
  not, remove it together with the "Set Up a New Dock" page.

Afterwards, also remove their entries in `app/factory/manifest.json` (it holds
flash settings that are still needed), the exception in `.gitignore`, and the
section in `src/studio/BUILD-Windows.md`.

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
