#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Přímý PWM výstup pro 4 servo kanály (LEDC periferie) - alternativa
// k Matek CRSF->PWM převodníku, viz docs/functional-spec.md "Výstupní
// režim" a settings.h ServoOutputMode::OUTPUT_DIRECT_PWM.
//
// Standardní RC konvence: 50Hz rámec, 1000-2000us puls (1500us = střed).
// Piny (index dle StabAxis v settings.h) - viz config.h PIN_DIRECT_PWM_*.
//
// Volá se JEN pokud je aktivní OUTPUT_DIRECT_PWM - v opačném režimu tyto
// piny slouží jako UART k Matek převodníku (viz firmware.ino).
// ---------------------------------------------------------------------
void pwmServoInit();
// axis = 0..AXIS_COUNT-1 (viz StabAxis), percent = -100..100 (stick škála)
void pwmServoWrite(uint8_t axis, int16_t percent);
