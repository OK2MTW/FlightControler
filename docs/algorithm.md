---
title: Návrh stabilizačního algoritmu
status: návrh
---

# Návrh stabilizačního algoritmu

Vychází z principů použitých v INAV (ANGLE/HORIZON mode, IMU fusion) a
ArduPilot (failsafe koncepty), přizpůsobeno rozsahu projektu – toto
**není** plnohodnotný FC s navigací, ale augmentační stabilizátor bez
magnetometru a GPS.

## Odhad orientace (attitude estimation)

- GY-86 (MPU-6050 gyro+accel, HMC5883L kompas, MS5611 baro), viz
  functional-spec.md.
- **Roll a pitch** (od FW 1.7.0, [attitude_filter.h](../firmware/attitude_filter.h)):
  integrace gyra ve 3D (kvaternion) a pomalá oprava driftu
  akcelerometrem (Mahony, P člen), jen když akcelerometr měří tíži:
  - `| |a| - 1 g |` (dolní propust 5 Hz) pod 0,02 g plná důvěra, nad
    0,08 g žádná – zrychlení 0,3 g vpřed dá 1,044 g;
  - otáčení pod 20 °/s plná důvěra, nad 60 °/s žádná (odstředivé
    zrychlení v přemetu, zatáčce);
  - náklon se z akcelerometru neopravuje v zatáčce (změna kurzu nad
    3–10 °/s) – v koordinované zatáčce akcelerometr ukazuje vždy
    „vodorovně“;
  - po rázu (`| |a| - 1 g | > 0,35 g`, hod) a po přidání plynu o 30 %
    za 0,5 s (rozlet) 2,5 s jen gyro;
  - za letu oprava nejvýš 2 °/s, sklon slaběji (P 0,10) než náklon
    (P 0,30): zrychlení vpřed/vzad kazí jen sklon;
  - na zemi (před prvním ARM, nebo DISARM a 3 s klid) rychlá oprava
    (P 2,0, ~0,5 s) a dolaďování nuly gyra (I člen), od FW 1.7.1 jen
    v klidu; model v ruce mimo klid dostane letovou opravu. Za letu se
    nula nemění. DISARM ve vzduchu (větroň) letové zesílení nechává.
  - letová fáze začne ARM nebo rázem / hodem (od FW 1.7.1, větroň
    hozený bez motoru a bez ARM). Bez toho by ustálený klouzavý let
    vypadal po 3 s jako „na zemi“ a v zatáčce by filtr věřil
    akcelerometru silně (simulace: chyba 8° → 0,4°).
  - Stejná logika je od FW 1.2.0 v sesterském projektu CRSF-PWM
    Stabilizer (celočíselně, `firmware/attitude.c`).
- **Proč** (let 2026-12-23): starý komplementární filtr (0,98 při
  500 Hz, časová konstanta 0,1 s) při hodu ukázal sklon +50 až +70°
  (setrvačnost při zrychlení vpřed vypadá jako tíže dozadu) a
  stabilizace dala výškovku dolů; v zatáčce ukazoval „vodorovně“.
- **Simulace** [tools/ahrs-sim](../tools/ahrs-sim/sim.cpp)
  (`powershell -ExecutionPolicy Bypass -File .\tools\ahrs-sim\run.ps1`):
  hod z ruky, zatáčka 30°, zrychlení 0,3 g a brzdění, pád po ocase,
  přemet, větroň po DISARM, větroň hozený bez ARM, 5 min smíšeného
  letu. Max. chyba (starý → nový): hod 68° → 0,3°, zatáčka 31° → 1,1°,
  zrychlení 27° → 4°, pád po ocase 50° → 3,4°, hozený větroň 60° →
  0,4°, 5 min 26° → 2,5°. Při 3× větší
  zbytkové nule gyra (0,9 °/s) do ~10° (pád po ocase).
