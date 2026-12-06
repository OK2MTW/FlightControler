# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-06 (2. session). Poslední commit před handoffem:
`7927586`. **Pozor: kód z této session je necommitnutý** (viz níže).

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```
Přečti si CLAUDE.md a docs/HANDOFF.md.
Minule jsme v simulátoru přestavěli web UI (sbalovací bloky, nové názvy
záložek, slidery s editovatelným číslem) a předělali 6-bodovou kalibraci
akcelerometru (obrázky letadla, kontrola měření a výsledku ve FW). Kód je
necommitnutý - nejdřív mi ukaž git status a zeptej se, jestli commitnout.
Pak pokračujeme: připrav mě na test na HW (nahrání FW, co ověřit
u kalibrace akcelerometru) a dál ladíme vzhled web UI v simulátoru.
```

## Stav projektu (stručně)

- **Běží na stole** (bez letu):
  - modul a senzory;
  - výstup na Matek;
  - HTTPS web UI na `https://192.168.4.1`;
  - aplikace v telefonu (PWA, offline start);
  - OTA ze souboru i z GitHubu.
  - Podrobně viz [README-status.md](README-status.md).
- **Telemetrie do vysílače** je hotová ve FW, ale neověřená s vysílačem.
- **Simulátor web UI** je hotový ([websim.md](websim.md)). Nově sám
  načte změněný `tools/websim/mock.mjs` (není třeba restart).
- **Web UI přestavěné** (zatím jen v simulátoru, ne v modulu):
  - název „Flight Controler“; záložky Stav, Konfigurace (dřív Kanály),
    Monitor, Stabilizace (dřív Gainy), Řízení výšky (dřív Výška),
    Failsafe, Kalibrace, Orientace, Test serv, FC Info (dřív FW update);
    ID stránek (`#/channels`, `#/gains`, `#/altlimit`, `#/ota`) zůstala;
  - sbalovací bloky (`.card.fold`), na každé stránce rozbalený jen jeden;
  - slidery: popisek nad, stejná délka, vpravo editovatelné číslo
    (`sliderRow`, `onSlide`, `onSlideNum`);
  - Stav: Live stav jen 7 údajů, WiFi přepínačem;
  - měření baterie přesunuto do Konfigurace, orientace magnetometru do
    záložky Orientace.
- **Kalibrace akcelerometru předělaná** (FW + UI, ověřeno jen
  v simulátoru a výpočet na simulovaných datech):
  - průvodce řídí FW (`firmware/accel_cal.cpp`), UI ukazuje obrázky
    letadla v 6 polohách a živou kontrolu polohy;
  - kontrola každého měření a výsledku (fit elipsoidu), špatná kalibrace
    se neuloží; detail v [functional-spec.md](functional-spec.md);
  - opravena chyba: po kalibraci zůstala stabilizace vypnutá do restartu.
- **Měřeno na HW:**
  - halda ~137 kB v klidu, OTA běží při ~32 kB;
  - flash 61 % (~780 kB volno);
  - telemetrie 17 vlastních rámců/s bez zahazování.

## Na čem se pracuje / další krok

1. **Necommitnutý kód** (uživatel výsledek schválil, commit zatím
   nepotvrdil): `firmware/accel_cal.*`, `firmware.ino`, `shared_state.h`,
   `webui.cpp`, `web/index.html`, `web_assets.h`, `tools/websim/*`.
   Untracked `docs/img/` = zkušební snímky ze simulátoru; rozhodnout, zda
   je mazat, nebo nechat pro manuál.
2. **Test na HW**: nahrát FW (`build.ps1 -Upload -Port COM5` nebo OTA)
   a ověřit:
   - kalibrace akcelerometru s modelem: živá kontrola polohy, odmítnutí
     pohybu / neotočení / náklonu, poctivá kalibrace projde (meze:
     offset ±0,25 g, měřítko 0,85–1,15 – kdyby odmítal dobré, uvolnit);
   - po kalibraci stabilizace funguje bez restartu;
   - nové UI na A55 (sbalování, slidery, přepínač WiFi).
3. **Ladění vzhledu web UI v simulátoru** pokračuje. Zbývá:
   - sticky lišta má pevné `top:64px` (při zalomení hlavičky překryv);
   - web UI nemá `@media` breakpointy.
4. Snímky pro manuál/wiki (`tools\websim.ps1 -Shots`) až po odladění.

## Otevřené body (čekají na uživatele / HW)

- Commit kódu z této session (viz výše).
- Test telemetrie s vysílačem (EdgeTX → Telemetrie → Objevit senzory).
- Matek hlásí ~5,5 V, nejspíš napájení z BEC. Ověřit zapojení VBAT
  Mateku.
- Neověřené automatické vypnutí WiFi po 5 min nečinnosti.
- Záloha `certs/private/ca.key` (uživatel). Certifikát serveru platí do
  9. 3. 2029.
- Otázky k UI, nerozhodnuté:
  - přejmenovat i `<title>` a název PWA na „Flight Controler“? (zatím
    jen horní lišta);
  - blok Výstup ESC stále nabízí DShot300/600, ačkoli pravidlo je jen
    PWM – odebrat?
- Vědomá rizika:
  - privátní klíč serveru je fakticky veřejný (je v .bin ve veřejném
    repu);
  - heslo WiFi `stabilizer123` je stejné pro všechny moduly.

## Odloženo – nevyvíjet bez pokynu

- **UI ve vysílači** (EdgeTX, TX16S bez dotyku a Pocket 128×64, včetně
  selfcheck) je hotové jako spec v [vysilac-ui-spec.md](vysilac-ui-spec.md).
  Před začátkem zjistit verze EdgeTX/ELRS u uživatele.
- **Konfigurace Mateku** z web UI i z vysílače.
- **10kanálový Matek**: projekt na něj není připravený.
- **Obecný mixer pro víceservové modely**: samostatný budoucí projekt
  ([future-multiservo-mixer-project.md](future-multiservo-mixer-project.md)).

## Historie sessions (nejnovější nahoře)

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
