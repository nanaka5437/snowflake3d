# Snowflake 3D — ビルド補助スクリプト (Windows / MinGW)
# 使い方:  ./scripts/build.ps1            (Release ビルド)
#         ./scripts/build.ps1 -Run       (ビルド後に実行)
# Qt のパスは環境に合わせて -QtDir / -QtTools で上書きできます。
param(
    [string]$QtDir   = "C:/Qt/6.11.1/mingw_64",
    [string]$QtTools = "C:/Qt/Tools",
    [string]$BuildType = "Release",
    [string]$MinGwDir = "",
    [switch]$Run
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot

if (-not $MinGwDir) {
    $detected = Get-ChildItem -Path $QtTools -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending | Select-Object -First 1
    $MinGwDir = if ($detected) { $detected.FullName } else { "$QtTools/mingw1310_64" }
}
$mingwBin = "$MinGwDir/bin"

$env:Path = "$QtTools/CMake_64/bin;$QtTools/Ninja;$mingwBin;$QtDir/bin;" + $env:Path

cmake -S $repo -B "$repo/build" -G Ninja `
    "-DCMAKE_BUILD_TYPE=$BuildType" `
    "-DCMAKE_PREFIX_PATH=$QtDir" `
    "-DCMAKE_CXX_COMPILER=$mingwBin/g++.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build "$repo/build"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($Run) {
    & "$repo/build/Snowflake3D.exe"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
