<#
.SYNOPSIS
Build one Windows installer from the installed game in Playtest\Windows, ready to send to players.
.DESCRIPTION
Only uses a game that Tools\Promote.ps1 has tested and installed, and checks every file against its record first.
The result goes to Saved\Installer. Nothing in Playtest or in any player save is changed.
.EXAMPLE
.\Release\Installer.ps1
.EXAMPLE
.\Release\Installer.ps1 -Publish
Also upload it to the private GitHub repository as a release.
#>
[CmdletBinding()]
param(
    [ValidatePattern('^(V\d+[a-z]?)?$')][string]$Label='',
    [switch]$Publish,
    [string]$Compiler='F:\DevTools\InnoSetup7\ISCC.exe',
    [string]$Redist='F:\DevTools\VS2026\BuildTools\VC\Redist\MSVC'
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2.0
$Root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$Package=Join-Path $Root 'Playtest\Windows'
$Output=Join-Path $Root 'Saved\Installer'
$Pages=Join-Path $Output 'Pages'
if (!(Test-Path -LiteralPath $Compiler)) {throw "Inno Setup 7 is not at $Compiler. Get it from https://jrsoftware.org/isdl.php or pass -Compiler."}
if ((Get-PSDrive -Name $Root.Substring(0,1)).Free -lt 3GB) {throw 'Free at least 3 GiB before building an installer.'}

# The game must be exactly what passed its tests.
$Index=Join-Path $Package 'Vigil-package.json'
if (!(Test-Path -LiteralPath $Index)) {throw 'No tested game in Playtest\Windows. Run Tools\Promote.ps1 first.'}
$Text=[IO.File]::ReadAllText($Index)
$Record=$Text | ConvertFrom-Json
$Found=@(Get-ChildItem -LiteralPath $Package -Recurse -File -Force | Where-Object {$_.FullName -ne $Index})
if ($Found.Count -ne $Record.files.Count) {throw "Playtest\Windows has $($Found.Count) files and its record lists $($Record.files.Count). Promote it again."}
foreach ($Line in $Record.files) {
    if ($Line -notmatch '^(.+) (\d+) ([0-9A-F]{64})$') {throw "Unreadable package record: $Line"}
    $Name,$Size,$Hash=$Matches[1],[long]$Matches[2],$Matches[3]
    $File=Get-Item -LiteralPath (Join-Path $Package $Name)
    if ($File.Length -ne $Size -or (Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash -ne $Hash) {throw "$Name has changed since it was tested."}
}
if (!$Label) {
    $Label=[regex]::Matches($Text,'"\w+":\s*"\w*?(V\d+[a-z]?)"') | ForEach-Object {$_.Groups[1].Value} | Group-Object | Sort-Object Count -Descending | Select-Object -First 1 -ExpandProperty Name
    if (!$Label) {throw 'The package record has no version label. Pass one, for example -Label V18.'}
}
[void]($Label -match '^V(\d+)([a-z]?)$')
$Numeric='{0}.{1}.0.0' -f $Matches[1],$(if ($Matches[2]) {[int][char]$Matches[2]-96} else {0})
Write-Host "Checked $($Record.files.Count) files of $Label."

# Microsoft allows these files to be shipped beside a game. They save players a separate download.
$Runtime=Get-ChildItem -Path (Join-Path $Redist '*\x64\Microsoft.VC*.CRT') -Directory | Sort-Object FullName | Select-Object -Last 1
if (!$Runtime) {throw "No Visual C++ runtime under $Redist. Pass -Redist."}
foreach ($File in (Get-ChildItem -LiteralPath $Runtime.FullName -Filter *.dll)) {
    if ((Get-AuthenticodeSignature -LiteralPath $File.FullName).Status -ne 'Valid') {throw "Unsigned runtime file $($File.FullName)"}
}

# Player pages, without the parts that only make sense on the development PC.
[void][IO.Directory]::CreateDirectory($Pages)
$Guide=[IO.File]::ReadAllText((Join-Path $Package 'Playing.md')) -replace "`r",''
$Opening='(?s)\n\nStart \*\*Play Vigil \(Unreal\)\.cmd\*\*.*?(?=\n\n## )'
$Import='(?s)\n## Bring your browser fighters\n.*?(?=\nSee \*\*CREDITS\.md\*\*)'
foreach ($Part in $Opening,$Import) {
    if ($Guide -notmatch $Part) {throw 'Playing.md has been reworded. Update the patterns for How to play.txt in Release\Installer.ps1.'}
}
$Guide=$Guide -replace $Opening,"`n`nStart Vigil from the Start menu or the desktop shortcut. This is version $Label. To play together, everyone needs the same version."
$Guide=$Guide -replace $Import,"`nYour saves are in %LOCALAPPDATA%\Vigil\Saved\SaveGames. Updating or removing the game leaves them there.`n"
$Guide=$Guide -replace '\*\*CREDITS\.md\*\*','Credits.txt' -replace '\*\*',''
if ($Guide.Contains('.cmd') -or $Guide.Contains('launcher')) {throw 'How to play.txt still mentions the development launcher. Update Release\Installer.ps1.'}
$Credits=[IO.File]::ReadAllText((Join-Path $Package 'CREDITS.md')) -replace "`r",''
if (!$Credits.Contains('trademark of Epic Games')) {
    $Credits+="`nConstantinople: Vigil uses Unreal(R) Engine. Unreal(R) is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal(R) Engine, Copyright 1998 - $((Get-Date).Year), Epic Games, Inc. All rights reserved.`n"
}
$Encoding=[Text.UTF8Encoding]::new($true)
[IO.File]::WriteAllText((Join-Path $Pages 'How to play.txt'),($Guide -replace "`n","`r`n"),$Encoding)
[IO.File]::WriteAllText((Join-Path $Pages 'Credits.txt'),($Credits -replace "`n","`r`n"),$Encoding)

(Get-Process -Id $PID).PriorityClass='BelowNormal'
$Log=Join-Path $Output "$Label.log"
Write-Host "Building the $Label installer. This takes a few minutes."
& $Compiler /Qp "/DLabel=$Label" "/DNumeric=$Numeric" "/DPackage=$Package" "/DRuntime=$($Runtime.FullName)" "/DPages=$Pages" "/DOutput=$Output" (Join-Path $PSScriptRoot 'Vigil.iss') | Out-File -LiteralPath $Log -Encoding utf8
if ($LASTEXITCODE) {Get-Content -LiteralPath $Log -Tail 12; throw "The installer did not build. See $Log"}
$Setup=Join-Path $Output "Vigil-$Label-Setup.exe"
$Digest=(Get-FileHash -LiteralPath $Setup -Algorithm SHA256).Hash
[IO.File]::WriteAllText("$Setup.sha256","$Digest  Vigil-$Label-Setup.exe`n")
Write-Host ('Built {0} ({1:N0} MB)' -f $Setup,((Get-Item -LiteralPath $Setup).Length/1MB))

if ($Publish) {
    if ((Get-Item -LiteralPath $Setup).Length -ge 2GB) {throw 'GitHub releases take files under 2 GiB.'}
    . (Join-Path $PSScriptRoot 'Repository.ps1')
    $Tag=$Label.ToLowerInvariant()
    if (!(Invoke-VigilGit ls-remote --tags origin "refs/tags/$Tag")) {throw "Tag the source first: .\Release\Save.ps1 -Message '...' -Tag $Tag"}
    $Notes=Join-Path $Output "$Label.notes.md"
    [IO.File]::WriteAllText($Notes,([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Notes.md')) -replace '\{LABEL\}',$Label -replace '\{SHA256\}',$Digest))
    & gh release create $Tag $Setup --repo $Repository --verify-tag --title "Constantinople: Vigil $Label" --notes-file $Notes
    if ($LASTEXITCODE) {throw 'GitHub did not accept the release.'}
}
