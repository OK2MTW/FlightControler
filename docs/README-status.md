---
title: Stav prototypu
status: prototyp v2 - GY-86 senzor, CRSF/SBUS vstup, zkompilováno, needit na reálném HW
---

# Stav prototypu

**v2** nahrazuje samostatný SPI MPU-6500 + I2C BMP280 jediným I2C
modulem **GY-86** (MPU-6050 + HMC5883L + MS5611), přidává přepínatelný
vstupní protokol **CRSF/SBUS** a zvyšuje RT smyčku na **500 Hz**. Podle
[pinout.md](pinout.md), [functional-spec.md](functional-spec.md),
[algorithm.md](algorithm.md) a [parameters.md](parameters.md).
Zdrojový kód: [firmware/](../firmware/). Kompiluje čistě
(`arduino-cli compile`, ESP32-C3, viz [build.md](build.md)):
1 101 375 B (84 %) flash, 39 712 B (12 %) RAM.

**Nebylo (a nemohlo být) odzkoušeno na reálném hardware** - žádný modul
nebyl k dispozici. Před prvním letem je nutná fyzická kontrola dle
sekce "Co ověřit před letem" níže - u v2 přibylo víc položek než u v1,
protože GY-86 driver je napsaný "na papíře" bez možnosti reálného testu.

## v2.1 - hardware bring-up (aktualizace)

Deska byla fyzicky identifikována jako **Waveshare ESP32-C3-Zero**
(viz aktualizovaný [pinout.md](pinout.md), ověřeno oficiální dokumentací
docs.waveshare.com/ESP32-C3-Zero). Firmware se úspěšně kompiluje a
nahrává (arduino-cli/esptool) na tento typ modulu - **nahrávání
vyžaduje ruční podržení BOOT tlačítka před připojením USB**, deska
nemá auto-reset obvod (žádný USB-UART bridge chip).

Při bring-up testu (bez GY-86, bez přijímače, jen holý modul) se
opravily dvě reálné chyby nalezené na hardwaru:
- Task watchdog byl registrován příliš brzy (před inicializací senzorů),
  což při chybějícím/neodpovídajícím GY-86 (I2C timeouty) mohlo vést
  k boot-loopu ještě před rozběhnutím web/WiFi tasku. Watchdog se teď
  registruje až těsně před hlavní smyčku.
- Onboard LED je WS2812 RGB na GPIO10 (potvrzeno oficiální dokumentací),
  ne obyčejná GPIO LED - firmware teď používá Adafruit_NeoPixel.

Přidána **stavová LED** (barva/blikání dle stavu stabilizátoru, viz
functional-spec.md) a **web UI vylepšení**: navigace mezi záložkami
šipkami místo tažení, nová záložka "Orientace" s živou 3D vizualizací
natočení senzoru (SVG rekonstrukce desky dle fotky, CSS 3D transform
dle roll/pitch, podmíněno platnou akcelerometrickou kalibrací).

## Co je implementováno (v2 novinky tučně)

- **CRSF** (`crsf.h/.cpp`): parser, (de)packování 16 kanálů, CRC8,
  detekce packet rate
- **SBUS** (`sbus.h/.cpp`): **nový** paralelní vstupní protokol,
  přepínatelný ve web UI, sdílí bit-packing s CRSF (stejné kódování)
- **I2C bus wrapper** (`i2c_bus.h/.cpp`): **nový** - timeout na každou
  transakci + bit-bang auto-recovery při opakovaných chybách (EMI u
  motoru), viz algorithm.md
- **MPU-6050** (`mpu6050.h/.cpp`): **nový** I2C driver (nahrazuje SPI
  MPU-6500), DLPF 42Hz, I2C bypass pro HMC5883L, čte se každý cyklus (500Hz)
- **HMC5883L** (`hmc5883l.h/.cpp`): **nový**, kompas přes bypass mód,
  ~15Hz, jen informativní telemetrie (heading), nepoužívá se v regulaci
- **MS5611** (`ms5611.h/.cpp` + `baro.h/.cpp`): **nový** (nahrazuje
  BMP280), neblokující stavový automat pro OSR4096 konverzi, ~50Hz
- **Forward + úprava kanálů** (`firmware.ino`, `stabilizer.h/.cpp`):
  čtení od přijímače (CRSF/SBUS) → úprava 4 signálů → CRSF na Matek převodník
- **AHRS** (`ahrs.h/.cpp`): komplementární filtr roll/pitch (beze
  změny) + **nová** tilt-kompenzovaná heading kalkulace z HMC5883L
- **Stabilizace, Failsafe, Výškový strop, Selfcheck, Accel kalibrace,
  Nastavení/NVS, Web UI, Telemetrie** - viz v1 popis níže, logika beze
  změny, jen zdroj senzorových dat a **input_protocol** přepínač nově
  v nastavení

## Bezpečnostní opatření v kódu

- **Dva FreeRTOS tasky** s odlišnou prioritou (RT smyčka=5, web/WiFi=1)
  - web/WiFi task nemůže zpozdit RT smyčku (preemptivní plánování).
- **RT smyčka nikdy neblokuje**: žádné `delay()` v běžném běhu, mutexy
  mezi tasky výhradně neblokující v RT tasku (`xSemaphoreTake(...,0)`).
