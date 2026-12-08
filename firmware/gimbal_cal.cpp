#include "gimbal_cal.h"
#include "autotrim.h"

GimbalCalWizard gimbalCalWizard;

NeutralResult neutralsCheck(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s, uint8_t &axisOut) {
    uint8_t req = requiredNeutralMask(s.hasAilerons);
    if ((s.cal.neutralValidMask & req) != req) return NT_RES_MISSING;
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        if (!(req & (1u << a))) continue;
        int32_t d = (int32_t)chIn[axisChannel(s.map, a) - 1] - (int32_t)s.cal.neutral[a];
        if (d > NEUTRAL_TOL || d < -NEUTRAL_TOL) {
            axisOut = a;
            return NT_RES_OFF;
        }
    }
    return NT_RES_VERIFIED;
}

NeutralResult neutralsSave(const uint16_t chIn[CRSF_NUM_CHANNELS], Settings &s, uint8_t &axisOut) {
    uint8_t req = requiredNeutralMask(s.hasAilerons);
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        if (!(req & (1u << a))) continue;
        uint16_t v = chIn[axisChannel(s.map, a) - 1];
        if (v < s.cal.endpointMin[a] + GIMBAL_NEUTRAL_MARGIN || v > s.cal.endpointMax[a] - GIMBAL_NEUTRAL_MARGIN) {
            axisOut = a;
            return NT_RES_EDGE;
        }
    }
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        if (!(req & (1u << a))) continue;
        s.cal.neutral[a] = chIn[axisChannel(s.map, a) - 1];
    }
    s.cal.neutralValidMask |= req;
    s.cal.neutralsVerified = true;
    // nové neutrály = korekce Auto Trimu k původním už neplatí
    autoTrimClearAxes(s, req);
    return NT_RES_SAVED;
}

void GimbalCalWizard::update(const uint16_t chIn[CRSF_NUM_CHANNELS], const ChannelMap &map,
                              int16_t throttlePercent, Settings &settingsOut, bool &settingsChanged) {
    settingsChanged = false;

    bool startReq = _startPending;
    _startPending = false;
    bool nextReq = _nextStepPending;
    _nextStepPending = false;

    if (_state == GIMBAL_CAL_IDLE) {
        if (startReq && throttlePercent <= -95) {
            _state = GIMBAL_CAL_CAPTURING;
            // Model bez aileronu (settings.h hasAilerons) - preskocit kroky
            // AXIS_AILERON_L/R, tam neni servo, ktere by slo vychylovat.
            _step = settingsOut.hasAilerons ? 0 : (uint8_t)AXIS_ELEVATOR;
            _epMin = _epMax = CRSF_CHANNEL_MID;
            _lastError = GIMBAL_ERR_NONE;
        }
        return;
    }

    // Aktivní krok - průběžně sleduj min/max SUROVÉ hodnoty jen aktuálně
    // kalibrované osy (ostatní kanály se ignorují).
    uint8_t ch;
    switch (_step) {
        case AXIS_AILERON_L: ch = map.aileronL; break;
        case AXIS_AILERON_R: ch = map.aileronR; break;
        case AXIS_ELEVATOR:  ch = map.elevator; break;
        default:             ch = map.rudder;   break; // AXIS_RUDDER
    }
    uint16_t v = chIn[ch - 1];
    _cur = v;
    if (v < _epMin) _epMin = v;
    if (v > _epMax) _epMax = v;

    if (!nextReq) return;

    // Rozsah i neutrál musí dávat smysl, jinak se krok neuloží a průvodce
    // zůstane na stejné ose (pilot to zkusí znovu nebo průvodce zruší).
    if (_epMax - _epMin <= GIMBAL_MIN_RANGE) {
        _lastError = GIMBAL_ERR_RANGE;
        return;
    }
    if (v < _epMin + GIMBAL_NEUTRAL_MARGIN || v > _epMax - GIMBAL_NEUTRAL_MARGIN) {
        _lastError = GIMBAL_ERR_NEUTRAL;
        return;
    }
    _lastError = GIMBAL_ERR_NONE;
    settingsOut.cal.endpointMin[_step] = _epMin;
    settingsOut.cal.endpointMax[_step] = _epMax;
    settingsOut.cal.neutral[_step] = v;
    settingsOut.cal.neutralValidMask |= (uint8_t)(1u << _step);
    autoTrimClearAxes(settingsOut, (uint8_t)(1u << _step)); // nová kalibrace osy = bez korekce Auto Trimu
    // Během průvodce (rozpracovaná kalibrace) neutrály neplatí jako
    // ověřené; po posledním kroku ano - každý byl zaznamenán s puštěnou
    // pákou, stejně jako "Uložit středy" (neutralsSave).
    settingsOut.cal.neutralsVerified = false;
    settingsChanged = true;

    _step++;
    if (_step >= AXIS_COUNT) {
        uint8_t req = requiredNeutralMask(settingsOut.hasAilerons);
        settingsOut.cal.neutralsVerified = (settingsOut.cal.neutralValidMask & req) == req;
        _state = GIMBAL_CAL_IDLE;
        _step = 0;
    } else {
        _epMin = _epMax = CRSF_CHANNEL_MID;
    }
}
