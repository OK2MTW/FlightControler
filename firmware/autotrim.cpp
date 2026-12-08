#include "autotrim.h"
#include "crsf.h"
#include "gimbal_cal.h"
#include <math.h>

AutoTrimController autoTrim;

// Odhad - v letu neověřeno (ladit po prvních letech, viz docs/algorithm.md).
#define AT_STICK_DEADBAND_PCT   5.0f  // knipl dál od neutrálu = pilot zasáhl (jako stabilizer.cpp)
#define AT_PITCH_HOLD_MAX_DEG  10.0f  // držený sklon nejvýš tak daleko od reference
#define AT_CALM_ROLL_DEG        8.0f  // klid: náklon od reference do
#define AT_CALM_PITCH_DEG       8.0f  //       sklon od drženého do
#define AT_CALM_RATE_DPS       15.0f  //       rotace všech os pod (jako INAV servo_autotrim_rotation_limit)
#define AT_UPSET_ROLL_DEG      30.0f  // přerušit: náklon od reference nad
#define AT_UPSET_PITCH_DEG     25.0f  //           sklon od drženého nad
#define AT_UPSET_RATE_DPS      60.0f  //           rotace nad
#define AT_SETTLE_MS            700   // tak dlouho klid, než se začne měřit
#define AT_LEVEL_MAX_MS        2500   // nejdéle na ustálení
#define AT_MEASURE_MS          2500   // nasbíraný klidný čas měření (INAV AUTOTRIM 2 s)
#define AT_MEASURE_MAX_MS      4000   // nejdéle na měření
#define AT_TOTAL_MAX_MS       12000   // celý běh nejdéle (model nesmí uletět)
#define AT_ALT_HYST_M           5.0f  // přerušit pod autotrim_min_alt - tolik
#define AT_STEP_MAX_PCT        10.0f  // největší změna korekce za jeden běh
#define AT_THROTTLE_TOL_PCT    10.0f  // povolený rozptyl výkonu motoru během měření
#define AT_GLIDE_ENGINE_PCT     5.0f  // do tohoto výkonu = bez motoru (klouzání)
#define AT_SHOW_RESULT_MS      3000   // výsledek v FM po konci

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float autoTrimPct(const Settings &s, uint8_t axis, float enginePct) {
    if (axis >= AXIS_COUNT) return 0.0f;
    if (!s.hasAilerons && (axis == AXIS_AILERON_L || axis == AXIS_AILERON_R)) return 0.0f;
    const uint8_t bit = (uint8_t)(1u << axis);
    if (!(s.cal.neutralValidMask & bit)) return 0.0f;
    const AutoTrimData &t = s.trim;
    const bool g = (t.glideMask & bit) != 0;
    const bool p = (t.powerMask & bit) != 0;
    if (g && p) {
        const float pe = t.powerEnginePct[axis];
        if (!(pe > 0.0f)) return t.powerPct[axis];
        const float e = clampf(enginePct, 0.0f, pe);
        return t.glidePct[axis] + (t.powerPct[axis] - t.glidePct[axis]) * (e / pe);
    }
    if (g) return t.glidePct[axis];
    if (p) return t.powerPct[axis];
    return 0.0f;
}

bool autoTrimSticksCentered(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s) {
    const uint8_t req = requiredNeutralMask(s.hasAilerons);
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        const uint8_t bit = (uint8_t)(1u << a);
        if (!(req & bit)) continue;
        if (!(s.cal.neutralValidMask & bit)) return false;
        const float d = (float)(crsfToPercent(chIn[axisChannel(s.map, a) - 1]) - crsfToPercent(s.cal.neutral[a]));
        if (fabsf(d) >= AT_STICK_DEADBAND_PCT) return false;
    }
    return true;
}

void autoTrimClearAxes(Settings &s, uint8_t axisMask) {
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        if (!(axisMask & (1u << a))) continue;
        s.trim.glidePct[a] = 0.0f;
        s.trim.powerPct[a] = 0.0f;
        s.trim.powerEnginePct[a] = 0.0f;
    }
    s.trim.glideMask &= (uint8_t)~axisMask;
    s.trim.powerMask &= (uint8_t)~axisMask;
}

