# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-08 (5. session). Poslední commit před handoffem:
`56385ea` (+ commit tohoto předání). Vše je commitnuté a pushnuté, FW 1.2.0
vydán, wiki zveřejněná.

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```text
Přečti si CLAUDE.md a docs/HANDOFF.md.
Pokračujeme vývojem FW 1.3.0 (test 1.2.0 na HW teď neděláme). Postupuj
podle úkolu 2b v HANDOFF.md v tomto pořadí:
1) oprava chyby z 1.2.0 - při ztrátě signálu i řízeném sestupu motor
   vždy hned vypnout, odstranit failsafe_thr_cap/failsafe_thr_to
   (firmware/failsafe.cpp, settings.h/.cpp, webui.cpp, web/index.html,
   tools/websim/mock.mjs, docs, wiki);
2) vlastní neutrály (střed s trimem) v kalibraci gimbalů
   (firmware/gimbal_cal.*, kalibrační blob CAL1 rozšířit s migrací -
   stávající kalibrace se nesmí ztratit), při ztrátě signálu serva na
   neutrály, selfcheck kontroluje neutrály (±5 %), volitelný selfcheck
   po každém zapnutí;
3) ARM v modulu (kanál nastavitelný, výchozí CH5), podmínky podle
   HANDOFF, DISARM = plyn -100 do Mateku i GP4;
4) stav do telemetrie FM (NO SC / DISARM / ARM ...), web UI, LED;
5) minimum gainů 10 %, spodní mez gainů 30 % při ztrátě signálu.
Před větší změnou (např. formát uložení kalibrace) se zeptej. Pak build,
simulátor (snímky wiki), docs a wiki, verze 1.3.0 (version.ps1 -Bump
minor), commit a release.ps1 - FW nenahrávej přes USB, chybu z 1.2.0
uveď v poznámkách k vydání. Nové režimy a adaptivní stabilizace (úkol
2c) až potom v 1.3.x.
```

## Stav projektu (stručně)

- **Běží na stole** (bez letu): modul a senzory, výstup na Matek, HTTPS
  web UI na `https://192.168.4.1`, aplikace v telefonu (PWA), OTA ze
  souboru i z GitHubu. FW 1.0.0 test na HW dopadl dobře. Podrobně
  [README-status.md](README-status.md).
- **FW 1.2.0 vydán na GitHub** (5. session, na HW netestován, uživatel
  test teď odložil a jde se do vývoje 1.3.0):
  - ztráta signálu: vždy kniply na střed, vynucená plná stabilizace
    (CH7/CH8 ignorovány), motor vypnut; stav `SYS_NO_LINK_STAB`
    (telemetrie `NO LINK`, LED oranžová rychle, web UI dlaždice „Stav“);
  - failsafe = volitelný řízený sestup navíc (pitch −3°, kroužení,
    **chybně plyn ≤ 40 % po 10 s – opravit v 1.3.0**);
  - detekce dosednutí `firmware/landing.h/.cpp` ve stínovém režimu
    (`LAND_DETECT_ACT 0`), `[diag]` `land/still/proof/gmax/adev`; prahy
    jsou odhad, změřit na HW;
  - nastavení se po aktualizaci nemění (struktura uložení stejná).
- **FW 1.1.0** (vydán, na HW netestován):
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

1. **Test FW 1.1.0 / 1.2.0 na HW** (uživatel, teď odloženo – jde se do
   vývoje): aktualizace z GitHubu, posuvníky gainů v %, chování při
   vypnutém vysílači (kniply na střed, stabilizace i v režimu Vypnuto),
   `gmax`/`adev` v `[diag]` na zemi pro prahy detekce dosednutí.
