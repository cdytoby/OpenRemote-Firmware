#!/usr/bin/env bash
# Builds the Sensor Test firmware on Linux. Needs PlatformIO Core and Git, no IDE.
#
#   ./src/sensor-test/build-linux.sh
#
# Results go to releases/sensor-test/<version>/ at the top of the repository:
#
#   OpenRemote_SensorTest_<version>.bin   the file to choose in Studio
#   build-info.txt                        when, size and SHA-256
#
# The version comes from src/sensor-test/version.ini. Building the same version
# again replaces these files.
#
# The first build downloads the ESP32 tools (several GB) into the folder set as
# core_dir in platformio.ini.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
tools="$here/.platformio"

version=$(tr -d '\r' < "$here/version.ini" | sed -nE 's/^version[[:space:]]*=[[:space:]]*([0-9]+\.[0-9]+\.[0-9]+)[[:space:]]*$/\1/p')
[ -n "$version" ] || { echo "src/sensor-test/version.ini must hold a line such as: version = 3.0.0" >&2; exit 1; }

if ! command -v git >/dev/null; then
    echo "Git was not found, and the ESP32 platform (pioarduino) does not build without it." >&2
    echo "Install it, for example with: sudo apt install git" >&2
    echo "Then run this script again." >&2
    exit 1
fi

# The build itself always runs the PlatformIO inside the tools folder. Starting it
# with another version makes the two undo each other's work, with a warning about
# an "Obsolete PIO Core". So start it with that one too; the first time, any other
# has to install the tools.
own_pio="$tools/penv/bin/pio"
pio="$own_pio"
[ -x "$pio" ] || pio=$(command -v pio || echo "$HOME/.platformio/penv/bin/pio")
[ -x "$pio" ] || { echo "PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/" >&2; exit 1; }

echo "Building OpenRemote Sensor Test $version"
unset PLATFORMIO_CORE_DIR   # would override core_dir in platformio.ini
if [ "$pio" != "$own_pio" ]; then
    "$pio" pkg install -d "$here" -e sensor_test_rev5
    [ -x "$own_pio" ] || { echo "Installing the ESP32 tools failed" >&2; exit 1; }
fi

# Make the platform ask for the SCons version that PlatformIO 6.2 runs on. The
# remote's build-linux.sh explains why; build-windows.ps1 does the same.
sed -i -e 's/"4\.40801\.0"/"4.41101.0"/' -e 's#/scons-4\.8\.1\.zip#/scons-4.11.1.zip#' \
    "$tools/platforms/espressif32/platform.json"

"$own_pio" run -d "$here" -e sensor_test_rev5

# Check the result before it is kept: a complete image (bootloader, partition
# table and application), and of this version.
built="$here/.pio/build/sensor_test_rev5/firmware.factory.bin"
bytes_at() { od -An -tx1 -j "$1" -N "$2" "$built" | tr -d ' \n'; }
if [ "$(bytes_at 0 1)" != e9 ] || [ "$(bytes_at 0x8000 2)" != aa50 ] || [ "$(bytes_at 0x10000 1)" != e9 ]; then
    echo "$built is not a complete ESP32 image" >&2; exit 1
fi
grep -qaP "OPENREMOTE_SENSOR_TEST_VERSION=${version//./\\.}\\x00" "$built" ||
    { echo "$built does not contain version $version" >&2; exit 1; }

release="$root/releases/sensor-test/$version"
target="$release/OpenRemote_SensorTest_$version.bin"
mkdir -p "$release"
cp "$built" "$target"

cat > "$release/build-info.txt" <<INFO
Version:  $version
Built:    $(date '+%Y-%m-%d %H:%M:%S')
Size:     $(stat -c %s "$target") bytes
SHA-256:  $(sha256sum "$target" | cut -d' ' -f1 | tr a-f A-F)
INFO

echo "BUILD OK: Sensor Test $version"
echo "File: $target"
