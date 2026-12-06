---
title: UI ve vysílači (EdgeTX) – specifikace
status: návrh, NEIMPLEMENTOVÁNO – vývoj začne až na pokyn uživatele
datum: 2026-12-06
---

# UI ve vysílači – specifikace

Cíl: nastavit a zkontrolovat stabilizátor přímo z vysílače, bez telefonu a
WiFi, a to **na zemi před letem**. Web UI zůstává hlavní a úplné rozhraní;
vysílač dostane jen to, co se na letišti mění nejčastěji, plus selfcheck.

## 1. Cílové vysílače

| | Radiomaster TX16S (původní, ne MKII), verze bez touch | Radiomaster Pocket |
|---|---|---|
| Displej | 4,3" IPS barevný, **480×272** | **128×64** monochromatický LCD s podsvícením (1,6") |
| Dotyk | **ne** – standardní verze je jen „touch ready“, panel se dokupoval | ne |
| Ovládání | rolovací kolečko se stiskem (ENTER), tlačítka SYS, MDL, TELE, PAGE, RTN | rolovací kolečko se stiskem, menu tlačítka podobná TX16S (přesné rozložení ověřit na kusu) |
| MCU | STM32F429 | STM32F4 (ověřit) |
| Firmware | EdgeTX (verzi zjistit) | EdgeTX (verzi zjistit) |
| RF | ELRS 2.4 GHz (interní nebo externí modul) | interní ELRS 2.4 GHz |

Důsledky pro návrh:

- **Ani jeden vysílač nemá dotyk.** Celé UI musí jít ovládat jen kolečkem,
  ENTER, RTN a PAGE.
- Navigace se programuje přes **virtuální události EdgeTX**
  (`EVT_VIRTUAL_NEXT/PREV/ENTER/EXIT/NEXT_PAGE/PREV_PAGE`). Ty jsou na obou
  vysílačích stejné, takže logika ovládání je společná a liší se jen
  vykreslení.
- STM32F4 má na Lua málo paměti. Skript musí být rozdělený do modulů, které
  se načítají až podle potřeby (`loadScript`), a nesmí držet velké tabulky
  textů.

## 2. Architektura

```
 Vysílač (EdgeTX Lua)                 ELRS TX ──vzduch──► ELRS RX ──CRSF──► ESP32 (FlightControler)
 ┌──────────────────────────┐
 │ FlightCtl.lua (vstup)    │   CRSF rozšířené rámce 0x7A/0x7B (MSP over CRSF)
 │  ├ core/proto.lua        │ ◄────────────────────────────────────────────────►  msp handler
 │  ├ core/model.lua        │                                                    │
 │  ├ ui/bw.lua   (128×64)  │                                                    ▼
 │  └ ui/color.lua(480×272) │                                      společná tabulka nastavení
 └──────────────────────────┘                                      (web UI, ELRS Lua, vysílač)
 elrs.lua (stock) ── CRSF parametry 0x2B–0x2D ──► ESP jako zařízení 0xC8: jen stav + „Zapnout WiFi“
```

### 2.1 Dvě cesty do modulu

1. **Stock ELRS Lua (bez vlastní instalace).**
   - Tady nemusí uživatel nic instalovat. ESP odpovídá na ping jako zařízení
     0xC8 a v elrs.lua se objeví v „Other Devices“.
   - Ověřeno ve zdrojích ELRS: TXOTAConnector zná 0xEC a 0xC8 a přeposílá
     rozšířené rámce.
   - Obsah je záměrně minimální:
     - stav (spojení, režim, IMU/baro OK, selfcheck platný, verze FW);
     - příkaz **„Zapnout WiFi“**.
   - Rozhodnutí uživatele: plný seznam parametrů sem nepatří, uživatel by se
     v něm ztrácel.
2. **Vlastní aplikace „FlightControler“ (EdgeTX Tools).**
   - Je to plnohodnotné UI se stránkami (kapitola 3).
   - Používá **MSP over CRSF**, tedy rámce 0x7A (požadavek) a 0x7B (odpověď),
     které ELRS přenáší vzduchem stejně jako konfigurace Betaflightu.