2. **Přepracování failsafe → FW 1.2.0** (HOTOVO, commit `56385ea`,
   vydáno; níže původní zadání a návrh pro kontext).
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
2b. **FW 1.3.0 – ARM, vlastní neutrály, stav do vysílače** (rozhodnuto
   2026-12-08, nezačato, **další na řadě** – test 1.2.0 odložen):
   - **CHYBA z 1.2.0 (opravit v 1.3.0):** řízený sestup (failsafe)
     nechává motor až 40 % plynu po dobu až 10 s – nebezpečné a
     v rozporu s předpisy. Oprava: při ztrátě signálu i Záchraně motor
     **vždy hned vypnout**; odstranit `failsafe_thr_cap`,
     `failsafe_thr_to` (FW, web UI, mock, docs, wiki). Záchranná
     stabilizace musí stačit, rychlost chvíli vydrží: buď se obnoví
     spojení, nebo model padne. Motor pro záchranu až s aktivní GPS
     navigací (zatím odloženo). V poznámkách k vydání uvést jako opravu
     chyby.
   - **Neutrály (trimy) v kalibraci gimbalů:** průvodce zaznamená
     min / **střed s trimem** / max každé osy (křidélko L, P, výškovka,
     směrovka). Výchylka kniplu se pak počítá od vlastního neutrálu,
     zvlášť do + a − (asymetrické rozsahy). Kalibrační blob rozšířit
     s migrací (stávající kalibrace se nesmí ztratit).
   - **Selfcheck kontroluje neutrály:** živé hodnoty kniplů (v klidu)
     musí sedět s uloženými neutrály (tolerance ~±5 %), jinak selfcheck
     neplatný (a hláška proč). Stabilizace do selfchecku nezasahuje
     (už dnes MODE_OFF).
   - **Při ztrátě signálu** serva na vlastní neutrály místo středu.
   - **Selfcheck po každém zapnutí** jen jako volitelné nastavení
     (výchozí vypnuto).
   - **ARM v modulu – povinné pro všechny**, kanál nastavitelný,
     výchozí CH5 (ELRS AUX1 = ARM, ověřeno: expresslrs.org Switch
     Configs). ARM jen při: platná kalibrace akcelerometru + platný
     selfcheck + signál OK + plyn na minimu + žádný průvodce kalibrace +
     hrana přepínače DISARM→ARM (nahoře po zapnutí = zůstává DISARM).
     DISARM = plyn −100 do Mateku i na GP4, serva a stabilizace běží.
     Ztráta signálu stav ARM drží (ve vzduchu plyn hned po návratu).
     Selfcheck jen v DISARM.
   - **Telemetrie FM (0x21):** `NO SC` (nejde ARM – chybí selfcheck /
     kalibrace), `DISARM`, `ARM MAN`, `ARM STAB`, `ARM A+B`, `FAILSAFE`,
     `ALT LIMIT`, `SELFCHECK`; totéž web UI a LED.
   - **Gainy:** minimum > 0 (např. 10 %, pilot stabilizaci vypíná
     režimem, ne gainem). Při ztrátě signálu spodní mez gainů 30 %
     (vypínatelné), podmínkou je kalibrace akcelerometru.
   - Opravit wiki „CH5 záměrně volný“ – doplnit zdroj ELRS (otevřený
     bod tím vyřešen).
