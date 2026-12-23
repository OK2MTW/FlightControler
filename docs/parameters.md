---
title: Nastavitelné parametry regulace (Web UI)
status: návrh
---

# Nastavitelné parametry regulace

Všechny parametry regulačních smyček jsou dostupné a upravitelné ve
web UI, ale s **omezeným rozsahem** – UI i firmware (při ukládání do
NVS) hodnotu mimo rozsah odmítnou/oříznou. Cíl: umožnit ladění letovým
testem bez rizika nastavení hodnoty, která by regulaci destabilizovala.
Výchozí hodnoty jsou návrhové, určené k doladění při prvních testovacích
letech.

## ANGLE regulátor (aileron/elevator) – viz [algorithm.md](algorithm.md)

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| Gain_elevator | P člen – síla korekce pitch | 40 % | 10 % | 100 % | % |
| Gain_aileron | P člen – síla korekce roll (sdíleno L/R) | 40 % | 10 % | 100 % | % |
| Kd_angle | D člen – tlumení podle gyro rate (sdíleno pitch/roll) | 10 % | 0 % | 100 % | % |
| max_correction | max. korekce (autorita): o kolik smí stabilizace posunout kormidlo proti kniplu, platí pro všechny osy | 100 % | 0 % | 100 % | % výchylky |
| Reverse (4x) | inverze směru korekce per signál | vypnuto | – | – | bool |

### Co znamenají procenta (od FW 1.1.0)

FW a API drží gainy jako podíl 0..1 (klíče `gain_*`, `kd_angle`,
`max_correction`), web UI je ukazuje jako 0–100 %. Gain neříká, kolik
výchylky stabilizace použije (výstup se vždy ořízne na ±100 % a na
naučené koncové výchylky), ale **při jak velké odchylce dosáhne plné
výchylky**:

| Gain | Aileron/elevator: plná výchylka při odchylce | Rudder: plná výchylka při vybočení | Použití |
|---|---|---|---|
| 100 % | 15° | 50 °/s | nejtvrdší, Záchrana CH8 (jako rescue u FrSky S8R) |
| 40 % (výchozí) | 37,5° | 125 °/s | běžné létání |
| 20 % | 75° | 250 °/s | jemné |

Obecně: aileron/elevator plná výchylka při 15° / gain, rudder při
50 °/s / gain, Kd při 250 °/s / Kd (výchozí Kd 10 % = 4 % výchylky
při rotaci 100 °/s). Konstanty jsou `GAIN_FULL_*`
a `RATE_FULL_DEFLECTION_DPS` ve `firmware/stabilizer.cpp`; web UI
ukazuje tentýž přepočet pod každým sliderem.

