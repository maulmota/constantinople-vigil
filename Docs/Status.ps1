<#
.SYNOPSIS
Show the state of this project, and which links, file names, options and ids in its agent pages are out of date.
.DESCRIPTION
Changes nothing and takes a few seconds. Run it before starting work and again before finishing.
.EXAMPLE
.\Docs\Status.ps1
.EXAMPLE
.\Docs\Status.ps1 -Against Saved\Next\V20\Repo
Compare the pages with a version that has not landed yet.
#>
[CmdletBinding()]
param([string]$Against = '')
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path

function Read-Text([string]$Path) { [IO.File]::ReadAllText($Path) }

function Format-Age([datetime]$When) {
    $Span = (Get-Date) - $When
    if ($Span.TotalMinutes -lt 2) { return 'just now' }
    if ($Span.TotalMinutes -lt 90) { return '{0:0} min ago' -f $Span.TotalMinutes }
    if ($Span.TotalHours -lt 36) { return '{0:0} h ago' -f $Span.TotalHours }
    '{0:0} days ago' -f $Span.TotalDays
}

function Show-Line([string]$Label, [string]$Text) { '  {0,-11} {1}' -f $Label, $Text }

# One unreadable file must not hide everything else.
function Show-Section([string]$Title, [scriptblock]$Body) {
    ''
    $Title
    try { & $Body } catch { Show-Line 'Not read' $_.Exception.Message }
}

function Get-Ids([string]$Path, [string]$Pattern, [string]$Block = '') {
    if (!(Test-Path -LiteralPath $Path)) { return }
    $Text = Read-Text $Path
    if ($Block) { $Text = ([regex]::Matches($Text, $Block, 'Singleline') | ForEach-Object { $_.Value }) -join "`n" }
    [regex]::Matches($Text, $Pattern) | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique
}

function Get-Anchors([string]$Path) {
    [regex]::Matches((Read-Text $Path), '(?m)^#+[ \t]+(.+?)[ \t]*\r?$') | ForEach-Object {
        ($_.Groups[1].Value.ToLowerInvariant() -replace '[^\w\- ]', '') -replace ' ', '-'
    }
}

