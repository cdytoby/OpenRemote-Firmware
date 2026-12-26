#!/usr/bin/env bash
# Packages OpenRemote Studio for Linux.
#
#   ./src/studio/build-linux.sh
#
# Creates the virtual environment .venv if needed, installs the libraries from
# requirements-build.txt into it, and runs PyInstaller. README.md lists the
# system packages this needs. In WSL, the environment is in ~/.cache instead, so
# that Windows can use the same checkout.
#
# Results go to releases/studio/<version>/ at the top of the repository:
#
#   OpenRemote-Studio-<version>-Linux/        ready to run
#   OpenRemote-Studio-<version>-Linux.tar.gz  the same folder, for a release
#
# The version comes from src/studio/version.txt. Packaging the same
# version again replaces these files.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
venv="$here/.venv"
if grep -qi microsoft /proc/version; then venv="${XDG_CACHE_HOME:-$HOME/.cache}/openremote-studio-build/venv"; fi

version=$(tr -d '[:space:]' < "$here/version.txt")
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "src/studio/version.txt must hold a version such as 3.0.0, not '$version'" >&2; exit 1; }

if [ -d "$venv/Scripts" ]; then
    echo "src/studio/.venv was made by Windows. Delete it, or build from a separate clone." >&2; exit 1
fi
if [ ! -x "$venv/bin/pip" ]; then
    echo "Creating the virtual environment $venv"
    python3 -m venv "$venv" || { echo "Creating it failed. See README.md for the packages to install." >&2; exit 1; }
fi
"$venv/bin/python" -m pip install --quiet --disable-pip-version-check -r "$here/requirements-build.txt"

name="OpenRemote-Studio-$version-Linux"
release="$root/releases/studio/$version"
temp=$(mktemp -d)
trap 'rm -rf "${temp:?}"' EXIT
"$venv/bin/python" -m PyInstaller --noconfirm --log-level ERROR \
    --distpath "$temp/dist" --workpath "$temp/work" "$here/studio.spec"

mv "$temp/dist/OpenRemote Studio" "$temp/$name"
cp "$here/README.md" "$temp/$name/"
# Packed before it is copied: a Windows drive in WSL loses file permissions.
tar -C "$temp" -czf "$temp/$name.tar.gz" "$name"

# Replace the previous package only once the new one is complete.
mkdir -p "$release"
rm -rf "${release:?}/${name:?}"
rm -f "${release:?}/${name:?}.tar.gz"
cp -r "$temp/$name" "$temp/$name.tar.gz" "$release/"

echo "PACKAGE OK: OpenRemote Studio $version for Linux"
echo "Folder:  $release/$name"
echo "Archive: $release/$name.tar.gz"
