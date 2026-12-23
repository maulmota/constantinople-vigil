[CmdletBinding()]
param([string]$Import='', [switch]$Check)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$Package=Join-Path $Root 'Playtest\Windows'
$Exe=Join-Path $Package 'Vigil.exe'
$Runtime=Join-Path $Package 'Vigil\Binaries\Win64'
$Paks=Join-Path $Package 'Vigil\Content\Paks'
if (!(Test-Path -LiteralPath $Exe -PathType Leaf) -or
    !(Get-ChildItem -LiteralPath $Runtime -File -Filter 'Vigil*.exe') -or
    !(Get-ChildItem -LiteralPath $Paks -File -Filter '*.ucas') -or
    !(Get-ChildItem -LiteralPath $Paks -File -Filter '*.utoc') -or
    !(Get-ChildItem -LiteralPath $Paks -File -Filter '*.pak')) {
    throw "No complete Windows package at $Package. See the build section of Builds\Unreal\README.md."
}
# Retain player profiles and graphics settings across Windows package updates.
$Arguments=@('-SaveToUserDir')
if ($Import) {
    $File=Get-Item -LiteralPath $Import -ErrorAction Stop
    if ($File.PSIsContainer -or $File.Extension -ine '.json' -or $File.Length -le 1 -or $File.Length -gt 8MB) {
        throw 'Drop a Vigil browser save exported as a JSON file smaller than 8 MB here.'
    }
    # Every import gets its own slot. The game validates all data and refuses overwrites.
    $Slot='Browser_'+(Get-Date -Format 'yyyyMMdd_HHmmss')+'_'+[guid]::NewGuid().ToString('N').Substring(0,6)
    $Arguments+=@(('-VigilImport="'+$File.FullName+'"'),"-VigilImportSlot=$Slot")
}
if ($Check) {
    Write-Host "Ready  $Exe"
    if ($Import) { Write-Host 'Import path accepted. Launch the game to verify and import the profile.' }
    return
}
$Launch=@{ FilePath=$Exe; WorkingDirectory=$Package }
if ($Arguments.Count) { $Launch.ArgumentList=$Arguments }
# The executable is the interactive game selected by the player.
Start-Process @Launch
