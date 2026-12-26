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

The version comes from src\studio\version.txt. Packaging the same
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

$version = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'version.txt')).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "src\studio\version.txt must hold a version such as 3.0.0, not '$version'" }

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

    # Replace the previous package only once the new one is complete. The folder is
    # emptied, not deleted: Windows refuses that while a program has it open.
    New-Item -ItemType Directory -Force -Path $package | Out-Null
    Get-ChildItem -LiteralPath $package -Force | Remove-Item -Recurse -Force
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
    Get-ChildItem -LiteralPath "$temp\dist\OpenRemote Studio" -Force | Copy-Item -Destination $package -Recurse
}
finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}

Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'README.md') -Destination $package
& $python -m zipfile -c $zip $package
if ($LASTEXITCODE -ne 0) { throw 'Creating the zip failed' }

Write-Host "PACKAGE OK: OpenRemote Studio $version for Windows" -ForegroundColor Green
Write-Host "Folder: $package"
Write-Host "Zip:    $zip"
