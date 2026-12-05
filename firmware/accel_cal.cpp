#include "accel_cal.h"
#include <math.h>

AccelCalWizard accelCalWizard;

void AccelCalWizard::start() {
    _state = ACC_CAL_WAIT_FOR_CAPTURE;
    _step = 0;
    _accum[0] = _accum[1] = _accum[2] = 0;
    _sampleCount = 0;
}

void AccelCalWizard::requestCapture() {
    if (_state != ACC_CAL_WAIT_FOR_CAPTURE) return;
    _state = ACC_CAL_AVERAGING;
    _accum[0] = _accum[1] = _accum[2] = 0;
    _sampleCount = 0;
    _avgStartMs = 0;
}

void AccelCalWizard::update(const ImuSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished) {
    justFinished = false;
    if (_state != ACC_CAL_AVERAGING) return;
    if (!s.valid) return;

    if (_avgStartMs == 0) _avgStartMs = nowMs;
    _accum[0] += s.accelG[0];
    _accum[1] += s.accelG[1];
    _accum[2] += s.accelG[2];
    _sampleCount++;

    if (nowMs - _avgStartMs < ACCEL_CAL_AVG_MS) return;

    if (_sampleCount == 0) _sampleCount = 1; // ochrana proti dělení nulou (nemělo by nastat)
    _samples[_step][0] = _accum[0] / _sampleCount;
    _samples[_step][1] = _accum[1] / _sampleCount;
    _samples[_step][2] = _accum[2] / _sampleCount;
    _step++;

    if (_step < ACCEL_CAL_STEPS) {
        _state = ACC_CAL_WAIT_FOR_CAPTURE;
        return;
    }

    // Všech 6 vzorků nasbíráno: pořadí +X,-X,+Y,-Y,+Z,-Z
    for (int axis = 0; axis < 3; axis++) {
        float plus  = _samples[axis * 2][axis];
        float minus = _samples[axis * 2 + 1][axis];
        float diff = plus - minus;
        settingsOut.cal.accelOffset[axis] = (plus + minus) / 2.0f;
        // ochrana proti dělení téměř nulou (chybně provedená kalibrace)
        settingsOut.cal.accelScale[axis] = (fabsf(diff) > 0.1f) ? (2.0f / diff) : 1.0f;
    }
    settingsOut.cal.accelValid = true;

    _state = ACC_CAL_DONE;
    justFinished = true;
}
