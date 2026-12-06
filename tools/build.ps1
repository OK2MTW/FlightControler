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
#   ota/FlightControler-<verze>.bin - balicek pro web UI (FC Info),
#                              verze X.Y.Z ze souboru VERSION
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

# Verze FW = ETAPA.FUNKCE.OPRAVA ze souboru VERSION (meni tools/version.ps1).
# Stejne jmeno ma OTA balicek a stejnou hodnotu hlasi modul v /api/version
# ("version"); aplikace ji porovnava s vydanim na GitHubu (tools/release.ps1).
# Buildy mezi vydanimi maji stejne cislo - rozlisi je datum kompilace
# (FW_BUILD_INFO, "build" v /api/version).
$stamp = ([System.IO.File]::ReadAllText((Join-Path $root "VERSION"))).Trim()
if ($stamp -notmatch '^\d+\.\d+\.\d+$') { throw "Neplatna verze '$stamp' v souboru VERSION (ocekavano X.Y.Z)" }
Write-Host "Verze FW: $stamp"
$verFile = Join-Path $sketch "fw_version.h"
$verText = "// GENEROVANO tools/build.ps1 ze souboru VERSION - NEUPRAVOVAT (v .gitignore)`n#pragma once`n#define FW_VERSION `"$stamp`"`n"
[System.IO.File]::WriteAllText($verFile, $verText, (New-Object System.Text.UTF8Encoding($false)))

& $cli --config-file $cfg compile --fqbn $fqbn --output-dir $out $sketch
if ($LASTEXITCODE -ne 0) { throw "Kompilace selhala" }

$otaDir = Join-Path $out "ota"
New-Item -ItemType Directory -Force $otaDir | Out-Null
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
