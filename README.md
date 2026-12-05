# FlightControler – stabilizátor pro RC letadla

ESP32-C3 modul (Waveshare ESP32-C3-Zero) se senzorem GY-86, vložený mezi
RC přijímač (CRSF/ELRS nebo SBUS) a výstup k servům (Matek CRSF→PWM
převodník nebo přímé PWM). Stabilizuje aileron/elevator/rudder, hlídá
failsafe a výškový strop, nastavuje se přes web UI na vlastní WiFi.

## Dokumentace

- [docs/README-status.md](docs/README-status.md) – aktuální stav a co ověřit
- [docs/functional-spec.md](docs/functional-spec.md) – funkční specifikace
- [docs/pinout.md](docs/pinout.md) – zapojení
- [docs/algorithm.md](docs/algorithm.md), [docs/parameters.md](docs/parameters.md)
- [docs/build.md](docs/build.md) – kompilace, nahrání přes USB a přes WiFi

## Rychlý start (Windows)

```
powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1   # jednou: toolchain
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1   # kompilace + balíček pro web UI
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5
```
