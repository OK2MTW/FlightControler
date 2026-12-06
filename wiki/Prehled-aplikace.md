# Přehled aplikace

Aplikace (web UI) má záložky, mezi kterými se přepíná šipkami vlevo
a vpravo nahoře. V záhlaví je verze firmware, aktivní oddíl a ID modulu.
Bloky se dají sbalit a rozbalit klepnutím na nadpis.

Snímky jsou ze [simulátoru](Vlastni-build-a-vyvoj#simulátor-web-ui),
hodnoty jsou ukázkové.

## Stav

Živý přehled: spojení s přijímačem, senzory, baterie (vlastní měření
a z Mateku), režim, výška. Přepínač **Nevypínat WiFi** se hodí pro test
motoru na zemi (WiFi se jinak vypne při plynu nad 15 %). Před letem ho
vypněte.

| Normální stav | Ztráta signálu (failsafe) | Nekalibrovaný modul |
|---|---|---|
| ![stav](img/stav.png) | ![stav failsafe](img/stav-failsafe.png) | ![stav nekalibrovano](img/stav-nekalibrovano.png) |

Když telefon ztratí spojení s modulem, záhlaví zčervená a ovládání se
zablokuje, aby nešlo uložit nastavení „naslepo“:

| Chyba senzorů | Modul nedostupný |
|---|---|
| ![stav chyba senzoru](img/stav-chyba-senzoru.png) | ![stav offline](img/stav-offline.png) |

## Konfigurace

- **Vstupní protokol:** CRSF (ELRS, s telemetrií) nebo SBUS.
- **Výstupní režim:** *Konvertor* (CRSF do Matek převodníku) nebo
  *Přímé PWM* (serva přímo na GP2/GP3/GP5/GP6). Změna restartuje modul.
- **Výstup ESC** na GP4: vypnuto / standardní PWM (ověřeno s BLHeli 14).
  Volby DShot jsou ve firmware, ale nejsou ověřené.
- **Mapování kanálů:** která funkce je na kterém kanálu (výchozí: křidélka
  1 a 6, výškovka 2, plyn 3, směrovka 4, režim 7, nouzová stabilizace 8,
  selfcheck 9).
- **Režim CH7:** který režim je na které poloze přepínače.
- **Koncové výchylky** (vyplní kalibrace gimbalů) a **měření baterie**.

![Konfigurace](img/konfigurace.png)

## Monitor

Živé hodnoty všech kanálů z přijímače (před úpravou stabilizací),
s popisky podle mapování. Hodí se ke kontrole, že kanály sedí.

![Monitor](img/monitor.png)

## Stabilizace

Gainy, nouzová stabilizace, max. korekce a směr korekce (reverz) pro
každé servo. Podrobně v [Stabilizace a režimy](Stabilizace-a-rezimy).

| Gainy | Neuložená změna | Reakce kanálů (reverz) |
|---|---|---|
| ![stabilizace](img/stabilizace.png) | ![stabilizace neulozeno](img/stabilizace-neulozeno.png) | ![stabilizace reakce](img/stabilizace-reakce.png) |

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

![Orientace](img/orientace.png)

## Test serv

Jen na zemi. Po zapnutí přepínače **Aktivní** posuvníky přímo ovládají
křidélka, výškovku a směrovku (obchází vysílač i stabilizaci). Plynu se
test nikdy nedotkne. Odchodem ze záložky se test sám vypne.

![Test serv](img/test-serv.png)

## FC Info

Aktualizace firmware (z GitHubu a ze souboru), certifikát pro HTTPS
a instalace aplikace. Viz [Aktualizace firmware](Aktualizace-firmware)
a [První spuštění](Prvni-spusteni).

![FC Info](img/fcinfo.png)
