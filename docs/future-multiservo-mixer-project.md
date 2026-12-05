---
title: Koncept - obecný CRSF mixer pro víceservové modely (budoucí paralelní projekt)
status: koncept, NEIMPLEMENTOVÁNO - odloženo na později, samostatný projekt
---

# Obecný CRSF mixer pro víceservové modely - koncept budoucího projektu

## Vztah k současnému projektu

Tohle je koncept pro **nový, samostatný (paralelní) projekt** - NENÍ to plán na
úpravu současného stabilizátoru (`firmware/`). Současný projekt zůstává
zachován v dnešní podobě (4 stabilizované kanály - aileronL/R, elevator,
rudder - přes Matek CRSF→6xPWM převodník nebo přímé PWM z ESP32), je
funkční, testovaný a nemá se rozbíjet kvůli téhle výrazně obecnější úloze.

Nový projekt z něj vytěží velkou část kódu (viz "Co se dá přenést" níže),
ale datový model (nastavení kanálů/mixu) a část stabilizačního jádra se
musí přepsat, protože současný `ChannelMap` (1 vstupní kanál = 1 výstupní
kanál, pevně 4 osy) na tuhle úlohu nestačí.

## Motivace / problém

Současný stabilizátor umí jen jeden typ draku: rudder + elevator +
2× aileron, se vztahem 1:1 mezi vstupním a výstupním CRSF kanálem.
Reálné modely ale potřebují:

- **3+ typy ocasních/křídelních konfigurací**: konvenční (aileron+elevator
  +rudder), jen rudder+elevator (bez aileronů - časté u cvičných/kluzáků
  s velkým V dihedry, kde rudder svým vlivem na naklonění nahrazuje
  ailerony), V-Tail (2 plochy mixující elevator+rudder), V-Tail+aileron.
- **Proměnný počet vstupních signálů od pilota**: základní signály jsou
  Aileron, Elevator, Throttle, Rudder, Flaperon (5 kanálů obsazených v
  přijímači) + libovolné pomocné kanály (kolečko, tažný hák u větroně,
  a další - podle modelu).
- **Proměnný a výrazně vyšší počet výstupních servo kanálů** - těchto 5
  základních signálů se může rozdělit až na 12+ fyzických serv (např.
  2 servo na elevator, 2+2 servo kombinující aileron+flaperon na
  půlkách křídla). Při vhodném CRSF→PWM převodníku s více výstupy je
  reálný strop **16 kanálů** (daný samotným CRSF protokolem, ne nějakým
  naším omezením - `RC_CHANNELS_PACKED` rámec má přesně 16× 11 bitů).
- Každý z těchto (až 16) výstupních kanálů se musí dát **nezávisle
  namapovat a nastavit** (jaké zdroje/váhy ho tvoří, reverse, koncové
  výchylky).

Zkoušeli jsme cestu "enum typu letadla s pevnými mixovacími vzorci"
(viz níže "Zavržené řešení"), ale ukázalo se, že správné a obecnější
řešení je jednoduchá **vážená mixovací matice** - viz další sekce.

## Klíčová architektura: obecná vážená mixovací matice

Místo pevných vzorců pro "typ letadla" je každý výstupní kanál definován
jako součet vážených zdrojů:

```
Output 1 (Aileron L1)  = 1.0×Aileron + 0.5×Flaperon
Output 2 (Aileron L2)  = 1.0×Aileron + 0.5×Flaperon   (2. servo té samé strany)
Output 3 (Aileron R1)  = -1.0×Aileron + 0.5×Flaperon
Output 4 (Elevator L)  = 1.0×Elevator
Output 5 (Elevator R)  = 1.0×Elevator
Output 6 (Rudder)      = 1.0×Rudder
Output 7 (Tail L)      = 1.0×Elevator + 1.0×Rudder     (V-Tail konfigurace)
Output 8 (Tail R)      = 1.0×Elevator - 1.0×Rudder
Output 9 (Wheel)       = 1.0×Wheel_aux
...
```