Škála je zvolená tak, aby odpovídala zvyklostem stabilizačních
přijímačů (FrSky S8R: 100 % = tvrdá stabilizace / rescue, běžně 20–50 %).
Fyzikální význam procent u S8R není zveřejněný, srovnání je jen
orientační. Ladění v letu: gain zvyšovat, dokud model nezačne kmitat,
pak ubrat ([EastBay RC, S6R/S8R](http://eastbay-rc.blogspot.com/2018/12/using-frsky-s6r-and-s8r-stabilizing.html)).

Max. korekce je samostatný limit autority, jako PDMX/IMAX v ArduPilotu
nebo `pidsum_limit` v INAV. Ořízne korekci stabilizace (P+D) na každé
ose zvlášť ještě před přičtením ke kniplu pilota. Platí i pro failsafe
a výškový strop (ty jdou přes stejnou smyčku elevatoru), ale ne pro
pevné výchylky rudderu (`rudder_failsafe`, `rudder_alt_limit`).

Starší FW (do 1.0.x) měl gainy 0–3 (3.0 = dnešních 100 %). Při přechodu
na 1.1.0 se nastavení (kromě kalibrací) vrátí na výchozí hodnoty
(nový layout NVS `FCS2`).

## Rate-damping regulátor (rudder) – viz [algorithm.md](algorithm.md)

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| Gain_rudder | síla tlumení yaw rate | 40 % | 10 % | 100 % | % |
| has_ailerons | model má ailerony (v2.4) | Ano | – | – | bool |
| gain_roll_to_rudder | P člen – část roll korekce přimíchaná do rudder, jen když has_ailerons=Ne (v2.4); stejná škála jako Gain_aileron | 0 % | 0 % | 100 % | % |

Bez aileronů (`has_ailerons=Ne`) se roll korekce neposílá na
neexistující aileronL/R, ale volitelně (`gain_roll_to_rudder`) se
přimíchá do rudder – využívá dihedrální efekt typický pro tuhle
konfiguraci draku (rudder sám vyvolá náklon). Výchozí 0 = beze změny
chování, dokud si to uživatel nezapne.

CH8 (Záchrana) dočasně nastaví Gain_elevator,
Gain_aileron i Gain_rudder na 100 % a ignoruje Max. korekci – nemá
vlastní samostatný parametr. Kd a gain_roll_to_rudder nemění. Od FW
1.3.5 drží sklon na referenci + `rescue_pitch` (motor je vypnutý), viz
tabulka níže.

## Pilotované režimy (od FW 1.3.5) – viz [algorithm.md](algorithm.md#pilotované-režimy-od-fw-135-netestováno-v-letu)

První čtyři platí pro Vyrovnání a Vyrovnání + směr, ne pro Záchranu
a ztrátu signálu; `rescue_pitch` a `rescue_throttle` jen pro Záchranu. Ukládají se za `magic` (rozšíření bloku), takže se po
aktualizaci z 1.3.x nastavení nemaže.

| Parametr (klíč API) | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| pilot_priority | priorita pilota P: při výchylce kniplu P od neutrálu je korekce na dané ose 0, v polovině poloviční | 50 % | 10 % | 100 % | % výchylky |
| return_time | po puštění kniplu se cílový náklon vrátí k vodorovné poloze za tuto dobu | 3 | 0,5 | 10 | s |
| pitch_limit | mez sklonu od reference; výškovka úhel nedrží, jen tlumí (Kd) a za mezí vrací | 30 | 10 | 60 | ° |
| hdg_max_bank | Vyrovnání + směr: největší náklon pro opravu směru, 0 = jen směrovka | 10 | 0 | 15 | ° |
| rescue_pitch | Záchrana (CH8): cílový sklon přídě od reference, model klouže (od FW 1.3.6) | −3 | −15 | 0 | ° |
| rescue_throttle | Záchrana (CH8): nejvyšší výkon motoru po srovnání modelu (do srovnání vypnutý), plyn určuje pilot; 0 = vždy vypnutý (od FW 1.3.7) | 40 | 0 | 100 | % výkonu |

Pevné konstanty (`stabilizer.cpp`): knipl „puštěný“ pod 5 %, držení
směru se zapne po 0,5 s v neutrálu a náklonu do 5° (od FW 1.8.0 jen za
letu, viz [algorithm.md](algorithm.md#celý-let-od-hodu-po-přistání-od-fw-180-netestováno-v-letu)), plná směrovka při
odchylce směru 15° / Gain_rudder, náklon od odchylky 5° po 0,5°/°,
washout směrovky τ 1,5 s.

## Auto Trim (od FW 1.4.0, CH9) – viz [algorithm.md](algorithm.md#auto-trim-od-fw-140-netestováno-v-letu)

| Parametr (klíč API) | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| autotrim_min_alt | nejnižší výška nad místem ARM pro spuštění Auto Trimu (pod ní −5 m běh skončí) | 30 | 0 | 100 | m |
| ch_autotrim | kanál přepínače Auto Trimu (dřív `ch_selfcheck`, starý klíč se ještě přijme) | 9 | 1–16 | | |

Naučené korekce (jen ke čtení, `at_g_*` bez motoru, `at_p_*` s motorem,
`at_pe_*` výkon motoru bodu s motorem; osy `ail_l`, `ail_r`, `ele`, `rud`)
jsou výchozí 0 a ukládají se za `magic` spolu s maskami platnosti. Maže
je nová kalibrace neutrálů nebo gimbalů dané osy, změna kanálu, reverzu,
krajních poloh nebo křidélek a tlačítko „Smazat Auto Trim“ (ne v ARM).

Pevné konstanty (`autotrim.cpp`): kniply v neutrálu ±5 %, klid náklon
i sklon do 8° a rychlosti do 15 °/s, přerušení při náklonu 30°, sklonu
25° nebo rychlosti 60 °/s, ustálení 0,7 s, vyrovnání nejvýš 2,5 s,
měření 2,5 s klidu (nejvýš 4 s), celý běh nejvýš 12 s, korekce na osu
nejvýš ±20 % a za jeden běh změna nejvýš ±10 %, bod „bez motoru“ při
výkonu do 5 %, směrovka musí běžet na stejném plynu ±10 %.

## Výškový strop – měkký limit – viz [algorithm.md](algorithm.md)

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| max_altitude | maximální výška nad místem ARM (od FW 1.4.0 nula při každém ARM) | 200 | 0 | 600 | m |
| Kalt | P zesílení měkkého stropu (o kolik stupňů sklopit příď na každý metr nad stropem) | 0.5 | 0.1 | 2.0 | °/m |

## Výškový strop – razantní sestup

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| ALT_LIMIT_CLIMB_THRESHOLD | práh stoupavé rychlosti pro spuštění | 5 | 1 | 15 | m/s |
| ALT_LIMIT_TIME_BUDGET | cílový čas na dostání se pod strop | 10 | 5 | 30 | s |
| Kp_descent | rychlost adaptace úhlu klesání | 0.3 | 0.05 | 1.0 | °/s na 1 m/s |
| RUDDER_ALT_LIMIT | výchylka rudder pro ~40 m průměr kruhu | 60 | 20 | 100 | % |
| ALT_LIMIT_HYSTERESIS | pásmo proti oscilaci při návratu řízení | 5 | 1 | 20 | m |

Max. úhel klesání je pevně 45° (bezpečnostní strop, needitovatelné).

## Failsafe – ztráta spojení

Základní stabilizace při ztrátě signálu (kniply na vlastní neutrály,
režim Vyrovnání + směr, motor vypnut) nejde vypnout. Motor je při ztrátě
signálu vždy vypnutý, i v řízeném sestupu (od FW 1.3.0; parametry
`failsafe_thr_cap` a `failsafe_thr_to` z FW 1.2.0 jsou zrušené).

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| fs_gain_floor | spodní mez gainů 30 % při ztrátě signálu (jen s kalibrací akcelerometru) | zapnuto | – | – | bool |
| failsafe_enabled | řízený sestup (vyžaduje selfcheck) | zapnuto | – | – | bool |
| FAILSAFE_PITCH_TARGET | cílový nose-down úhel při klouzavém sestupu | -3 | -15 | 0 | ° |
| RUDDER_FAILSAFE | výchylka rudder pro kroužení | 20 | 5 | 20 | % |

## ARM a selfcheck (od FW 1.3.0)

| Parametr | Popis | Výchozí | Možnosti |
|---|---|---|---|
| ch_arm | kanál přepínače ARM/DISARM | 5 | 1–16 |
| sc_every_boot | selfcheck po každém zapnutí (ARM až po selfchecku v tomto běhu) | vypnuto | bool |

Pevné konstanty: tolerance kontroly neutrálů v selfchecku ±41 CRSF
jednotek (~5 %, `SELFCHECK_NEUTRAL_TOL`), neutrál v kalibraci gimbalů
aspoň 40 jednotek od kraje (`GIMBAL_NEUTRAL_MARGIN`), spodní mez gainů
bez signálu 30 % (`LINK_LOST_GAIN_FLOOR`).

## Telemetrie a vstup

| Parametr | Popis | Výchozí | Možnosti |
|---|---|---|---|
| baro_rate | perioda **odesílání** výšky telemetrií (jen CRSF režim) | 5 Hz | 1 / 5 / 10 Hz |
| input_protocol | vstupní protokol od přijímače | CRSF | CRSF / SBUS |
| output_mode | výstup pro 4 servo kanály (v2.3) | Konvertor (CRSF) | Konvertor (CRSF) / Přímé PWM - vyžaduje restart |
| dshot_mode | výstup ESC (throttle, GPIO4) - nezávislý na output_mode | Vypnuto | Vypnuto / DShot300 / DShot600 / Standardní PWM |
| dshot_reversed | směr otáčení motoru (jen DShot) | Normální | Normální / Obrácený |
| mag_remap_x/y/z | přemapování surových os magnetometru na logické X/Y/Z | +X/+Y/+Z (identita) | ±X / ±Y / ±Z |
| batt_r1 / batt_r2 | odporový dělič pro měření napětí baterie (GP0), v kΩ (v2.4) | 10 / 1 | 0-1000 / 0.1-1000 |

Interní vzorkování MS5611 běží na vlastní ~50 Hz kadenci dané
konverzním časem senzoru (viz algorithm.md) - `baro_rate` od v2 řídí
jen periodu odesílání telemetrie, ne samotné měření (to je teď rychlejší
a přesnější než dřívější 1/5/10 Hz).

## Poznámka k implementaci

Firmware validuje rozsah při zápisu z web UI i při načtení z NVS
(ochrana proti poškozené/ručně upravené konfiguraci) – hodnota mimo
rozsah se ořízne na nejbližší mez, ne že se přijme bez kontroly.
