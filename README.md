# FlightControler – stabilizátor pro RC letadla

ESP32-C3 modul (Waveshare ESP32-C3-Zero) se senzorem GY-86, vložený mezi
RC přijímač (CRSF/ELRS nebo SBUS) a výstup k servům (Matek CRSF→PWM
převodník nebo přímé PWM). Stabilizuje aileron/elevator/rudder, hlídá
failsafe a výškový strop, posílá telemetrii do vysílače. Nastavuje se
přes web UI na vlastní WiFi modulu – **<https://192.168.4.1>**, dá se
nainstalovat jako aplikace do telefonu.

## Dokumentace

- [docs/README-status.md](docs/README-status.md) – aktuální stav, co je ověřeno a co ne
- [docs/functional-spec.md](docs/functional-spec.md) – funkční specifikace (web UI, telemetrie, FW update…)
- [docs/pinout.md](docs/pinout.md) – zapojení
- [docs/algorithm.md](docs/algorithm.md), [docs/parameters.md](docs/parameters.md)
- [docs/build.md](docs/build.md) – kompilace, nahrání přes USB a přes WiFi, vydání nové verze
- [docs/https-certifikat.md](docs/https-certifikat.md) – certifikát pro HTTPS, instalace do telefonu/PC
- [docs/websim.md](docs/websim.md) – simulátor web UI na PC (ladění vzhledu, snímky pro manuál)
- [docs/vysilac-ui-spec.md](docs/vysilac-ui-spec.md) – plán UI ve vysílači EdgeTX (TX16S, Pocket) – návrh, zatím neimplementováno

## Rychlý start (Windows)

```
powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1   # jednou: toolchain
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1   # kompilace + balíček pro web UI
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Upload -Port COM5
& .\tools\release.ps1 -Notes "Co je nového"                  # vydání na GitHub
powershell -ExecutionPolicy Bypass -File .\tools\websim.ps1  # simulátor web UI na PC
```

Hotové balíčky FW: [OK2MTW/FlightControler-firmware](https://github.com/OK2MTW/FlightControler-firmware).