**Stabilizační korekce (roll/pitch/yaw) se do matice zapojí jako další
"virtuální zdroje"**, se stejnou váhou, jakou má na daném výstupu
odpovídající pilotní páčka (roll korekce dostane na Output 1 stejnou
váhu jako Aileron, na Output 3 stejnou váhu jako Aileron tam, atd.).
Tím pádem:

- Konvenční letadlo, letadlo bez aileronů, V-Tail, 2 servo na elevator,
  4 servo na flaperon/aileron - to všechno je jen **jiná konfigurace
  téže matice**, žádné speciální případy v kódu.
- **Flaperony, butterfly/crow mix, kombinovaný aileron+flaperon** se do
  téhle matice zapojí přirozeně - diferenční (roll) a společná
  (flap/butterfly) složka jsou matematicky nezávislé, takže naše
  korekce a cokoliv vysílač do daného kanálu už předmixoval, se
  neruší. Tohle NEMUSÍME řešit speciálně.
- **Expo, subtrim, trimování za letu, mix plyn→elevator kvůli
  kompenzaci vztlaku** - zůstávají čistě na vysílači (EdgeTX), z
  pohledu firmware je to jen "hodnota daného vstupního zdroje", je
  jedno, jak k ní vysílač došel.
- **Failsafe / výškový strop** přestávají přepisovat konkrétní výstupní
  kanál. Místo toho nastaví hodnotu **virtuálního zdroje** (typicky
  Rudder, případně Elevator) na override hodnotu PŘED spuštěním
  mixovací matice - ta to sama rozprostře na všechny fyzické výstupy,
  které mají na daný zdroj nenulovou váhu (ať je to 1 kanál u
  konvenčního letadla, nebo 2 u V-Tailu). Klíčové pro bezpečnost: díky
  tomu není nikde potřeba zpětně "rozmixovávat" už smíchaný signál.

### Zavržené řešení (pro referenci, proč se nepoužilo)

Původní návrh byl `AirframeType` enum (Konvenční / Rudder+Elevator /
V-Tail / V-Tail+Aileron) s pevně zakódovanými mixovacími vzorci pro
každý typ. Funkčně by to pokrylo zadané 3 typy, ale:
- Nešlo by to rozšířit na počet výstupů > 4 bez dalších enum hodnot
  (flaperony na 4 servech, 2 elevator servo, pomocné kanály...).
- Failsafe/výškový strop přepis by u každého nového typu letadla
  vyžadoval vlastní zvláštní ošetření.

Obecná matice totéž (a víc) zvládá jedním mechanismem, proto se
preferuje pro nový projekt. `AirframeType` může přežít jen jako
**preset** (předvyplnění matice pro běžné konfigurace), ne jako řídicí
mechanismus.

## Datový model (návrh)

Dnešní `ChannelMap` svazuje vstupní a výstupní kanál do jednoho čísla
(čte se z kanálu N, zapisuje se do kanálu N). To se musí rozdělit na
dvě nezávislé struktury:

1. **Vstupní mapa** (název zdroje → CRSF kanál od přijímače):
   `Aileron=CH1, Elevator=CH2, Throttle=CH3, Rudder=CH4, Flaperon=CH5,
   Wheel=CH6, TowHook=CH7, CH7=režim, CH8=nouzová, CH9=selfcheck, ...`
2. **Výstupní mixovací tabulka** (pro každý z až 16 výstupních slotů):
   - seznam `(zdroj, váha)` dvojic (zdroj = pojmenovaný vstup NEBO
     stabilizační korekce - roll/pitch/yaw)
   - reverse (bool)
   - endpointMin/Max (jako dnes - nezávislé pro +/- kvůli nesouměrným
     táhlům)
   - výstupní CRSF kanál (číslo, jde na převodník)

CRSF protokol (`RC_CHANNELS_PACKED`) už dnes plně podporuje 16 kanálů -
na protokolové vrstvě (`crsf.h/.cpp`) není potřeba nic měnit, strop 16
je daný samotným standardem.

