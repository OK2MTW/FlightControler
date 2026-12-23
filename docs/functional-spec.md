---
title: Funkční specifikace – letecký stabilizátor
status: návrh
---

# Funkční specifikace

ESP32-C3 modul vložený mezi RC přijímač a Matek CRSF→6xPWM převodník
(viz [pinout.md](pinout.md)). Upravuje 4 kanály podle dat z GY-86
(10-DOF: MPU-6050 gyro/accel, HMC5883L kompas, MS5611 baro), zajišťuje
forward komunikaci přijímač↔PWM převodník, telemetrii zpět k přijímači
(jen v CRSF režimu) a konfiguraci přes web UI (WiFi).

## Vstupní protokol (CRSF / SBUS)

Vstup od přijímače je přepínatelný ve web UI:

- **CRSF** (výchozí) – obousměrný, ELRS/Crossfire přijímače, včetně
  telemetrie zpět (výška, orientace)
- **SBUS** – jednosměrný (jen kanály přijímač→ESP32), umožňuje použít
  i jiné typy přijímačů (FrSky a další SBUS-kompatibilní), **bez
  telemetrie** - signál je invertovaný, řešeno softwarově na ESP32
  (viz pinout.md), baud 100000, 8E2

Výstup k Matek převodníku je vždy CRSF (Matek jiný protokol nepodporuje).
Kanálová konvence (11-bit, 172–1811, střed 992) je u CRSF i SBUS shodná,
takže gainy/endpointy/mapování kanálů fungují stejně bez ohledu na
zvolený vstupní protokol.

## Digitální ESC výstup (DShot, volitelný)

Přídavný, **rozšiřující** výstup na GPIO4 (viz pinout.md) – ne náhrada
Matek PWM6 kanálu, ale alternativa k němu. Umožňuje připojit ESC s
čistě digitálním DShot vstupem (běžné u moderních brushless ESC z
dronové scény bez PWM vstupu), místo přes Matek převodník.

- Nastavení ve web UI: Vypnuto / DShot300 / DShot600 (jen tyto dvě
  rychlosti, žádné DShot150/1200)
- **Jednosměrné** – bez zpětné eRPM telemetrie (bidirectional DShot
  není implementováno, viz otevřené body)
- Throttle hodnota je vždy shodná s tou, která jde do Matek převodníku
  (stejná failsafe/selfcheck/výškový strop logika platí pro oba výstupy
  současně) – uživatel fyzicky zapojí buď Matek PWM6, nebo tento pin,
  ne oba na stejný ESC
- Přepínatelný směr otáčení (DShot příkaz spin direction) – u
  analogových ESC to obvykle jde jen, pokud to bylo od výroby zamýšlené,
  DShot to má nativně
- Implementováno přes knihovnu `DShotRMT` (ESP32 RMT periferie,
  hardwarově časované, zanedbatelná zátěž CPU), viz algorithm.md

## Senzor (GY-86, I2C)

Jediný 10-DOF modul na I2C sběrnici (400 kHz Fast Mode):

- **MPU-6050** (0x68) – gyro+accel, čte se každý cyklus hlavní smyčky
  (500 Hz), DLPF nastaven na 42 Hz nebo 20 Hz kvůli vibracím od motoru
  při vzletu (100 % PWM = nejhorší případ EMI/vibrací)
- **HMC5883L** (0x1E) – kompas, přístupný přes I2C bypass mód MPU-6050
  (bit BYPASS_EN v registru INT_PIN_CFG). Čte se 15 Hz. Jde **jen o
  informativní telemetrii** (kurz jako yaw v CRSF Attitude rámci, jen
  po kalibraci kompasu) – **stabilizace ani rudder ho nepoužívají**
  (rudder je rate-damping z gyra, viz algorithm.md). Rozhodnutí: kompas
  je citlivý na rušení od motoru a kabelů, stabilizace na něm nesmí
  záviset. Po 15 chybách čtení po sobě se kompas vyřadí (už se nečte,
  web UI ho ukáže jako nefunkční).
- **MS5611** (0x77/0x76) – barometr, neblokující stavový automat
  (konverze OSR4096 trvá ~9ms), čte se ~50 Hz. Nahrazuje dřívější
  BMP280. Nulová výška se nastaví po zapnutí a při každém ARM (od FW
  1.4.0), výška je relativní k místu ARM a může být záporná.

Hlavní smyčka běží na **500 Hz** (dt=2ms) místo původních 250 Hz.

## Kanály a jejich mapování

Mapování logických funkcí (throttle, aileron L/R, elevator, rudder,
mode kanály) na konkrétní CRSF kanály je **plně konfigurovatelné ve
web UI** – žádné pevné přiřazení čísel kanálů ve firmware.

- **CH7 (3-poloha, -100/0/+100)** – režim letu, přiřazení pozice→režim
  konfigurovatelné ve web UI:
  - **Vypnuto** – čistý passthrough, žádná korekce
  - **Vyrovnání + směr** (do FW 1.3.2 „Plná stabilizace“) – jako
    Vyrovnání a navíc drží směr: když jsou kniply v neutrálu a model se
    srovnal, drží natočení (z integrace gyra, kompas ne); oprava
    směrovkou, větší odchylka i mírným náklonem (`hdg_max_bank`).
    Směrovka tlumí vybočení s washoutem (ustálené zatáčení nebrzdí).
  - **Vyrovnání** (do FW 1.3.2 „Výška a náklon“) – křidélka srovnávají
    náklon, výškovka jen tlumí poryvy a hlídá meze sklonu
    (`pitch_limit`), směrovka je pilotova (model bez křidélek: náklon
    srovnává směrovka).
  - V obou pilotovaných režimech (od FW 1.3.5, netestováno v letu):
    **priorita pilota** – korekce × k, k = 1 − |výchylka od neutrálu|
    / `pilot_priority`; **plynulý návrat** – při držení kniplu cílový
    náklon sleduje model, po puštění se za `return_time` vrátí
    k vodorovné poloze. Podrobně [algorithm.md](algorithm.md).
