---
title: Build, nahrání a vydání firmware
status: ověřeno na HW (Waveshare ESP32-C3-Zero, Windows 11)
---

# Kompilace, nahrání a vydání firmware

Firmware je v [firmware/](../firmware/) jako Arduino sketch
(`firmware.ino` + moduly `.h`/`.cpp`, web UI v `firmware/web/`).
Toolchain (`arduino-cli`, core esp32, knihovny) je nainstalovaný lokálně
v [tools/](../tools/), nezávisle na systémovém Arduino IDE.

## Jednorázová příprava

```
powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1
```

Stáhne `arduino-cli` 1.5.1, core **esp32:esp32 3.3.11** a knihovny
(Adafruit NeoPixel 1.15.5, ArduinoJson 7.4.3, DShotRMT 0.9.5) do
`tools/arduino-data` a `tools/arduino-user` (v `.gitignore`).

Pro HTTPS je potřeba certifikační autorita v `certs/` (viz
[https-certifikat.md](https-certifikat.md)). Na novém počítači ji
**zkopírovat ze zálohy** (`certs/private/ca.key`), ne vytvářet novou –
jinak by se musela znovu instalovat do všech telefonů. `openssl` se
bere z PATH nebo z Git for Windows.

## Kompilace

```
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1
```

Skript postupně:

1. `gen_certs.ps1 -NoNewCa` – vygeneruje `firmware/server_cert.h`
   z certifikátu serveru (CA musí existovat),
2. `gen_web_assets.ps1` – zkomprimuje soubory z `firmware/web/` gzipem
   do `firmware/web_assets.h` (stránka, manifest, service worker,
   ikony, `ca.crt`),
