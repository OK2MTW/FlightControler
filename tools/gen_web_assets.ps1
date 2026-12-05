# ---------------------------------------------------------------------
# Vygeneruje firmware/web_assets.h ze vsech souboru ve firmware/web/:
# kazdy soubor se zkomprimuje gzipem a vlozi jako bajtove pole, plus
# tabulka WEB_ASSETS (URL cesta, MIME typ, data). Webovy server
# (webui.cpp) je posila s hlavickou Content-Encoding: gzip.
#
# Spousti se automaticky z tools\build.ps1 pred kazdou kompilaci.
# Rucne: powershell -ExecutionPolicy Bypass -File .\tools\gen_web_assets.ps1
#
# web_assets.h je v repozitari (aby sel sketch zkompilovat i bez tohoto
# skriptu), ale NEUPRAVOVAT rucne - zdrojem pravdy je firmware/web/.
# ---------------------------------------------------------------------
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$webDir = Join-Path $root "firmware\web"
$outFile = Join-Path $root "firmware\web_assets.h"

$mimeTypes = @{
    ".html" = "text/html; charset=utf-8"
    ".js" = "text/javascript; charset=utf-8"
    ".css" = "text/css; charset=utf-8"
    ".json" = "application/json"
    ".webmanifest" = "application/manifest+json"
    ".svg" = "image/svg+xml"
    ".png" = "image/png"
    ".ico" = "image/x-icon"
    ".crt" = "application/x-x509-ca-cert"
}

function Get-Gzip([byte[]]$data) {
    $ms = New-Object System.IO.MemoryStream
    $gz = New-Object System.IO.Compression.GZipStream($ms, [System.IO.Compression.CompressionLevel]::Optimal)
    $gz.Write($data, 0, $data.Length)
    $gz.Close()
    return $ms.ToArray()
}

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("// GENEROVANO skriptem tools/gen_web_assets.ps1 z firmware/web/ - NEUPRAVOVAT RUCNE.")
[void]$sb.AppendLine("#pragma once")
[void]$sb.AppendLine("#include <stdint.h>")
[void]$sb.AppendLine("#include <stddef.h>")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("struct WebAsset {")
[void]$sb.AppendLine("    const char *path;   // URL cesta (index.html -> ""/"")")
[void]$sb.AppendLine("    const char *mime;")
[void]$sb.AppendLine("    const uint8_t *gz;  // obsah komprimovany gzipem")
[void]$sb.AppendLine("    size_t gzLen;")
[void]$sb.AppendLine("    size_t rawLen;      // velikost pred kompresi (jen informativne)")
[void]$sb.AppendLine("};")
[void]$sb.AppendLine("")

$entries = @()
$i = 0
$files = Get-ChildItem -Path $webDir -File -Recurse | Sort-Object FullName
foreach ($f in $files) {
    $rel = $f.FullName.Substring($webDir.Length).Replace("\", "/")
    $urlPath = if ($rel -eq "/index.html") { "/" } else { $rel }
    $ext = $f.Extension.ToLower()
    $mime = $mimeTypes[$ext]
    if (-not $mime) { throw "Neznamy MIME typ pro $rel - doplnit do gen_web_assets.ps1" }
    $raw = [System.IO.File]::ReadAllBytes($f.FullName)
    $gz = Get-Gzip $raw
    $name = "WEB_ASSET_$i"
    [void]$sb.AppendLine("// $rel ($($raw.Length) B -> $($gz.Length) B gzip)")
    [void]$sb.Append("static const uint8_t ${name}[] = {")
    for ($j = 0; $j -lt $gz.Length; $j++) {
        if ($j % 24 -eq 0) { [void]$sb.Append("`n    ") }
        [void]$sb.Append(("0x{0:X2}," -f $gz[$j]))
    }
    [void]$sb.AppendLine("`n};")
    $entries += "    {""$urlPath"", ""$mime"", $name, sizeof($name), $($raw.Length)},"
    $i++
    Write-Host ("  {0,-28} {1,7} B -> {2,6} B gzip" -f $urlPath, $raw.Length, $gz.Length)
}

[void]$sb.AppendLine("")
[void]$sb.AppendLine("static const WebAsset WEB_ASSETS[] = {")
foreach ($e in $entries) { [void]$sb.AppendLine($e) }
[void]$sb.AppendLine("};")
[void]$sb.AppendLine("static const size_t WEB_ASSETS_COUNT = sizeof(WEB_ASSETS) / sizeof(WEB_ASSETS[0]);")

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$text = $sb.ToString().Replace("`r`n", "`n")
# Zapsat jen pri zmene - jinak by arduino-cli zbytecne prekompilovalo webui.cpp
if (-not (Test-Path $outFile) -or ([System.IO.File]::ReadAllText($outFile) -ne $text)) {
    [System.IO.File]::WriteAllText($outFile, $text, $utf8NoBom)
    Write-Host "web_assets.h aktualizovan"
}
