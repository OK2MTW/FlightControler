#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// MPU-6050 (součást GY-86, I2C adresa 0x68) - gyro+accel.
// DLPF nastaven na potlačení vibrací motoru (viz docs/algorithm.md).
// Čte se odděleně 6B accel (0x3B) + 6B gyro (0x43), registr teploty
// (0x41-0x42) se vůbec nečte - dle zadání pro úsporu I2C času.
// POZOR: orientace os (který fyzický směr = roll/pitch/yaw) musí být
// ověřena na reálném HW dle montáže GY-86 desky v letadle.
// ---------------------------------------------------------------------
struct ImuSample {
    float accelG[3];
    float gyroDps[3];
    bool valid;
};

class Mpu6050 {
public:
    // Provede i bypass mód pro HMC5883L (INT_PIN_CFG.BYPASS_EN) - musí
    // proběhnout před Hmc5883l::begin().
    bool begin();
    // Čtení každý RT cyklus. Vzorek je neplatný i tehdy, když senzor vrací
    // samé nuly (po výpadku napájení se MPU-6050 probudí uspaný a I2C jinak
    // vypadá v pořádku). Při opakované chybě senzor sám znovu nastaví
    // (bez čekání, nejvýš 1x za REINIT_PERIOD_MS) - i za letu.
    ImuSample read(uint32_t nowMs);

private:
    bool configure();        // zápis registrů bez resetu a bez delay()
    void noteBad(uint32_t nowMs);
    uint8_t _badCount = 0;
    uint32_t _lastReinitMs = 0;
};

extern Mpu6050 mpu6050;
