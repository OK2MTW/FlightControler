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
//   1. pilotovane rezimy (OFF/FULL/ALT_BANK): priorita pilota, plynuly
//      navrat naklonu, sklon jen tlumeni a meze, FULL navic drzi smer
//   1a. CH8 Zachrana: kniply na vlastni neutraly, plne gainy, drzi naklon
//      i sklon (pric dolu o rescue_pitch); motor vypnuty, dokud se model
//      srovnava, pak plyn pilota nejvys rescue_throttle (od FW 1.3.7)
//   1b. ztrata signalu (vzdy, nezavisle na CH7 a nastaveni failsafe):
//      kniply pilota na vlastni neutraly (kalibrace gimbalu), vynucena
//      plna stabilizace (MODE_FULL), CH8 se ignoruje, gainy aspon
//      LINK_LOST_GAIN_FLOOR, motor vypnut
//   2. rozsireny failsafe (ztrata spojeni, lze vypnout) navic prepisuje
//      pitch/rudder - rizeny sestup v kruzich (motor vypnuty)
//   1c. Auto Trim (CH9, autotrim.h): jako Zachrana, ale plyn pilota beze
//      zmeny; kanaly vsech rezimu navic dostanou korekci Auto Trimu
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

// Posledni hodnoty regulatoru (pro detekci dosednuti, landing.h, a Monitor
// ve web UI)
struct StabilizerDebug {
    float rollErrDeg = 0, pitchErrDeg = 0;
    float rollCorrPct = 0, pitchCorrPct = 0;
    bool rollPitchActive = false; // stabilizace roll/pitch prave zasahuje do vystupu
    // od FW 1.3.5 (Monitor)
    bool active = false;          // rezim stabilizuje (ne Vypnuto / kalibrace)
    float kRoll = 1, kPitch = 1, kYaw = 1; // priorita pilota (1 = plna korekce)
    float rudCorrPct = 0;         // korekce smerovky
    float rollTargetDeg = 0;      // cilovy naklon (navrat, oprava smeru)
    bool hdgHold = false;         // Vyrovnani + smer drzi smer
    float hdgErrDeg = 0;          // odchylka od drzeneho smeru
    bool rescueMotorOn = false;   // Zachrana: model srovnany, motor smi (do rescue_throttle)
    // od FW 1.8.0
    bool spinRecovery = false;    // automaticka stabilizace zastavuje vyvrtku
    float launchFactor = 0;       // asistence startu 0..1
    // od FW 1.4.0 (Auto Trim, autotrim.h) - index StabAxis
    float trimCorrPct[AXIS_COUNT] = {0, 0, 0, 0};    // korekce stabilizace na vystupu kanalu
    float trimAppliedPct[AXIS_COUNT] = {0, 0, 0, 0}; // prictena Auto Trim korekce
};
extern StabilizerDebug stabDebug;
