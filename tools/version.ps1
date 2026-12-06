# ---------------------------------------------------------------------
# Verze firmware ve tvaru ETAPA.FUNKCE.OPRAVA (napr. 1.2.3), soubor VERSION
# v koreni repa. Cte ji tools/build.ps1 (fw_version.h, jmeno balicku).
#
#   .\tools\version.ps1                 # vypise aktualni verzi
#   .\tools\version.ps1 -Bump patch     # 1.2.3 -> 1.2.4  mala zmena, oprava
#   .\tools\version.ps1 -Bump minor     # 1.2.3 -> 1.3.0  nova funkce / sada funkci
#   .\tools\version.ps1 -Bump major     # 1.2.3 -> 2.0.0  nova etapa projektu
#   .\tools\version.ps1 -Set 1.0.0      # nastavit primo
#
# Zmenu VERSION commitnout pred vydanim (tools/release.ps1).
# Viz docs/build.md, oddil "Verze firmware".
# ---------------------------------------------------------------------
param(
    [ValidateSet("patch", "minor", "major")][string]$Bump = "",
    [string]$Set = ""
)
$ErrorActionPreference = "Stop"
$file = Join-Path (Split-Path -Parent $PSScriptRoot) "VERSION"

function Read-FwVersion {
    $v = ([System.IO.File]::ReadAllText($file)).Trim()
    if ($v -notmatch '^\d+\.\d+\.\d+$') { throw "Neplatna verze '$v' v $file (ocekavano X.Y.Z)" }
    return $v
}

$old = Read-FwVersion
$new = $old
if ($Set) {
    if ($Set -notmatch '^\d+\.\d+\.\d+$') { throw "Neplatna verze '$Set' (ocekavano X.Y.Z)" }
    $new = $Set
} elseif ($Bump) {
    $p = $old.Split('.') | ForEach-Object { [int]$_ }
    switch ($Bump) {
        "major" { $p = @(($p[0] + 1), 0, 0) }
        "minor" { $p = @($p[0], ($p[1] + 1), 0) }
        "patch" { $p = @($p[0], $p[1], ($p[2] + 1)) }
    }
    $new = $p -join '.'
}

if ($new -ne $old) {
    [System.IO.File]::WriteAllText($file, "$new`n", (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "Verze FW: $old -> $new (soubor VERSION - commitnout pred vydanim)"
} else {
    Write-Host "Verze FW: $new"
}
