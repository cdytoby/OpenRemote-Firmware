<#
.SYNOPSIS
Builds the remote's firmware on Windows from the command line. No IDE needed.

.DESCRIPTION
Results go to releases\remote\<version>\ :

  OpenRemote_<version>.bin           updates a remote that already works
  OpenRemote_<version>_factory.bin   sets up a new one: also has the
                                     bootloader and partition table
  build-info.txt             when, from which commit, size and SHA-256
  debug\                     .elf (decodes crash logs) and the full build log

Building the same version again replaces these files.

The version comes from OPENREMOTE_VERSION_STRING in OpenRemote_1.0.ino. A build
is only put there after it has been checked.

The ESP32 tools live in their own PlatformIO core folder,
%USERPROFILE%\.platformio\openremote. They must not be merged into .platformio
itself: other projects there use different versions of packages with the same
names. Keep the path short too - Windows limits a command to 8191 characters
and the ESP-IDF link step comes close.

.PARAMETER Clean
Deletes the previous build output first, so everything is compiled again.

.PARAMETER Jobs
How many files to compile at once. More is not faster: every file searches
about 370 include folders, and Windows slows down when many compilers do that
together. On an 8-core PC, 4 to 8 jobs beat the PlatformIO default of 16.

.PARAMETER ToolsDir
Use another folder for the ESP32 tools. Missing tools are downloaded (several GB).

.EXAMPLE
.\src\remote\build-remote.ps1

.EXAMPLE
.\src\remote\build-remote.ps1 -Clean
#>
[CmdletBinding()]
param(
    [switch]$Clean,
    [ValidateRange(1, 64)]
    [int]$Jobs = [Math]::Min(6, [Environment]::ProcessorCount),
    [string]$ToolsDir = (Join-Path $env:USERPROFILE '.platformio\openremote')
)

$ErrorActionPreference = 'Stop'

$envName = 'openremote_rev5'
$project = $PSScriptRoot
$root    = Split-Path -Parent (Split-Path -Parent $project)
$source  = Join-Path $project 'OpenRemote_1.0.ino'
$output  = Join-Path $project ".pio\build\$envName"
$latin1  = [Text.Encoding]::GetEncoding(28591)

# --- What are we building? ---------------------------------------------------
$match = Select-String -LiteralPath $source -Pattern '^\s*#define\s+OPENREMOTE_VERSION_STRING\s+"([0-9.]+)"' |
    Select-Object -First 1
if (-not $match) { throw "OPENREMOTE_VERSION_STRING not found in $source" }
$version = $match.Matches[0].Groups[1].Value

$slot = Select-String -LiteralPath (Join-Path $project 'partitions.csv') -Pattern '^\s*app0\s*,[^,]*,[^,]*,[^,]*,\s*(0x[0-9A-Fa-f]+)' |
    Select-Object -First 1
if (-not $slot) { throw 'app0 not found in src\remote\partitions.csv' }
$slotSize = [Convert]::ToInt64($slot.Matches[0].Groups[1].Value, 16)

# --- PlatformIO itself -------------------------------------------------------
# Prefer the copy inside the tools folder. The framework step always runs that
# one, and PlatformIO wipes the build folder whenever its own version changes,
# so starting a different version here would recompile everything.
$pio = Join-Path $ToolsDir 'penv\Scripts\pio.exe'
if (-not (Test-Path -LiteralPath $pio)) {
    $pio = Join-Path $env:USERPROFILE '.platformio\penv\Scripts\pio.exe'
}
if (-not (Test-Path -LiteralPath $pio)) {
    $command = Get-Command pio.exe -ErrorAction SilentlyContinue
    if (-not $command) {
        throw 'PlatformIO Core is not installed. See https://docs.platformio.org/en/latest/core/installation/'
    }
    $pio = $command.Source
}
if (-not (Test-Path -LiteralPath (Join-Path $ToolsDir 'packages'))) {
    Write-Warning "No ESP32 tools in $ToolsDir yet. They will be downloaded (several GB)."
}

