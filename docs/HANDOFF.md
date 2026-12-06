# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-06 (3. session). Poslední commit před handoffem:
`95b9fff`. Vše je commitnuté a pushnuté (kromě untracked `docs/img/`).

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```
Přečti si CLAUDE.md a docs/HANDOFF.md.
Minule jsme zavedli verzování FW ETAPA.FUNKCE.OPRAVA (soubor VERSION,
tools\version.ps1, kontrola v release.ps1) a vydali FW 1.0.0 na GitHub;
1.0.0 je nahraný v modulu přes USB. Nejdřív se mě zeptej, jak dopadl
test na HW (FW 1.0.0 v záhlaví, nové UI, kalibrace akcelerometru
s modelem) a podle výsledku oprav chyby - oprava se vydává jako 1.0.1
(tools\version.ps1 -Bump patch, commit, release.ps1). Pak ověř, jestli
mám v .claude/settings.local.json povolení pro release.ps1 a git push,
a pokračujeme laděním vzhledu web UI v simulátoru (sticky lišta,
@media breakpointy).
```

## Stav projektu (stručně)

- **Běží na stole** (bez letu):
  - modul a senzory;
  - výstup na Matek;
  - HTTPS web UI na `https://192.168.4.1`;
  - aplikace v telefonu (PWA, offline start);
  - OTA ze souboru i z GitHubu.
  - Podrobně viz [README-status.md](README-status.md).
- **Telemetrie do vysílače** je hotová ve FW, ale neověřená s vysílačem.
- **Simulátor web UI** je hotový ([websim.md](websim.md)). Nově sám
  načte změněný `tools/websim/mock.mjs` (není třeba restart).
