# Preklad a spusteni simulace odhadu polohy (firmware/attitude_filter.*).
#   powershell -ExecutionPolicy Bypass -File .\tools\ahrs-sim\run.ps1 [-Csv]
# Potreba g++ (napr. winget install BrechtSanders.WinLibs.POSIX.UCRT).
param([switch]$Csv)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $env:TEMP 'ahrs-sim.exe'
& g++ -O2 -std=c++17 -o $out (Join-Path $here 'sim.cpp') (Join-Path $here '..\..\firmware\attitude_filter.cpp')
if ($LASTEXITCODE -ne 0) { exit 1 }
Push-Location $here
try { if ($Csv) { & $out --csv } else { & $out } ; $code = $LASTEXITCODE } finally { Pop-Location }
exit $code