bool autoTrimCarryOver(const Settings &oldS, Settings &newS) {
    newS.trim = oldS.trim;
    uint8_t m = 0;
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        const uint8_t bit = (uint8_t)(1u << a);
        if (axisChannel(oldS.map, a) != axisChannel(newS.map, a) ||
            oldS.reverse[a] != newS.reverse[a] ||
            oldS.cal.endpointMin[a] != newS.cal.endpointMin[a] ||
            oldS.cal.endpointMax[a] != newS.cal.endpointMax[a] ||
            oldS.cal.neutral[a] != newS.cal.neutral[a] ||
            (oldS.cal.neutralValidMask & bit) != (newS.cal.neutralValidMask & bit)) {
            m |= bit;
        }
    }
    if (oldS.hasAilerons != newS.hasAilerons) m |= (uint8_t)((1u << AXIS_AILERON_L) | (1u << AXIS_AILERON_R));
    const bool had = ((newS.trim.glideMask | newS.trim.powerMask) & m) != 0;
    autoTrimClearAxes(newS, m);
    return had;
}

void AutoTrimController::setPhase(AutoTrimPhase p, uint32_t nowMs) {
    _phase = p;
    _phaseMs = nowMs;
    _lastMs = nowMs;
    _calm = false;
    resetAccum();
}

void AutoTrimController::resetAccum() {
    for (int a = 0; a < AXIS_COUNT; a++) _sum[a] = 0.0f;
    _engSum = 0.0f;
    _engMin = _engMax = 0.0f;
    _n = 0;
    _calmTimeMs = 0;
}

void AutoTrimController::finish(AutoTrimResult r, uint32_t nowMs) {
    _result = r;
    _phase = AT_IDLE;
    _endMs = nowMs;
    _lastPower = _power;
    _seq++;
}

void AutoTrimController::fail(AutoTrimResult err, uint32_t nowMs) {
    if (rudderPhase()) {
        // křidélka a výškovka už jsou hotové a platí
        _detail = err;
        finish(AT_RES_PARTIAL, nowMs);
    } else {
        _detail = AT_RES_NONE;
        finish(err, nowMs);
    }
}

void AutoTrimController::applyAxis(Settings &s, uint8_t axis, float measuredPct) {
    float d = clampf(measuredPct, -AT_STEP_MAX_PCT, AT_STEP_MAX_PCT);
    if (d != measuredPct) _limited = true;
    // Výstup v měření už obsahoval dosavadní korekci (pro tento výkon) -
    // naměřená korekce stabilizace je to, co ještě chybělo.
    float v = autoTrimPct(s, axis, _power ? _engAvg : 0.0f) + d;
    if (v > AUTOTRIM_MAX_PCT) { v = AUTOTRIM_MAX_PCT; _limited = true; }
    if (v < -AUTOTRIM_MAX_PCT) { v = -AUTOTRIM_MAX_PCT; _limited = true; }
    const uint8_t bit = (uint8_t)(1u << axis);
    if (_power) {
        s.trim.powerPct[axis] = v;
        s.trim.powerEnginePct[axis] = _engAvg;
        s.trim.powerMask |= bit;
    } else {
        s.trim.glidePct[axis] = v;
        s.trim.glideMask |= bit;
    }
}

uint8_t AutoTrimController::fmState(uint32_t nowMs) const {
    if (active()) return 1;
    if (_seq == 0 || nowMs - _endMs >= AT_SHOW_RESULT_MS) return 0;
    if (_result == AT_RES_OK || _result == AT_RES_LIMITED) return 2;
    if (_result == AT_RES_PARTIAL) return 3;
    return 4;
}

