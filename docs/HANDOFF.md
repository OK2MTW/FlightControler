# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-12 (15. session). Poslední commit před handoffem:
`3c84268` (+ commit tohoto předání). Hlavní projekt beze změn: FW 1.4.0
vydán na GitHub (v modulu zatím nejspíš 1.3.7, test na zemi zatím
neproběhl), wiki zveřejněná.

12.–15. session byly věnované vedlejším podprojektům na desce Matek:

- podprojekt 1 (I/O modul pro ESP32, paměť `io-module-spec-local`) –
  lokální, mimo git, pozastaven;
- **podprojekt 2 „Matek Stabilizátor“ je hotový a veřejný** jako
  samostatné repo **<https://github.com/OK2MTW/CRSF-PWM-Stabilizer>**
  (lokálně `c:\Dev\CRSF-PWM-Stabilizer`, paměť `stab-module-local`):
  vlastní FW pro Matek CRSF-PWM-6 + GY-86 + přijímač ELRS, FW 1.0.0
  vydán 2026-12-12, wiki, článek na blog hotový. Repo je anglicky
  (zveřejnění celosvětově), skripty do vysílače en + cs. Uživatel ho
  prohlásil za dokončený; další iterace = opravy a vylepšení podle
  testů, které uživatel přinese později.

**Příští úloha podle uživatele: ostatní projekty** – v tomto repu test
FW 1.4.0 na zemi (úkol 0 níže).

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```text
Přečti si CLAUDE.md a docs/HANDOFF.md.
0) Hlavní projekt má přednost (body 1–5). Podprojekt 2 je hotový
   a veřejný jako samostatné repo OK2MTW/CRSF-PWM-Stabilizer
   (c:\Dev\CRSF-PWM-Stabilizer, paměť stab-module-local). Když uživatel
   přinese výsledky testu jeho FW 1.0.0 (protokol
   https://claude.ai/artifact/Wp4fgsWki2URrno6zC6QAT) nebo z letu,
   pracuj v tom repu: anglicky (kód, docs, wiki, commit zprávy), české
   texty jen v transmitter/cs; opravu vydej jako 1.0.x (tools/build.py
   --release, commit, push, gh release, wiki push do .wiki.git).
Na GitHubu je FW 1.4.0 (netestovaný): Auto Trim na CH9, selfcheck jen
z aplikace, výška se nuluje po zapnutí a při každém ARM.
1) Uživatel testuje na zemi podle interaktivního protokolu „Test FW
   1.4.0 na zemi“ (https://claude.ai/artifact/8y9QWfLFZpE4sQkPoAqwed,
   úkol 3 v HANDOFF.md) a výsledky vloží do chatu. Projdi je bod po
   bodu, u „Částečně / Nefunguje“ dohledej příčinu v kódu
   (firmware/autotrim.cpp, firmware/stabilizer.cpp, firmware/web/)
   a oprav jako FW 1.4.x. Když se uživatel nejdřív ptá, jestli protokol
   funguje na telefonu, oprav artifact (edit_version).
2) (fcstat.lua s texty Auto Trimu je na SD kartě od 2026-12-11.)
3) GPS Home, Auto Tune a přechod na ESP32-S3-Zero + přímé GPS jsou
   odložené (sekce „Odloženo“), nezačínat bez pokynu. Vzhled web UI se
   plošně neladí, jen hned na konkrétní komentář uživatele.
4) (Lokální podprojekt – viz bod 0.)
5) Když se připojí modul stabilizátoru (COM5), zjisti jeho MAC
   (`USB\VID_303A&PID_1001\<MAC>` ve Windows, bez resetu) a doplň ji do
   globální evidence modulů jako E2 (skill `evidence-modulu`, artifact
   https://claude.ai/artifact/JLyQ3znTV9JdNhw7QHdPkT).
Každý hotový build = commit, push, release.ps1, wiki (FW přes USB jen
na pokyn). Nové chování ve wiki označit Netestováno. Pro test další
verze FW připrav stejný protokol (nový artifact).
```

## Stav projektu (stručně)

