#pragma once
#include <stdint.h>
// ---------------------------------------------------------------------
// Odhad náklonu a sklonu odolný proti zrychlení (od FW 1.7.0)
//
// Čistý výpočet bez Arduina (testuje se na PC: tools/ahrs-sim).
//
// Proč: akcelerometr měří tíži jen bez zrychlení. Při hodu a rozletu
// (zrychlení vpřed) ukazuje "příď nahoru", při brzdění / pádu po ocase
// "příď dolů". Starý komplementární filtr (0,98 při 500 Hz = časová
// konstanta 0,1 s) mu věřil hned - při hodu ukázal sklon +50° a
// stabilizace dala výškovku dolů.
//
// Jak:
//  - Poloha = integrace gyra ve 3D (kvaternion), správně i v náklonu
//    a v zatáčce (starý filtr integroval rychlosti os jako Eulerovy úhly).
//  - Akcelerometr jen pomalu opravuje drift (Mahony, P člen) a jen když
//    je model v klidu nebo v ustáleném letu (pak akcelerometr měří tíži):
//      * |a| blízko 1 g (dolní propust 5 Hz, vibrace),
//      * malé rychlosti otáčení (zatáčka, přemet = odstředivé zrychlení),
//      * po prudkém zrychlení (hod, ráz) a po prudkém přidání plynu
//        pauza DYN_HOLD_MS jen s gyrem,
//      * oprava za letu omezená na MAX_CORR_DPS (i chybný vstup posune
//        odhad nejvýš o pár stupňů),
//      * sklon (osa Y) se za letu opravuje slaběji než náklon - zrychlení
//        vpřed/vzad kazí jen sklon, náklon počítaný z ay/az ne.
//  - Nejistota (od FW 1.8.0): filtr si počítá, o kolik se mohl splést
//    (2 % otočeného úhlu, zahlcené gyro, výpadek senzoru, trvalý rozpor
//    s akcelerometrem). Čím větší, tím rychleji se po akrobacii srovná;
//    v klidném letu a při hodu zůstává oprava slabá.
//  - Na zemi (před prvním ARM, nebo DISARM a klid 3 s) rychlá oprava
//    (0,5 s) a dolaďování nuly gyra (I člen), za letu se nula nemění.
//
// Konvence (stejná jako dosud): X vpřed, Y vpravo, Z dolů; akcelerometr
// v klidu vodorovně ukazuje Z = +1 g; kladný roll = pravé křídlo dolů,
// kladný pitch = příď nahoru (gyro X/Y kladně zvyšuje roll/pitch).
// ---------------------------------------------------------------------

struct AttitudeInputs {
    float gyroDps[3];        // po odečtení nuly ze selfchecku
    float accelG[3];         // po kalibraci akcelerometru
    bool valid;              // vzorek platný
    bool armed;              // ARM (motor smí běžet)
    float throttlePct;       // povel plynu -100..100 (pro detekci rozletu), bez kanálu -100
};

struct AttitudeOutputs {
    float rollDeg, pitchDeg;
    float accelWeight;       // 0..1 jak moc se teď věří akcelerometru (diagnostika)
    bool inFlight;           // letové zesílení (po ARM)
    bool dynHold;            // pauza akcelerometru po zrychlení / plynu
    // od FW 1.8.0
    float uncertaintyDeg;    // odhad vlastní chyby polohy (chyba měřítka gyra, zahlcení, výpadek)
    float confidence;        // 0..1: 1 = poloze lze věřit, 0 = regulovat jen rychlosti
    float forwardAccG;       // zrychlení vpřed bez složky tíže [g] (rozpoznání hodu)
    float loadG;             // přetížení v ose Z [g], vodorovně 1
    bool still;              // klid (jako na zemi)
    float sinRoll, cosRoll, cosPitch; // aby je regulace nemusela znovu počítat
};

class AttitudeFilter {
public:
    void reset();
    // full = i pomalá část (důvěra v akcelerometr, oprava, výstupní úhly);
    // jinak jen integrace gyra. ESP32-C3 nemá FPU, proto pomalá část běží
    // každý druhý RT cyklus (250 Hz) a ve zbylých regulace (firmware.ino).
    void update(const AttitudeInputs &in, float dtS, uint32_t nowMs, bool full = true);
    const AttitudeOutputs &out() const { return _out; }
    const float *gyroBiasDps() const { return _biasDps; } // dolaďovaná nula (na zemi)
    void resetBias() { _biasDps[0] = _biasDps[1] = _biasDps[2] = 0.0f; }

private:
    void integrate(const AttitudeInputs &in, float dtS);
    float _q[4] = {1, 0, 0, 0};
    float _accLpf[3] = {0, 0, 1};
    float _biasDps[3] = {0, 0, 0};
    float _lastThrottle = -100.0f;
    float _thrRef = -100.0f;        // plyn před chvílí (detekce prudkého přidání)
    uint32_t _thrRefMs = 0;
    uint32_t _dynHoldUntilMs = 0;
    uint32_t _stillSinceMs = 0;
    bool _still = false;
    bool _inFlight = false;
    bool _init = false;
    float _slowDtS = 0.0f;          // čas od poslední pomalé části
    float _corr[3] = {0, 0, 0};     // oprava [rad/s], platí do další pomalé části
    float _uncDeg = 0.0f;           // nejistota náklonu
    float _uncPitchDeg = 0.0f;      // nejistota sklonu (srovnává se pomaleji)
    float _loadLpf = 1.0f;
    uint32_t _lastValidMs = 0;
    float _lastRateDps = 0.0f;
    float _disagreeS = 0.0f;        // jak dlouho akcelerometr trvale nesouhlasí
    AttitudeOutputs _out = {0, 0, 0, false, false, 0, 1, 0, 1, false, 0, 1, 1};
};
