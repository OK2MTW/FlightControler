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
//   2. failsafe (ztrata spojeni) prepisuje throttle/pitch/rudder
//   3. vyskovy strop muze pitch jen zpritnit (MIN), pri agresivnim
//      sestupu navic prepisuje throttle a rudder
// ---------------------------------------------------------------------
void stabilizerCompute(uint32_t nowMs, float dtS,
                        const uint16_t chIn[CRSF_NUM_CHANNELS],
                        uint16_t chOut[CRSF_NUM_CHANNELS],
                        const Settings &s,
                        const AhrsState &ahrsState,
                        bool linkOk,
                        SystemState &sysStateOut,
                        uint8_t &flightModeOut);
