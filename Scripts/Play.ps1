param()
$ErrorActionPreference='Stop'
$game='D:\GameDev\NightBlockWorkspace\outputs\NightBlock'
$stamp=Join-Path $game 'Saved\Packaged\build-info.json'
$standalone=Join-Path $game 'Saved\Packaged\Windows\NightBlock.exe'
$tracked=@(Get-ChildItem -LiteralPath (Join-Path $game 'Source'),(Join-Path $game 'Config'),(Join-Path $game 'Content') -Recurse -File)+@(Get-Item -LiteralPath (Join-Path $game 'NightBlock.uproject'))
$latest=$tracked |
    Where-Object { $_.Extension -in @('.cpp','.h','.inl','.cs','.ini','.uasset','.umap','.uproject') } |
    Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
$upToDate=$false
if((Test-Path -LiteralPath $stamp) -and (Test-Path -LiteralPath $standalone)) {
    $info=Get-Content -LiteralPath $stamp -Raw | ConvertFrom-Json
    $upToDate=([string]$info.sourceMaxTicks -eq [string]$latest.LastWriteTimeUtc.Ticks)
}
if($upToDate) {
    Start-Process -FilePath $standalone -WorkingDirectory (Split-Path $standalone) -ArgumentList ('-windowed -ForceRes -ResX=1280 -ResY=720 -NoSplash -UserDir="'+$game+'"')
} else {
    $editor='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
    Start-Process -FilePath $editor -WorkingDirectory $game -ArgumentList ('"'+$game+'\NightBlock.uproject" /Game/Maps/Prototype -game -windowed -ResX=1280 -ResY=720 -NoSplash -SkipZenStore')
}
