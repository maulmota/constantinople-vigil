<#
.SYNOPSIS
Verify that shortcuts and the native executable agree on the save folder.
Run invalid-slot and recovery checks using only a unique test directory.
#>
[CmdletBinding()]
param(
    [ValidateSet('Package','Installed')][string]$Build='Package',
    [switch]$Render
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0
$Root=(Get-Item -LiteralPath (Join-Path $PSScriptRoot '..')).FullName
$Windows=if ($Build -eq 'Package') {Join-Path $Root 'Saved\StagedBuilds\Windows'} else {Join-Path $Root 'Playtest\Windows'}
$Exe=Join-Path $Windows 'Vigil.exe'
$Marker=Join-Path $Windows 'Engine\Build\InstalledProjectBuild.txt'
if (!(Test-Path -LiteralPath $Marker -PathType Leaf) -or !(Test-Path -LiteralPath $Exe -PathType Leaf)) {
    throw 'Need a staged or installed game with the standard Unreal installed-project marker.'
}
$Token=[guid]::NewGuid().ToString('N').Substring(0,12)
$QA=Join-Path $Root "Saved\SaveSafety\$Token"
$Folder=Join-Path $QA 'Saved\SaveGames'
[void][IO.Directory]::CreateDirectory($Folder)
$Base=@('-unattended','-NoP4','-NoCrashDialog','-nosplash','-nosound','-NoSaveConfig',
    '-benchmark','-FPS=60','-FORCELOGFLUSH')
$Isolated='-UserDir="'+$QA+'"'

function Invoke-SaveProbe([string]$Label,[string[]]$Options,[string]$Proof,[switch]$Negative) {
    $Log=Join-Path $QA "$Label.log"
    $AllArgs=$Base+$Options+@('-abslog="'+$Log+'"')
    $Launch=@{FilePath=$Exe;WorkingDirectory=$Windows;ArgumentList=$AllArgs;WindowStyle='Hidden';PassThru=$true}
    $Bootstrap=Start-Process @Launch
    $Watch=[Diagnostics.Stopwatch]::StartNew()
    do {
        if (Test-Path -LiteralPath $Log) {
            $Text=Get-Content -LiteralPath $Log -Raw -Encoding UTF8
            if ($Text -match 'Log file closed') {break}
        }
        Start-Sleep -Milliseconds 200
    } while ($Watch.Elapsed.TotalSeconds -lt 100)
    if (!(Test-Path -LiteralPath $Log)) {throw "Missing game log for $Label"}
    $Text=Get-Content -LiteralPath $Log -Raw -Encoding UTF8
    if ($Text -notmatch 'Log file closed' -or $Text -notmatch $Proof -or
        $Text -match 'Fatal error|Assertion failed|Ensure condition failed|LowLevelFatalError') {throw "Probe failed. See $Log"}
    if ($Negative) { $Text=$Text -replace '(?m)^.*VIGIL_QA_REFUSED.*$','' }
    if ($Text -match ': Error:') {throw "Unexpected error. See $Log"}
    Write-Host "PASS $Label"
    return $Text
}

# Nothing below the path-only exit point should initialise a player profile.
# The reserved slot keeps this probe harmless on a binary predating that exit.
$ReadOnly=@('-nullrhi','-VigilSaveRoot','-VigilQA',"-VigilProfile=QA_Path_$Token",'-benchmarkseconds=1')
$Roots=foreach ($Label in 'Direct','Launcher') {
    $Cmd=$ReadOnly
    if ($Label -eq 'Launcher') { $Cmd+=@('-SaveToUserDir') }
    $Log=Invoke-SaveProbe -Label $Label -Options $Cmd -Proof 'VIGIL_SAVE_ROOT '
    if ($Log -match 'VIGIL_(READY|OPEN|RESULT)') {throw 'A save path probe entered gameplay'}
    $Match=[regex]::Match($Log,'(?m)VIGIL_SAVE_ROOT ([^\r\n]+)')
    [IO.Path]::GetFullPath($Match.Groups[1].Value.Trim()).TrimEnd('\')
}
$Expected=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Vigil\Saved\SaveGames'
if ($Roots[0] -ne $Expected -or $Roots[1] -ne $Expected) {throw "Save roots disagree with $Expected. Observed $Roots"}
$Reject=Invoke-SaveProbe -Label 'RejectDefault' -Options @('-nullrhi',$Isolated,'-VigilQA','-VigilProfile=Default','-benchmarkseconds=1') -Proof 'VIGIL_QA_REFUSED' -Negative
if ($Reject -match 'VIGIL_READY' -or @(Get-ChildItem -LiteralPath $Folder -File).Count) {throw 'Named QA profile touched the test player slot'}

$File=Join-Path $Folder 'Vigil.Default.json'
$Backup="$File.bak"
[IO.File]::WriteAllText($File,'{broken 1')
[IO.File]::WriteAllText($Backup,'{broken 2')
$Digest=@((Get-FileHash -LiteralPath $File).Hash,(Get-FileHash -LiteralPath $Backup).Hash)
$ArgsBroken=@($Isolated,'-SaveToUserDir')
if ($Render) {
    $ArgsBroken+=@('-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-benchmarkseconds=5','-VigilLabel=Blocked','-VigilShots=3')
} else { $ArgsBroken+=@('-nullrhi','-benchmarkseconds=1') }
$Bad=Invoke-SaveProbe -Label 'Blocked' -Options $ArgsBroken -Proof 'VIGIL_PROFILE_UNAVAILABLE'
if ($Bad -match 'VIGIL_(READY|OPEN|RESULT)' -or $Digest[0] -ne (Get-FileHash -LiteralPath $File).Hash -or
    $Digest[1] -ne (Get-FileHash -LiteralPath $Backup).Hash) {throw 'Corruption handling changed a file or started play'}
if ($Render) {
    $PNG=Get-Item -LiteralPath (Join-Path $QA 'Saved\Proof\Blocked\01-hub.png')
    if ($PNG.Length -lt 50000) {throw 'Empty blocked title image'}
}
# A known valid native profile is generated in a distinct slot, then used to
# stand in for a valid backup without replacing the broken primary.
$Fixture=Join-Path $PSScriptRoot 'Profile\browser-v1-full.json'
$Seed=Invoke-SaveProbe -Label 'Seed' -Options @('-nullrhi',$Isolated,'-benchmarkseconds=1','-VigilProfile=Template',('-VigilImport="'+$Fixture+'"'),'-VigilImportSlot=Healthy') -Proof 'VIGIL_READY hero=kandelaptes'
$Generated=Join-Path $Folder 'Vigil.Healthy.json'
Copy-Item -LiteralPath $Generated -Destination $Backup -Force
$Recovered=Invoke-SaveProbe -Label 'RecoverBackup' -Options @('-nullrhi',$Isolated,'-benchmarkseconds=1','-VigilProfile=Default') -Proof 'VIGIL_READY hero=kandelaptes'
if ($Recovered -notmatch 'VIGIL_NOTICE Recovered' -or $Digest[0] -ne (Get-FileHash -LiteralPath $File).Hash -or
    (Get-FileHash -LiteralPath $Backup).Hash -ne (Get-FileHash -LiteralPath $Generated).Hash) {
    throw 'The intact backup did not recover safely'
}
Write-Host "VIGIL_SAVE_SAFETY_PASS $QA"
