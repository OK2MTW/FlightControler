---
title: Build a flash firmware
status: prototyp
---

# Kompilace a nahrání firmware

Firmware je v [firmware/](../firmware/) jako standardní Arduino sketch
(`firmware.ino` + moduly `.h`/`.cpp`). Buildovací nástroj (`arduino-cli`)
je nainstalovaný lokálně v [tools/](../tools/), nezávisle na systémovém
Arduino IDE.

## Kompilace

```
tools\arduino-cli.exe --config-file tools\arduino-cli.yaml compile ^
  --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=default" ^
  --output-dir build ^
  firmware
```

Zkompilované binárky jsou v [build/](../build/) (`firmware.ino.bin`,
`firmware.ino.merged.bin` = kompletní obraz včetně bootloaderu a
partition table, vhodný pro přímé nahrání).

## Nahrání přes USB

Připoj ESP32-C3 Super Mini přes USB-C, zjisti port (Windows Správce
zařízení, obvykle `COMx`), pak:

```
tools\arduino-cli.exe --config-file tools\arduino-cli.yaml upload ^
  --fqbn "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=default" ^
  --port COMx ^
  --input-dir build ^
  firmware
```

Deska se musí propnout do bootloader módu, pokud upload nenaběhne
automaticky (většina Super Mini klonů to zvládá autoreset, jinak
podržet BOOT při zapojení USB).

## Použité nastavení desky

- Deska: `esp32:esp32:esp32c3`
- USB CDC On Boot: **Enabled** (`CDCOnBoot=cdc`) - nutné, aby `Serial`
  byl nativní USB a `Serial0` (hardware UART0, GPIO20/21) zůstal volný
  pro CRSF komunikaci s ELRS přijímačem
- Partition Scheme: **Default 4MB with spiffs** - obsahuje dvě OTA app
  partition (potřeba pro aktualizaci firmware přes web UI)

## Známý stav

Poslední úspěšná kompilace: 1 102 567 B (84 %) programové paměti,
39 696 B (12 %) RAM. Viz [docs/README-status.md](README-status.md) pro
celkový přehled a co ještě chybí ověřit na reálném HW.
