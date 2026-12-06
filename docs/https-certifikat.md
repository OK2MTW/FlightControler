---
title: HTTPS certifikát modulu
status: ověřeno na HW (Android - Samsung Galaxy A55, Windows - Chrome)
---

# HTTPS certifikát modulu

Web UI běží na **<https://192.168.4.1>**. Modul nemá veřejné jméno ani
přístup k internetu, takže certifikát od veřejné autority dostat nemůže.
Proto používá vlastní **certifikační autoritu (CA)**. Její veřejný
certifikát se jednou nainstaluje do telefonu nebo PC a prohlížeč pak
modulu věří bez varování.

HTTPS je potřeba hlavně kvůli tomu, že se aplikace dá nainstalovat do
telefonu (PWA) a ukládat do něj FW. Prohlížeč obojí povolí jen na
zabezpečené stránce. Záložní přístup přes `http://192.168.4.1` zůstává
(funguje celé UI, ale bez instalace aplikace a bez stahování FW z GitHubu).

## Co je v certifikátech

| Soubor | Co to je | V gitu |
|---|---|---|
| `certs/ca.crt` | veřejný certifikát CA – instaluje se do zařízení | ano |
| `certs/private/ca.key` | **soukromý klíč CA** | **ne – zálohovat!** |
| `certs/server.crt` | certifikát serveru (modulu) | ano |
| `certs/private/server.key` | soukromý klíč serveru | ne |
| `firmware/server_cert.h` | certifikát + klíč serveru pro firmware (generovaný) | ne |
| `firmware/web/ca.crt` | kopie CA ke stažení z web UI (`/ca.crt`) | ano |

- **CA:** ECDSA P-256, platnost 10 let (do 2. 12. 2036). Má **omezení
  jmen** (X.509 name constraints): smí podepsat jen `192.168.4.1` (a
  nepoužívané jméno `flightcontroler.lan`). I kdyby její klíč unikl,
  nedá se s ní podvrhnout žádný jiný web – proto je bezpečné ji
  instalovat do telefonu.
- **Certifikát serveru:** platnost 825 dní (víc iOS/macOS nepřijme),
  aktuální do **9. 3. 2029**. Obsahuje `IP:192.168.4.1` v poli Subject
  Alternative Name – to Chrome vyžaduje (samotné Common Name nestačí).
  Datum konce platnosti ukazuje web UI v záložce FW update.

## Instalace CA do zařízení

CA se stáhne z web UI – záložka **FW update** → karta *Zabezpečené
připojení* → **Stáhnout certifikát CA** (nebo přímo
`http://192.168.4.1/ca.crt`). Stejné návody jsou i ve web UI.

### Android

1. Stáhnout certifikát.
2. Nastavení → vyhledat „certifikát CA“ (obvykle Zabezpečení → Další
   nastavení zabezpečení → Šifrování a pověření → Instalovat certifikát
   → **Certifikát CA**).
3. Potvrdit „Přesto nainstalovat“, vybrat `FlightControler-CA.crt`.
4. V Chrome otevřít `https://192.168.4.1` – bez varování (zámek).

### iPhone / iPad

1. Otevřít web UI v Safari, stáhnout certifikát, potvrdit „Povolit“.
2. Nastavení → Profil stažen → Instalovat.
3. Nastavení → Obecné → Informace → Nastavení důvěryhodnosti
   certifikátů → zapnout „FlightControler local CA“.

### Windows (Chrome, Edge)

1. Otevřít stažený certifikát dvojklikem → Nainstalovat certifikát.
2. Aktuální uživatel → umístit do úložiště **Důvěryhodné kořenové
   certifikační autority** → Dokončit.
3. Restartovat prohlížeč. Firefox má vlastní úložiště (Nastavení →
   Certifikáty → Importovat).

## Obnova certifikátu serveru (před 9. 3. 2029)

```
powershell -ExecutionPolicy Bypass -File .\tools\gen_certs.ps1 -RenewServer
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1
```

Pak nahrát nový FW do modulu. CA zůstává stejná, **v zařízeních se nic
nepřeinstalovává**. K obnově je potřeba `certs/private/ca.key` – bez něj
by šlo jen vytvořit novou CA a tu znovu nainstalovat do všech zařízení.

`tools/build.ps1` volá `gen_certs.ps1 -NoNewCa` při každém buildu – jen
vygeneruje `server_cert.h` z existujících souborů. Pokud CA chybí,
build skončí chybou (záměrně: nová CA by rozbila důvěru v zařízeních).

## Bezpečnostní poznámky

- Soukromý klíč **serveru** je uložený ve firmware (jinak to nejde).
  Kdo má binárku FW, může ho z ní vytáhnout. Kvůli omezení CA na
  `192.168.4.1` s ním ale jde „podvrhnout“ jen jiný modul na stejné
  adrese – pro konfigurační WiFi modelu přijatelné.
  Pozor: FW se vydává ve **veřejném** repozitáři (viz
  [build.md](build.md#vydání-nové-verze-na-github)), takže tento klíč
  je fakticky veřejný. Šifrování tedy chrání hlavně proti náhodnému
  odposlechu, ne proti cílenému útočníkovi s vlastním modulem.
- Soukromý klíč **CA** nikdy nedávat do gitu ani do FW. S ním by šlo
  vydat certifikát pro `192.168.4.1`, kterému věří všechna zařízení
  s nainstalovanou CA.

## Paměť modulu

Každé HTTPS spojení zabere ~45 kB RAM (buffery mbedTLS 2× 16 kB jsou
dané předkompilovanou knihovnou). Modul proto drží **max. 2 HTTPS
spojení** (s jedním si Chrome navzájem rušil vlastní spojení). Volná
RAM v klidu ~137 kB, při prohlížení ~60–100 kB, při nahrávání FW ~32 kB
(nahrávání se odmítne pod 30 kB – pak zavřít ostatní okna s web UI).