# --- Build -------------------------------------------------------------------
if ($Clean -and (Test-Path -LiteralPath $output)) {
    Remove-Item -LiteralPath $output -Recurse -Force
}

Write-Host "Building OpenRemote remote firmware $version"
Write-Host "Tools: $ToolsDir"

$log = Join-Path ([IO.Path]::GetTempPath()) "openremote-build-$PID.log"
$settings = @{
    PLATFORMIO_CORE_DIR = $ToolsDir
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
$timer  = [Diagnostics.Stopwatch]::StartNew()
$writer = New-Object IO.StreamWriter($log, $false, (New-Object Text.UTF8Encoding($false)))
try {
    foreach ($key in $settings.Keys) { [Environment]::SetEnvironmentVariable($key, $settings[$key]) }
    # cmd merges the two output streams; Windows PowerShell would turn every
    # compiler warning into an error record.
    & $env:ComSpec /d /s /c "`"`"$pio`" run -d `"$project`" -e $envName -j $Jobs 2>&1`"" | ForEach-Object {
        $writer.WriteLine($_)
        Write-Host $_
    }
    $exitCode = $LASTEXITCODE
}
finally {
    $writer.Dispose()
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key, $saved[$key]) }
}
if ($exitCode -ne 0) {
    Write-Host "BUILD FAILED (exit code $exitCode). Full log: $log" -ForegroundColor Red
    exit $exitCode
}

# --- Check the result before it is kept --------------------------------------
$built = Join-Path $output 'firmware.bin'
$bytes = [IO.File]::ReadAllBytes($built)
if ($bytes[0] -ne 0xE9) { throw "$built is not an ESP32 image" }
if ($bytes.Length -gt $slotSize) { throw "Firmware is $($bytes.Length) bytes; the update slot holds $slotSize" }
if (-not $latin1.GetString($bytes).Contains("OPENREMOTE_FIRMWARE_VERSION=$version")) {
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

# --- Put it in releases ------------------------------------------------------
$release = Join-Path $root "releases\remote\$version"
$debug   = Join-Path $release 'debug'
$target  = Join-Path $release "OpenRemote_$version.bin"
$factory = Join-Path $release "OpenRemote_${version}_factory.bin"
New-Item -ItemType Directory -Force -Path $debug | Out-Null

$hash = (Get-FileHash -LiteralPath $built -Algorithm SHA256).Hash
Copy-Item -LiteralPath $built -Destination $target -Force
if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $hash) { throw "Copy to $target is damaged" }
$factoryHash = (Get-FileHash -LiteralPath $builtFactory -Algorithm SHA256).Hash
Copy-Item -LiteralPath $builtFactory -Destination $factory -Force
if ((Get-FileHash -LiteralPath $factory -Algorithm SHA256).Hash -ne $factoryHash) { throw "Copy to $factory is damaged" }
Copy-Item -LiteralPath (Join-Path $output 'firmware.elf') -Destination (Join-Path $debug "OpenRemote_$version.elf") -Force
Move-Item -LiteralPath $log -Destination (Join-Path $debug 'build.log') -Force

$commit = 'unknown'
if (Get-Command git -ErrorAction SilentlyContinue) {
    $commit = git -C $root rev-parse --short HEAD
    if (git -C $root status --porcelain -- src/remote) { $commit += ' + uncommitted changes' }
}
@(
    "Version:  $version"
    "Built:    $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
    "Commit:   $commit"
    "Size:     $($bytes.Length) of $slotSize bytes"
    "SHA-256:  $hash"
    "SHA-256 of the factory image:  $factoryHash"
) | Set-Content -LiteralPath (Join-Path $release 'build-info.txt') -Encoding ascii

Write-Host ''
Write-Host ('BUILD OK in {0:N0} s' -f $timer.Elapsed.TotalSeconds) -ForegroundColor Green
Write-Host "Firmware: $target"
Write-Host "For a new remote: $factory"
exit 0