# Every line this returns is something a page gets wrong or leaves out.
function Find-Drift([string]$Code) {
    $Source = Join-Path $Code 'Source\Vigil'
    if (!(Test-Path -LiteralPath $Source)) { throw "There is no Source\Vigil in $Code" }
    $Files = @(Get-ChildItem -LiteralPath $Source -File | Where-Object { $_.Extension -in '.cpp', '.h', '.inl', '.cs' } | ForEach-Object Name)
    $Pages = [ordered]@{}
    foreach ($Name in @('AGENTS.md', 'CLAUDE.md') + @(Get-ChildItem -Path (Join-Path $PSScriptRoot '*.md') | ForEach-Object { "Docs\$($_.Name)" })) {
        $Pages[$Name] = Read-Text (Join-Path $Root $Name)
    }

    # Commands that the pages quote.
    $Options = @{}
    foreach ($Pair in @(@('Task', 'Build'), @('Mode', 'Playtest'), @('Target', 'Playtest'))) {
        $Script = Read-Text (Join-Path $Root "Tools\$($Pair[1]).ps1")
        $Set = [regex]::Match($Script, "ValidateSet\(([^)]*)\)\]\s*\[string\]\`$$($Pair[0])\b").Groups[1].Value
        $Options[$Pair[0]] = @([regex]::Matches($Set, "'(\w+)'") | ForEach-Object { $_.Groups[1].Value })
    }

    foreach ($Name in $Pages.Keys) {
        $Text = $Pages[$Name]
        $Folder = Split-Path -Parent (Join-Path $Root $Name)
        foreach ($Match in [regex]::Matches($Text, '\]\(([^)\s]+)\)')) {
            $Link = $Match.Groups[1].Value
            if ($Link -match '^\w+:') { continue }
            $Path, $Anchor = $Link -split '#', 2
            $File = Join-Path $Root $Name
            if ($Path) { $File = [IO.Path]::GetFullPath((Join-Path $Folder ([Uri]::UnescapeDataString($Path)))) }
            if (!(Test-Path -LiteralPath $File)) { "$Name links to a file that does not exist: $Link" }
            elseif ($Anchor -and $File -like '*.md' -and $Anchor -notin @(Get-Anchors $File)) { "$Name links to a heading that does not exist: $Link" }
        }
        $Prose = [regex]::Replace($Text, '(?ms)^```.*?^```', '')
        $Paths = [regex]::Matches($Prose, '`((?:Source|Tools|Content|Config|Art|Docs|Saved)/[^`<>*\s]+)`') | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique
        foreach ($Path in $Paths) {
            if (!(Test-Path -LiteralPath (Join-Path $Root $Path)) -and !(Test-Path -LiteralPath (Join-Path $Code $Path))) { "$Name names a path that does not exist: $Path" }
        }
        $Named = [regex]::Matches($Text, '(?<![\w/\\.])Vigil[\w.]*\.(?:cpp|h|inl|cs)\b') | ForEach-Object Value | Select-Object -Unique
        $Gone = @($Named | Where-Object { $_ -notin $Files })
        if ($Gone) { "$Name names source files that do not exist: $($Gone -join ', ')" }
        foreach ($Option in $Options.Keys) {
            $Used = [regex]::Matches($Text, "-$Option (\w+)") | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique
            $Wrong = @($Used | Where-Object { $_ -notin $Options[$Option] })
            if ($Wrong) { "$Name uses an unknown -$Option value: $($Wrong -join ', ')" }
        }
    }

    $Unlisted = @($Files | Where-Object { $_ -notmatch 'Check|Tests|Reference|Contention' -and !$Pages['Docs\Code.md'].Contains($_) })
    if ($Unlisted) { "Docs\Code.md, source files not listed: $($Unlisted -join ', ')" }

    $Tables = @(
        @('Docs\Game.md', 'fighters', 'VigilTypes.h', 'TEXT\("(\w+)"\)', 'inline bool (?:First)?Hero\([^{]*\{[^}]*\}'),
        @('Docs\Game.md', 'enemies and bosses', 'VigilMonsters.cpp', '\{TEXT\("(\w+)"\),\s*TEXT\("[^"]+"\),\s*TEXT\("\w+"\),\s*\d+', ''),
        @('Docs\Game.md', 'blessings', 'VigilDeck.h', '\{TEXT\("(\w+)"\),\s*TEXT\("\w+"\)', ''),
        @('Docs\Game.md', 'oaths', 'VigilNight.cpp', '\{TEXT\("(\w+)"\),\s*(?:Host|Gift|Burden),\s*\d+\}', ''),
        @('Docs\Game.md', 'alternate weapons', 'VigilEconomy.cpp', 'TEXT\("(\w+)"\)', 'Refits\[\]\s*=?\s*\{.*?\};'),
        @('Docs\Interface.md', 'menu pages', 'VigilMenus.cpp', 'Page==TEXT\("(\w+)"\)', 'void FVigilMenus::DrawMenu\(\).*?\n\}')
    )
    foreach ($Table in $Tables) {
        $Page, $What, $File, $Pattern, $Block = $Table
        $Ids = @(Get-Ids (Join-Path $Source $File) $Pattern $Block)
        if (!$Ids) { "Status.ps1 found no $What in $File. The code has changed shape, so update the pattern in this script."; continue }
        $Missing = @($Ids | Where-Object { !$Pages[$Page].Contains("``$_``") })
        if ($Missing) { "$Page, $What not mentioned: $($Missing -join ', ')" }
    }
    $Meshes = Join-Path $Code 'Content\Actors\Meshes'
    if (Test-Path -LiteralPath $Meshes) {
        $Missing = @(Get-ChildItem -Path (Join-Path $Meshes 'SK_*.uasset') | ForEach-Object { $_.BaseName.Substring(3) } | Where-Object { !$Pages['Docs\Assets.md'].Contains("``$_``") })
        if ($Missing) { "Docs\Assets.md, actors not mentioned: $($Missing -join ', ')" }
    }
}

function Show-Drift([string]$Code) {
    $Found = @(Find-Drift $Code)
    if (!$Found) { Show-Line 'OK' 'Links, file names, options and ids are current. This does not check what the pages say about how things work' }
    foreach ($Item in $Found) { "  - $Item" }
}

if ($Against) {
    if (![IO.Path]::IsPathRooted($Against)) { $Against = Join-Path $Root $Against }
    Show-Section "Pages compared with $Against" { Show-Drift $Against }
    return
}

"Constantinople: Vigil (Unreal), $(Get-Date -Format 'd MMM yyyy HH:mm')"

Show-Section 'Versions' {
    $Installed = [datetime]::MinValue
    $Package = Join-Path $Root 'Playtest\Windows\Vigil-package.json'
    if (Test-Path -LiteralPath $Package) {
        $Json = Read-Text $Package
        $Label = [regex]::Matches($Json, '"\w+":\s*"\w*?(V\d+\w*)"') | ForEach-Object { $_.Groups[1].Value } | Group-Object | Sort-Object Count -Descending | Select-Object -First 1 -ExpandProperty Name
        $Installed = ([datetimeoffset]::Parse([regex]::Match($Json, '"utc":\s*"([^"]+)"').Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture)).LocalDateTime
        Show-Line 'Installed' "$(if ($Label) { $Label } else { 'No version label' }), packaged $(Format-Age $Installed)"
    } else { Show-Line 'Installed' 'Nothing in Playtest\Windows' }
    $Newer = @(Get-ChildItem -LiteralPath (Join-Path $Root 'Source\Vigil') -File | Where-Object LastWriteTime -gt $Installed | Sort-Object LastWriteTime -Descending)
    if ($Newer) { Show-Line 'Source' "Newer than the installed game: $($Newer.Count) files changed, the last $(Format-Age $Newer[0].LastWriteTime)" }
    else { Show-Line 'Source' 'No newer than the installed game' }
    $Stage = Join-Path $Root 'Saved\StagedBuilds\Windows\Vigil.exe'
    if ((Test-Path -LiteralPath $Stage) -and (Get-Item -LiteralPath $Stage).LastWriteTime -gt $Installed) {
        Show-Line 'Candidate' 'A newer packaged build is in Saved\StagedBuilds, being tested or waiting to be installed'
    }
}

