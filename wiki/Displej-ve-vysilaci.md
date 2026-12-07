# Displej ve vysílači

**Otestováno** na RadioMaster Pocket ELRS s EdgeTX 2.10.5. Telemetrický skript pro černobílá rádia
s displejem 128×64 (RadioMaster Pocket, EdgeTX 2.10 a novější) ukazuje
stav stabilizátoru na jedné obrazovce:

```text
+------------------------------+
| ARM                    MOTOR |  <- stav z modulu (ARM = inverzně)
| Rezim VYROVN+SMER            |  <- režim z modulu (FM)
|--------------+---------------|
| Baterie      | RSSI   -67dBm |
| 11.8V        | LQ       100% |
|              | [########   ] |
+------------------------------+
```

- **Stav** (telemetrie FM z modulu): `ARM`, `DISARM`, `NO SC` (chybí
  kalibrace), `FAILSAFE`, `NO LINK`, `ALT LIMIT` (blikají), `SELFCHECK`.
  Bez telemetrie bliká `BEZ TELEM`. `FM ?` znamená, že telemetrie jde,
  ale model nemá senzor `FM` – v *Telemetrii* dejte *Objevit senzory*
  (senzor FM posílá modul od FW 1.3.0).
- **Režim** posílá modul v telemetrii FM (`ARM STAB`, `DIS HDG` …),
  takže odpovídá přiřazení poloh CH7 v Konfiguraci modulu, i když ho
  změníte: *VYPNUTO*, *VYROVNANI*, *VYROVN+SMER*, *ZACHRANA* (CH8,
  inverzně). Při `FAILSAFE`, `NO LINK`, `ALT LIMIT` a `SELFCHECK` je
  režim `--`, při `NO SC` `?`. Režim i v DISARM posílá modul od
  FW 1.3.4, se starším FW je v DISARM `?`.
- **Baterie:** senzor `RxBt` (z Mateku, jinak z děliče na GP0 modulu).
- **Signál přijímače:** `1RSS` (síla, dBm) a `RQly` (kvalita spojení,
  %, pod 50 % bliká) s pruhem.

## Instalace

1. Soubor [fcstat.lua](https://github.com/OK2MTW/FlightControler/blob/main/transmitter/SCRIPTS/TELEMETRY/fcstat.lua)
   zkopírujte na SD kartu rádia do `/SCRIPTS/TELEMETRY/`.
2. Zapněte model a modul, v modelu *Telemetrie* → *Objevit senzory*
   (musí se objevit `FM`, `RxBt`, `1RSS`, `RQly`).
3. V modelu *Telemetrie* → *Obrazovky* (Displays): typ *Skript*,
   vyberte `fcstat`.
4. Z hlavní obrazovky přepněte na telemetrické obrazovky (tlačítko
   *TELE*, případně *PAGE* – podle rádia).

## Zpoždění údajů (Telem Ratio)

S výchozím nastavením ELRS (*Telem Ratio* = *Std*) se změna režimu nebo
ARM na displeji objeví až asi za 2 s. ELRS posílá telemetrii zpět jen
v malé části paketů (při 250 Hz 1 z 64, tedy asi 4 pakety za sekundu)
a rámce z modulu i z Mateku se v nich střídají.

Zrychlení: ve vysílači spusťte *ExpressLRS* Lua skript (SYS → Tools)
a nastavte **Telem Ratio** na **1:16** (případně 1:8). Zpoždění pak
klesne pod 1 s. Ověřeno s RadioMaster Pocket ELRS. **Nevolte *Race*:**
ta při ARM telemetrii úplně vypne (ELRS bere ARM z CH5).

Zdroj: ExpressLRS 3.5.3, `src/common.cpp` (výchozí poměry),
`src/lib/Telemetry/telemetry.cpp` (střídání rámců),
`src/lib/LUA/tx_devLUA.cpp` (volby Telem Ratio).

Názvy senzorů jsou podle zdrojového kódu EdgeTX 2.12
([untranslated.h](https://github.com/EdgeTX/edgetx/blob/v2.12.0/radio/src/translations/untranslated.h)).
