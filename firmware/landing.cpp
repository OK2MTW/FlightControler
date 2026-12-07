#include "landing.h"
#include <math.h>

LandingDetector landingDetector;

#define LAND_ACC_AVG_ALPHA 0.004f // klouzavy prumer akcelerace (~0,5 s pri 500 Hz)

void LandingDetector::resetStill() {
    _still = false;
    _stillMs = 0;
    _proofMask = 0;
}

void LandingDetector::update(uint32_t nowMs, const LandingInputs &in) {
    if (in.linkOk || !in.imuOk || in.accelG == nullptr) {
        // Se signalem detekce neběží (pilot ridi sam); bez IMU nema z ceho.
        _wasLinkLost = false;
        _impactSeen = false;
        _landed = false;
        _accAvgInit = false;
        resetStill();
        return;
    }

    if (!_wasLinkLost) {
        _wasLinkLost = true;
        _lostSinceMs = nowMs;
    }

    const float ax = in.accelG[0], ay = in.accelG[1], az = in.accelG[2];
    const float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (!_accAvgInit) {
        _accAvg[0] = ax; _accAvg[1] = ay; _accAvg[2] = az;
        _accAvgInit = true;
    } else {
        _accAvg[0] += LAND_ACC_AVG_ALPHA * (ax - _accAvg[0]);
        _accAvg[1] += LAND_ACC_AVG_ALPHA * (ay - _accAvg[1]);
        _accAvg[2] += LAND_ACC_AVG_ALPHA * (az - _accAvg[2]);
    }
    const float dx = ax - _accAvg[0], dy = ay - _accAvg[1], dz = az - _accAvg[2];
    const float jitter = sqrtf(dx * dx + dy * dy + dz * dz);

    if (mag > LAND_IMPACT_G) {
        _lastImpactMs = nowMs;
        _impactSeen = true;
    }

    const float maxRate = fmaxf(fabsf(in.rollRateDps), fmaxf(fabsf(in.pitchRateDps), fabsf(in.yawRateDps)));
    const float accDev = fabsf(mag - 1.0f);

    // Vratnost: jakykoli zretelny pohyb detekci okamzite zrusi.
    if (_landed && (maxRate > LAND_EXIT_GYRO_DPS || accDev > LAND_EXIT_ACC_G)) {
        _landed = false;
        resetStill();
    }

    if (nowMs - _lostSinceMs < LAND_ARM_DELAY_MS) {
        resetStill();
        return;
    }

    const bool stillNow = maxRate < LAND_GYRO_STILL_DPS &&
                          accDev < LAND_ACC_STILL_G &&
                          jitter < LAND_ACC_JITTER_G;
    if (!stillNow) {
        resetStill();
        return;
    }

    if (!_still) {
        _still = true;
        _stillSinceMs = nowMs;
        _stillRoll = in.rollDeg;
        _stillPitch = in.pitchDeg;
        _stillAlt = in.altitudeM;
        _corrProofDuringStill = true;
        _noTurnDuringStill = true;
        _impactProof = _impactSeen && (nowMs - _lastImpactMs) <= LAND_IMPACT_WINDOW_MS;
    } else {
        // poloha a vyska se od zacatku klidu nesmi zmenit
        if (fabsf(in.rollDeg - _stillRoll) > LAND_ATT_STILL_DEG ||
            fabsf(in.pitchDeg - _stillPitch) > LAND_ATT_STILL_DEG) {
            resetStill();
            return;
        }
        if (in.baroOk && (fabsf(in.altitudeM - _stillAlt) > LAND_BARO_STILL_M ||
                          fabsf(in.climbRateMs) > LAND_BARO_CLIMB_MS)) {
            resetStill();
            return;
        }
    }

    // dukaz a): stabilizace porad vyrazne koriguje a nic se nedeje
    bool rollProof = in.rollCorrUsed &&
                     fabsf(in.rollErrDeg) >= LAND_ERR_PROOF_DEG &&
                     fabsf(in.rollCorrPct) >= LAND_CORR_PROOF_PCT;
    bool pitchProof = fabsf(in.pitchErrDeg) >= LAND_ERR_PROOF_DEG &&
                      fabsf(in.pitchCorrPct) >= LAND_CORR_PROOF_PCT;
    if (!in.stabActive || !(rollProof || pitchProof)) _corrProofDuringStill = false;

    // dukaz c): failsafe krouzi smerovkou, model se presto netoci
    if (!in.failsafeActive || fabsf(in.failsafeRudderPct) < LAND_RUDDER_PROOF_PCT) _noTurnDuringStill = false;

    _stillMs = nowMs - _stillSinceMs;

    uint8_t proof = LAND_PROOF_NONE;
    // Bez barometru nelze overit, ze se nemeni vyska - pak jen dlouhy klid.
    if (in.baroOk) {
        if (_corrProofDuringStill) proof |= LAND_PROOF_CORR;
        if (_impactProof) proof |= LAND_PROOF_IMPACT;
        if (_noTurnDuringStill) proof |= LAND_PROOF_NO_TURN;
    }
    _proofMask = proof;

    if (!_landed &&
        ((proof != LAND_PROOF_NONE && _stillMs >= LAND_STILL_PROOF_MS) || _stillMs >= LAND_STILL_LONG_MS)) {
        _landed = true;
    }
}
