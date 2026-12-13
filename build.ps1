# Builds the BF-50 Plexi VST3 (and Standalone) on Windows.
# Requirements: Visual Studio 2022 Build Tools (C++ workload + Windows 10/11 SDK) and CMake 3.22+.
param(
    [ValidateSet("Release", "Debug")] [string] $Config = "Release",
    [switch] $Install   # copy the VST3 into C:\Program Files\Common Files\VST3 (needs admin)
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$build = Join-Path $root "build"

cmake -S $root -B $build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build $build --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$vst3 = Join-Path $build "BF50Plexi_artefacts\$Config\VST3\BF-50 Plexi.vst3"
Write-Host "VST3:       $vst3"
Write-Host "Standalone: $(Join-Path $build "BF50Plexi_artefacts\$Config\Standalone\BF-50 Plexi.exe")"

if ($Install) {
    Copy-Item -Recurse -Force $vst3 "C:\Program Files\Common Files\VST3\"
    Write-Host "Installed to C:\Program Files\Common Files\VST3"
}