### 2.2 Jedna aplikace, dvě vykreslení

- Vstupní skript zjistí displej (`LCD_W`, `lcd.RGB ~= nil`) a načte buď
  `ui/bw.lua`, nebo `ui/color.lua`.
- Vlastní obsah je společný:
  - stránky a jejich položky;
  - komunikační protokol;
  - validace hodnot;
  - texty.
- **Doporučení: i barevnou verzi kreslit klasickým `lcd` API.**
  - LVGL pro Lua (EdgeTX ≥ 2.11, `useLvgl=true`) je pro dotykové ovládání.
    Dokumentace neříká jasně, jak funguje fokus jen s kolečkem. Navíc
    s LVGL nejde současně použít `lcd` API.
  - Klasické `lcd` funguje na obou vysílačích a na všech EdgeTX 2.x.
  - LVGL lze zvážit později jako vylepšení vzhledu na TX16S, až se to ověří
    na kusu bez dotyku.

## 3. Stránky aplikace

Přepínání stránek: PAGE (vpřed), dlouhé PAGE (zpět). Kolečko vybírá položku,
ENTER zahájí nebo potvrdí editaci, RTN editaci zruší nebo ukončí aplikaci.

### 3.1 Přehled (živý stav)

- **Spojení:** stav linku a stáří poslední odpovědi.
- **Systém:**
  - stav: OK / SELFCHECK / FAILSAFE / ALT LIMIT;
  - režim letu (dle CH7).
- **Senzory:**
  - IMU OK/chyba, baro OK/chyba, kompas OK/vypnut/nekalibrován;
  - **selfcheck platný ano/ne**;
  - náklon, klopení, výška;
  - baterie (GP0 i z Mateku).
- **Verze:** verze FW a ID modulu.
- **Akce:** **Zapnout WiFi** (s potvrzením).

### 3.2 Selfcheck (přidáno uživatelem)

Účel: srovnat model na zemi a zaznamenat referenci bez web UI.

1. **Vodováha.**
   - Živý náklon a klopení se zobrazují proti uložené referenci:
     - TX16S: grafická bublina a čísla;
     - Pocket: čísla a jednoduchý kříž.
   - Lze tak model podložit do letové polohy.
2. **Kontrolní seznam podmínek.** Každá podmínka se zobrazí ✓ nebo ✗ a start
   je povolen jen při všech ✓:
   - plyn ≤ −95 % (stejný práh jako CH9 a web UI);
   - model v klidu, gyro pod prahem;
   - IMU OK;
   - baro OK;
   - není aktivní failsafe.
3. **Start selfcheck.**
   - Akce je stejná jako `ACTION_START_SELFCHECK` z web UI. Po potvrzení
     ENTER se zobrazí průběh 5 s (fáze REFERENCE) a výsledek.
   - Výsledek obsahuje:
     - referenční náklon a klopení;
     - drift gyra po osách;
     - nulovou výšku;
     - selfcheck platný ✓.
   - Přerušení (pohyb, plyn) se zobrazí s důvodem.
4. **Informace:** kdy proběhl poslední selfcheck. FW musí přidat časové
   razítko nebo počítadlo, zatím ho neukládá.

### 3.3 Stabilizace

- Zisky křidélka, výškovky a směrovky (`gainAileron`, `gainElevator`,
  `gainRudder`).
- Tlumení (`kdAngle`).
- Pokud model nemá křidélka: příměs náklonu do směrovky (`gainRollToRudder`).
- **Výchozí hodnoty** pro stránku, s potvrzením.

Na TX16S se hodnoty zobrazují jako vodorovné posuvníky s číslem, na Pocketu
jako „název … hodnota“.

### 3.4 Režimy přepínače (CH7)

Pro polohu dolů, střed a nahoru se vybírá z možností **Vypnuto /
Stabilizace / Výška+náklon** (`modeLow`, `modeMid`, `modeHigh`). Na řádku se
zároveň živě zvýrazní, ve které poloze je přepínač právě teď.

