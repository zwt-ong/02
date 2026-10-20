$ErrorActionPreference='Stop'
$game='D:\GameDev\NightBlockWorkspace\outputs\NightBlock'
$exe='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$log=Join-Path $game 'Saved\Logs\CityReview.log'
if(Test-Path -LiteralPath $log) {Remove-Item -LiteralPath $log}
$start=Get-Date
$arguments='"'+$game+'\NightBlock.uproject" /Game/Maps/Prototype -game -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -NoSplash -unattended -NBCityQA -abslog="'+$log+'"'
$process=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
try {
    $ok=$false
    while(((Get-Date)-$start).TotalSeconds -lt 240) {
        if($process.HasExited){throw 'City review closed early'}
        $text=if(Test-Path -LiteralPath $log){Get-Content -LiteralPath $log -Raw}else{''}
        if($text -match 'NB_CITY_QA: FAIL|NB_DRIVING_QA: FAIL|NB_TRAFFIC_QA: FAIL|NB_GARAGE_QA: FAIL|Fatal error:|Failed to compile Material'){throw ('City review failed: '+$log)}
        $ready=$text -match 'NB_CITY_QA: PASS' -and $text -match 'NB_DRIVING_QA: PASS' -and $text -match 'NB_TRAFFIC_QA: PASS' -and $text -match 'NB_GARAGE_QA: PASS'
        foreach($name in @('street','basketball','airport','highway','overview','garage','map')) {
            $file=Join-Path $game ('Saved\QA\city-'+$name+'.png')
            $ready=$ready -and (Test-Path -LiteralPath $file) -and ((Get-Item -LiteralPath $file).LastWriteTime -gt $start)
        }
        if($ready) {
            foreach($name in @('street','basketball','airport','highway','overview','garage','map')) {Copy-Item -LiteralPath (Join-Path $game ('Saved\QA\city-'+$name+'.png')) -Destination (Join-Path $game ('Preview_City_'+$name+'.png')) -Force}
            $text -split "`n" | Where-Object {$_ -match 'NB_CITY_QA:|NB_DRIVING_QA:|NB_TRAFFIC_QA:|NB_GARAGE_QA:|NB_CITY_READY|NB_TRAFFIC_READY|Screenshot.*taken with size'} | Tee-Object -FilePath (Join-Path $game 'Saved\QA\city-results.txt')
            $ok=$true;break
        }
        Start-Sleep -Seconds 2
    }
    if(-not $ok){throw 'City review timed out'}
} finally {if(-not $process.HasExited){Stop-Process -Id $process.Id}}
Write-Output 'CITY_REVIEW_OK'
