param([ValidateSet('air','water','climate','soil','biomes','speed141','speed142')] [string] $EnvironmentModel, [ValidateSet('baseline', 'final')] [string] $Solar, [switch] $Physics, [switch] $Thermal, [switch] $Persistence,
    [ValidateSet('baseline', 'final')] [string] $Chemistry, [string] $ProjectDirectory)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$game = if ($ProjectDirectory) { (Resolve-Path -LiteralPath $ProjectDirectory).Path } else { Join-Path $root 'game' }
$executable = Join-Path $root '.tools\godot\Godot_v4.8-stable_win64.exe'
$smoke = Join-Path $PSScriptRoot 'godot_smoke.gd'
$output = Join-Path $root 'build\matter-game-benchmark'
if ($EnvironmentModel) {
    $smoke = Join-Path $PSScriptRoot 'environment_render.gd'
    if ($EnvironmentModel -in @('speed141','speed142')) { $smoke = Join-Path $PSScriptRoot 'speed_render.gd' }
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $output = Join-Path $root "build\$EnvironmentModel-render-$stamp"
} elseif ($Solar) {
    $smoke = Join-Path $PSScriptRoot 'solar_render.gd'
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $output = Join-Path $root "build\solar-$Solar-$stamp"
} elseif ($Chemistry) {
    $smoke = Join-Path $PSScriptRoot 'chemistry_render.gd'
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $output = Join-Path $root "build\chemistry-$Chemistry-$stamp"
} elseif ($Persistence) {
    $smoke = Join-Path $PSScriptRoot 'persistence_smoke.gd'
    $output = Join-Path $root 'build\persistence-game-benchmark'
} elseif ($Thermal) {
    $smoke = Join-Path $PSScriptRoot 'thermal_smoke.gd'
    $output = Join-Path $root 'build\thermal-game-benchmark'
} elseif ($Physics) {
    $smoke = Join-Path $PSScriptRoot 'physics_smoke.gd'
    $output = Join-Path $root 'build\physics-game-benchmark'
}
[void][System.IO.Directory]::CreateDirectory($output)
$log = Join-Path $output 'godot.log'
$marker = Join-Path $output 'game-phase.txt'
if (Test-Path -LiteralPath $marker) {
    Remove-Item -LiteralPath $marker
}

$cap = if ($Chemistry -or $Solar -or $EnvironmentModel) { 0 } else { 120 }
$arguments = '--path "{0}" --script "{1}" --disable-vsync --max-fps {4} --log-file "{2}" -- "{3}"' -f $game, $smoke, $log, $output, $cap
if ($EnvironmentModel -eq 'speed142') { $arguments += ' speed142' }
$process = Start-Process -FilePath $executable -ArgumentList $arguments -WorkingDirectory $game -WindowStyle Hidden -PassThru
$handle = $process.Handle
$timer = [Diagnostics.Stopwatch]::StartNew()
$samples = [Collections.Generic.List[object]]::new()
$phase = 'startup'

while (-not $process.HasExited) {
    if ($timer.Elapsed.TotalSeconds -gt 120) {
        Stop-Process -Id $process.Id
        throw 'Tempo limite da medicao grafica atingido.'
    }
    try {
        $reported = Get-Content -LiteralPath $marker -ErrorAction SilentlyContinue
        if ($reported) {
            $phase = $reported
        }
        $process.Refresh()
        $samples.Add([pscustomobject]@{
            time_ms = [math]::Round($timer.Elapsed.TotalMilliseconds)
            phase = $phase
            working_set_bytes = $process.WorkingSet64
            peak_working_set_bytes = $process.PeakWorkingSet64
            private_bytes = $process.PrivateMemorySize64
            processor_time_ms = $process.TotalProcessorTime.TotalMilliseconds
        })
    } catch [System.InvalidOperationException] {
        if (-not $process.HasExited) { throw }
    }
    Start-Sleep -Milliseconds 60
}

$samples | Export-Csv -LiteralPath (Join-Path $output 'process.csv') -NoTypeInformation
$process.WaitForExit()
if (($null -ne $process.ExitCode -and $process.ExitCode -ne 0) -or -not (Select-String -LiteralPath $log -Pattern '^XY_SMOKE PASS$' -Quiet) -or
    (Select-String -LiteralPath $log -Pattern '^SCRIPT ERROR:|^ERROR: Invalid polygon data' -Quiet)) {
    Get-Content -LiteralPath $log
    throw 'A verificacao grafica do Godot falhou.'
}
Get-Content -LiteralPath $log | Where-Object { $_ -match 'OpenGL API|^XY_' }
$samples | Group-Object phase | ForEach-Object {
    $peak = ($_.Group | Measure-Object -Property peak_working_set_bytes -Maximum).Maximum
    $working = ($_.Group | Measure-Object -Property working_set_bytes -Average).Average
    $private = ($_.Group | Measure-Object -Property private_bytes -Maximum).Maximum
    $first = $_.Group[0]
    $last = $_.Group[-1]
    $duration = $last.time_ms - $first.time_ms
    [pscustomobject]@{
        Phase = $_.Name
        Samples = $_.Count
        MeanWorkingSetMiB = [math]::Round($working / 1MB, 2)
        PeakWorkingSetMiB = [math]::Round($peak / 1MB, 2)
        MaxPrivateMiB = [math]::Round($private / 1MB, 2)
        CPUCorePercent = if ($duration -gt 0) {
            [math]::Round(100 * ($last.processor_time_ms - $first.processor_time_ms) / $duration, 1)
        } else { $null }
    }
} | Format-Table -AutoSize
