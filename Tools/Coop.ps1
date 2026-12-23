<#
.SYNOPSIS
Runs a loopback Vigil host and one to three real clients with isolated QA saves.
.EXAMPLE
.\Tools\Coop.ps1 -Build Package -Party 2
.EXAMPLE
.\Tools\Coop.ps1 -Build Editor -Party 4 -Relay -Drop -Full
.EXAMPLE
.\Tools\Coop.ps1 -Build Package -Party 2 -Full -Ending HostLoss -Relay
.EXAMPLE
.\Tools\Coop.ps1 -Full -Watch 3 -Boss -Bellfounder -CheckEffects
.DESCRIPTION
-Relay starts the local five-letter room service. -Drop interrupts the first
guest's room connection at -DropAt seconds. -Full normally requires the selected
Watch (default 1) banked by everyone. -Boss starts on the boss wave (default Watch 3).
-Bellfounder selects the alternate Watch 3 boss on the host.
-Sounder selects the alternate Watch 6 boss independently.
-Horologist selects the alternate Watch 9 boss.
-Keeper selects the alternate Watch 12 boss.
-Original plays the nine-Watch route with the first three classes. Four seats
repeat Martim. Use -Refits with -Original to check the class weapons return
for that session without a change to the selected equipment in the profile.
-RingAfter selects a later settlement Watch for a full ordinary run.
-Refits equips available alternate weapons and verifies all replicas.
-SecondCompany uses the other three classes with an Alchemist, singer, sabre and spear.
-Signatures starts on Watch III, selects each fighter's own blessing through ordinary
decisions, and requires all players to bank on Watch IV with every blessing replicated.
-ExpectFallen names the exact comma-separated fighters expected to die on the
final Watch in a mixed-outcome proof. Each must have zero bank, a matching loss,
a death animation and a single uninterrupted receipt. All other players must bank.
-Ending HostLoss, HostLeave, RelayLoss or GuestLeave requires -Full and plays
through Watch 1 into Watch 2 wave 1. RelayLoss starts a local relay automatically.
HostLoss and RelayLoss stop only the indicated child. HostLeave and GuestLeave
ask just the host or first guest to leave via the hub after 120 ticks of combat.
These proofs finish once the expected saves and any continuing host are verified.
-DropDuringWave verifies that combat had begun at disconnect.
-CheckEffects requires a full game with equal hit, death and event counts on
every endpoint. Leave this off when testing a long manual outage.
-PktLag and -PktLoss use Unreal's outgoing network emulation on both ends of
a direct test. The harness requires confirmation in every engine log.
-Seconds is the play budget after the waiting room (20, 95 for -Full, 150 for endings).
-VerifyRun rechecks the retained logs of a normal run with the same options.
It launches no processes and never changes the original evidence.
-StartAfter is the host's waiting time in seconds (default 8 packaged, 22 editor).
-Timeout is a wall-clock limit for the entire run, including startup and exit.
Logs remain under Saved\BuildLogs\Coop. The runner never starts a build.
#>
[CmdletBinding()]
param(
    [ValidateSet('Package','Editor','Installed')][string]$Build='Package',
    [ValidateRange(2,4)][int]$Party=2,
    [switch]$Relay,[switch]$Drop,[switch]$Full,
    [ValidateRange(1,1200)][int]$DropAt=7,
    [switch]$DropDuringWave,
    [switch]$CheckEffects,[switch]$Signatures,[switch]$SecondCompany,
    [ValidatePattern('^Coop_[0-9]{6}_[0-9]{6}_[a-f0-9]{8}$')][string]$VerifyRun,
    [ValidatePattern('^[a-z]+(,[a-z]+)*$')][string]$ExpectFallen,
    [ValidateRange(0,500)][int]$PktLag=0,
    [ValidateRange(0,30)][int]$PktLoss=0,
    [string]$Engine='F:\UE_5.9',
    [ValidateRange(0,1200)][int]$Seconds=0,
    [ValidateRange(0,180)][int]$StartAfter=0,
    [ValidateRange(0,3600)][int]$Timeout=0,
    [ValidateSet('Normal','HostLoss','HostLeave','RelayLoss','GuestLeave')][string]$Ending='Normal',
    [ValidateRange(1,12)][int]$Watch=1,
    [switch]$Original,[ValidateRange(1,12)][int]$RingAfter,
    [switch]$Boss,[switch]$Bellfounder,[switch]$Sounder,[switch]$Horologist,[switch]$Keeper,[switch]$Refits
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0

function Get-CoopLog([string]$Path) {
    if (![IO.File]::Exists($Path)) { return '' }
    # The game keeps its log open for writes throughout the session.
    $Stream=[IO.File]::Open($Path, 'Open', 'Read', [IO.FileShare]::ReadWrite)
    try {
        $Reader=[IO.StreamReader]::new($Stream)
        try { return $Reader.ReadToEnd() } finally { $Reader.Dispose() }
    } finally { $Stream.Dispose() }
}

function Start-CoopProcess([string]$App,[string[]]$Options,[string]$OutputPath='') {
    $Launch=@{
        FilePath=$App
        WorkingDirectory=(Split-Path -Parent $App)
        ArgumentList=$Options
        WindowStyle='Hidden'
        PassThru=$true
    }
    if ($OutputPath) {
        $Launch.RedirectStandardOutput=$OutputPath
        $Launch.RedirectStandardError="$OutputPath.err"
    }
    $Child=Start-Process @Launch
    $Owned.Add($Child)
    # Keep a handle to this exact process, including after exit on Windows PowerShell.
    $null=$Child.Handle
    return $Child
}

function Wait-CoopMarker([string]$Path,[string]$Pattern,[int]$Limit,[string]$Stage) {
    $End=[Math]::Min([double]$Timeout,$Clock.Elapsed.TotalSeconds+$Limit)
    do {
        foreach ($Child in $Owned) {
            if ($Child.HasExited) { throw "Process $($Child.Id) exited with code $($Child.ExitCode) waiting for $Stage. See $LogRoot" }
        }
        # Windows may still be opening or rotating the log on the first poll.
        try { $Text=Get-CoopLog $Path } catch [IO.IOException] { $Text='' }
        $Found=[regex]::Match($Text,$Pattern)
        if ($Found.Success) { return $Found }
        Start-Sleep -Milliseconds 250
    } while ($Clock.Elapsed.TotalSeconds -lt $End)
    throw "Timed out waiting for $Stage. See $Path"
}

function Start-CoopPlayer([int]$Index,[string]$Address) {
    $Seat=if ($Index) { "Guest$Index" } else { 'Host' }
    $Label=$RunName + "_$Seat"
    $Slot="QA_$Label"
    if ($Slot -cnotmatch '^QA_[A-Za-z0-9_-]{1,45}$') { throw "Invalid reserved QA slot for $Seat." }
    $Log=Join-Path $LogRoot "$Seat.log"
    $Hero=$Roster[$Index]
    # Give guests time to finish their own proofs before the host closes the session.
    $Lifetime=$Seconds+$StartAfter
    $Options=$Common + @("-VigilHero=$Hero","-VigilLabel=$Label","-VigilProfile=$Slot",('-abslog="'+$Log+'"'))
    if ($Refits -and $RefitSet[$Hero] -ne 'base') { $Options+="-VigilWeapon=$($RefitSet[$Hero])" }
    if ($Build -ne 'Editor') { $Options+=('-UserDir="'+$Root+'\Saved\NativeCoop\'+$Seat+'"') }
    if (!$Index) {
        $Options+=@('-VigilHost',"-port=$Port","-VigilStartAfter=$StartAfter")
        if ($Watch -ne 1) { $Options+="-VigilWatch=$Watch" }
        if ($Original) { $Options+='-VigilOriginal' }
        if ($Boss) { $Options+='-VigilBoss' }
        if ($Bellfounder) { $Options+='-VigilBellfounder' }
        if ($Sounder) { $Options+='-VigilSounder' }
        if ($Horologist) { $Options+='-VigilHorologist' }
        if ($Keeper) { $Options+='-VigilKeeper' }
        $Lifetime+=$StartAfter+5
    } else {
        $Options+="-VigilJoin=$Address"
        if ($Drop -and $Index -eq 1) { $Options+="-VigilDropAt=$DropAt" }
    }
    if ($Index -eq $LeaveIndex) { $Options+='-VigilLeaveWatch=2' }
    $Options+="-VigilSeconds=$Lifetime"
    $Child=Start-CoopProcess $Game $Options
    Write-Host "$Seat $Hero (PID $($Child.Id)) $Log"
    return [pscustomobject]@{Name=$Seat; Hero=$Hero; Label=$Label; Log=$Log; Process=$Child}
}

function ConvertFrom-CoopSample([string]$Row) {
    $Frame=@{}
    foreach ($Part in [regex]::Matches($Row,'\b(\w+)=(\S+)')) { $Frame[$Part.Groups[1].Value]=$Part.Groups[2].Value }
    return $Frame
}

function Get-CoopLastSample([string]$Text) {
    $Row=[regex]::Match($Text,'\bVIGIL_SAMPLE [^\r\n]+(?=\r?\n)','RightToLeft')
    return ConvertFrom-CoopSample $Row.Value
}

function Wait-CoopEnding($Players) {
    $Wave=Wait-CoopMarker $Players[0].Log "\bVIGIL_PHASE wave watch=2 wave=1 party=$Party tick=(\d+)\b" ($Seconds+$StartAfter) 'Watch 2 wave 1'
    $Gate=[pscustomobject]@{ WaveTick=[int]$Wave.Groups[1].Value; Frames=@(); Offsets=@() }
    $End=[Math]::Min([double]$Timeout,$Clock.Elapsed.TotalSeconds+10)
    # Use the latest complete sample on every endpoint. A stale sample from an
    # earlier wave, the host alone, or a player who has already settled cannot arm a loss.
    do {
        $Gate.Frames=@()
        $Gate.Offsets=@()
        foreach ($Player in $Players) {
            $Text=Get-CoopLog $Player.Log
            if ($Text -match '\bVIGIL_(RESULT|PROOF_COMPLETE|QA_LEAVE|LEAVE|ROOM_SUSPEND)\b') {
                throw "Premature exit or payout before all players had Watch 2 loot. See $($Player.Log)"
            }
            if (!$Gate.Frames.Count -and $Text.IndexOf('VIGIL_PHASE ',$Wave.Index+$Wave.Length,[StringComparison]::Ordinal) -ge 0) {
                throw "Host left Watch 2 wave 1 before everyone was ready. See $($Player.Log)"
            }
            $Frame=Get-CoopLastSample $Text
            if ($Frame['phase'] -ne 'wave' -or $Frame['W'] -ne '2' -or $Frame['wave'] -ne '1' -or
                [int]$Frame['party'] -ne $Party -or [int]$Frame['enemies'] -lt 1 -or
                $Frame['hero'] -ne $Player.Hero -or [int]$Frame['id'] -lt 1 -or
                ($Gate.Frames.Count -and [int]$Frame['net'] -lt 1) -or
                [int]$Frame['xp'] -lt 240 -or [int]$Frame['coins'] -lt 139) { break }
            $Gate.Frames+=$Frame
            $Gate.Offsets+=$Text.Length
        }
        foreach ($Child in $Owned) {
            if ($Child.HasExited) { throw "Test PID $($Child.Id) exited before $Ending. See $LogRoot" }
        }
        if ($Clock.Elapsed.TotalSeconds -ge $End) {
            throw "Expected Watch 2 wave 1, xp>=240 and coins>=139 from everyone. See $LogRoot"
        }
        if ($Gate.Frames.Count -eq $Party) { break }
        Start-Sleep -Milliseconds 100
    } while ($true)

    $Target=$null
    if ($Ending -eq 'HostLoss') { $Target=$Players[0].Process }
    if ($Ending -eq 'RelayLoss') { $Target=$RoomProcess }
    if ($LeaveIndex -lt 0) {
        # Only the exact handle retained by Start-CoopProcess may be interrupted.
        if (!$Target -or !$Owned.Contains($Target) -or $Target.HasExited) { throw "Missing live $Ending target." }
        $Target.Kill()
        if (!$Target.WaitForExit(5000)) { throw "Could not stop $Ending test PID $($Target.Id)." }
        Write-Host "$Ending stopped test PID $($Target.Id) at Watch 2 wave 1."
    } else {
        Write-Host "$Ending waiting for $($Players[$LeaveIndex].Name) to leave via the hub."
    }

    # The room service allows 20 seconds for reconnection. Keep survivors alive
    # through settlement and a short post-travel interval to catch repeat payouts.
    $End=[Math]::Min([double]$Timeout,$Clock.Elapsed.TotalSeconds+60)
    $ReadyAt=$null
    do {
        foreach ($Child in $Owned) {
            if (![object]::ReferenceEquals($Child,$Target) -and $Child.HasExited) { throw "Unexpected exit of test PID $($Child.Id) during $Ending. See $LogRoot" }
        }
        $Pending=@()
        for ($i=0; $i -lt $Party; ++$i) {
            if ([object]::ReferenceEquals($Players[$i].Process,$Target)) { continue }
            $Text=Get-CoopLog $Players[$i].Log
            if ($Text -match '\bVIGIL_PROOF_COMPLETE\b') { throw "$($Players[$i].Name) reached auto-exit during $Ending. Increase -Seconds." }
            if ($Ending -eq 'GuestLeave' -and $i -ne $LeaveIndex) {
                if ($Text -match '\bVIGIL_RESULT\b') { throw "$($Players[$i].Name) settled when only Guest1 left. See $LogRoot" }
                if (!$i -and $Text -notmatch '\bVIGIL_LEAVE id=') { $Pending+='host removal of Guest1' }
            } elseif ($Text -notmatch '\bVIGIL_RESULT\b') { $Pending+=$Players[$i].Name }
        }
        if (!$Pending.Count) {
            if ($null -eq $ReadyAt) { $ReadyAt=$Clock.Elapsed.TotalSeconds+2 }
            if ($Clock.Elapsed.TotalSeconds -ge $ReadyAt) { return $Gate }
        }
        Start-Sleep -Milliseconds 200
    } while ($Clock.Elapsed.TotalSeconds -lt $End)
    throw "Timed out during $Ending waiting for $($Pending -join ', ') and post-travel checks. See $LogRoot"
}

function Test-CoopEndingResult([int]$Index,[string]$Text,[string]$Path,$Gate) {
    $Before=$Gate.Frames[$Index]
    $After=$Text.Substring($Gate.Offsets[$Index])
    $Leaves=[regex]::Matches($Text,'\bVIGIL_QA_LEAVE\b[^\r\n]*')
    $Results=[regex]::Matches($Text,'\bVIGIL_RESULT\b[^\r\n]*')
    $Leaving=$Index -eq $LeaveIndex
    if ($Leaving) {
        if ($Leaves.Count -ne 1 -or $Leaves[0].Value -notmatch '^VIGIL_QA_LEAVE watch=2 wave=1 tick=(\d+)\b') {
            throw "Expected one deliberate Watch 2 hub exit in $Path"
        }
        # The host logs the phase on broadcast. Allow for frame batching and guest interpolation.
        $Age=[int]$Matches[1]-$Gate.WaveTick
        if ($Age -lt 90 -or $Age -gt 180 -or $Leaves[0].Index -lt $Gate.Offsets[$Index] -or
            $Results.Count -ne 1 -or $Results[0].Index -le $Leaves[0].Index) {
            throw "Expected one payment after a hub exit near wave tick 120 in $Path (age=$Age)"
        }
    } elseif ($Leaves.Count) { throw "Unexpected deliberate hub exit in $Path" }
    if (!$Index -and $Ending -eq 'HostLoss') {
        if ($Results.Count) { throw "Interrupted host settled before being stopped in $Path" }
        return 'host stopped'
    }
    if (!$Leaving -and $Ending -eq 'GuestLeave') {
        if ($Results.Count) { throw "Unexpected payout for a continuing fighter in $Path" }
        if (!$Index) {
            $Left=[regex]::Matches($After,'\bVIGIL_LEAVE id=(\d+) party=(\d+)\b')
            if ($Left.Count -ne 1 -or [int]$Left[0].Groups[1].Value -ne [int]$Gate.Frames[$LeaveIndex]['id'] -or
                [int]$Left[0].Groups[2].Value -ne $Party-1) { throw "Host did not remove only Guest1 in $Path" }
            $After=$After.Substring($Left[0].Index+$Left[0].Length)
        }
        $Current=Get-CoopLastSample $After
        if ($Current['phase'] -ne 'wave' -or $Current['W'] -ne '2' -or [int]$Current['party'] -ne $Party-1 -or
            [int]$Current['tick'] -le [int]$Before['tick'] -or $Current['id'] -ne $Before['id'] -or
            ($Index -and [int]$Current['net'] -le [int]$Before['net'])) {
            throw "No continuing Watch 2 combat after Guest1 left in $Path"
        }
        return 'continuing'
    }
    if ($Results.Count -ne 1 -or $Results[0].Index -lt $Gate.Offsets[$Index] -or
        $Results[0].Value -notmatch '^VIGIL_RESULT (rang_out|fell) watch=2 xp=([1-9]\d*) bank=(\d+) lost=(\d+) saved=1 disk=1\b') {
        throw "Expected exactly one saved Watch 2 result with disk=1 in $Path"
    }
    $Outcome=$Matches[1]
    $XP=[int]$Matches[2]
    $Bank=[int]$Matches[3]
    $Lost=[int]$Matches[4]
    if ($Results[0].Value -match '\binterrupted=(\d+)\b' -and
        (($Leaving -and $Matches[1] -ne '0') -or ($Ending -in 'HostLoss','RelayLoss' -and $Matches[1] -ne '1'))) {
        throw "Wrong interruption classification for $Ending in $Path"
    }
    if ($XP -lt [int]$Before['xp'] -or
        ($Leaving -and ($Outcome -ne 'fell' -or $Bank -ne 0 -or $Lost -lt [int]$Before['coins'])) -or
        (!$Leaving -and ($Outcome -ne 'rang_out' -or $Lost -ne 0 -or $Bank -lt [int]$Before['coins']))) {
        throw "Wrong $Ending reward in $Path. Earned xp=$($Before['xp']) coins=$($Before['coins']). Got $($Results[0].Value)"
    }
    return $Results[0].Value
}

function Test-CoopProof($Players,[string[]]$Logs,[bool]$ViaRoom,[bool]$Reconnect,[bool]$Settle,$Gate=$null) {
    $Count=$Players.Count
    $HostLog=$Logs[0]
    $Joins=[regex]::Matches($HostLog,'\bVIGIL_JOIN id=(\d+) hero=(\w+) party=(\d+)\b')
    $FirstWave=if ($Boss) {2} else {1}
    if ($Joins.Count -ne $Count-1 -or $HostLog -notmatch "\bVIGIL_PHASE wave watch=$Watch wave=$FirstWave party=$Count\b") {
        throw "Expected $($Count-1) host joins and all $Count fighters in Watch $Watch wave $FirstWave. See $($Players[0].Log)"
    }
    if ($Original -and $HostLog -notmatch '\bVIGIL_OPEN online=1 [^\r\n]*\bwatch3=chain_warden watch6=chain_warden watch9=chain_warden watch12=none format=original\b') {
        throw "Host did not open the original route. See $($Players[0].Log)"
    }
    if ($Bellfounder -and $HostLog -notmatch '\bVIGIL_OPEN online=1 [^\r\n]*\bwatch3=bellfounder\b') {
        throw "Host did not open the Bellfounder route. See $($Players[0].Log)"
    }
    if ($Keeper -and $HostLog -notmatch '\bVIGIL_OPEN online=1 [^\r\n]*\bwatch12=keeper\b') {
        throw "Host did not open the Keeper route. See $($Players[0].Log)"
    }
    if ($Horologist -and $HostLog -notmatch '\bVIGIL_OPEN online=1 [^\r\n]*\bwatch9=horologist\b') {
        throw "Host did not open the Horologist route. See $($Players[0].Log)"
    }
    if ($Sounder -and $HostLog -notmatch '\bVIGIL_OPEN online=1 [^\r\n]*\bwatch6=sounder\b') {
        throw "Host did not open the Sounder route. See $($Players[0].Log)"
    }
    if ($Forced -and !$Gate) { throw "Missing $Ending eligibility evidence." }
    if ($Boss -and $HostLog -match "\bVIGIL_PHASE wave watch=$Watch wave=1\b") {
        throw "Host did not skip to the boss wave. See $($Players[0].Log)"
    }
    $Joined=@{}
    foreach ($Join in $Joins) {
        $Joined.Add($Join.Groups[2].Value,[int]$Join.Groups[1].Value)
    }
    $Seen=@{}
    $Summary=@()
    $Expected=''
    $ResumeAt=-1
    if ($Reconnect) {
        # Guest process order need not match relay seat order. Both ends must
        # report the same seat leaving and returning, in that order.
        $Cycle='\bVIGIL_ROOM_SUSPEND seat=([1-3])\b[\s\S]*?\bVIGIL_ROOM_RESUME seat=\1\b'
        $GuestCycle=[regex]::Match($Logs[1],$Cycle)
        $HostCycle=[regex]::Match($HostLog,$Cycle)
        if (!$GuestCycle.Success -or !$HostCycle.Success -or $GuestCycle.Groups[1].Value -ne $HostCycle.Groups[1].Value) {
            throw 'Missing matching suspend and resume events on the host and first guest.'
        }
        $ResumeAt=$GuestCycle.Index+$GuestCycle.Length
    }

    for ($i=0; $i -lt $Count; ++$i) {
        $Player=$Players[$i]
        $Text=$Logs[$i]
        $Path=$Player.Log
        $Hero=$Player.Hero
        foreach ($ErrorLine in [regex]::Matches($Text,'(?im)^[^\r\n]*(?:Fatal error|: Error:|Assertion failed|Ensure condition failed|reward could not be saved)[^\r\n]*')) {
            # Unreal logs an expected direct disconnect at Error severity.
            if ($Forced -and !$ViaRoom -and $ErrorLine.Index -ge $Gate.Offsets[$i] -and
                (($i -and $Ending -in 'HostLoss','HostLeave') -or (!$i -and $Ending -eq 'GuestLeave')) -and
                $ErrorLine.Value -match '\bLogNet: Error: UEngine::BroadcastNetworkFailure: FailureType = Connection(Lost|Timeout),') { continue }
            # A clean host travel also sends a failure control packet. Only
            # accept this exact notice on joined guests after the exit gate.
            # Test-CoopEndingResult still requires a single paid receipt.
            if ($Forced -and !$ViaRoom -and $i -and $Ending -eq 'HostLeave' -and
                $ErrorLine.Index -ge $Gate.Offsets[$i] -and
                $ErrorLine.Value -match '\bLogNet: Error: UEngine::BroadcastNetworkFailure: FailureType = FailureReceived, ErrorString = Host closed the connection\., Driver = ') { continue }
            throw "$Path reported $($ErrorLine.Value)"
        }
        if ($PktLag -and $Text -notmatch "LogNet: [^\r\n]*PktLag set to $PktLag\b") { throw "Requested lag not active in $Path" }
        if ($PktLoss -and $Text -notmatch "LogNet: [^\r\n]*PktLoss set to $PktLoss\b") { throw "Requested loss not active in $Path" }
        if ($Forced) {
            if ($Text -match '\bVIGIL_PROOF_COMPLETE\b') { throw "Unexpected auto-exit during $Ending in $Path" }
        } elseif ($Text -notmatch "\bVIGIL_PROOF_COMPLETE $($Player.Label)\b") { throw "Missing completion marker in $Path" }
        if ($i -and !$ViaRoom -and $Text -notmatch '\bVIGIL_ENTER sent [1-9]\d* bytes') { throw "No client join packet in $Path" }

        $Id=0
        $First=$null
        $Last=$null
        $Action=''
        $BeforeDrop=$null
        $Final=$null
        $WithCards=$null
        foreach ($Row in [regex]::Matches($Text,'\bVIGIL_SAMPLE [^\r\n]+')) {
            $Frame=ConvertFrom-CoopSample $Row.Value
            if ($Frame['phase'] -eq 'hub' -or ($i -and ![int]$Frame['net'])) { continue }
            if ($Frame['hero'] -ne $Hero -or [int]$Frame['id'] -lt 1) { throw "Wrong active fighter in $Path at $($Row.Value)" }
            if (!$Id) { $Id=[int]$Frame['id'] }
            if ([int]$Frame['id'] -ne $Id) { throw "Fighter ID changed in $Path" }
            if ($Reconnect -and $i -eq 1 -and $Row.Index -lt $ResumeAt) {
                if ($Row.Index -lt $GuestCycle.Index) { $BeforeDrop=$Frame }
                continue
            }
            # After the reward screen, individual guests can close before the host.
            # Check the last intact roster both in combat and at settlement.
            if ($Signatures -and $Frame['phase'] -eq 'wave' -and [int]$Frame['W'] -eq 4 -and
                [int]$Frame['party'] -eq $Count -and [int]$Frame['enemies'] -gt 0) { $WithCards=$Frame }
            if ($Frame['phase'] -eq 'over' -and ((!$Signatures -and !$Fallen.Count) -or [int]$Frame['party'] -eq $Count)) { $Final=$Frame }
            if ($Frame['phase'] -ne 'wave' -or [int]$Frame['W'] -ne $Watch -or [int]$Frame['party'] -ne $Count -or [int]$Frame['enemies'] -lt 1) { continue }
            if ($Original) {
                if ($Frame['format'] -ne 'original' -or $Frame['watch6'] -ne 'chain_warden' -or
                    $Frame['watch9'] -ne 'chain_warden' -or $Frame['watch12'] -ne 'none') {
                    throw "Wrong campaign in $Path at $($Row.Value)"
                }
                foreach ($Member in $Players) {
                    $Actor=if ($Member.Name -eq 'Host') { if ($i) {[int]$Summary[0].id} else {$Id} } else { [int]$Joined[$Member.Hero] }
                    if ($Actor -le 0 -or $Frame["kit$Actor"] -cne ($Member.Hero+'_base')) {
                        throw "Wrong borrowed weapon in $Path for $($Member.Name) at $($Row.Value)"
                    }
                }
            } elseif ($Refits) {
                foreach ($Member in $Players) {
                    $Kit=$Member.Hero+'_'+$RefitSet[$Member.Hero]
                    if ($Frame.Values -cnotcontains $Kit) {throw "Missing equipped $Kit in $Path at $($Row.Value)"}
                }
            }
            if ($Keeper -and $Frame['watch12'] -ne 'keeper') { throw "Keeper route missing from combat in $Path" }
            if ($Horologist -and $Frame['watch9'] -ne 'horologist') { throw "Horologist route missing from combat in $Path" }
            if ($Sounder -and $Frame['watch6'] -ne 'sounder') { throw "Sounder route missing from combat in $Path" }
            if ($Bellfounder -and $Frame['watch3'] -ne 'bellfounder') { throw "Bellfounder route missing from combat in $Path" }
            # Hit counts describe the whole scene. A guest also needs evidence
            # of its own input reaching the host. Predicted actions cannot acknowledge input.
            if (!$Action -and $Frame['action'] -and $Frame['action'] -notmatch '^(none|idle|locomotion|hit.*|guard_break|staggered|petrified|down|death|spawn)$') {
                $Action=$Frame['action']
            }
            if (!$First) { $First=$Frame }
            $Last=$Frame
        }
        if (!$Last -or [int]$Last['tick'] -le [int]$First['tick'] -or [int]$Last['hits'] -lt 1) {
            throw "No advancing full-party combat with hits in $Path"
        }
        if ($Seen.ContainsKey($Id)) { throw "Duplicate fighter ID $Id in $Path" }
        $Seen.Add($Id,$Hero)
        if ($i -and ($Joined[$Hero] -ne $Id -or [int]$Last['net'] -le [int]$First['net'])) {
            throw "Host assignment or advancing snapshots missing in $Path"
        }
        if ($i -and $Last.ContainsKey('ack')) {
            if ([int]$Last['ack'] -le [int]$First['ack']) { throw "Guest input was not acknowledged in $Path" }
        } elseif (!$Action) {
            throw "No player-controlled action observed in $Path"
        }
        if ($i -and $ViaRoom -and $Text -notmatch "\bVIGIL_ROOM_SEAT id=$Id\b") { throw "Room seat not assigned in $Path" }
        if ($i -eq 1 -and $Reconnect) {
            if (!$BeforeDrop -or [int]$BeforeDrop['net'] -ge [int]$Last['net'] -or $Text.Substring($ResumeAt) -notmatch "\bVIGIL_ROOM_SEAT id=$Id\b") {
                throw "No same-fighter snapshot recovery after reconnect in $Path"
            }
            if ($DropDuringWave -and ($BeforeDrop['phase'] -ne 'wave' -or [int]$BeforeDrop['enemies'] -lt 1)) {
                throw "Expected a mid-fight disconnect. Last phase was $($BeforeDrop['phase']) at tick $($BeforeDrop['tick'])."
            }
            Write-Host "Reconnected phase=$($BeforeDrop['phase']) tick=$($BeforeDrop['tick']) seat=$($GuestCycle.Groups[1].Value) fighter=$Id snapshots=$($BeforeDrop['net'])->$($Last['net'])"
        }
        $Result='combat'
        if ($Forced) {
            $Result=Test-CoopEndingResult $i $Text $Path $Gate
            $Last=$Gate.Frames[$i]
        } elseif ($Settle) {
            # A disconnect is not a death. Require one completed receipt and
            # an intact party all the way to settlement for mixed results.
            $Results=[regex]::Matches($Text,'\bVIGIL_RESULT [^\r\n]+')
            $Outcome=if ($Ring -ge 9) {'dawn'} else {'rang_out'}
            $Receipt="^VIGIL_RESULT $Outcome watch=$Ring xp=[1-9]\d* bank=[1-9]\d* lost=0 saved=1\b"
            if ($Fallen.Count) {
                if (!$Final -or [int]$Final['party'] -ne $Count -or [int]$Final['xp'] -le 0 -or [int]$Final['coins'] -le 0) {
                    throw "Missing final party or earnings in $Path"
                }
                $Earned=[int]$Final['xp']
                $Coins=[int]$Final['coins']
                if ($Fallen -ccontains $Hero) {
                    if ($Final['action'] -ne 'death' -or [double]$Final['hp'] -ne 0) { throw "No confirmed death for $Hero in $Path" }
                    $Outcome='fell'
                    $Receipt="^VIGIL_RESULT fell watch=$Ring xp=$Earned bank=0 lost=$Coins saved=1 disk=1 interrupted=0\b"
                } else {
                    if ([double]$Final['hp'] -le 0) { throw "Expected $Hero to survive in $Path" }
                    $Receipt="^VIGIL_RESULT $Outcome watch=$Ring xp=$Earned bank=$Coins lost=0 saved=1 disk=1 interrupted=0\b"
                }
            }
            if ($Results.Count -ne 1 -or $Results[0].Value -notmatch $Receipt -or
                $Results[0].Value -match '\b(disk=0|interrupted=1)\b' -or
                $Text -notmatch "\bVIGIL_SAMPLE [^\r\n]*\bphase=over\b[^\r\n]*\bW=$Ring\b") {
                throw "Expected one saved Watch $Ring $Outcome and game over in $Path"
            }
            $Result=$Results[0].Value
        }
        if ($Signatures) {
            if (!$WithCards -or !$Final -or [int]$Final['W'] -ne $Ring) { throw "No full party in Watch IV combat and at settlement in $Path" }
            foreach ($Member in $Players) {
                $SeatId=if ($Member.Name -eq 'Host') { if ($i) {[int]$Summary[0].id} else {$Id} } else { [int]$Joined[$Member.Hero] }
                foreach ($Snapshot in @($WithCards,$Final)) {
                    if ($SeatId -lt 1 -or $Snapshot["sig$SeatId"] -cne $SignatureMap[$Member.Hero] -or
                        $Snapshot["kit$SeatId"] -cnotlike ($Member.Hero+'_*')) {
                        throw "Wrong fighter or Watch III blessing at tick $($Snapshot['tick']) for $($Member.Hero), seat $SeatId on $Path"
                    }
                }
            }
        }
        if ($Final -and !$Forced) {
            $Last=$Final
            if ($CheckEffects) {
                if (!$Final.ContainsKey('eventseq') -or !$Final.ContainsKey('missed') -or [int]$Final['eventseq'] -lt 1) { throw "Missing event telemetry in $Path" }
                $Counts="$($Final['hits']) hits, $($Final['kills']) kills, $($Final['eventseq']) events"
                if (!$i) { $Expected=$Counts }
                if ([int]$Final['missed'] -ne 0 -or $Expected -ne $Counts) {
                    throw "Event mismatch in $Path. Got $Counts with $($Final['missed']) missed. Host had $Expected."
                }
            }
        } elseif ($CheckEffects) { throw "No completed night for event comparison in $Path" }
        $Summary+=@([ordered]@{ seat=$Player.Name; hero=$Hero; id=$Id; action=$Action; result=$Result; sample=$Last })
        Write-Host "$($Player.Name) $Hero id=$Id tick=$($Last['tick']) snapshots=$($Last['net']) ack=$($Last['ack']) hits=$($Last['hits']) action=$Action $Result"
    }
    if ($CheckEffects) { Write-Host "Matched $Expected across all $Count processes." }
    if ($VerifyRun) { return }
    [ordered]@{ build=$Build; full=$Settle; lagMs=$PktLag; lossPercent=$PktLoss; relay=$ViaRoom; reconnect=$Reconnect; effects=$CheckEffects
        ending=$Ending; expectedFallen=$Fallen; watch=$Watch; ring=$Ring; original=[bool]$Original; signatures=[bool]$Signatures; secondCompany=[bool]$SecondCompany; boss=[bool]$Boss; bellfounder=[bool]$Bellfounder; sounder=[bool]$Sounder; horologist=[bool]$Horologist; keeper=[bool]$Keeper; refits=[bool]$Refits; players=$Summary } |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $LogRoot 'Report.json') -Encoding utf8
}

$Forced=$Ending -ne 'Normal'
$LeaveIndex=-1
if ($Forced) {
    if (!$Full) { throw '-Ending other than Normal requires -Full.' }
    if ($Watch -ne 1 -or $Boss) { throw 'Ending tests must play from Watch 1 without -Boss.' }
    if ($Drop -or $DropDuringWave -or $CheckEffects) { throw '-Drop, -DropDuringWave and -CheckEffects require -Ending Normal.' }
    if ($Ending -eq 'RelayLoss') { $Relay=$true }
    if ($Ending -eq 'HostLeave') { $LeaveIndex=0 }
    if ($Ending -eq 'GuestLeave') { $LeaveIndex=1 }
} elseif ($Boss) {
    if (!$PSBoundParameters.ContainsKey('Watch')) { $Watch=3 }
    if ($Watch % 3) { throw '-Boss requires a boss Watch (3, 6, 9 or 12).' }
}
if ($Signatures) {
    if ($Forced -or ($PSBoundParameters.ContainsKey('Watch') -and $Watch -ne 3)) { throw '-Signatures requires normal play from Watch III.' }
    $Watch=3
    $Full=$true
    if (!$Seconds) { $Seconds=355 }
}
$Ring=if ($Forced) {3} elseif ($Signatures) {4} else {$Watch}
if ($RingAfter) {
    if ($Forced -or $Signatures -or $RingAfter -lt $Watch) { throw 'Use -RingAfter with a normal run, at or after -Watch.' }
    $Ring=$RingAfter
    $Full=$true
}
if ($Original -and ($Bellfounder -or $Sounder -or $Horologist -or $Keeper -or $Signatures -or
    $SecondCompany -or $Ring -gt 9 -or ($ExpectFallen -and $Party -eq 4))) {
    throw 'Original rooms have the first three heroes and the Warden through IX. Four-seat fallen checks require unique class names.'
}
if ($CheckEffects) { $Full=$true }
if ($DropDuringWave) { $Drop=$true }
if ($Drop -and !$Relay) { throw '-Drop requires -Relay.' }
if ($Relay -and ($PktLag -or $PktLoss)) { throw 'Unreal packet emulation requires a direct connection.' }
if (!$Seconds) { $Seconds=if ($Forced) {150} elseif ($Full) {95} else {20} }
if (!$StartAfter) { $StartAfter=if ($Build -eq 'Editor') {22} else {8} }
if ($Drop -and $DropAt -ge $Seconds+$StartAfter) { throw 'Drop must happen before the guest exits.' }
$Startup=if ($Build -eq 'Editor') {240} else {60}
if (!$Timeout) { $Timeout=2*($Startup+$Seconds+2*$StartAfter+20) }
$Root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if (!(Test-Path -LiteralPath (Join-Path $Root 'Vigil.uproject') -PathType Leaf)) {throw 'Missing Vigil.uproject'}
$Roster=@('martim','toxotes','kandelaptes','varangian')
if ($Original) { $Roster[3]='martim' }
if ($SecondCompany) { $Roster=@('alchemist','melodos','spatharios','martim') }
$Fallen=@()
if ($ExpectFallen) {
    $Fallen=@($ExpectFallen.Split(','))
    if (!$Full -or $Forced -or $Fallen.Count -ge $Party -or ($Fallen | Select-Object -Unique | Measure-Object).Count -ne $Fallen.Count) {
        throw '-ExpectFallen requires a full normal run with at least one survivor and unique fallen fighters.'
    }
    foreach ($Fighter in $Fallen) {
        if ($Roster[0..($Party-1)] -cnotcontains $Fighter) { throw "Unknown fallen fighter $Fighter" }
    }
}
$RefitSet=@{martim='mattock';toxotes='crossbow';kandelaptes='codex';varangian='base';alchemist='base';melodos='base';spatharios='base'}
$SignatureMap=@{martim='carry_standard';toxotes='open_eye';kandelaptes='spare_oil';varangian='paid_back';
    alchemist='two_tanks';melodos='call_response';spatharios='borrowed_blow'}
$RunName='Coop_'+[DateTime]::UtcNow.ToString('yyMMdd_HHmmss')+'_'+[guid]::NewGuid().ToString('N').Substring(0,8)
if ($VerifyRun) { $RunName=$VerifyRun }
$LogRoot=Join-Path $Root "Saved\BuildLogs\Coop\$RunName"
if ($VerifyRun) {
    if ($Forced) { throw 'A forced exit also needs the gate recorded by the live runner.' }
    $Probe=$Root
    foreach ($Part in @('Saved','BuildLogs','Coop',$RunName)) {
        $Probe=Join-Path $Probe $Part
        $Dir=Get-Item -LiteralPath $Probe -Force
        if (!$Dir.PSIsContainer -or ($Dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Invalid log directory $Probe" }
    }
    $Players=@(for ($i=0;$i -lt $Party;++$i) {
        $Seat=if ($i) { "Guest$i" } else { 'Host' }
        $Log=Join-Path $LogRoot "$Seat.log"
        if ((Get-Item -LiteralPath $Log -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Invalid log $Log" }
        [pscustomobject]@{ Name=$Seat; Hero=$Roster[$i]; Label=$RunName+"_"+$Seat; Log=$Log }
    })
    $Logs=@(foreach ($Player in $Players) { Get-CoopLog $Player.Log })
    Test-CoopProof $Players $Logs $Relay $Drop $Full
    Write-Host "VIGIL_COOP_RECHECK_PASS $RunName"
    return
}
$Common=@('-nullrhi','-nosound','-unattended','-nosplash','-NoP4','-NoCrashDialog','-stdout','-FullStdOutLogOutput',
    '-FORCELOGFLUSH','-MULTIHOME=127.0.0.1','-ExecCmds="t.MaxFPS 60"','-VigilAuto','-VigilQA','-VigilSeed=117',"-VigilRing=$Ring")
if ($Signatures) { $Common+='-VigilFavorSignature' }
if ($Build -eq 'Editor') {
    $Game=Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $Project=Join-Path $Root 'Vigil.uproject'
    if (!(Test-Path -LiteralPath $Project -PathType Leaf)) { throw "Missing $Project" }
    # Separate game processes must not compete for the editor's optional local listener.
    $Common=@(('"'+$Project+'"'),'-game','-NoLiveCoding','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')+$Common
} else {
    # Launch the actual binary so the process handle never belongs to a bootstrapper.
    $Folder=if ($Build -eq 'Package') {'Saved\StagedBuilds\Windows'} else {'Playtest\Windows'}
    $Bin=Join-Path $Root "$Folder\Vigil\Binaries\Win64"
    $Game=Join-Path $Bin 'Vigil.exe'
    if (!(Test-Path -LiteralPath $Game -PathType Leaf)) { $Game=Join-Path $Bin 'Vigil-Win64-Shipping.exe' }
}
if (!(Test-Path -LiteralPath $Game -PathType Leaf)) { throw "Missing game executable $Game" }
if ($PktLag) { $Common+="-PktLag=$PktLag" }
if ($PktLoss) { $Common+="-PktLoss=$PktLoss" }
if ($Relay) {
    $Node=Join-Path (Split-Path -Parent $Root) 'Threejs\node_modules\node\bin\node.exe'
    $Server=Join-Path $Root 'Tools\Rooms\server.cjs'
    foreach ($File in @($Node,$Server)) {
        if (!(Test-Path -LiteralPath $File -PathType Leaf)) { throw "Missing room dependency $File" }
    }
}
if ((Get-PSDrive -Name $Root.Substring(0,1)).Free -lt 10GB) { throw 'Not enough disk space to record a playtest.' }
[void][IO.Directory]::CreateDirectory($LogRoot)
$Owned=[Collections.Generic.List[Diagnostics.Process]]::new()
$Clock=[Diagnostics.Stopwatch]::StartNew()
$RoomProcess=$null
$CleanupFailed=$false
try {
    Write-Host "Co-op test $Build party=$Party relay=$Relay drop=$Drop at=$DropAt lag=$PktLag loss=$PktLoss full=$Full ending=$Ending watch=$Watch boss=$Boss bellfounder=$Bellfounder logs=$LogRoot"
    if ($Relay) {
        $RoomLog=Join-Path $LogRoot 'Relay.log'
        $RoomProcess=Start-CoopProcess $Node @(('"'+$Server+'"'),'--port','0') $RoomLog
        $Listening=Wait-CoopMarker $RoomLog 'Vigil Rooms listening on (ws://127\.0\.0\.1:[1-9]\d{0,4}/)' 15 'local relay'
        $Common+="-VigilRelay=$($Listening.Groups[1].Value)"
    } else {
        # Override any relay configured in Game.ini for a direct local-IP run.
        $Common+='-VigilRelay=off'
    }
    $Probe=[Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
    try { $Port=$Probe.Client.LocalEndPoint.Port } finally { $Probe.Dispose() }
    $Leader=Start-CoopPlayer 0 ''
    $Players=@($Leader)
    $null=Wait-CoopMarker $Leader.Log '\bVIGIL_OPEN online=1\b' $Startup 'online host'
    if ($Relay) {
        $Room=Wait-CoopMarker $Leader.Log '\bVIGIL_ROOM_OPEN code=([A-Z]{5})\b' 25 'room code'
        $Address=$Room.Groups[1].Value
    } else {
        $Address="127.0.0.1:$Port"
    }
    for ($i=1; $i -lt $Party; ++$i) { $Players+=Start-CoopPlayer $i $Address }
    $null=Wait-CoopMarker $Leader.Log "\bVIGIL_JOIN id=\d+ hero=\w+ party=$Party\b" $Startup 'full party'
    Write-Host "All $Party fighters joined. Waiting for gameplay proofs."
    $Gate=$null
    if ($Forced) {
        $Gate=Wait-CoopEnding $Players
    } else {
        do {
            $Running=$false
            if ($RoomProcess -and $RoomProcess.HasExited) { throw "Local relay stopped early. See $RoomLog" }
            foreach ($Player in $Players) {
                if (!$Player.Process.HasExited) { $Running=$true }
                elseif ($Player.Process.ExitCode -ne 0) { throw "$($Player.Name) exited with code $($Player.Process.ExitCode). See $($Player.Log)" }
            }
            if (!$Running) { break }
            if ($Clock.Elapsed.TotalSeconds -ge $Timeout) { throw "Co-op test exceeded $Timeout seconds. See $LogRoot" }
            Start-Sleep -Milliseconds 500
        } while ($true)
    }
    $Logs=@(foreach ($Player in $Players) { Get-CoopLog $Player.Log })
    Test-CoopProof $Players $Logs $Relay $Drop $Full $Gate
} finally {
    # Reverse start order keeps the relay available until all clients finish.
    for ($i=$Owned.Count-1; $i -ge 0; --$i) {
        $Child=$Owned[$i]
        try {
            if (!$Child.HasExited) { $Child.Kill() }
            if (!$Child.WaitForExit(5000)) { throw 'Stop timed out.' }
        } catch {
            $CleanupFailed=$true
            Write-Warning "Could not stop test PID $($Child.Id). $_"
        }
        finally { $Child.Dispose() }
    }
}
if ($CleanupFailed) { throw "Co-op process cleanup failed. See $LogRoot" }
Write-Host "VIGIL_COOP_PASS build=$Build party=$Party relay=$Relay drop=$Drop at=$DropAt lag=$PktLag loss=$PktLoss full=$Full ending=$Ending watch=$Watch boss=$Boss bellfounder=$Bellfounder elapsed=$([int]$Clock.Elapsed.TotalSeconds)s"