- **FW 1.4.0** (8. session, 2026-12-08, vydáno, netestováno):
  - Auto Trim na CH9 (`firmware/autotrim.cpp`): jednorázový běh za letu
    v jakémkoli režimu, korekce k neutrálům gimbalů (výchozí 0, maže se
    s kalibrací), body bez motoru / s motorem s interpolací podle výkonu,
    křidélka L/P zvlášť, směrovka nakonec; ukládá se po DISARM; FM
    `TRIM/TRIM OK/TRIM PART/TRIM ERR`, blok v aplikaci, `fcstat.lua`;
  - selfcheck už jen z aplikace (`ch_selfcheck` → `ch_autotrim`);
  - výška se nuluje po zapnutí a při každém ARM (oprava ~30 m po zapnutí),
    může být záporná.
  - **Auto Tune** (po vzoru INAV, ladí FF/rate) – otevřené téma na
    některou příští session, nevyvíjet bez pokynu.
- **FW 1.3.5–1.3.7** (7. session, 2026-12-08, vydáno, v modulu):
  - 1.3.5: nové chování režimů – priorita pilota (`pilot_priority`,
    50 %), plynulý návrat náklonu (`return_time`, 3 s), výškovka
    v pilotovaných režimech jen tlumí (Kd) a hlídá mez (`pitch_limit`,
    ±30°), Vyrovnání + směr drží směr z integrace gyra
    (`hdg_max_bank`, 10°, washout směrovky), Záchrana CH8 ignoruje
    kniply a drží náklon i sklon, Monitor „Stabilizace živě“; oprava
    `settingsLoad` (přijme jakoukoli kratší délku bloku od FCS3);
  - 1.3.6: `rescue_pitch` (sklon přídě v Záchraně, −3°);
  - 1.3.7: motor v Záchraně vypnutý do srovnání modelu, pak plyn
    pilota do `rescue_throttle` (40 %), pevné pravidlo v CLAUDE.md
    upraveno; při ztrátě signálu motor vždy vypnutý.
  - Na zemi ověřeno: nastavení po aktualizaci, nový blok v aplikaci,
    motor při ztrátě signálu, motor v Záchraně (1.3.7). Neověřeno:
    priorita pilota, návrat, držení směru, výškovka v Záchraně; let.
  - Kontrola směru korekce před letem je ve wiki teď s CH8 Záchranou
    (Vyrovnání úhel sklonu nedrží).
- **FW 1.3.0–1.3.4** (6. session, na HW ověřeno na stole s vysílačem,
  viz [README-status.md](README-status.md)):
  - 1.3.0: ARM/DISARM (CH5), vlastní neutrály v kalibraci gimbalů,
    kontrola neutrálů v selfchecku, stav do telemetrie FM, motor ve
    failsafe vždy vypnutý (oprava chyby 1.2.0), gainy min. 10 %;
  - 1.3.1: samostatné uložení / ověření středů; 1.3.2: kalibrace
    gimbalů rovnou ověří středy, PWA se spustí i bez modulu (SW cachuje
    postupně kvůli 2 TLS), srozumitelné stažení / nahrání FW z GitHubu,
    nastavení proudového senzoru a kapacity baterie Mateku (pole
    uložená ZA `magic`, kratší blob FCS3 se načte bez resetu);
  - 1.3.3: přejmenování režimů (Vypnuto / Vyrovnání / Vyrovnání + směr /
    Záchrana, FM `ARM MAN/STAB/HDG/RESCUE`), chování beze změny;
  - 1.3.4: FM nese režim i v DISARM (`DIS MAN/STAB/HDG/RESCUE`).
- **Skript ve vysílači** `transmitter/SCRIPTS/TELEMETRY/fcstat.lua`
  (RadioMaster Pocket, EdgeTX 2.10.5, otestováno): ARM/DISARM, režim
  z FM (sedí s mapováním CH7 v modulu), baterie, RSSI, LQ. ELRS *Telem
  Ratio* 1:16 zkrátí zpoždění z ~2 s pod 1 s (ve wiki Displej ve
  vysílači). Na SD kartě uživatele je aktuální verze; jeho cizí skript
  `gplusl.lua` byl opraven (chyba getValue(nil)).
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

