#include "selfcheck.h"

SelfcheckSequence selfcheckSequence;

void SelfcheckSequence::abort() {
    _phase = SC_IDLE;
    _throttleOverride = -100;
}

static uint8_t axisChannel(const ChannelMap &m, uint8_t axis) {
    switch (axis) {
        case AXIS_AILERON_L: return m.aileronL;
        case AXIS_AILERON_R: return m.aileronR;
        case AXIS_ELEVATOR:  return m.elevator;
        default:             return m.rudder;
    }
}

bool SelfcheckSequence::checkNeutrals(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s) {
    uint8_t req = requiredNeutralMask(s.hasAilerons);
    if ((s.cal.neutralValidMask & req) != req) {
        _lastError = SC_ERR_NO_NEUTRALS;
        return false;
    }
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        if (!(req & (1u << a))) continue;
        int32_t d = (int32_t)chIn[axisChannel(s.map, a) - 1] - (int32_t)s.cal.neutral[a];
        if (d > SELFCHECK_NEUTRAL_TOL || d < -SELFCHECK_NEUTRAL_TOL) {
            _lastError = SC_ERR_NEUTRAL;
            _errAxis = a;
            return false;
        }
    }
    return true;
}

void SelfcheckSequence::update(uint32_t nowMs, bool ch9High, int16_t throttlePercent,
                                const uint16_t chIn[CRSF_NUM_CHANNELS], bool armed,
                                const AhrsState &ahrsState, const float rawGyroDps[3], float baroPressurePa,
                                Settings &settingsOut, bool &settingsChanged) {
    settingsChanged = false;

    // Bezpecnostni pojistka: kdykoli behem sekvence motor-throttle stick
    // opusti -100, sekvence se okamzite prerusi (pilot prevzal kontrolu).
    // Zde uz nehrozi konflikt s vychylenim rudder (na rozdil od drivejsi
    // ENDPOINTS faze) - model ma po celou dobu stat v klidu, nic se
    // nevychyluje.
    if (_phase != SC_IDLE && throttlePercent > -95) {
        _lastError = SC_ERR_THROTTLE;
        abort();
        return;
    }

    bool ch9Rising = ch9High && !_prevCh9High;
    _prevCh9High = ch9High;

    bool manualTrigger = _manualTriggerPending;
    _manualTriggerPending = false; // jednorázový příznak - spotřebuje se bez ohledu na výsledek

    if (_phase == SC_IDLE) {
        if ((ch9Rising || manualTrigger) && armed) {
            _lastError = SC_ERR_ARMED;
            return;
        }
        if ((ch9Rising || manualTrigger) && throttlePercent <= -95) {
            // Kniply musí být puštěné (vlastní neutrály) po celou REFERENCE
            // fázi - kontroluje se hned při startu i v každém cyklu níže.
            if (!checkNeutrals(chIn, settingsOut)) {
                if (settingsOut.cal.neutralsVerified) {
                    settingsOut.cal.neutralsVerified = false;
                    settingsChanged = true;
                }
                return;
            }
            _lastError = SC_ERR_NONE;
            _phase = SC_REFERENCE;
            _phaseStartMs = nowMs;
            _accumRoll = _accumPitch = _accumPressure = 0;
            _accumGyro[0] = _accumGyro[1] = _accumGyro[2] = 0;
            _accumCount = 0;
        }
        return;
    }

    switch (_phase) {
        case SC_REFERENCE: {
            if (!checkNeutrals(chIn, settingsOut)) {
                settingsOut.cal.neutralsVerified = false;
                settingsChanged = true;
                abort();
                return;
            }
            _accumRoll += ahrsState.rollDeg;
            _accumPitch += ahrsState.pitchDeg;
            _accumGyro[0] += rawGyroDps[0];
            _accumGyro[1] += rawGyroDps[1];
            _accumGyro[2] += rawGyroDps[2];
            _accumPressure += baroPressurePa;
            _accumCount++;
            if (nowMs - _phaseStartMs >= SELFCHECK_REFERENCE_MS) {
                if (_accumCount == 0) _accumCount = 1;
                settingsOut.cal.refRollDeg = _accumRoll / _accumCount;
                settingsOut.cal.refPitchDeg = _accumPitch / _accumCount;
                settingsOut.cal.gyroBiasDps[0] = _accumGyro[0] / _accumCount;
                settingsOut.cal.gyroBiasDps[1] = _accumGyro[1] / _accumCount;
                settingsOut.cal.gyroBiasDps[2] = _accumGyro[2] / _accumCount;
                settingsOut.cal.baroZeroPressurePa = _accumPressure / _accumCount;

                _phase = SC_BEEP_SHORT;
                beeper.startShortBeeps(3);
            }
            break;
        }

        case SC_BEEP_SHORT: {
            // pipa samo ESC (DShot BEACON, viz beeper.h) - throttle zustava -100
            bool done = false;
            beeper.update(nowMs, done);
            if (done) {
                settingsOut.cal.selfcheckValid = true;
                settingsOut.cal.neutralsVerified = true;
                settingsChanged = true;
                _doneThisBoot = true;
                abort();
                return;
            }
            break;
        }

        default:
            break;
    }

    // throttle drzet na -100 (motor off) po celou dobu sekvence
    _throttleOverride = -100;
}