- **Verze FW 1.0.0** (nové číslování `ETAPA.FUNKCE.OPRAVA`):
  - číslo v souboru `VERSION`, zvedá `tools\version.ps1 -Bump
    patch|minor|major`, pravidla v [build.md](build.md#verze-firmware);
  - `release.ps1` odmítne verzi, která není vyšší než vydaná (`-Force`);
  - aplikace porovnává verze číselně, staré datumové = starší;
  - z telefonu nabízí jen **novější** FW než v modulu (dřív nabídla
    starší a ten se omylem nahrál – opraveno, součást 1.0.0);
  - 1.0.0 vydán na GitHub a nahrán v modulu přes USB (běží, `[diag]` OK).
- **Web UI přestavěné** (je ve FW 1.0.0, na telefonu zatím neprověřené):
  - název „Flight Controler“; záložky Stav, Konfigurace (dřív Kanály),
    Monitor, Stabilizace (dřív Gainy), Řízení výšky (dřív Výška),
    Failsafe, Kalibrace, Orientace, Test serv, FC Info (dřív FW update);
    ID stránek (`#/channels`, `#/gains`, `#/altlimit`, `#/ota`) zůstala;
  - sbalovací bloky (`.card.fold`), na každé stránce rozbalený jen jeden;
  - slidery: popisek nad, stejná délka, vpravo editovatelné číslo
    (`sliderRow`, `onSlide`, `onSlideNum`);
  - Stav: Live stav jen 7 údajů, WiFi přepínačem;
  - měření baterie přesunuto do Konfigurace, orientace magnetometru do
    záložky Orientace.
- **Kalibrace akcelerometru předělaná** (FW + UI, ověřeno jen
  v simulátoru a výpočet na simulovaných datech):
  - průvodce řídí FW (`firmware/accel_cal.cpp`), UI ukazuje obrázky
    letadla v 6 polohách a živou kontrolu polohy;
  - kontrola každého měření a výsledku (fit elipsoidu), špatná kalibrace
    se neuloží; detail v [functional-spec.md](functional-spec.md);
  - opravena chyba: po kalibraci zůstala stabilizace vypnutá do restartu.
- **Měřeno na HW:**
  - halda ~137 kB v klidu, OTA běží při ~32 kB;
  - flash 61 % (~780 kB volno);
  - telemetrie 17 vlastních rámců/s bez zahazování.

## Na čem se pracuje / další krok

1. **Untracked `docs/img/`** = zkušební snímky ze simulátoru; rozhodnout,
   zda je mazat, nebo nechat pro manuál.
2. **Test na HW** (FW 1.0.0 už je v modulu, uživatel testuje později):
   - v záhlaví „FW 1.0.0“, FC Info nenabízí starší FW z telefonu;
   - kalibrace akcelerometru s modelem: živá kontrola polohy, odmítnutí
     pohybu / neotočení / náklonu, poctivá kalibrace projde (meze:
     offset ±0,25 g, měřítko 0,85–1,15 – kdyby odmítal dobré, uvolnit);
   - po kalibraci stabilizace funguje bez restartu;
   - nové UI na A55 (sbalování, slidery, přepínač WiFi).
3. **Ladění vzhledu web UI v simulátoru** pokračuje. Zbývá:
   - sticky lišta má pevné `top:64px` (při zalomení hlavičky překryv);
   - web UI nemá `@media` breakpointy.
4. Snímky pro manuál/wiki (`tools\websim.ps1 -Shots`) až po odladění.

## Otevřené body (čekají na uživatele / HW)

- **Oprávnění pro Claude:** uživatel chce, aby Claude na pokyn spouštěl
  `release.ps1` a `git push` (GitHub = jeho prostor). Pravidla si musí
  přidat sám (`/permissions` → Allow, uložit do Project local), Claude
  zápis do nastavení oprávnění nesmí. Na konci session soubor
  `.claude/settings.local.json` neexistoval – ověřit; push ale prošel.
- Telefon má v úložišti aplikace starý FW 2026-12-06_0140 – po
  kontrole GitHubu se nahradí 1.0.0 (stará aplikace by 1.0.0 nestáhla,
  nová už ano).
- Test telemetrie s vysílačem (EdgeTX → Telemetrie → Objevit senzory).
- Matek hlásí ~5,5 V, nejspíš napájení z BEC. Ověřit zapojení VBAT
  Mateku.
- Neověřené automatické vypnutí WiFi po 5 min nečinnosti.
- Záloha `certs/private/ca.key` (uživatel). Certifikát serveru platí do
  9. 3. 2029.
- Otázky k UI, nerozhodnuté:
  - přejmenovat i `<title>` a název PWA na „Flight Controler“? (zatím
    jen horní lišta);
  - blok Výstup ESC stále nabízí DShot300/600, ačkoli pravidlo je jen
    PWM – odebrat?
- Vědomá rizika:
  - privátní klíč serveru je fakticky veřejný (je v .bin ve veřejném
    repu);
  - heslo WiFi `stabilizer123` je stejné pro všechny moduly.

## Odloženo – nevyvíjet bez pokynu

- **UI ve vysílači** (EdgeTX, TX16S bez dotyku a Pocket 128×64, včetně
  selfcheck) je hotové jako spec v [vysilac-ui-spec.md](vysilac-ui-spec.md).
  Před začátkem zjistit verze EdgeTX/ELRS u uživatele.
- **Konfigurace Mateku** z web UI i z vysílače.
- **10kanálový Matek**: projekt na něj není připravený.
- **Obecný mixer pro víceservové modely**: samostatný budoucí projekt
  ([future-multiservo-mixer-project.md](future-multiservo-mixer-project.md)).

## Historie sessions (nejnovější nahoře)

- **2026-12-06 (3.):** verzování FW `ETAPA.FUNKCE.OPRAVA` (VERSION,
  version.ps1, kontrola v release.ps1, číselné porovnání v UI), vydán
  a nahrán FW 1.0.0, oprava nabízení staršího FW z telefonu.

- **2026-12-06 (2.):** web UI přestavěné (sbalovací bloky, názvy záložek,
  slidery), kalibrace akcelerometru s obrázky letadla a kontrolou ve FW,
  simulátor načítá mock.mjs za běhu.
- **2026-12-06:**
  - HTTPS stabilizace: 2 TLS spojení, jen IP; captive portal a DNS
    zrušeny.
  - Kompas jen telemetrie.
  - Plná telemetrie.
  - PWA.
  - FW z GitHubu (veřejné repo a `release.ps1`).
  - Dokumentace.
  - Specifikace UI ve vysílači.
  - Simulátor web UI na PC.
  - Navazování sessions (CLAUDE.md, HANDOFF.md, `/navaz`, `/predani`).
- **2026-12-05:**
  - Import do gitu.
  - Fáze 0–3: esp_http_server, gzip assets, OTA, HTTPS s vlastní CA.
  - Baterie z Mateku.
- **2026-10-24/25:** první bring-up na HW (zjištění: ESC bez DShotu,
  Matek odpovídá telemetrií).