### 3.5 Ochrany

- Failsafe zapnut/vypnut a výškový strop zapnut/vypnut.
- Max. výška (`maxAltitudeM`).
- **Pokročilé (skryté, otevírá se ENTER na „Pokročilé…“):**
  - náklon při failsafe a omezení plynu;
  - timeout plynu;
  - směrovka při failsafe;
  - parametry výškového stropu (`kAlt`, `kpDescent`, prahy, hystereze).

### 3.6 Model

- Model má křidélka ano/ne (`hasAilerons`).
- Reverz serv: křidélko L, křidélko R, výškovka, směrovka.
- Při změně reverzu se zobrazí upozornění: „Ověř směr výchylek na zemi“.

### 3.7 Mimo vysílač (jen web UI)

- Kalibrace akcelerometru, kompasu a koncových bodů gimbalů.
- Test serv.
- Mapování kanálů.
- Vstupní protokol, výstupní režim, ESC/DShot.
- Dělič baterie.
- Remap os kompasu.
- Aktualizace FW.
- Certifikáty.
- Nastavení Mateku. Celé odloženo, případně později jako samostatné téma.

Na Přehledu bude poznámka „Další nastavení: Zapnout WiFi → web UI“.

## 4. Bezpečnost zápisu

- **Zápis jen na zemi.**
  - FW přijme SET, SAVE, DEFAULTS i START_SELFCHECK jen tehdy, když:
    - plyn ≤ −95 %;
    - není aktivní failsafe;
    - model je v klidu.
  - Jinak vrátí chybu `NOT_ON_GROUND` a vysílač zobrazí důvod. Kontrola je
    **ve FW**, ne jen v Lua.
- **Hodnoty nastavuje FW.**
  - SET ořízne hodnotu do rozsahu ze společné tabulky a vrátí skutečně
    uloženou hodnotu.
  - Vysílač zobrazuje vždy vrácenou hodnotu, ne tu, kterou poslal.
- **Platnost a ukládání.**
  - Změna platí hned v RAM, aby se dala vyzkoušet na zemi výchylkami.
  - Do NVS se zapíše až příkazem **Uložit**.
  - Při odchodu z aplikace s neuloženými změnami se zobrazí dialog
    „Uložit / Zahodit“. Zahodit znamená REVERT z NVS.
- **Souběh s web UI:** platí poslední zápis. Vysílač po každém SAVE a při
  vstupu na stránku načte hodnoty znovu.
- **Neshoda verzí:** pokud se verze protokolu v HELLO neshoduje, aplikace
  přejde do režimu „jen čtení“ s hláškou „Aktualizuj aplikaci ve vysílači“.

## 5. Protokol (MSP over CRSF)

### 5.1 Transport

- **Rámec:**
  - Vysílač posílá `crossfireTelemetryPush(0x7A, {0xC8, 0xEA, …MSP…})` a čte
    přes `crossfireTelemetryPop()` rámce 0x7B od 0xC8.
  - V rámci je MSP v1 zapouzdřený stejně jako u Betaflight Lua: stavový bajt
    se sekvencí, délkou, funkcí a CRC (viz ELRS `CRSFRouter::AddMspMessage`).
  - Užitečná data jsou nejvýš ~50 B na rámec, delší zprávy se dělí na části
    (chunking).
- **Propustnost:**
  - Uplink jde přes ELRS „stubborn sender“, je pomalý (řádově stovky B/s)
    a závisí na packet rate a poměru telemetrie.
  - Proto se nikdy nepřenáší celé nastavení najednou. Načítá se po
    stránkách a zapisuje po jednotlivých parametrech.
- **Opakování:** požadavek čeká na odpověď 1 s, pak se opakuje (max. 3×).
  Všechny příkazy musí být idempotentní.
