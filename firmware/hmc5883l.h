#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// HMC5883L (součást GY-86, I2C adresa 0x1E) - kompas.
// Dostupný jen přes I2C bypass mód MPU-6050 - Mpu6050::begin() MUSÍ
// proběhnout dřív než Hmc5883l::begin().
// Čte se jen 10-20 Hz (viz firmware.ino) - v tomto prototypu jde o
// informativní telemetrii (heading), NEPOUŽÍVÁ SE v regulaci rudder
// (chybí hard/soft-iron kalibrace) - viz docs/algorithm.md.
// ---------------------------------------------------------------------
struct MagSample {
    float magGauss[3];
    bool valid;
};

class Hmc5883l {
public:
    bool begin();
    MagSample read();

private:
    bool _ok = false;
};

extern Hmc5883l hmc5883l;
