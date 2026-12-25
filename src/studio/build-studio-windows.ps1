<#
.SYNOPSIS
Packages OpenRemote Studio for Windows.

.DESCRIPTION
Results go to releases\studio\<version>\ :

  OpenRemote-Studio-<version>-Windows\      ready to run: the .exe, app\ and runtime\
  OpenRemote-Studio-<version>-Windows.zip   the same folder, for a release

The version comes from APP_VERSION in app\openremote_studio.py. Packaging the
same version again replaces these files.

Nothing is compiled. The .exe is a fixed launcher that starts runtime\ on
app\openremote_studio.py; it has been the same file in every version. The
launcher and the Python runtime are kept in releases\studio\windows-base\.

.EXAMPLE
.\src\studio\build-studio-windows.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$app     = Join-Path $PSScriptRoot 'app'
$root    = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$studio  = Join-Path (Join-Path $root 'releases') 'studio'
$base    = Join-Path $studio 'windows-base'

$match = Select-String -LiteralPath (Join-Path $app 'openremote_studio.py') -Pattern '^APP_VERSION="([0-9]+\.[0-9]+)"' |
    Select-Object -First 1
if (-not $match) { throw 'APP_VERSION not found in app\openremote_studio.py' }
$version = $match.Matches[0].Groups[1].Value

foreach ($part in 'launcher.exe', 'runtime') {
    if (-not (Test-Path -LiteralPath (Join-Path $base $part))) { throw "$base is incomplete: $part is missing" }
}

# Images named in the manifest are not in Git. Studio runs without them, but
# the features that install them do not work.
$factory  = Join-Path $app 'factory'
$manifest = Get-Content -Raw -LiteralPath (Join-Path $factory 'manifest.json') | ConvertFrom-Json
foreach ($image in $manifest.factoryImage, $manifest.sensorTestImage, $manifest.dockBootstrapImage) {
    if (-not (Test-Path -LiteralPath (Join-Path $factory $image))) {
        Write-Warning "app\factory\$image is missing. Do not publish this package - see BUILDING.md."
    }
}

$name    = "OpenRemote-Studio-$version-Windows"
$release = Join-Path $studio $version
$package = Join-Path $release $name
$zip     = "$package.zip"
if (Test-Path -LiteralPath $package) { Remove-Item -LiteralPath $package -Recurse -Force }
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
New-Item -ItemType Directory -Force -Path $package | Out-Null

Copy-Item -LiteralPath (Join-Path $base 'launcher.exe') -Destination (Join-Path $package "OpenRemote Studio $version.exe")
Copy-Item -LiteralPath (Join-Path $base 'runtime') -Destination $package -Recurse
Copy-Item -LiteralPath $app -Destination $package -Recurse
Get-ChildItem -LiteralPath $package -Recurse -Directory -Filter '__pycache__' | Remove-Item -Recurse -Force
$readme = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'packaging\windows\README.txt'.Replace('\', [IO.Path]::DirectorySeparatorChar)))
[IO.File]::WriteAllText((Join-Path $package 'README.txt'), $readme.Replace('{VERSION}', $version))

# Entries are added one by one because Windows PowerShell's Compress-Archive
# writes backslashes in the names, which other systems do not read as folders.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, 'Create')
try {
    foreach ($file in Get-ChildItem -LiteralPath $package -Recurse -File -Force) {
        $entry = $file.FullName.Substring($release.Length + 1).Replace('\', '/')
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry) | Out-Null
    }
}
finally { $archive.Dispose() }

Write-Host "PACKAGE OK: OpenRemote Studio $version" -ForegroundColor Green
Write-Host "Folder: $package"
Write-Host "Zip:    $zip"
