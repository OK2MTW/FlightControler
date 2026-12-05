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
| Gain_elevator | P člen – síla korekce pitch | 1.0 | 0.0 | 3.0 | – |
| Gain_aileron | P člen – síla korekce roll (sdíleno L/R) | 1.0 | 0.0 | 3.0 | – |
| Kd_angle | D člen – tlumení podle gyro rate (sdíleno pitch/roll) | 0.1 | 0.0 | 1.0 | – |
| Reverse (4x) | inverze směru korekce per signál | vypnuto | – | – | bool |

## Rate-damping regulátor (rudder) – viz [algorithm.md](algorithm.md)

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| Gain_rudder | síla tlumení yaw rate | 1.0 | 0.0 | 3.0 | – |
| has_ailerons | model má ailerony (v2.4) | Ano | – | – | bool |
| gain_roll_to_rudder | P člen – část roll korekce přimíchaná do rudder, jen když has_ailerons=Ne (v2.4) | 0.0 | 0.0 | 2.0 | – |

Bez aileronů (`has_ailerons=Ne`) se roll korekce neposílá na
neexistující aileronL/R, ale volitelně (`gain_roll_to_rudder`) se
přimíchá do rudder – využívá dihedrální efekt typický pro tuhle
konfiguraci draku (rudder sám vyvolá náklon). Výchozí 0 = beze změny
chování, dokud si to uživatel nezapne.

CH8 (nouzová plná stabilizace) dočasně nastaví Gain_elevator,
Gain_aileron i Gain_rudder na jejich nakonfigurované maximum – nemá
vlastní samostatný parametr.

## Výškový strop – měkký limit – viz [algorithm.md](algorithm.md)

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| max_altitude | maximální výška od startu | 200 | 0 | 600 | m |
| Kalt | P zesílení měkkého stropu | 0.5 | 0.1 | 2.0 | – |

## Výškový strop – razantní sestup

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| ALT_LIMIT_CLIMB_THRESHOLD | práh stoupavé rychlosti pro spuštění | 5 | 1 | 15 | m/s |
| ALT_LIMIT_TIME_BUDGET | cílový čas na dostání se pod strop | 10 | 5 | 30 | s |
| Kp_descent | rychlost adaptace úhlu klesání | 0.3 | 0.05 | 1.0 | – |
| RUDDER_ALT_LIMIT | výchylka rudder pro ~40 m průměr kruhu | 60 | 20 | 100 | % |
| ALT_LIMIT_HYSTERESIS | pásmo proti oscilaci při návratu řízení | 5 | 1 | 20 | m |

Max. úhel klesání je pevně 45° (bezpečnostní strop, needitovatelné).

## Failsafe – ztráta spojení

| Parametr | Popis | Výchozí | Min | Max | Jednotka |
|---|---|---|---|---|---|
| FAILSAFE_PITCH_TARGET | cílový nose-down úhel při klouzavém sestupu | -3 | -15 | 0 | ° |
| RUDDER_FAILSAFE | výchylka rudder pro kroužení | 20 | 5 | 20 | % |
| FAILSAFE_THROTTLE_CAP | strop throttle prvních N sekund | 40 | 0 | 60 | % |
| FAILSAFE_THROTTLE_TIMEOUT | po jaké době se throttle vypne úplně | 10 | 3 | 30 | s |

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
