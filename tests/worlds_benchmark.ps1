param([string]$Folder="etapa14-3/dados",[string[]]$Cases=@("256x256x20","512x512x100","512x1024x500","1024x1024x20","1024x1024x100","1024x1024x500","1024x1024x1000","1024x1024x5000","2048x2048x100","2048x4096x1000","4096x4096x100","4096x4096x5000"))
$ErrorActionPreference="Stop"
$root=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$out="$root/documentation/$Folder"
[void][IO.Directory]::CreateDirectory($out)
foreach($item in $Cases) {
    $parts=$item.Split("x")
    $log="$root/build/meas-$item.log"
    $argv='--path "{0}/game" --script "{0}/tests/worlds_benchmark.gd" --max-fps 90 --log-file "{1}" --quit-after 20000 -- "{2}" {3} {4} {5}' -f $root,$log,$out,$parts[0],$parts[1],$parts[2]
    $process=Start-Process -FilePath "$root/.tools/godot/Godot_v4.8-stable_win64.exe" -ArgumentList $argv -WindowStyle Hidden -PassThru -Wait
    if($process.ExitCode -ne 0 -or !(Select-String -LiteralPath $log -Pattern "XY_BENCH PASS")) {
        Get-Content -LiteralPath $log -Tail 12
        throw "Falha em $item"
    }
    Write-Output "OK $item"
}
