# FlightControler – vlastní stabilizátor letu pro RC letadla

**Stabilizátor letu pro RC letadla z levných běžně dostupných modulů,
napsaný vibecodingem.** Modul ESP32-C3 se senzorem GY-86 se vloží mezi
RC přijímač a serva. Drží letadlo ve vodorovné poloze, při ztrátě
signálu ho bezpečně sníží k zemi a hlídá maximální výšku. Nastavuje se
z mobilu přes WiFi.

> *English:* A DIY flight stabilizer for RC airplanes built from cheap
> off-the-shelf modules (ESP32-C3 + GY-86) and written with AI-assisted
> "vibecoding". It levels the plane, handles failsafe and an altitude
> limit, and is configured from a phone over WiFi. Documentation is in
> Czech. Licensed under GPL-3.0-or-later (code) and CC BY-SA 4.0 (docs).

| Stav modulu | Nastavení stabilizace | Kalibrace s průvodcem |
|---|---|---|
| <img src="wiki/img/stav.png" alt="Stav" width="260"> | <img src="wiki/img/stabilizace-neulozeno.png" alt="Stabilizace" width="260"> | <img src="wiki/img/kalibrace-accel-krok3.png" alt="Kalibrace" width="260"> |

## Proč tenhle projekt vznikl

Stabilizační přijímače a letové řídicí jednotky se dají koupit. Tenhle
projekt chtěl zjistit něco jiného: **jestli dnes stačí mít nápad
a nebát se ho zkusit.**

Na stole leží malý levný modul s WiFi, senzorová destička z e-shopu
a přijímač, který už v modelu stejně je. Kód nevznikl postaru řádek po
řádku. Vznikl v rozhovoru s AI (Claude Code): co má stabilizátor dělat,
jak se má chovat při ztrátě signálu, co je na stole špatně. AI navrhla
a napsala kód, autor ho zkoušel na skutečném hardwaru, hlásil, co
nefunguje, a společně to dotáhli. Výsledek má webové rozhraní s HTTPS,
aplikaci do telefonu, aktualizace firmware z GitHubu přes WiFi a
simulátor rozhraní na PC.

Nejde o to, že AI udělá všechno sama. Nápady, rozhodnutí, testování
a zodpovědnost za to, co poletí, zůstávají na člověku. Ale bariéra
„na tohle nemám znalosti“ je dnes mnohem nižší než dřív. Když máte
nápad, zkuste ho.

## Co umí

- **Stabilizace** křidélek, výškovky a směrovky (úhlová stabilizace
  roll/pitch, tlumení vybočení). Síla v procentech, pod každým
  posuvníkem je fyzikální význam („plná výchylka při 37,5°“).
- **Režimy z vysílače:** Vypnuto / Vyrovnání / Vyrovnání + směr
  (3polohový přepínač), Záchrana – nejtvrdší stabilizace (např.
  z vývrtky).
- **Failsafe** při ztrátě signálu: stáhne plyn a klouzavým sestupem
  v kruzích sníží model k zemi.
- **Výškový strop** (geofence): nepustí model nad nastavenou výšku, při
  silném stoupavém proudu vypne motor a sestoupí.
