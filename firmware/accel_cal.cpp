#include "accel_cal.h"
#include <math.h>
#include <string.h>

AccelCalWizard accelCalWizard;

void AccelCalWizard::start() {
    _state = ACC_CAL_WAIT_FOR_CAPTURE;
    _err = ACC_ERR_NONE;
    _step = 0;
    _sampleCount = 0;
    _lastActivityMs = 0; // nastaví se v update()
}

void AccelCalWizard::requestCapture() {
    if (_state != ACC_CAL_WAIT_FOR_CAPTURE) return;
    _state = ACC_CAL_AVERAGING;
    _err = ACC_ERR_NONE;
    for (int i = 0; i < 3; i++) { _sum[i] = 0; _sumSq[i] = 0; }
    _sampleCount = 0;
    _avgStartMs = 0;
    _lastActivityMs = 0;
}

int8_t AccelCalWizard::needAxis() const {
    if (_step >= ACCEL_CAL_STEPS || (_step & 1) == 0) return -1;
    return _axis[_step - 1];
}
int8_t AccelCalWizard::needSign() const {
    if (_step >= ACCEL_CAL_STEPS || (_step & 1) == 0) return 0;
    return (int8_t)-_sign[_step - 1];
}
uint8_t AccelCalWizard::usedMask() const {
    uint8_t m = 0;
    for (uint8_t i = 0; i + 1 < _step && i < ACCEL_CAL_STEPS; i += 2) m |= (uint8_t)(1 << _axis[i]);
    return m;
}

// Fit osového elipsoidu: hledá offset o a měřítko s tak, aby všech 6
// kalibrovaných vektorů (r - o) * s mělo velikost 1 g. 6 rovnic, 6
// neznámých, Gauss-Newton ze startu podle jednoduché 6-bodové metody.
// Na rozdíl od ní nevadí mírný náklon modelu v jednotlivých polohách.
bool AccelCalWizard::solve(float offset[3], float scale[3]) const {
    double p[6];
    // start: pro každou osu průměr a rozdíl měření "nahoru" a "dolů"
    for (int a = 0; a < 3; a++) {
        int iPlus = -1, iMinus = -1;
        for (int i = 0; i < ACCEL_CAL_STEPS; i++) {
            if (_axis[i] != a) continue;
            if (_sign[i] > 0) iPlus = i; else iMinus = i;
        }
        if (iPlus < 0 || iMinus < 0) return false;
        double plus = _samples[iPlus][a], minus = _samples[iMinus][a];
        double diff = plus - minus;
        if (fabs(diff) < 0.5) return false;
        p[a] = (plus + minus) / 2.0;
        p[3 + a] = 2.0 / diff;
    }
    for (int it = 0; it < 30; it++) {
        double J[6][7]; // rozšířená matice [J | -f]
        for (int i = 0; i < 6; i++) {
            double f = -1.0;
            for (int a = 0; a < 3; a++) {
                double d = _samples[i][a] - p[a];
                double v = d * p[3 + a];
                f += v * v;
                J[i][a] = -2.0 * p[3 + a] * p[3 + a] * d;
                J[i][3 + a] = 2.0 * p[3 + a] * d * d;
            }
            J[i][6] = -f;
        }
        // Gaussova eliminace s výběrem pivotu
        for (int c = 0; c < 6; c++) {
            int piv = c;
            for (int r = c + 1; r < 6; r++) if (fabs(J[r][c]) > fabs(J[piv][c])) piv = r;
            if (fabs(J[piv][c]) < 1e-12) return false;
            if (piv != c) for (int k = 0; k < 7; k++) { double t = J[c][k]; J[c][k] = J[piv][k]; J[piv][k] = t; }
            for (int r = c + 1; r < 6; r++) {
                double m = J[r][c] / J[c][c];
                for (int k = c; k < 7; k++) J[r][k] -= m * J[c][k];
            }
        }
        double dp[6], maxStep = 0;
        for (int r = 5; r >= 0; r--) {
            double s = J[r][6];
            for (int k = r + 1; k < 6; k++) s -= J[r][k] * dp[k];
            dp[r] = s / J[r][r];
            if (fabs(dp[r]) > maxStep) maxStep = fabs(dp[r]);
        }
        for (int k = 0; k < 6; k++) p[k] += dp[k];
        if (maxStep < 1e-7) break;
    }
    // ověření: všech 6 vektorů musí mít po kalibraci ~1 g
    for (int i = 0; i < 6; i++) {
        double n = 0;
        for (int a = 0; a < 3; a++) { double v = (_samples[i][a] - p[a]) * p[3 + a]; n += v * v; }
        if (!(fabs(sqrt(n) - 1.0) < 0.01)) return false; // i NaN
    }
    for (int a = 0; a < 3; a++) { offset[a] = (float)p[a]; scale[a] = (float)p[3 + a]; }
    return true;
}

