#include "dshot_esc.h"
#include "config.h"
#include "crsf.h"
#include <Arduino.h>
#include <DShotRMT.h>

#define ESC_PWM_FREQ_HZ   50
#define ESC_PWM_RES_BITS  14
#define ESC_PWM_MAX_DUTY  ((1u << ESC_PWM_RES_BITS) - 1u)
#define ESC_PWM_PERIOD_US (1000000u / ESC_PWM_FREQ_HZ)
#define ESC_STOP_STICK_PERCENT (-95)

static DShotRMT *escDriver = nullptr;
static DshotMode currentMode = DSHOT_OUT_OFF;
static bool desiredReversed = false;
static bool pwmAttached = false;
static bool beaconPending = false;

void dshotEscApply(DshotMode mode) {
    if (mode == currentMode) return;

    // uvolnit predchozi periferii (RMT nebo LEDC) pri kazde zmene rezimu
    if (escDriver) {
        delete escDriver;
        escDriver = nullptr;
    }
    if (pwmAttached) {
        ledcDetach(PIN_DSHOT_ESC);
        pwmAttached = false;
    }
    currentMode = mode;
    if (mode == DSHOT_OUT_OFF) return;

    if (mode == DSHOT_OUT_PWM) {
        pwmAttached = ledcAttach(PIN_DSHOT_ESC, ESC_PWM_FREQ_HZ, ESC_PWM_RES_BITS);
        Serial.printf("[esc] GP%d standardni PWM, attach=%d\n", PIN_DSHOT_ESC, (int)pwmAttached);
        if (!pwmAttached) currentMode = DSHOT_OUT_OFF;
        return;
    }

    dshot_mode_t libMode = (mode == DSHOT_OUT_600) ? DSHOT600 : DSHOT300;
    // is_bidirectional=false - jen jednosměrný výstup, viz dshot_esc.h.
    escDriver = new DShotRMT((gpio_num_t)PIN_DSHOT_ESC, libMode, false);
    dshot_result_t r = escDriver->begin();
    Serial.printf("[dshot] begin mode=%d ok=%d\n", (int)mode, (int)r.success);
    if (!r.success) {
        delete escDriver;
        escDriver = nullptr;
        currentMode = DSHOT_OUT_OFF;
        return;
    }
    if (desiredReversed) escDriver->setMotorSpinDirection(true);
}

void dshotEscSendThrottle(int16_t throttleStickPercent) {
    if (currentMode == DSHOT_OUT_PWM) {
        if (!pwmAttached) return;
        if (throttleStickPercent > 100) throttleStickPercent = 100;
        if (throttleStickPercent < -100) throttleStickPercent = -100;
        // stejna konvence jako CRSF stick skala: -100..100 -> 1000..2000us
        uint32_t pulseUs = 1500u + (int32_t)throttleStickPercent * 5;
        uint32_t duty = (uint32_t)((uint64_t)pulseUs * ESC_PWM_MAX_DUTY / ESC_PWM_PERIOD_US);
        ledcWrite(PIN_DSHOT_ESC, duty);
        return;
    }
    if (!escDriver) {
        beaconPending = false;
        return;
    }
    float enginePercent = stickPercentToEnginePercent(throttleStickPercent); // 0..100
    // Páka dole často nedá přesně -100 (např. -97 = 1,5 % výkonu) - BLHeli
    // ale armuje JEN na nulovém throttle, jinak motor nikdy nerozběhne.
    // Pásmo do -95 % (stejný práh jako selfcheck) proto posílá stop.
    if (throttleStickPercent <= ESC_STOP_STICK_PERCENT) {
        if (beaconPending) {
            beaconPending = false;
            escDriver->sendCommand(DSHOT_CMD_BEACON1);
        } else {
            escDriver->sendThrottle(0); // DSHOT_CMD_MOTOR_STOP
        }
    } else {
        beaconPending = false; // motor bezi - pipnuti nema smysl, zahodit
        escDriver->sendThrottlePercent(enginePercent);
    }
}

void dshotEscRequestBeacon() {
    if (escDriver) beaconPending = true;
}

void dshotEscSetReversed(bool reversed) {
    desiredReversed = reversed;
    if (escDriver) escDriver->setMotorSpinDirection(reversed);
    // U standardniho PWM ESC vystupu nema "reversed" smysl (smer otaceni
    // se resi jen fyzickym prepojenim faz motoru) - ignorovano.
}

bool dshotEscActive() { return escDriver != nullptr || pwmAttached; }
