---
title: Stav prototypu
status: v2.5 - běží na reálném HW na stole (bez letu); HTTPS web UI, aplikace v telefonu, FW z GitHubu
---

# Stav prototypu

## Aktuální stav (8. 12. 2026, FW 1.3.5)

Modul **Waveshare ESP32-C3-Zero + GY-86** běží na stole s Matek
CRSF→PWM převodníkem a ESC (BLHeli 14, jen PWM). S vysílačem
(RadioMaster Pocket, ELRS) na stole ano, za letu zatím ne. Zdrojový kód je od 6. 12. 2026
veřejný ([OK2MTW/FlightControler](https://github.com/OK2MTW/FlightControler),
GPL-3.0-or-later, návody ve [wiki](https://github.com/OK2MTW/FlightControler/wiki)),
vydané FW ve veřejném
[OK2MTW/FlightControler-firmware](https://github.com/OK2MTW/FlightControler-firmware).

Flash 61 % (~1,24 MB z 1,98 MB OTA oddílu, zbývá ~790 kB), volná RAM
~137 kB v klidu – viz [build.md](build.md#známý-stav-6-12-2026).

### Ověřeno na HW

- Senzory GY-86 (MPU-6050, HMC5883L, MS5611) se inicializují a čtou.
- Výstup na Matek převodník (CRSF), Matek odpovídá telemetrií (0x08 baterie).
- **Web UI přes HTTPS** s vlastní CA – Android (Samsung Galaxy A55)
  i Windows bez varování, PC i mobil současně
  ([https-certifikat.md](https-certifikat.md)).
- **Aktualizace FW přes WiFi** – ze souboru i staženou z GitHubu
  (oddíl se přepne, verze v záhlaví), z mobilu i z PC.
- **Aplikace v telefonu (PWA)** – instalace (s vypnutými mobilními
  daty), spuštění bez modulu, automatické připojení po návratu na WiFi
  modulu, stažení FW z GitHubu a nahrání do modulu.
- Měření baterie z Mateku i z GP0 zobrazené vedle sebe.
- FW 1.0.0 (nové UI, kalibrace akcelerometru s modelem) – test na stole
  dopadl dobře.
- FW 1.3.x (7. 12. 2026, na stole s vysílačem):
  - ARM/DISARM přepínačem CH5, kalibrace gimbalů včetně neutrálů
    (od 1.3.2 bez samostatného ukládání středů);
  - ztráta signálu: motor vypnutý, stabilizace zapnutá a serva reagují
    i při režimu Vypnuto (chování podle návrhu);
  - aktualizace z GitHubu přes aplikaci (1.3.3 → 1.3.4);
  - vypnutí proudového senzoru Mateku (1.3.2), Matek hlásí skutečné
    napětí baterie (11,7 V z 3S), automatické vypnutí WiFi po 5 min;
  - telemetrie ve vysílači a skript `fcstat.lua` na RadioMaster Pocket
    (EdgeTX 2.10.5 i 2.12.6): stav ARM/DISARM, režim z FM podle mapování CH7
    v modulu, baterie, RSSI, LQ; s ELRS *Telem Ratio* 1:16 se změna
    ukáže do 1 s (se *Std* ~2 s).

### Připraveno, zatím neověřeno

- **Telemetrie do vysílače** (FM ověřena, viz výše) – vše, co modul měří (orientace, kurz,
  výška, baterie z GP0, režim) + přeposílání z Mateku bez kolizí
  ([functional-spec.md](functional-spec.md#telemetrie-esp32--přijímač-přímo-přes-gpio21)).
  Ostatní senzory (náklon, výška…) zatím nekontrolovány.
- FW 1.1.0 (gainy v procentech, max. korekce) a FW 1.2.0 (stabilizace
  vždy při ztrátě signálu, failsafe jako řízený sestup, detekce
  dosednutí ve stínovém režimu) – vydány na GitHub, na HW netestovány.
  1.2.0 obsahuje známou chybu: řízený sestup nechá motor až 40 % po
  10 s – opraveno v 1.3.0 (motor vždy vypnout).
- FW 1.3.0 (ARM/DISARM přepínačem CH5, vlastní neutrály v kalibraci
  gimbalů a jejich kontrola v selfchecku, stav v telemetrii FM, minimum
  gainů 10 %, spodní mez 30 % bez signálu, motor ve failsafe vždy
  vypnutý) – na HW ověřeno ARM, gimbaly, ztráta signálu (viz výše).
- FW 1.3.2 kapacita baterie Mateku se senzorem proudu (zbývající %) –
  bez senzoru ověřeno, se senzorem ne.
- **FW 1.3.5 – nové chování režimů** (8. 12. 2026, netestováno):
  Záchrana CH8 ignoruje kniply, motor vypnutý (od 1.3.7 jen do srovnání,
  pak plyn pilota do 40 %) a drží náklon i sklon
  (příď o `rescue_pitch` dolů, od 1.3.6 samostatné nastavení); priorita pilota a plynulý návrat
  náklonu ve Vyrovnání i Vyrovnání + směr; výškovka v nich jen tlumí
  a hlídá mez sklonu; Vyrovnání + směr drží směr z integrace gyra;
  Monitor *Stabilizace živě*. Na HW (1.3.6) zatím ověřeno: nastavení
  se aktualizací nesmazalo, nový blok v aplikaci, motor se při ztrátě
  signálu vypne; 1.3.7 motor v Záchraně (vypnutý při srovnávání, pak
  omezený plyn) na zemi funguje dle očekávání. Viz [algorithm.md](algorithm.md#pilotované-režimy-od-fw-135-netestováno-v-letu).
- **FW 1.4.0 – Auto Trim a nulová výška při ARM** (8. 12. 2026,
  netestováno): CH9 spouští za letu Auto Trim (korekce k neutrálům
  gimbalů, body bez motoru a s motorem, křidélka L/P zvlášť, směrovka
  nakonec), selfcheck jen z aplikace; výška se nuluje po zapnutí a při
  každém ARM (opravuje ~30 m po zapnutí). Viz [algorithm.md](algorithm.md#auto-trim-od-fw-140-netestováno-v-letu).
- Zapojení bez Mateku (přímé PWM, ESC s DShot na GP4) – ve FW je, na HW
  netestováno ([wiki](https://github.com/OK2MTW/FlightControler/wiki/Zapojeni-bez-Mateku)).
- Celá stabilizace, failsafe, výškový strop za letu – viz „Co ověřit
  před prvním letem“ níže.

### Rozhodnutí (prosinec 2026)

- **Kompas jen jako informace** – stabilizace ani rudder ho nepoužívají
  (rušení od motoru/kabelů); po opakovaných chybách čtení se vyřadí.
- **Jen IP adresa 192.168.4.1** – vlastní jméno `flightcontroler.lan`
  a captive portal (automatické otevření stránky po připojení) byly
  vyzkoušeny a zrušeny (nespolehlivé, na Androidu nefungovaly). Wildcard
  DNS navíc zahlcoval modul HTTPS pokusy aplikací telefonu.
- **2 HTTPS spojení** – s jedním si Chrome rušil vlastní spojení.
- **Verze FW `ETAPA.FUNKCE.OPRAVA`** (od 1.0.0, vydáno 6. 12. 2026)
  místo data buildu – soubor `VERSION`, pravidla v
  [build.md](build.md#verze-firmware). Aplikace z telefonu nabízí jen
  novější FW než v modulu (starší se dřív omylem nahrál).
- **Gainy v procentech 0–100 %** (FW 1.1.0, po vzoru FrSky S8R):
  100 % = plná výchylka při 15° odchylky, max. korekce omezuje autoritu
  stabilizace; viz [parameters.md](parameters.md).
- **Ztráta signálu = vždy stabilizace** (FW 1.2.0): kniply na střed,
  plná stabilizace bez ohledu na CH7/CH8, motor vypnut; nejde vypnout.
- **Při záchraně a ztrátě signálu motor vždy vypnout** (rozhodnuto
  8. 12. 2026), i za cenu ztráty modelu – model nesmí s motorem
  pokračovat mezi lidi, do zástavby nebo nad letiště. Motor pro záchranu
  až s GPS navigací (odloženo, GPS přes Matek má jen 1 Hz).
- **Auto Trim místo selfchecku na CH9** (FW 1.4.0, 8. 12. 2026):
  jednorázový běh v jakémkoli režimu, korekce výchozí 0 a maže se
  s kalibrací neutrálů/gimbalů; bod bez motoru je nezbytný, bez bodu
  s motorem platí bod bez motoru. Selfcheck jen z aplikace. Auto Tune
  (po vzoru INAV) zůstává otevřený na další session.
- **Výška od místa ARM** (FW 1.4.0): nula při každém ARM, může být
  záporná (svah); failsafe ani Záchrana výšku nepoužívají.
- **Napájení modulu z pinu 5V Mateku** (střední piny servo konektorů,
  BEC z ESC), ne z plošky 4V5 (malý proud). GY-86 napájený do pinu
  3.3V desky, VCC_IN volný.
- Telefon nemůže být zároveň na WiFi modulu a na internetu (Android
  s WiFi bez internetu posílá provoz přes mobilní data) – FW z GitHubu
  se proto stahuje mimo modul a nahrává až po připojení.

### Otevřené body

- Test telemetrie s vysílačem.
- Matek ukazuje ~5,5 V – nejspíš napájení z BEC, ne pohonná baterie;
  ověřit zapojení VBAT vstupu Mateku.
- Certifikát serveru platí do 9. 3. 2029 – obnovit
  (`gen_certs.ps1 -RenewServer`), záloha `certs/private/ca.key` nutná.
- UI ve vysílači (TX16S + Pocket, selfcheck) – jen návrh, viz
  [vysilac-ui-spec.md](vysilac-ui-spec.md); vývoj až na pokyn.

---

Níže je historie vývoje v2 (prototyp psaný „na papíře“ před prvním
testem na HW) – ponecháno pro dohledatelnost rozhodnutí.

## v2 - původní popis

**v2** nahrazuje samostatný SPI MPU-6500 + I2C BMP280 jediným I2C
modulem **GY-86** (MPU-6050 + HMC5883L + MS5611), přidává přepínatelný
vstupní protokol **CRSF/SBUS** a zvyšuje RT smyčku na **500 Hz**. Podle
[pinout.md](pinout.md), [functional-spec.md](functional-spec.md),
[algorithm.md](algorithm.md) a [parameters.md](parameters.md).

## v2.1 - hardware bring-up (aktualizace)

Deska byla fyzicky identifikována jako **Waveshare ESP32-C3-Zero**
(viz aktualizovaný [pinout.md](pinout.md), ověřeno oficiální dokumentací
docs.waveshare.com/ESP32-C3-Zero). Firmware se úspěšně kompiluje a
nahrává (arduino-cli/esptool) na tento typ modulu. (Původní poznámka
o nutnosti držet BOOT neplatí – vestavěný USB-Serial-JTAG přepne čip
do nahrávacího režimu sám, viz build.md.)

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
  **nezasahuje do regulace rudder** (ta zůstává rate-damping). Potvrzeno
  uživatelem v prosinci 2026: kompas zůstává jen jako informace.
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