0. **Test 1.4.0 na zemi** (čeká na uživatele): po zapnutí a ARM výška
   ~0 m; Auto Trim na stole s `autotrim_min_alt = 0` bez vrtule (CH9
   nahoru, model v klidu → `TRIM OK`, korekce v aplikaci, po DISARM
   uloženo; pohyb kniplu → `TRIM ERR`); selfcheck tlačítkem v aplikaci.
1. **Test 1.3.5–1.3.7 na zemi** (čeká na uživatele): Monitor →
   „Stabilizace živě“ – ve Vyrovnání priorita náklonu 100 % s puštěnými
   kniply a 0 % s křidélky vychýlenými o polovinu, návrat do vodorovné
   polohy; ve Vyrovnání + směr „drží“ a směrovka vrací model při otočení;
   v Záchraně výškovka drží příď mírně dolů. Kód: `firmware/stabilizer.cpp`
   (konstanty nahoře, větve `autoStab` / pilotované režimy, motor
   v Záchraně u throttle), popis `docs/algorithm.md` „Pilotované režimy“.
   Možná ladění po testu: pevné konstanty (pásmo neutrálu 5 %, zapnutí
   držení směru 0,5 s, prahy srovnání v Záchraně 30°/60 °/s, 10°/20 °/s
   po 1 s) – zatím jen odhad, v letu neověřeno.
2. Hotové úkoly (failsafe 1.2.0, FW 1.3.0, nové režimy 1.3.5–1.3.7):
   zadání v historii gitu (HANDOFF před `85c70df` a před `af4488a`).
3. **Testovací protokol** (10. session): interaktivní artifact
   „Test FW 1.4.0 na zemi“ <https://claude.ai/artifact/8y9QWfLFZpE4sQkPoAqwed>
   (zdroj jen ve scratchpadu, ne v repu) – postup úkolů 0 a 1, připravené
   odpovědi + vlastní poznámka, tlačítko Kopírovat výsledky → uživatel
   vloží výsledky do chatu. Pro další verze FW stejný formát.
4. **Vzhled web UI** se neladí plošně (zrušeno 2026-12-08, UI je
   funkční); upravuje se hned, jak ho uživatel okomentuje.
5. Po změně UI přegenerovat snímky wiki (`node tools\websim\wiki-shots.mjs`)
   a zveřejnit (`& .\tools\publish-wiki.ps1`).
6. Nápad: `MODULE_VERSION` v `tools/websim/mock.mjs` srovnávat s `VERSION`
   ručně – při vydání nové verze nezapomenout (záhlaví snímků; pro
   1.4.0 hotovo).
7. **Záznamy sessions** (`C:\Users\marti\.claude\projects\c--Dev-MyFlightControler\*.jsonl`,
   5.–8. 12., největší 18 MB): v 9. session využity pro podklad článku
   na blog. Postup: Python skript vytáhne jen zprávy uživatele
   (`type == "user"`, textové části, bez `tool_result`) a odkazy –
   výsledek ~44 kB místo 60 MB. Obsah je soukromý, do repa nic.
8. **Podklad pro článek na blog** (hotovo, mimo repo):
   `C:\Dev\BlogPublish\clanky\flightcontroler-vibecoding-podklad.md`
   – motivace (FrSky S8R), HW ze šuplíku, Cursor + Claude Code,
   časová osa, vývoj myšlenek a bezpečnosti s citacemi, odkazy
   a inspirace, obrázky z wiki. Článek se bude psát v jiném prostředí.
   Autor má doplnit: ceny modulů, začátek projektu (v1 před 10/2026),
   zda zmínit AI model.
