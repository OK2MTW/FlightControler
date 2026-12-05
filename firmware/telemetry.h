#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
// Sestaveni a odeslani CRSF telemetrickych ramcu smerem k ELRS
// prijimaci (viz docs/functional-spec.md - "Telemetrie").
//
// POZOR: format payloadu CRSF_FRAMETYPE_BARO_ALTITUDE (0x09) neni v
// oficialni CRSF specifikaci tak pevne zdokumentovan jako RC_CHANNELS
// nebo ATTITUDE - implementace nize odpovida nejcastejsi verejne
// dokumentovane variante (ELRS/EdgeTX), ale PRED PRVNIM POUZITIM
// DOPORUCUJI OVERIT zobrazeni na konkretnim vysilaci/EdgeTX verzi.
// Tento ramec je jen informativni telemetrie pro pilota - stabilizator
// sam pro vyskovy strop pouziva primo BMP280 (baro.h), takze pripadna
// nepresnost formatu neovlivni bezpecnostni funkce.
// ---------------------------------------------------------------------
void telemetrySendAttitude(HardwareSerial &port, float rollDeg, float pitchDeg);
void telemetrySendBaroAltitude(HardwareSerial &port, float altitudeM, float climbRateMs);
