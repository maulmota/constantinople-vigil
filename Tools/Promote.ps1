<#
.SYNOPSIS
Publish the staged Windows game after packaged tests, retaining the previous game until verification.
.DESCRIPTION
Only accepts results tied to this exact executable and each cooked container.
All moves stay inside this project's generated build directories. A modified,
unmarked, linked or in-use previous package is preserved, including user saves.
#>
[CmdletBinding()]
param([switch]$VerifyOnly)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0
$Root=(Get-Item -LiteralPath (Join-Path $PSScriptRoot '..')).FullName
if (!(Test-Path -LiteralPath (Join-Path $Root 'Vigil.uproject') -PathType Leaf)) {throw 'Wrong Unreal project folder.'}
$Stage=Join-Path $Root 'Saved\StagedBuilds\Windows'
$Live=Join-Path $Root 'Playtest\Windows'
$Retired=Join-Path $Root 'Playtest\Windows.Previous'
$Logs=Join-Path $Root 'Saved\BuildLogs'
$Index='Vigil-package.json'
$Comparer=[StringComparison]::OrdinalIgnoreCase
function Assert-VigilPath([string]$Path) {
    $Full=[IO.Path]::GetFullPath($Path)
    if (!$Full.StartsWith($Root+'\',$Comparer) -or $Full -notin @($Stage,$Live,$Retired)) {throw "Unknown package path $Full"}
    $Probe=$Full
    while ($Probe) {
        if (Test-Path -LiteralPath $Probe) {
            $Item=Get-Item -LiteralPath $Probe -Force
            if (!$Item.PSIsContainer -or ($Item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                ![string]::Equals($Item.FullName,$Probe,$Comparer)) { throw "Unsafe build path $Probe" }
        }
        $Probe=Split-Path -Parent $Probe
    }
}
function Get-VigilFiles([string]$Base) {
    Assert-VigilPath $Base
    $Pending=[Collections.Generic.Stack[string]]::new()
    $Pending.Push($Base)
    while ($Pending.Count -gt 0) {
        $Current=$Pending.Pop()
        foreach ($Item in (Get-ChildItem -LiteralPath $Current -Force)) {
            if (!$Item.FullName.StartsWith($Base+'\',$Comparer) -or ($Item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {throw "Unsafe entry $($Item.FullName)"}
            if ($Item.PSIsContainer) {
                if ($Item.Name -in 'Saved','SaveGames') {throw "Preserving runtime data in $($Item.FullName)"}
                $Pending.Push($Item.FullName)
            } elseif ($Item.FullName -ine (Join-Path $Base $Index)) { $Item }
        }
    }
}
function Get-VigilManifest([string]$Base) {
    $Files=@(Get-VigilFiles $Base | Sort-Object FullName)
    if (!$Files.Count) {throw "Empty package $Base"}
    foreach ($File in $Files) {
        $Name=$File.FullName.Substring($Base.Length+1)
        '{0} {1} {2}' -f $Name,$File.Length,(Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash
    }
}
function Assert-VigilOwned([string]$Base) {
    $Items=@(Get-VigilManifest $Base)
    $File=Join-Path $Base $Index
    if (!(Test-Path -LiteralPath $File -PathType Leaf)) {throw "Unmarked package preserved at $Base"}
    $Record=Get-Content -LiteralPath $File -Encoding UTF8 -Raw | ConvertFrom-Json
    if ($Record.product -ne 'VigilWin64' -or $Record.version -ne 1 -or !$Record.files.Count -or
        ($Items -join "\n") -cne ($Record.files -join "\n")) {throw "Package changed, preserved at $Base"}
}
function Assert-VigilIdle {
    foreach ($Process in (Get-Process -Name 'Vigil','Vigil-Win64-Shipping' -ErrorAction SilentlyContinue)) {
        if (!$Process.Path) {throw 'Cannot confirm that Vigil is closed.'}
        foreach ($Base in @($Stage,$Live,$Retired)) {
            if ($Process.Path.StartsWith($Base+'\',$Comparer)) {throw "Close the game before replacing it. $($Process.Path)"}
        }
    }
}
foreach ($Path in @($Stage,$Live,$Retired)) {Assert-VigilPath $Path}
Assert-VigilIdle
if (Test-Path -LiteralPath $Retired) { throw "Earlier package preserved at $Retired. Review before promoting again." }
$Previous=Test-Path -LiteralPath $Live
if ($Previous) {Assert-VigilOwned $Live}
$null=Get-VigilFiles $Stage
$Boot=Join-Path $Stage 'Vigil.exe'
if (!(Test-Path -LiteralPath $Boot -PathType Leaf)) {throw "No Windows bootstrap at $Boot"}
$Game=Join-Path $Stage 'Vigil\Binaries\Win64\Vigil.exe'
if (!(Test-Path -LiteralPath $Game -PathType Leaf)) {$Game=Join-Path $Stage 'Vigil\Binaries\Win64\Vigil-Win64-Shipping.exe'}
$Paks=Join-Path $Stage 'Vigil\Content\Paks'
$Containers=@(Get-ChildItem -LiteralPath $Paks -File | Where-Object { $_.Extension -in '.pak','.ucas','.utoc' } | Sort-Object Name)
foreach ($Ext in '.pak','.ucas','.utoc') {
    if (!($Containers | Where-Object {$_.Extension -eq $Ext -and $_.Length -gt 0})) {throw "Missing $Ext"}
}
$Inputs=@(Get-Item -LiteralPath $Game)+$Containers
$Checks=@($Inputs | ForEach-Object { "{0} {1} {2}" -f $_.Name,$_.Length,(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash })
$Pass=@{}
foreach ($File in (Get-ChildItem -LiteralPath $Logs -Filter '*.result.json' -File | Sort-Object LastWriteTimeUtc)) {
    $Result=Get-Content -Raw -Encoding UTF8 -LiteralPath $File.FullName | ConvertFrom-Json
    if ($Result.version -ne 1 -or $Result.build -ne 'Package' -or ($Checks -join "\n") -cne ($Result.files -join "\n")) {continue}
    if ($Result.label -notmatch '^[A-Za-z0-9_-]{1,52}$') {continue}
    $Log=Join-Path $Logs ($Result.label+'.log')
    if (!(Test-Path -LiteralPath $Log -PathType Leaf) -or !(Select-String -LiteralPath $Log -SimpleMatch -Pattern $Result.marker -Quiet)) {continue}
    $Pass[$Result.mode]=$Result.label
}
if (!(Test-Path -LiteralPath (Join-Path $Stage 'Engine\Build\InstalledProjectBuild.txt') -PathType Leaf)) {
    throw 'Missing the Unreal user-save marker. Stage the game again.'
}
foreach ($Mode in @('Logic','Play','Hands','HandsPad','UI','Practice')) {
    if (!$Pass.ContainsKey($Mode)) {throw "Run Tools\Playtest.ps1 -Build Package -Mode $Mode against these exact files first."}
}
Write-Host "Verified staged Windows game. Tests $($Pass.Values -join ', ')."
if ($VerifyOnly) {return}
foreach ($Name in 'CREDITS.md','Playing.md') {
    Copy-Item -LiteralPath (Join-Path $Root $Name) -Destination (Join-Path $Stage $Name) -Force
}
$Manifest=[ordered]@{ product='VigilWin64';version=1;utc=[DateTime]::UtcNow.ToString('o');tests=$Pass;files=@(Get-VigilManifest $Stage) }
$Manifest|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $Stage $Index) -Encoding UTF8
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $Live))
Assert-VigilIdle
foreach ($Path in @($Stage,$Live,$Retired)) {Assert-VigilPath $Path}
if ($Previous) { Move-Item -LiteralPath $Live -Destination $Retired }
try {
    Move-Item -LiteralPath $Stage -Destination $Live
    Assert-VigilOwned $Live
    & (Join-Path $PSScriptRoot 'Launch.ps1') -Check
} catch {
    if ((Test-Path -LiteralPath $Live) -and !(Test-Path -LiteralPath $Stage)) {
        Assert-VigilPath $Live
        Assert-VigilPath $Stage
        Move-Item -LiteralPath $Live -Destination $Stage
    }
    if ($Previous -and !(Test-Path -LiteralPath $Live)) {
        Assert-VigilPath $Retired
        Assert-VigilPath $Live
        Move-Item -LiteralPath $Retired -Destination $Live
    }
    throw
}
if ($Previous) {
    Assert-VigilIdle
    Assert-VigilOwned $Retired
    $Resolved=(Resolve-Path -LiteralPath $Retired).Path
    if (![string]::Equals($Resolved,(Join-Path $Root 'Playtest\Windows.Previous'),$Comparer)) {throw 'Old package changed paths, preserving it.'}
    Remove-Item -LiteralPath $Resolved -Force -Recurse
    Write-Host 'Removed the previous verified package.'
}
Write-Host "Installed $Live"
