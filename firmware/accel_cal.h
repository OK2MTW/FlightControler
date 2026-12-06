#pragma once
#include <stdint.h>
#include "mpu6050.h"
#include "settings.h"

// ---------------------------------------------------------------------
// 6-bodová kalibrace akcelerometru s celým modelem (web UI průvodce
// s obrázky letadla). Pořadí poloh modelu:
//   0 vodorovně, 1 na zádech, 2 příď nahoru, 3 příď dolů,
//   4 levé křídlo nahoru, 5 pravé křídlo nahoru.
// Senzor nemusí být v modelu natočený nijak konkrétně: u každé polohy se
// zjistí, která osa senzoru je svisle. Dvojice poloh (0/1, 2/3, 4/5) musí
// být na stejné ose s opačným znaménkem a každá dvojice na jiné ose než
// předchozí - tím se pozná i špatně natočený model.
//
// Kontroly:
//  - každé měření (ACCEL_CAL_AVG_MS): model v klidu, velikost zrychlení
//    ~1 g, náklon od svislé osy max. ACCEL_CAL_MAX_TILT_DEG, správná
//    poloha vůči předchozím; chyba = krok se neuloží, uživatel ho zopakuje
//    nebo kalibraci ukončí;
//  - výsledek (fit elipsoidu - offset a měřítko pro každou osu, nevadí mu
//    mírný náklon): offset a měřítko v mezích; chyba = kalibrace se
//    NEULOŽÍ (zůstane předchozí) a stav ACC_CAL_FAILED.
// Viz docs/functional-spec.md.
// ---------------------------------------------------------------------
#define ACCEL_CAL_STEPS        6
#define ACCEL_CAL_AVG_MS       2000
#define ACCEL_CAL_MAX_STD_G    0.05f   // směrodatná odchylka během měření (pohyb)
#define ACCEL_CAL_MIN_G        0.80f   // velikost zrychlení (nekalibrovaná)
#define ACCEL_CAL_MAX_G        1.20f
#define ACCEL_CAL_MAX_TILT_DEG 30.0f
#define ACCEL_CAL_MAX_OFFSET_G 0.25f   // MPU-6050: typicky do ±0,08 g
#define ACCEL_CAL_MIN_SCALE    0.85f   // MPU-6050: citlivost typicky ±3 %
#define ACCEL_CAL_MAX_SCALE    1.15f
#define ACCEL_CAL_IDLE_TIMEOUT_MS (10UL * 60UL * 1000UL) // zapomenutý průvodce (stabilizace je během něj vypnutá)

enum AccelCalStepState : uint8_t {
    ACC_CAL_IDLE = 0,
    ACC_CAL_WAIT_FOR_CAPTURE = 1,
    ACC_CAL_AVERAGING = 2,
    ACC_CAL_DONE = 3,     // hotovo a uloženo (jen informace pro UI, průvodce neběží)
    ACC_CAL_FAILED = 4,   // výsledek mimo meze, nic se neuložilo (průvodce neběží)
};

enum AccelCalError : uint8_t {
    ACC_ERR_NONE = 0,
    ACC_ERR_MOVED = 1,        // model se během měření hýbal
    ACC_ERR_MAGNITUDE = 2,    // velikost zrychlení není ~1 g (vadný senzor / otřes)
    ACC_ERR_TILTED = 3,       // žádná osa senzoru není dost svisle
    ACC_ERR_WRONG_POSE = 4,   // poloha neodpovídá kroku (stejná jako dřív, neotočeno)
    ACC_ERR_FIT = 5,          // výpočet nekonvergoval (výsledek)
    ACC_ERR_RANGE = 6,        // offset nebo měřítko mimo meze (výsledek)
};

class AccelCalWizard {
public:
    void start();
    void requestCapture();

    // Volat každý RT cyklus. Pokud právě proběhl poslední krok a výsledek je
    // v pořádku, justFinished=true a settingsOut.cal je aktualizované (nutno uložit).
    void update(const ImuSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished);

    void cancel() { _state = ACC_CAL_IDLE; _step = 0; _err = ACC_ERR_NONE; }
    // Průvodce běží (stabilizace musí být vypnutá). DONE/FAILED už ne.
    bool active() const { return _state == ACC_CAL_WAIT_FOR_CAPTURE || _state == ACC_CAL_AVERAGING; }
    uint8_t currentStep() const { return _step; }
    AccelCalStepState state() const { return _state; }
    AccelCalError lastError() const { return _err; }
    // Požadavek na polohu v aktuálním kroku (pro živou kontrolu v UI):
    // needAxis 0..2 a needSign ±1 = přesně tato osa; needAxis -1 = libovolná
    // osa mimo usedMask (bit = osa už použitá předchozí dvojicí).
    int8_t needAxis() const;
    int8_t needSign() const;
    uint8_t usedMask() const;
    // Výsledek posledního výpočtu (i neplatného) - pro diagnostiku v UI.
    const float *resultOffset() const { return _resOffset; }
    const float *resultScale() const { return _resScale; }

private:
    bool solve(float offset[3], float scale[3]) const;

    AccelCalStepState _state = ACC_CAL_IDLE;
    AccelCalError _err = ACC_ERR_NONE;
    uint8_t _step = 0;
    double _sum[3] = {0, 0, 0};
    double _sumSq[3] = {0, 0, 0};
    uint32_t _sampleCount = 0;
    uint32_t _avgStartMs = 0;
    uint32_t _lastActivityMs = 0;
    float _samples[ACCEL_CAL_STEPS][3];
    int8_t _axis[ACCEL_CAL_STEPS];   // svislá osa senzoru v daném kroku
    int8_t _sign[ACCEL_CAL_STEPS];   // +1 = osa míří nahoru
    float _resOffset[3] = {0, 0, 0};
    float _resScale[3] = {1, 1, 1};
};

extern AccelCalWizard accelCalWizard;