- **Nejistota odhadu** (od FW 1.8.0): filtr si zvlášť pro náklon a sklon
  počítá, o kolik se mohl splést – 2 % otočeného úhlu (chyba měřítka
  gyra, nejvýš do 30°), zahlcené gyro, výpadek senzoru, zapnutí za
  pohybu a trvalý rozpor s akcelerometrem (> 25° déle než 1,5 s).
  Od 4° do 20° nejistoty se oprava plynule zrychlí (náklon P 1,5, sklon
  P 0,6) a odečte se odstředivé zrychlení s typickou rychlostí 13 m/s,
  jinak by chybný náklon v zatáčce nebyl vidět. V klidném letu a při
  hodu zůstává nejistota malá a oprava slabá. Nad 30° nejistoty slábne
  regulace úhlu, nad 60° se jen tlumí rotace.
- **Rozsahy senzoru** od FW 1.8.0 ±2000 °/s a ±8 g (dřív ±500 °/s a ±4 g:
  ve vývrtce se gyro zahltilo a odhad ujel o 106°).
- Kompas se ani tady nepoužívá (pravidlo projektu). Rychlost (GPS,
  odloženo) by dovolila odečíst zrychlení přímo; bez ní se akcelerometr
  při zrychlení ignoruje.
- **Yaw**: HMC5883L se používá **jen jako informativní telemetrie**
  (kurz), nikdy pro regulaci – rozhodnutí uživatele: kompas je citlivý
  na elektrické/magnetické rušení (motor, kabely), stabilizace na něm
  nesmí záviset. Rudder stabilizace je **rate-damping** – tlumení
  nechtěné rotace kolem svislé osy pomocí gyro Z osy, ne heading-hold.
  Odpovídá principu jednoduchých "tail gyro" stabilizátorů. Kompas může
  mít význam leda pro budoucí failsafe funkce (držení kurzu), ne pro
  běžnou stabilizaci.

### Časování (od FW 1.8.1, změřeno na HW 2026-12-23)

ESP32-C3 nemá FPU, výpočty s float jsou drahé. FW 1.8.0 potřeboval se
signálem z vysílače v průměru 2,12 ms na cyklus 2 ms (smyčka běžela jen
468× za s). Od 1.8.1:

- gyro se čte a integruje každý cyklus (500 Hz);
- pomalá část filtru (důvěra v akcelerometr, oprava, úhly) a regulace
  s výstupem na serva se střídají, každá 250 Hz;
- úhly pro regulaci se nepočítají znovu přes sin/cos, senzor se čte
  jedním burstem 14 B.

Výsledek: průměr 1,49 ms (s měřením úseků), plných 500 Hz. Asi 2 % cyklů
(čtení kompasu a barometru) trvá nad 2 ms, s vypnutou WiFi nejvýš
2,6 ms; další cyklus to dožene. S WiFi jednou naměřeno 9,3 ms. V `[diag]` je
`loop=průměr/max`, `n` cyklů za s, `over` = cyklů nad 2 ms, `ahrs`
a `stab` = doba filtru a regulace (průměr na cyklus / max).

## I2C sběrnice ke GY-86 - neblokující čtení a auto-recovery

Všechny tři čipy GY-86 sdílí jednu I2C sběrnici (400kHz), blízko
motoru náchylnou na EMI. Návrh:

- **MPU-6050** (0x68): 14 bajtů (accel, teplota, gyro) jedním
  burst-readem každý cyklus (500 Hz) - nejrychlejší, nejkritičtější.
- **HMC5883L** (0x1E): dostupný jen přes bypass mód MPU-6050
  (`INT_PIN_CFG.BYPASS_EN=1` při inicializaci). Čte se jednou za
  25-50 cyklů (~10-20 Hz) - nekritické pro časování smyčky.
- **MS5611** (0x77/0x76): nelze číst přímo (potřebuje ~9ms na konverzi
  při OSR4096) - implementováno jako stavový automat rozprostřený přes
  více cyklů smyčky (viz níže), NIKDY neblokuje čekáním na konverzi.
- **Auto-recovery**: každá I2C transakce má timeout. Pokud selže
  (NACK, timeout), firmware provede bit-banging recovery (až 9
  hodinových pulzů na SCL dokud SDA nepustí, pak STOP condition),
  znovu inicializuje `Wire` a pokusí se o reinit všech tří čipů. Toto
  běží v RT smyčce, ale samo o sobě je nastaveno tak, aby nikdy
  neblokovalo dél než pár ms (bitbang na pár desítek us/puls).

