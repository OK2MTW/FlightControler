# Cizí software v projektu (Third-party notices)

Licence projektu ([LICENSE](LICENSE), GNU GPL v3 nebo novější) platí
pro **vlastní kód projektu** a pro firmware jako celek. Knihovny jiných
autorů, se kterými se firmware sestavuje, zůstávají pod **svými
původními licencemi**. Všechny jsou s GPL-3.0 slučitelné (LGPL, MIT,
BSD, Apache-2.0) a nic z nich si projekt nepřivlastňuje.

The project's own code is licensed under GPL-3.0-or-later. The
libraries below keep their original licenses, all compatible with
GPL-3.0.

## Součást firmware (je v .bin)

| Komponenta | Verze | Licence | Zdroj |
|---|---|---|---|
| Arduino core for ESP32 (arduino-esp32) | 3.3.11 | LGPL-2.1 | <https://github.com/espressif/arduino-esp32> |
| ESP-IDF (součást arduino-esp32, vč. esp_https_server, NVS, OTA) | dle arduino-esp32 3.3.11 | Apache-2.0 | <https://github.com/espressif/esp-idf> |
| mbedTLS (HTTPS, součást ESP-IDF) | dle ESP-IDF | Apache-2.0 | <https://github.com/Mbed-TLS/mbedtls> |
| FreeRTOS (součást ESP-IDF) | dle ESP-IDF | MIT | <https://www.freertos.org> |
| lwIP (TCP/IP, součást ESP-IDF) | dle ESP-IDF | BSD-3-Clause | <https://savannah.nongnu.org/projects/lwip/> |
| Adafruit NeoPixel | 1.15.5 | LGPL-3.0 | <https://github.com/adafruit/Adafruit_NeoPixel> |
| ArduinoJson (Benoit Blanchon) | 7.4.3 | MIT | <https://github.com/bblanchon/ArduinoJson> |
| DShotRMT (derdoktor667) | 0.9.5 | MIT | <https://github.com/derdoktor667/DShotRMT> |

ESP-IDF obsahuje i další komponenty s vlastními licencemi. Úplný
přehled je v dokumentaci Espressifu:
<https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/COPYRIGHT.html>.

### LGPL (arduino-esp32, Adafruit NeoPixel)

Firmware je jeden staticky slinkovaný soubor. LGPL vyžaduje, aby si
uživatel mohl LGPL knihovnu upravit a firmware s ní znovu sestavit.
To je splněno tím, že **celý zdrojový kód projektu je veřejný** pod
GPL-3.0 a návod na sestavení je v [docs/build.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/build.md). Texty licencí
jsou v repozitářích uvedených výše a po instalaci toolchainu
(`tools/setup.ps1`) i v `tools/arduino-data` a `tools/arduino-user`.

## Jen nástroje pro vývoj (nejsou ve firmware)

| Nástroj | Licence | K čemu |
|---|---|---|
| arduino-cli | GPL-3.0 | kompilace (stahuje `tools/setup.ps1`, není v repozitáři) |
| playwright-core | Apache-2.0 | simulátor web UI a snímky obrazovky (`tools/websim`, instaluje npm) |

## Postupy a myšlenky z jiných projektů

Některá řešení jsou inspirovaná principy z open-source projektů
(INAV: kalibrace magnetometru, princip ANGLE regulátoru). Kód z nich
převzatý není, jde o vlastní implementaci podle obecně známých postupů.
Protokol CRSF je implementovaný podle veřejné dokumentace
(<https://github.com/tbs-fpv/tbs-crsf-spec>, ExpressLRS).