## Co se dá přenést ze současného projektu

Beze změny nebo s minimální úpravou:
- `crsf.h/.cpp`, `sbus.h/.cpp` - parsování/skládání rámců, už počítá
  s 16 kanály.
- `mpu6050.*`, `hmc5883l.*`, `ms5611.*`, `i2c_bus.*`, `ahrs.*` - senzorová
  vrstva, nezávislá na složitosti mixeru.
- Architektura dvou FreeRTOS tasků (`rtTask` 500Hz / `webTask`) +
  `shared_state.h/.cpp` mutex vzor pro neblokující komunikaci.
- `failsafe.*`, `altitude_limit.*` - koncepčně beze změny, jen
  výstup přesměrovat na "nastav virtuální zdroj" místo "přepiš kanál".
- `status_led.*`, WiFi auto-off logika, OTA (`webui.cpp` update
  endpoint), `battery.*` (měření napětí) - nezávislé na mixeru.
- Vzory z web UI (tab struktura, live telemetry polling, vizuální
  potvrzení tlačítek, save-bar pattern) - stylové/UX vzory k opakovanému
  použití, i když konkrétní obrazovky (mixovací matice) budou nové.

Zahodit / nepoužívat v novém projektu:
- `pwm_servo.h/.cpp` a PWM větev v `dshot_esc.cpp` (`DSHOT_OUT_PWM`) -
  nový projekt počítá VŽDY s externím CRSF→PWM převodníkem s
  dostatkem výstupů, ne s přímým PWM z ESP32 GPIO.

Potřebuje přepracovat:
- `settings.h` `ChannelMap`/`StabAxis` - nahradit vstupní mapou +
  výstupní mixovací tabulkou (viz "Datový model" výše).
- `stabilizer.cpp` - jádro se změní z "4 pevné osy" na "spočítej
  hodnotu každého pojmenovaného zdroje (vč. korekcí), pak projeď
  mixovací tabulku přes všechny výstupní sloty".
- Kalibrace koncových výchylek (`gimbal_cal.*`) - dnešní model
  (sleduj pohyb páčky, protože v MODE_OFF je výstup=vstup 1:1) u
  smíchaných výstupů nedává smysl. Nahradit obecnějším principem:
  přímé vyzkoušení KAŽDÉHO výstupního kanálu zvlášť (princip, jaký
  má dnešní "Test serv" funkce), ne odvozování z pohybu konkrétní
  páčky.
- `selfcheck.*` (referenční orientace/gyro bias/nulová výška) -
  koncept zůstává, jen bez vazby na konkrétní výstupní kanály.

## Otevřené otázky pro web UI

16 výstupů × N vah není malá konfigurace. Předběžný nápad: každý
výstupní kanál jako samostatná karta (podobně jako dnešní endpoint
karty), s možností přidat/odebrat vážený zdroj - reálně většina kanálů
bude kombinovat jen 1-2 zdroje, ne všech 5+. Detailní UX návrh nechat
až na fázi, kdy se datový model ustálí a bude s čím maketu porovnávat.

## Než se začne implementovat - co ještě doladit

- Přesný seznam podporovaných "pomocných" zdrojů/kanálů (kolečko,
  tažný hák, brzdné klapky u větroně, ...) - jestli jde o pevný
  seznam, nebo libovolně pojmenovatelné vstupy.
- Přesný pracovní postup kalibrace endpoints pro až 16 kanálů (kolik
  ručních kroků je to reálně použitelné, jak rychle to půjde přes
  web UI).
- Jestli `AirframeType` přežije jako preset (předvyplnění matice pro
  typické konfigurace, viz "Zavržené řešení") - pravděpodobně ano,
  jako pohodlnostní vrstva nad obecným mechanismem, ne jako řídicí
  logika.
- Struktura nového projektu (samostatná složka/repozitář vedle
  `MyFlightControler/`), jaké piny/HW bude cílit (stejný ESP32-C3
  modul, nebo výkonnější varianta kvůli složitějšímu mixeru a webUI).
