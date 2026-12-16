param([int]$Size=4096,[int]$Seconds=86400,[int]$Threads=4,[string]$Name='day142',[switch]$Reference)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:PATH="$env:ProgramFiles\JetBrains\CLion 2026.2.1\bin\mingw\bin;$env:PATH"
$exe=Join-Path $root 'build\core-release\xy_headless.exe'
$log=Join-Path $root "build\$Name.log"
$options="$Size $Seconds $Threads"
if ($Reference) { $options+=" reference" }
$p=Start-Process -FilePath $exe -ArgumentList $options -PassThru -WindowStyle Hidden -RedirectStandardOutput $log -RedirectStandardError "$log.err"
# Keep the native process handle open while sampling in Windows PowerShell.
$handle=$p.Handle
$timer=[Diagnostics.Stopwatch]::StartNew()
$rows=while(-not $p.HasExited) {
    $p.Refresh()
    try {
        [pscustomobject]@{wall_ms=$timer.ElapsedMilliseconds; cpu_ms=$p.TotalProcessorTime.TotalMilliseconds; rss=$p.WorkingSet64; peak=$p.PeakWorkingSet64}
    } catch [System.InvalidOperationException] {if(-not $p.HasExited){throw}}
    Start-Sleep -Milliseconds 250
}
$p.WaitForExit()
$rows | Export-Csv -NoTypeInformation -LiteralPath "$log.csv"
Get-Content -LiteralPath $log -Tail 11
$target=[long]$Seconds*60
$final=Select-String -LiteralPath $log -Pattern " tick=$target wet=" -Quiet
$timed=Select-String -LiteralPath $log -Pattern "^wall=" -Quiet
if (($null -ne $p.ExitCode -and $p.ExitCode -ne 0) -or -not $final -or -not $timed -or (Get-Item -LiteralPath "$log.err").Length) {
    throw "Ensaio incompleto. Codigo $($p.ExitCode), alvo $target, concluido $final, medido $timed."
}