3. vygeneruje `firmware/fw_version.h` s verzí ze souboru `VERSION`
   (viz [Verze firmware](#verze-firmware)),
4. přeloží sketch do `build/`,
5. zkopíruje aplikaci jako **OTA balíček**
   `build/ota/FlightControler-<verze>.bin` a vypíše velikost a SHA-256.

| Soubor | K čemu |
|---|---|
| `build/ota/FlightControler-<verze>.bin` | nahrání přes web UI / aplikaci (FC Info) |
| `build/firmware.ino.bin` | totéž (aplikace bez bootloaderu) |
| `build/firmware.ino.merged.bin` | kompletní obraz (bootloader + tabulka oddílů + aplikace) – **jen pro USB** |

Ikony aplikace (`firmware/web/icon-*.png`) se generují ručně jen při
změně vzhledu: `tools/gen_icons.ps1`.

## Nahrání přes USB

```
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5
```

ESP32-C3 má vestavěný USB (USB-Serial-JTAG) a do nahrávacího režimu se
přepne sám (`Hard resetting via RTS pin`). Tlačítko **BOOT** je potřeba
jen výjimečně – když firmware hned po startu spadne a USB port zmizí:
podržet BOOT, připojit USB, pustit.

Port drží jen jeden program – před nahráním zavřít sériový monitor.
Pozor: samotné otevření sériového portu (DTR/RTS) může modul restartovat.

## Nahrání přes WiFi (web UI / aplikace)

Záložka **FC Info** (dřív FW update) ve web UI:

- **Nový firmware z GitHubu** – aplikace si vydanou verzi stáhne sama
  (viz níže) a po připojení k modulu nabídne *Nahrát do modulu*,
- **Aktualizace ze souboru** – vybrat `build/ota/FlightControler-….bin`.

Modul obraz zapíše do druhého OTA oddílu, ověří ho a restartuje se.
Úspěch se pozná podle **přepnutí oddílu** (`app0` ↔ `app1`) a nové verze
v záhlaví. Nahrávání se odmítne, když má modul méně než 30 kB volné RAM
(zavřít ostatní okna s web UI). `.merged.bin` modul odmítne.

## Verze firmware

Verze má tvar **ETAPA.FUNKCE.OPRAVA**, například `1.2.3`. Pozice se čtou
zprava:

| Pozice | Příklad | Kdy se zvedá |
|---|---|---|
| OPRAVA (patch) | 1.2.3 → 1.2.4 | malá změna, oprava chyby |
| FUNKCE (minor) | 1.2.3 → 1.3.0 | nová funkce nebo sada funkcí |
| ETAPA (major) | 1.2.3 → 2.0.0 | dokončená etapa projektu |

Při zvednutí vyšší pozice se nižší nulují. První verze s tímto
číslováním je **1.0.0** (do té doby se FW značil datem a časem buildu
`yyyy-MM-dd_HHmm`).

- Číslo je v souboru [VERSION](../VERSION) v kořeni repa (commituje se).
- Mění ho skript, nebo se dá přepsat ručně:

  ```powershell
  .\tools\version.ps1                 # vypíše verzi
  .\tools\version.ps1 -Bump patch     # oprava
  .\tools\version.ps1 -Bump minor     # nová funkce
  .\tools\version.ps1 -Bump major     # nová etapa
  .\tools\version.ps1 -Set 1.0.0      # nastavit přímo
  ```

- Build ji zapíše do `fw_version.h` (`FW_VERSION`), modul ji hlásí
  v `/api/version` (`version`) a stejně se jmenuje balíček.
- Verze se zvedá **při vydání**. Buildy mezi vydáními mají stejné číslo
  jako poslední vydání a rozliší se datem kompilace, které web UI
  ukazuje v závorce za verzí.
- Aplikace porovnává verze číselně. Cokoli, co není `X.Y.Z` (staré
  datumové verze, `dev` z Arduino IDE), bere jako starší než každou
  `X.Y.Z`.

## Vydání nové verze na GitHub

```powershell
.\tools\version.ps1 -Bump minor               # 1. zvednout verzi
git add VERSION; git commit ...               # 2. commitnout (s ostatními změnami)
.\tools\release.ps1 -Notes "Co je nového"     # 3. vydat
.\tools\release.ps1 -Notes "..." -NoBuild     # použít poslední build
```

`release.ps1` skončí chybou, když verze v `VERSION` není vyšší než
vydaná verze v `latest.json`, aby se vydání nepřepsalo omylem.
Parametr `-Force` vydá i tak.

Spouštět v PowerShellu přímo (`& .\tools\release.ps1`), ne přes
`powershell -File` – jinak se rozbije diakritika v poznámkách.

Skript přeloží FW a do **veřejného** repozitáře
[OK2MTW/FlightControler-firmware](https://github.com/OK2MTW/FlightControler-firmware)
(lokální klon `..\FlightControler-firmware`) nahraje:

- `firmware/FlightControler-<verze>.bin` (posledních 5 verzí),
- `FlightControler-latest.bin` – statický odkaz na nejnovější,
- `latest.json` – verze, velikost, SHA-256, poznámky (čte aplikace),
- GitHub Release `v<verze>` s balíčkem (historie pro lidi).

Zdrojový kód je ve veřejném repozitáři `OK2MTW/FlightControler`. Do
repa s firmware se při každém vydání kopíruje i `LICENSE`
a `THIRD-PARTY-NOTICES.md` a README odkazuje na zdrojový kód (GPL).
Aplikace stahuje z `raw.githubusercontent.com` – stažení z GitHub
Releases prohlížeč nepovolí (chybí CORS hlavička). Raw obsah má cache
~5 min, nová verze se v aplikaci může objevit se zpožděním.

Před vydáním commitnout změny – `latest.json` obsahuje zkrácený hash
commitu zdrojového repa (`source`).

## Wiki

Zdroj wiki je ve složce [wiki/](../wiki/) (stránky `*.md`, snímky
`wiki/img/` ze simulátoru, viz [websim.md](websim.md#snímky-pro-wiki)).
GitHub wiki je samostatné git repo, zveřejní se skriptem:

```powershell
& .\tools\publish-wiki.ps1 -DryRun   # jen ukáže změny
& .\tools\publish-wiki.ps1           # commit + push do <repo>.wiki.git
```

- Odkazy `img/x.png` se při kopírování přepíšou na adresu souboru
  v hlavním repu (`github.com/OK2MTW/FlightControler/raw/main/wiki/img/`),
  obrázky se do wiki repa nekopírují. Funguje jen u **veřejného** repa
  a až po pushnutí obrázků do `main`.
- Wiki repo vznikne až po zapnutí wiki (Settings → Features → Wikis)
  a vytvoření první stránky na webu.
- Stránky ve wiki, které ve zdroji nejsou, skript smaže – wiki se
  upravuje jen ve zdroji, ne na webu.

## Nastavení desky

FQBN: `esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=no_fs`

- **USB CDC On Boot: Enabled** – `Serial` je nativní USB, UART0
  (GPIO20/21) zůstává volný pro přijímač.
- **Partition Scheme: No FS 4MB (2MB APP x2)** (`no_fs`) – dva OTA
  oddíly po 1984 kB, bez souborového systému (web UI je ve firmware).
  NVS (nastavení, kalibrace) je na stejném místě jako u výchozího
  schématu – při přechodu se nastavení zachovalo.

## Známý stav (6. 12. 2026)

- Flash: ~1,24 MB z 1,98 MB (61 %) – zbývá ~790 kB na další funkce.
- RAM: globální proměnné ~40 kB (12 %); volná halda za běhu ~137 kB
  v klidu, ~60–100 kB při prohlížení přes HTTPS, ~32 kB při nahrávání FW.
