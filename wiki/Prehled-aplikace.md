# Přehled aplikace

Aplikace (web UI) má záložky, mezi kterými se přepíná šipkami vlevo
a vpravo nahoře. V záhlaví je verze firmware, aktivní oddíl a ID modulu.
Bloky se dají sbalit a rozbalit klepnutím na nadpis.

Snímky jsou ze [simulátoru](Vlastni-build-a-vyvoj#simulátor-web-ui),
hodnoty jsou ukázkové.

## Stav

Živý přehled: spojení s přijímačem, senzory, baterie (vlastní měření
a z Mateku), **Převodník** (původní Matek, nebo vlastní FW s verzí
a číslem modulu, např. [CRSF-PWM Stabilizer](https://github.com/OK2MTW/CRSF-PWM-Stabilizer)),
režim, stav (normální, bez signálu, failsafe, výškový strop), výška a **Motor** (`ARM` / `DISARM` / `NO SC`, pod tím proč
nejde ARM). Přepínač **Nevypínat WiFi** se hodí pro test
motoru na zemi (WiFi se jinak vypne při plynu nad 15 %). Před letem ho
vypněte.

| Normální stav | Ztráta signálu (failsafe) | Nekalibrovaný modul |
|---|---|---|
| <img src="img/stav.png" alt="stav" width="260"> | <img src="img/stav-failsafe.png" alt="stav failsafe" width="260"> | <img src="img/stav-nekalibrovano.png" alt="stav nekalibrovano" width="260"> |

Když telefon ztratí spojení s modulem, záhlaví zčervená a ovládání se
zablokuje, aby nešlo uložit nastavení „naslepo“:

| Chyba senzorů | Modul nedostupný |
|---|---|
| <img src="img/stav-chyba-senzoru.png" alt="stav chyba senzoru" width="260"> | <img src="img/stav-offline.png" alt="stav offline" width="260"> |

## Konfigurace

- **Vstupní protokol:** CRSF (ELRS, s telemetrií) nebo SBUS.
- **Výstupní režim:** *Konvertor* (CRSF do Matek převodníku) nebo
  *Přímé PWM* (serva přímo na GP2/GP3/GP5/GP6). Změna restartuje modul.
- **Výstup ESC** na GP4: vypnuto / standardní PWM (ověřeno s BLHeli 14).
  Volby DShot jsou ve firmware, ale nejsou ověřené.
- **Mapování kanálů:** která funkce je na kterém kanálu (výchozí: křidélka
  1 a 6, výškovka 2, plyn 3, směrovka 4, ARM 5, režim 7, Záchrana 8,
  selfcheck 9).
- **Režim CH7:** který režim je na které poloze přepínače.
- **Koncové výchylky a neutrály** (vyplní kalibrace gimbalů, neutrály
  jen ke čtení) a **měření baterie**.
- **Baterie z Mateku:** zda je na Mateku zapojený proudový senzor
  a kapacita baterie. Bez senzoru modul proud, spotřebu a zbývající %
  z Mateku vynuluje (do vysílače i v aplikaci), napětí zůstane.

<img src="img/konfigurace.png" alt="Konfigurace" width="260">

## Monitor

Živé hodnoty všech kanálů z přijímače (před úpravou stabilizací),
s popisky podle mapování. Hodí se ke kontrole, že kanály sedí. Pod nimi
blok *Stabilizace živě* (od FW 1.3.5): priorita pilota, korekce
a držení směru.

<img src="img/monitor.png" alt="Monitor" width="260">

## Stabilizace

Gainy, max. korekce, chování režimů (priorita pilota, návrat, mez
sklonu, držení směru) a směr korekce (reverz) pro každé servo. Podrobně v [Stabilizace a režimy](Stabilizace-a-rezimy).

| Gainy | Neuložená změna | Reakce kanálů (reverz) |
|---|---|---|
| <img src="img/stabilizace.png" alt="stabilizace" width="260"> | <img src="img/stabilizace-neulozeno.png" alt="stabilizace neulozeno" width="260"> | <img src="img/stabilizace-reakce.png" alt="stabilizace reakce" width="260"> |

Po změně se dole objeví lišta **Uložit**. Do uložení se nic nemění.

## Řízení výšky a Failsafe

Nastavení výškového stropu a chování při ztrátě signálu, viz
[Failsafe a výškový strop](Failsafe-a-vyskovy-strop).

## Kalibrace

Selfcheck, kalibrace gimbalů, akcelerometru, kompasu a nulování výšky,
viz [Kalibrace](Kalibrace).

## Orientace

Živá 3D destička senzoru a kompas. Slouží ke kontrole, že se senzor
v aplikaci naklání stejně jako ve skutečnosti, a k nastavení natočení
kompasu vůči akcelerometru. Zobrazí se až po kalibraci akcelerometru.

<img src="img/orientace.png" alt="Orientace" width="260">

## Test serv

Jen na zemi. Po zapnutí přepínače **Aktivní** posuvníky přímo ovládají
křidélka, výškovku a směrovku (obchází vysílač i stabilizaci). Plynu se
test nikdy nedotkne. Odchodem ze záložky se test sám vypne.

<img src="img/test-serv.png" alt="Test serv" width="260">

## FC Info

Aktualizace firmware (z GitHubu a ze souboru), certifikát pro HTTPS
a instalace aplikace. Viz [Aktualizace firmware](Aktualizace-firmware)
a [První spuštění](Prvni-spusteni).

<img src="img/fcinfo.png" alt="FC Info" width="260">