```
MS5611 stavový automat (non-blocking):
IDLE -> vyslat prikaz D1 convert (0x48) -> WAIT_D1 (cekat >=8.22ms dle micros())
WAIT_D1 -> precist ADC D1 (3 bajty) -> vyslat prikaz D2 convert (0x58) -> WAIT_D2
WAIT_D2 -> precist ADC D2 (3 bajty) -> spocitat kompenzovany tlak (1. rad, viz MS5611
           datasheet) -> IDLE (dalsi D1 se spusti hned, nebo se pockej do dalsiho
           planovaneho cyklu, aby vyslo ~50Hz celkove)
```

## Regulace

**Aileron / Elevator (ANGLE mode):**

```
correction = Gain * (0 - estimated_angle) / 15° * 100 %
           - Kd * gyro_rate / 250 °/s * 100 %
correction = ořez na ±max_correction
output = pilot_input + correction   (ořez na ±100 % a naučené koncové hodnoty)
```

P(D) regulátor – proporcionální člen tlačí k vodorovné poloze,
derivační (rate) člen z gyra tlumí přestřelení. Odpovídá principu
INAV ANGLE mode PID. Gain a Kd jsou 0..1 (web UI 0–100 %): gain 100 %
dá plnou výchylku při odchylce 15°, gain 40 % při 37,5°; Kd 100 % při
rotaci 250 °/s. Výpočet v `firmware/stabilizer.cpp`, tabulka
v [parameters.md](parameters.md#co-znamenají-procenta-od-fw-110).

**Rudder (RATE damping):**

```
correction = Gain * (-gyro_yaw_rate) / 50 °/s * 100 %
           (+ gain_roll_to_rudder * roll_error / 15° * 100 %, jen bez aileronů)
correction = ořez na ±max_correction
output = pilot_input + correction   (ořez na ±100 % a naučené koncové hodnoty)
```

Vzorce výše platí beze změny pro **automatickou stabilizaci** (Záchrana
CH8 a ztráta signálu). Pilotované režimy je od FW 1.3.5 upravují, viz
níže.

## Pilotované režimy (od FW 1.3.5, netestováno v letu)

Vyrovnání a Vyrovnání + směr (`stabilizer.cpp`, konstanty nahoře v souboru):

```
priorita pilota (zvlášť pro náklon, sklon, směr):
  k = 1 - |výchylka kniplu od vlastního neutrálu| / pilot_priority   (ořez 0..1)
  náklon bere křidélka (max. z L a R), model bez křidélek směrovku

náklon (křidélka):
  knipl vychýlený (≥ 5 %):  cíl = aktuální náklon (stabilizace s pilotem nebojuje)
  po puštění:               cíl se lineárně vrací k referenci za return_time
  correction = k * (Gain * (cíl - roll) / 15° - Kd * roll_rate / 250 °/s) * 100 %

sklon (výškovka) - úhel se nedrží (nebojovat s trimem rychlosti větroně):
  meze = reference ± pitch_limit (horní mez navíc nejvýš reference + offset
         výškového stropu)
  chyba = vzdálenost za mezí (uvnitř mezí 0)
  correction = Gain * chyba / 15° * 100 %  -  k * Kd * pitch_rate / 250 °/s * 100 %
  (meze a výškový strop prioritou pilota oslabené nejsou)

směrovka:
  Vyrovnání: pilot (model bez křidélek: + k * gain_roll_to_rudder * chyba náklonu)
  Vyrovnání + směr:
    tlumení s washoutem: yaw_rate - dolní propust(yaw_rate, τ 1,5 s)
      -> ustálené zatáčení se nebrzdí, jen změny
    correction = -k * Gain_rudder * tlumené_yaw_rate / 50 °/s * 100 %
    + držení směru (viz níže): Gain_rudder * odchylka / 15° * 100 %
```

**Držení směru** (Vyrovnání + směr): směr je integrál rychlosti změny
kurzu z gyra, `ψ' = (q·sin φ + r·cos φ) / cos θ`, s nulou gyra ze
selfchecku. Kompas se nepoužívá (je jen telemetrie). Drží se natočení,
ne trať (vítr model unáší) a drift gyra se neopravuje. Držení se zapne,
když jsou křidélka i směrovka 0,5 s v neutrálu (< 5 %), náklon je do 5°
od reference a doběhl návrat; cílem je směr v tom okamžiku. Pohyb
kniplu ho vypne (cíl se posouvá s modelem). Oprava je kombinovaná:
směrovka úměrně odchylce, od odchylky 5° navíc náklon 0,5° na každý
další stupeň, nejvýš `hdg_max_bank` (0 = jen směrovka; model bez
křidélek jen směrovkou).

## Celý let od hodu po přistání (od FW 1.8.0, netestováno v letu)

Oba pilotované režimy mají jít použít od startu do přistání.
`flight_phase.h/.cpp` pozná fázi letu, zbytek je ve `stabilizer.cpp`:

- **Držení směru jen za letu.** „Letí“ = 1,5 s po hodu s motorem, nebo
  výška 4 m od místa ARM (bez motoru 8 m). Zruší to nový ARM nebo 3 s
  klidu bez motoru. Dřív si model zapamatoval směr už v ruce a po
  otočení pilota dal po hodu plnou směrovku. Držení se pustí a chytí nový
  směr při odchylce nad 30° nebo náklonu / sklonu nad 45°; směrovka pro
  držení směru nejvýš 40 %.
- **Asistence startu.** Hod = zrychlení vpřed nad 0,5 g (bez složky tíže)
  déle než 60 ms při výkonu nad 20 %. Pak 3 s (do 5 s plynule končí)
  výškovka drží příď aspoň 6° nad vodorovnou (nahoru nejvýš 30 %,
  s prioritou pilota) a dolů smí stabilizace nejvýš o 15 %. Bez motoru
  příď nezvedá. Plyn se nikdy nemění.
- **Mez sklonu** tlumí i povel pilota, který vede dál ven (na 10° za mezí
  až na 0). Přemet proto jde jen v režimu Vypnuto.
- **Na zádech a na boku** se úhel sklonu nereguluje (`cos` náklonu),
  nejdřív se srovná náklon. Při skoro svislém letu se nereguluje náklon.
- **Přetížení:** korekce výškovky nahoru slábne od 3 g (nebo 60 °/s) do
  4,5 g (140 °/s), rychle ubere a vrací se 1,5 za s; při přídi 25–60°
  dolů začíná s menší výchylkou. Povel pilota se neomezuje.
- **Vývrtka** (jen Záchrana a ztráta signálu): otáčení nad 120 °/s déle
  než 0,3 s → křidélka na střed, výškovka netahá, směrovka proti rotaci
  (i místo kroužení řízeného sestupu), dokud neklesne pod 60 °/s.
- **Výpadek senzoru** nad 100 ms: řídí pilot, i v Záchraně (motor v ní
  zůstane vypnutý). Senzor se každých 250 ms znovu nastavuje, pozná se
  i senzor, který po výpadku napájení vrací nuly. Bez senzoru nejde ARM.

**Co neumí:** bez měření rychlosti nepozná blížící se pád. Výškovka
naplno bez motoru vede k opakovanému propadání.

**Simulace** [tools/stab-sim](../tools/stab-sim/sim.cpp)
(`sh tools/stab-sim/run.sh [scénář]`, Git Bash a g++): zjednodušený
model letadla řízený skutečným kódem filtru a regulace, 35 scénářů od
hodu po přistání. Stejná logika je v CRSF-PWM Stabilizer od FW 1.3.0.

## Mixování podle režimu

| Režim | Aileron korekce | Elevator korekce | Rudder korekce |
|---|---|---|---|
| Vypnuto | 0 | 0 | 0 (passthrough) |
| Vyrovnání + směr | náklon s prioritou pilota a návratem, + náklon pro opravu směru | tlumení a meze | tlumení s washoutem + držení směru |
| Vyrovnání | náklon s prioritou pilota a návratem | tlumení a meze | 0 (bez křidélek: srovnání náklonu směrovkou) |
| Záchrana (CH8) | drží referenci | drží referenci + `rescue_pitch` | tlumení vybočení |

**CH8 (Záchrana)**, od FW 1.3.5: ignoruje všechny povely pilota kromě
CH8 a plynu – kniply na vlastní neutrály, motor viz níže, Gain
100 % na všech osách bez omezení Max. korekcí, bez priority pilota.
Drží náklon na referenci a sklon na referenci + `rescue_pitch`
(výchozí −3°, od FW 1.3.6 samostatné nastavení; v 1.3.5 se bral
`failsafe_pitch`), aby model s vypnutým motorem klouzal a neztratil
rychlost a vztlak. Přepíše aktuální
CH7 režim po dobu aktivace. Do FW 1.3.4 kniply pilota i motor fungovaly.

**Motor v Záchraně** (od FW 1.3.7; v 1.3.5–1.3.6 vždy vypnutý). Záchrana
předpokládá funkční spojení – pilot ji může kdykoli ukončit (při ztrátě
signálu je motor vypnutý vždy). Modul plyn nikdy nepřidává, jen omezuje:

```
při zapnutí Záchrany: motor vypnutý (plyn -100)
model se vymkl (kdykoli):  |roll - ref| > 30°  nebo  |pitch - ref| > pitch_limit
                           nebo rotace kterékoli osy > 60 °/s  nebo  IMU chyba
  -> motor vypnutý (jako volnoběh při vybírání vývrtky, nezrychlovat
     ve střemhlavém letu)
srovnáno 1 s:  |roll - ref| < 10°, |pitch - cíl Záchrany| < 15°, rotace < 20 °/s
  -> plyn = min(plyn pilota, rescue_throttle)   (rescue_throttle 0 = vždy vypnutý)
```

Zdroje k volnoběhu při vybírání vývrtky (postup PARE):
[Boldmethod](https://www.boldmethod.com/learn-to-fly/maneuvers/four-steps-spin-recovery/),
[SKYbrary](https://skybrary.aero/articles/spin-recovery).

## Ztráta signálu a failsafe stavový automat

```
NORMAL --(ztráta rámců přijímače [CRSF nebo SBUS] > timeout)--> NO_LINK_STAB
NO_LINK_STAB (vždy):
  kniply pilota = vlastní neutrály (kalibrace gimbalů, bez nich 0 %)
  CH7/CH8 ignorovány, režim = MODE_FULL jako automatická stabilizace
  (drží náklon i sklon, bez priority pilota a bez držení směru)
  gain = max(gain, 30 %)  [fs_gain_floor a kalibrace akcelerometru]
  throttle = -100 (motor vypnut), stav ARM se drží
  [failsafe zapnutý a selfcheck platný] --> FAILSAFE_GLIDE
FAILSAFE_GLIDE (navíc k NO_LINK_STAB):
  pitch_target = -3°  (přes ANGLE regulátor, viz výše)
  rudder = 20% (jedna strana, kruhový sestup)
  throttle = -100 (motor vypnut; FW 1.2.0 chybně nechával až 40 % po 10 s)
NO_LINK_STAB / FAILSAFE_GLIDE --(obnova rámců)--> NORMAL
```

ARM / DISARM (`arming.cpp`, od FW 1.3.0):

```
DISARM --(hrana přepínače ARM dole->nahoře & akcelerometr & selfcheck
          & ověřené neutrály [& selfcheck v tomto běhu] & signál OK
          & plyn <= -95 % & žádný průvodce)--> ARM
ARM --(přepínač dole při platném signálu)--> DISARM
bez signálu: stav se nemění, hrana se nevyhodnocuje
DISARM: throttle = -100 (Matek i GP4), serva a stabilizace beze změny
```

Před FW 1.2.0 se bez aktivního failsafe nestabilizovalo vůbec a i se
zapnutým failsafe se cílový pitch uplatnil jen v režimech FULL/ALT_BANK
(v režimu OFF ne) – proto vynucený MODE_FULL a kniply na střed.

`pitch_target` vstupuje do stejné ANGLE rovnice jako běžná stabilizace
elevator (`correction = Gain * (pitch_target - estimated_angle) -
Kd * gyro_rate`), takže -3° znamená skutečný požadovaný úhel klesání,
ne přímý zásah do elevator kanálu.

Timeout detekce ztráty spojení se odvozuje z naměřeného frame rate
přijímače (viz "Adaptace na packet rate přijímače" ve funkční
specifikaci) – typicky několikanásobek očekávaného intervalu mezi
rámci, funguje stejně pro CRSF i SBUS.

Failsafe (řízený sestup) vyžaduje předchozí selfcheck + kalibraci, jinak
neaktivní; lze zcela vypnout ve web UI. Základní stabilizace bez signálu
vypnout nejde.

## Detekce dosednutí

`landing.h/.cpp`, běží jen při ztrátě signálu, po `LAND_ARM_DELAY_MS`
(3 s). Kompas se nepoužívá.

1. **Klid** (vše současně, každý cyklus): |rate| všech os < 4 °/s,
   | |a| − 1 g | < 0,08 g, odchylka vektoru a od klouzavého průměru
   < 0,05 g, roll/pitch se od začátku klidu nezmění o víc než 2°,
   barometr: výška se nezmění o víc než 1,5 m a |stoupavost| < 0,5 m/s
   (absolutní výška se nepoužívá). Porušení klid nuluje.
2. **Důkaz země** (aspoň jeden, jen s funkčním barometrem):
   - a) po celou dobu klidu odchylka roll nebo pitch od cíle ≥ 8°
     a korekce ≥ 15 % (stabilizace koriguje, poloha se nemění – model
     je opřený);
   - b) náraz |a| > 2 g nejvýš 5 s před začátkem klidu;
   - c) po celou dobu klidu běží řízený sestup se směrovkou ≥ 5 %, a
     model se netočí (ve vzduchu musí kroužit).
