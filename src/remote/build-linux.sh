#!/usr/bin/env bash
# Builds the remote firmware on Linux. Needs PlatformIO Core and Git, no IDE.
#
#   ./src/remote/build-linux.sh [--clean]
#
# --clean deletes the previous build output first, so everything is compiled
# again.
#
# Results go to releases/remote/<version>/ at the top of the repository:
#
#   OpenRemote_<version>.bin           updates a remote that already works
#   OpenRemote_<version>_factory.bin   sets up a new one: also has the
#                                      bootloader and partition table
#   OpenRemote_<version>.elf           decodes this version's crash logs
#   build-info.txt                     when, from which commit, size and SHA-256
#
# The version comes from src/remote/version.ini. Building the same version again
# replaces these files.
#
# The first build downloads the ESP32 tools (several GB) into the folder set as
# core_dir in platformio.ini, and compiles the framework libraries.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
tools="$here/.platformio"
output="$here/.pio/build/openremote_rev5"

case "${1:-}" in
    '') ;;
    --clean) rm -rf "${output:?}" ;;
    *) echo "Usage: $0 [--clean]" >&2; exit 1 ;;
esac

version=$(tr -d '\r' < "$here/version.ini" | sed -nE 's/^version[[:space:]]*=[[:space:]]*([0-9]+\.[0-9]+)[[:space:]]*$/\1/p')
[ -n "$version" ] || { echo "src/remote/version.ini must hold a line such as: version = 6.15" >&2; exit 1; }

slot=$(tr -d '\r' < "$here/partitions.csv" | sed -nE 's/^[[:space:]]*app0[[:space:]]*,[^,]*,[^,]*,[^,]*,[[:space:]]*(0x[0-9A-Fa-f]+).*/\1/p')
[ -n "$slot" ] || { echo "app0 not found in src/remote/partitions.csv" >&2; exit 1; }
slot_size=$((slot))

if ! command -v git >/dev/null; then
    echo "Git was not found, and the ESP32 platform (pioarduino) does not build without it." >&2
    echo "Install it, for example with: sudo apt install git" >&2
    echo "Then run this script again." >&2
    exit 1
fi

# PlatformIO wipes the build folder whenever its own version changes, and the
# framework step always runs the copy inside the tools folder. So build with
# that one; the first time, any other has to install the tools.
own_pio="$tools/penv/bin/pio"
pio="$own_pio"
[ -x "$pio" ] || pio=$(command -v pio || echo "$HOME/.platformio/penv/bin/pio")
[ -x "$pio" ] || { echo "PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/" >&2; exit 1; }

echo "Building OpenRemote remote firmware $version"
unset PLATFORMIO_CORE_DIR   # would override core_dir in platformio.ini
if [ "$pio" != "$own_pio" ]; then
    "$pio" pkg install -d "$here" -e openremote_rev5
    [ -x "$own_pio" ] || { echo "Installing the ESP32 tools failed" >&2; exit 1; }
fi

# Platform 55.03.311 asks for SCons 4.8.1, the build tool, but PlatformIO 6.2
# runs on 4.11.1. The platform would delete that as a wrong version in the middle
# of the build ("No module named 'SCons...'"), so make it ask for the right one.
# build-windows.ps1 does the same.
sed -i -e 's/"4\.40801\.0"/"4.41101.0"/' -e 's#/scons-4\.8\.1\.zip#/scons-4.11.1.zip#' \
    "$tools/platforms/espressif32/platform.json"

"$own_pio" run -d "$here" -e openremote_rev5

# Check the result before it is kept.
built="$output/firmware.bin"
built_factory="$output/firmware.factory.bin"
size=$(stat -c %s "$built")
bytes_at() { od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n'; }
[ "$(bytes_at "$built" 0 1)" = e9 ] || { echo "$built is not an ESP32 image" >&2; exit 1; }
[ "$size" -le "$slot_size" ] || { echo "Firmware is $size bytes; the update slot holds $slot_size" >&2; exit 1; }
grep -qaP "OPENREMOTE_FIRMWARE_VERSION=${version//./\\.}\\x00" "$built" ||
    { echo "$built does not contain version $version" >&2; exit 1; }
# PlatformIO puts the bootloader and partition table in front of the same firmware.
if [ "$(bytes_at "$built_factory" 0 1)" != e9 ] || [ "$(bytes_at "$built_factory" 0x8000 2)" != aa50 ] ||
    ! tail -c +$((0x10000 + 1)) "$built_factory" | cmp -s - "$built"; then
    echo "$built_factory is not a complete image of this firmware" >&2; exit 1
fi

release="$root/releases/remote/$version"
target="$release/OpenRemote_$version.bin"
factory="$release/OpenRemote_${version}_factory.bin"
mkdir -p "$release"
cp "$built" "$target"
cp "$built_factory" "$factory"
cp "$output/firmware.elf" "$release/OpenRemote_$version.elf"

if commit=$(git -C "$root" rev-parse --short HEAD 2>/dev/null); then
    [ -z "$(git -C "$root" status --porcelain -- src/remote)" ] || commit="$commit + uncommitted changes"
else
    commit=unknown
fi
sha() { sha256sum "$1" | cut -d' ' -f1 | tr a-f A-F; }
cat > "$release/build-info.txt" <<INFO
Version:  $version
Built:    $(date '+%Y-%m-%d %H:%M:%S')
Commit:   $commit
Size:     $size of $slot_size bytes
SHA-256:  $(sha "$target")
SHA-256 of the factory image:  $(sha "$factory")
INFO

echo "BUILD OK: remote firmware $version"
echo "Update:     $target"
echo "New remote: $factory"
