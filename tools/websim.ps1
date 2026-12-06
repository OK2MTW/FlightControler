# Simulátor web UI na PC (bez modulu, bez nahrávání FW) - viz docs/websim.md
#   .\tools\websim.ps1                 spustí simulátor a otevře http://localhost:8080/sim
#   .\tools\websim.ps1 -Shots          snímky pro manuál (A55, všechny stránky) do docs/img/ui
#   .\tools\websim.ps1 -Shots -ShotArgs '--devices','all','--full'
param(
    [switch]$Shots,
    [string[]]$ShotArgs = @(),
    [int]$Port = 8080
)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $PSScriptRoot 'websim'
if (-not (Get-Command node -ErrorAction SilentlyContinue)) { throw 'Chybí Node.js (https://nodejs.org)' }
if (-not (Test-Path (Join-Path $dir 'node_modules\playwright-core'))) {
    Write-Host 'Instaluji playwright-core (jednou)...'
    Push-Location $dir; try { npm install --no-audit --no-fund | Out-Host } finally { Pop-Location }
}
if ($Shots) { node (Join-Path $dir 'shots.mjs') @ShotArgs }
else { node (Join-Path $dir 'server.mjs') --port $Port --open }