3. **Dosednuto:** klid ≥ 5 s s důkazem, nebo ≥ 30 s bez důkazu (větroň
   může ve větru skoro viset – krátký klid bez důkazu nestačí).
4. **Vratnost:** |rate| > 15 °/s nebo | |a| − 1 g | > 0,3 g detekci
   okamžitě zruší.

Rizika: falešná detekce ve vzduchu by (po zapnutí akce) jen dala serva
na střed u vyváženého větroně, než ho pohne vzduch; nepoznané přistání
znamená jen dál pracující serva. Prahy jsou odhad – ověřit na HW
(`gmax`/`adev` v `[diag]`), do té doby stínový režim.

## Výškový strop (geofence)

Výška je relativní k místu ARM: nula se nastaví po zapnutí a při každém
ARM (od FW 1.4.0, dřív tlakem uloženým v selfchecku, což kvůli změně
počasí dávalo desítky metrů). Výška může být záporná (svah), strop
zasahuje jen nad `max_altitude`. Běží
paralelně s CH7 režimy i failsafe (má přednost před pilotním vstupem
na ose elevator).

```
climb_rate = d(altitude)/dt   (z MS5611, filtrováno)

// měkký strop – vždy aktivní nad max_altitude
if altitude >= max_altitude:
    ceiling_bias = -Kalt * (altitude - max_altitude)   // <= 0, roste se stoupáním nad strop
    pitch_target = min(pitch_target_pilota, ceiling_bias)

// razantní sestup – jen při souběhu obou podmínek
if altitude > max_altitude and climb_rate >= 5 m/s:
    ALT_LIMIT_DESCENT aktivní, t_start = now
    throttle = 0%              // motor okamžitě vypnut
    rudder = RUDDER_ALT_LIMIT%  // tunable, cíl ~40 m průměr kruhu

    // adaptivní úhel klesání – ne rovnou na maximum, jen tak strmě,
    // jak je potřeba, aby se výška stihla dostat pod strop do 10 s
    každý cyklus dokud altitude >= max_altitude:
        t_remaining = max(10s - (now - t_start), t_floor)   // t_floor ~1s, ochrana proti dělení blízko nuly
        required_sink_rate = (altitude - max_altitude) / t_remaining
        rate_error = required_sink_rate - (-climb_rate)     // kladné = neklesá dost rychle
        pitch_target -= Kp_descent * rate_error * dt        // integrace směrem ke strmějšímu klesání
        pitch_target = clamp(pitch_target, -45°, 0°)        // 45° je jen horní strop pro silný proud

ALT_LIMIT_DESCENT --(altitude < max_altitude - hystereze)--> návrat
    k řízení operátora v aktuálním CH7 režimu (pitch_target reset,
    stále pod měkkým stropem)
```

