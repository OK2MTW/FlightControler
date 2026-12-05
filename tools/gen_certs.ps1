# ---------------------------------------------------------------------
# Certifikaty pro HTTPS web UI modulu (viz docs/https-certifikat.md).
#
#   powershell -ExecutionPolicy Bypass -File .\tools\gen_certs.ps1               # prvni spusteni: nova CA + certifikat serveru
#   powershell -ExecutionPolicy Bypass -File .\tools\gen_certs.ps1 -RenewServer  # novy certifikat serveru (pred vyprsenim, ~2 roky), CA zustava
#
# Vystupy:
#   certs/ca.crt                 - verejny certifikat CA (instaluje se do telefonu/PC), v gitu
#   certs/server.crt             - verejny certifikat serveru, v gitu
#   certs/private/ca.key         - SOUKROMY klic CA - NIKDY do gitu, ZALOHOVAT (bez nej nejde obnovit certifikat serveru)
#   certs/private/server.key     - soukromy klic serveru (je i ve firmware), NE do gitu
#   firmware/server_cert.h       - generovano: certifikat + klic serveru pro firmware (NE do gitu)
#   firmware/web/ca.crt          - kopie CA pro stazeni z web UI (/ca.crt)
#
# CA je omezena (X.509 name constraints) jen na flightcontroler.lan a IP
# 192.168.4.1 - i kdyby jeji klic unikl, neda se s ni podvrhnout zadny jiny web.
# ---------------------------------------------------------------------
param(
    [switch]$RenewServer,
    [switch]$NoNewCa      # pouziva build.ps1 - chybejici CA je chyba, ne pokyn k vytvoreni nove
)
$ErrorActionPreference = "Stop"

$HostName = "flightcontroler.lan"
$HostIp = "192.168.4.1"
$CaDays = 3650      # 10 let
$ServerDays = 825   # maximum, ktere prijme iOS/macOS

$root = Split-Path -Parent $PSScriptRoot
$certDir = Join-Path $root "certs"
$privDir = Join-Path $certDir "private"
$caCrt = Join-Path $certDir "ca.crt"
$caKey = Join-Path $privDir "ca.key"
$srvCrt = Join-Path $certDir "server.crt"
$srvKey = Join-Path $privDir "server.key"
$header = Join-Path $root "firmware\server_cert.h"
$webCa = Join-Path $root "firmware\web\ca.crt"

$openssl = (Get-Command openssl -ErrorAction SilentlyContinue).Source
if (-not $openssl) {
    foreach ($c in @("C:\Program Files\Git\usr\bin\openssl.exe", "C:\Program Files\Git\mingw64\bin\openssl.exe")) {
        if (Test-Path $c) { $openssl = $c; break }
    }
}

function Invoke-OpenSsl {
    & $openssl @args
    if ($LASTEXITCODE -ne 0) { throw "openssl selhal: $args" }
}

New-Item -ItemType Directory -Force $privDir | Out-Null
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("fc-certs-" + [guid]::NewGuid())
New-Item -ItemType Directory $tmp | Out-Null

try {
    # --- CA ---
    if (-not (Test-Path $caKey) -or -not (Test-Path $caCrt)) {
        if ($NoNewCa) {
            throw "Chybi CA (certs/private/ca.key). Prvni spusteni: tools\gen_certs.ps1. Na jinem PC obnovte certs/private/ ze zalohy - nova CA by znamenala novou instalaci certifikatu do vsech telefonu."
        }
        if (-not $openssl) { throw "Nenalezen openssl (nainstalujte Git for Windows)" }
        Write-Host "Vytvarim novou CA ($CaDays dni)..."
        $caCnf = Join-Path $tmp "ca.cnf"
        @"
[req]
distinguished_name = dn
x509_extensions = v3_ca
prompt = no
[dn]
CN = FlightControler local CA
O = FlightControler
[v3_ca]
basicConstraints = critical, CA:TRUE, pathlen:0
keyUsage = critical, keyCertSign, cRLSign
subjectKeyIdentifier = hash
nameConstraints = critical, permitted;DNS:$HostName, permitted;IP:$HostIp/255.255.255.255
"@ | Out-File -Encoding ascii $caCnf
        Invoke-OpenSsl req -x509 -new -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes `
            -keyout $caKey -out $caCrt -days $CaDays -sha256 -config $caCnf
        $RenewServer = $true
    }

    # --- certifikat serveru ---
    if ($RenewServer -or -not (Test-Path $srvKey) -or -not (Test-Path $srvCrt)) {
        if (-not $openssl) { throw "Nenalezen openssl (nainstalujte Git for Windows)" }
        Write-Host "Vytvarim certifikat serveru pro $HostName / $HostIp ($ServerDays dni)..."
        $srvCnf = Join-Path $tmp "server.cnf"
        @"
[req]
distinguished_name = dn
prompt = no
[dn]
CN = $HostName
[v3_srv]
basicConstraints = critical, CA:FALSE
keyUsage = critical, digitalSignature
extendedKeyUsage = serverAuth
subjectAltName = DNS:$HostName, IP:$HostIp
subjectKeyIdentifier = hash
authorityKeyIdentifier = keyid
"@ | Out-File -Encoding ascii $srvCnf
        $csr = Join-Path $tmp "server.csr"
        Invoke-OpenSsl req -new -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes `
            -keyout $srvKey -out $csr -config $srvCnf
        $serial = "0x" + (-join ((1..16) | ForEach-Object { "{0:x2}" -f (Get-Random -Maximum 256) }))
        Invoke-OpenSsl x509 -req -in $csr -CA $caCrt -CAkey $caKey -set_serial $serial `
            -out $srvCrt -days $ServerDays -sha256 -extfile $srvCnf -extensions v3_srv
    }
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}

# --- firmware/server_cert.h + firmware/web/ca.crt ---
function Get-CString([string]$pem) {
    $lines = ($pem.Trim() -replace "`r", "") -split "`n"
    return ($lines | ForEach-Object { "    `"$_\n`"" }) -join "`n"
}
$crtPem = [System.IO.File]::ReadAllText($srvCrt)
$keyPem = [System.IO.File]::ReadAllText($srvKey)
$notAfter = if ($openssl) { (& $openssl x509 -in $srvCrt -noout -enddate) -replace "notAfter=", "" } else { "?" }
$text = @"
// GENEROVANO skriptem tools/gen_certs.ps1 - NEUPRAVOVAT, NEDAVAT DO GITU (obsahuje soukromy klic).
// Certifikat serveru pro $HostName / $HostIp, plati do: $notAfter
#pragma once
#define SERVER_CERT_NOT_AFTER "$notAfter"
static const char SERVER_CERT_PEM[] =
$(Get-CString $crtPem);
static const char SERVER_KEY_PEM[] =
$(Get-CString $keyPem);
"@
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$text = $text.Replace("`r`n", "`n") + "`n"
if (-not (Test-Path $header) -or ([System.IO.File]::ReadAllText($header) -ne $text)) {
    [System.IO.File]::WriteAllText($header, $text, $utf8NoBom)
    Write-Host "server_cert.h aktualizovan (certifikat plati do $notAfter)"
}
Copy-Item $caCrt $webCa -Force
