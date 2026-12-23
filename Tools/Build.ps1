[CmdletBinding()]
param(
    [ValidateSet('Editor','Game','Materials','Nave','Effects','Actors','CheckActors','Test','Cook','Stage','Package','RebuildAssets','All')]
    [string]$Task='Editor',
    [string]$Engine='F:\UE_5.9',
    [ValidateSet('Development','Shipping')][string]$Config='Development',
    [string]$Actors='',
    [switch]$Balance,
    [switch]$Reference,
    [int]$Jobs=3
)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$Project=(Resolve-Path -LiteralPath (Join-Path $Root 'Vigil.uproject')).Path
$Build=Join-Path $Engine 'Engine\Build\BatchFiles\Build.bat'
$UAT=Join-Path $Engine 'Engine\Build\BatchFiles\RunUAT.bat'
$Editor=Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Logs=Join-Path $Root 'Saved\BuildLogs'
[void][IO.Directory]::CreateDirectory($Logs)
$Jobs=[Math]::Max(1,[Math]::Min($Jobs,8))
function Assert-VigilRoom([int]$GiB=14) {
    $Volume=Get-PSDrive -Name $Root.Substring(0,1)
    $Free=[Math]::Round($Volume.Free/1GB,2)
    Write-Host "Build volume $($Volume.Name) has $Free GiB free."
    if ($Free -lt $GiB) {throw "Build reserve reached. This step needs $GiB GiB free."}
}
function Invoke-VigilJob([string]$Name,[string]$Tool,[string[]]$Arguments,[string]$Marker='') {
    Assert-VigilRoom
    $Log=Join-Path $Logs "$Name.txt"
    $Previous=$ErrorActionPreference
    $ErrorActionPreference='Continue'
    try {
        & $Tool @Arguments 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $Log
        $Code=$LASTEXITCODE
    } finally { $ErrorActionPreference=$Previous }
    if ($Code -ne 0) { throw "$Name returned $Code. See $Log" }
    if ($Marker -and !(Select-String -LiteralPath $Log -SimpleMatch -Pattern $Marker -Quiet)) {throw "Missing $Marker in $Log"}
    Assert-VigilRoom 10
}
# A copied source can be older than an existing object from the previous
# build. UBT compares timestamps. With a changed struct stride that can
# link old and new object code into a perfectly cookable but broken game.
function Get-VigilInputs {
    $Files=Get-ChildItem -LiteralPath (Join-Path $Root 'Source\Vigil') -File | Sort-Object Name
    $Index=[ordered]@{}
    foreach ($File in $Files) {
        if ($File.Extension -in '.h','.inl','.cpp','.cs') { $Index[$File.Name]=(Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash }
    }
    if (!$Index.Contains('VigilTypes.h') -or !$Index.Contains('Vigil.cpp')) { throw 'Missing Vigil game sources.' }
    return $Index
}
function Invoke-VigilBuild([string]$Target,[string]$Mode) {
    Assert-VigilRoom
    $Before=Get-VigilInputs
    $Manifest=Join-Path $Logs "$Target-$Mode.inputs.json"
    $Old=@{}
    if (Test-Path -LiteralPath $Manifest -PathType Leaf) {
        $Saved=Get-Content -LiteralPath $Manifest -Raw | ConvertFrom-Json
        foreach ($Item in $Saved.PSObject.Properties) { $Old[$Item.Name]=$Item.Value }
    }
    $Delta=@($Before.Keys | Where-Object { $Old[$_] -ne $Before[$_] })
    $Full=($Before.Count -ne $Old.Count) -or @($Delta | Where-Object { $_ -notlike '*.cpp' }).Count -gt 0
    $Program=if ($Target -eq 'VigilEditor') {'UnrealEditor'} else {'UnrealGame'}
    $Objects=Join-Path $Root "Intermediate\Build\Win64\x64\$Program\$Mode\Vigil"
    $Stale=@()
    if (($Full -or $Delta.Count) -and (Test-Path -LiteralPath $Objects -PathType Container)) {
        $Dir=Get-Item -LiteralPath $Objects
        while ($Dir.FullName -ne $Root) {
            if (!$Dir -or ($Dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Unexpected intermediate directory in $Objects" }
            $Dir=$Dir.Parent
        }
        # A changed inline implementation or presentation header often has
        # just one consumer. Use the compiler's include records, never dates.
        # New, removed or unaccounted inputs and incomplete records keep the
        # conservative whole-module refresh, including structure changes.
        $Rebuild=@{}
        foreach ($Changed in $Delta) { $Rebuild[$Changed]=$true }
        if ($Full -and $Before.Count -eq $Old.Count -and $Delta.Count -gt 0 -and
            !@($Delta | Where-Object { !$Old.ContainsKey($_) -or $_ -notmatch '\.(inl|h|cpp)$' }).Count) {
            $Needed=@{}
            foreach ($Changed in $Delta) {
                if ($Changed -notlike '*.cpp') { $Needed[(Join-Path $Root "Source\Vigil\$Changed")]=$false }
            }
            $Complete=$true
            foreach ($Object in Get-ChildItem -LiteralPath $Objects -File -Filter '*.cpp.obj') {
                $Receipt=Join-Path $Objects ($Object.BaseName+'.dep.json')
                if (!(Test-Path -LiteralPath $Receipt -PathType Leaf) -or
                    ((Get-Item -LiteralPath $Receipt).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                    $Complete=$false
                    break
                }
                try {
                    $Record=(Get-Content -LiteralPath $Receipt -Raw -Encoding utf8 | ConvertFrom-Json).Data
                    if (!$Record.Includes -or [IO.Path]::GetFileName($Record.Source) -ne $Object.BaseName) {
                        $Complete=$false
                        break
                    }
                    foreach ($Include in $Record.Includes) {
                        if ($Needed.ContainsKey($Include)) {
                            $Needed[$Include]=$true
                            $Rebuild[$Object.BaseName]=$true
                        }
                    }
                } catch { $Complete=$false; break }
            }
            if ($Complete -and $Needed.Values -notcontains $false) { $Full=$false }
        }
        # Invalidate only generated Vigil objects. Leave the engine,
        # the PCH, user source timestamps and working playtest intact.
        $Stale=@(Get-ChildItem -LiteralPath $Objects -Filter '*.cpp.obj' -File | Where-Object { $Full -or $Rebuild.ContainsKey($_.BaseName) })
        foreach ($Object in $Stale) {
            if ($Object.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unexpected linked object: $Object" }
            if ($Object.Name -notmatch '^[A-Za-z0-9_.-]+\.cpp\.obj$' -or $Object.DirectoryName -ne $Objects) {
                throw "Unexpected object path: $($Object.FullName)"
            }
            Remove-Item -LiteralPath $Object.FullName -ErrorAction Stop
        }
        Write-Host "Vigil source check refreshed $($Stale.Count) objects for $Target ($($Delta.Count) changed inputs)."
    }
    Invoke-VigilJob "$Target-$Mode" $Build @($Target,'Win64',$Mode,"-Project=$Project",'-WaitMutex','-NoHotReloadFromIDE',"-MaxParallelActions=$Jobs",'-NoUBA') 'Result: Succeeded'
    foreach ($Object in $Stale) {
        $Object.Refresh()
        if (!$Object.Exists -and $Before.Contains($Object.BaseName)) {
            throw "Object was not rebuilt: $($Object.FullName)"
        }
    }
    $Record=$Before | ConvertTo-Json -Compress
    if ($Record -cne (Get-VigilInputs | ConvertTo-Json -Compress)) { throw 'Vigil sources changed during compilation. Rebuild before cooking.' }
    [IO.File]::WriteAllText($Manifest,$Record,[Text.UTF8Encoding]::new($false))
}
function Invoke-VigilEditorStep([string]$Name,[string[]]$Commands,[string]$Marker) {
    $Options=@($Project,'-unattended','-nosplash','-nosound','-NoP4','-stdout','-FullStdOutLogOutput','-NoLiveCoding','-NoCrashDialog','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-abslog=$Logs\$Name.log")
    if ($Name -in 'Materials','Nave','Effects') { $Options+=@('-RenderOffscreen','-AllowCommandletRendering') }
    else { $Options+='-nullrhi' }
    Invoke-VigilJob $Name $Editor ($Options+$Commands) $Marker
}
function Invoke-VigilStage([bool]$Stage) {
    Assert-VigilRoom 17
    $Options=@('BuildCookRun',"-project=$Project",'-nop4','-utf8output','-unattended','-nocompileeditor','-skipbuildeditor','-platform=Win64',"-clientconfig=$Config",'-cook','-map=/Engine/Maps/Entry','-SkipCookingEditorContent','-AdditionalCookerOptions=-unattended')
    if ($Stage) {
        $Options+=@('-stage','-pak','-iostore','-compressed','-nodebuginfo','-unversionedcookedcontent')
    }
    Invoke-VigilJob "Cook-$Config" $UAT $Options 'BUILD SUCCESSFUL'
    if ($Stage) {
        # Development and Shipping must agree on the per-user destination even
        # when starting Vigil.exe directly or from a taskbar pin. Unreal looks
        # for this file before it initializes configuration, logs and saves.
        $Marker=Join-Path $Root 'Saved\StagedBuilds\Windows\Engine\Build\InstalledProjectBuild.txt'
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Marker))
        [IO.File]::WriteAllText($Marker,'Vigil Windows',[Text.Encoding]::ASCII)
    }
}
Push-Location -LiteralPath $Root
try {
    if ($Task -in 'Editor','All') { Invoke-VigilBuild 'VigilEditor' 'Development' }
    if ($Task -in 'RebuildAssets','All') {
        $Node=Join-Path $Root '..\Threejs\node_modules\node\bin\node.exe'
        Invoke-VigilJob 'PrepareNave' $Node @('--import','../Threejs/node_modules/tsx/dist/loader.mjs','Tools/Nave/export_nave.mjs')
        Invoke-VigilJob 'PrepareActors' $Node @((Join-Path $Root 'Tools\Actors\prepare.mjs'),'--all')
    }
    if ($Task -in 'Materials','RebuildAssets','All') {
        Invoke-VigilEditorStep 'Materials' @('-run=pythonscript',"-script=$Root\Tools\Art.py") 'VIGIL_ART_IMPORT_COMPLETE'
    }
    if ($Task -eq 'Nave') {
        Invoke-VigilEditorStep 'Nave' @('-run=pythonscript',"-script=$Root\Tools\Nave\import_nave.py") 'VIGIL_NAVE_IMPORTED'
    }
    if ($Task -eq 'Effects') {
        Invoke-VigilEditorStep 'Effects' @('-run=pythonscript',"-script=$Root\Tools\Effects\import_effects.py") 'VIGIL_FX_IMPORT_OK'
    }
    if ($Task -eq 'CheckActors') {
        Invoke-VigilEditorStep 'ActorCheck' @('-run=VigilActors','-CheckOnly') 'Vigil actor check complete'
    }
    if ($Task -in 'Actors','RebuildAssets','All') {
        $Options=@('-run=VigilActors')
        if ($Actors) { if ($Actors -notmatch '^[a-z0-9_,]+$') {throw 'Invalid actor list'}; $Options+="-Actors=$Actors" }
        Invoke-VigilEditorStep 'Actors' $Options 'Vigil actor import complete'
    }
    if ($Task -in 'Test','All') {
        $Options=@('-game','-VigilTests','-VigilLabel=EditorTests')
        if ($Balance) {$Options+='-VigilBalance'}
        if ($Reference) {
            # Regenerate the paired fixtures from the first game's sources.
            # Tests in a clean checkout must use the same tick and edge set.
            $Node=Join-Path $Root '..\Threejs\node_modules\node\bin\node.exe'
            $PreviousCache=$env:TSX_DISABLE_CACHE
            try {
                $env:TSX_DISABLE_CACHE='1'
                Invoke-VigilJob 'CombatReference' $Node @('..\Threejs\node_modules\tsx\dist\cli.mjs','Tools\Combat\Reference.mts') 'reference frames written'
            } finally { $env:TSX_DISABLE_CACHE=$PreviousCache }
            $Options+='-VigilCombatReference'
        }
        Invoke-VigilEditorStep 'Tests' $Options 'VIGIL_TESTS_PASS'
    }
    if ($Task -in 'Game','Stage','Package','All') { Invoke-VigilBuild 'Vigil' $Config }
    if ($Task -in 'Cook','Stage','Package','All') { Invoke-VigilStage ($Task -ne 'Cook') }
} finally {Pop-Location}
