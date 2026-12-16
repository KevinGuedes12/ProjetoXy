param([ValidateSet("biomes","audit141","audit142")] [string]$Name="biomes")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'build\core-release\xy_tests.exe'
$file = Join-Path $root "build\$Name-year.log"
$old = $env:XY_YEAR
try {
    $env:XY_YEAR = 1
    $proc = Start-Process -FilePath $exe -ArgumentList '--gtest_filter=Biomes.PhysicalWeekOrFullYear' -PassThru -WindowStyle Hidden -RedirectStandardOutput $file
} finally { $env:XY_YEAR = $old }
$timer = [Diagnostics.Stopwatch]::StartNew()
$rows = while (-not $proc.HasExited) {
    $proc.Refresh()
    try {
        [pscustomobject]@{wall_ms=$timer.ElapsedMilliseconds; cpu_ms=$proc.TotalProcessorTime.TotalMilliseconds; rss=$proc.WorkingSet64; private_bytes=$proc.PrivateMemorySize64; peak=$proc.PeakWorkingSet64}
    } catch [System.InvalidOperationException] { if (-not $proc.HasExited) {throw} }
    Start-Sleep -Milliseconds 200
}
$proc.WaitForExit()
Get-Content -LiteralPath $file
if (-not (Select-String -LiteralPath $file -Pattern 'PASSED' -Quiet) -or -not (Select-String -LiteralPath $file -Pattern 'day=365' -Quiet)) {throw 'Ensaio incompleto.'}
$rows | Export-Csv (Join-Path $root "documentation\$Name-year.csv") -NoTypeInformation
Get-Content -LiteralPath $file | Where-Object { $_ -match '^XY_DAY ' } | Set-Content (Join-Path $root "documentation\$Name-year.txt") -Encoding ascii