10s je cílový časový rámec, ne garance – při extrémně silném proudu se
regulátor jen ustálí na max. 45° a čeká, až stoupání zeslábne.

`Kalt` (měkký strop), `Kp_descent` (rychlost adaptace úhlu) a
`RUDDER_ALT_LIMIT` (výchylka pro cílový průměr kruhu ~40 m) jsou
tunable parametry – přesný poloměr zatáčky nelze bez GPS/airspeed
zaručit, doladí se letovým testem. Viz otevřené body ve funkční
specifikaci.

## Auto Trim (od FW 1.4.0, netestováno v letu)

Jednorázový běh na CH9 (náběžná hrana), v kterémkoli režimu. Regulátor
nemá I-složku, takže ustálená průměrná korekce stabilizace
(výstup − neutrál) při vodorovném letu s kniply v neutrálu je přesně
chybějící trim. Ten se ukládá jako korekce k neutrálům z kalibrace
gimbalů (výstupní prostor, každý kanál zvlášť, křidélka L a P nezávisle).

```
start: ARM, spojení, ne Záchrana/strop, IMU+kalibrace+selfcheck+baro OK,
       výška >= autotrim_min_alt, kniply v neutrálu ±5 %
LEVEL (vynucené Vyrovnání s plnými gainy, kniply na neutrály,
       sklon = reference vzletu, směrovka drží směr) --(klid 0,7 s)-->
MEASURE (průměr korekcí křidélek L/P a výškovky, 2,5 s klidu, max 4 s)
       --> zápis křidélek + výškovky
RUD_LEVEL --> RUD_MEASURE (průměr korekce směrovky, stejný plyn ±10 %)
       --> zápis směrovky --> IDLE (TRIM OK)
přerušení: přepínač dolů, pohyb kniplu, DISARM, ztráta spojení,
       Záchrana, strop, výška < min − 5 m, náklon 30°/sklon 25°/60 °/s,
       změna plynu, celkem > 12 s; chyba ve fázi směrovky = TRIM PART
```

