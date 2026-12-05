#include "battery.h"
#include "config.h"
#include <Arduino.h>

static float filteredVoltage = 0.0f;
static bool filterInit = false;
static bool activeNow = false;

void batteryInit() {
    analogReadResolution(12); // explicitní - výchozí na ESP32-C3, jistota napříč verzemi jádra
    pinMode(PIN_BATT_ADC, INPUT);
}

void batteryUpdate(const Settings &s) {
    // S Matek převodníkem (OUTPUT_CRSF_CONVERTER) už napětí baterie
    // posílá jeho vlastní telemetrie (viz functional-spec.md) - vlastní
    // ADC měření by bylo duplicitní/potenciálně konfliktní, proto se v
    // tomto režimu automaticky potlačí bez ohledu na battAdcEnabled.
    activeNow = s.battAdcEnabled && s.outputMode != OUTPUT_CRSF_CONVERTER;
    if (!activeNow) {
        filterInit = false; // pri pristim zapnuti zacit cistou stopu, ne skokem ze stare hodnoty
        return;
    }

    uint32_t mv = analogReadMilliVolts(PIN_BATT_ADC); // kalibrované napětí na pinu (tovární eFuse kalibrace)
    float vAdc = mv / 1000.0f;

    float r1 = s.battDividerR1kOhm;
    float r2 = (s.battDividerR2kOhm > 0.01f) ? s.battDividerR2kOhm : 0.01f; // ochrana proti dělení nulou
    float vBat = vAdc * (r1 + r2) / r2;

    if (!filterInit) {
        filteredVoltage = vBat;
        filterInit = true;
    } else {
        filteredVoltage = filteredVoltage * 0.9f + vBat * 0.1f; // stejný princip jako baro.cpp - potlačit ADC šum
    }
}

float batteryVoltage() { return activeNow ? filteredVoltage : 0.0f; }
bool batteryActive() { return activeNow; }
