<#
.SYNOPSIS
Makes a WebConfig release from src\webconfig\WebConfig.html.

.DESCRIPTION
Results go to releases\webconfig\<version>\ :

  OpenRemote_WebConfig_<version>.html   the file to install on the remote
  build-info.txt                        when, from which commit, size and SHA-256

The version comes from src\webconfig\version.txt. The source page says "dev"
instead of a version; this script writes the real one into the released copy,
because the remote and Studio read it from there. Releasing the same version
again replaces these files.

.EXAMPLE
.\src\webconfig\release-webconfig.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$folder   = $PSScriptRoot
$root     = Split-Path -Parent (Split-Path -Parent $folder)
$source   = Join-Path $folder 'WebConfig.html'
$utf8     = New-Object Text.UTF8Encoding($false)

$version = [IO.File]::ReadAllText((Join-Path $folder 'version.txt')).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "src\webconfig\version.txt must hold a version such as 4.0.0, not '$version'" }

# LF whatever Git checked out, so a version is the same file on every computer.
$html = [IO.File]::ReadAllText($source, $utf8).Replace("`r`n", "`n")
if (-not $html.TrimEnd().EndsWith('</html>')) { throw "$source is incomplete: it does not end with </html>" }

# Literal replacements only. A pattern once matched inside an embedded image
# and corrupted the page.
$stamps = @(
    @('<meta name="openremote-webconfig-version" content="dev">', "<meta name=`"openremote-webconfig-version`" content=`"$version`">"),
    @('<title>OpenRemote Web Config vdev</title>', "<title>OpenRemote Web Config v$version</title>")
)
foreach ($stamp in $stamps) {
    $first = $html.IndexOf($stamp[0], [StringComparison]::Ordinal)
    if ($first -lt 0 -or $first -ne $html.LastIndexOf($stamp[0], [StringComparison]::Ordinal)) {
        throw "$source must contain exactly one: $($stamp[0])"
    }
    $html = $html.Replace($stamp[0], $stamp[1])
}

$release = Join-Path (Join-Path (Join-Path $root 'releases') 'webconfig') $version
$target  = Join-Path $release "OpenRemote_WebConfig_$version.html"
New-Item -ItemType Directory -Force -Path $release | Out-Null
$replaced = Test-Path -LiteralPath $target
[IO.File]::WriteAllText($target, $html, $utf8)
$hash = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash

$commit = 'unknown'
if (Get-Command git -ErrorAction SilentlyContinue) {
    $commit = git -C $root rev-parse --short HEAD
    if (git -C $root status --porcelain -- src/webconfig) { $commit += ' + uncommitted changes' }
}
@(
    "Version:  $version"
    "Built:    $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    "Commit:   $commit"
    "Size:     $((Get-Item -LiteralPath $target).Length) bytes"
    "SHA-256:  $hash"
) | Set-Content -LiteralPath (Join-Path $release 'build-info.txt') -Encoding ascii

if ($replaced) { Write-Host "Replaced the earlier release of $version" }
Write-Host "RELEASE OK: WebConfig $version" -ForegroundColor Green
Write-Host "File: $target"
