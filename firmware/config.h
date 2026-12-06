#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Piny (viz docs/pinout.md)
// ---------------------------------------------------------------------
#define PIN_UART_ELRS_RX   20  // v2: sdíleno CRSF i SBUS (přepínatelné ve web UI)
#define PIN_UART_ELRS_TX   21  // telemetrie, jen CRSF režim
#define PIN_UART_PWM_RX    2
#define PIN_UART_PWM_TX    3

#define PIN_I2C_SDA        8   // v2: celý GY-86 (MPU-6050+HMC5883L+MS5611)
#define PIN_I2C_SCL        9

#define PIN_BATT_ADC       0   // ADC1_0 - v2.4: měření napětí baterie přes odporový dělič, viz battery.h
#define PIN_SPARE_1        1   // ADC1_1 - rezerva
#define PIN_DSHOT_ESC      4   // v2.2: ESC výstup (throttle, CH3) - DShot300/600 NEBO standardní PWM (v2.3), viz DshotMode
#define PIN_SPARE_7        7   // rezerva
#define PIN_SPARE_10       10  // rezerva, bez ADC

// v2.3: přímý PWM výstup pro 4 servo kanály (viz settings.h ServoOutputMode
// OUTPUT_DIRECT_PWM) - alternativa k CRSF rámci pro Matek převodník.
// GP2/GP3 se v tomto režimu NEPOUŽÍVAJÍ jako UART k Matek (ten se v tomto
// režimu vůbec nezapojuje) - viz firmware.ino, volba vyžaduje restart.
// GP5/GP6 jsou jinak nepoužité rezervy (dříve SPI v1).
#define PIN_DIRECT_PWM_AILERON_L 2
#define PIN_DIRECT_PWM_AILERON_R 3
#define PIN_DIRECT_PWM_ELEVATOR  5
#define PIN_DIRECT_PWM_RUDDER    6

// ---------------------------------------------------------------------
// CRSF
// ---------------------------------------------------------------------
#define CRSF_BAUDRATE      420000
#define CRSF_NUM_CHANNELS  16
#define CRSF_CHANNEL_MIN   172
#define CRSF_CHANNEL_MID   992
#define CRSF_CHANNEL_MAX   1811
#define CRSF_MAX_FRAME_LEN 64

// ---------------------------------------------------------------------
// SBUS (alternativní vstupní protokol, viz sbus.h)
// ---------------------------------------------------------------------
#define SBUS_BAUDRATE      100000

// ---------------------------------------------------------------------
// Časování real-time smyčky
// ---------------------------------------------------------------------
#define RT_LOOP_HZ         500   // v2: zvýšeno z 250Hz dle požadavku na GY-86
#define RT_LOOP_PERIOD_MS  (1000 / RT_LOOP_HZ)
#define RT_WATCHDOG_MS     300   // pokud RT task nenakrmí watchdog do 300ms (150x perioda smyčky), dojde k resetu

// Telemetrie (jen v CRSF režimu)
#define TELEMETRY_ATTITUDE_HZ 10

// ---------------------------------------------------------------------
// Sdílená data mezi RT taskem a web/WiFi taskem musí být chráněna
// mutexem s KRÁTKOU kritickou sekcí (jen memcpy malé struktury) -
// RT task nikdy nesmí čekat na mutex donekonečna, viz shared_state.h.
// ---------------------------------------------------------------------
#define SETTINGS_MUTEX_RT_WAIT_TICKS 0   // RT task nikdy neblokuje na mutexu

// ---------------------------------------------------------------------
// Automatické vypnutí WiFi AP (viz functional-spec.md, shared_state.h)
// ---------------------------------------------------------------------
#define WIFI_AUTO_OFF_MS            (5UL * 60UL * 1000UL) // 5 minut od startu
#define WIFI_AUTO_OFF_THROTTLE_PCT  15    // nebo throttle > 15 % výkonu
#define WIFI_AUTO_OFF_THROTTLE_HOLD_MS 2000 // ... souvisle aspoň 2 s
#define WIFI_GESTURE_STICK_THRESH   (-95) // gesto pro opětovné zapnutí: throttle+aileronL/R+elevator+rudder <= tato hodnota

// ---------------------------------------------------------------------
// Stavová LED (status_led.h) - práh pohybu pro rozlišení "model v klidu
// na zemi" vs. "za letu" (viz WiFi/žlutá-červená indikace).
// ---------------------------------------------------------------------
#define LED_MOVEMENT_GYRO_DPS_THRESH 15.0f

// ---------------------------------------------------------------------
// Verze firmware (datum+čas kompilace) - jen pro vizuální potvrzení ve
// web UI (záložka "FW update"), že USB/OTA update skutečně nahrál nový
// obraz (jinak to není z venku poznat, obraz vypadá/chová se stejně).
// ---------------------------------------------------------------------
#define FW_BUILD_INFO (__DATE__ " " __TIME__)

// Verze FW "ETAPA.FUNKCE.OPRAVA" (např. 1.2.3) pro porovnání s nejnovějším
// vydáním na GitHubu (aplikace). Zdroj je soubor VERSION v kořeni repa,
// tools/build.ps1 ji zapíše do fw_version.h (stejné jméno má OTA balíček).
// Build mimo skript (Arduino IDE) -> "dev".
#if __has_include("fw_version.h")
#include "fw_version.h"
#endif
#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif
