# FlightControler – pokyny pro Claude Code

Stabilizátor pro RC letadla: ESP32-C3 (Waveshare ESP32-C3-Zero) + GY-86,
vložený mezi ELRS/CRSF nebo SBUS přijímač a Matek CRSF-PWM-6 (nebo přímé
PWM). Firmware Arduino (esp32 core 3.3.11), web UI přes HTTPS na vlastní
WiFi modulu, aplikace do telefonu (PWA), FW z GitHubu.

## Navázání na předchozí práci

**Na začátku každé session si přečti [docs/HANDOFF.md](docs/HANDOFF.md).**
Je v něm aktuální stav, rozpracované a otevřené úkoly a co se dělalo
naposledy. Na konci session (nebo když je kontext velký) ho aktualizuj
příkazem `/predani`.

## Jak pracovat s uživatelem

- **Komunikuj česky.** Kód a komentáře jsou česky nebo anglicky jako
  dosud, commit zprávy česky bez diakritiky.
- Uživatel testuje sám na HW. PC má jen jednu WiFi: když je na WiFi
  modulu, Claude nemá internet. Ladění na HW proto jde přes USB sériový
  výpis (`[diag]` řádek, COM5) a uživatel testuje na telefonu.
- Pro ladění vzhledu web UI bez HW je **simulátor**
  (`tools\websim.ps1`, viz [docs/websim.md](docs/websim.md)).
- **FW nenahrávej přes USB sám** (`build.ps1 -Upload`), jen na výslovný
  pokyn. Novou verzi vydej na GitHub (`release.ps1`) a uživatel ji
  testuje aktualizací z GitHubu.
- **Hotový build FW = aktuální stav na GitHubu:** bez ptaní commit,
  push, `release.ps1` a zveřejnění wiki (verze podle rozsahu změny,
  přejmenování = oprava). Vysvětluj to uživateli srozumitelně, bez
  žargonu.
- Popis chování z testu na HW bývá potvrzení, že to funguje, ne
  hlášení chyby. Když není jasné, že něco vadí, zeptej se.
- Skript do vysílače je v `transmitter/SCRIPTS/TELEMETRY/fcstat.lua`.
  SD karta vysílače se hlásí jako disk `D:`, při nahrání smaž
  i starý `.luac`. Lua pro vysílač piš se skillem `edgetx-lua`.
- **Test na HW podle protokolu:** k nové verzi FW připrav interaktivní
  artifact (postup, co má být vidět, připravené odpovědi + vlastní
  poznámka, tlačítko Kopírovat výsledky); uživatel vloží výsledky do
  chatu.
- **Vzhled web UI** se plošně neladí (UI je funkční); upravuje se hned
  na konkrétní komentář uživatele.
- **Nevyvíjej, co uživatel odložil**, dokud k tomu nedá pokyn. Seznam je
  v HANDOFF.md, sekce „Odloženo“.
- Ověřuj tvrzení o cizích systémech (ELRS, EdgeTX, Matek) ve zdrojích
  nebo dokumentaci, ne z paměti, a uváděj zdroje.

