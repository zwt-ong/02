[CmdletBinding()]
param(
    [ValidateSet('Check','Build','Setup','Editor','Package')]
    [string]$Action = 'Check',
    [string]$EngineRoot = ''
)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
# The C: project entry is a junction after migration. Give UBT the physical D:
# path so its dependency cache does not treat every build as a different root.
$projectDirectory = Get-Item -LiteralPath $projectRoot
if ($projectDirectory.LinkType -eq 'Junction' -and $projectDirectory.Target) {
    $projectRoot = [IO.Path]::GetFullPath([string]@($projectDirectory.Target)[0])
}
$projectFile = Join-Path $projectRoot 'NightBlock.uproject'
if (-not $EngineRoot) {
    $candidates = @('D:\Epic Games\UE_5.8','D:\UE_5.8','C:\Program Files\Epic Games\UE_5.8')
    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath (Join-Path $candidate 'Engine\Binaries\Win64\UnrealEditor.exe')) {
            $EngineRoot = $candidate
            break
        }
    }
}
if ($EngineRoot) { $EngineRoot = [IO.Path]::GetFullPath($EngineRoot) }
$editor = if ($EngineRoot) { Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe' } else { '' }
$found = [bool]($editor -and (Test-Path -LiteralPath $editor))
if ($Action -eq 'Check') {
    [pscustomobject]@{Project=$projectFile; EngineFound=$found; EngineRoot=$EngineRoot}
    if (-not $found) { Write-Host 'UE not detected. Install UE 5.8 or pass -EngineRoot with your actual engine directory.' }
    $vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        & $vswhere -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    } else { Write-Host 'C++ toolchain not verified. See README for Visual Studio workloads.' }
    return
}
if (-not $found) { throw 'Cannot run this action: Unreal Engine not found. Supply -EngineRoot.' }
function Build-Editor {
    $build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
    & $build 'NightBlockEditor' 'Win64' 'Development' $projectFile '-WaitMutex' '-NoHotReload'
    if ($LASTEXITCODE -ne 0) { throw "Editor build failed ($LASTEXITCODE). See terminal and Saved/Logs." }
}
if ($Action -eq 'Build') { Build-Editor; return }
if ($Action -eq 'Setup') {
    Build-Editor
    $successFile = Join-Path $projectRoot 'Saved\bootstrap-success.txt'
    # Remove only this exact marker, never a directory or user assets.
    if (Test-Path -LiteralPath $successFile) { Remove-Item -LiteralPath $successFile }
    $commandlet = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $bootstrap = Join-Path $PSScriptRoot 'bootstrap.py'
    & $commandlet $projectFile "-ExecutePythonScript=$bootstrap" '-unattended' '-nop4' '-nosplash' '-stdout' '-FullStdOutLogOutput'
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $successFile)) { throw 'Asset setup failed. Check Saved/Logs/NightBlock.log.' }
    Write-Host 'Setup completed. Next run Project.ps1 -Action Editor with the same -EngineRoot.'
    return
}
if (-not (Test-Path -LiteralPath (Join-Path $projectRoot 'Content\Maps\Prototype.umap'))) { throw 'Run -Action Setup first.' }
if ($Action -eq 'Editor') {
    # Editor is the interactive application the user chose to open.
    & $editor $projectFile
    return
}
if ($Action -eq 'Package') {
    $automation = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
    $packageOutput = Join-Path $projectRoot 'Saved\Packaged'
    $env:uebp_LogFolder=Join-Path $projectRoot 'Saved\UATLogs'
    $env:uebp_FinalLogFolder=$env:uebp_LogFolder
    New-Item -ItemType Directory -Path $env:uebp_LogFolder -Force | Out-Null
    & $automation 'BuildCookRun' "-project=$projectFile" '-noP4' '-platform=Win64' '-clientconfig=Development' '-build' '-cook' '-stage' '-pak' '-iostore' '-AdditionalCookerOptions=-SkipZenStore' '-archive' "-archivedirectory=$packageOutput" '-utf8output'
    if ($LASTEXITCODE -ne 0) { throw "Packaging failed ($LASTEXITCODE)." }
    Write-Host "Package directory: $packageOutput"
}