void AutoTrimController::update(uint32_t nowMs, const AutoTrimInputs &in, Settings &s, bool &changed) {
    changed = false;
    const bool rising = in.switchHigh && !_prevSwitch;
    _prevSwitch = in.switchHigh;

    if (_phase == AT_IDLE) {
        if (!rising) return;
        _detail = AT_RES_NONE;
        _power = false;
        if (!in.armed || !in.linkOk || in.rescue || in.altLimitActive || !in.imuOk ||
            !in.calOk || !in.sticksCentered) {
            finish(AT_ERR_NOT_READY, nowMs);
            return;
        }
        if (!in.baroOk || in.altitudeM < s.autotrimMinAltM) {
            finish(AT_ERR_ALT, nowMs);
            return;
        }
        _startMs = nowMs;
        _limited = false;
        _engAvg = 0.0f;
        _pitchTargetDeg = clampf(in.ahrs.pitchDeg, s.cal.refPitchDeg - AT_PITCH_HOLD_MAX_DEG,
                                 s.cal.refPitchDeg + AT_PITCH_HOLD_MAX_DEG);
        setPhase(AT_LEVEL, nowMs);
        return;
    }

    // --- běží: přerušení (pilot a bezpečnost mají vždy přednost) ---
    if (!in.switchHigh) { fail(AT_ERR_SWITCH, nowMs); return; }
    if (!in.armed || !in.linkOk || in.rescue || in.altLimitActive || !in.imuOk) { fail(AT_ERR_ABORT, nowMs); return; }
    if (!in.sticksCentered) { fail(AT_ERR_STICK, nowMs); return; }
    if (!in.baroOk || in.altitudeM < s.autotrimMinAltM - AT_ALT_HYST_M) { fail(AT_ERR_ALT, nowMs); return; }

    const float rollDev = fabsf(in.ahrs.rollDeg - s.cal.refRollDeg);
    const float pitchDev = fabsf(in.ahrs.pitchDeg - _pitchTargetDeg);
    const float maxRate = fmaxf(fabsf(in.ahrs.rollRateDps),
                          fmaxf(fabsf(in.ahrs.pitchRateDps), fabsf(in.ahrs.yawRateDps)));
    if (rollDev > AT_UPSET_ROLL_DEG || pitchDev > AT_UPSET_PITCH_DEG || maxRate > AT_UPSET_RATE_DPS) {
        fail(AT_ERR_UPSET, nowMs);
        return;
    }
    if (nowMs - _startMs > AT_TOTAL_MAX_MS) { fail(AT_ERR_CALM, nowMs); return; }

    const bool calm = rollDev < AT_CALM_ROLL_DEG && pitchDev < AT_CALM_PITCH_DEG && maxRate < AT_CALM_RATE_DPS;
    const uint32_t dtMs = nowMs - _lastMs;
    _lastMs = nowMs;

    switch (_phase) {
    case AT_LEVEL:
    case AT_RUD_LEVEL:
        if (!calm) {
            _calm = false;
        } else if (!_calm) {
            _calm = true;
            _calmSinceMs = nowMs;
        } else if (nowMs - _calmSinceMs >= AT_SETTLE_MS) {
            setPhase(_phase == AT_LEVEL ? AT_MEASURE : AT_RUD_MEASURE, nowMs);
            return;
        }
        if (nowMs - _phaseMs > AT_LEVEL_MAX_MS) fail(AT_ERR_CALM, nowMs);
        return;

    case AT_MEASURE:
    case AT_RUD_MEASURE: {
        if (calm) {
            for (int a = 0; a < AXIS_COUNT; a++) _sum[a] += in.corrPct[a];
            _engSum += in.enginePct;
            if (_n == 0) _engMin = _engMax = in.enginePct;
            if (in.enginePct < _engMin) _engMin = in.enginePct;
            if (in.enginePct > _engMax) _engMax = in.enginePct;
            _n++;
            _calmTimeMs += dtMs;
        }
        if (_n > 0 && _engMax - _engMin > AT_THROTTLE_TOL_PCT) { fail(AT_ERR_THROTTLE, nowMs); return; }
        if (_calmTimeMs >= AT_MEASURE_MS && _n > 0) {
            const float eng = _engSum / (float)_n;
            if (_phase == AT_MEASURE) {
                _power = eng > AT_GLIDE_ENGINE_PCT;
                _engAvg = eng;
                if (s.hasAilerons) {
                    applyAxis(s, AXIS_AILERON_L, _sum[AXIS_AILERON_L] / (float)_n);
                    applyAxis(s, AXIS_AILERON_R, _sum[AXIS_AILERON_R] / (float)_n);
                }
                applyAxis(s, AXIS_ELEVATOR, _sum[AXIS_ELEVATOR] / (float)_n);
                changed = true;
                _dirty = true;
                setPhase(AT_RUD_LEVEL, nowMs);
            } else {
                // směrovka musí být změřená ve stejném bodě plynu
                if ((!_power && eng > AT_GLIDE_ENGINE_PCT) ||
                    (_power && fabsf(eng - _engAvg) > AT_THROTTLE_TOL_PCT)) {
                    fail(AT_ERR_THROTTLE, nowMs);
                    return;
                }
                applyAxis(s, AXIS_RUDDER, _sum[AXIS_RUDDER] / (float)_n);
                changed = true;
                _dirty = true;
                finish(_limited ? AT_RES_LIMITED : AT_RES_OK, nowMs);
            }
            return;
        }
        if (nowMs - _phaseMs > AT_MEASURE_MAX_MS) fail(AT_ERR_CALM, nowMs);
        return;
    }

    default:
        return;
    }
}
