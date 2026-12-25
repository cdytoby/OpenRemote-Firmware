<#
.SYNOPSIS
Packages OpenRemote Studio for Windows.

.DESCRIPTION
Creates the virtual environment .venv if needed, installs the libraries from
requirements-build.txt into it, and runs PyInstaller. Needs Python 3.12 or
newer, and internet access the first time.

Results go to releases\studio\<version>\ at the top of the repository:

  OpenRemote-Studio-<version>-Windows\      ready to run
  OpenRemote-Studio-<version>-Windows.zip   the same folder, for a release

The version is APP_VERSION in app\openremote_studio.py. Packaging the same
version again replaces these files.

.EXAMPLE
.\src\studio\build-windows.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$venv   = Join-Path $PSScriptRoot '.venv'
$python = Join-Path $venv 'Scripts\python.exe'
$root   = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

$match = Select-String -LiteralPath (Join-Path $PSScriptRoot 'app\openremote_studio.py') -Pattern '^APP_VERSION="([0-9]+\.[0-9]+)"' |
    Select-Object -First 1
if (-not $match) { throw 'APP_VERSION not found in app\openremote_studio.py' }
$version = $match.Matches[0].Groups[1].Value

if (Test-Path -LiteralPath (Join-Path $venv 'bin')) { throw 'src\studio\.venv was made by Linux. Delete it, or build from a separate clone.' }
if (-not (Test-Path -LiteralPath (Join-Path $venv 'Scripts\pip.exe'))) {
    Write-Host 'Creating the virtual environment .venv'
    if (-not (Get-Command python -ErrorAction SilentlyContinue)) { throw 'Python was not found. Install Python 3.12 or newer from python.org.' }
    & python -m venv $venv
    if ($LASTEXITCODE -ne 0) { throw 'Creating the virtual environment failed' }
}
& $python -m pip install --quiet --disable-pip-version-check -r (Join-Path $PSScriptRoot 'requirements-build.txt')
if ($LASTEXITCODE -ne 0) { throw 'Installing the libraries failed' }

$name    = "OpenRemote-Studio-$version-Windows"
$release = Join-Path $root "releases\studio\$version"
$package = Join-Path $release $name
$zip     = "$package.zip"
$temp    = Join-Path ([IO.Path]::GetTempPath()) "openremote-studio-$([guid]::NewGuid())"
try {
    & $python -m PyInstaller --noconfirm --log-level ERROR --distpath "$temp\dist" --workpath "$temp\work" (Join-Path $PSScriptRoot 'studio.spec')
    if ($LASTEXITCODE -ne 0) { throw 'PyInstaller failed' }

    # Replace the previous package only once the new one is complete.
    if (Test-Path -LiteralPath $package) { Remove-Item -LiteralPath $package -Recurse -Force }
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
    New-Item -ItemType Directory -Force -Path $release | Out-Null
    Copy-Item -LiteralPath "$temp\dist\OpenRemote Studio" -Destination $package -Recurse
}
finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}

$readme = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'README-Windows.txt'))
[IO.File]::WriteAllText((Join-Path $package 'README.txt'), $readme.Replace('{VERSION}', $version))
& $python -m zipfile -c $zip $package
if ($LASTEXITCODE -ne 0) { throw 'Creating the zip failed' }

Write-Host "PACKAGE OK: OpenRemote Studio $version for Windows" -ForegroundColor Green
Write-Host "Folder: $package"
Write-Host "Zip:    $zip"