- **Přijímač:** ESP rámce 0x7A přijímá na UARTu od přijímače a odpovědi
  0x7B vkládá do telemetrie. Vlastní telemetrie se tím musí přizpůsobit:
  MSP odpovědi mají přednost před vlastními rámci, ale ne před
  přeposíláním z Mateku.

### 5.2 Příkazy

Funkce MSP v1 jsou v rozsahu 0xE0–0xEF. Před implementací ověřit, že
s ničím nekolidují (Matek, ELRS).

| Funkce | Požadavek | Odpověď |
|---|---|---|
| `FC_HELLO` 0xE0 | – | verze protokolu, verze FW (text), chipId, počet parametrů, hash tabulky |
| `FC_STATUS` 0xE1 | – | stav systému, režim, příznaky (IMU/baro/mag/selfcheck/WiFi/link/na zemi), roll, pitch (0,1°), výška (0,1 m), baterie GP0 a Matek (mV), plyn % |
| `FC_PARAM_INFO` 0xE2 | id | typ (float/bool/enum), min, max, krok, dělitel pro zobrazení |
| `FC_PARAM_GET` 0xE3 | id1..idN (max 8) | hodnoty |
| `FC_PARAM_SET` 0xE4 | id, hodnota | výsledek, oříznutá hodnota |
| `FC_SAVE` 0xE5 | – | výsledek |
| `FC_REVERT` 0xE6 | – | výsledek |
| `FC_DEFAULTS` 0xE7 | skupina (stabilizace / ochrany / …) | výsledek |
| `FC_ACTION` 0xE8 | akce (START_SELFCHECK, WIFI_ON) | výsledek |
| `FC_SELFCHECK` 0xE9 | – | fáze, průběh %, důvod přerušení, výsledné reference |

- **Parametry:** id je stabilní číslo ze **společné tabulky nastavení**
  (kapitola 6), ne pozice ve struktuře.
- **Kódování hodnot:** float se přenáší jako int32 × dělitel (např. zisk
  1,25 s dělitelem 100 jako 125).
- **Výsledky:** `OK`, `NOT_ON_GROUND`, `BAD_ID`, `BUSY`, `CLAMPED`.

## 6. Společná tabulka nastavení (FW)

Dnes popisuje rozsahy jen `PARAM_TABLE` (float, klíč pro web API). Tabulka
se rozšíří na jediný zdroj pravdy pro všechna rozhraní:

```
{ id, key(web), typ, member, min, max, krok, dělitel, skupina, příznaky }
příznaky: RADIO (smí se měnit z vysílače), ADVANCED, NEEDS_RESTART, ELRS_LUA
```

- Web UI (`/api/settings`, `/api/param_limits`), ELRS Lua parametry
  i MSP handler čtou **tutéž** tabulku. Nové pole se tak přidá na jednom
  místě.
- Do tabulky přibydou i bool a enum položky (`hasAilerons`, `reverse[]`,
  `modeLow/Mid/High`, `failsafeEnabled`, `altLimitEnabled`).
- **České popisky jsou v Lua aplikaci**, ne ve FW. Šetří se tím přenos
  i flash.

## 7. Distribuce aplikace

- Lua soubory jsou součástí repozitáře (`radio/`), aby verze aplikace vždy
  odpovídala FW.
- Rozložení na SD kartě:
  - `/SCRIPTS/TOOLS/FlightCtl.lua`;
  - `/SCRIPTS/FLIGHTCTL/…` (moduly).
- **Web UI modulu** nabídne ke stažení ZIP „Aplikace do vysílače“. ZIP je
  vložený do FW jako web asset, odhadem < 40 kB; volné flash je ~790 kB.
- **GitHub:** `release.ps1` přidá ZIP do veřejného repa
  FlightControler-firmware vedle .bin.
- Instalace: rozbalit na SD kartu vysílače (přes USB „SD Card mode“).
- Hash tabulky parametrů v HELLO odhalí, že aplikace a FW k sobě nepatří.

## 8. Postup implementace (až na pokyn)

