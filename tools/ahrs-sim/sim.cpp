// Simulace letu pro odhad polohy (firmware/attitude_filter.*): porovná
// starý komplementární filtr (FW do 1.6.0) s novým na typických manévrech.
//
//   tools\ahrs-sim\run.ps1          (překlad g++ a spuštění)
//
// Model: skutečná poloha z Eulerových úhlů, rychlost V podél osy X těla
// (bez skluzu). Akcelerometr = směr tíže v těle - zrychlení těla / g,
// zrychlení těla = (dV/dt, r*V, -q*V). Šum gyra a akcelerometru, vibrace
// motoru podle plynu, zbytková nula gyra.
#include "../../firmware/attitude_filter.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <random>

static const float DT = 0.002f, G = 9.81f;
static const float D2R = 0.017453292f, R2D = 57.29578f;

struct Truth { float roll, pitch, yaw, V, thr; bool armed; };

// Starý filtr (ahrs.cpp do FW 1.6.0)
struct OldFilter {
    float roll = 0, pitch = 0; bool init = false;
    void update(const float a[3], const float g[3]) {
        float ar = atan2f(a[1], a[2]) * R2D;
        float ap = atan2f(-a[0], sqrtf(a[1] * a[1] + a[2] * a[2])) * R2D;
        if (!init) { roll = ar; pitch = ap; init = true; return; }
        roll = 0.98f * (roll + g[0] * DT) + 0.02f * ar;
        pitch = 0.98f * (pitch + g[1] * DT) + 0.02f * ap;
    }
};

typedef void (*Scenario)(float t, Truth &s);

static float ramp(float t, float t0, float t1, float a, float b) {
    if (t <= t0) return a;
    if (t >= t1) return b;
    return a + (b - a) * (t - t0) / (t1 - t0);
}

// 1) hod z ruky: klid, ARM, plyn, hod (0 -> 9 m/s za 0,3 s), rozlet a stoupání 15°
static void scLaunch(float t, Truth &s) {
    s.armed = t > 4; s.thr = t > 5 ? 100 : -100; s.roll = 0; s.yaw = 0;
    if (t < 6) { s.V = 0; s.pitch = 0; return; }
    s.V = t < 6.3f ? ramp(t, 6, 6.3f, 0, 9) : ramp(t, 6.3f, 10, 9, 16);
    s.pitch = ramp(t, 6.3f, 7.3f, 0, 15);
    if (t > 14) s.pitch = ramp(t, 14, 15, 15, 0);
}
// 2) koordinovaná zatáčka 30° (20 s)
static void scTurn(float t, Truth &s) {
    s.armed = true; s.thr = 40; s.V = 15; s.pitch = 2;
    s.roll = t < 5 ? 0 : (t < 6 ? ramp(t, 5, 6, 0, 30) : (t < 26 ? 30 : ramp(t, 26, 27, 30, 0)));
}
// 3) dlouhé zrychlování vodorovně 8 -> 26 m/s za 6 s (0,3 g), pak brzdění 0,5 g
static void scAccel(float t, Truth &s) {
    s.armed = true; s.thr = t < 11 ? 100 : -100; s.roll = 0; s.pitch = 0; s.yaw = 0;
    s.V = t < 5 ? 8 : (t < 11 ? ramp(t, 5, 11, 8, 26) : (t < 14.7f ? ramp(t, 11, 14.7f, 26, 8) : 8));
}
// 4) pád po ocase: strmé stoupání 70°, ztráta rychlosti, couvání, příď padá
static void scTailSlide(float t, Truth &s) {
    s.armed = true; s.thr = t < 8 ? 100 : -100; s.roll = 0; s.yaw = 0;
    s.pitch = t < 5 ? 0 : (t < 6 ? ramp(t, 5, 6, 0, 70) : (t < 9 ? 70 : (t < 10.5f ? ramp(t, 9, 10.5f, 70, -60) : ramp(t, 10.5f, 13, -60, 0))));
    s.V = t < 5 ? 15 : (t < 9 ? ramp(t, 5, 9, 15, -3) : (t < 10.5f ? ramp(t, 9, 10.5f, -3, 5) : ramp(t, 10.5f, 13, 5, 18)));
}
// 5) přemet (kruh 3 s při 15 m/s)
static void scLoop(float t, Truth &s) {
    s.armed = true; s.thr = 80; s.V = 15; s.roll = 0; s.yaw = 0;
    s.pitch = (t > 5 && t < 8) ? (t - 5) / 3 * 360 : 0;
}
// 6) větroň: DISARM ve vzduchu, ustálený klouzavý let -5°, mírné zatáčky
static void scGlide(float t, Truth &s) {
    s.armed = t < 5; s.thr = -100; s.V = 12; s.pitch = -5;
    s.roll = 20 * sinf(t * 0.3f);
}

