#include "failsafe.h"
#include "crsf.h"

FailsafeController failsafeController;

void FailsafeController::update(uint32_t nowMs, bool linkOk, int16_t lastKnownThrottleStickPercent,
                                 const Settings &s) {
    if (!s.failsafeEnabled || !s.cal.selfcheckValid) {
        // Bez kalibrace nebo pri vypnuti ve web UI se rozsireny failsafe
        // (rizeny sestup) neaktivuje. Zakladni stabilizace pri ztrate
        // signalu (kniply na stred, plna stabilizace, motor vypnut) bezi
        // v stabilizer.cpp vzdy.
        _active = false;
        _pitchTargetDeg = 0.0f;
        _rudderPercent = 0;
        return;
    }

    if (linkOk) {
        _active = false;
        _pitchTargetDeg = 0.0f;
        _rudderPercent = 0;
        return;
    }

    if (!_active) {
        // hrana aktivace - zapamatuj vstupni throttle
        _active = true;
        _activatedAtMs = nowMs;
        _entryEnginePercent = stickPercentToEnginePercent(lastKnownThrottleStickPercent);
    }

    uint32_t elapsedMs = nowMs - _activatedAtMs;
    if (elapsedMs < (uint32_t)(s.failsafeThrottleTimeoutS * 1000.0f)) {
        float enginePercent = _entryEnginePercent;
        if (enginePercent > s.failsafeThrottleCapPct) enginePercent = s.failsafeThrottleCapPct;
        _throttleStickPercent = enginePercentToStickPercent(enginePercent);
    } else {
        _throttleStickPercent = enginePercentToStickPercent(0); // motor vypnut
    }

    _pitchTargetDeg = s.failsafePitchTargetDeg;
    _rudderPercent = (int16_t)s.rudderFailsafePct;
}
