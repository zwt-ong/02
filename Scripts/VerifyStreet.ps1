$ErrorActionPreference='Stop'
$game=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$project=Join-Path $game 'NightBlock.uproject'
$exe='D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$qa=Join-Path $game 'Saved\QA'
New-Item -ItemType Directory -Path $qa -Force | Out-Null
function Run-Review([string]$Name,[string]$Flags,[string]$Expected,[string]$Screenshot='') {
    $log=Join-Path $game ('Saved\Logs\'+$Name+'.log')
    if(Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
    $start=Get-Date
    $arguments='"'+$project+'" /Game/Maps/Prototype -game -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -NoSplash -unattended -stdout -FullStdOutLogOutput -abslog="'+$log+'" '+$Flags
    $p=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
    try {
        $ok=$false
        while(((Get-Date)-$start).TotalSeconds -lt 120) {
            if($p.HasExited) { throw ($Name+' exited before review completed') }
            $text=if(Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Raw } else { '' }
            $ready=$text -match $Expected
            if($Screenshot) {
                $file=Join-Path $qa $Screenshot
                $ready=$ready -and (Test-Path -LiteralPath $file) -and ((Get-Item -LiteralPath $file).LastWriteTime -gt $start) -and ($text -match 'Screenshot.*taken with size')
            }
            if($ready) {
                if($text -match 'missing usage flag|Failed to compile Material|LogTemp: Error: NB_STREET|NB_STREET_QA: FAIL|NB_POOL_QA: FAIL|NB_POOL_CONTROLS_QA: FAIL') { throw ($Name+' reported a rendering or gameplay failure') }
                $text -split "`n" | Where-Object { $_ -match 'NB_STREET_READY|NB_STREET_QA:|NB_POOL_QA:|NB_POOL_CONTROLS_QA:|Screenshot.*taken with size' } | Tee-Object -FilePath (Join-Path $qa ($Name+'-results.txt'))
                $ok=$true;break
            }
            Start-Sleep -Seconds 2
        }
        if(-not $ok) { throw ($Name+' timed out; inspect '+$log) }
    } finally {
        if(-not $p.HasExited) { Stop-Process -Id $p.Id }
    }
}
Run-Review 'StreetPoolRegression' '-NBPoolQA -NBPoolAuto -NBPoolTop' 'NB_POOL_CONTROLS_QA: PASS'
Run-Review 'StreetRuntime' '-NBStreetQA' 'NB_STREET_QA: PASS' 'street-frame.png'
Copy-Item -LiteralPath (Join-Path $qa 'street-frame.png') -Destination (Join-Path $game 'Preview_Street.png') -Force
Write-Output 'STREET_AND_POOL_REVIEW_OK'