- **CH8 (2-poloha, -100/+100)** – **Záchrana** (do FW 1.3.2 „nouzová
  stabilizace“), od FW 1.3.5: ignoruje kniply pilota (vlastní
  neutrály), plné gainy
  a autorita, bez priority pilota, drží náklon i sklon (příď dolů
  o `rescue_pitch`, výchozí −3°, model klouže a neztratí vztlak).
  Motor (od FW 1.3.7): vypnutý, dokud se model srovnává, po srovnání
  podle plynu pilota nejvýš `rescue_throttle` (výchozí 40 %, 0 = vždy
  vypnutý); spojení funguje, pilot Záchranu kdykoli ukončí. Při ztrátě
  signálu je motor vypnutý vždy. Při aktivaci přepíše aktuální
  CH7 režim, po deaktivaci návrat k CH7 (motor podle plynu pilota).
- **CH9 (2-poloha, -100/+100)** – Auto Trim (od FW 1.4.0, dřív selfcheck):
  přepnutí nahoru za letu spustí jednorázový běh, viz sekce Auto Trim.
  Kanál je nastavitelný (`ch_autotrim`).
- **CH5 (2-poloha) – ARM / DISARM** (od FW 1.3.0, kanál nastavitelný,
  výchozí CH5 = ELRS AUX1, který ELRS posílá v každém paketu a bere jako
  ARM – [expresslrs.org, Switch Configs](https://www.expresslrs.org/software/switch-config/)),
  viz [ARM / DISARM](#arm--disarm-od-fw-130).

## ARM / DISARM (od FW 1.3.0)

Povinné pro všechny modely, motor bez ARM neběží.

- **ARM** jen na hraně přepínače DISARM → ARM (> +50 %) a jen když
  současně platí: platná kalibrace akcelerometru, platný selfcheck
  s ověřenými neutrály gimbalů (při nastavení „Selfcheck po každém
  zapnutí“ i selfcheck v tomto běhu modulu), signál OK, plyn na minimu
  (≤ −95 %), neběží žádný průvodce kalibrace ani selfcheck.
- Přepínač nahoře už při zapnutí (nebo hrana při nesplněné podmínce) =
  zůstává DISARM, pilot musí přepnout dolů a znovu nahoru.
- **DISARM** = plyn −100 do Mateku i na GP4, serva a stabilizace běží
  normálně.
- **Ztráta signálu stav ARM drží** – ve vzduchu má pilot po návratu
  signálu plyn hned. Bez signálu je motor vypnutý i v ARM.
- V ARM se odmítnou akce z web UI: spuštění kalibrací (akcelerometr,
  kompas, gimbaly) a obnovení výchozího nastavení. Selfcheck jen v DISARM.
- Důvod, proč nejde ARM, ukazuje web UI (záložka Stav, blok Motor) a
  `[diag]` (`arm=`, `blk=`, viz `ArmBlock` v `arming.h`).

Od FW 1.8.0 ARM nejde ani tehdy, když neodpovídá senzor MPU-6050
(aplikace ukáže důvod). Výpadek za letu motor nevypne, řízení převezme
pilot.

## Stabilizační signály

4 modifikované signály: **Rudder, Elevator, Aileron L, Aileron R**.

- **Gain**: samostatný pro Rudder a Elevator, společný pro Aileron
  (L i R sdílí jednu hodnotu). Web UI 10–100 % (od FW 1.3.0 minimum
  10 % – stabilizace se vypíná režimem CH7, ne gainem), 100 % = nejtvrdší
  (= nouzový režim CH8), výchozí 40 %; pod sliderem je fyzikální
  význam („plná výchylka při 37,5°“), viz [parameters.md](parameters.md)
- **Max. korekce**: společný limit autority stabilizace 0–100 % výchylky
  (výchozí 100 % = bez omezení), CH8 ho ignoruje
- **Inverze (reverse)**: samostatná pro každý ze 4 signálů (orientace
  konkrétního serva)
- Výsledná korekce je vždy ořezána naučenými koncovými hodnotami
  (-100..100) z selfcheck kalibrace

### Model bez aileronů (v2.4)

Web UI přepínač "Model má ailerony" (výchozí Ano). Vypnuto = model má
jen rudder + elevator (typicky cvičné/kluzáky s velkým V dihedry, kde
rudder sám vyvolává náklon a ailerony nejsou potřeba):

- Roll korekce se **neposílá** na aileronL/R (tam v této konfiguraci
  není servo) - tyto kanály zůstanou čistě passthrough.
- Místo toho se volitelně (gain `gain_roll_to_rudder`, výchozí 0 =
  vypnuto) přimíchá proporcionální část roll korekce do rudder -
  využívá dihedrální efekt typický pro tento typ draku. Jde o méně
  účinné řízení náklonu než ailerony, ale pro tento typ modelu je to
  odpovídající technika.
- Kalibrace koncových výchylek gimbalů (viz níže) automaticky
  přeskočí kroky Aileron L/R.

## Selfcheck (vyrovnání nulových referencí)

Spouští se **tlačítkem ve web UI** (od FW 1.4.0 už ne z CH9) při
throttle = -100, jen v DISARM. Model musí stát vodorovně, v klidu, na zemi po celou dobu,
kniply puštěné.

**Kontrola neutrálů (od FW 1.3.0):** při startu i po celou referenční
fázi musí kniply (křidélko L, P, výškovka, směrovka; bez aileronů jen
výškovka a směrovka) sedět s vlastními neutrály z kalibrace gimbalů
s tolerancí ±41 CRSF jednotek (~5 % výchylky). Jinak selfcheck
neprojde, příznak „neutrály ověřené“ se smaže a nejde ARM; web UI
ukáže důvod (chybí neutrály / která osa není v neutrálu / plyn opustil
minimum / modul je ARM). Reference senzorů z posledního úspěšného
selfchecku přitom zůstává platná (drift gyra, vodorovná poloha).
Typická příčina: pilot změnil trim – pak znovu kalibrace gimbalů.

**Selfcheck po každém zapnutí** (volitelné, výchozí vypnuto): ARM jde
až po úspěšném selfchecku v tomto běhu modulu.

1. **Referenční fáze (~5 s)** – průměruje se orientace ze senzoru
   (referenční vodorovná poloha, zeroing gyra) a nulová výška z MS5611
2. **Potvrzení**: 3x pípnutí ESC na GP4 DShot příkazem BEACON (motor
   se neroztočí, throttle zůstává celou dobu na -100). U ESC přes Matek
   převodník nebo se standardním PWM se nepípá - selfcheck signalizuje
   jen stavová LED. (Dřívější pípání pulzem throttle +15 % ve skutečnosti
   roztočilo motor na ~57 % výkonu.)
3. Referenční orientace, nulový drift gyra a nulová výška se uloží do
   NVS (přetrvá odpojení napájení)

Selfcheck **neobsahuje** kalibraci koncových výchylek gimbalů – ta je
od něj oddělená, viz níže. Bezpečnostní pojistka: kdykoli během
selfcheck throttle stick opustí -100, sekvence se okamžitě přeruší.

## Auto Trim (od FW 1.4.0, netestováno v letu)

Přepínač CH9 nahoru za letu spustí krátký (do 12 s) jednorázový běh:
modul převezme řízení ve Vyrovnání s plnými gainy, srovná model,
změří průměrnou korekci křidélek (L a P zvlášť) a výškovky, pak
směrovky, a uloží ji jako korekci k neutrálům gimbalů. Podmínky: ARM,
spojení, výška aspoň `autotrim_min_alt` (výchozí 30 m), kniply
v neutrálu, platná kalibrace a selfcheck. Pohyb kniplu nebo přepínač
dolů běh ukončí. Výsledek hlásí FM (`TRIM`, `TRIM OK`, `TRIM PART`,
`TRIM ERR`), web UI a LED (pomalé zelené blikání).

Dva body – bez motoru (nezbytný pro větroně) a s motorem při daném
výkonu; mezi nimi se korekce interpoluje podle výkonu, chybí-li bod
s motorem, platí bod bez motoru. Výchozí korekce je 0. Korekce platí ve
všech režimech, maže ji nová kalibrace neutrálů/gimbalů a tlačítko ve
web UI. Do paměti se ukládá po DISARM. Motor Auto Trim nikdy neovládá.
## Kalibrace koncových výchylek gimbalů a neutrálů

Samostatný web UI průvodce (**ne** CH9, jen tlačítko ve web UI), oddělený
od selfcheck – spouští se, jen když throttle = -100. Na rozdíl od
dřívějšího řešení (kdy byly všechny 4 gimbaly zaznamenávány společně
v jednom časovém okně) se **každý gimbal kalibruje samostatně, jeden po
druhém, bez časového limitu**:

1. Pořadí kroků: Aileron L → Aileron R → Elevator → Rudder
2. V každém kroku pilot vychýlí JEN příslušný gimbal do obou krajních
   poloh (libovolně dlouho, web UI průběžně zobrazuje zaznamenané
   min/max), pak knipl **pustí** (střed s trimem) a ve web UI potvrdí
   ("Uložit a další osa"). Hodnota v okamžiku potvrzení je **vlastní
   neutrál** osy (od FW 1.3.0). Krok se neuloží a průvodce zůstane na
   stejné ose, když je rozsah malý (≤ 100 jednotek) nebo neutrál leží
   blíž než ~5 % ke kraji (knipl nebyl puštěný).
3. Potvrzený krok se uloží NEZÁVISLE (samostatný zápis do NVS za každou
   osu) – i kdyby byl průvodce pak zrušen, dřív potvrzené osy zůstávají
   uložené
4. Po posledním kroku (Rudder) se průvodce ukončí
5. Během průvodce středy neplatí jako ověřené. Po posledním kroku jsou
   ověřené (od FW 1.3.2), pokud jsou zaznamenané všechny potřebné osy:
   každý střed vznikl s puštěnou pákou, stejně jako u „Uložit středy“.
   Selfcheck je dál potřeba kvůli referencím a gyru.

### Středy (neutrály) samostatně

Blok „Středy (neutrály)“ v záložce Kalibrace – bez celé kalibrace
gimbalů, např. po změně trimu. Jen v DISARM, se signálem, plynem na
minimu a bez běžícího průvodce/selfchecku (jinak výsledek „nejde teď“).

- **Živý přehled:** odchylka každé osy (puštěný knipl − uložený neutrál
  v %), zelená do ±5 %.
- **Ověřit středy** (`neutrals_check`): kniply proti neutrálům
  (±41 CRSF jednotek, stejná kontrola jako v selfchecku, `neutralsCheck`
  v gimbal_cal.cpp). Úspěch nastaví „neutrály ověřené“ (jde ARM, je-li
  platný selfcheck a akcelerometr), neúspěch je smaže a ukáže vadnou osu.
- **Uložit středy** (`neutrals_save`): současné polohy kniplů se uloží
  jako neutrály a rovnou se označí za ověřené; krajní polohy se nemění.
  Neuloží se nic, když je některá osa blíž než ~5 % ke kraji rozsahu
  (knipl nepuštěný).
- Výsledek v telemetrii web UI `ntResult` / `ntResultAxis` / `ntResultSeq`
  (`NeutralResult` v gimbal_cal.h), `[rt] stredy ...` na USB.

Neutrály se ukládají v kalibračním bloku `CAL2`. Kalibrace z FW ≤ 1.2.x
(`CAL1`) se při aktualizaci převezme (akcelerometr, kompas, selfcheck,
koncové výchylky), neutrály jsou ale neplatné – do nové kalibrace
gimbalů a selfchecku nejde ARM. Výchylka od vlastního neutrálu
(asymetricky do + a −) se využije v FW 1.3.x (priorita pilota).

Po celou dobu aktivního průvodce se neposílá vůbec nic na PWM převodník
ani na volitelný DShot výstup – throttle stick tak může při manipulaci
s rudder (sdílí páčku s throttle na typickém mode-2 vysílači) klidně
mírně vybočit z -100, aniž by to kalibraci přerušilo nebo riskovalo
roztočení motoru. (Dřívější řešení, kdy všechny 4 gimbaly byly v jednom
30s okně a throttle-drift kdykoli přerušil celou kalibraci, vedlo k
tomu, že se rudder – jehož vychýlení nejsnáze vyvolá souběžný pohyb
throttle páčky – nikdy nestihl správně zkalibrovat, viz
[README-status.md](README-status.md).)

Naučené koncové hodnoty jsou dál editovatelné ručně ve web UI.

## Kalibrace akcelerometru (6-bodová)

- Kalibruje se **celý model** se zabudovaným modulem. Průvodce ve web UI
  ukazuje obrázek letadla v 6 polohách: vodorovně, na zádech, příď
  nahoru, příď dolů, levé křídlo nahoru, pravé křídlo nahoru.
- Na natočení modulu v modelu nezáleží. U každé polohy modul zjistí,
  která osa senzoru je svisle. Dvojice poloh musí být na stejné ose
  s opačným znaménkem a každá dvojice na jiné ose.
- Živá kontrola v UI (nekalibrovaný akcelerometr) ukazuje, jestli poloha
  odpovídá kroku.
- Každá poloha se měří 2 s a kontroluje se:
  - model je v klidu (směrodatná odchylka max. 0,05 g);
  - velikost zrychlení je 0,8–1,2 g;
  - náklon od svislé osy je max. 30°;
  - poloha odpovídá kroku.
  Chybné měření se neuloží a uživatel ho zopakuje nebo kalibraci ukončí.
- Výsledek je fit elipsoidu: offset a měřítko pro každou osu. Mírný
  náklon modelu mu nevadí. Platný je jen tehdy, když je offset max.
  ±0,25 g a měřítko 0,85–1,15. Jinak se **neuloží** (platí předchozí
  kalibrace) a UI nabídne opakování nebo ukončení.
- Během průvodce je stabilizace vypnutá. Zapomenutý průvodce se po
  10 min nečinnosti sám ukončí.
- Platná kalibrace se uloží do NVS.
- Gyro nulový drift se kalibruje **pouze na vyžádání** – je součástí
  selfcheck sekvence výše (krok 1), ne samostatná automatická kalibrace
  při každém zapnutí

## Kalibrace magnetometru

- Spouští se tlačítkem ve web UI, žádná bezpečnostní podmínka (throttle
  se netýká, jde jen o kompas)
- Uživatel cca 20 s volně otáčí senzorem ve všech směrech ("osmička"),
  firmware průběžně zaznamenává min/max na každé (surové) ose
- Po uplynutí doby se spočítá hard-iron offset (střed rozsahu) a
  jednoduché per-osé škálování (stejný princip jako INAV - ne plný 3D
  ellipsoid fit), uloží se do NVS
- Pokud se senzorem dostatečně neotočilo (rozsah < 0.05 Gauss na některé
  ose), kalibrace se neuloží (radši žádná než špatná)

## Přemapování os magnetometru

HMC5883L bývá na GY-86 desce fyzicky pootočený vůči MPU-6050, takže
jeho syrové osy neodpovídají osám X/Y/Z používaným pro roll/pitch.
Namísto spoléhání na obecnou dokumentaci desky (osvědčilo se to jako
nespolehlivé, viz README-status.md - stejná zkušenost s LED pinem) je
mapování syrové osy → logické X/Y/Z (s možností invertovat směr)
nastavitelné ve web UI. Ověřuje se prakticky - otočit senzor a
zkontrolovat, že se heading v záložce Orientace točí správným směrem.

## Ztráta spojení přijímač ↔ vysílač

Od FW 1.2.0 má dvě úrovně. Nespoléhá se na failsafe Matek převodníku –
ten se neuplatní, protože ESP32 mu rámce posílá dál, a ESC na GP4 žádný
vlastní failsafe nemá.

### Základní stabilizace (vždy, nejde vypnout)

- Platí bez ohledu na CH7 režim, nastavení failsafe i selfcheck.
- Polohy kniplů pilota se nahradí vlastními neutrály z kalibrace
  gimbalů (střed s trimem; osa bez neutrálu → 0 %), poslední hodnoty
  CH7/CH8 se ignorují.
- Vynucený režim Vyrovnání + směr (MODE_FULL, i z ALT_BANK, včetně rudderu)
  s běžnými gainy a max. korekcí z nastavení. Od FW 1.3.0 se gainy
  zvednou aspoň na 30 % (`fs_gain_floor`, vypínatelné, výchozí zapnuto),
  jen s platnou kalibrací akcelerometru.
- Motor se okamžitě vypne (throttle -100). Stav ARM se drží.
- Reference vodorovné polohy ze selfchecku; bez něj z kalibrace
  akcelerometru (reference 0°). Bez funkčního IMU serva na střed.
- Stav `SYS_NO_LINK_STAB` (telemetrie `NO LINK`, LED oranžová rychle
  bliká, web UI „Bez signálu – stabilizace“).

### Failsafe – řízený sestup (lze vypnout)

- Staví na základní stabilizaci, navíc řídí let.
- Vyžaduje předchozí selfcheck a kalibraci; bez nich se neaktivuje
  (platí jen základní stabilizace). Lze zcela vypnout ve web UI.
- **Motor vždy vypnutý** (od FW 1.3.0). FW 1.2.0 nechával v řízeném
  sestupu až 40 % plynu po dobu až 10 s – chyba, opraveno: motor při
  ztrátě signálu nesmí model nést dál (mezi lidi, do zástavby, nad
  letiště). Plyn pro záchranu až s GPS navigací (odloženo).
- **Řízení**: cílový pitch úhel -3° (nose-down, přes ANGLE regulátor)
  + max 20 % výchylka rudder → klouzavý sestup v kruzích
- Trvá do obnovení spojení.

### Detekce dosednutí (stínový režim, netestováno)

Běží při ztrátě signálu (obě úrovně), algoritmus viz algorithm.md.
Ve FW 1.2.0 jen hlásí (web UI záložka Failsafe a stav, `[diag]`
`land=`, `still=`, `proof=`, plus `gmax`/`adev` pro nastavení prahů),
**nic neovládá** (`LAND_DETECT_ACT 0` v landing.h). Po ověření prahů na
HW se zapne akce: po dosednutí stabilizace nezasahuje (serva na střed,
žádné kroužení), motor zůstane zamčený i po návratu signálu, dokud
pilot nestáhne plyn na minimum.

## Maximální letová výška (geofence)

Web UI umožní nastavit maximální výšku v metrech nad místem ARM
(relativně k nulové výšce z MS5611 nastavené při ARM), výchozí
hodnota 200 m, nastavitelný rozsah 0–600 m. Vyžaduje platný selfcheck
– bez něj neaktivní. Funguje nezávisle na CH7
režimu (podobně jako failsafe) a lze ji ve web UI zcela vypnout.

**Výška** (telemetrie, web UI, strop, Auto Trim) se od FW 1.4.0 nuluje
na aktuální tlak po zapnutí modulu, při každém ARM (i opakovaném za
letu), při selfchecku a ručně tlačítkem "Vynulovat výšku". Dřívější persistentní tlak ze selfchecku se už nepoužívá
(změna počasí o 1 hPa dělala ~8 m). Výška může být záporná (let ze
svahu dolů): strop zasahuje jen nad maximem, failsafe ani Záchrana
výšku nepoužívají, Auto Trim pod svou minimální výškou nezačne.

- **Měkký strop**: jakmile výška dosáhne nastaveného maxima, stabilizátor
  nedovolí další stoupání – ani pilotovi, ani vlivem mírného termického
  stoupání. Realizováno jako přiměřená nose-down korekce úměrná
  překročení stropu (viz [algorithm.md](algorithm.md)).
- **Razantní sestup**: pokud nastane souběh stoupání ≥ 5 m/s *a*
  současně překročení maximální výšky ("neúměrné stoupání", typicky
  silný termický proud), stabilizátor:
  - okamžitě vypne motor (throttle 0 %)
  - nastaví klesání v kroužení s cílovým průměrem kruhu ~40 m; úhel
    klesání (nose-down) se volí adaptivně podle síly stoupavého proudu
    tak, aby se výška dostala pod maximum do 10 s – ne rovnou na
    maximum, jen tak strmě, jak je potřeba. Úhel 45° je horní strop
    použitý jen při silném stoupavém proudu, kdy mírnější úhel
    nestačí
  - jakmile výška klesne pod nastavenou maximální výšku, řízení se
    vrací operátorovi v aktuálně nastaveném CH7 režimu

## Výstupní režim (v2.3)

Web UI umožní přepnout, jak firmware odesílá 4 stabilizované servo
kanály (aileron L/R, elevator, rudder):

- **Konvertor (CRSF)** – výchozí, jako dosud: CRSF rámec se posílá na
  UART (GP2/GP3) k Matek CRSF→PWM převodníku.
- **Přímé PWM** – firmware generuje standardní servo PWM (50Hz,
  1000–2000 µs, LEDC periferie) přímo na 4 GPIO (GP2, GP3, GP5, GP6),
  Matek převodník se pro tyto 4 kanály vůbec nepoužívá. Uživatel jen
  fyzicky přepojí serva na tyto piny místo do převodníku.

**Kanál 3 (throttle/ESC, GP4) je na této volbě NEZÁVISLÝ** ("plná
kombinace") – má svůj vlastní přepínač s možnostmi Vypnuto / Standardní
PWM / DShot300 / DShot600, funguje stejně bez ohledu na to, jestli jsou
ostatní 4 kanály řešené přes Matek nebo přímým PWM.

Změna výstupního režimu servo kanálů vyžaduje restart modulu (GP2/GP3
mění typ periferie z UART na PWM, nelze bezpečně přepnout za běhu) –
firmware po uložení nastavení automaticky restartuje sám.

## Web UI

Optimalizováno primárně pro mobilní telefon (responzivní layout,
ovládací prvky vhodné pro dotyk).

### Připojení k WiFi a Web UI

Modul po zapnutí vytvoří vlastní WiFi přístupový bod (AP), žádný
router není potřeba.

| Položka | Hodnota |
| --- | --- |
| SSID | `FlightStabilizer-XXXX` (XXXX = 4 hex znaky z MAC/ID čipu, každý kus má jiné) |
| Heslo | `stabilizer123` (WPA2) |
| Adresa Web UI | **<https://192.168.4.1>** (HTTPS, port 443); záložní <http://192.168.4.1> (port 80) |

Postup:

1. Zapnout modul (napájení z baterie nebo USB).
2. Na telefonu/PC se připojit k síti `FlightStabilizer-XXXX` heslem
   `stabilizer123`. Telefon může hlásit „síť bez internetu" – zvolit
   „zůstat připojen".
3. Otevřít nainstalovanou aplikaci **FlightControler**, nebo v prohlížeči
   `https://192.168.4.1`. Stránka se otevírá ručně – automatické otevření
   po připojení (captive portal) bylo vyzkoušeno a zrušeno (na Androidu
   se nenabízelo, na PC dělalo potíže).

Přesné SSID a IP adresa se při startu vypíší i na sériovou linku
(115200 Bd) řádkem `[web] softAP('FlightStabilizer-XXXX') = 1, IP = 192.168.4.1`.

Pokud síť není vidět: WiFi se automaticky vypíná (viz
[Automatické vypnutí WiFi](#automatické-vypnutí-wifi)). Zapnout znovu
jde gestem gimbaly na minimu nebo restartem modulu.

**Jen IP adresa:** vlastní jméno (`flightcontroler.lan` přes DNS server
v modulu) bylo vyzkoušeno a zrušeno – na PC se stránky načítaly
částečně, na Androidu vůbec. Modul žádný DNS server nemá.

### HTTPS

Web UI běží přes HTTPS s certifikátem vlastní certifikační autority
(CA omezená jen na `192.168.4.1`). CA se jednou nainstaluje do
telefonu/PC – návod je ve web UI (záložka FC Info) a v
[https-certifikat.md](https-certifikat.md). Bez CA funguje záložní
`http://`; stránka na HTTP sama zkusí HTTPS a když mu prohlížeč věří,
přepne na něj, jinak ukáže pruh s odkazem na stažení certifikátu.

Modul drží max. **2 HTTPS spojení** (každé ~45 kB RAM). Stránka posílá
dotazy na modul po jednom (fronta), aby jí stačilo jedno keep-alive
spojení.

### Aplikace v telefonu (PWA)

Web UI se dá nainstalovat jako aplikace (ikona na ploše, bez adresního
řádku): manifest `manifest.webmanifest`, ikony 192/512 px, service
worker `sw.js`. Service worker uloží stránku do telefonu, takže se
aplikace **otevře i bez modulu**; při každém připojení k modulu si
stáhne aktuální verzi stránky (síť má přednost, limit 3 s, pak uložená
kopie). Dotazy `/api/*` jdou vždy přímo na modul.

Instalace (Android, Chrome): HTTPS bez varování → **dočasně vypnout
mobilní data** (jinak Android posílá provoz přes mobilní síť a instalace
selže – ověřeno na Samsung Galaxy A55) → v záložce FC Info
*Instalovat aplikaci*, nebo menu ⋮ → Instalovat aplikaci. Návody pro
Android/iOS/Windows jsou v kartě *Aplikace v telefonu*.

### Hlídání spojení s modulem

Aplikace se ptá modulu na stav (1×/s, na živých záložkách 10×/s). Když
modul neodpovídá:

- záhlaví zčervená („Modul nedostupný“) a objeví se pruh *Modul není
  připojený* s vysvětlením, kdy se WiFi modulu vypíná a jak ji zapnout,
- ovládací prvky nastavení jsou neaktivní (nejde nic uložit),
- aplikace zkontroluje nový FW na GitHubu (viz [Firmware update](#firmware-update)).

Po obnovení spojení se vše samo vrátí a načte se nastavení. Pokud se
změnilo ID čipu (připojení k jinému modulu), nastavení se načte znovu –
aplikace nikdy neukazuje nastavení jiného modulu.

Kde je to v kódu: SSID/heslo `firmware/webui.cpp` (`startApRadio()`,
`webUiBegin()`), IP adresa je výchozí adresa ESP32 SoftAP (firmware ji
nemění přes `softAPConfig`).

Všechny parametry regulačních smyček (gainy, prahy, časování failsafe
a výškového stropu) jsou ve web UI viditelné a upravitelné, ale s
vynuceným omezeným rozsahem – viz [parameters.md](parameters.md).

Tlačítka, která spouští akci na pozadí (selfcheck, kalibrace, nulování
výšky, test serv...), vizuálně reagují na klik ihned (text "Odesílám...",
dočasně zakázaná), a po přijetí odpovědi ze serveru krátce zezelenají
s potvrzením ("Odesláno ✓") – bez toho nešlo poznat, jestli klik vůbec
něco udělal, než se spustila samotná funkce.

### Test serv

Samostatná záložka s přepínačem "Aktivní" a čtyřmi posuvníky
(aileron L/R, elevator, rudder, rozsah -100..100 %). Dokud je aktivní,
přepíše výstup těchto 4 kanálů přímo (obchází gimbaly i stabilizaci) –
throttle se tímto nikdy nemění. Failsafe a výškový strop mají i tak
přednost na rudder (viz stabilizer.cpp). Bezpečnostní pojistka: odchod
ze záložky test automaticky deaktivuje, aby aktivní test nezůstal
zapomenutý na pozadí.

### Automatické vypnutí WiFi

Z bezpečnostních/rušivých důvodů (WiFi AP za letu nemá důvod běžet a
zbytečně vysílá) se WiFi automaticky vypne:

- 5 minut od poslední aktivity ve web UI (bez aktivity od startu =
  5 minut od zapnutí) – otevřené web UI se ptá na stav, takže při práci
  na zemi WiFi „pod rukama“ nezmizí, **nebo**
- jakmile throttle překročí 15 % výkonu motoru (souvisle, při platném
  spojení s přijímačem)

podle toho, co nastane dřív. Poté zůstává vypnuté, dokud nenastane buď
napěťový restart modulu, nebo **gesto gimbaly na minimu** – throttle
i aileron L/R, elevator a rudder současně na svém minimu (≤ -95 %) –
kterým jde WiFi znovu ručně zapnout na zemi (např. pro doladění
nastavení mezi lety, aniž by bylo nutné modul odpojit od baterie).

## Telemetrie (ESP32 → přijímač, přímo přes GPIO21)

**Jen v CRSF režimu** (SBUS je jednosměrný, telemetrie tam odpadá).
Existují DVA zdroje telemetrie, které se kombinují a posílají stejnou
cestou (GPIO21) k přijímači:

- **Vlastní telemetrie ESP32** – vše, co modul měří a má podle
  konfigurace zapnuté (`telemetry.h/.cpp`):

  | Rámec | Obsah | Perioda | Posílá se, když |
  |---|---|---|---|
  | 0x1E Attitude | roll, pitch (IMU); yaw = kurz z kompasu | 10 Hz | IMU OK; yaw jen při funkčním a zkalibrovaném kompasu, jinak 0 |
  | 0x09 Baro Altitude | výška + stoupání (MS5611) | 1/5/10 Hz (web UI, výchozí 5) | barometr OK |
  | 0x08 Battery | napětí z děliče na GP0 (proud/kapacita/% = 0) | 2 Hz | zapnuté měření baterie (`battAdcEnabled`) |
  | 0x21 Flight Mode | text, priorita shora: `SELFCHECK` / `FAILSAFE` / `ALT LIMIT` / `NO LINK` (bez signálu, základní stabilizace) / `NO SC` (nejde ARM – chybí kalibrace akcelerometru, selfcheck nebo neutrály) / `ARM MAN` (Vypnuto) / `ARM STAB` (Vyrovnání) / `ARM HDG` (Vyrovnání + směr) / `ARM RESCUE` (CH8 Záchrana), v DISARM totéž s `DIS` (`DIS MAN` … `DIS RESCUE`; do FW 1.3.3 jen `DISARM`) – skript ve vysílači z toho bere režim podle mapování CH7 v modulu; do FW 1.3.2 bylo `ARM STAB` = Plná stabilizace a `ARM A+B` = Výška a náklon | 2 Hz | vždy |

- **Telemetrie od Matek převodníku** (GPIO2/3, stejný UART, kterým jde
  RC_CHANNELS rámec k převodníku) – Matek CRSF-PWM převodník telemetrii
  skutečně generuje (potvrzeno: 0x08 baterie) a umí navíc přeposlat i
  telemetrii z periferie na svém AUX UART (typicky GPS). ESP32 tyto
  rámce čte a každý (kromě RC_CHANNELS) přeposílá k přijímači beze změny.

**Jak spolu nekolidují:**
- Do UART k přijímači píše jen RT smyčka a vždy celý rámec najednou –
  bajty dvou rámců se nepromíchají.
- **Matek má přednost:** typ rámce, který Matek posílá, modul sám
  neposílá (dokud Matek ten typ posílá + 3 s). Typicky baterie 0x08 –
  vysílač by jinak ukazoval střídavě napětí z Mateku a z děliče na GP0.
  Napětí z GP0 je pak vidět jen ve web UI.
- Vlastní rámce: nejvýš 1 na průchod smyčkou, odstup min. 4 ms,
  round-robin podle splatnosti – linka se nezahltí.
- Rámec, který se nevejde do TX bufferu UART (512 B), se zahodí –
  smyčka nikdy nečeká. Počítadla `telem=own/fwd/drop/supp` jsou v
  `[diag]` řádku na USB sériové lince.
- ELRS přijímač posílá telemetrii k vysílači omezenou rychlostí (dle
  telemetry ratio); z rámců stejného typu ve frontě drží jen nejnovější.

**Stav: připraveno, zatím neověřeno s vysílačem** (zobrazení senzorů
v EdgeTX – Telemetrie → Objevit senzory).

## Napětí baterie (dva zdroje)

Web UI (záložka Stav) ukazuje vedle sebe:

- **Baterie** (ADC GP0) – vlastní měření modulu přes odporový dělič
  Vbat → R1 → GP0 → R2 → GND (výchozí 10k/1k, do ~34 V). Zapíná se
  přepínačem `battAdcEnabled` (bez zapojeného děliče vypnout – plovoucí
  vstup ukazuje nesmysl), nezávisle na výstupním režimu.
- **Baterie (Matek)** – z telemetrie Matek převodníku (CRSF 0x08:
  napětí, proud, kapacita, %). Matek posílá rámce jen jako odpověď na
  příchozí rámce, platnost se hlídá 5 s. Na stole ukazoval ~5,5 V – nejspíš
  napětí vlastního napájení (BEC), ne pohonné baterie; ověřit zapojení
  VBAT vstupu Mateku.

Do vysílače jde baterie z Mateku, pokud ji posílá; jinak napětí z GP0
(viz [Telemetrie](#telemetrie-esp32--přijímač-přímo-přes-gpio21)).

**Proud a kapacita z Mateku (od FW 1.3.2).** Matek CRSF-PWM-6 posílá
RxBt, Curr, Capa a Bat% a má vstup Curr pro externí proudový senzor
(0–3,3 V); kapacitu baterie v něm nastavit nejde (zdroj:
[Matek CRSF-PWM](https://www.mateksys.com/?portfolio=crsf-pwm)). Modul
rámec 0x08 od Mateku upraví dřív, než ho zobrazí a přepošle:

- `matekCurrentSensor` vypnuto (výchozí, Curr nezapojený): proud,
  spotřeba i zbývající % = 0, napětí beze změny.
- zapnuto a `battCapacityMah` > 0: zbývající % = 100 − spotřeba ×
  100 / kapacita (nejméně 0).
- zapnuto a kapacita 0: rámec beze změny.

Nastavení jsou v Konfiguraci, blok „Baterie z Mateku“. Leží v bloku
nastavení až za polem `magic`, takže blok z FW 1.3.0–1.3.1 se načte
a nastavení se při aktualizaci nemaže (`SETTINGS_LEN_FCS3`).

## Stavová LED (WS2812, GPIO10)

Onboard RGB LED (potvrzeno na reálném HW, viz pinout.md) signalizuje
aktuální stav barvou a blikáním. Priorita (nejzávažnější vyhrává, LED
je jedna, nejde zobrazit víc stavů najednou):

1. Failsafe (řízený sestup) aktivní – červená, rychlé blikání
2. Výškový strop, razantní sestup – purpurová, rychlé blikání
3. Selfcheck probíhá – žlutá, pomalé blikání
4. Ztráta signálu, základní stabilizace – oranžová, rychlé blikání;
   od zapnutí ještě nepřišly kanály od přijímače – oranžová, pomalé
   blikání
5. NO SC – nejde ARM, chybí kalibrace akcelerometru, selfcheck nebo
   ověřené neutrály – modrá, pomalé blikání
6. DISARM (od FW 1.3.0, dřív „model v klidu na zemi“): WiFi AP aktivní
   – červená trvale; WiFi AP automaticky vypnutá (viz výše) – žlutá
   trvale
7. ARM – podle režimu: Vypnuto – tlumeně bílá; Vyrovnání + směr
   a Záchrana – zelená; Vyrovnání – azurová (vše trvale svítí)

## Adaptace na packet rate přijímače

V CRSF režimu se po startu měří skutečný interval mezi příchozími
rámci a smyčka i telemetrie se tomu přizpůsobí – žádný pevně
předpokládaný frame rate ve firmware. SBUS má prakticky pevný interval
(běžně ~14ms), failsafe timeout se odvozuje stejným mechanismem i tam.

## Firmware update

Tři cesty (podrobně v [build.md](build.md)):

- **USB** – `tools/build.ps1 -Upload`.
- **Web UI ze souboru** – záložka FC Info, balíček
  `build/ota/FlightControler-<verze>.bin`. Modul zapíše druhý OTA oddíl,
  ověří ho a restartuje se; web UI počká na restart a ověří přepnutí
  oddílu (app0 ↔ app1) a novou verzi.
- **Z GitHubu přes aplikaci** – vydané verze jsou ve veřejném
  repozitáři [OK2MTW/FlightControler-firmware](https://github.com/OK2MTW/FlightControler-firmware)
  (`tools/release.ps1`). Telefon nemůže být zároveň na WiFi modulu a na
  internetu, proto ve dvou krocích:
  1. **bez modulu** (telefon na internetu) aplikace sama zkontroluje
     `latest.json` (max. 1× za 30 min, nebo tlačítkem), novější balíček
     stáhne, ověří SHA-256 a uloží do telefonu (IndexedDB),
  2. **po připojení k WiFi modulu** nabídne *Nahrát FW … do modulu*.

  Karta ukazuje verzi v modulu, v telefonu a na GitHubu, a obsahuje
  statický odkaz na nejnovější balíček (`FlightControler-latest.bin`).

Verze FW = `ETAPA.FUNKCE.OPRAVA` (např. `1.2.3`, od `1.0.0`; soubor
`VERSION`, pravidla v [build.md](build.md#verze-firmware)). Modul ji hlásí
v `/api/version`, stejně se jmenuje balíček. Aplikace porovnává verze
číselně; starší datumové verze (`yyyy-MM-dd_HHmm`) a `dev` bere jako
starší než každou `X.Y.Z`. Vedle verze ukazuje datum kompilace, které
rozliší buildy se stejným číslem.

### Rozpoznání převodníku (od FW 1.6.0)

Ve výstupním režimu přes Matek posílá modul převodníku každou sekundu
(po rozpoznání každých 10 s) PING `0x32 / 0xA5 / 0x10`, stejný jako
`fcfw.lua` ([matek_ident.h](../firmware/matek_ident.h)). Vlastní FW se
zavaděčem FCBL odpoví verzí, verzí zavaděče, typem zařízení a číslem
modulu; původní FW Mateku mlčí, ale posílá telemetrii. Výsledek je ve
web UI (Live stav → Převodník), v `/api/telemetry` (`matekKind`,
`matekFw`, `matekBl`, `matekId`) a v `[diag]` (`matek=`):

| `matekKind` | Web UI | `[diag]` |
|---|---|---|
| 0 | — (nic neposílá 3 s, nebo výstup přímé PWM) | `none` |
| 1 | zjišťuji… | `?` |
| 2 | Matek (původní FW) – 3 PINGy bez odpovědi | `orig` |
| 3 | FC IO 0.4.0 · č. 1 | `fcio0.4.0/bl2/id1` |
| 4 | Stabilizátor 1.1.0 · č. 3 | `stab1.1.0/bl2/id3` |
| 5 | vlastní FW (bez typu zařízení, starší) | `own…` |
| 6 | zavaděč FCBL (nahrání FW nedoběhlo) | `bl2` |

Odpověď na vlastní PING se do vysílače nepřeposílá. Po příkazu 0x32
z vysílače (např. `fcfw.lua`) modul 2 s nepinguje a odpovědi převodníku
předává.

### FW Mateku přes USB modulu (od FW 1.5.0)

Pro Matek s vlastním FW a zavaděčem [FCBL](https://github.com/OK2MTW/FCBL)
v2 (např. CRSF-PWM Stabilizer, ne původní FW Mateku). PC pošle na USB
sériovou linku řádek `#matek-bridge`, modul odpoví `#bridge on` (nebo
`#bridge refused: <důvod>`) a dál bajty mezi USB a UARTem k Mateku
(GP2/GP3, 420000 Bd) jen předává ([matek_bridge.h](../firmware/matek_bridge.h)):

- Mateku se po dobu mostu neposílají kanály ani rámce od přijímače,
  rámce od Mateku nejdou do telemetrie a `[diag]` se nevypisuje.
- Jen v DISARM a ve výstupním režimu přes Matek; ARM most hned ukončí
  (`#bridge off: armed`). Matek bez kanálů přejde do failsafe a motor
  vypne jeho vlastní FW.
- Bez dat z PC se most po 3 s sám ukončí (`#bridge off: idle`).

Nástroj `tools/matekfw.py` (`info`, `flash <soubor.bin>`) přes most
nahraje FW rádiovým režimem FCBL v2 (příkaz 0x03 aplikaci, pak START /
DATA / END) a ukáže verzi, zavaděč a číslo modulu. Přerušený přenos
nechává desku v zavaděči, stačí ho spustit znovu. Při otevření portu
nenastavuje DTR/RTS, aby se modul neresetoval.

Ověřeno 2026-12-23 na stole (FW 1.5.0, FC IO 0.4.0 na Mateku, ELRS se
spojením): `info` i `flash` (16 kB za 9 s, ~2 kB/s), po skončení mostu
ESP zase posílá kanály.

## Otevřené body

- Pořadí/mapování pozic CH7 (-100/0/+100 → která odpovídá kterému
  režimu) je nastavitelné ve web UI, výchozí: -100 = Vypnuto,
  0 = Vyrovnání + směr, +100 = Vyrovnání.
- Přesná výchylka rudder pro cílový průměr kruhu ~40 m je jen
  orientační – bez GPS/měření vzdušné rychlosti nelze poloměr zatáčky
  zaručit (závisí na rychlosti letu, větru, konkrétním modelu).
  Bude nastavitelná ve web UI a doladěná letovým testem.
- Hystereze u návratu řízení (výška klesne pod maximum) – navrhuji
  malé pásmo (např. -5 m) proti oscilaci na hranici. Potvrdit nebo
  upravit.
