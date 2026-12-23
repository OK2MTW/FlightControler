#include "attitude_filter.h"
#include <math.h>

// --- Parametry (ověřené simulací tools/ahrs-sim, viz docs/algorithm.md) ---
#define ACC_LPF_TAU_S        0.032f  // dolní propust akcelerometru (~5 Hz) pro opravu a hlídání
#define KP_GROUND            2.0f    // [rad/s na rad] na zemi: chyba se srovná za ~0,5 s
#define KP_FLIGHT_ROLL       0.30f   // za letu náklon (~3 s)
#define KP_FLIGHT_PITCH      0.10f   // za letu sklon (~10 s) - zrychlení vpřed/vzad ho kazí
#define KI_GROUND            0.30f   // dolaďování nuly gyra na zemi v klidu (~7 s)
#define BIAS_MAX_DPS         3.0f    // mez dolaďované nuly (hrubou nulu dává selfcheck)
#define MAX_CORR_FLIGHT_DPS  2.0f    // za letu max. oprava akcelerometrem na osu
#define ACC_GATE_LO_G        0.02f   // | |a| - 1 g | pod tímto = plná důvěra
#define ACC_GATE_HI_G        0.08f   // nad tímto = žádná (0,3 g vpřed = 1,044 g)
#define RATE_GATE_LO_DPS     20.0f   // otáčení pod tímto = plná důvěra
#define RATE_GATE_HI_DPS     60.0f   // nad tímto = žádná (zatáčka, přemet)
#define TURN_LO_DPS          3.0f    // změna kurzu pod tímto = rovný let (náklon z akcelerometru)
#define TURN_HI_DPS          10.0f   // nad tímto = zatáčka: akcelerometr ukazuje "vodorovně", náklon jen z gyra
#define DYN_ACC_G            0.35f   // ráz / hod: | |a| - 1 g | nad tímto ...
#define DYN_HOLD_MS          2500    // ... tolik ms jen gyro (i po prudkém přidání plynu)
#define THR_RISE_PCT         30.0f   // přidání plynu o tolik % ...
#define THR_RISE_WINDOW_MS   500     // ... během tolika ms = rozlet
#define STILL_RATE_DPS       5.0f    // klid na zemi
#define STILL_ACC_G          0.05f
#define GROUND_STILL_MS      3000    // DISARM a klid tak dlouho = zase "na zemi"

#define RAD2DEG 57.29577951308232f
#define DEG2RAD 0.017453292519943295f

static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static float clampAbs(float v, float m) { return v > m ? m : (v < -m ? -m : v); }

void AttitudeFilter::reset() {
    *this = AttitudeFilter();
}

