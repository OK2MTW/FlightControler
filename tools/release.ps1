# ---------------------------------------------------------------------
# Vydani nove verze firmware do VEREJNEHO repozitare
# OK2MTW/FlightControler-firmware (jen hotove balicky, bez zdrojaku).
#
#   .\tools\release.ps1 -Notes "Co je noveho"
#   .\tools\release.ps1 -Notes "..." -NoBuild     # pouzit posledni build
#
# Co udela:
#  1. prelozi firmware (tools/build.ps1) - verze = datum_cas buildu
#  2. do klonu verejneho repa (vychozi ..\FlightControler-firmware) da:
#       firmware/FlightControler-<verze>.bin   - balicek teto verze
#       FlightControler-latest.bin             - staticky odkaz na nejnovejsi
#       latest.json                            - popis nejnovejsi verze (cte aplikace)
#     a ponecha jen poslednich $Keep balicku v adresari firmware/
#     (starsi zustanou v historii gitu a ve vydanich na GitHubu)
#  3. commit + push, vytvori GitHub Release v<verze> s balickem
#
# Aplikace (web UI) cte latest.json a balicek z raw.githubusercontent.com
# (posila CORS hlavicku; stazeni z GitHub Releases prohlizec nepovoli).
# Raw obsah ma cache ~5 min - nova verze se v aplikaci muze ukazat se
# zpozdenim.
# ---------------------------------------------------------------------
param(
    [Parameter(Mandatory = $true)][string]$Notes,
    [switch]$NoBuild,
    [string]$RepoDir = "",
    [int]$Keep = 5,
    [switch]$NoGithubRelease
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $RepoDir) { $RepoDir = Join-Path (Split-Path -Parent $root) "FlightControler-firmware" }
$ghRepo = "OK2MTW/FlightControler-firmware"
$rawBase = "https://raw.githubusercontent.com/$ghRepo/main"

if (-not (Test-Path (Join-Path $RepoDir ".git"))) {
    throw "Chybi klon verejneho repa v $RepoDir - spustte: gh repo clone $ghRepo `"$RepoDir`""
}

# Zdrojovy stav - varovani pri necommitnutych zmenach (vydana verze by
# nesla dohledat v historii)
Push-Location $root
$dirty = git status --porcelain
$srcCommit = (git rev-parse --short HEAD).Trim()
Pop-Location
if ($dirty) { Write-Warning "Pracovni kopie ma necommitnute zmeny - vydani nepujde presne dohledat v historii ($srcCommit+zmeny)." }

if (-not $NoBuild) { & (Join-Path $PSScriptRoot "build.ps1") }

$verLine = Get-Content (Join-Path $root "firmware\fw_version.h") | Where-Object { $_ -match '#define FW_VERSION "(.+)"' }
if (-not $verLine) { throw "Nelze precist verzi z firmware/fw_version.h" }
$version = $Matches[1]
$src = Join-Path $root "build\ota\FlightControler-$version.bin"
if (-not (Test-Path $src)) { throw "Chybi balicek $src (spustte bez -NoBuild)" }

$size = (Get-Item $src).Length
$sha = (Get-FileHash $src -Algorithm SHA256).Hash.ToLower()
$fileRel = "firmware/FlightControler-$version.bin"

# --- obsah verejneho repa ---
Push-Location $RepoDir
cmd /c "git pull -q 2>nul"   # prazdne repo (prvni vydani) nema co stahnout - chyba nevadi
New-Item -ItemType Directory -Force (Join-Path $RepoDir "firmware") | Out-Null
Copy-Item $src (Join-Path $RepoDir $fileRel) -Force
Copy-Item $src (Join-Path $RepoDir "FlightControler-latest.bin") -Force

$latest = [ordered]@{
    version   = $version
    file      = $fileRel
    url       = "$rawBase/$fileRel"
    size      = $size
    sha256    = $sha
    date      = (Get-Date).ToString("yyyy-MM-ddTHH:mm:sszzz")
    notes     = $Notes
    source    = $srcCommit
}
$utf8 = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText((Join-Path $RepoDir "latest.json"), ($latest | ConvertTo-Json) + "`n", $utf8)

# jen poslednich $Keep balicku v pracovnim stromu
Get-ChildItem (Join-Path $RepoDir "firmware") -Filter "FlightControler-*.bin" |
    Sort-Object Name -Descending | Select-Object -Skip $Keep |
    ForEach-Object { Remove-Item $_.FullName }   # smazani zaznamena git add -A nize

$readme = @"
# FlightControler - firmware

Hotove balicky firmware pro stabilizator **FlightControler** (ESP32-C3 + GY-86).
Zdrojovy kod je zatim v neverejnem repozitari.

## Nejnovejsi verze

- **[FlightControler-latest.bin]($rawBase/FlightControler-latest.bin)** - vzdy nejnovejsi balicek
- popis verze: [latest.json](latest.json) (verze, velikost, SHA-256, poznamky)
- historie: [Releases](https://github.com/$ghRepo/releases)

## Jak nahrat

Aplikace FlightControler (web UI modulu, `https://192.168.4.1`) si nejnovejsi
verzi stahne sama, kdyz je telefon na internetu, a po pripojeni k WiFi modulu
nabidne jeji nahrani. Rucne: stahnout `.bin` a v aplikaci zalozka
**FW update** -> vybrat soubor -> Nahrat.

Balicek je jen aplikace (OTA), ne kompletni obraz pro USB.

Aktualni verze: **$version** - $Notes
"@
[System.IO.File]::WriteAllText((Join-Path $RepoDir "README.md"), $readme.Replace("`r`n", "`n") + "`n", $utf8)

# git/gh pisou varovani a prubeh na stderr - PowerShell 5.1 by je pri
# presmerovani vystupu bral jako chybu; rozhoduje navratovy kod.
$ErrorActionPreference = "Continue"
git config core.autocrlf false

# zpravy pres soubory (UTF-8 bez BOM) - PowerShell 5.1 by diakritiku v
# argumentech nativnich programu poskodil
$msgFile = Join-Path $env:TEMP "fc-release-msg.txt"
[System.IO.File]::WriteAllText($msgFile, "FW $version - $Notes`n", $utf8)
git add -A
git commit -q -F $msgFile
if ($LASTEXITCODE -ne 0) { Pop-Location; throw "git commit selhal" }
git push -q -u origin HEAD:main
if ($LASTEXITCODE -ne 0) { Pop-Location; throw "git push selhal" }

if (-not $NoGithubRelease) {
    [System.IO.File]::WriteAllText($msgFile, "$Notes`n`nSHA-256: $sha`n", $utf8)
    gh release create "v$version" (Join-Path $RepoDir $fileRel) --repo $ghRepo --title "FW $version" --notes-file $msgFile
    if ($LASTEXITCODE -ne 0) { Write-Warning "GitHub Release se nepodarilo vytvorit (balicek v repu je, aplikace funguje i bez nej)." }
}
Pop-Location

Write-Host ""
Write-Host "Vydano: FW $version ($size B, SHA-256 $sha)"
Write-Host "  aplikace:   $rawBase/latest.json"
Write-Host "  staticky:   $rawBase/FlightControler-latest.bin"
