#include "ahrs.h"
#include <math.h>

#define RAD2DEG 57.29577951308232f
#define DEG2RAD 0.017453292519943295f

Ahrs ahrs;

void Ahrs::update(const ImuSample &s, float dtS, bool armed, float throttlePct, uint32_t nowMs, bool full) {
    if (!s.valid) return; // senzor nedostupný - ponech poslední známý stav (fail-safe: nemění se)

    AttitudeInputs in;
    for (int i = 0; i < 3; i++) {
        in.gyroDps[i] = s.gyroDps[i];
        in.accelG[i] = s.accelG[i];
    }
    in.valid = true;
    in.armed = armed;
    in.throttlePct = throttlePct;
    _filter.update(in, dtS, nowMs, full);
    // rychlosti pro D členy vždy čerstvé, úhly z pomalé části (nejvýš o 1 cyklus starší)
    _state.rollRateDps = s.gyroDps[0];
    _state.pitchRateDps = s.gyroDps[1];
    _state.yawRateDps = s.gyroDps[2];
    if (!full) return;
    const AttitudeOutputs &o = _filter.out();
    _state.rollDeg = o.rollDeg;
    _state.pitchDeg = o.pitchDeg;
    _state.accelWeight = o.accelWeight;
    _state.inFlight = o.inFlight;
    _state.dynHold = o.dynHold;
    _state.uncertaintyDeg = o.uncertaintyDeg;
    _state.confidence = o.confidence;
    _state.forwardAccG = o.forwardAccG;
    _state.loadG = o.loadG;
    _state.still = o.still;
    _state.sinRoll = o.sinRoll;
    _state.cosRoll = o.cosRoll;
    _state.cosPitch = o.cosPitch;

}

void Ahrs::resetGyroBias() { _filter.resetBias(); }

// Vybere a zohlední znaménko surové osy magnetometru dle remap kódu
// (1/-1=raw[0], 2/-2=raw[1], 3/-3=raw[2]) - viz settings.h.
static float pickMagAxis(const float raw[3], int8_t code) {
    int idx = (code > 0 ? code : -code) - 1;
    if (idx < 0 || idx > 2) idx = 0; // settingsClampAll() by tohle nemělo nikdy pustit, jen obrana
    float v = raw[idx];
    return code < 0 ? -v : v;
}

void Ahrs::updateHeading(const MagSample &m, const Settings &s) {
    if (!m.valid) {
        _state.headingValid = false;
        return;
    }

    // Hard-iron offset + škála v SUROVÝCH (fyzických) osách senzoru,
    // teprve pak přemapování na logické X/Y/Z (viz mag_cal.h, settings.h).
    float calRaw[3];
    for (int i = 0; i < 3; i++) {
        float v = m.magGauss[i];
        if (s.cal.magValid) v = (v - s.cal.magOffset[i]) * s.cal.magScale[i];
        calRaw[i] = v;
    }
    float mx = pickMagAxis(calRaw, s.magRemapX);
    float my = pickMagAxis(calRaw, s.magRemapY);
    float mz = pickMagAxis(calRaw, s.magRemapZ);

    // Tilt-kompenzovaný heading (standardní formule) - používá aktuální
    // roll/pitch. Bez magnetické deklinace - jen informativní telemetrie,
    // viz ahrs.h. Znaménka finální formule ověřit na reálném HW.
    float phi = _state.rollDeg * DEG2RAD;
    float theta = _state.pitchDeg * DEG2RAD;

    float xh = mx * cosf(theta) + mz * sinf(theta);
    float yh = mx * sinf(phi) * sinf(theta) + my * cosf(phi) - mz * sinf(phi) * cosf(theta);

    float heading = atan2f(yh, xh) * RAD2DEG;
    if (heading < 0) heading += 360.0f;

    _state.headingDeg = heading;
    _state.headingValid = true;
}
