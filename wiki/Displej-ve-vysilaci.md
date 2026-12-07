# Displej ve vysílači

**Otestováno** na RadioMaster Pocket ELRS s EdgeTX 2.10.5. Telemetrický skript pro černobílá rádia
s displejem 128×64 (RadioMaster Pocket, EdgeTX 2.10 a novější) ukazuje
stav stabilizátoru na jedné obrazovce:

```text
+------------------------------+
| ARM                    MOTOR |  <- stav z modulu (ARM = inverzně)
| Rezim VYROVN+SMER            |  <- podle CH7 / CH8
|--------------+---------------|
| Baterie      | RSSI   -67dBm |
| 11.8V        | LQ       100% |
|              | [########   ] |
+------------------------------+
```

- **Stav** (telemetrie FM z modulu): `ARM` (při ARM i režim `ARM STAB` / `HDG` / `RESCUE`, na displeji jen `ARM`), `DISARM`, `NO SC` (chybí
  kalibrace), `FAILSAFE`, `NO LINK`, `ALT LIMIT` (blikají), `SELFCHECK`.
  Bez telemetrie bliká `BEZ TELEM`. `FM ?` znamená, že telemetrie jde,
  ale model nemá senzor `FM` – v *Telemetrii* dejte *Objevit senzory*
  (senzor FM posílá modul od FW 1.3.0).
- **Režim** podle přepínačů vysílače: CH7 dole *Vypnuto*, uprostřed
  *Vyrovnání + směr*, nahoře *Vyrovnání*. CH8 nahoře = *Záchrana*
  (inverzně). Když máte v modulu jiné přiřazení,
  upravte nastavení na začátku skriptu.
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

Názvy senzorů jsou podle zdrojového kódu EdgeTX 2.12
([untranslated.h](https://github.com/EdgeTX/edgetx/blob/v2.12.0/radio/src/translations/untranslated.h)).