Show-Section 'Other agents' {
    $Next = Join-Path $Root 'Saved\Next'
    $Folders = @(Get-ChildItem -LiteralPath $Next -Directory)
    $Version = $Folders | Where-Object Name -match '^V\d+' | Sort-Object { [int][regex]::Match($_.Name, '\d+').Value }, LastWriteTime | Select-Object -Last 1
    if ($Version) {
        $Times = @($Version.LastWriteTime) + @(Get-ChildItem -LiteralPath $Version.FullName | ForEach-Object LastWriteTime)
        $Git = Join-Path $Version.FullName 'Repo\.git'
        if (Test-Path -LiteralPath $Git) { $Times += (Get-Item -LiteralPath $Git -Force).LastWriteTime }
        $Last = $Times | Sort-Object | Select-Object -Last 1
        $Merge = Join-Path $Version.FullName 'Repo\Source\Vigil'
        if (Test-Path -LiteralPath $Merge) {
            $Added = $Changed = 0
            foreach ($File in (Get-ChildItem -LiteralPath $Merge -File)) {
                $Live = Join-Path $Root "Source\Vigil\$($File.Name)"
                if (!(Test-Path -LiteralPath $Live)) { $Added++ }
                elseif ((Get-Item -LiteralPath $Live).Length -ne $File.Length -or (Get-FileHash -LiteralPath $Live -Algorithm MD5).Hash -ne (Get-FileHash -LiteralPath $File.FullName -Algorithm MD5).Hash) { $Changed++ }
            }
            if ($Added + $Changed) {
                Show-Line 'Merging' "$($Version.Name) has not landed: $Added new and $Changed changed source files, last activity $(Format-Age $Last)"
                Show-Line '' "Stage your own edits in Saved\Next\<Feature>. To see what is about to land, add -Against Saved\Next\$($Version.Name)\Repo"
            } else { Show-Line 'Merging' "Nothing. $($Version.Name) has landed" }
        } else { Show-Line 'Version' "$($Version.Name) is the newest folder in Saved\Next, last touched $(Format-Age $Last)" }
    }
    $Recent = @($Folders | Where-Object { $_.Name -notmatch '^(V\d+|Review$)' -and $_.LastWriteTime -gt (Get-Date).AddHours(-24) } | Sort-Object LastWriteTime -Descending)
    if ($Recent) {
        $More = if ($Recent.Count -gt 12) { ", and $($Recent.Count - 12) more" } else { '' }
        Show-Line 'Staged' "Touched in the last day, newest first: $(($Recent | Select-Object -First 12 | ForEach-Object Name) -join ', ')$More"
        Show-Line '' 'All are in Saved\Next. A folder stays there after its work has landed'
    }
    $Running = @(Get-Process -Name 'UnrealEditor*', 'UnrealBuildTool', 'AutomationTool', 'ShaderCompileWorker', 'dotnet', 'cl', 'link', 'blender', 'Vigil*' -ErrorAction SilentlyContinue |
        Where-Object { $_.ProcessName -ne 'dotnet' -or $_.Path -like '*\Engine\*' } | Group-Object {
            if ($_.ProcessName -notlike 'Vigil*') { $_.ProcessName }
            elseif ($_.Path -like '*\StagedBuilds\*') { 'a packaged test of Vigil' }
            elseif ($_.Path -like '*\Playtest\*') { 'the installed game (someone may be playing)' }
            else { 'Vigil' }
        } | ForEach-Object Name)
    if ($Running) { Show-Line 'Running' ($Running -join ', ') } else { Show-Line 'Running' 'No Unreal, Blender or Vigil process' }
    if ($Running -match '^(Unreal|Automation|dotnet|cl$|link$)') { Show-Line '' 'Wait for that build or editor to finish before starting another' }
}

Show-Section 'Machine' {
    $Free = [Math]::Round(([IO.DriveInfo]::new($Root.Substring(0, 1))).AvailableFreeSpace / 1GB, 1)
    Show-Line 'Disk' "$Free GiB free on $($Root.Substring(0, 2)) $(if ($Free -lt 14) { 'Too little: ' })Build.ps1 needs 14"
}

Show-Section 'Newest art review' {
    $Review = Get-ChildItem -Path (Join-Path $Root 'Saved\Next\Review\*.md') | Sort-Object LastWriteTime | Select-Object -Last 1
    if ($Review) { Show-Line $Review.BaseName "Saved\Next\Review\$($Review.Name), $(Format-Age $Review.LastWriteTime)" } else { Show-Line 'None' 'Saved\Next\Review is empty' }
}

Show-Section 'Pages in Docs, compared with the code' { Show-Drift $Root }
