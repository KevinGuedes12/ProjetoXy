param([string]$Output="build/metabolism.tsv")
$ErrorActionPreference="Stop"
"cenario n threads passos repeticoes ms_passo ms_s x MiB CPU_equivalente ATP_amol_cel glicose_amol_cel glicolise_final".Replace(" ","`t") | Set-Content -Encoding ascii $Output
foreach ($n in @(1,100,1000,10000,100000)) {
    $count=if ($n -le 1000) { 240 } elseif ($n -eq 10000) { 64 } else { 24 }
    $cases=@("ativo","escassez","equilibrio","perturbado","compartilhado")
    if ($n -eq 10000) { $cases+=@("fixo","transporte","soluvel","sem_Na") }
    foreach ($case in $cases) {
        $threads=if ($case -eq "ativo" -and $n -ge 1000) { @(4,2,1) } else { 4 }
        foreach($t in $threads) {
            $line=& build/core-release/xy_metabench.exe $n $case $t $count
            if ($LASTEXITCODE) {throw "Falha em $n $case $t"}
            $line | Add-Content -Encoding ascii $Output
            Write-Output $line
        }
    }
}