2c. **FW 1.3.x – nové režimy a adaptivní stabilizace** (rozhodnuto
   2026-12-08, nezačato, po 1.3.0; ladění stabilizace v řadě 1.3.x).
   **Názvy už jsou ve FW 1.3.3 (jen přejmenování, chování zatím staré):**
   Vypnuto (MODE_OFF, `ARM MAN`), Vyrovnání (MODE_ALT_BANK, `ARM STAB`),
   Vyrovnání + směr (MODE_FULL, `ARM HDG`, zatím jen tlumení vybočení),
   CH8 Záchrana (`ARM RESCUE`, FLIGHT_MODE_RESCUE jen pro zobrazení,
   zatím tvrdá stabilizace a kniply fungují). Zbývá chování níže.
   Režim „Výška a náklon“ zaniká (regulace výšky by potřebovala motor –
   není to dron, ale letadlo / větroň s motorem i bez). Přečíslování
   režimů smí vrátit nastavení na výchozí, kalibrace zůstává.
   | CH7 / CH8 | Režim | Telemetrie |
   |---|---|---|
   | CH7 | **Vypnuto** – passthrough | `MAN` |
   | CH7 | **Vyrovnání** | `STAB` |
   | CH7 | **Vyrovnání + směr** | `HDG` |
   | CH8 / ztráta signálu | **Záchrana** (+ failsafe řízený sestup) | `RESCUE` / `FAILSAFE` |
   - **Oba pilotované režimy** (stejné gainy):
     - priorita pilota: korekce × `k = 1 − |výchylka od vlastního
       neutrálu| / P` (0..1), výchozí P = 50 %, nastavitelné; útlum
       platí pro úhlovou i tlumicí (D) složku;
     - plynulý návrat: při držení kniplu cílový úhel sleduje model, po
       puštění se vrací k vodorovné poloze, výchozí 3 s, nastavitelné;
     - náklon (křidélka) se srovnává k referenci ze selfchecku (selfcheck
       = model na zemi ve vodorovné „letové“ poloze);
     - **sklon (výškovka): jen tlumení poryvů a meze (např. ±30°), ne
       držení úhlu** – nebojovat s trimem rychlosti větroně. Úhel
       sklonu se drží jen v Záchraně a failsafe.
   - **Vyrovnání:** křidélka + výškovka, směrovka pilotovi (výjimka
     model bez křidélek: srovnává směrovkou jako dnes).
   - **Vyrovnání + směr:** navíc drží směr, když jsou kniply v neutrálu
     a model se srovnal; při zatáčení se cíl posouvá s modelem. Směr
     z integrace gyra (kompas ne – pravidlo „jen telemetrie“), nula
     gyra ze selfchecku; drží natočení, ne trať (vítr unáší). **Oprava
     kombinovaně:** malá odchylka směrovkou, větší i křidélky (malý
     náklon, max. ~10–15°); směrovka s washout tlumičem (nebojovat
     s ustáleným zatáčením). Model bez křidélek jen směrovkou.
   - **Záchrana:** ignoruje **všechny** povely pilota kromě CH8 (kniply
     na vlastní neutrály, **motor vždy vypnout** – i za cenu ztráty
     modelu nesmí letadlo s motorem pokračovat do zakázané zóny: mezi
     lidi, do zástavby, nad letiště do cesty letadlu/vrtulníku), plné gainy
     a autorita, bez priority pilota, drží náklon i sklon.
   - Monitor: živě zobrazit `k` a korekce (test na zemi). Ve wiki
     „Netestováno“ do ověření v letu.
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

- CH5 = ARM v ELRS: **ověřeno** (expresslrs.org Switch Configs: AUX1
  je ARM, 2polohový, v každém paketu; v ELRS 4.x už není povinný).
  Ve wiki doplnit zdroj (úkol 2b).
- Zpětná vazba k 1.2.0 až po testu na HW: prahy detekce dosednutí,
  chování stabilizace bez signálu.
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
  Hotový je jen **zobrazovací telemetrický skript pro Pocket**
  (`transmitter/SCRIPTS/TELEMETRY/fcstat.lua`, otestováno 2026-12-07
  na EdgeTX 2.10.5). **Příště (na pokyn): stejný přehled jako widget
  pro TX16S** (barevný 480×272, bez dotyku, verzi EdgeTX zjistit).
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

- **2026-12-07/08 (5.):** FW 1.2.0 (stabilizace vždy při ztrátě
  signálu, failsafe jako řízený sestup, detekce dosednutí ve stínovém
  režimu, stav bez signálu); rozbor GPS z Mateku (1 Hz → navigace
  zamítnuta, jen Home); návrh 1.3.0 (ARM na CH5, vlastní neutrály
  v kalibraci gimbalů, telemetrie stavu, oprava motoru ve failsafe)
  a 1.3.x (režimy Vypnuto / Vyrovnání / Vyrovnání + směr / Záchrana,
  priorita pilota); zásada „motor při záchraně vždy vypnout“.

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
