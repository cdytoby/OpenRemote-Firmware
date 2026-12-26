#!/usr/bin/env bash
# Builds the Sensor Test firmware on Linux. Needs PlatformIO Core and Git, no IDE.
#
#   ./src/sensor-test/build-linux.sh
#
# Results go to releases/sensor-test/<version>/ at the top of the repository:
#
#   OpenRemote_SensorTest_<version>_factory.bin   the file to choose in Studio
#   build-info.txt                                when, from which commit, size and SHA-256
#
# The version comes from src/sensor-test/version.ini. Building the same version
# again replaces these files.
#
# The first build downloads the ESP32 tools (several GB) into the folder set as
# core_dir in platformio.ini.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)

version=$(tr -d '\r' < "$here/version.ini" | sed -nE 's/^version[[:space:]]*=[[:space:]]*([0-9]+\.[0-9]+)[[:space:]]*$/\1/p')
[ -n "$version" ] || { echo "src/sensor-test/version.ini must hold a line such as: version = 2.11" >&2; exit 1; }

if ! command -v git >/dev/null; then
    echo "Git was not found, and the ESP32 platform (pioarduino) does not build without it." >&2
    echo "Install it, for example with: sudo apt install git" >&2
    echo "Then run this script again." >&2
    exit 1
fi

pio=$(command -v pio || echo "$HOME/.platformio/penv/bin/pio")
[ -x "$pio" ] || { echo "PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/" >&2; exit 1; }

echo "Building OpenRemote Sensor Test $version"
# PLATFORMIO_CORE_DIR would override core_dir in platformio.ini.
env -u PLATFORMIO_CORE_DIR "$pio" run -d "$here" -e sensor_test_rev5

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
target="$release/OpenRemote_SensorTest_${version}_factory.bin"
mkdir -p "$release"
cp "$built" "$target"

if commit=$(git -C "$root" rev-parse --short HEAD 2>/dev/null); then
    [ -z "$(git -C "$root" status --porcelain -- src/sensor-test)" ] || commit="$commit + uncommitted changes"
else
    commit=unknown
fi
cat > "$release/build-info.txt" <<INFO
Version:  $version
Built:    $(date '+%Y-%m-%d %H:%M:%S')
Commit:   $commit
Size:     $(stat -c %s "$target") bytes
SHA-256:  $(sha256sum "$target" | cut -d' ' -f1 | tr a-f A-F)
INFO

echo "BUILD OK: Sensor Test $version"
echo "File: $target"
