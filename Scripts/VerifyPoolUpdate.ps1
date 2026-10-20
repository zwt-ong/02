param([ValidateSet('Break','Guide','Placement','PlacementCue','Roll','Pocket','Ease','Draw','Follow','LeftSpin','RightSpin')][string[]]$Modes=@('Break','Guide'),[string]$Executable='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',[switch]$Packaged)
$ErrorActionPreference='Stop'
$game=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$project=Join-Path $game 'NightBlock.uproject'
$exe=$Executable
$spinFlags=@{Draw='-NBSpinDrawQA';Follow='-NBSpinFollowQA';LeftSpin='-NBSpinLeftQA';RightSpin='-NBSpinRightQA'}
foreach($mode in $Modes) {
    $log=Join-Path $game ('Saved\Logs\Pool'+$mode+'Review.log')
    if(Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
    $start=Get-Date
    $flags=if($mode -eq 'Break') { '-NBPoolAuto -NBBreakQA' } elseif($mode -eq 'Roll') { '-NBPoolAuto' } elseif($mode -eq 'Ease') { '-NBPoolAuto -NBPocketEaseQA' } elseif($mode -eq 'Pocket') { '-NBPocketQA' } elseif($mode -like 'Placement*') { '-NBPlacementQA' } else { '' }
    if($spinFlags.ContainsKey($mode)) { $flags='-NBPoolAuto '+$spinFlags[$mode] }
    $top=if($mode -eq 'PlacementCue') { '' } else { '-NBPoolTop' }
    $prefix=if($Packaged){''}else{'"'+$project+'" /Game/Maps/Prototype '}
    $arguments=$prefix+'-game -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -NoSplash -unattended -NBPoolQA -NBPoolCapture -UserDir="'+$game+'" -abslog="'+$log+'" '+$flags+' '+$top
    $p=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
    try {
        $ok=$false
        while(((Get-Date)-$start).TotalSeconds -lt 120) {
            if($p.HasExited) { throw ('Pool '+$mode+' review closed early') }
            $text=if(Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw } else { '' }
            $file=Join-Path $game 'Saved\QA\pool-frame.png'
            $ready=(Test-Path -LiteralPath $file) -and ((Get-Item -LiteralPath $file).LastWriteTime -gt $start) -and ($text -match 'Screenshot.*taken with size|High resolution screenshot saved')
            if($mode -eq 'Break') { $ready=$ready -and ($text -match 'NB_BREAK_QA: PASS') -and ($text -match 'NB_POOL_CONTROLS_QA: PASS') -and ($text -match 'NB_POOL_ROLL_QA: PASS') }
            if($mode -eq 'Break') { $ready=$ready -and ($text -match 'NB_BREAK_WAVE_QA: PASS') }
            if($mode -in @('Roll','Ease')) { $ready=$ready -and ($text -match 'NB_POOL_QA: PASS') -and ($text -match 'NB_POOL_CONTROLS_QA: PASS') -and ($text -match 'NB_POOL_ROLL_QA: PASS') }
            if($mode -in @('Break','Roll','Ease')) { $ready=$ready -and ($text -match 'NB_POOL_CHARGE_QA: PASS') }
            if($mode -eq 'Ease') { $ready=$ready -and ($text -match 'NB_POCKET_EASE_QA: PASS') }
            if($spinFlags.ContainsKey($mode)) { $ready=$ready -and ($text -match 'NB_SPIN_TIP_QA: PASS') -and ($text -match 'NB_SPIN_QA: PASS') -and ($text -match 'NB_POOL_QA: PASS') -and ($text -match 'NB_POOL_ROLL_QA: PASS') -and ($text -match 'NB_POOL_CHARGE_QA: PASS') -and ($text -match 'NB_POOL_CONTROLS_QA: PASS') }
            if($mode -like 'Placement*') { $ready=$ready -and ($text -match 'NB_PLACEMENT_QA: PASS') }
            if($text -match 'NB_BREAK_QA: FAIL|NB_BREAK_WAVE_QA: FAIL|NB_POOL_QA: FAIL|NB_POOL_CONTROLS_QA: FAIL|NB_POOL_ROLL_QA: FAIL|NB_PLACEMENT_QA: FAIL|NB_POOL_CHARGE_QA: FAIL|NB_POCKET_EASE_QA: FAIL|NB_SPIN_QA: FAIL|NB_SPIN_TIP_QA: FAIL|Failed to compile Material') { throw ('Pool '+$mode+' review failed; inspect '+$log) }
            if($ready) {
                Copy-Item -LiteralPath $file -Destination (Join-Path $game ('Preview_Pool_'+$mode+'.png')) -Force
                if($mode -eq 'Break') {
                    $impact=Join-Path $game 'Saved\QA\break-impact-frame.png'
                    if((Test-Path -LiteralPath $impact) -and ((Get-Item -LiteralPath $impact).LastWriteTime -gt $start)) { Copy-Item -LiteralPath $impact -Destination (Join-Path $game 'Preview_Pool_BreakImpact.png') -Force }
                }
                if($spinFlags.ContainsKey($mode)) {
                    $effect=Join-Path $game 'Saved\QA\spin-frame.png'
                    if((Test-Path -LiteralPath $effect) -and ((Get-Item -LiteralPath $effect).LastWriteTime -gt $start)) { Copy-Item -LiteralPath $effect -Destination (Join-Path $game ('Preview_Pool_'+$mode+'_Effect.png')) -Force }
                }
                $text -split "`n" | Where-Object { $_ -match 'NB_BREAK_QA:|NB_BREAK_WAVE_QA:|NB_POOL_QA:|NB_POOL_CONTROLS_QA:|NB_PLACEMENT_QA:|NB_POOL_ROLL_QA:|NB_POOL_CHARGE_QA:|NB_POCKET_EASE_QA:|NB_SPIN_QA:|NB_SPIN_TIP_QA:|Screenshot.*taken with size' } | Tee-Object -FilePath (Join-Path $game ('Saved\QA\pool-'+$mode+'-results.txt'))
                $ok=$true;break
            }
            Start-Sleep -Seconds 2
        }
        if(-not $ok) { throw ('Pool '+$mode+' review timed out') }
    } finally {
        if(-not $p.HasExited) { Stop-Process -Id $p.Id }
    }
}
Write-Output 'POOL_UPDATE_REVIEW_OK'
