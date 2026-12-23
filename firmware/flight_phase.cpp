#include "flight_phase.h"
#include <math.h>

#define LAUNCH_ENGINE_PCT   20.0f  // hod s motorem: výkon aspoň tolik
#define LAUNCH_ACC_G         0.5f  // zrychlení vpřed (bez tíže) nad tímto ...
#define LAUNCH_ACC_MS        60    // ... tak dlouho = hod / rozjezd
#define LAUNCH_FULL_MS       3000  // plná asistence startu
#define LAUNCH_END_MS        5000  // do kdy plynule skončí
#define LAUNCH_AIRBORNE_MS   1500  // po hodu tak dlouho = letí
#define AIRBORNE_ALT_M       4.0f  // výška od místa ARM (i dolů ze svahu), motor už běžel
#define AIRBORNE_ALT_COLD_M  8.0f  // totéž bez motoru (větroň), rezerva na drift tlaku
#define NO_BARO_ENGINE_MS    5000  // bez barometru: motor běží tak dlouho = letí
#define LANDED_STILL_MS      3000  // klid u výšky ARM = na zemi

FlightPhase flightPhase;

void FlightPhase::update(uint32_t nowMs, const FlightPhaseInputs &in, const AhrsState &a) {
    if (in.armed && !_prevArmed) reset(); // nový start
    _prevArmed = in.armed;
    const bool engine = in.armed && in.enginePct > LAUNCH_ENGINE_PCT;
    if (!engine) _engineSinceMs = 0;
    else if (_engineSinceMs == 0) _engineSinceMs = nowMs | 1;
    if (engine) _engineUsed = true;

    // hod: souvislé zrychlení vpřed se zapnutým motorem
    if (!(engine && !_airborne && !_launch && a.forwardAccG > LAUNCH_ACC_G)) _accHigh = false;
    else if (!_accHigh) { _accHigh = true; _accSinceMs = nowMs; }
    else if (nowMs - _accSinceMs >= LAUNCH_ACC_MS) { _launch = true; _launchMs = nowMs; }

    _launchFactor = 0.0f;
    if (_launch) {
        const uint32_t t = nowMs - _launchMs;
        if (t >= LAUNCH_AIRBORNE_MS) _airborne = true;
        if (t >= LAUNCH_END_MS) _launch = false;
        else if (engine) // bez motoru příď nezvedat
            _launchFactor = t <= LAUNCH_FULL_MS ? 1.0f : (float)(LAUNCH_END_MS - t) / (LAUNCH_END_MS - LAUNCH_FULL_MS);
    }

    if (in.baroOk) {
        if (fabsf(in.altitudeM) > (_engineUsed ? AIRBORNE_ALT_M : AIRBORNE_ALT_COLD_M)) _airborne = true;
    } else if (_engineSinceMs != 0 && nowMs - _engineSinceMs > NO_BARO_ENGINE_MS) _airborne = true;

    // přistání: klid; ve výšce se příznak hned vrátí (ustálený klouzavý let)
    if (!a.still) _still = false;
    else if (!_still) { _still = true; _stillSinceMs = nowMs; }
    else if (nowMs - _stillSinceMs >= LANDED_STILL_MS && !engine) { _airborne = false; _launch = false; }
}
