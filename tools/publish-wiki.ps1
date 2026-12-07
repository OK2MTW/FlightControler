# ---------------------------------------------------------------------
# Zverejni stranky wiki/*.md do GitHub wiki projektu
# (https://github.com/OK2MTW/FlightControler/wiki).
#
#   & .\tools\publish-wiki.ps1             # zkopiruje, commitne a pushne
#   & .\tools\publish-wiki.ps1 -DryRun     # jen pripravi kopii a ukaze zmeny
#
# Zdroj wiki je v hlavnim repozitari (wiki/), GitHub wiki je samostatne
# git repo (<repo>.wiki.git). Obrazky zustavaji v hlavnim repu
# (wiki/img/), odkazy img/x.png (i <img src="img/...">) se pri kopirovani prepisou na plnou
# adresu souboru v hlavnim repu - funguje jen u verejneho repozitare.
#
# Wiki repo vznikne az po zapnuti wiki v nastaveni repozitare a vytvoreni
# prvni stranky na webu (GitHub -> Wiki -> Create the first page).
# ---------------------------------------------------------------------
param(
    [string]$Repo = "OK2MTW/FlightControler",
    [string]$Branch = "main",
    [switch]$DryRun
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root "wiki"
$imgBase = "https://github.com/$Repo/raw/$Branch/wiki/img/"
$work = Join-Path $env:TEMP ("fc-wiki-" + [guid]::NewGuid().ToString("N").Substring(0, 8))

git clone --quiet "https://github.com/$Repo.wiki.git" $work
if ($LASTEXITCODE -ne 0) {
    throw "Wiki repo nejde naklonovat. Zapnete wiki v nastaveni repozitare a vytvorte prvni stranku na webu."
}

# Stranky ve wiki, ktere uz ve zdroji nejsou, se smazou
Get-ChildItem $work -Filter *.md | Where-Object { -not (Test-Path (Join-Path $src $_.Name)) } | Remove-Item

$utf8 = New-Object System.Text.UTF8Encoding($false)
foreach ($f in Get-ChildItem $src -Filter *.md) {
    $text = [IO.File]::ReadAllText($f.FullName, $utf8)
    $text = $text.Replace("](img/", "](" + $imgBase)
    $text = $text.Replace('src="img/', 'src="' + $imgBase)
    [IO.File]::WriteAllText((Join-Path $work $f.Name), $text, $utf8)
}

Push-Location $work
# git pise varovani na stderr - PowerShell 5.1 by je se "Stop" bral jako
# chybu; rozhoduje navratovy kod
$ErrorActionPreference = "Continue"
try {
    git config core.autocrlf false
    git add -A
    $changes = git status --short
    if (-not $changes) { Write-Host "Wiki je aktualni, nic ke zverejneni."; return }
    $changes
    if ($DryRun) { Write-Host "DryRun: pripraveno v $work, nic se nepushnulo."; return }
    $head = git -C $root rev-parse --short HEAD
    $msgFile = Join-Path $env:TEMP "fc-wiki-commitmsg.txt"
    [IO.File]::WriteAllText($msgFile, "Wiki ze zdroje $Repo@$head`n", $utf8)
    git commit --quiet -F $msgFile
    if ($LASTEXITCODE -ne 0) { throw "git commit selhal" }
    Remove-Item $msgFile
    git push --quiet
    if ($LASTEXITCODE -ne 0) { throw "git push selhal" }
    Write-Host "Wiki zverejnena: https://github.com/$Repo/wiki"
} finally {
    Pop-Location
}
