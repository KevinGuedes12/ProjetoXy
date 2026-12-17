param([string]$Output="build/cells152.tsv")
$ErrorActionPreference="Stop"
$exe="build/core-release/xy_cellbench.exe"
("workload count threads adaptive batches ms_step ms_sim_s speed rss_mib peak_mib bytes_cell cpu_pct atp_amol_first" -replace " ",[char]9) | Set-Content -Encoding ascii $Output
function Measure-CellSystem($n,$workload,$threads,$adaptive) {
    $line=& $exe $n $workload $threads $adaptive
    if($LASTEXITCODE -ne 0) {throw "Benchmark $n $workload $threads $adaptive (exit $LASTEXITCODE)"}
    Add-Content -Encoding ascii $Output $line
}
foreach($n in 1,100,1000,10000,100000) {
    foreach($kind in "stable","active","shock") {
        foreach($t in 1,4) {
            foreach($mode in 0,1) { Measure-CellSystem $n $kind $t $mode }
        }
    }
}
foreach($kind in "diffusion","channel","pump") {
    Measure-CellSystem 10000 $kind 1 0
}
foreach($n in 0,100,1000) {
    1..3 | ForEach-Object {
        $line=& $exe $n world 4 1
        if($LASTEXITCODE -ne 0){throw "World $n"}
        $line
    }
}
