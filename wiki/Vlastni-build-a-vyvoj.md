# Vlastní build a vývoj

## Jak projekt vznikal

Projekt je psaný **vibecodingem**: kód navrhuje a píše AI
([Claude Code](https://claude.com/claude-code)) podle zadání v běžné
řeči, autor ho zkouší na skutečném hardwaru a vrací zjištění. Typický
cyklus:

1. Nápad nebo problém („stabilizace má gainy přes 1, to je divné“).
2. AI prozkoumá kód a dokumentaci cizích systémů (ELRS, EdgeTX, Matek,
   FrSky…) a navrhne řešení se zdroji.
3. Autor rozhodne, AI implementuje, přeloží a odladí vzhled
   v simulátoru.
4. Autor otestuje na hardwaru (USB sériový výpis, telefon), chyby jdou
   zpět do bodu 1.

Na navázání mezi jednotlivými sezeními slouží
[CLAUDE.md](https://github.com/OK2MTW/FlightControler/blob/main/CLAUDE.md)
(pravidla projektu) a
[docs/HANDOFF.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/HANDOFF.md)
(aktuální stav, rozpracované úkoly). Celá historie rozhodnutí je
v [docs/README-status.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/README-status.md)
a v gitu.

## Sestavení (Windows)

Potřeba: Windows s PowerShellem, Git for Windows (kvůli `openssl`),
pro simulátor Node.js a Microsoft Edge nebo Chrome.

```powershell
git clone https://github.com/OK2MTW/FlightControler.git
cd FlightControler
powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1      # arduino-cli, ESP32 core 3.3.11, knihovny (lokálně v tools/)
powershell -ExecutionPolicy Bypass -File .\tools\gen_certs.ps1  # vlastní CA a certifikát pro HTTPS
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1      # kompilace
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5   # nahrání přes USB
```

- `gen_certs.ps1` vytvoří **vaši vlastní** certifikační autoritu.
  Soukromý klíč `certs/private/ca.key` nikdy nedávejte do gitu a
  zálohujte ho – bez něj nejde obnovit certifikát modulu.
  Vlastní CA pak nainstalujte do telefonu
  ([První spuštění](Prvni-spusteni#3-certifikát-pro-https-jednou-na-zařízení)).
- Výstup: `build/ota/FlightControler-<verze>.bin` (pro nahrání přes
  aplikaci) a `build/firmware.ino.merged.bin` (celý obraz pro USB).
- Verze je v souboru `VERSION`, mění se skriptem
  `tools\version.ps1 -Bump patch|minor|major`.
- Aplikace stahuje vydané verze z repozitáře
  `OK2MTW/FlightControler-firmware`. Ve vlastní odbočce (forku) změňte
  adresu v `firmware/web/index.html` a `tools/release.ps1`.

Podrobně: [docs/build.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/build.md).

## FW Mateku přes USB modulu (od FW 1.5.0)

Ověřeno na stole s FC IO 0.4.0 (16 kB za 9 s). Platí jen pro Matek s vlastním FW a zavaděčem
[FCBL](https://github.com/OK2MTW/FCBL) v2 (např.
[CRSF-PWM Stabilizer](https://github.com/OK2MTW/CRSF-PWM-Stabilizer)),
ne pro původní FW Mateku. Modul ESP funguje jako most mezi USB a
Matekem, Matek se přeprogramuje bez odpojování:

```powershell
python tools\matekfw.py --port COM5 info                    # FW, zavaděč a číslo modulu v Mateku
python tools\matekfw.py --port COM5 flash mstab-1.1.0.bin   # nahrání FW
```

- Jen v DISARM a s výstupem přes Matek. Po dobu mostu Matek nedostává
  kanály, přejde do failsafe a motor je vypnutý.
- Přerušené nahrávání nechá Matek v zavaděči, stačí příkaz zopakovat.
- Potřeba Python 3 s balíčkem `pyserial`.

## Simulátor web UI

Web UI se dá ladit na PC bez modulu. Simulátor napodobuje API modulu
a umí různé stavy (failsafe, nekalibrovaný modul, chyba senzorů,
modul nedostupný, nový FW).

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\websim.ps1     # spustí a otevře v prohlížeči
node tools\websim\wiki-shots.mjs                                  # snímky pro tuto wiki (wiki/img)
```

Všechny snímky v této wiki jsou ze simulátoru. Podrobně:
[docs/websim.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/websim.md).

## Struktura repozitáře

| Složka | Obsah |
|---|---|
| `firmware/` | Arduino sketch (C++), moduly senzorů, stabilizace, failsafe, web server |
| `firmware/web/` | web UI (jeden HTML soubor, service worker, manifest) – vše se přibalí do firmware |
| `tools/` | skripty: setup, build, vydání, certifikáty, simulátor |
| `docs/` | technická dokumentace a specifikace |
| `wiki/` | zdroj této wiki a snímky obrazovky |

## Jak přispět

Nápady, chyby a výsledky z letů: issues na GitHubu. Úpravy jsou vítané
pod podmínkami [licence](Licence).
