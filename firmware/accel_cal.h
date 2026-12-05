#pragma once
#include <stdint.h>
#include "mpu6050.h"
#include "settings.h"

// ---------------------------------------------------------------------
// 6-bodová kalibrace akcelerometru (web UI průvodce s vizuální
// nápovědou orientace). Pořadí kroků: +X nahoru, -X nahoru, +Y nahoru,
// -Y nahoru, +Z nahoru, -Z nahoru. Po každém natočení uživatel ve web
// UI potvrdí ("requestCapture") a wizard průměruje ACCEL_CAL_AVG_MS.
// Viz docs/functional-spec.md.
// ---------------------------------------------------------------------
#define ACCEL_CAL_STEPS   6
#define ACCEL_CAL_AVG_MS  2000

enum AccelCalStepState : uint8_t {
    ACC_CAL_IDLE = 0,
    ACC_CAL_WAIT_FOR_CAPTURE = 1,
    ACC_CAL_AVERAGING = 2,
    ACC_CAL_DONE = 3,
};

class AccelCalWizard {
public:
    void start();
    void requestCapture();

    // Volat každý RT cyklus. Pokud právě proběhl poslední krok,
    // justFinished=true a settingsOut.cal je aktualizované (nutno uložit).
    void update(const ImuSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished);

    void cancel() { _state = ACC_CAL_IDLE; _step = 0; }
    bool active() const { return _state != ACC_CAL_IDLE; }
    uint8_t currentStep() const { return _step; }
    AccelCalStepState state() const { return _state; }

private:
    AccelCalStepState _state = ACC_CAL_IDLE;
    uint8_t _step = 0;
    float _accum[3] = {0, 0, 0};
    uint32_t _sampleCount = 0;
    uint32_t _avgStartMs = 0;
    float _samples[ACCEL_CAL_STEPS][3];
};

extern AccelCalWizard accelCalWizard;