## Build a nahrání

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1                  # kompilace
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5
& .\tools\release.ps1 -Notes "Co je nového"   # vydání do veřejného repa (spouštět takto, in-process)
powershell -ExecutionPolicy Bypass -File .\tools\websim.ps1                 # simulátor web UI
```

- FQBN: `esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=no_fs`.
  arduino-cli je lokálně v `tools/`.
- Web UI je `firmware/web/` a `tools/gen_web_assets.ps1` ho přibalí do
  `web_assets.h`. **Každý soubor ve `firmware/web/` skončí ve FW**, proto
  pomocné soubory patří jinam.
- Verze FW je `ETAPA.FUNKCE.OPRAVA` (1.2.3) v souboru `VERSION`.
  Zvedá se při vydání přes `tools\version.ps1 -Bump patch|minor|major`
  (oprava / nová funkce / nová etapa). Build ji zapíše do
  `fw_version.h` (gitignored). Pravidla viz docs/build.md.
- Otevření COM5 (DTR) může modul resetovat.

## Pevná pravidla

- **Bezpečnost:**
  - Hlavní repo `OK2MTW/FlightControler` je od 6. 12. 2026 **veřejné**
    (GPL-3.0-or-later). Vše commitnuté je vidět světu – žádné osobní
    údaje, klíče, hesla ani tokeny, ani v commit zprávách.
  - Do veřejného `OK2MTW/FlightControler-firmware` jdou vydané .bin,
    `latest.json`, `LICENSE` a `THIRD-PARTY-NOTICES.md` přes `release.ps1`.
  - Wiki se upravuje jen ve zdroji `wiki/` a zveřejňuje
    `tools\publish-wiki.ps1` (na pokyn uživatele, jako push).
  - **Nikdy necommituj** `certs/private/`, `*.key`,
    `firmware/server_cert.h`, `firmware/fw_version.h`.
- **Commit, push a publikování:** jen když to uživatel chce. Na jeho
  pokyn je smí Claude provést sám, včetně `release.ps1` (GitHub
  `OK2MTW/*` bere uživatel jako svůj prostor). Commit
  zprávy piš přes soubor (`git commit -F`), protože PS 5.1 rozbíjí
  uvozovky.
- **Nevracet zrušené věci:** jméno `flightcontroler.lan`, captive portal,
  vlastní DNS server. Web UI je jen na `https://192.168.4.1`.
- **Kompas:** jen telemetrie a informace, stabilizace ani rudder ho
  nepoužívají.
- **Motor při ztrátě signálu vždy vypnout**, i za cenu ztráty modelu
  (nesmí letět dál mezi lidi, do zástavby, nad letiště; předpisy).
  Žádný automatický režim nesmí držet ani přidávat plyn. **Záchrana CH8**
  (spojení funguje, pilot ji kdykoli ukončí; od FW 1.3.7, rozhodnuto
  2026-12-08): motor vypnutý, dokud se model srovnává, pak jen plyn
  pilota omezený `rescue_throttle` (výchozí 40 %, 0 = vždy vypnutý).
  Motor pro záchranu bez pilota až s GPS navigací (odloženo).
- **ESC (BLHeli 14):** autorův ESC jede jen PWM. DShot300/600 na GP4
  zůstává ve FW jako netestovaná alternativa pro ESC s DShot (wiki
  „Zapojení bez Mateku“), neodstraňovat.
- **HTTPS:** max. 2 TLS spojení (každé ~45 kB RAM). Před OTA je hlídka na
  30 kB volné haldy.

## Wiki a obrázky

- Snímek obrazovky ve wiki je nejvýš jedna obrazovka telefonu, delší
  obsah jako výřez bloku. Vkládá se `<img src="img/x.png" alt="…"
  width="260">` (obrázek nesmí přesáhnout ~80 % výšky obrazovky).
- Fotky modulů od výrobců/obchodů se jen odkazují (hotlink) s uvedením
  zdroje, do repa se nekopírují. Schémata jsou vlastní kresba
  (`tools/websim/zapojeni.mjs`), ne fotky.
- Vlastní fotky autora (např. `wiki/img/crsf-pwm-6.webp`) se do repa dávají
  ořezané od pozadí, zmenšené (WebP s průhledností) a nahrazují hotlinky.
- Netestované věci se ve wiki výslovně označí „Netestováno“.

## Mapa dokumentace

| Soubor | Obsah |
|---|---|
| [docs/HANDOFF.md](docs/HANDOFF.md) | **stav pro navázání**, úkoly, poslední session |
| [docs/README-status.md](docs/README-status.md) | co je ověřeno na HW, rozhodnutí, historie |
| [docs/functional-spec.md](docs/functional-spec.md) | funkční specifikace (web UI, telemetrie, OTA, failsafe…) |
| [docs/algorithm.md](docs/algorithm.md), [docs/parameters.md](docs/parameters.md) | algoritmy, parametry |
| [docs/pinout.md](docs/pinout.md) | zapojení |
| [docs/build.md](docs/build.md) | build, nahrání, vydání |
| [docs/https-certifikat.md](docs/https-certifikat.md) | vlastní CA, instalace certifikátu |
| [docs/websim.md](docs/websim.md) | simulátor web UI na PC |
| [docs/vysilac-ui-spec.md](docs/vysilac-ui-spec.md) | plán UI ve vysílači (odloženo) |
| [docs/future-multiservo-mixer-project.md](docs/future-multiservo-mixer-project.md) | koncept budoucího samostatného projektu |
| [wiki/](wiki/) | zdroj GitHub wiki (uživatelské návody), snímky `wiki/img/` ze simulátoru (`tools/websim/wiki-shots.mjs`), schémata zapojení `tools/websim/zapojeni.mjs`, zveřejnění `tools/publish-wiki.ps1` |
| `c:\Dev\CRSF-PWM-Stabilizer` | **sesterský projekt**, samostatné veřejné repo [OK2MTW/CRSF-PWM-Stabilizer](https://github.com/OK2MTW/CRSF-PWM-Stabilizer): stabilizátor jen na Mateku (bez ESP32); vše anglicky, Lua en + cs, licence PolyForm NC + CC BY-NC-SA; do tohoto repa z něj nic nepatří |
| [LICENSE](LICENSE), [LICENSE-docs.txt](LICENSE-docs.txt), [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) | licence: kód GPL-3.0-or-later, dokumentace a wiki CC BY-SA 4.0, cizí knihovny (nová knihovna = doplnit sem, musí být slučitelná s GPL-3.0) |
