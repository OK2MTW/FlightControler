#pragma once
#include <stdint.h>
#include "config.h"
#include "settings.h"
#include "ahrs.h"
#include "shared_state.h"

// ---------------------------------------------------------------------
// Hlavni mixer - kombinuje pilotni vstup, rezim (CH7/CH8), AHRS korekce,
// failsafe a vyskovy strop do vysledneho vystupniho ramce.
// Priorita (nejvic konzervativni / bezpecny vyhrava, viz docs/algorithm.md):
//   1. normalni rezim (OFF/FULL/ALT_BANK) + CH8 nouzova stabilizace
//   1b. ztrata signalu (vzdy, nezavisle na CH7 a nastaveni failsafe):
//      kniply pilota na vlastni neutraly (kalibrace gimbalu), vynucena
//      plna stabilizace (MODE_FULL), CH8 se ignoruje, gainy aspon
//      LINK_LOST_GAIN_FLOOR, motor vypnut
//   2. rozsireny failsafe (ztrata spojeni, lze vypnout) navic prepisuje
//      pitch/rudder - rizeny sestup v kruzich (motor vypnuty)
//   DISARM (arming.h): plyn -100, serva a stabilizace beze zmeny
//   3. vyskovy strop muze pitch jen zpritnit (MIN), pri agresivnim
//      sestupu navic prepisuje throttle a rudder
// ---------------------------------------------------------------------
void stabilizerCompute(uint32_t nowMs, float dtS,
                        const uint16_t chIn[CRSF_NUM_CHANNELS],
                        uint16_t chOut[CRSF_NUM_CHANNELS],
                        const Settings &s,
                        const AhrsState &ahrsState,
                        bool linkOk,
                        bool imuOk,
                        bool armed,
                        SystemState &sysStateOut,
                        uint8_t &flightModeOut);

// Posledni hodnoty regulatoru (pro detekci dosednuti, landing.h)
struct StabilizerDebug {
    float rollErrDeg = 0, pitchErrDeg = 0;
    float rollCorrPct = 0, pitchCorrPct = 0;
    bool rollPitchActive = false; // stabilizace roll/pitch prave zasahuje do vystupu
};
extern StabilizerDebug stabDebug;
