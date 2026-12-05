# ---------------------------------------------------------------------
# Kompilace firmware + balicek pro aktualizaci pres web UI (OTA).
#
#   .\tools\build.ps1                  # jen kompilace
#   .\tools\build.ps1 -Upload          # kompilace + nahrani pres USB (COM5)
#   .\tools\build.ps1 -Upload -Port COM7
#
# Vystupy (slozka build/):
#   firmware.ino.bin         - aplikace (to same co ota/*.bin)
#   firmware.ino.merged.bin  - kompletni obraz pro USB (bootloader +
#                              partition table + aplikace), NE pro web UI
#   ota/FlightControler-<datum_cas>.bin - balicek pro web UI "FW update"
#
# Viz docs/build.md.
# ---------------------------------------------------------------------
param(
    [switch]$Upload,
    [string]$Port = "COM5"
)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$cli = Join-Path $root "tools\arduino-cli.exe"
$cfg = Join-Path $root "tools\arduino-cli.yaml"
$out = Join-Path $root "build"
$sketch = Join-Path $root "firmware"
# no_fs = 2x 1984 kB aplikace (OTA), bez souboroveho systemu - viz docs/build.md
$fqbn = "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=no_fs"

& (Join-Path $PSScriptRoot "gen_certs.ps1") -NoNewCa   # server_cert.h + web/ca.crt (CA musi existovat)
& (Join-Path $PSScriptRoot "gen_web_assets.ps1")

& $cli --config-file $cfg compile --fqbn $fqbn --output-dir $out $sketch
if ($LASTEXITCODE -ne 0) { throw "Kompilace selhala" }

$otaDir = Join-Path $out "ota"
New-Item -ItemType Directory -Force $otaDir | Out-Null
$stamp = Get-Date -Format "yyyy-MM-dd_HHmm"
$otaFile = Join-Path $otaDir "FlightControler-$stamp.bin"
Copy-Item (Join-Path $out "firmware.ino.bin") $otaFile -Force
$size = (Get-Item $otaFile).Length
$hash = (Get-FileHash $otaFile -Algorithm SHA256).Hash.ToLower()
Write-Host ""
Write-Host "Balicek pro web UI (FW update): $otaFile"
Write-Host ("  velikost {0:N0} B z 2 031 616 B ({1:P0}), SHA-256 {2}" -f $size, ($size / 2031616), $hash)

if ($Upload) {
    & $cli --config-file $cfg upload --fqbn $fqbn --port $Port --input-dir $out $sketch
    if ($LASTEXITCODE -ne 0) { throw "Nahrani pres USB selhalo (port $Port)" }
}
