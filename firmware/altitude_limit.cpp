#include "altitude_limit.h"

#define ALT_LIMIT_MAX_PITCH_DEG (-45.0f)
#define ALT_LIMIT_MIN_T_REMAINING_S 1.0f

AltitudeLimitController altitudeLimitController;

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void AltitudeLimitController::update(uint32_t nowMs, float altitudeM, float climbRateMs, const Settings &s) {
    float dtS = (_lastUpdateMs == 0) ? 0.0f : (nowMs - _lastUpdateMs) / 1000.0f;
    _lastUpdateMs = nowMs;

    if (!s.altLimitEnabled || !s.cal.selfcheckValid) {
        _aggressive = false;
        _pitchTargetDeg = 0.0f;
        _rudderPercent = 0.0f;
        return;
    }

    // mekky strop - P regulator, aktivni vzdy nad max_altitude
    float softBias = 0.0f;
    if (altitudeM >= s.maxAltitudeM) {
        softBias = -s.kAlt * (altitudeM - s.maxAltitudeM);
        softBias = clampf(softBias, ALT_LIMIT_MAX_PITCH_DEG, 0.0f);
    }

    bool triggerCondition = (altitudeM > s.maxAltitudeM) && (climbRateMs >= s.altLimitClimbThresholdMs);

    if (!_aggressive && triggerCondition) {
        _aggressive = true;
        _aggressiveStartMs = nowMs;
        _pitchTargetDeg = softBias; // bumpless start - navazuje na mekky strop
    }

    if (_aggressive) {
        float elapsedS = (nowMs - _aggressiveStartMs) / 1000.0f;
        float tRemaining = s.altLimitTimeBudgetS - elapsedS;
        if (tRemaining < ALT_LIMIT_MIN_T_REMAINING_S) tRemaining = ALT_LIMIT_MIN_T_REMAINING_S;

        float altitudeExcess = altitudeM - s.maxAltitudeM;
        if (altitudeExcess < 0) altitudeExcess = 0;
        float requiredSinkMs = altitudeExcess / tRemaining;
        float currentSinkMs = -climbRateMs; // kladne = klesa
        float rateError = requiredSinkMs - currentSinkMs;

        if (dtS > 0.0f) {
            _pitchTargetDeg -= s.kpDescent * rateError * dtS;
        }
        _pitchTargetDeg = clampf(_pitchTargetDeg, ALT_LIMIT_MAX_PITCH_DEG, 0.0f);
        _rudderPercent = s.rudderAltLimitPct;

        // ukonceni: vyska pod max_altitude - hystereze
        if (altitudeM < s.maxAltitudeM - s.altLimitHysteresisM) {
            _aggressive = false;
        }
    }

    if (!_aggressive) {
        _pitchTargetDeg = softBias;
        _rudderPercent = 0.0f;
    }
}