void AccelCalWizard::update(const ImuSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished) {
    justFinished = false;
    if (_state == ACC_CAL_WAIT_FOR_CAPTURE) {
        // zapomenutý průvodce: ukončit, ať stabilizace nezůstane vypnutá
        if (_lastActivityMs == 0) _lastActivityMs = nowMs | 1;
        else if (nowMs - _lastActivityMs > ACCEL_CAL_IDLE_TIMEOUT_MS) cancel();
        return;
    }
    if (_state != ACC_CAL_AVERAGING) return;
    if (!s.valid) return;

    if (_avgStartMs == 0) _avgStartMs = nowMs | 1;
    for (int i = 0; i < 3; i++) {
        _sum[i] += s.accelG[i];
        _sumSq[i] += (double)s.accelG[i] * s.accelG[i];
    }
    _sampleCount++;

    if (nowMs - _avgStartMs < ACCEL_CAL_AVG_MS) return;

    _state = ACC_CAL_WAIT_FOR_CAPTURE; // výchozí: čeká na další (nebo opakované) měření
    _lastActivityMs = 0;
    if (_sampleCount < 10) { _err = ACC_ERR_MAGNITUDE; return; }

    // --- kontrola měření ---
    float m[3];
    float maxStd = 0;
    for (int i = 0; i < 3; i++) {
        double mean = _sum[i] / _sampleCount;
        double var = _sumSq[i] / _sampleCount - mean * mean;
        float sd = var > 0 ? (float)sqrt(var) : 0.0f;
        if (sd > maxStd) maxStd = sd;
        m[i] = (float)mean;
    }
    if (maxStd > ACCEL_CAL_MAX_STD_G) { _err = ACC_ERR_MOVED; return; }

    float norm = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    if (norm < ACCEL_CAL_MIN_G || norm > ACCEL_CAL_MAX_G) { _err = ACC_ERR_MAGNITUDE; return; }

    int axis = 0;
    for (int i = 1; i < 3; i++) if (fabsf(m[i]) > fabsf(m[axis])) axis = i;
    if (fabsf(m[axis]) / norm < cosf(ACCEL_CAL_MAX_TILT_DEG * (float)M_PI / 180.0f)) { _err = ACC_ERR_TILTED; return; }
    int8_t sign = m[axis] > 0 ? 1 : -1;

    int8_t na = needAxis();
    if (na >= 0) {
        if (axis != na || sign != needSign()) { _err = ACC_ERR_WRONG_POSE; return; }
    } else if (usedMask() & (1 << axis)) {
        _err = ACC_ERR_WRONG_POSE; return;
    }

    memcpy(_samples[_step], m, sizeof(m));
    _axis[_step] = (int8_t)axis;
    _sign[_step] = sign;
    _err = ACC_ERR_NONE;
    _step++;
    if (_step < ACCEL_CAL_STEPS) return;

    // --- výsledek ---
    float off[3], sc[3];
    if (!solve(off, sc)) { _err = ACC_ERR_FIT; _state = ACC_CAL_FAILED; return; }
    memcpy(_resOffset, off, sizeof(off));
    memcpy(_resScale, sc, sizeof(sc));
    for (int a = 0; a < 3; a++) {
        if (fabsf(off[a]) > ACCEL_CAL_MAX_OFFSET_G || sc[a] < ACCEL_CAL_MIN_SCALE || sc[a] > ACCEL_CAL_MAX_SCALE) {
            _err = ACC_ERR_RANGE; _state = ACC_CAL_FAILED; return;
        }
    }
    for (int a = 0; a < 3; a++) {
        settingsOut.cal.accelOffset[a] = off[a];
        settingsOut.cal.accelScale[a] = sc[a];
    }
    settingsOut.cal.accelValid = true;
    _state = ACC_CAL_DONE;
    justFinished = true;
}
