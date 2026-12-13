# Snowflake 3D — Qt 非依存コアのヘッドレステストをビルド・実行する。
# OpenMP(libgomp)のため MinGW の bin を PATH に通す。
param(
    [string]$QtTools = "C:/Qt/Tools",
    [string]$MinGwDir = ""
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
if (-not $MinGwDir) {
    $detected = Get-ChildItem -Path $QtTools -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending | Select-Object -First 1
    $MinGwDir = if ($detected) { $detected.FullName } else { "$QtTools/mingw1310_64" }
}
$mingw = "$MinGwDir/bin"
$env:Path = "$mingw;" + $env:Path

$core = "$repo/src/core"
$out  = "$env:TEMP/snowflake_test_core.exe"

& "$mingw/g++.exe" -O2 -fopenmp -std=c++17 -I "$core" `
    "$repo/tests/test_core.cpp" `
    "$core/ReiterModel.cpp" `
    "$core/GravnerGriffeathModel.cpp" `
    "$core/Reiter3DModel.cpp" `
    "$core/GravnerGriffeath3DModel.cpp" `
    -o $out
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exitCode = 0
try {
    & $out
    $exitCode = $LASTEXITCODE
} finally {
    Remove-Item -Force $out -ErrorAction SilentlyContinue
}
exit $exitCode
