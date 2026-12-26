#!/usr/bin/env bash
# Makes a WebConfig release from src/webconfig/WebConfig.html, on Linux.
# release-webconfig.ps1 does the same on Windows and makes the same file.
#
#   ./src/webconfig/release-webconfig.sh
#
# Results go to releases/webconfig/<version>/ at the top of the repository:
#
#   OpenRemote_WebConfig_<version>.html   the file to install on the remote
#   build-info.txt                        when, from which commit, size and SHA-256
#
# The version comes from src/webconfig/version.txt. The source page says "dev"
# instead of a version; this script writes the real one into the released copy,
# because the remote and Studio read it from there. Releasing the same version
# again replaces these files.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
source="$here/WebConfig.html"

version=$(tr -d '[:space:]' < "$here/version.txt")
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "src/webconfig/version.txt must hold a version such as 4.0.0, not '$version'" >&2; exit 1; }

temp=$(mktemp)
trap 'rm -f "$temp"' EXIT
# LF whatever Git checked out, so a version is the same file on every computer.
sed 's/\r$//' "$source" > "$temp"
[ "$(tail -c 200 "$temp" | tr -d '[:space:]' | tail -c 7)" = '</html>' ] ||
    { echo "$source is incomplete: it does not end with </html>" >&2; exit 1; }

# These two lines hold no characters that are special to sed, so they match
# literally. A pattern once matched inside an embedded image and corrupted the page.
for stamp in '<meta name="openremote-webconfig-version" content="dev">' \
             '<title>OpenRemote Web Config vdev</title>'; do
    [ "$(grep -oF -- "$stamp" "$temp" | wc -l)" -eq 1 ] ||
        { echo "$source must contain exactly one: $stamp" >&2; exit 1; }
done
sed -i -e "s#<meta name=\"openremote-webconfig-version\" content=\"dev\">#<meta name=\"openremote-webconfig-version\" content=\"$version\">#" \
       -e "s#<title>OpenRemote Web Config vdev</title>#<title>OpenRemote Web Config v$version</title>#" "$temp"

release="$root/releases/webconfig/$version"
target="$release/OpenRemote_WebConfig_$version.html"
mkdir -p "$release"
[ ! -e "$target" ] || echo "Replaced the earlier release of $version"
cat "$temp" > "$target"

if commit=$(git -C "$root" rev-parse --short HEAD 2>/dev/null); then
    [ -z "$(git -C "$root" status --porcelain -- src/webconfig)" ] || commit="$commit + uncommitted changes"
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

echo "RELEASE OK: WebConfig $version"
echo "File: $target"
