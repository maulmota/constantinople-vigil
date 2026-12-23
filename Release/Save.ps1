<#
.SYNOPSIS
Save this folder to the private GitHub repository.
.DESCRIPTION
Commits every change that .gitignore does not exclude, then pushes it. Run it when a version has landed,
not after every edit and not while Status.ps1 shows one being merged. Each changed model, texture or sound bank counts against GitHub's 10 GiB of free
large-file storage.
.EXAMPLE
.\Release\Save.ps1 -Message 'V20: weapon refits and a walkable hub' -Tag v20
.EXAMPLE
.\Release\Save.ps1 -Message 'Reword the player guide' -Only Playing.md
Save some files and leave everyone else's unfinished edits alone.
.EXAMPLE
.\Release\Save.ps1 -Preview
Show what would be saved, and change nothing.
#>
[CmdletBinding()]
param([string]$Message='',[ValidatePattern('^(v\d+[a-z]?)?$')][string]$Tag='',[string[]]$Only=@(),[switch]$Preview)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'Repository.ps1')
if (!(Test-Path -LiteralPath $GitData)) {throw "No Git data at $GitData. See Release\README.md to set it up again."}
if ($Preview) {Invoke-VigilGit status --short; return}
if (!$Message) {throw "Say what changed: .\Release\Save.ps1 -Message '...'"}
$Paths=if ($Only) {$Only} else {@('.')}
Invoke-VigilGit reset -q
Invoke-VigilGit add -A -- @Paths
# GitHub refuses any ordinary file over 100 MB, so catch it before the commit.
$Large=@(Invoke-VigilGit ls-files -s | ForEach-Object {($_ -split ' ')[1]} |
    & git "--git-dir=$GitData" cat-file '--batch-check=%(objectname) %(objectsize)' | Where-Object {[long]($_ -split ' ')[1] -gt 95MB})
if ($Large) {throw "A file over 95 MB is not covered by .gitattributes. Add its type there. Objects: $($Large -join ', ')"}
# Pass the message in a file, because PowerShell 5.1 breaks arguments that contain quotes.
$Note=Join-Path $GitData 'VIGIL_MESSAGE'
[IO.File]::WriteAllText($Note,$Message)
if (Invoke-VigilGit diff --cached --name-only) {Invoke-VigilGit commit -q -F $Note} else {Write-Host 'Nothing new to commit.'}
if ($Tag -and !(Invoke-VigilGit tag -l $Tag)) {Invoke-VigilGit tag -a $Tag -F $Note}
Invoke-VigilGit push origin HEAD:main
if ($Tag) {Invoke-VigilGit push origin "refs/tags/$Tag"}
Invoke-VigilGit log --oneline -1
