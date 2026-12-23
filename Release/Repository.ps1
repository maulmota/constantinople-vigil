# Shared by Save.ps1 and Installer.ps1. Where the private repository lives and how to reach it.
# The Git data is deliberately outside this folder. With a .git here, "git apply" run from a staged
# folder in Saved\Next reports success and changes nothing, which would silently lose other agents' work.
# cacert.pem beside the Git data is a current list of trusted certificate authorities, used by this repository.
# The list inside this PC's 2017 copy of Git no longer covers GitHub's download server.
$Repository='maulmota/constantinople-vigil'
$GitData='E:\Vigil-Repository\Unreal.git'
$WorkTree=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path

function Invoke-VigilGit {
    # Git writes progress to stderr, which PowerShell 5.1 would otherwise turn into a failure.
    $Before=$ErrorActionPreference; $ErrorActionPreference='Continue'
    Push-Location -LiteralPath $WorkTree
    try { & git "--git-dir=$GitData" "--work-tree=$WorkTree" @args; $Code=$LASTEXITCODE }
    finally { Pop-Location; $ErrorActionPreference=$Before }
    if ($Code) {throw "git $($args[0]) failed with code $Code"}
}
