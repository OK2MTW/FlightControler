# Aktualizace firmware

Verze má tvar **ETAPA.FUNKCE.OPRAVA** (např. 1.1.0) a je vidět
v záhlaví aplikace. Firmware má dva oddíly (app0, app1): nová verze se
zapíše do druhého, ověří a teprve pak se modul přepne. Nepovedené
nahrání tedy modul nezničí.

## Z GitHubu přes aplikaci (doporučeno)

Telefon nemůže být zároveň na WiFi modulu a na internetu, proto ve dvou
krocích:

1. **Mimo WiFi modulu** (telefon na internetu) aplikace sama zkontroluje
   nové vydání (nejvýš jednou za 30 min, nebo tlačítkem *Zkontrolovat
   a stáhnout*). Novější firmware stáhne, ověří kontrolní součet
   a uloží **uvnitř aplikace** (ne do Stažených souborů telefonu).
2. **Po připojení k WiFi modulu** nabídne **Nahrát FW … do modulu**.

Aplikace nabízí jen verzi **novější** než ta v modulu. Když tlačítko
není vidět, napíše pod ním proč (např. modul už má stejnou verzi).

Aplikace se od FW 1.3.2 spouští i bez modulu (na internetu). Jestli je
na to připravená, ukazuje FC Info → *Aplikace v telefonu* → *Spuštění
bez modulu*. Když tam je „zatím ne“, otevřete ji jednou s modulem.

Odkaz *Stáhnout nejnovější FW jako soubor* uloží soubor do Stažených
souborů telefonu. Ten se pak nahrává podle postupu [Ze souboru](#ze-souboru).

| Nový FW připravený v telefonu | Bez spojení s modulem |
|---|---|
| <img src="img/fcinfo-novy-fw.png" alt="fcinfo novy fw" width="260"> | <img src="img/fcinfo-offline.png" alt="fcinfo offline" width="260"> |

Vydané verze: <https://github.com/OK2MTW/FlightControler-firmware/releases>.

## Ze souboru

FC Info → *Aktualizace firmware ze souboru* → vybrat
`FlightControler-<verze>.bin` → *Nahrát a flashnout*. Soubor
`.merged.bin` je jen pro USB, modul ho odmítne.

<img src="img/fcinfo-soubor.png" alt="Aktualizace ze souboru" width="260">

Když nahrávání odmítne kvůli paměti (méně než 30 kB volné RAM), zavřete
ostatní okna s aplikací (každé HTTPS spojení zabírá paměť).

## Přes USB

`tools\build.ps1 -Upload -Port COMx`, viz
[Vlastní build a vývoj](Vlastni-build-a-vyvoj).

## Po aktualizaci

Kalibrace se ukládají zvlášť a aktualizaci přežijí. Když nová verze
změní formát nastavení, vrátí se ostatní nastavení (gainy, mapování
kanálů, inverze, failsafe…) na výchozí hodnoty – poznámky k vydání to
uvádějí. Po takové aktualizaci vždy zkontrolujte
[směr korekce](Stabilizace-a-rezimy#směr-korekce--zkontrolovat-před-letem).