- **I2C nikdy neblokuje na neurčito**: `Wire.setTimeOut(30)` + MS5611
  je implementován jako stavový automat rozprostřený přes cykly (žádné
  čekání na 9ms konverzi uvnitř jednoho volání) + auto-recovery po
  5 po sobě jdoucích chybách (viz `i2c_bus.cpp`).
- **Task watchdog** (300 ms = 150× perioda smyčky při 500Hz) - reset
  modulu, pokud by se RT task přesto zasekl.
- **Bezpečná strana selhání**: chybějící/poškozená kalibrace → failsafe
  i výškový strop neaktivní. Chybějící IMU/baro/mag data → poslední
  známý stav se nemění, neprodukují se nesmyslné hodnoty. Heading bez
  platného vzorku (`headingValid=false`) se nikde nepoužívá k řízení.
- **Endpoint clamping** všech 4 stabilizovaných kanálů beze změny.
- SBUS `failsafe`/`frame_lost` flagy (pokud je přijímač sám hlásí) se
  promítají přímo do `linkOk`, nečeká se jen na timeout.

## Co ověřit před prvním letem (nelze otestovat bez HW) - v2

- **MS5611 kompenzační vzorec** (`ms5611.cpp`) - implementován ručně dle
  datasheetu (1. řád, bez nízkoteplotní korekce), nebyl testován na
  reálných PROM kalibračních datech konkrétního kusu. Ověřit, že
  vypočtená výška/teplota dává smysl (např. porovnat s jiným výškoměrem).
- **Adresa MS5611** (0x77 výchozí, 0x76 fallback dle CSB pinu na desce)
  a **adresa/ID HMC5883L** (0x1E, ID registr 0x48) - ověřit na
  konkrétním kusu GY-86.
- **I2C bypass mód** - pokud HMC5883L nejde po startu přečíst
  (`magOk=false` ve `/api/telemetry`), zkontrolovat zapojení a že
  BYPASS_EN skutečně funguje na konkrétní revizi MPU-6050 čipu.
- **Orientace os** (roll/pitch/yaw konvence v `ahrs.h`, viz i v1) -
  nově navíc i orientace/znaménko HMC5883L pro heading výpočet.
- **DLPF 42Hz dostatečný proti vibracím** při 100% PWM na vzletu -
  pokud ne, přepnout na DLPF_CFG=4 (20Hz) v `mpu6050.cpp`.
- **SBUS invertovaný signál** přes `invert=true` v `Serial0.begin()` -
  ověřit na konkrétním SBUS přijímači, že to funguje bez externího
  invertoru (mělo by, ESP32 to podporuje v HW UART periferii).
- **I2C bus recovery rutina** (`i2cBusRecover()`) - logika je
  standardní bit-bang postup, ale nebyla vyzkoušena na skutečně
  zaseknuté sběrnici; sledovat `i2cHealthy` v `/api/telemetry` při
  testech blízko běžícího motoru.
- Zbytek z v1 (viz historie): reálné časování 500Hz smyčky, formát
  CRSF Barometric Altitude telemetrie, pípání přes throttle→ESC,
  dosažitelnost ~40m kruhu při sestupu.

## Rozhodnutí, která jsem udělal bez výslovného zadání (v2)

- **12B čtení MPU-6050** (accel+gyro, bez teploty) jsem implementoval
  jako **dvě oddělené** I2C transakce (6B z 0x3B, 6B z 0x43) přesně
  dle zadání, i když technicky jedna souvislá 14B transakce s
  zahozením 2B teploty by měla o něco menší I2C overhead (méně
  START/STOP cyklů). Pokud by na reálném HW vadilo časování, zvážit
  přechod na jednu 14B transakci.
- **HMC5883L heading** se počítá a posílá jako telemetrie, ale
  **nezasahuje do regulace rudder** (ta zůstává rate-damping) - chybí
  hard/soft-iron kalibrace kompasu, což nebylo v zadání. Dejte vědět,
  pokud chcete heading-hold jako další krok.
- **input_protocol** se dá přepnout za běhu ve web UI (okamžitě
  reinicializuje UART), nevyžaduje restart zařízení.

## Historie v1 (SPI MPU-6500 + BMP280) - chyby nalezené při vlastní kontrole

Pro transparentnost - záznam skutečných chyb nalezených a opravených
v původní v1 verzi před jejím předáním (viz git historie/předchozí
zprávy, kód už je nahrazen):

1. `crsf.cpp` - `memcpy` na překrývající se rozsahy v parseru (mělo být
   `memmove`).
2. `failsafe.cpp` - stavy po deaktivaci failsafe nevracely na 0.
3. `stabilizer.cpp` - D člen pro aileron byl mrtvý kód (násobení nulou).
4. Chybějící nulování driftu gyroskopu v selfcheck REFERENCE fázi.
5. Stabilizace neblokovaná během 6-bodové kalibrace akcelerometru.
6. Watchdog timeout zbytečně 1s → zkráceno na 300ms.

Tato v2 verze kompilovala čistě na první pokus (žádné opravné iterace
kompilace), ale to neznamená bezchybnost - jen že syntakticky/typově
sedí; logické chyby může odhalit jen reálný test.
