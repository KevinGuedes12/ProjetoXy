param([int]$Rounds=3)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'build\core-release\xy_tests.exe'
$rows = @()
foreach ($round in 1..$Rounds) {
    $file = Join-Path $root "build\water-days-$round.log"
    $proc = Start-Process -FilePath $exe -ArgumentList '--gtest_filter=Water.ThreeDaysClosedCycle' -PassThru -WindowStyle Hidden -RedirectStandardOutput $file
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while (-not $proc.HasExited) {
        try {
            $proc.Refresh()
            $rows += [pscustomobject]@{ round=$round; wall_ms=$timer.ElapsedMilliseconds; cpu_ms=$proc.TotalProcessorTime.TotalMilliseconds; rss=$proc.WorkingSet64; private_bytes=$proc.PrivateMemorySize64; peak=$proc.PeakWorkingSet64 }
        } catch [System.InvalidOperationException] { if (-not $proc.HasExited) {throw} }
        Start-Sleep -Milliseconds 75
    }
    $proc.WaitForExit()
    if (-not (Select-String -LiteralPath $file -Pattern "PASSED" -Quiet) -or -not (Select-String -LiteralPath $file -Pattern 'ticks=15552000' -Quiet)) {throw 'Ensaio incompleto.'}
    Get-Content $file | Select-String 'hour=72|PASSED'
}
$rows | Export-Csv (Join-Path $root 'documentation\water-days.csv') -NoTypeInformation
