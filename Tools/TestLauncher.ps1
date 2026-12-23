<#
.SYNOPSIS
Verify the installed Windows bootstrap with a local test save and a rejected import and a restart.
Use -Render for an offscreen capture of the reopened title.
#>
[CmdletBinding()]
param([switch]$Render)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0
$Project=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Directory=Join-Path $Project ('Saved\LauncherQA\'+[guid]::NewGuid().ToString('N').Substring(0,12))
[void][IO.Directory]::CreateDirectory($Directory)
$Fixture=Join-Path $Directory ('Browser '+[char]0x03a9+' v1.json')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Profile\browser-v1-full.json') -Destination $Fixture

function Invoke-LauncherTest([string]$TestFile,[string]$RunName,[switch]$ExpectInvalid) {
    # Read the actual command, including the import argument quoting, from the player launcher.
    . (Join-Path $PSScriptRoot 'Launch.ps1') -Check -Import $TestFile
    $Log=Join-Path $Directory "$RunName.log"
    $Options=$Arguments+@('-nosound','-unattended','-NoP4','-NoCrashDialog','-nosplash',
        '-benchmark','-FPS=60','-FORCELOGFLUSH',('-UserDir="'+$Directory+'"'),('-abslog="'+$Log+'"'))
    $Picture=$Render -and $RunName -eq 'Reopened'
    if ($Picture) {
        $Options+=@('-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-benchmarkseconds=5','-VigilLabel=Boot','-VigilShots=3')
    } else { $Options+=@('-nullrhi','-benchmarkseconds=1') }
    $Child=Start-Process -FilePath $Exe -WorkingDirectory $Package -ArgumentList $Options -PassThru -WindowStyle Hidden
    $Time=[Diagnostics.Stopwatch]::StartNew()
    do {
        if (Test-Path -LiteralPath $Log) {
            if (Select-String -LiteralPath $Log -Pattern 'Log file closed' -Quiet) {break}
        }
        Start-Sleep -Milliseconds 250
    } while ($Time.Elapsed.TotalSeconds -lt 90)
    if (!(Test-Path -LiteralPath $Log)) { throw "No bootstrap log at $Log" }
    if (!(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'VIGIL_READY hero=kandelaptes' -Quiet)) {throw "Wrong active fighter in $Log"}
    if (!(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'Log file closed' -Quiet)) {throw "Startup test did not finish normally. See $Log"}
    if (Select-String -LiteralPath $Log -Pattern ': Error:|Fatal error|Assertion failed|Ensure condition failed' -Quiet) {throw "Runtime error in $Log"}
    if ($Picture) {
        $PNG=Join-Path $Directory 'Saved\Proof\Boot\01-hub.png'
        if (!(Test-Path -LiteralPath $PNG -PathType Leaf) -or (Get-Item -LiteralPath $PNG).Length -lt 102400) {throw "No title image at $PNG"}
    }
    if ($ExpectInvalid) {
        if (!(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'The exported Vigil profile is invalid.' -Quiet)) {throw "Missing rejection in $Log"}
    } elseif ($TestFile -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'Fighters imported into a new save' -Quiet)) {throw "Missing import receipt in $Log"}
    Write-Host "PASS $RunName via Windows bootstrap, Petros active"
}
Invoke-LauncherTest -TestFile $Fixture -RunName 'Imported'
$Folder=Join-Path $Directory 'Saved\SaveGames'
$Preferred=(Get-Content -Encoding UTF8 -Raw -LiteralPath (Join-Path $Folder 'VigilPreferredSlot.txt')).Trim()
if ($Preferred -notmatch '^Browser_\d{8}_\d{6}_[0-9a-f]{6}$') {throw 'Invalid test preference'}
$Path=Join-Path $Folder "Vigil.$Preferred.json"
$Digest=(Get-FileHash -LiteralPath $Path).Hash
$Invalid=Join-Path $Directory 'Unreadable.json'
[IO.File]::WriteAllText($Invalid,'{"version":1,"roster":[]}')
$Initial=@(Get-ChildItem -LiteralPath $Folder -File | Sort-Object Name | ForEach-Object { $_.Name })
Invoke-LauncherTest -TestFile $Invalid -RunName 'Rejected' -ExpectInvalid
$After=@(Get-ChildItem -LiteralPath $Folder -File | Sort-Object Name | ForEach-Object { $_.Name })
if (($Initial -join '|') -cne ($After -join '|') -or
    (Get-Content -Encoding UTF8 -Raw -LiteralPath (Join-Path $Folder 'VigilPreferredSlot.txt')).Trim() -cne $Preferred) {
    throw 'Invalid import unexpectedly changed the save list or preferred slot'
}
Invoke-LauncherTest -TestFile '' -RunName 'Reopened'
if ((Get-FileHash -LiteralPath $Path).Hash -ne $Digest -or (Get-FileHash -LiteralPath "$Path.bak").Hash -ne $Digest) {throw 'Unexpected changes after restart'}
$OutputEncoding=[Text.UTF8Encoding]::new($false)
Get-Content -Raw -Encoding UTF8 -LiteralPath $Path | & (Join-Path $Project '..\Threejs\node_modules\node\bin\node.exe') (Join-Path $PSScriptRoot 'Profile\check-migration.mjs') --native
if ($LASTEXITCODE) {throw "Transfer check failed for $Path"}
Write-Host "VIGIL_LAUNCHER_PASS $Directory"
