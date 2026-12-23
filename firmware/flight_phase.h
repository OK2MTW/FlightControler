#pragma once
#include <stdint.h>
#include "ahrs.h"

// ---------------------------------------------------------------------
// Fáze letu pro stabilizaci (od FW 1.8.0): v ruce / na zemi - start - let.
// Aby oba pilotované režimy šly použít od hodu po přistání:
//  - držení směru jen za letu (v ruce by si zapamatovalo starý směr a po
//    hodu dalo plnou směrovku),
//  - po hodu s motorem krátce drží příď nad vodorovnou (asistence startu).
// ---------------------------------------------------------------------
struct FlightPhaseInputs {
    bool armed = false;
    float enginePct = 0.0f;   // výkon motoru podle plynu pilota 0..100
    bool baroOk = false;
    float altitudeM = 0.0f;   // od místa ARM
};

class FlightPhase {
public:
    void update(uint32_t nowMs, const FlightPhaseInputs &in, const AhrsState &a);
    void reset() { *this = FlightPhase(); }
    bool airborne() const { return _airborne; }
    // 1 těsně po hodu, plynule klesá na 0; 0 = bez asistence
    float launchFactor() const { return _launchFactor; }

private:
    bool _airborne = false, _launch = false, _engineUsed = false, _prevArmed = false;
    bool _accHigh = false, _still = false;
    uint32_t _accSinceMs = 0, _launchMs = 0, _stillSinceMs = 0, _engineSinceMs = 0;
    float _launchFactor = 0.0f;
};

extern FlightPhase flightPhase;
