#pragma once
#include <stdint.h>
#include "settings.h"

// ---------------------------------------------------------------------
// Výstup ESC pro throttle (CH3, GPIO4, viz config.h PIN_DSHOT_ESC) -
// NEZÁVISLÝ na ServoOutputMode (settings.h) - funguje stejně, ať už je
// zbytek serv řízen přes Matek převodník, nebo přímým PWM (viz
// docs/functional-spec.md "plná kombinace"). Tři možné režimy:
//   DSHOT_OUT_OFF          - výstup vypnutý
//   DSHOT_OUT_300/600      - digitální DShot (RMT hardware, DShotRMT knihovna)
//   DSHOT_OUT_PWM          - standardní servo/ESC PWM (50Hz, LEDC)
// Jednosměrné ve všech případech (bez eRPM/zpětné telemetrie).
//
// Throttle hodnota u DShot režimů používá "výkon motoru" škálu 0..100%
// (viz crsf.h stickPercentToEnginePercent); u PWM režimu se posílá přímo
// stick škála -100..100 -> 1000..2000us (stejná konvence jako CRSF).
// ---------------------------------------------------------------------

// (Re)inicializuje ESC výstup dle zvoleného režimu. Bezpečné volat
// opakovaně (i každý cyklus) - reinicializuje jen při skutečné změně
// režimu. off = uvolní RMT/LEDC prostředky.
void dshotEscApply(DshotMode mode);

// Odešle throttle (stick škála -100..100, stejná jako CRSF kanály).
// No-op, pokud je výstup vypnutý (dshotEscApply(DSHOT_OUT_OFF)).
void dshotEscSendThrottle(int16_t throttleStickPercent);

// Požádá o jedno pípnutí ESC (DShot BEACON příkaz, motor se netočí).
// Odešle se při nejbližším dshotEscSendThrottle() místo throttle rámce,
// ale JEN pokud je throttle na nule (motor stojí) - jinak se zahodí.
// U PWM/vypnutého výstupu no-op.
void dshotEscRequestBeacon();

void dshotEscSetReversed(bool reversed);
bool dshotEscActive();
