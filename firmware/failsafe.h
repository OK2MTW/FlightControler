#pragma once
#include <stdint.h>
#include "settings.h"

// ---------------------------------------------------------------------
// Rozsireny failsafe (rizeny sestup v kruzich) pri ztrate spojeni
// RX <-> vysilac - viz docs/functional-spec.md a docs/algorithm.md.
// Stavi na zakladni stabilizaci bez signalu (stabilizer.cpp), ktera
// bezi vzdy; tento modul pridava cilovy pitch, krouzeni smerovkou a
// omezeny plyn s casovym limitem. Lze vypnout ve web UI.
// Throttle hodnoty jsou ve skale "vykon motoru" 0..100% (0=vypnuto),
// viz crsf.h enginePercentToStickPercent/stickPercentToEnginePercent.
// Vyzaduje platnou kalibraci (cal.selfcheckValid) - bez ni neaktivni.
// ---------------------------------------------------------------------
class FailsafeController {
public:
    // linkOk = CRSF ramce prichazeji v ramci timeoutu.
    // lastKnownThrottleStickPercent = posledni znama hodnota throttle
    // (stick skala -100..100) predtim, nez spojeni vypadlo.
    void update(uint32_t nowMs, bool linkOk, int16_t lastKnownThrottleStickPercent, const Settings &s);

    bool active() const { return _active; }
    int16_t throttleStickPercent() const { return _throttleStickPercent; }
    float pitchTargetDeg() const { return _pitchTargetDeg; }
    int16_t rudderOverridePercent() const { return _rudderPercent; }

private:
    bool _active = false;
    uint32_t _activatedAtMs = 0;
    float _entryEnginePercent = 0;
    int16_t _throttleStickPercent = -100;
    float _pitchTargetDeg = 0;
    int16_t _rudderPercent = 0;
};

extern FailsafeController failsafeController;
