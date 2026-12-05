#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// HMC5883L (součást GY-86, I2C adresa 0x1E) - kompas.
// Dostupný jen přes I2C bypass mód MPU-6050 - Mpu6050::begin() MUSÍ
// proběhnout dřív než Hmc5883l::begin().
// Čte se jen 15 Hz (viz firmware.ino) - jde POUZE o informativní
// telemetrii (kurz), NEPOUŽÍVÁ SE ve stabilizaci ani v regulaci rudder
// (rudder tlumí jen rychlost otáčení z gyra) - kompas je citlivý na
// rušení od motoru/kabelů, viz docs/algorithm.md.
// Po HMC_MAX_FAIL po sobě jdoucích chybách čtení se kompas vyřadí
// (ok()=false, už se nečte) - nezatěžuje sdílenou I2C sběrnici s IMU.
// ---------------------------------------------------------------------
#define HMC_MAX_FAIL 15  // ~1 s při 15 Hz
struct MagSample {
    float magGauss[3];
    bool valid;
};

class Hmc5883l {
public:
    bool begin();
    MagSample read();
    bool ok() const { return _ok; }

private:
    bool _ok = false;
    uint8_t _failCount = 0;
};

extern Hmc5883l hmc5883l;
