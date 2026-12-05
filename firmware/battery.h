#pragma once
#include <stdint.h>
#include "settings.h"

// ---------------------------------------------------------------------
// Měření napětí baterie (až 6S) přes externí odporový dělič na GP0
// (ADC1_0, viz config.h PIN_BATT_ADC). Zapojení: Vbat -> R1 -> ADC pin
// -> R2 -> GND. Hodnoty R1/R2 (v kΩ, viz settings.h) se zadávají ve
// web UI podle skutečně použitých rezistorů - firmware z nich přepočítá
// napětí na ADC pinu (analogReadMilliVolts - využívá tovární ADC
// kalibraci čipu, přesnější než surový analogRead()) zpět na napětí
// baterie: Vbat = Vadc * (R1+R2)/R2.
//
// Aktivní, když s.battAdcEnabled (nezávisle na výstupním režimu) - jinak
// vrací 0 a batteryActive()==false. Napětí z telemetrie Matek převodníku
// (CRSF 0x08) je samostatný druhý zdroj, viz firmware.ino MatekBattery.
// ---------------------------------------------------------------------
void batteryInit();
// Volat každý RT cyklus (neblokující - jen ADC čtení + EMA filtr).
void batteryUpdate(const Settings &s);
float batteryVoltage(); // poslední filtrovaná hodnota, ve voltech (0, pokud !batteryActive())
bool batteryActive();   // true, pokud měření právě reálně probíhá