// 6b) větroň hozený z ruky bez motoru a bez ARM, pak zatáčka 25°
static void scGliderThrow(float t, Truth &s) {
    s.armed = false; s.thr = -100; s.roll = 0; s.yaw = 0;
    if (t < 1) { s.V = 0; s.pitch = 0; return; }
    s.V = t < 1.25f ? ramp(t, 1, 1.25f, 0, 12) : ramp(t, 1.25f, 4, 12, 10);
    s.pitch = t < 1.25f ? ramp(t, 1, 1.25f, 0, 10) : ramp(t, 1.25f, 3, 10, -4);
    if (t > 8) s.roll = t < 9 ? ramp(t, 8, 9, 0, 25) : (t < 20 ? 25 : ramp(t, 20, 21, 25, 0));
}

// 7) dlouhý let 5 min: rovně, zatáčky 25°, stoupání s plynem, klesání bez plynu
static void scLong(float t, Truth &s) {
    s.armed = true; s.yaw = 0;
    int ph = ((int)t / 20) % 4; float u = fmodf(t, 20);
    s.thr = ph == 2 ? 100 : (ph == 3 ? -100 : 40);
    s.V = ph == 2 ? ramp(u, 0, 5, 14, 18) : (ph == 3 ? ramp(u, 0, 5, 18, 13) : 14);
    s.pitch = ph == 2 ? ramp(u, 0, 2, 0, 12) - (u > 18 ? (u - 18) * 6 : 0) : (ph == 3 ? -6 + (u > 18 ? (u - 18) * 3 : 0) : 0);
    float b = ((int)t / 80) % 2 ? -25.f : 25.f;
    s.roll = ph == 1 ? (u < 2 ? ramp(u, 0, 2, 0, b) : (u > 18 ? ramp(u, 18, 20, b, 0) : b)) : 0;
}

static float g_biasMul = 1, g_vibMul = 1;

static float wrap(float d) { while (d > 180) d -= 360; while (d < -180) d += 360; return d; }

struct Result { float maxRoll, maxPitch, rmsPitch; };

