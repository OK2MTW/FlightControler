# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-07 (4. session). Poslední commit před handoffem:
`0ff3cc3`. Vše je commitnuté a pushnuté, wiki zveřejněná.

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```
Přečti si CLAUDE.md a docs/HANDOFF.md.
Minule jsme vydali FW 1.1.0 (gainy stabilizace v procentech 0-100 %,
nový parametr max. korekce), zveřejnili repo pod GPL-3.0 a připravili
wiki se snímky ze simulátoru, fotkami modulů a dvěma schématy zapojení
(s Matekem a bez Mateku). Nejdřív se mě zeptej, jak dopadla aktualizace
na 1.1.0 z GitHubu a chování nových posuvníků gainů na HW (procenta,
popisky pod posuvníky, max. korekce; koncové výchylky mají zůstat
z kalibrace). Případné chyby oprav a vydej jako 1.1.1 (version.ps1
-Bump patch, commit, release.ps1) - FW nenahrávej přes USB. Pak se
zeptej, jestli chci dál upravovat wiki, nebo pokračovat laděním web UI
v simulátoru (sticky lišta, @media breakpointy).
```

## Stav projektu (stručně)

- **Běží na stole** (bez letu): modul a senzory, výstup na Matek, HTTPS
  web UI na `https://192.168.4.1`, aplikace v telefonu (PWA), OTA ze
  souboru i z GitHubu. FW 1.0.0 test na HW dopadl dobře. Podrobně
  [README-status.md](README-status.md).
- **FW 1.1.0 vydán na GitHub** (v modulu zatím není, uživatel testuje
  aktualizaci z GitHubu):
  - gainy 0–100 % (uloženo 0..1), 100 % = plná výchylka při 15°
    (yaw 50 °/s, Kd 250 °/s), výchozí 40 %;
  - nový parametr `max_correction` (autorita korekce, výchozí 100 %),
    CH8 nouzová stabilizace ho ignoruje;
  - NVS MAGIC `FCS2` → nastavení se po aktualizaci vrátí na výchozí,
    kalibrace a koncové výchylky (blob `CAL1`) zůstávají;
  - pod posuvníky fyzikální význam (`hintAngleGain` aj. v `index.html`).
- **Repo veřejné** od 6. 12. 2026: GPL-3.0-or-later (kód), CC BY-SA 4.0
  (docs, wiki), `THIRD-PARTY-NOTICES.md`, README s motivací
  (vibecoding), wiki <https://github.com/OK2MTW/FlightControler/wiki>.
- **Wiki** (zdroj `wiki/`, zveřejnění `tools\publish-wiki.ps1`):
  - 12 stránek + nová „Zapojení bez Mateku“ (označená Netestováno);
  - snímky ze simulátoru `tools/websim/wiki-shots.mjs` (max. jedna
    obrazovka, výřezy přes `clip`, ve stránkách `width="260"`);
  - fotky modulů hotlinkem s uvedením zdroje (Waveshare, Matek, Elecbee
    GY-86, MyFPV EP1, schéma EP z ExpressLRS);
  - schémata zapojení `tools/websim/zapojeni.mjs` →
    `wiki/img/zapojeni.png` (s Matekem, čárkovaně alternativní DShot ESC
    na GP4) a `wiki/img/zapojeni-prime-pwm.png` (bez Mateku).
- **Zapojení u autora** (zapsané v docs a schématu): přijímač Happymodel
  EP1, modul napájený z pinu 5V Mateku (střední piny servo konektorů,
  BEC z ESC, ne 4V5), GY-86 do pinu 3.3V (VCC_IN volný), Matek CH1
  křidélko L, CH2 výškovka, CH3 plyn, CH4 směrovka, CH5 záměrně volný,
  CH6 křidélko P.

## Na čem se pracuje / další krok

1. **Test FW 1.1.0 na HW** (uživatel): aktualizace z GitHubu přes
   aplikaci, posuvníky v %, popisky, max. korekce, stabilizace reaguje
   úměrně (40 % ≈ plná výchylka při 37,5°).
2. **Ladění vzhledu web UI v simulátoru** (z minula, nezačato):
   - sticky lišta má pevné `top:64px` (při zalomení hlavičky překryv);
   - web UI nemá `@media` breakpointy.
3. Po změně UI přegenerovat snímky wiki (`node tools\websim\wiki-shots.mjs`)
   a zveřejnit (`& .\tools\publish-wiki.ps1`).
4. Nápad: `MODULE_VERSION` v `tools/websim/mock.mjs` srovnávat s `VERSION`
   ručně – při vydání nové verze nezapomenout (záhlaví snímků).

## Otevřené body (čekají na uživatele / HW)

- Ve schématu a wiki je „CH5 záměrně volný (v ELRS je to přepínač
  ARM)“ – tvrzení o ELRS není ověřené ve zdroji; uživatel důvod
  nepotvrdil (řekl jen „kvůli jeho vlastnostem“). Ověřit
  v dokumentaci ExpressLRS, případně upravit text.
- Zapojení bez Mateku (přímé PWM + DShot) netestováno na HW.
- Test telemetrie s vysílačem (EdgeTX → Telemetrie → Objevit senzory).
- Matek hlásí ~5,5 V, nejspíš napájení z BEC. Ověřit zapojení VBAT
  Mateku.
- Neověřené automatické vypnutí WiFi po 5 min nečinnosti.
- Záloha `certs/private/ca.key` (uživatel). Certifikát serveru platí do
  9. 3. 2029.
- Otázka k UI: přejmenovat i `<title>` a název PWA na „Flight
  Controler“? (zatím jen horní lišta).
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

- **2026-12-06/07 (4.):** FW 1.1.0 (gainy v %, max. korekce), zveřejnění
  repa (GPL-3.0, CC BY-SA, README), wiki se snímky ze simulátoru,
  fotkami modulů a schématy zapojení (s Matekem / bez Mateku),
  `publish-wiki.ps1`; FW se už nenahrává přes USB, jen vydává na GitHub.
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
