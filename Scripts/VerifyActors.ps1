param([string]$Executable='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',[switch]$Packaged)
$ErrorActionPreference='Stop'
$game='D:\GameDev\NightBlockWorkspace\outputs\NightBlock'
$label=if($Packaged){'ActorsPackaged'}else{'ActorsEditor'}
$log=Join-Path $game ('Saved\Logs\'+$label+'.log')
if(Test-Path -LiteralPath $log){Remove-Item -LiteralPath $log}
$start=Get-Date;$timer=[Diagnostics.Stopwatch]::StartNew()
$prefix=if($Packaged){''}else{'"'+$game+'\NightBlock.uproject" /Game/Maps/Prototype '}
$arguments=$prefix+'-game -windowed -RenderOffscreen -ForceRes -ResX=1600 -ResY=900 -NoSplash -unattended -NBActorQA -UserDir="'+$game+'" -abslog="'+$log+'"'
$p=Start-Process -FilePath $Executable -ArgumentList $arguments -WindowStyle Hidden -PassThru
$readySeconds=$null
try {
    while($timer.Elapsed.TotalSeconds -lt 240) {
        $text=if(Test-Path -LiteralPath $log){Get-Content -LiteralPath $log -Raw}else{''}
        if($text -match 'NB_FIRST_FRAME' -and $null -eq $readySeconds){$readySeconds=[Math]::Round($timer.Elapsed.TotalSeconds,2)}
        if($text -match 'NB_(ACTOR|GAIT|HOLD|STREAM)_QA: FAIL|Fatal error:|Failed to compile Material'){throw ('Actor review failed: '+$log)}
        $ok=$text -match 'NB_ACTOR_QA: PASS' -and $text -match 'NB_GAIT_QA: PASS' -and $text -match 'NB_HOLD_QA: PASS' -and $text -match 'NB_STREAM_QA: PASS'
        foreach($name in @('fps','third')) {
            $file=Join-Path $game ('Saved\QA\actors-'+$name+'.png')
            $ok=$ok -and (Test-Path -LiteralPath $file) -and ((Get-Item -LiteralPath $file).LastWriteTime -gt $start)
        }
        if($ok){
            foreach($name in @('fps','third')){Copy-Item -LiteralPath (Join-Path $game ('Saved\QA\actors-'+$name+'.png')) -Destination (Join-Path $game ('Preview_Actors_'+$name+'.png')) -Force}
            $lines=$text -split "`n" | Where-Object {$_ -match 'NB_(FIRST_FRAME|ACTOR_QA|GAIT_QA|HOLD_QA|STREAM_QA)|Screenshot.*taken with size'}
            $lines | Tee-Object -FilePath (Join-Path $game ('Saved\QA\'+$label+'-results.txt'))
            'Observed ready seconds: '+$readySeconds | Tee-Object -FilePath (Join-Path $game ('Saved\QA\'+$label+'-startup.txt'))
            return
        }
        if($p.HasExited){throw 'Actor review closed before passing'}
        Start-Sleep -Seconds 1
    }
    throw 'Actor review timed out'
} finally {if(-not $p.HasExited){Stop-Process -Id $p.Id}}
