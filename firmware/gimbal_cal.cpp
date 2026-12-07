#include "gimbal_cal.h"

GimbalCalWizard gimbalCalWizard;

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
    // Nové neutrály ještě neověřil selfcheck (ten kontroluje, že kniply
    // v klidu sedí s neutrály) -> selfcheck znovu, jinak nejde ARM.
    settingsOut.cal.neutralsVerified = false;
    settingsChanged = true;

    _step++;
    if (_step >= AXIS_COUNT) {
        _state = GIMBAL_CAL_IDLE;
        _step = 0;
    } else {
        _epMin = _epMax = CRSF_CHANNEL_MID;
    }
}
