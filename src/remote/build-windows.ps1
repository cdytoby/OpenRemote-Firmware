<#
.SYNOPSIS
Builds the remote firmware on Windows. Needs PlatformIO Core and Git, no IDE.

.DESCRIPTION
Results go to releases\remote\<version>\ at the top of the repository:

  OpenRemote_<version>.bin           updates a remote that already works
  OpenRemote_<version>_factory.bin   sets up a new one: also has the
                                     bootloader and partition table
  OpenRemote_<version>.elf           decodes this version's crash logs
  build-info.txt                     when, from which commit, size and SHA-256

The version comes from src\remote\version.ini. Building the same version again
replaces these files.

The first build downloads the ESP32 tools (several GB) into the folder set as
core_dir in platformio.ini, and compiles the framework libraries.

.PARAMETER Clean
Deletes the previous build output first, so everything is compiled again.

.PARAMETER Jobs
How many files to compile at once. More is not faster: every file searches
about 370 include folders, and Windows slows down when many compilers do that
together. On an 8-core PC, 4 to 8 jobs beat the PlatformIO default of 16.

.EXAMPLE
.\src\remote\build-windows.ps1
#>
[CmdletBinding()]
param(
    [switch]$Clean,
    [ValidateRange(1, 64)]
    [int]$Jobs = [Math]::Min(6, [Environment]::ProcessorCount)
)

$ErrorActionPreference = 'Stop'

$project = $PSScriptRoot
$root    = Split-Path -Parent (Split-Path -Parent $project)
$tools   = Join-Path $project '.platformio'
$output  = Join-Path $project '.pio\build\openremote_rev5'

$match = Select-String -LiteralPath (Join-Path $project 'version.ini') -Pattern '^version\s*=\s*(\d+\.\d+)\s*$'
if (-not $match) { throw 'src\remote\version.ini must hold a line such as: version = 6.15' }
$version = $match.Matches[0].Groups[1].Value

$slot = Select-String -LiteralPath (Join-Path $project 'partitions.csv') -Pattern '^\s*app0\s*,[^,]*,[^,]*,[^,]*,\s*(0x[0-9A-Fa-f]+)'
if (-not $slot) { throw 'app0 not found in src\remote\partitions.csv' }
$slotSize = [Convert]::ToInt64($slot.Matches[0].Groups[1].Value, 16)

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw ('Git was not found, and the ESP32 platform (pioarduino) does not build without it. ' +
        'Install Git from https://git-scm.com/downloads/win, open a new terminal, and run this script again.')
}

# PlatformIO wipes the build folder whenever its own version changes, and the
# framework step always runs the copy inside the tools folder. So build with
# that one; the first time, any other has to install the tools.
$ownPio = Join-Path $tools 'penv\Scripts\pio.exe'
$pio = $ownPio
if (-not (Test-Path -LiteralPath $pio)) {
    $command = Get-Command pio.exe -ErrorAction SilentlyContinue
    $pio = if ($command) { $command.Source } else { Join-Path $env:USERPROFILE '.platformio\penv\Scripts\pio.exe' }
}
if (-not (Test-Path -LiteralPath $pio)) {
    throw 'PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/'
}

if ($Clean -and (Test-Path -LiteralPath $output)) { Remove-Item -LiteralPath $output -Recurse -Force }

Write-Host "Building OpenRemote remote firmware $version"
$settings = @{
    PLATFORMIO_CORE_DIR = $null   # would override core_dir in platformio.ini
    PYTHONUTF8          = '1'
    # Some ESP-IDF paths are longer than Git for Windows accepts by default.
    GIT_CONFIG_COUNT    = '1'
    GIT_CONFIG_KEY_0    = 'core.longpaths'
    GIT_CONFIG_VALUE_0  = 'true'
    # ESP-IDF refuses to install its tools from an MSYS / Git Bash environment.
    MSYSTEM             = $null
    PATH                = (($env:PATH -split ';') | Where-Object { $_ -notmatch '\\mingw(32|64)\\|\\mingw(32|64)$|\\usr\\bin' }) -join ';'
}
$saved = @{}
foreach ($key in $settings.Keys) { $saved[$key] = [Environment]::GetEnvironmentVariable($key) }
try {
    foreach ($key in $settings.Keys) { [Environment]::SetEnvironmentVariable($key, $settings[$key]) }
    if ($pio -ne $ownPio) {
        & $pio pkg install -d $project -e openremote_rev5
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $ownPio)) { throw 'Installing the ESP32 tools failed' }
    }

    # Platform 55.03.311 asks for SCons 4.8.1, the build tool, but PlatformIO 6.2
    # runs on 4.11.1. The platform would delete that as a wrong version in the
    # middle of the build ("No module named 'SCons...'"), so make it ask for the
    # right one. build-linux.sh does the same.
    $manifest = Join-Path $tools 'platforms\espressif32\platform.json'
    $json  = [IO.File]::ReadAllText($manifest)
    $fixed = $json.Replace('"4.40801.0"', '"4.41101.0"').Replace('/scons-4.8.1.zip', '/scons-4.11.1.zip')
    if ($fixed -ne $json) { [IO.File]::WriteAllText($manifest, $fixed, (New-Object Text.UTF8Encoding($false))) }

    & $ownPio run -d $project -e openremote_rev5 -j $Jobs
    if ($LASTEXITCODE -ne 0) { throw "The build failed (exit code $LASTEXITCODE)" }
}
finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key]) }
}

# Check the result before it is kept.
$latin1 = [Text.Encoding]::GetEncoding(28591)
$built  = Join-Path $output 'firmware.bin'
$bytes  = [IO.File]::ReadAllBytes($built)
if ($bytes[0] -ne 0xE9) { throw "$built is not an ESP32 image" }
if ($bytes.Length -gt $slotSize) { throw "Firmware is $($bytes.Length) bytes; the update slot holds $slotSize" }
if (-not $latin1.GetString($bytes).Contains("OPENREMOTE_FIRMWARE_VERSION=$version`0")) {
    throw "$built does not contain version $version"
}
# PlatformIO puts the bootloader and partition table in front of the same firmware.
$builtFactory = Join-Path $output 'firmware.factory.bin'
$factoryBytes = [IO.File]::ReadAllBytes($builtFactory)
if ($factoryBytes.Length -ne $bytes.Length + 0x10000 -or
    $factoryBytes[0] -ne 0xE9 -or $factoryBytes[0x8000] -ne 0xAA -or $factoryBytes[0x8001] -ne 0x50 -or
    -not $latin1.GetString($factoryBytes, 0x10000, $bytes.Length).Equals($latin1.GetString($bytes), [StringComparison]::Ordinal)) {
    throw "$builtFactory is not a complete image of this firmware"
}

$release = Join-Path $root "releases\remote\$version"
$target  = Join-Path $release "OpenRemote_$version.bin"
$factory = Join-Path $release "OpenRemote_${version}_factory.bin"
New-Item -ItemType Directory -Force -Path $release | Out-Null
Copy-Item -LiteralPath $built -Destination $target -Force
Copy-Item -LiteralPath $builtFactory -Destination $factory -Force
Copy-Item -LiteralPath (Join-Path $output 'firmware.elf') -Destination (Join-Path $release "OpenRemote_$version.elf") -Force

$commit = git -C $root rev-parse --short HEAD
if (-not $commit) { $commit = 'unknown' }
elseif (git -C $root status --porcelain -- src/remote) { $commit += ' + uncommitted changes' }
@(
    "Version:  $version"
    "Built:    $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    "Commit:   $commit"
    "Size:     $($bytes.Length) of $slotSize bytes"
    "SHA-256:  $((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash)"
    "SHA-256 of the factory image:  $((Get-FileHash -LiteralPath $factory -Algorithm SHA256).Hash)"
) | Set-Content -LiteralPath (Join-Path $release 'build-info.txt') -Encoding ascii

Write-Host "BUILD OK: remote firmware $version" -ForegroundColor Green
Write-Host "Update:     $target"
Write-Host "New remote: $factory"
