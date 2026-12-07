#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Detekce dosednuti pri ztrate signalu (viz docs/algorithm.md
// "Detekce dosednuti"). Kombinuje vsechny vstupy, ktere modul ma:
//   - klid: gyro vsech os v sumu, |a| ~ 1 g bez zmen, roll/pitch se
//     nemeni, baro: vyska se nemeni a stoupavost ~0 (absolutni vyska se
//     nepouziva, baro jen "uz se nemeni")
//   - "dukaz zeme" (aspon jeden):
//       a) stabilizace drzi velkou korekci a poloha se presto nemeni
//          (model je opreny, rizeni nema ucinek - kridlo na zemi)
//       b) tesne pred klidem naraz (spicka akcelerace)
//       c) rozsireny failsafe krouzi smerovkou a model se netoci (ve
//          vzduchu by se tocit musel)
//   - s dukazem staci LAND_STILL_PROOF_MS klidu, bez nej az
//     LAND_STILL_LONG_MS (vetron muze ve vetru skoro viset - kratky klid
//     bez dukazu nestaci).
// Detekce je vratna: jakykoli pohyb nad LAND_EXIT_* ji okamzite zrusi.
// Kompas se nepouziva (je jen telemetrie).
//
// STINOVY REZIM: dokud LAND_DETECT_ACT == 0, detekce jen hlasi (web UI,
// [diag]) a nic neovlada. Prahy je potreba overit na HW (sum gyra a
// akcelerace na zemi a v letu), teprve potom akci zapnout.
// ---------------------------------------------------------------------

#define LAND_DETECT_ACT          0       // 0 = jen hlasit, 1 = po dosednuti serva na stred + zamek motoru

#define LAND_ARM_DELAY_MS        3000    // po ztrate signalu nejdriv tolik ms nic nehodnotit
#define LAND_GYRO_STILL_DPS      4.0f    // klid: |rate| vsech os pod timto prahem
#define LAND_ACC_STILL_G         0.08f   // klid: | |a| - 1 g | pod timto prahem
#define LAND_ACC_JITTER_G        0.05f   // klid: odchylka vektoru a od jeho klouzaveho prumeru
#define LAND_ATT_STILL_DEG       2.0f    // klid: roll/pitch se od zacatku klidu nezmeni o vic
#define LAND_BARO_STILL_M        1.5f    // klid: vyska se od zacatku klidu nezmeni o vic
#define LAND_BARO_CLIMB_MS       0.5f    // klid: |stoupavost| pod timto prahem
#define LAND_ERR_PROOF_DEG       8.0f    // dukaz a): odchylka roll/pitch od cile po celou dobu klidu aspon tolik °
#define LAND_CORR_PROOF_PCT      15.0f   // dukaz a): a k tomu korekce stabilizace aspon tolik %
#define LAND_IMPACT_G            2.0f    // dukaz b): spicka |a| nad timto prahem
#define LAND_IMPACT_WINDOW_MS    5000    // dukaz b): naraz nejvys tolik ms pred zacatkem klidu
#define LAND_RUDDER_PROOF_PCT    5.0f    // dukaz c): failsafe smerovka aspon tolik %
#define LAND_STILL_PROOF_MS      5000    // doba klidu s dukazem
#define LAND_STILL_LONG_MS       30000   // doba klidu bez dukazu
#define LAND_EXIT_GYRO_DPS       15.0f   // zruseni detekce: |rate| nad prahem
#define LAND_EXIT_ACC_G          0.3f    // zruseni detekce: | |a| - 1 g | nad prahem

enum LandProof : uint8_t {
    LAND_PROOF_NONE      = 0,
    LAND_PROOF_CORR      = 1,  // a) korekce bez ucinku
    LAND_PROOF_IMPACT    = 2,  // b) naraz
    LAND_PROOF_NO_TURN   = 4,  // c) krouzeni bez otaceni
};

struct LandingInputs {
    bool linkOk;
    bool imuOk;
    const float *accelG;      // kalibrovany akcelerometr [3]
    float rollRateDps, pitchRateDps, yawRateDps;
    float rollDeg, pitchDeg;
    bool baroOk;
    float altitudeM, climbRateMs;
    float rollErrDeg, pitchErrDeg;    // odchylka od cile stabilizace
    float rollCorrPct, pitchCorrPct;  // korekce stabilizace (po omezeni max. korekci)
    bool stabActive;                  // stabilizace roll/pitch skutecne zasahuje (rezim, ne kalibrace)
    bool rollCorrUsed;                // false = model bez kridelek (roll korekce nejde na kridelka)
    bool failsafeActive;
    float failsafeRudderPct;
};

class LandingDetector {
public:
    void update(uint32_t nowMs, const LandingInputs &in);

    bool landed() const { return _landed; }
    // Kandidat: klid trva (ms), 0 = neni klid
    uint32_t stillMs() const { return _stillMs; }
    uint8_t proofMask() const { return _proofMask; }

private:
    void resetStill();

    bool _wasLinkLost = false;
    uint32_t _lostSinceMs = 0;
    bool _still = false;
    uint32_t _stillSinceMs = 0;
    uint32_t _stillMs = 0;
    float _stillRoll = 0, _stillPitch = 0, _stillAlt = 0;
    float _accAvg[3] = {0, 0, 1};
    bool _accAvgInit = false;
    uint32_t _lastImpactMs = 0;
    bool _impactSeen = false;
    bool _corrProofDuringStill = false;
    bool _impactProof = false;
    bool _noTurnDuringStill = false;
    uint8_t _proofMask = 0;
    bool _landed = false;
};

extern LandingDetector landingDetector;
