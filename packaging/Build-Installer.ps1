# Windows PowerShell 5.1 or PowerShell 7, x64. Build xy_integration before packing.
param([string]$MinGW)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
Set-Location -LiteralPath $root
$compiler="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if (!(Test-Path -LiteralPath $compiler)) { throw 'Microsoft .NET Framework 4.x is required.' }
if (!$MinGW) {
    $cache=Select-String -LiteralPath 'build/release/CMakeCache.txt' -Pattern '^CMAKE_CXX_COMPILER_AR:FILEPATH='
    $MinGW=Split-Path -Parent (Split-Path -Parent ($cache.Line.Split('=')[-1]))
}
$version=([regex]::Match((Get-Content -LiteralPath game/project.godot -Raw),'config/version="(\d+\.\d+\.\d+)"')).Groups[1].Value
if(!$version) {throw 'Unknown game version.'}
$engine='Godot_v4.8-stable_win64'
$dll="xy_integration_$($version.Replace('.','_')).dll"
if(!(Select-String -LiteralPath game/xy.gdextension -Pattern $dll -SimpleMatch)) {throw 'Incorrect GDExtension version.'}
$work=Join-Path $root ('build\pack-'+[guid]::NewGuid().ToString('N'))
$stage=Join-Path $work 'app'
$dist=Join-Path $root 'dist'
$notices=Join-Path $stage 'licencas'
foreach ($dir in @($dist,$stage,"$stage\runtime","$stage\game\bin","$stage\game\.godot",$notices)) {
    [void][IO.Directory]::CreateDirectory($dir)
}
$source=[IO.File]::ReadAllText("$PSScriptRoot\Windows.cs").Replace('VERSION_NUMBER',$version)
function Build-Program([string]$output,[string]$code,[string[]]$switches) {
    [IO.File]::WriteAllText("$work\Windows.cs",$code,[Text.UTF8Encoding]::new($true))
    & $compiler /nologo /target:winexe /platform:x64 /optimize+ /reference:System.IO.Compression.dll /reference:Microsoft.CSharp.dll "/out:$output" @switches "$work\Windows.cs"
    if($LASTEXITCODE -ne 0) { throw "C# compilation failed for $output" }
}
Build-Program "$stage\ProjetoXY.exe" $source @()
Copy-Item -LiteralPath ".tools\godot\$engine.exe" -Destination "$stage\runtime\Godot.exe"
Copy-Item -LiteralPath "game\bin\$dll",'game\bin\libwinpthread-1.dll' -Destination "$stage\game\bin"
Copy-Item -LiteralPath 'game\project.godot','game\xy.gdextension' -Destination "$stage\game"
foreach($folder in 'scripts','rendering','scenes') {
    $base=(Resolve-Path -LiteralPath "game\$folder").Path
    foreach($item in Get-ChildItem -LiteralPath $base -File -Recurse) {
        if($item.Extension -notin '.gd','.gdshader','.tscn','.uid','.tres','.svg','.png') {continue}
        $dest=Join-Path "$stage\game\$folder" $item.FullName.Substring($base.Length+1)
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $dest))
        Copy-Item -LiteralPath $item.FullName -Destination $dest
    }
}
[IO.File]::WriteAllText("$stage\game\.godot\extension_list.cfg","res://xy.gdextension"+[Environment]::NewLine,[Text.UTF8Encoding]::new($false))
Copy-Item -LiteralPath '.tools\godot-cpp\LICENSE.md' -Destination "$notices\godot-cpp.md"
Copy-Item -LiteralPath '.tools\fastnoiselite\LICENSE' -Destination "$notices\FastNoiseLite.txt"
foreach ($lib in 'zstd','sqlite3') {
    Copy-Item -LiteralPath ".tools\vcpkg\installed\x64-mingw-static\share\$lib\copyright" -Destination "$notices\$lib.txt"
}
foreach ($lib in 'winpthreads','crt','gcc') {
    Copy-Item -LiteralPath "$MinGW\licenses\$lib" -Recurse -Destination "$notices\$lib"
}
& ".tools\godot\$($engine)_console.exe" --headless --path "$stage\game" --log-file "$work\credits.log" --script "$PSScriptRoot\credits.gd" -- "$notices\Godot.txt"
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath "$notices\Godot.txt") -or (Get-Item -LiteralPath "$notices\Godot.txt").Length -lt 10000) { throw 'Could not collect Godot notices.' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=Join-Path $work 'XY.zip'
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip,[IO.Compression.CompressionLevel]::Optimal,$false)
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -replace '(..)(?=.)','$1-'
$name="ProjetoXY-$version-Windows-x64.exe"
$exe=Join-Path $dist $name
Build-Program "$work\$name" ($source.Replace('PAYLOAD_SHA',$hash)) @('/define:INSTALLER',"/resource:$zip,XY.zip")
Copy-Item -LiteralPath "$work\$name" -Destination $exe
$sha=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$exe.sha256",$sha+'  '+$name+[Environment]::NewLine,[Text.Encoding]::ASCII)
Write-Output "$exe  SHA256 $sha"
