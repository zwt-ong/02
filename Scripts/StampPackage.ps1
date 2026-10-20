$ErrorActionPreference='Stop'
$game='D:\GameDev\NightBlockWorkspace\outputs\NightBlock'
$tracked=@(Get-ChildItem -LiteralPath (Join-Path $game 'Source'),(Join-Path $game 'Config'),(Join-Path $game 'Content') -Recurse -File)+@(Get-Item -LiteralPath (Join-Path $game 'NightBlock.uproject'))
$latest=$tracked |
    Where-Object {$_.Extension -in @('.cpp','.h','.inl','.cs','.ini','.uasset','.umap','.uproject')} |
    Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
$exe=Join-Path $game 'Saved\Packaged\Windows\NightBlock.exe'
if(-not (Test-Path -LiteralPath $exe)){throw 'Standalone executable is missing'}
$results=Join-Path $game 'Saved\QA\ActorsPackaged-results.txt'
if(-not (Test-Path $results) -or (Get-Content $results -Raw) -notmatch 'NB_ACTOR_QA: PASS'){throw 'Run packaged actor verification before stamping'}
@{sourceMaxTicks=[string]$latest.LastWriteTimeUtc.Ticks;verifiedAt=(Get-Date).ToUniversalTime().ToString('o');executable=$exe} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $game 'Saved\Packaged\build-info.json') -Encoding utf8
Write-Output 'Fast package stamp saved.'