Dva body: bez motoru (výkon <= 5 %) a s motorem (uloží i výkon bodu).
Použitá korekce se interpoluje podle výkonu motoru (po všech omezeních)
od bodu bez motoru k bodu s motorem; chybí-li jeden bod, platí ten
druhý, chybí-li oba, je 0. Nový běh přičte změřenou korekci k aktuálně
použité (nejvýš ±10 % za běh, celkem ±20 %). Korekce platí ve všech
režimech včetně failsafe a se zapnutou stabilizací i bez ní; neplatí
v testu serv. Do NVS se zapíše po DISARM.
## Selfcheck / kalibrace stavový automat

```
IDLE --(tlačítko ve web UI & throttle=-100 & DISARM & kniply v neutrálech)--> REFERENCE (5s)
  průměruje se roll/pitch/gyro-zero a baro nulová výška (výška se pak nuluje i při ARM)
  každý cyklus: kniply v neutrálech (±5 %), jinak přerušit, neutrály neověřené
REFERENCE --(timeout 5s)--> BEEP_SHORT (3x DShot BEACON na GP4, throttle stále -100)
BEEP_SHORT --> uložení do NVS (selfcheckValid, neutralsVerified) --> IDLE
throttle > -95 % kdykoli --> IDLE (přerušeno)
```

Kalibrace koncových výchylek a neutrálů gimbalů je samostatný průvodce
ve web UI (`gimbal_cal.cpp`), od selfchecku oddělený.

6-bodová kalibrace akcelerometru běží jako samostatný, ručně spouštěný
průvodce ve web UI (mimo tento selfcheck automat).

## Reference k open-source projektům

- **INAV** (`src/main/flight/imu.c`, `src/main/flight/pid.c`) – IMU
  fusion a ANGLE mode PID struktura, ze které vychází regulace
  aileron/elevator výše.
- **ArduPilot** – koncept failsafe chování při ztrátě RC spojení
  (zjednodušeno zde na fixní kruhový klouzavý sestup bez GPS/nav,
  místo plného RTH).
