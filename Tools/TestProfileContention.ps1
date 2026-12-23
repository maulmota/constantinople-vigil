<#
.SYNOPSIS
Run two local game processes against one reserved profile slot and verify the
busy lock, a stale writer and the conflict copy from both sides.
Opt-in: nothing else calls this, and it needs a build with the contention hook.
It only writes inside a new directory below this project's Saved folder.
#>
[CmdletBinding()]
param(
    [ValidateSet('Package','Installed')][string]$Build='Package',
    [ValidateRange(30,900)][int]$TimeoutSeconds=300,
    # Check the files of an earlier run again without starting the game.
    [string]$Verify
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0
$Root=(Get-Item -LiteralPath (Join-Path $PSScriptRoot '..')).FullName
$Saved=Join-Path $Root 'Saved'
$Parent=Join-Path $Saved 'ProfileContention'
$Roles=@('holder','rival')

function Test-Inside([string]$Path,[string]$Folder) {
    if (!$Folder) {return $false}
    $Inner=[IO.Path]::GetFullPath($Path).TrimEnd('\')+'\'
    $Outer=[IO.Path]::GetFullPath($Folder).TrimEnd('\')+'\'
    return $Inner.StartsWith($Outer,[StringComparison]::OrdinalIgnoreCase)
}

# Test data never shares a folder with a player's saves. The run directory is
# new, named at random, below this project's Saved folder and outside the
# per-user data folders. The game checks the same before it writes anything.
$Personal=@([Environment]::GetFolderPath('LocalApplicationData'),[Environment]::GetFolderPath('ApplicationData'),
    $env:LOCALAPPDATA,$env:APPDATA)
foreach ($Dir in $Personal) {
    if (Test-Inside $Parent $Dir) {throw "This project lies inside a per-user data folder ($Dir). The contention test will not run there."}
}
# A link anywhere on the way could lead somewhere else, whatever its name says.
for ($Dir=$Parent; $Dir; $Dir=Split-Path -Parent $Dir) {
    if ((Test-Path -LiteralPath $Dir) -and ((Get-Item -LiteralPath $Dir -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "$Dir is a link. The contention test only writes to a plain folder inside the project."
    }
}
if ($Verify) {
    $Run=(Get-Item -LiteralPath $Verify).FullName.TrimEnd('\')
    $Token=Split-Path -Leaf $Run
    if ((Split-Path -Parent $Run) -ne $Parent -or $Token -cnotmatch '^[0-9a-f]{12}$') {throw "Not a contention run of this project: $Run"}
} else {
    $Windows=if ($Build -eq 'Package') {Join-Path $Root 'Saved\StagedBuilds\Windows'} else {Join-Path $Root 'Playtest\Windows'}
    $Exe=Join-Path $Windows 'Vigil.exe'
    $Installed=Join-Path $Windows 'Engine\Build\InstalledProjectBuild.txt'
    if (!(Test-Path -LiteralPath $Installed -PathType Leaf) -or !(Test-Path -LiteralPath $Exe -PathType Leaf)) {
        throw 'Need a staged or installed game with the standard Unreal installed-project marker.'
    }
    $Token=[guid]::NewGuid().ToString('N').Substring(0,12)
    $Run=Join-Path $Parent $Token
    if (Test-Path -LiteralPath $Run) {throw "Run directory already exists: $Run"}
}
# QA_ names are reserved: no player profile can carry one, here or anywhere.
$Slot="QA_Contention_$Token"
$Folder=Join-Path $Run 'Saved\SaveGames'
$Desk=Join-Path $Run 'Saved\Contention'
$Owner=Join-Path $Run 'VigilContentionOwner.txt'
$Normal=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Vigil\Saved\SaveGames'

# Every process this run starts carries its unique slot name.
function Get-RunProcess {
    return @(Get-CimInstance -ClassName Win32_Process -Filter "Name LIKE 'Vigil%'" |
        Where-Object { $_.CommandLine -and $_.CommandLine.Contains($Slot) })
}
# The sides that still have a process.
function Get-RunRole {
    $Lines=@(Get-RunProcess | ForEach-Object { $_.CommandLine })
    return @($Roles | Where-Object { $Side=$_; @($Lines | Where-Object { $_.Contains("-VigilContention=$Side") }).Count })
}

$Codes=@{}
$Stopped=@()
$Seconds=0
if (!$Verify) {
    # The game refuses a run directory that does not name its own slot.
    [void][IO.Directory]::CreateDirectory($Run)
    [IO.File]::WriteAllText($Owner,$Slot)
    $Base=@('-unattended','-NoP4','-NoCrashDialog','-nosplash','-nosound','-NoSaveConfig',
        '-benchmark','-FPS=60','-FORCELOGFLUSH')
    $Started=@{}
    # Sides the system no longer lists.
    $Dead=@()
    $Watch=[Diagnostics.Stopwatch]::StartNew()
    try {
        foreach ($Role in $Roles) {
            # Logs stay beside the signal folder, where each side expects to
            # find no file of its own before it starts.
            $Options=$Base+@('-nullrhi',('-UserDir="'+$Run+'"'),'-VigilQA',"-VigilProfile=$Slot","-VigilContention=$Role",
                '-benchmarkseconds=1','-nothreadtimeout',('-abslog="'+(Join-Path $Run "$Role.log")+'"'))
            $Launch=@{FilePath=$Exe;WorkingDirectory=$Windows;ArgumentList=$Options;WindowStyle='Hidden';PassThru=$true}
            $Started[$Role]=Start-Process @Launch
            # Keeps the exit code readable after the process has gone.
            $null=$Started[$Role].Handle
        }
        # Until both sides have reported and left. A side that is gone without
        # a report refused, crashed, or came from a build without the hook.
        do {
            Start-Sleep -Milliseconds 250
            # Processes first: one that has gone wrote its report before it went.
            # A launcher that is still there answers at once. The system's list
            # is slow, and is asked once a launcher has left, in case the game
            # outlives it.
            $Unsure=@($Roles | Where-Object { $Started[$_].HasExited -and $Dead -notcontains $_ })
            if ($Unsure.Count) {
                $Listed=@(Get-RunRole)
                $Dead+=@($Unsure | Where-Object { $Listed -notcontains $_ })
            }
            $Reported=@($Roles | Where-Object { Test-Path -LiteralPath (Join-Path $Desk "$_.report.txt") })
            $Gone=@($Dead | Where-Object { $Reported -notcontains $_ })
        } while (($Reported.Count -lt $Roles.Count -or $Dead.Count -lt $Roles.Count) -and !$Gone.Count -and $Watch.Elapsed.TotalSeconds -lt $TimeoutSeconds)
    } finally {
        # Stops only what this run started.
        $Left=@()
        if ($Dead.Count -lt $Roles.Count) {
            try { $Left=@(Get-RunProcess) } catch { Write-Warning "Could not list this run's processes: $($_.Exception.Message)" }
        }
        foreach ($One in $Left) {
            foreach ($Role in $Roles) {
                if ($One.CommandLine.Contains("-VigilContention=$Role") -and $Stopped -notcontains $Role) { $Stopped+=$Role }
            }
            Stop-Process -Id $One.ProcessId -Force -ErrorAction SilentlyContinue
        }
        foreach ($One in $Started.Values) {
            if (!$One.HasExited) { try { $One.Kill() } catch { Write-Warning "Could not stop process $($One.Id)." } }
        }
    }
    $Seconds=[int]$Watch.Elapsed.TotalSeconds
    foreach ($Role in $Roles) {
        $One=$Started[$Role]
        if ($Stopped -notcontains $Role -and $One.WaitForExit(5000) -and $null -ne $One.ExitCode) { $Codes[$Role]=$One.ExitCode }
    }
} elseif (!(Test-Path -LiteralPath $Owner -PathType Leaf) -or ([string](Get-Content -LiteralPath $Owner -Raw)).Trim() -cne $Slot) {
    throw "The run directory does not carry its ownership marker: $Run"
}

# Each side's own account of the run.
$LogFile=@{}
$Logs=@{}
$Reports=@{}
foreach ($Role in $Roles) {
    $LogFile[$Role]=Join-Path $Run "$Role.log"
    $File=Join-Path $Desk "$Role.report.txt"
    $Logs[$Role]=''
    $Reports[$Role]=$null
    if (Test-Path -LiteralPath $LogFile[$Role] -PathType Leaf) { $Logs[$Role]=[string](Get-Content -LiteralPath $LogFile[$Role] -Raw -Encoding UTF8) }
    if (Test-Path -LiteralPath $File -PathType Leaf) { $Reports[$Role]=[string](Get-Content -LiteralPath $File -Raw -Encoding UTF8) }
}
foreach ($Role in $Roles) {
    if ($Logs[$Role] -match 'Fatal error|Assertion failed|Ensure condition failed|LowLevelFatalError') {
        throw "The $Role process crashed. See $($LogFile[$Role])"
    }
}
# A side without a report, the most telling reason first. The other side is
# stopped as soon as one is gone, so it is rarely the one to look at.
$Silent=@($Roles | Where-Object { $null -eq $Reports[$_] })
foreach ($Role in $Silent) {
    if ($Logs[$Role] -match 'VIGIL_CONTENTION_REFUSED ([^\r\n]+)') {
        throw "The $Role process refused to run: $($Matches[1].Trim()) See $($LogFile[$Role])"
    }
}
foreach ($Role in $Silent) {
    if ($Stopped -notcontains $Role -and $Logs[$Role] -and $Logs[$Role] -notmatch 'VIGIL_CONTENTION_') {
        throw "This build has no contention hook: the $Role process ended without running it. Apply Saved\Next\Contention and build first. See $($LogFile[$Role])"
    }
}
if ($Silent.Count) {
    $Early=@($Silent | Where-Object { $Stopped -notcontains $_ })
    if (!$Early.Count) {throw "No report after $Seconds seconds. Both processes were stopped. See $Run"}
    $Role=$Early[0]
    $Code=if ($Codes.ContainsKey($Role)) {" with code $($Codes[$Role])"} else {''}
    throw "The $Role process ended$Code without a report. See $Run"
}
$Facts=@{}
$Bad=@()
foreach ($Role in $Roles) {
    $Text=$Reports[$Role]
    $Line=[regex]::Match($Text,"(?m)^VIGIL_CONTENTION_(PASS|FAIL) role=$Role slot=(\S+) base=(\d+) rounds=(\d+) revision=(\d+) receipts=(\d+) tesserae=(\d+) slowest_ms=(\d+)")
    if (!$Line.Success -or $Line.Groups[1].Value -ne 'PASS' -or $Text -match '(?m)^FAIL  ') {
        # Both sides are shown: one usually fails only because the other did.
        $Bad+="The $Role side failed:"
        $Bad+=@($Text -split "`r?`n" | Where-Object { $_ -match '^(FAIL  |INFO  |VIGIL_CONTENTION_(PASS|FAIL))' } | ForEach-Object { "  $_" })
        continue
    }
    $Facts[$Role]=@{
        Slot=$Line.Groups[2].Value; Base=[int]$Line.Groups[3].Value; Rounds=[int]$Line.Groups[4].Value
        Revision=[int]$Line.Groups[5].Value; Receipts=[int]$Line.Groups[6].Value; Tesserae=[int]$Line.Groups[7].Value
        Slowest=[int]$Line.Groups[8].Value; Checks=[regex]::Matches($Text,'(?m)^PASS  ').Count
    }
}
if ($Bad.Count) {throw (($Bad -join "`n")+"`nSee $Desk")}
foreach ($Role in $Roles) {
    if ($Logs[$Role] -match ': Error:') {throw "Unexpected error in the $Role log. See $($LogFile[$Role])"}
    if ($Stopped -contains $Role) {throw "The $Role side reported but had not left after $Seconds seconds, and was stopped. See $($LogFile[$Role])"}
    if ($Codes.ContainsKey($Role) -and $Codes[$Role] -ne 0) {throw "The $Role process reported success but left with code $($Codes[$Role]). See $($LogFile[$Role])"}
    Write-Host ("PASS {0} ({1} checks, slowest save {2} ms)" -f $Role,$Facts[$Role].Checks,$Facts[$Role].Slowest)
}

# The same result read from the files alone, without trusting either side.
function Read-Slot([string]$Name) {
    $File=Join-Path $Folder "Vigil.$Name.json"
    if ((Get-FileHash -LiteralPath $File).Hash -ne (Get-FileHash -LiteralPath "$File.bak").Hash) {throw "The two copies of $Name differ. See $Folder"}
    return ([string](Get-Content -LiteralPath $File -Raw -Encoding UTF8) | ConvertFrom-Json)
}
function Assert-Same([string]$What,$Found,$Wanted) {
    if ($Found -cne $Wanted) {throw "$What is $Found, expected $Wanted. See $Run"}
}
$Rounds=$Facts.holder.Rounds
$Purse=$Facts.holder.Base
if ($Facts.rival.Rounds -ne $Rounds -or $Facts.rival.Base -ne $Purse) {throw "The two sides disagree about the run. See $Desk"}
$Copy="${Slot}_copy"
$Names=@(Get-ChildItem -LiteralPath $Folder -Force | ForEach-Object { $_.Name })
$Kept=@("Vigil.$Slot.json","Vigil.$Slot.json.bak","Vigil.$Copy.json","Vigil.$Copy.json.bak")
if ($Names.Count -ne $Kept.Count -or (Compare-Object $Names $Kept)) {throw "Unexpected files in the save folder: $($Names -join ', '). See $Folder"}
$Main=Read-Slot $Slot
$Rescue=Read-Slot $Copy
$Nights=@('rival_busy','rival_stale')+@(0..($Rounds-1) | ForEach-Object { "holder_burst_$_"; "rival_burst_$_" })
Assert-Same 'Original revision' ([int]$Main.revision) (5+4*$Rounds)
Assert-Same 'Original purse' ([int]$Main.tesserae) ($Purse+2000+1001*$Rounds)
Assert-Same 'Original fighter' ([string]$Main.roster[0].name) 'Holder II'
Assert-Same 'Copy revision' ([int]$Rescue.revision) 1
Assert-Same 'Copy purse' ([int]$Rescue.tesserae) ([int]$Main.tesserae+2000)
Assert-Same 'Copy fighter' ([string]$Rescue.roster[0].name) 'Holder'
if (@($Main.receipts).Count -ne $Nights.Count -or (Compare-Object @($Main.receipts) $Nights)) {
    throw "The original does not hold each night exactly once. See $Folder"
}
$Late=$Nights+@('rival_conflict','rival_conflict_2')
if (@($Rescue.receipts).Count -ne $Late.Count -or (Compare-Object @($Rescue.receipts) $Late)) {
    throw "The copy does not hold each night exactly once. See $Folder"
}
$Volume=[math]::Round(0.3+0.01*($Rounds-1),2)
foreach ($Slider in 'master','music') {
    if ([math]::Abs([double]$Main.settings.$Slider-$Volume) -gt 0.001) {throw "The last $Slider setting was lost. See $Folder"}
}
# The holder ends on the original and the rival on the copy.
foreach ($Pair in @(@('holder',$Slot,$Main),@('rival',$Copy,$Rescue))) {
    $Said=$Facts[$Pair[0]]
    Assert-Same "Slot of the $($Pair[0]) side" $Said.Slot $Pair[1]
    Assert-Same "Revision seen by the $($Pair[0]) side" $Said.Revision ([int]$Pair[2].revision)
    Assert-Same "Purse seen by the $($Pair[0]) side" $Said.Tesserae ([int]$Pair[2].tesserae)
    Assert-Same "Nights seen by the $($Pair[0]) side" $Said.Receipts (@($Pair[2].receipts).Count)
}
# Nothing of this run may appear where a player's saves live. Only the run's
# own unique names are looked for, and no file there is opened.
if (Test-Path -Path (Join-Path $Normal "Vigil.$Slot*")) {throw "Test data reached the player save folder: $Normal"}
Write-Host ("PASS disk (revision {0}, {1} nights, {2} more kept in the copy)" -f $Main.revision,$Nights.Count,($Late.Count-$Nights.Count))
Write-Host "VIGIL_PROFILE_CONTENTION_PASS $Run"
