#include "pwm_servo.h"
#include "config.h"
#include "settings.h"
#include <Arduino.h>

#define PWM_SERVO_FREQ_HZ   50
#define PWM_SERVO_RES_BITS  14
#define PWM_SERVO_MAX_DUTY  ((1u << PWM_SERVO_RES_BITS) - 1u)
#define PWM_SERVO_PERIOD_US (1000000u / PWM_SERVO_FREQ_HZ)

static const uint8_t PWM_SERVO_PINS[AXIS_COUNT] = {
    PIN_DIRECT_PWM_AILERON_L,
    PIN_DIRECT_PWM_AILERON_R,
    PIN_DIRECT_PWM_ELEVATOR,
    PIN_DIRECT_PWM_RUDDER,
};

void pwmServoInit() {
    for (uint8_t i = 0; i < AXIS_COUNT; i++) {
        bool ok = ledcAttach(PWM_SERVO_PINS[i], PWM_SERVO_FREQ_HZ, PWM_SERVO_RES_BITS);
        Serial.printf("[pwm_servo] GP%d attach=%d\n", PWM_SERVO_PINS[i], (int)ok);
        // neutrální poloha hned od začátku, ne 0% duty (motor/servo by
        // jinak na okamžik videl nedefinovany/nulovy puls)
        pwmServoWrite(i, 0);
    }
}

void pwmServoWrite(uint8_t axis, int16_t percent) {
    if (axis >= AXIS_COUNT) return;
    if (percent > 100) percent = 100;
    if (percent < -100) percent = -100;
    // -100..100 -> 1000..2000us (stejná konvence jako CRSF stick škála)
    uint32_t pulseUs = 1500u + (int32_t)percent * 5;
    uint32_t duty = (uint32_t)((uint64_t)pulseUs * PWM_SERVO_MAX_DUTY / PWM_SERVO_PERIOD_US);
    ledcWrite(PWM_SERVO_PINS[axis], duty);
}
