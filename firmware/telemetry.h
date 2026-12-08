#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
// CRSF telemetrie směrem k ELRS přijímači (jen v CRSF režimu - SBUS je
// jednosměrný). Viz docs/functional-spec.md "Telemetrie".
//
// Do linky k přijímači jdou dva zdroje rámců:
//  1) rámce od Matek převodníku (např. 0x08 baterie, GPS z jeho AUX UART)
//     - přeposílají se beze změny přes telemetryForward();
//  2) vlastní rámce modulu (telemetryUpdate()) - vše, co modul měří a má
//     podle konfigurace zapnuté:
//       0x1E ATTITUDE      roll, pitch (IMU) + yaw = kurz z kompasu
//                          (jen při platné kalibraci kompasu, jinak 0)
//       0x09 BARO_ALTITUDE výška + stoupání (MS5611), perioda baroRateHz
//       0x08 BATTERY       napětí z děliče na GP0 (jen battAdcEnabled)
//       0x21 FLIGHT_MODE   text: režim stabilizace / FAILSAFE / ...
//
// Aby spolu nekolidovaly:
//  - Každý rámec se zapisuje celý najednou z RT tasku (jediné vlákno,
//    které do UART píše) - bajty dvou rámců se nikdy nepromíchají.
//  - Typ rámce, který posílá Matek, má přednost: vlastní rámec stejného
//    typu se neposílá, dokud Matek ten typ posílá (+ TELEM_EXTERNAL_HOLD_MS
//    po posledním). Jinak by vysílač ukazoval střídavě dvě různé hodnoty
//    (typicky 0x08 baterie - Matek VBAT vs. dělič na GP0).
//  - Vlastní rámce: max. 1 rámec na průchod RT smyčkou a min. odstup
//    TELEM_MIN_GAP_MS, round-robin podle splatnosti - linka se nezahltí.
//  - Zápis jen pokud se celý rámec vejde do volného místa TX bufferu UART,
//    jinak se rámec zahodí (počítadlo dropped) - RT smyčka nikdy nečeká.
//
// Kompas (HMC5883L) je zde POUZE informace pro pilota - stabilizace ani
// rudder ho nepoužívají (rudder tlumí jen rychlost otáčení z gyra).
// ---------------------------------------------------------------------

#define TELEM_EXTERNAL_HOLD_MS 3000  // jak dlouho po posledním rámci od Matek má jeho typ přednost
#define TELEM_MIN_GAP_MS       4     // min. odstup vlastních rámců (420 kBd: 64 B rámec ~1.5 ms)
#define TELEM_BATTERY_HZ       2
#define TELEM_FLIGHT_MODE_HZ   2

struct TelemetryInputs {
    bool imuOk = false;
    float rollDeg = 0, pitchDeg = 0;
    bool headingValid = false;   // kompas OK a zkalibrovaný
    float headingDeg = 0;        // 0-360
    bool baroOk = false;
    float altitudeM = 0, climbRateMs = 0;
    uint8_t baroRateHz = 5;
    bool battActive = false;     // GP0 dělič zapnutý (battAdcEnabled) a měří
    float battVoltage = 0;
    bool linkOk = false;
    uint8_t sysState = 0;        // SystemState (shared_state.h)
    uint8_t flightMode = 0;      // FlightMode (settings.h)
    bool armed = false;          // arming.h
    bool calReady = false;       // kalibrace pro ARM OK (jinak "NO SC")
    uint8_t autotrimFm = 0;      // AutoTrimController::fmState (0 nic, 1 běží, 2 OK, 3 částečně, 4 chyba)
};

struct TelemetryStats {
    uint32_t ownFrames = 0;      // odeslané vlastní rámce
    uint32_t fwdFrames = 0;      // přeposlané rámce od Matek
    uint32_t dropped = 0;        // zahozené (plný TX buffer)
    uint32_t suppressed = 0;     // vlastní rámce vynechané kvůli stejnému typu od Matek
};

// Přepošle rámec od Matek převodníku k přijímači a zapamatuje si jeho typ
// (ten pak má přednost před vlastním rámcem stejného typu).
void telemetryForward(HardwareSerial &port, uint8_t type, const uint8_t *payload, uint8_t len, uint32_t nowMs);

// Volat každý průchod RT smyčkou (jen v CRSF režimu) - pošle nejvýš jeden
// splatný vlastní rámec.
void telemetryUpdate(HardwareSerial &port, const TelemetryInputs &in, uint32_t nowMs);

const TelemetryStats &telemetryStats();
