<#
.SYNOPSIS
Builds the Sensor Test firmware on Windows. Needs PlatformIO Core and Git, no IDE.

.DESCRIPTION
Results go to releases\sensor-test\<version>\ at the top of the repository:

  OpenRemote_SensorTest_<version>.bin   the file to choose in Studio
  build-info.txt                        when, size and SHA-256

The version comes from src\sensor-test\version.ini. Building the same version
again replaces these files.

The first build downloads the ESP32 tools (several GB) into the folder set as
core_dir in platformio.ini.

.EXAMPLE
.\src\sensor-test\build-windows.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$project = $PSScriptRoot
$root    = Split-Path -Parent (Split-Path -Parent $project)
$tools   = Join-Path $project '.platformio'

$match = Select-String -LiteralPath (Join-Path $project 'version.ini') -Pattern '^version\s*=\s*(\d+\.\d+\.\d+)\s*$'
if (-not $match) { throw 'src\sensor-test\version.ini must hold a line such as: version = 3.0.0' }
$version = $match.Matches[0].Groups[1].Value

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw ('Git was not found, and the ESP32 platform (pioarduino) does not build without it. ' +
        'Install Git from https://git-scm.com/downloads/win, open a new terminal, and run this script again.')
}

# The build itself always runs the PlatformIO inside the tools folder. Starting it
# with another version makes the two undo each other's work, with a warning about
# an "Obsolete PIO Core". So start it with that one too; the first time, any other
# has to install the tools.
$ownPio = Join-Path $tools 'penv\Scripts\pio.exe'
$pio = $ownPio
if (-not (Test-Path -LiteralPath $pio)) {
    $command = Get-Command pio.exe -ErrorAction SilentlyContinue
    $pio = if ($command) { $command.Source } else { Join-Path $env:USERPROFILE '.platformio\penv\Scripts\pio.exe' }
}
if (-not (Test-Path -LiteralPath $pio)) {
    throw 'PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/'
}

Write-Host "Building OpenRemote Sensor Test $version"
$settings = @{
    PLATFORMIO_CORE_DIR = $null   # would override core_dir in platformio.ini
    MSYSTEM             = $null   # the ESP32 tools refuse to install from Git Bash
    PYTHONUTF8          = '1'
}
$saved = @{}
foreach ($key in $settings.Keys) { $saved[$key] = [Environment]::GetEnvironmentVariable($key) }
try {
    foreach ($key in $settings.Keys) { [Environment]::SetEnvironmentVariable($key, $settings[$key]) }
    if ($pio -ne $ownPio) {
        & $pio pkg install -d $project -e sensor_test_rev5
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $ownPio)) { throw 'Installing the ESP32 tools failed' }
    }

    # Make the platform ask for the SCons version that PlatformIO 6.2 runs on. The
    # remote's build-windows.ps1 explains why; build-linux.sh does the same.
    $manifest = Join-Path $tools 'platforms\espressif32\platform.json'
    $json  = [IO.File]::ReadAllText($manifest)
    $fixed = $json.Replace('"4.40801.0"', '"4.41101.0"').Replace('/scons-4.8.1.zip', '/scons-4.11.1.zip')
    if ($fixed -ne $json) { [IO.File]::WriteAllText($manifest, $fixed, (New-Object Text.UTF8Encoding($false))) }

    & $ownPio run -d $project -e sensor_test_rev5
    $exitCode = $LASTEXITCODE
}
finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key]) }
}
if ($exitCode -ne 0) { throw "The build failed (exit code $exitCode)" }

# Check the result before it is kept: a complete image (bootloader, partition
# table and application), and of this version.
$built = Join-Path $project '.pio\build\sensor_test_rev5\firmware.factory.bin'
$bytes = [IO.File]::ReadAllBytes($built)
if ($bytes.Length -le 0x10000 -or $bytes[0] -ne 0xE9 -or $bytes[0x8000] -ne 0xAA -or
    $bytes[0x8001] -ne 0x50 -or $bytes[0x10000] -ne 0xE9) {
    throw "$built is not a complete ESP32 image"
}
if (-not [Text.Encoding]::GetEncoding(28591).GetString($bytes).Contains("OPENREMOTE_SENSOR_TEST_VERSION=$version`0")) {
    throw "$built does not contain version $version"
}

$release = Join-Path $root "releases\sensor-test\$version"
$target  = Join-Path $release "OpenRemote_SensorTest_$version.bin"
New-Item -ItemType Directory -Force -Path $release | Out-Null
Copy-Item -LiteralPath $built -Destination $target -Force
$hash = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash

@(
    "Version:  $version"
    "Built:    $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    "Size:     $($bytes.Length) bytes"
    "SHA-256:  $hash"
) | Set-Content -LiteralPath (Join-Path $release 'build-info.txt') -Encoding ascii

Write-Host "BUILD OK: Sensor Test $version" -ForegroundColor Green
Write-Host "File: $target"
