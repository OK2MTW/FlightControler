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
    ImuSample read();

private:
    bool _ok = false;
};

extern Mpu6050 mpu6050;
