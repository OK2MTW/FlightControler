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
2. **Přepracování failsafe → FW 1.2.0** (A–E hotovo v noci 2026-12-07/08,
   vydáno na GitHub, **čeká na test na HW**; detekce dosednutí ve
   stínovém režimu `LAND_DETECT_ACT 0` v `firmware/landing.h`).
   Zjištění v kódu: bez aktivního failsafe se při ztrátě signálu
   nestabilizuje (jen plyn −100, [failsafe.cpp:8](../firmware/failsafe.cpp),
   [stabilizer.cpp:177](../firmware/stabilizer.cpp)); i se zapnutým
   failsafe se v CH7 = OFF neuplatní pitch −3° ani stabilizace křidélek
   (mix podle režimu, [stabilizer.cpp:132-145](../firmware/stabilizer.cpp));
   korekce se přičítají k posledním polohám kniplů a drží se poslední CH8;
   „ukončení při přistání“ v docs/wiki ve FW není.
   - **A. Základní stabilizace při ztrátě signálu** – vždy, nevypínatelná,
     nezávislá na CH7 i nastavení failsafe: kniply pilota na střed,
     vynucený MODE_FULL (i z ALT_BANK, včetně rudderu), CH8 ignorovat
     (běžné gainy), **motor hned vypnout**. Reference: selfcheck, bez něj
     kalibrace akcelerometru (ref 0°); bez IMU serva na střed.
   - **B. Rozšířený failsafe** (dnešní, vypínatelný, vyžaduje selfcheck):
     staví na A + řízení letu (pitch −3°, rudder 20 % kroužení, plyn
     ≤ 40 %, po 10 s vypnout). V UI přejmenovat (např. „Failsafe – řízený
     sestup“).
   - **C. Stavy:** odlišit „bez signálu – stabilizace“ (A) od FAILSAFE (B)
     v telemetrii (0x21), web UI, LED, `[diag]`.
   - **D. Detekce dosednutí** (při A i B), viz návrh níže.
   - **E. Docs/wiki:** Failsafe-a-vyskovy-strop.md, functional-spec.md
     (Failsafe), algorithm.md (stavový automat), parameters.md; mock
     simulátoru, přegenerovat snímky, wiki publikovat; vydat 1.2.0.

   **Návrh detekce dosednutí** (kombinace všech vstupů, kompas se
   nepoužívá – je jen telemetrie):
   - Podmínky současně po dobu T (např. 5 s), nejdřív pár sekund po
     ztrátě signálu: gyro všech os pod prahem šumu, |a| ≈ 1 g s malým
     rozptylem, roll/pitch se nemění, baro: výška se nemění a
     stoupavost ≈ 0 (absolutní výška se nepoužívá).
   - Plus aspoň jeden „důkaz země“: (a) korekce stabilizace je velká /
     v saturaci a poloha se přesto nemění (model je opřený, řízení nemá
     účinek – typicky křídlo na zemi), (b) těsně před klidem náraz
     (špička akcelerace), (c) v režimu B je rudder 20 % a model se
     netočí (ve vzduchu musí kroužit). Bez důkazu jen po mnohem delším
     klidu (např. 30 s).
   - Riziko „větroň visí ve větru“: v B ho vyloučí (c) – kroužení nejde
     viset; v A (vodorovně, bez kroužení) ho kryje požadavek na důkaz /
     dlouhý klid a turbulence, která rychle překročí práh gyra.
   - Akce po dosednutí: stabilizace přestane zasahovat, serva na střed
     (ne trápit serva opřená o zem), motor zamčený.
   - **Vratné:** jakýkoliv pohyb nad práh (gyro, akcelerace) → okamžitě
     zpět stabilizace (motor zůstává vypnutý). Falešná detekce ve vzduchu
     = jen serva na střed u vyváženého větroně, než ho pohne vzduch.
   - **Pojistka motoru:** po detekovaném dosednutí se motor po návratu
     signálu rozběhne až po stažení plynu na minimum (aby se neroztočil
     v ruce). Při obnově signálu ve vzduchu dostane pilot plyn hned.
   - Prahy změřit na HW (šum gyra/akcelerace na zemi a v letu). Nejdřív
     **stínový režim**: detekce jen hlásí (stav, telemetrie, `[diag]`),
     nic neovládá; akce zapnout až po ověření v letu. Ve wiki
     „Netestováno“.
3. **GPS z Mateku – jen načíst a uložit Home** (schváleno 2026-12-07,
   nezačato, po bodu 2). Rozbalit rámec CRSF 0x02 od Mateku (lat/lon
   int32 °×1e7, rychlost, kurz °×100, výška m+1000, počet satelitů;
   big-endian, škálování rychlosti ověřit na HW), dál ho přeposílat do
   vysílače beze změny. **Home pozice** se zaznamená před startem jen
   při **≥ 10 satelitech**; průběžně se zpřesňuje na zemi, zamkne se
   při vzletu (plyn nad prahem), jen v RAM (každý let nová). Bez 10 sat
   Home neplatná. Zobrazit v aplikaci (počet satelitů, Home platná /
   neplatná), `[diag]`. Řízení ani failsafe Home zatím **nepoužívají**.
   GPS je dostupná jen ve výstupním režimu přes Matek.
4. **Ladění vzhledu web UI v simulátoru** (z minula, nezačato):
   - sticky lišta má pevné `top:64px` (při zalomení hlavičky překryv);
   - web UI nemá `@media` breakpointy.
5. Po změně UI přegenerovat snímky wiki (`node tools\websim\wiki-shots.mjs`)
   a zveřejnit (`& .\tools\publish-wiki.ps1`).
6. Nápad: `MODULE_VERSION` v `tools/websim/mock.mjs` srovnávat s `VERSION`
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
- **Navigace podle GPS** (držení pozice při ztrátě signálu, návrat
  na Home, kroužení nad Home): **zamítnuto pro teď** – GPS přes Matek
  má jen 1 Hz (ověřeno uživatelem), na řízení nestačí. Rozbor rizik
  (uletění, klesání nad pilotem, vítr, testovací přepínač) je
  v historii 5. session; Home se už ukládá (úkol 3) pro budoucí využití.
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
