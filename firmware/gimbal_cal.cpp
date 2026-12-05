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
    if (v < _epMin) _epMin = v;
    if (v > _epMax) _epMax = v;

    if (!nextReq) return;

    // vyžadovat rozumný minimální rozsah, jinak ponechat původní (bezpečný) endpoint
    if (_epMax - _epMin > 100) {
        settingsOut.cal.endpointMin[_step] = _epMin;
        settingsOut.cal.endpointMax[_step] = _epMax;
        settingsChanged = true;
    }

    _step++;
    if (_step >= AXIS_COUNT) {
        _state = GIMBAL_CAL_IDLE;
        _step = 0;
    } else {
        _epMin = _epMax = CRSF_CHANNEL_MID;
    }
}
