# Windows x64. All third-party code lives under .tools, without global installs.
param(
    [switch]$VerifyOnly,
    [ValidateRange(1,32)][int]$Jobs=4,
    [string]$ClionBin
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
Set-Location -LiteralPath $root
$tools=Join-Path $root '.tools'
$godot=Join-Path $tools 'godot'
$godotBase='Godot_v4.8-stable_win64'
$console="$godot\$($godotBase)_console.exe"
$cpp="$tools\godot-cpp"
$bindings="$tools\godot-cpp-build"
$vcpkg="$tools\vcpkg"
$triplet='x64-mingw-static'
$manifest=Get-Content -LiteralPath 'vcpkg.json' -Raw | ConvertFrom-Json
if(![Environment]::Is64BitOperatingSystem){throw 'Use Windows x64.'}
[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12

function Invoke-Tool([string]$program,[string[]]$arguments) {
    & $program @arguments
    if($LASTEXITCODE -ne 0) {throw "$program terminou com codigo $LASTEXITCODE"}
}
function Ensure-File([string]$uri,[string]$file,[string]$expected) {
    if(!(Test-Path -LiteralPath $file -PathType Leaf)) {
        if($VerifyOnly){throw "Ausente: $file"}
        $dir=Split-Path -Parent $file
        [void][IO.Directory]::CreateDirectory($dir)
        $temp=Join-Path $dir ([guid]::NewGuid().ToString('N')+'.part')
        Write-Host "Obtendo $uri"
        Invoke-WebRequest -UseBasicParsing -Uri $uri -OutFile $temp
        if((Get-FileHash -LiteralPath $temp).Hash -ne $expected){throw "Hash inesperado em $uri"}
        [IO.File]::Move($temp,$file)
    }
    if((Get-FileHash -LiteralPath $file).Hash -ne $expected){throw "Arquivo diferente do esperado. Preservado: $file"}
}
function Ensure-Repository([string]$folder,[string]$url,[string]$revision) {
    if(!(Test-Path -LiteralPath $folder)) {
        if($VerifyOnly){throw "Ausente: $folder"}
        $temp=Join-Path $tools ([guid]::NewGuid().ToString('N')+'.partial')
        Invoke-Tool git @('init','-q',$temp)
        Invoke-Tool git @('-C',$temp,'remote','add','origin',$url)
        Invoke-Tool git @('-C',$temp,'fetch','--no-tags','--depth=1','origin',$revision)
        Invoke-Tool git @('-C',$temp,'checkout','--detach',$revision)
        [IO.Directory]::Move($temp,$folder)
    }
    $actual=git -C $folder rev-parse HEAD
    if($LASTEXITCODE -ne 0 -or $actual -ne $revision) {throw "Revisao divergente em $folder. Pasta preservada."}
}

# Prefer the self-contained CLion toolchain if available. Otherwise use PATH.
if(!$ClionBin) {
    $jetbrains=Join-Path $env:ProgramFiles 'JetBrains'
    if(Test-Path -LiteralPath $jetbrains) {
        foreach($ide in (Get-ChildItem -LiteralPath $jetbrains -Directory -Filter 'CLion*' | Sort-Object Name -Descending)) {
            $candidate=Join-Path $ide.FullName 'bin'
            if((Test-Path -LiteralPath "$candidate\mingw\bin\g++.exe") -and
               (Test-Path -LiteralPath "$candidate\cmake\win\x64\bin\cmake.exe") -and
               (Test-Path -LiteralPath "$candidate\ninja\win\x64\ninja.exe")) {$ClionBin=$candidate;break}
        }
    }
}
if($ClionBin) {
    $env:Path="$ClionBin\mingw\bin;$ClionBin\cmake\win\x64\bin;$ClionBin\ninja\win\x64;$env:Path"
}
foreach($app in 'git','g++','cmake','ninja','python') {
    if(!(Get-Command $app -CommandType Application -ErrorAction SilentlyContinue)) {
        throw "Instale $app ou inclua no PATH. Veja documentation/instalacao.md."
    }
}
if((g++ -dumpmachine) -notmatch '^x86_64-w64-mingw32') {throw 'Use MinGW-w64 x64.'}
Invoke-Tool python @('-c','import sys; assert sys.version_info >= (3, 9)')
$env:VCPKG_ROOT=$vcpkg
$env:VCPKG_DEFAULT_TRIPLET=$triplet
$env:VCPKG_DEFAULT_HOST_TRIPLET=$triplet
$env:VCPKG_DISABLE_METRICS='1'

Write-Host '1/4  Godot 4.8 e FastNoiseLite 1.1.1'
if(!(Test-Path -LiteralPath "$godot\$godotBase.exe") -or !(Test-Path -LiteralPath $console)) {
    if($VerifyOnly) {throw 'Godot ausente.'}
    $zip=Join-Path $tools "$godotBase.exe.zip"
    Ensure-File "https://github.com/godotengine/godot-builds/releases/download/4.8-stable/$godotBase.exe.zip" $zip 'a7e86c1dcbf8a1846f5f26c3d35a2bdd222459b5fc74c52f13f4422941e38001'
    $tmp=Join-Path $tools ([guid]::NewGuid().ToString('N')+'.partial')
    Expand-Archive -LiteralPath $zip -DestinationPath $tmp
    [void][IO.Directory]::CreateDirectory($godot)
    foreach($app in "$godotBase.exe","$($godotBase)_console.exe") {
        if(!(Test-Path -LiteralPath "$godot\$app")) {[IO.File]::Move("$tmp\$app","$godot\$app")}
    }
}
Ensure-File '' "$godot\$godotBase.exe" '8C7728414C31641C0CE9411DC0E00F2F06915890D7FBF94E63B6592379EE491C'
Ensure-File '' $console 'ED6B4FF9746751385A42427BC2000307002A220D3672A9AED9C0FEA44669527E'
$noise='https://raw.githubusercontent.com/Auburn/FastNoiseLite/v1.1.1'
Ensure-File "$noise/Cpp/FastNoiseLite.h" "$tools\fastnoiselite\FastNoiseLite.h" '47A29750DFE13D15651FEBD235F3C26B1CC57AF7C6E26583B838FD7AB5215DC2'
Ensure-File "$noise/LICENSE" "$tools\fastnoiselite\LICENSE" 'C08DA3239B919C12F4EC616B457A8DD0FC923C8102C8A742C4006FCB5DE28FB0'

Write-Host '2/4  vcpkg, SQLite, Zstandard, Eigen, GoogleTest e Benchmark'
Ensure-Repository $vcpkg 'https://github.com/microsoft/vcpkg.git' $manifest.'builtin-baseline'
if(!(Test-Path -LiteralPath "$vcpkg\vcpkg.exe")) {
    if($VerifyOnly){throw 'vcpkg.exe ausente.'}
    Invoke-Tool "$vcpkg\bootstrap-vcpkg.bat" @('-disableMetrics')
}
$missing=@($manifest.dependencies | Where-Object {!(Test-Path -LiteralPath "$vcpkg\installed\$triplet\share\$_\copyright")})
if($missing.Count) {
    if($VerifyOnly){throw "Pacotes ausentes: $missing"}
    $packages=@($manifest.dependencies | ForEach-Object { "$($_):$triplet" })
    Invoke-Tool "$vcpkg\vcpkg.exe" (@('install','--classic',"--host-triplet=$triplet","--triplet=$triplet")+$packages)
}
Write-Host '3/4  godot-cpp e API do Godot 4.8'
Ensure-Repository $cpp 'https://github.com/godotengine/godot-cpp.git' '507ed9d840c01a3c5b2a39af8bb4000bfac30bf5'
Push-Location -LiteralPath $godot
try {
    foreach($name in 'extension_api','gdextension_interface') {
        if(!(Test-Path -LiteralPath "$godot\$name.json")) {
            if($VerifyOnly){throw "Ausente: $name.json"}
            if($name -eq 'extension_api'){ $flag='--dump-extension-api' }else{ $flag='--dump-gdextension-interface-json' }
            Invoke-Tool $console @('--headless',$flag)
        }
    }
} finally { Pop-Location }
$lib="$bindings\bin\libgodot-cpp.windows.template_debug.x86_64.a"
if(!(Test-Path -LiteralPath $lib) -or !(Test-Path -LiteralPath "$bindings\gen\include\godot_cpp\classes\node.hpp")) {
    if($VerifyOnly){throw 'Bindings godot-cpp ausentes.'}
    Invoke-Tool cmake @('-S',$cpp,'-B',$bindings,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_CXX_COMPILER=g++',
        '-DGODOTCPP_TARGET=template_debug',"-DGODOTCPP_CUSTOM_API_FILE=$godot\extension_api.json","-DGODOTCPP_GDEXTENSION_DIR=$godot")
    Invoke-Tool cmake @('--build',$bindings,'--parallel',"$Jobs")
}
Write-Host '4/4  Projeto XY'
if(!$VerifyOnly) {
    Invoke-Tool cmake @('--preset','release')
    Invoke-Tool cmake @('--build','--preset','release','--target','xy_integration','--parallel',"$Jobs")
    Invoke-Tool $console @('--headless','--editor','--import','--path',"$root\game")
}
$ext=(Select-String -LiteralPath 'game\xy.gdextension' -Pattern 'res://bin/([^"]+)').Matches[0].Groups[1].Value
foreach($file in @("game\bin\$ext",'game\bin\libwinpthread-1.dll','game\.godot\extension_list.cfg')) {
    if(!(Test-Path -LiteralPath $file)){throw "Ausente: $file"}
}
Write-Host 'Dependencias verificadas. Use Abrir-Dev.cmd.'