9. **Globální evidence modulů** (11. session, mimo repo, platí pro
   všechny projekty): artifact „Evidence modulů“
   <https://claude.ai/artifact/JLyQ3znTV9JdNhw7QHdPkT> s databází
   (kolekce `moduly`, id = kód E1…, pole `cid` = MAC/UID, `stav`,
   `projekt`, `overeno`, `pozn`); skill `~/.claude/skills/evidence-modulu`
   (SKILL.md, `scripts/identify.ps1` – vypíše USB moduly bez resetu).
   ESP32 s nativním USB hlásí ve Windows MAC jako sériové číslo USB
   (ověřeno). Zapsáno: E1 = náhradní ESP32-C3-Zero (MAC jen v evidenci;
   funkční, FW telegrafní klíč `CwKeyC3-0.1`, COM4, volný na pokusy),
   E2 = stabilizátor (MAC chybí), E3/E4 = dva ESP32 z jiného projektu,
   nejde zápis přes USB (údaje doplnit). Skill je jen na Windows PC.

## Otevřené body (čekají na uživatele / HW)

- **CRSF-PWM Stabilizer 1.0.0** (samostatné repo): FW a české skripty
  jsou na SD kartě vysílače (`/FIRMWARE/mstab-1.0.0.bin`), uživatel
  nahraje přes `msfw` a otestuje podle protokolu
  <https://claude.ai/artifact/Wp4fgsWki2URrno6zC6QAT>. Pak reálný let
  a snímky obrazovek vysílače do wiki (anglická sada skriptů). Nové ve
  1.0.0 a netestované: Restart / Výchozí / Zavaděč jen na zemi.

- Auto Trim: konstanty (klid 8°/15 °/s, měření 2,5 s, krok ±10 %, max
  ±20 %) jsou odhad, ověřit v letu; v Monitoru sledovat korekce.
- Evidence modulů: doplnit MAC stabilizátoru (E2) a údaje o vadných
  ESP32 (E3, E4); uživatel si pořídí ESP32-S3-Zero (asi N8R8) – po
  příchodu zapsat do evidence.
- Kapacita baterie Mateku se senzorem proudu (zbývající %) – ověřeno
  jen bez senzoru.
- **Záloha `certs/private/ca.key` – NEVYŘEŠENO**, vrátit se k tomu
  (uživatel chce řešit později; návrh: kopie na flashku / do správce
  hesel, ne do cloudu).
- **Prahy detekce dosednutí – budoucí úkol** (uživatel), držet postup:
  1) na zemi s telefonem: vypnout vysílač, Failsafe → „Stav“ má ukázat
  „Klid … s“ a do 30 s „Dosednuto“, model v ruce nesmí dosednout;
  2) do FW stínová detekce i v letu se signálem (nic neovládá, jen do RAM
  zapíše falešné dosednutí a nejdelší klid), po přistání vidět v aplikaci.
- Zapojení bez Mateku (přímé PWM + DShot) netestováno na HW.
- Telemetrie: FM, RxBt, 1RSS, RQly ověřeny; ostatní senzory (náklon,
  výška, kurz) ve vysílači nekontrolovány.
- Certifikát serveru platí do 9. 3. 2029 (s ním souvisí záloha
  `ca.key` výše).
- Vědomá rizika:
  - privátní klíč serveru je fakticky veřejný (je v .bin ve veřejném
    repu);
  - heslo WiFi `stabilizer123` je stejné pro všechny moduly.

## Odloženo – nevyvíjet bez pokynu

- **Zisk stabilizace z vysílače** (nové téma 2026-12-11, nejdřív
  diskutovat, nevyvíjet): potenciometr ve vysílači na jednom kanálu
  reguluje zisk stabilizace za letu, chování jako kanál zisku u FrSky
  SR6 (manuál s. 6). V CRSF-PWM Stabilizeru je hotové a na stole ověřené
  (CH9, −100 % = zisk 0, +100 % = plný zisk, lineárně; v Záchraně
  a bez signálu plný zisk) – může sloužit jako vzor.
  Před diskusí ujasnit: volný kanál (CH9 je Auto Trim), vztah
  k uloženým ziskům a k `max_correction`, chování v Záchraně
  a při ztrátě signálu.

- **Auto Tune** (po vzoru INAV `autotune`, ladí FF a rate, ne P/I):
  rozbor proveden v 8. session (přínos hlavně pro failsafe a Záchranu),
  odloženo (10. session, 2026-12-08).