1. **Ověření na stole (bez UI)** – kritické:
   - Ověřit, že rámce 0x7A ze skriptu ve vysílači dojdou přes ELRS až do
     ESP a odpovědi 0x7B se vrátí. Nástrojem bude minimální testovací Lua a
     `[diag]` výpis na COM5.
   - Změřit latenci a propustnost na packet rate uživatele.
   - Ověřit, že Matek CRSF-PWM-6 na 0x7A neodpovídá a nekoliduje.
2. **ELRS Lua minimum:** ESP jako zařízení 0xC8 se stavem a „Zapnout
   WiFi“.
3. **FW:**
   - rozšíření společné tabulky;
   - MSP handler s kontrolou „na zemi“;
   - plánování odpovědí v telemetrii;
   - čas posledního selfcheck.
4. **Lua jádro:** protokol, model, stránky (společné).
5. **UI Pocket (128×64)** – užší místo. Když se vejde sem, TX16S je
   snadný.
6. **UI TX16S (480×272)**, klasické `lcd` API.
7. **Distribuce:** ZIP ve web UI a v `release.ps1`; dokumentace.
8. **Test s uživatelem** na obou vysílačích; selfcheck a změna zisku na
   zemi.

## 9. Otevřené otázky

- **Verze EdgeTX** na TX16S a Pocketu. Uživatel zjistí v SYS → Verze.
  Minimum pro aplikaci bude EdgeTX 2.8; LVGL varianta by potřebovala 2.11+.
- **Verze ELRS** v obou vysílačích a v přijímači. Pro MSP přes vzduch je
  potřeba ELRS 3.x; ověřit na stole.
- Přesné rozložení tlačítek na Pocketu (PAGE / dlouhé PAGE / SYS) a chování
  kolečka v Tools skriptu. Ověřit na kusu.
- Paměť Lua na Pocketu. Při nedostatku lze načítat stránky po jedné.
- Má mít „Zapnout WiFi“ i opačnou akci „Vypnout WiFi“? Dnes WiFi vypíná
  automatika po nečinnosti.
- Spouštění selfcheck z vysílače vs. přepínač CH9: obojí zůstane, aplikace
  jen přidá pohodlnější start s kontrolním seznamem.

## Zdroje

- **TX16S:**
  - [RadioMaster TX16S – oficiální stránka](https://www.radiomasterrc.com/products/tx16s-hall-radio-controller)
    – standardní verze je „Touch Panel ready“, panel je jen u Hall /
    MasterFire combo.
  - [EdgeTX Lua – TX16S](https://luadoc.edgetx.org/overview/radios/radiomaster/tx16s).
  - [Banggood – TX16S specifikace](https://www.banggood.com/Eachine-TX16S-Hall-Sensor-Gimbals-2_4GHz-16CH-Internal-Multi-protocol-RF-System-OpenTX-Radio-Transmitter-for-RC-Drone-p-1837632.html)
    – 4,3" IPS 480×272.
- **Pocket:**
  - [Oscar Liang – Radiomaster Pocket](https://oscarliang.com/radiomaster-pocket)
    – 128×64 mono LCD, kolečko, interní ELRS.
  - [Radiomaster Pocket – oficiální stránka](https://radiomasterrc.com/collections/pocket-radio/products/pocket-radio-controller-m2).
- **EdgeTX Lua:**
  - [LVGL pro Lua – přehled](https://luadoc.edgetx.org/lua-api-reference/lvgl-for-lua/overview).
  - [lvgl.page](https://luadoc.edgetx.org/lua-api-reference/lvgl-for-lua/lvgl.page).
  - [Key a touch události](https://luadoc.edgetx.org/next-snapshot/lua-api-programming/using-key-and-touch-events).
  - [EdgeTX lua-scripts](https://github.com/EdgeTX/lua-scripts).
  - [EdgeTX 2.11 změny](https://manual.edgetx.org/v2.11/summary_of_changes).
- **ELRS:** [ExpressLRS zdrojové kódy](https://github.com/ExpressLRS/ExpressLRS)
  – `TXOTAConnector.cpp`, `CRSFRouter.cpp`.
