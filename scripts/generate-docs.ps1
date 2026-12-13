# Snowflake 3D — README/docs 用スクリーンショットを生成する。
# アプリの --shot キャプチャモードを使い、決まった形状を再現可能に書き出す。
param(
    [string]$QtDir   = "C:/Qt/6.11.1/mingw_64",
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
$env:Path = "$QtDir/bin;$MinGwDir/bin;" + $env:Path
$exe = "$repo/build/Snowflake3D.exe"
if (-not (Test-Path $exe)) {
    throw "Snowflake3D.exe not found at $exe. Run scripts/build.ps1 first."
}
$docs = "$repo/docs"
New-Item -ItemType Directory -Force $docs | Out-Null

function Invoke-Shot {
    param([string[]]$ShotArgs)
    $proc = Start-Process -FilePath $exe -ArgumentList $ShotArgs -Wait -PassThru
    if ($proc.ExitCode -ne 0) {
        throw "Snowflake3D.exe exited with code $($proc.ExitCode): $($ShotArgs -join ' ')"
    }
}

# --shot <out> --mode 2d|3d --model 0|1 --preset N --steps K --tilt deg --cam dist --color 0|1|2
Invoke-Shot @("--shot", "$docs/01_stellar_2d.png",  "--mode", "2d", "--model", "1", "--preset", "2", "--steps", "700", "--cam", "175")
Invoke-Shot @("--shot", "$docs/02_fern_2d.png",     "--mode", "2d", "--model", "1", "--preset", "3", "--steps", "850", "--cam", "250")
Invoke-Shot @("--shot", "$docs/03_dendrite_3d.png", "--mode", "3d", "--model", "1", "--preset", "0", "--steps", "400", "--tilt", "30", "--cam", "300")
Invoke-Shot @("--shot", "$docs/04_thick_3d.png",    "--mode", "3d", "--model", "1", "--preset", "3", "--steps", "360", "--tilt", "48", "--cam", "300")
Invoke-Shot @("--shot", "$docs/05_spectrum_2d.png", "--mode", "2d", "--model", "1", "--preset", "2", "--steps", "700", "--cam", "175", "--color", "1")

Get-ChildItem $docs -Filter *.png | Select-Object Name, Length