- **GPS z Mateku – jen načíst a uložit Home** (schváleno 2026-12-07,
  odloženo 2026-12-08, nezačato). Rozbalit rámec CRSF 0x02 od Mateku
  (lat/lon int32 °×1e7, rychlost, kurz °×100, výška m+1000, počet
  satelitů; big-endian, škálování rychlosti ověřit na HW), dál ho
  přeposílat do vysílače beze změny. **Home pozice** se zaznamená před
  startem jen při **≥ 10 satelitech**; průběžně se zpřesňuje na zemi,
  zamkne se při vzletu (plyn nad prahem), jen v RAM (každý let nová).
  Bez 10 sat Home neplatná. Zobrazit v aplikaci (počet satelitů, Home
  platná / neplatná), `[diag]`. Řízení ani failsafe Home zatím
  **nepoužívají**. GPS je dostupná jen ve výstupním režimu přes Matek.
- **UI ve vysílači** (EdgeTX, TX16S bez dotyku a Pocket 128×64, včetně
  selfcheck) je hotové jako spec v [vysilac-ui-spec.md](vysilac-ui-spec.md).
  Před začátkem zjistit verze EdgeTX/ELRS u uživatele.
  Hotový je jen **zobrazovací telemetrický skript pro Pocket**
  (`transmitter/SCRIPTS/TELEMETRY/fcstat.lua`, otestováno na EdgeTX
  2.10.5 i 2.12.6 – Pocket je od 7. session na 2.12.6, od FW 1.3.4 režim
  z FM). **Příště (na pokyn): stejný přehled jako widget
  pro TX16S** (barevný 480×272, bez dotyku, verzi EdgeTX zjistit).
- **Konfigurace Mateku** z web UI i z vysílače.
- **10kanálový Matek**: projekt na něj není připravený.
- **Navigace podle GPS** (držení pozice při ztrátě signálu, návrat
  na Home, kroužení nad Home): **zamítnuto pro teď** – GPS přes Matek
  má jen 1 Hz (ověřeno uživatelem), na řízení nestačí. Rozbor rizik
  (uletění, klesání nad pilotem, vítr, testovací přepínač) je
  v historii 5. session; uložení Home (výše, odloženo) je příprava pro budoucí využití.
- **ESP32-S3-Zero + přímé GPS** (rozbor 11. session, 2026-12-09; uživatel
  si modul pořídí na pokusy, vývoj zatím nezačínat):
  - Waveshare ESP32-S3-Zero: ESP32-S3FH4R2, 4 MB flash + 2 MB PSRAM;
    varianta **ESP32-S3-Zero-N8R8** (SKU 33879, s lištou -M 33549, podle
    názvu 8 MB flash + 8 MB PSRAM); 24 GPIO, WS2812 na **GPIO21**, BOOT
    GPIO0, UART0 GPIO43/44, GPIO33–37 nevyvedené (PSRAM), napájení 5V pin
    3,7–6 V, LDO 800 mA, nativní USB (první nahrání s BOOT), keramická
    anténa nezakrývat. Zdroj: docs.waveshare.com/ESP32-S3-Zero,
    waveshare.com/wiki/ESP32-S3-Zero.
  - Proti C3: **3 UART** (C3 má 2), **HW FPU** single precision (C3 float
    emuluje softwarově), 2 jádra 240 MHz, 512 kB SRAM. Zdroj: ESP-IDF
    docs, stránky `peripherals/uart` a `performance/speed` pro esp32s3/c3.
  - Přínos: třetí UART pro přímé GPS (rychlejší než 1 Hz přes Matek) →
    znovu otevírá navigaci / RTH (zamítnuto jen kvůli 1 Hz). Kurz z GPS,
    kompas zůstává jen telemetrie.
  - Alternativa bez nového HW: na C3 v režimu „Přímé PWM“ je UART1 volný
    (piny GP1/GP7) → GPS jde i tam, ale bez Mateku (netestováno).
  - Náklady: dvě verze FW (C3/S3) → release, `latest.json` a OTA musí
    rozlišit desku; jiné piny/LED; wiki a schémata dvojí.
  - RTH s motorem vyžaduje rozhodnutí uživatele o pevném pravidle „motor
    při ztrátě signálu vypnout“ (pojistky: výška, vzdálenost, baterie, čas).
  - Navržený postup: 1) současný FW na S3 beze změny funkcí, 2) přímé
    GPS + Home jen zobrazovat, 3) RTH až po rozhodnutí o motoru.