static Result run(Scenario sc, float T, bool useNew, unsigned seed, bool csv = false, const char *name = "") {
    std::mt19937 rng(seed);
    std::normal_distribution<float> n01(0, 1);
    AttitudeFilter nf; OldFilter of;
    Truth p{}, s{}, start{};
    sc(0, start);
    // na zemi ve výchozí poloze manévru (DISARM, bez rychlosti)
    const Truth ground{start.roll, start.pitch, 0, 0, -100, false};
    p = ground;
    float bias[3] = {0.3f * g_biasMul, -0.25f * g_biasMul, 0.2f * g_biasMul}; // zbytek po selfchecku
    float vibPh = 0;
    Result r{0, 0, 0}; double sum = 0; long cnt = 0;
    FILE *f = nullptr;
    if (csv) { char fn[64]; snprintf(fn, sizeof fn, "out-%s.csv", name); f = fopen(fn, "w");
        if (f) fprintf(f, "t,pitch,old,new,roll,oldr,newr,w,hold\n"); }
    for (int i = 1; i * DT <= T; i++) {
        float t = i * DT;
        // prvních 5 s model leží na zemi (DISARM, vodorovně), pak manévr
        if (t < 5) s = ground; else sc(t - 5, s);
        // Eulerovy rychlosti -> rychlosti těla
        float dphi = wrap(s.roll - p.roll) * D2R / DT, dth = wrap(s.pitch - p.pitch) * D2R / DT;
        float yawRate = 0;
        float ph = s.roll * D2R, th = s.pitch * D2R;
        if (s.V > 3 && fabsf(s.roll) > 0.1f) yawRate = G * tanf(ph) / s.V; // koordinovaná zatáčka
        float P = dphi - yawRate * sinf(th);
        float Q = dth * cosf(ph) + yawRate * sinf(ph) * cosf(th);
        float R = -dth * sinf(ph) + yawRate * cosf(ph) * cosf(th);
        // pitch přes ±90 (přemet): Eulerův model neplatí - rychlost těla přímo z dth
        if (sc == scLoop) { P = 0; Q = dth; R = 0; }
        float dV = (s.V - p.V) / DT;
        float ab[3] = {dV, R * s.V, -Q * s.V};
        float gb[3] = {-sinf(th), sinf(ph) * cosf(th), cosf(ph) * cosf(th)};
        float vib = s.thr > -90 ? 0.15f * g_vibMul * (s.thr + 100) / 200 : 0;
        vibPh += 2 * 3.14159f * 37 * DT;
        float acc[3], gyr[3];
        for (int k = 0; k < 3; k++) acc[k] = gb[k] - ab[k] / G + 0.02f * n01(rng) + vib * sinf(vibPh + k);
        float tb[3] = {P, Q, R};
        for (int k = 0; k < 3; k++) gyr[k] = tb[k] * R2D + bias[k] + 0.15f * n01(rng) + vib * 4 * sinf(vibPh * 1.3f + k);
        float er, ep;
        AttitudeInputs in{{gyr[0], gyr[1], gyr[2]}, {acc[0], acc[1], acc[2]}, true, s.armed, s.thr};
        nf.update(in, DT, (uint32_t)(t * 1000), !(i & 1));
        of.update(acc, gyr);
        float estR = useNew ? nf.out().rollDeg : of.roll, estP = useNew ? nf.out().pitchDeg : of.pitch;
        // u přemetu jen mimo smyčku (Eulerovy úhly tam skáčou)
        bool skip = sc == scLoop && t > 10 && t < 13.5f;
        er = wrap(estR - s.roll); ep = wrap(estP - (sc == scLoop ? wrap(s.pitch) : s.pitch));
        if (!skip && t > 4) {
            if (fabsf(er) > r.maxRoll) r.maxRoll = fabsf(er);
            if (fabsf(ep) > r.maxPitch) r.maxPitch = fabsf(ep);
            sum += ep * ep; cnt++;
        }
        if (f && i % 10 == 0) fprintf(f, "%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n", t, s.pitch, of.pitch, nf.out().pitchDeg,
                                      s.roll, of.roll, nf.out().rollDeg, nf.out().accelWeight, nf.out().dynHold);
        p = s;
    }
    if (f) fclose(f);
    r.rmsPitch = cnt ? sqrt(sum / cnt) : 0;
    return r;
}

int main(int argc, char **argv) {
    bool csv = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--csv")) csv = true;
        if (!strcmp(argv[i], "--bias") && i + 1 < argc) g_biasMul = atof(argv[++i]);
        if (!strcmp(argv[i], "--vib") && i + 1 < argc) g_vibMul = atof(argv[++i]);
    }
    printf("zbytkova nula gyra x%.1f, vibrace x%.1f\n", g_biasMul, g_vibMul);
    struct { const char *name; Scenario sc; float T; } list[] = {
        {"hod-z-ruky", scLaunch, 20}, {"zatacka-30", scTurn, 35}, {"zrychleni-brzdeni", scAccel, 20},
        {"pad-po-ocase", scTailSlide, 18}, {"premet", scLoop, 15}, {"vetron-disarm", scGlide, 90}, {"vetron-hod", scGliderThrow, 30},
        {"dlouhy-let-5min", scLong, 300},
    };
    printf("%-20s | %22s | %22s\n", "manevr", "stary: roll/pitch max", "novy: roll/pitch max");
    int fails = 0;
    for (auto &e : list) {
        Result o = run(e.sc, e.T + 5, false, 1), n = run(e.sc, e.T + 5, true, 1, csv, e.name);
        printf("%-20s | %8.1f / %6.1f deg  | %8.1f / %6.1f deg\n", e.name, o.maxRoll, o.maxPitch, n.maxRoll, n.maxPitch);
        if (n.maxPitch > 5 || n.maxRoll > 5) fails++;
    }
    printf(fails ? "\nPOZOR: %d manevru s chybou nad 5 deg\n" : "\nvse do 5 deg\n", fails);
    return fails ? 1 : 0;
}
