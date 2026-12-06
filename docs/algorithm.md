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
- **Roll a pitch**: komplementární filtr (případně Mahony bez mag
  korekce) kombinující integraci gyroskopu (rychlá odezva) s
  accel-odvozeným gravitačním vektorem (dlouhodobá reference proti
  driftu) – stejný princip jako INAV/Betaflight IMU fusion pro ANGLE
  mode.
- **Yaw**: HMC5883L se používá **jen jako informativní telemetrie**
  (kurz), nikdy pro regulaci – rozhodnutí uživatele: kompas je citlivý
  na elektrické/magnetické rušení (motor, kabely), stabilizace na něm
  nesmí záviset. Rudder stabilizace je **rate-damping** – tlumení
  nechtěné rotace kolem svislé osy pomocí gyro Z osy, ne heading-hold.
  Odpovídá principu jednoduchých "tail gyro" stabilizátorů. Kompas může
  mít význam leda pro budoucí failsafe funkce (držení kurzu), ne pro
  běžnou stabilizaci.

## I2C sběrnice ke GY-86 - neblokující čtení a auto-recovery

Všechny tři čipy GY-86 sdílí jednu I2C sběrnici (400kHz), blízko
motoru náchylnou na EMI. Návrh:

- **MPU-6050** (0x68): 12 bajtů (accel+gyro, bez teploty) přímým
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

## Mixování podle režimu

| CH7 režim | Aileron/Elevator korekce | Rudder korekce |
|---|---|---|
| Vypnuto | 0 | 0 |
| Plná stabilizace | ano | ano |
| Výška a náklon | ano | 0 (passthrough) |

**CH8 (nouzová stabilizace)**: dočasně Gain 100 % na všech osách
(aileron, elevator, rudder) bez omezení Max. korekcí, přepíše aktuální
CH7 režim po dobu aktivace.

## Failsafe stavový automat

```
NORMAL --(ztráta rámců přijímače [CRSF nebo SBUS] > timeout)--> FAILSAFE_GLIDE
FAILSAFE_GLIDE:
  t=0..10s: throttle = min(posledni_throttle, 40%)
  t>10s:    throttle = 0%
  po celou dobu: pitch_target = -3°  (přes ANGLE regulátor, viz výše)
                 rudder = 20% (jedna strana, kruhový sestup)
FAILSAFE_GLIDE --(obnova CRSF rámců)--> NORMAL
```

`pitch_target` vstupuje do stejné ANGLE rovnice jako běžná stabilizace
elevator (`correction = Gain * (pitch_target - estimated_angle) -
Kd * gyro_rate`), takže -3° znamená skutečný požadovaný úhel klesání,
ne přímý zásah do elevator kanálu.

Timeout detekce ztráty spojení se odvozuje z naměřeného frame rate
přijímače (viz "Adaptace na packet rate přijímače" ve funkční
specifikaci) – typicky několikanásobek očekávaného intervalu mezi
rámci, funguje stejně pro CRSF i SBUS.

Failsafe vyžaduje předchozí selfcheck + kalibraci, jinak neaktivní;
lze zcela vypnout ve web UI.

## Výškový strop (geofence)

Vyžaduje platnou nulovou výškovou referenci ze selfcheck. Běží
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

## Selfcheck / kalibrace stavový automat

```
IDLE --(CH9=+100 & throttle=-100)--> REFERENCE (5s)
  průměruje se roll/pitch/gyro-zero a baro nulová výška
REFERENCE --(timeout 5s)--> BEEP_SHORT (3x DShot BEACON na GP4, throttle stále -100)
BEEP_SHORT --> ENDPOINTS (10s)
  zaznamenávají se min/max všech kanálů kromě throttle
ENDPOINTS --(timeout 10s)--> BEEP_LONG (5s pípnutí přes throttle→ESC)
BEEP_LONG --> uložení do NVS --> IDLE
```

6-bodová kalibrace akcelerometru běží jako samostatný, ručně spouštěný
průvodce ve web UI (mimo tento selfcheck automat).

## Reference k open-source projektům

- **INAV** (`src/main/flight/imu.c`, `src/main/flight/pid.c`) – IMU
  fusion a ANGLE mode PID struktura, ze které vychází regulace
  aileron/elevator výše.
- **ArduPilot** – koncept failsafe chování při ztrátě RC spojení
  (zjednodušeno zde na fixní kruhový klouzavý sestup bez GPS/nav,
  místo plného RTH).
