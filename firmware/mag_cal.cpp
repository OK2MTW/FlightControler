#include "mag_cal.h"
#include <math.h>

MagCalWizard magCalWizard;

void MagCalWizard::start() {
    _state = MAG_CAL_RUNNING;
    _startMs = 0; // nastaveno při prvním platném vzorku v update()
    _haveSample = false;
}

void MagCalWizard::cancel() {
    _state = MAG_CAL_IDLE;
}

uint32_t MagCalWizard::remainingMs(uint32_t nowMs) const {
    if (_state != MAG_CAL_RUNNING || _startMs == 0) return MAG_CAL_DURATION_MS;
    uint32_t elapsed = nowMs - _startMs;
    return (elapsed >= MAG_CAL_DURATION_MS) ? 0 : (MAG_CAL_DURATION_MS - elapsed);
}

void MagCalWizard::update(const MagSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished) {
    justFinished = false;
    if (_state != MAG_CAL_RUNNING) return;
    if (!s.valid) return;

    if (!_haveSample) {
        _startMs = nowMs;
        for (int i = 0; i < 3; i++) _min[i] = _max[i] = s.magGauss[i];
        _haveSample = true;
        return;
    }

    for (int i = 0; i < 3; i++) {
        if (s.magGauss[i] < _min[i]) _min[i] = s.magGauss[i];
        if (s.magGauss[i] > _max[i]) _max[i] = s.magGauss[i];
    }

    if (nowMs - _startMs < MAG_CAL_DURATION_MS) return;

    // Hard-iron offset = střed naměřeného rozsahu na každé ose.
    // Škála normalizuje všechny 3 osy na stejný průměrný poloměr
    // (jednoduchá "axis-aligned" korekce, stejný princip jako INAV).
    float radius[3];
    float avgRadius = 0;
    bool rangeOk = true;
    for (int i = 0; i < 3; i++) {
        settingsOut.cal.magOffset[i] = (_max[i] + _min[i]) / 2.0f;
        radius[i] = (_max[i] - _min[i]) / 2.0f;
        if (fabsf(radius[i]) < 0.05f) rangeOk = false; // senzorem se prakticky neotočilo
        avgRadius += radius[i];
    }
    avgRadius /= 3.0f;

    if (rangeOk) {
        for (int i = 0; i < 3; i++) {
            settingsOut.cal.magScale[i] = avgRadius / radius[i];
        }
        settingsOut.cal.magValid = true;
    }
    // pri !rangeOk necháme predchozí (nebo výchozí) hodnoty beze změny -
    // uzivatel senzorem zjevne dostatecne neotocil, radeji nic nez spatna kalibrace

    _state = MAG_CAL_DONE;
    justFinished = true;
}
