#requires -Version 5.1
[CmdletBinding()]
param([string]$Source = 'G:\PARAGON WORLD\Zone Artwork')
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
if (!(Test-Path -LiteralPath (Join-Path $project 'ParagonWorld.uproject'))) { throw 'Run the installer from the project Tools folder.' }
$target = Join-Path $project 'Content\PW\UI\LoadingScreens\PNG'
$files = @(
    @('T_Zone_City.png', 'T_Zone_City.png'),
    @('01-Neo-Meridian.png', 'T_Zone_NeoMeridian.png'),
    @('02-Aeternum.png', 'T_Zone_Aeternum.png'),
    @('03-Kemet.png', 'T_Zone_Kemet.png'),
    @('04-Vespera.png', 'T_Zone_Vespera.png'),
    @('05-Xenolith.png', 'T_Zone_Xenolith.png'),
    @('06-Avalon.png', 'T_Zone_Avalon.png'),
    @('07-Shinrai.png', 'T_Zone_Shinrai.png'),
    @('08-Frostfall.png', 'T_Zone_Frostfall.png'),
    @('09-New-Atlantis.png', 'T_Zone_NewAtlantis.png'),
    @('10-The-Fracture.png', 'T_Zone_TheFracture.png'),
    @('T_Zone_KestrelJunction.png', 'T_Zone_KestrelJunction.png')
)
$null = New-Item -Path $target -ItemType Directory -Force
foreach ($pair in $files) {
    $dest = Join-Path $target $pair[0]
    $inputFile = Join-Path $Source $pair[0]
    if (!(Test-Path -LiteralPath $inputFile -PathType Leaf)) { $inputFile = Join-Path $Source $pair[1] }
    if (Test-Path -LiteralPath $dest) {
        Write-Host "Keeping $dest"
    } elseif (Test-Path -LiteralPath $inputFile -PathType Leaf) {
        [System.IO.File]::Copy($inputFile, $dest, $false)
        Write-Host "Installed $dest"
    } else {
        Write-Warning "Missing $($pair[0]). Imported texture or text will be used."
    }
}
