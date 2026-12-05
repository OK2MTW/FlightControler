#pragma once
#include <stdint.h>
#include "settings.h"

// ---------------------------------------------------------------------
// Vyskovy strop (geofence) - viz docs/functional-spec.md a
// docs/algorithm.md. Dve urovne:
//  - mekky strop: vzdy aktivni nad max_altitude, mirna nose-down korekce
//    umerna prekroceni (P regulator, kAlt)
//  - razantni sestup: pri soubehu climbRate >= threshold A altitude nad
//    max_altitude - adaptivni uhel (integracni regulator smerem ke
//    strmejsimu klesani), motor vypnut, cilovy prumer kruhu pres rudder.
//    Uhel je omezen na max 45 grad (bezpecnostni strop, needitovatelny).
// Vyzaduje platnou kalibraci (cal.selfcheckValid), jinak neaktivni.
// ---------------------------------------------------------------------
class AltitudeLimitController {
public:
    void update(uint32_t nowMs, float altitudeM, float climbRateMs, const Settings &s);

    bool aggressiveActive() const { return _aggressive; }
    // Cilovy pitch uhel (stupne, <=0). Kombinuje se s ostatnimi zdroji
    // jako MIN (vice zaporne = strmejsi klesani vitezi) - viz stabilizer.cpp.
    float pitchTargetDeg() const { return _pitchTargetDeg; }
    bool throttleOverrideActive() const { return _aggressive; }
    int16_t rudderOverridePercent() const { return (int16_t)_rudderPercent; }

private:
    bool _aggressive = false;
    uint32_t _aggressiveStartMs = 0;
    uint32_t _lastUpdateMs = 0;
    float _pitchTargetDeg = 0.0f;
    float _rudderPercent = 0.0f;
};

extern AltitudeLimitController altitudeLimitController;