void AttitudeFilter::update(const AttitudeInputs &in, float dtS, uint32_t nowMs) {
    if (!in.valid) return; // senzor nedostupný - poslední známý stav
    if (dtS <= 0.0f || dtS > 0.1f) dtS = 0.002f;

    // dolní propust akcelerometru (vibrace motoru)
    const float k = dtS / (ACC_LPF_TAU_S + dtS);
    for (int i = 0; i < 3; i++) _accLpf[i] += (in.accelG[i] - _accLpf[i]) * (_init ? k : 1.0f);
    const float ax = _accLpf[0], ay = _accLpf[1], az = _accLpf[2];
    const float aN = sqrtf(ax * ax + ay * ay + az * az);

    if (!_init) {
        const float r = atan2f(ay, az), p = atan2f(-ax, sqrtf(ay * ay + az * az));
        const float cr = cosf(r * 0.5f), sr = sinf(r * 0.5f), cp = cosf(p * 0.5f), sp = sinf(p * 0.5f);
        _q[0] = cr * cp; _q[1] = sr * cp; _q[2] = cr * sp; _q[3] = -sr * sp;
        _init = true;
    }

    float g[3];
    for (int i = 0; i < 3; i++) g[i] = in.gyroDps[i] - _biasDps[i];
    const float rate = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    const float accDev = fabsf(aN - 1.0f);

    // --- fáze: na zemi / za letu ---
    const bool still = rate < STILL_RATE_DPS && accDev < STILL_ACC_G;
    if (!still) _still = false;
    else if (!_still) { _still = true; _stillSinceMs = nowMs; }
    // ARM nebo ráz / hod (i větroň bez motoru a bez ARM)
    if (in.armed || accDev > DYN_ACC_G) _inFlight = true;
    else if (_inFlight && _still && nowMs - _stillSinceMs >= GROUND_STILL_MS) _inFlight = false;

    // --- pauza akcelerometru: ráz / hod, prudké přidání plynu ---
    if (accDev > DYN_ACC_G) _dynHoldUntilMs = nowMs + DYN_HOLD_MS;
    if (_thrRefMs == 0 || nowMs - _thrRefMs >= THR_RISE_WINDOW_MS) { _thrRef = in.throttlePct; _thrRefMs = nowMs | 1; }
    if (in.armed && in.throttlePct - _thrRef > THR_RISE_PCT) {
        _dynHoldUntilMs = nowMs + DYN_HOLD_MS;
        _thrRef = in.throttlePct; _thrRefMs = nowMs | 1;
    }
    const bool dynHold = (int32_t)(_dynHoldUntilMs - nowMs) > 0;

    // --- důvěra v akcelerometr ---
    float w = clamp01((ACC_GATE_HI_G - accDev) / (ACC_GATE_HI_G - ACC_GATE_LO_G)) *
              clamp01((RATE_GATE_HI_DPS - rate) / (RATE_GATE_HI_DPS - RATE_GATE_LO_DPS));
    if (aN < 0.3f) w = 0.0f;
    if (_inFlight && dynHold) w = 0.0f;

    float *q = _q;
    // očekávaný směr tíže v ose těla
    const float vx = 2.0f * (q[1] * q[3] - q[0] * q[2]);
    const float vy = 2.0f * (q[0] * q[1] + q[2] * q[3]);
    const float vz = q[0] * q[0] - q[1] * q[1] - q[2] * q[2] + q[3] * q[3];
    float ex = 0, ey = 0, ez = 0;
    if (w > 0.0f) {
        const float ux = ax / aN, uy = ay / aN, uz = az / aN;
        ex = uy * vz - uz * vy;   // e = a x v (Mahony): otáčí odhad k naměřené tíži
        ey = uz * vx - ux * vz;
        ez = ux * vy - uy * vx;
    }

    // zatáčka: v koordinované zatáčce ukazuje akcelerometr vždy "vodorovně"
    // (tíže + odstředivá síla míří do osy Z), náklon proto jen z gyra
    float wTurn = 1.0f;
    {
        const float rollR = atan2f(2.0f * (q[0] * q[1] + q[2] * q[3]), 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]));
        float ct = sqrtf(vy * vy + vz * vz); // cos(pitch)
        if (ct < 0.2f) ct = 0.2f;
        const float psiDot = fabsf((g[1] * sinf(rollR) + g[2] * cosf(rollR)) / ct);
        wTurn = clamp01((TURN_HI_DPS - psiDot) / (TURN_HI_DPS - TURN_LO_DPS));
    }

    float cx, cy, cz; // oprava [rad/s]
    // rychlá oprava jen na zemi v klidu; model v ruce (nebo ustálený klouzavý let,
    // který vypadal jako země) dostane slabou letovou opravu
    if (_inFlight || !_still) {
        const float m = MAX_CORR_FLIGHT_DPS * DEG2RAD;
        cx = clampAbs(KP_FLIGHT_ROLL * w * wTurn * ex, m);
        cy = clampAbs(KP_FLIGHT_PITCH * w * ey, m);
        cz = clampAbs(KP_FLIGHT_ROLL * w * wTurn * ez, m);
    } else {
        cx = KP_GROUND * w * ex; cy = KP_GROUND * w * ey; cz = KP_GROUND * w * ez;
        // nula gyra (jen náklon/sklon; svislou osu akcelerometr neurčí)
        _biasDps[0] = clampAbs(_biasDps[0] - KI_GROUND * ex * dtS * RAD2DEG, BIAS_MAX_DPS);
        _biasDps[1] = clampAbs(_biasDps[1] - KI_GROUND * ey * dtS * RAD2DEG, BIAS_MAX_DPS);
    }

    // integrace kvaternionu: q' = 0,5 q (x) (0, w)
    const float wx = g[0] * DEG2RAD + cx, wy = g[1] * DEG2RAD + cy, wz = g[2] * DEG2RAD + cz;
    const float h = 0.5f * dtS;
    const float q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3];
    q[0] += h * (-q1 * wx - q2 * wy - q3 * wz);
    q[1] += h * ( q0 * wx + q2 * wz - q3 * wy);
    q[2] += h * ( q0 * wy - q1 * wz + q3 * wx);
    q[3] += h * ( q0 * wz + q1 * wy - q2 * wx);
    const float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n > 1e-6f) for (int i = 0; i < 4; i++) q[i] /= n;
    else { q[0] = 1; q[1] = q[2] = q[3] = 0; }

    float sp = 2.0f * (q[0] * q[2] - q[3] * q[1]);
    if (sp > 1.0f) sp = 1.0f;
    if (sp < -1.0f) sp = -1.0f;
    _out.rollDeg = atan2f(2.0f * (q[0] * q[1] + q[2] * q[3]), 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2])) * RAD2DEG;
    _out.pitchDeg = asinf(sp) * RAD2DEG;
    _out.accelWeight = w;
    _out.inFlight = _inFlight;
    _out.dynHold = dynHold;
}
