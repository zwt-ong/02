param([string]$Executable='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',[switch]$Packaged)
$ErrorActionPreference='Stop'
$game='D:\GameDev\NightBlockWorkspace\outputs\NightBlock'
$exe=$Executable
$log=Join-Path $game 'Saved\Logs\VehicleReview.log'
$frame=Join-Path $game 'Saved\QA\car-frame.png'
$cockpit=Join-Path $game 'Saved\QA\car-cockpit.png'
$start=Get-Date
if(Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
$prefix=if($Packaged){''}else{'"'+$game+'\NightBlock.uproject" /Game/Maps/Prototype '}
$arguments=$prefix+'-game -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -NoSplash -unattended -NBCarQA -UserDir="'+$game+'" -abslog="'+$log+'"'
$process=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
try {
    $ok=$false
    while(((Get-Date)-$start).TotalSeconds -lt 120) {
        if($process.HasExited) { throw 'Vehicle review closed early' }
        $text=if(Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw } else { '' }
        if($text -match 'NB_CAR_QA: FAIL|NB_DRIFT_QA: FAIL|Fatal error:|Failed to compile Material') { throw ('Vehicle review failed: '+$log) }
        if($text -match 'NB_CAR_QA: PASS' -and $text -match 'NB_DRIFT_QA: PASS' -and $text -match 'Screenshot.*taken with size|High resolution screenshot saved' -and (Test-Path -LiteralPath $frame) -and ((Get-Item -LiteralPath $frame).LastWriteTime -gt $start) -and (Test-Path -LiteralPath $cockpit) -and ((Get-Item -LiteralPath $cockpit).LastWriteTime -gt $start)) {
            Copy-Item -LiteralPath $frame -Destination (Join-Path $game 'Preview_Car_RS6.png') -Force
            Copy-Item -LiteralPath $cockpit -Destination (Join-Path $game 'Preview_Car_RS6_Cockpit.png') -Force
            $text -split "`n" | Where-Object { $_ -match 'NB_CAR_QA:|NB_DRIFT_QA:|Screenshot.*taken with size' } | Tee-Object -FilePath (Join-Path $game 'Saved\QA\vehicle-results.txt')
            $ok=$true;break
        }
        Start-Sleep -Seconds 2
    }
    if(-not $ok) { throw 'Vehicle review timed out' }
} finally {
    if(-not $process.HasExited) { Stop-Process -Id $process.Id }
}
Write-Output 'VEHICLE_REVIEW_OK'
