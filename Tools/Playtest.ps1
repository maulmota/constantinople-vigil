[CmdletBinding()]
param(
    [ValidateSet('Hall','Play','Campaign','Title','Fighters','UI','Hands','Logic','Crowd','View','Game','HandsPad','Drill','Lobby','Practice')]
    [string]$Mode='Play',
    [ValidateSet('Editor','Package','Installed')]
    [string]$Build='Editor',
    [string]$Engine='F:\UE_5.9',
    [string]$Label='',
    [string]$Hero='',
    [ValidateSet('mattock','crossbow','codex')][string]$Weapon,
    [ValidatePattern('^[a-z0-9_]{1,32}$')][string]$Drill='all',
    [switch]$Original,[switch]$Bellfounder,[switch]$Sounder,[switch]$Horologist,[switch]$Keeper,
    [ValidateSet('practice_post','guard_post','chain_warden','porphyry_empress','quadriga','echo','bellfounder','sounder','horologist','keeper')][string]$Target='practice_post',
    [ValidateSet('gilded','drowned','burning')][string]$State='gilded',
    [ValidateSet('low','medium','high','ultra')][string]$Quality='high',
    [ValidateSet('lamplight','dusk','midnight','eclipse')][string]$Difficulty='lamplight',
    [int]$Width=1920,[int]$Height=1080,[int]$Watch=1,[int]$Party=1,[int]$Seed=117,
    [string]$Shots='',[string]$Page='',[string]$Angle='hall',[string]$Extra='',
    [float]$Seconds=0,[switch]$Mute,[switch]$Clean,[switch]$Boss,[switch]$NoCaptures
)
# Run the same QA from source or from a staged Windows build without changing the desktop or a real profile.
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$Project=Join-Path $Root 'Vigil.uproject'
$Logs=Join-Path $Root 'Saved\BuildLogs'
if (!$Label) { $Label="$Build$Mode" }
if ($Label -notmatch '^[A-Za-z0-9_-]{1,52}$') { throw 'Use a short label containing only letters, digits, _ or -.' }
if ((Get-PSDrive -Name $Root.Substring(0,1)).Free -lt 10GB) {throw 'Not enough disk space to record a playtest.'}
[void][IO.Directory]::CreateDirectory($Logs)
$Log=Join-Path $Logs "$Label.log"
$ArgsList=@()
if ($Build -eq 'Editor') {
    $App=Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $ArgsList+=@($Project,'-game','-NoLiveCoding','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
} else {
    $ArgsList+="-UserDir=$Root\Saved\NativeQA"
    $Folder=if ($Build -eq 'Package') {'Saved\StagedBuilds\Windows'} else {'Playtest\Windows'}
    $App=Join-Path $Root "$Folder\Vigil\Binaries\Win64\Vigil.exe"
    if (!(Test-Path -LiteralPath $App)) {$App=Join-Path $Root "$Folder\Vigil\Binaries\Win64\Vigil-Win64-Shipping.exe"}
}
if (!(Test-Path -LiteralPath $App -PathType Leaf)) { throw "Missing game executable $App" }
$ArgsList+=@('-unattended','-nosplash','-NoP4','-NoCrashDialog','-stdout','-FullStdOutLogOutput',"-abslog=$Log",
    '-windowed',"-ResX=$Width","-ResY=$Height",'-VigilQA',"-VigilLabel=$Label","-VigilSeed=$Seed",
    "-VigilState=$State","-VigilDifficulty=$Difficulty","-VigilQuality=$Quality","-VigilWatch=$Watch","-VigilParty=$Party")
if ($Hero) { $ArgsList+="-VigilHero=$Hero" }
if ($Weapon) {
    $Owner=@{mattock='martim'; crossbow='toxotes'; codex='kandelaptes'}
    if ($Hero -and $Hero -ne $Owner[$Weapon]) {throw "The $Weapon belongs to $($Owner[$Weapon])."}
    if (!$Hero) {$ArgsList+="-VigilHero=$($Owner[$Weapon])"}
    $ArgsList+="-VigilWeapon=$Weapon"
}
$Marker='VIGIL_PROOF_COMPLETE'
if ($Mode -eq 'Logic') {
    $ArgsList+=@('-nullrhi','-VigilTests','-VigilBalance','-nosound')
    $Marker='VIGIL_TESTS_PASS'
} elseif ($Mode -ne 'Campaign') { $ArgsList+='-RenderOffscreen' }
if ($Mute) { $ArgsList+='-nosound' }
if ($Clean) { $ArgsList+='-VigilClean' }
if ($Original) {
    if ($Bellfounder -or $Sounder -or $Horologist -or $Keeper -or $Watch -gt 9 -or
        ($Hero -and $Hero -notin 'martim','toxotes','kandelaptes') -or $Mode -notin 'Play','Lobby','Campaign') {
        throw 'Use -Original with Campaign, Play or Lobby, Watch I to IX, the first three classes and no replacement bosses.'
    }
    $ArgsList+='-VigilOriginal'
}
if ($Boss) { $ArgsList+='-VigilBoss' }
if ($Bellfounder) { $ArgsList+='-VigilBellfounder' }
if ($Sounder) { $ArgsList+='-VigilSounder' }
if ($Horologist) { $ArgsList+='-VigilHorologist' }
if ($Keeper) { $ArgsList+='-VigilKeeper' }
$DefaultShots=''
$DefaultSeconds=6
switch ($Mode) {
    'Hall' { $ArgsList+=@('-VigilDemo=hall','-VigilClean'); $DefaultSeconds=19; $DefaultShots='2.5,5.5,8.5,11.5,14.5,17.5' }
    'View' { $ArgsList+=@("-VigilView=$Angle",'-VigilClean'); $DefaultShots='4.5' }
    'Campaign' {
        if ($Shots -or $Page -or $Boss) {throw 'Use Play for screenshots, the menu and individual boss encounters.'}
        $ArgsList+=@('-VigilPlay','-VigilAuto','-VigilExitAtResult','-nullrhi','-nosound','-benchmark','-FPS=60')
        if ($Extra -notmatch '(?:^| )-VigilRing=') { $ArgsList+='-VigilRing=13' }
        $DefaultSeconds=3600
    }
    'Play' { $ArgsList+=@('-VigilPlay','-VigilAuto','-VigilFXStats'); $DefaultSeconds=20; $DefaultShots='2,5,8,11,14,17' }
    'Crowd' { $ArgsList+=@('-VigilPlay','-VigilAuto','-VigilFXStats','-VigilCrowd'); $DefaultSeconds=15; $DefaultShots='3,6,9,12' }
    'Title' { $DefaultShots='4.5' }
    'Fighters' { if (!$Page) {$Page='fighters'}; $DefaultShots='4.5' }
    'Practice' {
        $ArgsList+=@("-VigilPractice=$Target",'-VigilAuto','-VigilFXStats')
        if ($Angle -like 'keeper_*') {
            if ($Target -ne 'keeper' -or $Angle -notin 'keeper_pair','keeper_smoke','keeper_walk','keeper_carry','keeper_drop','keeper_marker') {throw 'Invalid Keeper practice view.'}
            $ArgsList+="-VigilView=$Angle"
            if ($Angle -ne 'keeper_marker') { $ArgsList+='-VigilClean' }
        }
        $DefaultSeconds=15; $DefaultShots='1.5,3,5,7,10,12.5'
    }
    'Lobby' {
        $ArgsList+=@('-VigilHost','-VigilRelay=off','-MULTIHOME=127.0.0.1','-port=17785')
        $DefaultSeconds=7; $DefaultShots='4.5'
    }
    'Drill' {
        $ArgsList+=@("-VigilDrill=$Drill",'-VigilFXStats')
        $DefaultSeconds=126
        $DefaultShots='1.22,7.58,13.82,19.47,25.35,29.0,32.05,38.4,43.68,50.05,53.2,55.38,62.21,67.93,73.16,79.35,85.63,91.32,100.47,104.68,109.31,115.43,121.3,122.13,123.32'
        if ($Drill -eq 'armaments') {
            $DefaultSeconds=17.9
            $DefaultShots='1.17,1.43,2.49,4.25,4.51,7.15,7.49,7.71,7.98,8.38,10.25,13.22,13.47,13.74,14.42,16.24,16.50'
        } elseif ($Drill -eq 'chords') {
            $DefaultSeconds=12
            $DefaultShots='1.34,2.54,2.76,3.06,3.56,7.34,7.45,7.66,8.59,8.68,8.83'
        } elseif ($Drill -ne 'all') {
            $DefaultSeconds=5.85
            $DefaultShots='1.22,1.54,2.05,2.82,3.34,4.83,5.26'
        }
    }
    'Game' { $ArgsList+='-VigilPlay'; $DefaultSeconds=9; $DefaultShots='2,4,6,8' }
    'Hands' { $ArgsList+='-VigilHands'; $Marker='VIGIL_HANDS_PASS'; $DefaultSeconds=35 }
    'HandsPad' { $ArgsList+=@('-VigilHands','-VigilPad'); $Marker='VIGIL_HANDS_PASS'; $DefaultSeconds=35 }
    'UI' {
        $UIFixture=if (($Extra -split '\s+') -contains '-VigilUIRefit') {'UI_Refit_'} else {'UI_'}
        $UIFixture += [Guid]::NewGuid().ToString('N')
        $ArgsList+=@("-VigilUIReview=$Label","-VigilProfile=$UIFixture",'-VigilUIExit')
        $Marker='VIGIL_UI_REVIEW PASS'; $DefaultSeconds=180
    }
}
if ($Page) { $ArgsList+="-VigilPage=$Page" }
if ($Seconds -le 0) {$Seconds=$DefaultSeconds}
if (!$Shots) {$Shots=$DefaultShots}
if ($Shots -and !$NoCaptures) { $ArgsList+="-VigilShots=$Shots" }
if ($Mode -ne 'Logic') {$ArgsList+="-VigilSeconds=$($Seconds.ToString([Globalization.CultureInfo]::InvariantCulture))"}
if ($Extra) { $ArgsList+=($Extra -split ' ' | Where-Object {$_}) }
# Benchmark mode disables the audio device in FApp::CanEverRenderAudio.
# Keep playback in real time when validating what the player hears.
if ($ArgsList -contains '-VigilAudioProof') {
    if ($ArgsList -contains '-benchmark' -or $ArgsList -contains '-nosound') {
        throw 'A mix recording needs real-time playback. Remove -benchmark and -Mute. Use -muteaudio for silent capture.'
    }
    if ($ArgsList -notcontains '-muteaudio') { $ArgsList+='-muteaudio' }
}
$Stamp=Get-Date
Push-Location -LiteralPath $Root
try {
    Write-Host "Recording $Label at $Width x $Height. Log $Log"
    $Options=@{FilePath=$App; ArgumentList=($ArgsList | ForEach-Object {if ($_.Contains(' ')) {'"'+$_+'"'} else {$_}}); WorkingDirectory=(Split-Path $App); PassThru=$true; WindowStyle='Hidden'}
    $Run=Start-Process @Options
    $Limit=if ($Build -eq 'Editor') {1200} else {400}
    if (!$Run.WaitForExit([int](($Limit+$Seconds)*1000))) {
        $Run.Refresh()
        if (!$Run.HasExited) { $Run.Kill(); $Run.WaitForExit() }
        throw "Playtest timed out. See $Log"
    }
    if (!(Test-Path -LiteralPath $Log) -or (Get-Item -LiteralPath $Log).LastWriteTime -lt $Stamp.AddSeconds(-1)) {throw "No fresh runtime log at $Log"}
    $Failures=Select-String -LiteralPath $Log -Pattern 'Fatal error|Error:|Failed to compile Material|Ensure condition failed|VIGIL_(TESTS|HANDS)_FAIL|Assertion failed'
    if ($Failures) {$Failures | Select-Object -First 12 | ForEach-Object {Write-Host $_.Line}}
    Select-String -LiteralPath $Log -Pattern 'VIGIL_(READY|PROOF_COMPLETE|PHASE|TESTS_PASS|HANDS|RESULT|OPEN|NOTICE)|Vigil combat effects ready|Vigil actor.+loaded' | ForEach-Object {Write-Host $_.Line}
    if ($Mode -eq 'Campaign') {
        $Receipts=@(Select-String -LiteralPath $Log -Pattern 'VIGIL_RESULT (dawn|rang_out|fell) watch=\d+ xp=\d+ bank=\d+ lost=\d+ saved=1 disk=1 interrupted=0')
        if ($Receipts.Count -ne 1 -or !(Select-String -LiteralPath $Log -Pattern 'VIGIL_PHASE over watch=' -Quiet)) {
            throw "Campaign did not reach one recorded result. See $Log"
        }
    }
    if ($Run.ExitCode -ne 0) {throw "Run returned $($Run.ExitCode). See $Log"}
    if ($Failures) {throw "Runtime reported $($Failures.Count) errors. See $Log"}
    if ($ArgsList -contains '-VigilAudioProof' -and !(Select-String -LiteralPath $Log -Pattern 'VIGIL_AUDIO_PASS' -Quiet)) { throw "Missing audio report in $Log" }
    if ($Marker -and !(Select-String -LiteralPath $Log -Pattern $Marker -SimpleMatch -Quiet)) { throw "Missing $Marker in $Log" }
    if ($Bellfounder -and $Mode -in 'Play','Lobby','Game' -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'watch3=bellfounder' -Quiet)) {throw 'Alternate route missing.'}
    if ($Keeper -and $Mode -in 'Play','Lobby','Game' -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'watch12=keeper' -Quiet)) { throw 'Watch XII route missing.' }
    if ($Horologist -and $Mode -in 'Play','Lobby','Game' -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'watch9=horologist' -Quiet)) { throw 'Watch IX route missing.' }
    if ($Sounder -and $Mode -in 'Play','Lobby','Game' -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern 'watch6=sounder' -Quiet)) { throw 'Watch VI route missing.' }
    if ($Mode -eq 'Practice') {
        if (!(Select-String -LiteralPath $Log -Pattern "\bVIGIL_PRACTICE target=$Target\b" -Quiet)) {throw 'Rehearsal did not start.'}
        if (Select-String -LiteralPath $Log -SimpleMatch -Pattern 'VIGIL_RESULT' -Quiet) {throw 'Practice tried to settle a night.'}
        if ($Seconds -ge 12 -and $Target -eq 'guard_post') {
            if (!(Select-String -LiteralPath $Log -Pattern 'drill=post_sweep' -Quiet) -or
                !(Select-String -LiteralPath $Log -Pattern 'drill=post_overhead' -Quiet) -or
                !(Select-String -LiteralPath $Log -Pattern 'feedback=(perfect|guarded|dodge|clear) resolved=[1-9]' -Quiet)) {
                throw 'The guard drill did not register both tells and a successful defence.'
            }
        }
        if ($Seconds -ge 12 -and $Target -eq 'practice_post' -and !(Select-String -LiteralPath $Log -Pattern 'landed=[1-9]\d* damage=[1-9]' -Quiet)) {throw 'Missing post hit or damage.'}
    }
    if ($Build -eq 'Package') {
        # Tie each result to the exact staged game and cooked content.
        $Paks=Join-Path $Root "$Folder\Vigil\Content\Paks"
        $Inputs=@(Get-Item -LiteralPath $App)+@(Get-ChildItem -LiteralPath $Paks -File | Where-Object { $_.Extension -in '.pak','.ucas','.utoc' } | Sort-Object Name)
        $Checks=@($Inputs | ForEach-Object { "{0} {1} {2}" -f $_.Name,$_.Length,(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash })
        $Receipt=[ordered]@{ version=1; build=$Build; mode=$Mode; label=$Label; utc=[DateTime]::UtcNow.ToString('o'); marker=$Marker; files=$Checks }
        $Receipt | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $Logs "$Label.result.json") -Encoding UTF8
    }
    Write-Host "Playtest finished in $([int]((Get-Date)-$Stamp).TotalSeconds) s"
} finally {Pop-Location}