- **Telemetrie do vysílače** (CRSF/ELRS): náklon, kurz, výška, baterie,
  režim. Pro RadioMaster Pocket je telemetrický Lua skript se stavem
  modulu ([transmitter/](transmitter/SCRIPTS/TELEMETRY/fcstat.lua),
  [návod](https://github.com/OK2MTW/FlightControler/wiki/Displej-ve-vysilaci),
  otestováno s EdgeTX 2.10.5).
- **Vstup CRSF (ELRS) nebo SBUS**, výstup přes Matek CRSF→PWM převodník
  nebo přímé PWM na serva.
- **Web UI z mobilu** na vlastní WiFi modulu (HTTPS), instalovatelné
  jako aplikace. Kalibrace s průvodcem, test serv, živý monitor kanálů,
  3D zobrazení orientace.
- **Aktualizace firmware přes WiFi:** aplikace sama stáhne novou verzi
  z GitHubu a nahraje ji do modulu.

## Stav projektu – čtěte před letem

**Zatím nelétalo.** Všechno běží na stole se skutečným hardwarem
(modul, senzory, Matek převodník, ESC, telefon), ale letový test ještě
neproběhl. Stabilizace, failsafe ani výškový strop nejsou ověřené ve
vzduchu. Co je ověřené a co ne, popisuje
[docs/README-status.md](docs/README-status.md).

**Stavba a provoz jsou výhradně na vlastní riziko.** Software se
poskytuje tak, jak je, bez jakékoli záruky (viz body 15 a 16 licence
GPL). Autor nenese odpovědnost za škody na modelu, majetku ani zdraví
vzniklé jeho použitím. Za bezpečný let odpovídá vždy pilot. Dodržujte
pravidla pro provoz bezpilotních letadel ve své zemi.

## Hardware

| Díl | Poznámka |
|---|---|
| Waveshare ESP32-C3-Zero | mozek, WiFi, USB-C |
| GY-86 | MPU-6050 (gyro + akcelerometr), HMC5883L (kompas), MS5611 (barometr) |
| RC přijímač ELRS (CRSF) nebo SBUS | autor používá Happymodel EP1 (ELRS 2,4 GHz); CRSF umí i telemetrii zpět |
| Matek CRSF-PWM-6 | převodník na serva; nebo serva přímo na piny modulu (PWM) |

<img src="https://docs.waveshare.com/assets/images/ESP32-C3-Zero-1db1b760eb92cc4cd09a0cb796a246e9.webp" alt="Waveshare ESP32-C3-Zero" height="160"> <img src="https://cdn.elecbee.com/image/catalog/Sensor-and-Detector-Module/GY-86-10DOF-MS5611-HMC5883L-MPU6050-Module-MWC-Flight-Control-Sensor-Module-1172532-descriptionImage2.jpeg" alt="GY-86" height="160"> <img src="https://www.myfpvstore.com/wp-content/uploads/2021/12/ep1_rx-connected.jpg" alt="Happymodel EP1" height="160"> <img src="https://www.mateksys.com/wp-content/uploads/2021/09/CRSF-PWM-6_2.jpg" alt="Matek CRSF-PWM-6" height="160">

*Foto: © Waveshare ([zdroj](https://docs.waveshare.com/ESP32-C3-Zero)),
© Elecbee ([zdroj](https://www.elecbee.com/ko/product-detail/gy-86-10dof-ms5611-hmc5883l-mpu6050-module-mwc-flight-control-sensor-module_25487)),
© MyFPV Store ([zdroj](https://www.myfpvstore.com/radios/happymodel-expresslrs-nano-2-4ghz-ep1-rx)),
© Matek Systems ([zdroj](https://www.mateksys.com/?portfolio=crsf-pwm)),
zobrazeno přímo z webů výrobců a obchodů.*

<img src="wiki/img/zapojeni.png" alt="Schéma zapojení" width="800">

Zapojení: [wiki – Hardware a zapojení](https://github.com/OK2MTW/FlightControler/wiki/Hardware-a-zapojeni),
varianta [bez Mateku](https://github.com/OK2MTW/FlightControler/wiki/Zapojeni-bez-Mateku) (netestováno)
a [docs/pinout.md](docs/pinout.md).

## Jak začít

Návody s obrázky jsou ve **[wiki projektu](https://github.com/OK2MTW/FlightControler/wiki)**:

1. [Hardware a zapojení](https://github.com/OK2MTW/FlightControler/wiki/Hardware-a-zapojeni)
2. [První spuštění](https://github.com/OK2MTW/FlightControler/wiki/Prvni-spusteni) – nahrání FW, WiFi, certifikát, aplikace
3. [Přehled aplikace](https://github.com/OK2MTW/FlightControler/wiki/Prehled-aplikace)
4. [Kalibrace](https://github.com/OK2MTW/FlightControler/wiki/Kalibrace)
5. [Stabilizace a režimy](https://github.com/OK2MTW/FlightControler/wiki/Stabilizace-a-rezimy)
6. [Před prvním letem](https://github.com/OK2MTW/FlightControler/wiki/Pred-prvnim-letem)

Hotový firmware: [OK2MTW/FlightControler-firmware](https://github.com/OK2MTW/FlightControler-firmware).

### Sestavení ze zdrojáků (Windows)

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1   # jednou: arduino-cli, ESP32 core, knihovny
powershell -ExecutionPolicy Bypass -File .\tools\gen_certs.ps1   # jednou: vlastní certifikát pro HTTPS
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1   # kompilace
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5   # nahrání přes USB
powershell -ExecutionPolicy Bypass -File .\tools\websim.ps1  # simulátor web UI na PC (bez hardwaru)
```

Podrobně: [wiki – Vlastní build a vývoj](https://github.com/OK2MTW/FlightControler/wiki/Vlastni-build-a-vyvoj).

## Dokumentace v repozitáři

- [docs/README-status.md](docs/README-status.md) – co je ověřeno, rozhodnutí, historie
- [docs/functional-spec.md](docs/functional-spec.md) – funkční specifikace
- [docs/algorithm.md](docs/algorithm.md), [docs/parameters.md](docs/parameters.md) – regulace a parametry
- [docs/pinout.md](docs/pinout.md) – zapojení
- [docs/build.md](docs/build.md) – kompilace, nahrání, vydání
- [docs/https-certifikat.md](docs/https-certifikat.md) – HTTPS a certifikát
- [docs/websim.md](docs/websim.md) – simulátor web UI na PC
- [wiki/](wiki/) – zdroj stránek wiki a snímky obrazovky

## Licence

Projekt je otevřený pro inspiraci, učení, úpravy i vlastní stavbu.
Kdo na něm staví, musí svou práci zase zveřejnit.

- **Kód** – [GNU GPL v3 nebo novější](LICENSE) (GPL-3.0-or-later),
  stejně jako ExpressLRS, INAV nebo ArduPilot. Můžete ho používat,
  upravovat, šířit i prodávat. Kdo ale šíří firmware nebo zařízení
  s ním (i upravené), musí předat i **celé zdrojové kódy pod stejnou
  licencí**. Bez záruky a bez odpovědnosti autora.
- **Dokumentace, wiki a snímky obrazovky** – [CC BY-SA 4.0](LICENSE-docs.txt):
  sdílet a upravovat s uvedením autora, pod stejnou licencí.
- **Cizí knihovny** (Arduino core pro ESP32, ESP-IDF, ArduinoJson,
  Adafruit NeoPixel, DShotRMT …) mají své vlastní licence, které mají
  přednost. Seznam: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- **Fotografie modulů** jsou majetkem výrobců a obchodů (Waveshare,
  Matek, Elecbee, MyFPV Store, ExpressLRS), zobrazují se přímo z jejich webů a licence projektu se na ně
  nevztahuje.

---

Copyright © 2026 OK2MTW · vytvořeno s pomocí [Claude Code](https://claude.com/claude-code)