- **Obecný mixer pro víceservové modely**: samostatný budoucí projekt
  ([future-multiservo-mixer-project.md](future-multiservo-mixer-project.md)).

## Historie sessions (nejnovější nahoře)

- **2026-12-12 (15.):** hlavní projekt beze změn; podprojekt 2 dokončen
  (FW 0.1–0.7: stabilizace, režimy, Lua skripty, baro, proud, kompas,
  GPS, nahrávání FW přes ELRS) a zveřejněn jako repo
  OK2MTW/CRSF-PWM-Stabilizer (anglicky, FW 1.0.0, wiki, licence
  PolyForm NC + CC BY-NC-SA); podklad pro článek, článek hotový.

- **2026-12-11 (14.):** hlavní projekt beze změn; rozbor paměti
  a možností lokálního podprojektu 1, z toho vznikl samostatný lokální
  podprojekt 2 mimo git (discovery a rozhodnutí v jeho lokálním README);
  podprojekt 1 pozastaven.

- **2026-12-11 (13.):** hlavní projekt beze změn; lokální podprojekt
  mimo git – dvě etapy hotové a ověřené na HW, vlastní Tools skript do
  vysílače (stav v lokálních poznámkách podprojektu).

- **2026-12-10 (12.):** hlavní projekt beze změn; práce na lokálním
  podprojektu mimo git (stav v jeho lokálních poznámkách).

- **2026-12-09 (11.):** bez vývoje – rozbor ESP32-S3-Zero pro přímé GPS
  a RTH (odloženo, uživatel si modul pořídí); test náhradního ESP32-C3
  (funkční); globální evidence modulů jako artifact s databází + skill
  `evidence-modulu`.

- **2026-12-08 (10.):** bez vývoje – interaktivní testovací protokol
  (artifact) pro test 1.4.0 a 1.3.5–1.3.7 na zemi; GPS Home odložena,
  plošné ladění vzhledu web UI zrušeno (jen na komentář uživatele).

- **2026-12-08 (9.):** odbočka bez vývoje – podklad pro článek na blog
  o vibecodingu (z dokumentace a všech uložených sessions), uložen mimo
  repo v `C:\Dev\BlogPublish\clanky\`.

- **2026-12-08 (8.):** rozbor INAV Auto Trim / Auto Tune; FW 1.4.0
  (Auto Trim na CH9 s body bez motoru / s motorem, selfcheck jen
  z aplikace, výška nulovaná po zapnutí a při ARM, oprava ~30 m);
  `fcstat.lua` s texty Auto Trimu (na SD kartu zatím nenahrán).

- **2026-12-08 (7.):** FW 1.3.5–1.3.7 (nové chování režimů: priorita
  pilota, návrat, výškovka jen tlumí a meze, držení směru z gyra,
  Záchrana CH8 s kniply na neutrály a sklonem `rescue_pitch`, motor
  v Záchraně vypnutý do srovnání a pak do 40 % – změna pevného
  pravidla; Monitor „Stabilizace živě“); ověřeno: WiFi auto-vypnutí,
  proudový senzor vypnutý, VBAT Mateku, fcstat.lua na EdgeTX 2.12.6,
  motor v Záchraně; záloha `ca.key` a prahy dosednutí odloženy.

- **2026-12-07 (6.):** FW 1.3.0–1.3.4 (ARM/DISARM, neutrály, PWA bez
  modulu, proudový senzor Mateku, přejmenování režimů, režim v FM
  i v DISARM), test na stole s vysílačem a OTA z GitHubu OK; skript
  `fcstat.lua` pro RadioMaster Pocket; tip ELRS Telem Ratio 1:16;
  pravidlo: každý hotový build = commit + push + release + wiki.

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
