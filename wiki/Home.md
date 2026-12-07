# FlightControler – wiki

Vlastní stabilizátor letu pro RC letadla z levných modulů (ESP32-C3 +
GY-86), napsaný vibecodingem s pomocí AI. Tahle wiki provede stavbou,
nastavením a ovládáním.

<img src="img/stav.png" alt="Stav modulu v aplikaci" width="260">

> **Zatím nelétalo.** Všechno je ověřené na stole se skutečným
> hardwarem, ale ne ve vzduchu. Před prvním letem projděte stránku
> [Před prvním letem](Pred-prvnim-letem).

## Co stabilizátor dělá

Modul se zapojí mezi RC přijímač a serva. Čte kanály z přijímače,
k povelům pilota přičte korekci podle senzorů a posílá je dál na serva.

- drží model ve vodorovné poloze (křidélka a výškovka), tlumí vybočení
  (směrovka),
- motor jen po ARM přepínačem (CH5), při ztrátě signálu motor vypne,
  stabilizuje a volitelně v kruzích klouzavě klesá,
- hlídá maximální výšku,
- posílá telemetrii do vysílače (CRSF/ELRS),
- nastavuje se z mobilu přes vlastní WiFi modulu.

## Obsah

1. [Hardware a zapojení](Hardware-a-zapojeni) – díly, piny, napájení
   (alternativa [bez Mateku](Zapojeni-bez-Mateku), netestováno)
2. [První spuštění](Prvni-spusteni) – nahrání firmware, WiFi, certifikát, aplikace v telefonu
3. [Přehled aplikace](Prehled-aplikace) – všechny záložky web UI
4. [Kalibrace](Kalibrace) – selfcheck, gimbaly, akcelerometr, kompas
5. [Stabilizace a režimy](Stabilizace-a-rezimy) – gainy, režimy CH7/CH8, ladění
6. [Failsafe a výškový strop](Failsafe-a-vyskovy-strop)
7. [Aktualizace firmware](Aktualizace-firmware) – z GitHubu, ze souboru, přes USB
8. [Před prvním letem](Pred-prvnim-letem) – kontrolní seznam
   ([displej ve vysílači](Displej-ve-vysilaci) – skript pro RadioMaster Pocket)
9. [Vlastní build a vývoj](Vlastni-build-a-vyvoj) – kompilace, simulátor, jak projekt vznikal
10. [Licence](Licence)

## Odkazy

- Zdrojový kód: <https://github.com/OK2MTW/FlightControler>
- Hotový firmware: <https://github.com/OK2MTW/FlightControler-firmware>
- Podrobná technická dokumentace: složka
  [docs](https://github.com/OK2MTW/FlightControler/tree/main/docs)
