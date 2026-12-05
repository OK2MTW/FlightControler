#include "hmc5883l.h"
#include "i2c_bus.h"
#include <Arduino.h>

#define HMC5883L_ADDR   0x1E

#define REG_CONFIG_A    0x00
#define REG_CONFIG_B    0x01
#define REG_MODE        0x02
#define REG_DATA_X_MSB  0x03
#define REG_ID_A        0x0A

#define MAG_LSB_PER_GAUSS 1090.0f // odpovídá gain 0x20 v CONFIG_B (±1.3 Ga rozsah)

Hmc5883l hmc5883l;

bool Hmc5883l::begin() {
    uint8_t idA = 0;
    // identifikační registr - 'H' = 0x48 u pravého HMC5883L
    _ok = i2cReadRegs(HMC5883L_ADDR, REG_ID_A, &idA, 1) && (idA == 0x48);
    if (!_ok) return false;

    i2cWriteReg(HMC5883L_ADDR, REG_CONFIG_A, 0x70); // 8-vzorkový avg, 15Hz, normal mode
    i2cWriteReg(HMC5883L_ADDR, REG_CONFIG_B, 0x20); // gain 1090 LSB/Gauss
    i2cWriteReg(HMC5883L_ADDR, REG_MODE, 0x00);     // kontinuální měření
    return true;
}

MagSample Hmc5883l::read() {
    MagSample s;
    s.valid = _ok;
    if (!_ok) {
        s.magGauss[0] = s.magGauss[1] = s.magGauss[2] = 0;
        return s;
    }

    // POZOR: pořadí registrů HMC5883L je X, Z, Y (ne X,Y,Z) - datasheet kvirk.
    uint8_t raw[6];
    if (!i2cReadRegs(HMC5883L_ADDR, REG_DATA_X_MSB, raw, 6)) {
        if (++_failCount >= HMC_MAX_FAIL) {
            _ok = false; // vyřadit - dál se nečte (viz hmc5883l.h)
            Serial.println("[rt] hmc5883l: opakovane selhani cteni - kompas vyrazen");
        }
        s.valid = false;
        s.magGauss[0] = s.magGauss[1] = s.magGauss[2] = 0;
        return s;
    }

    _failCount = 0;
    int16_t x = (int16_t)((raw[0] << 8) | raw[1]);
    int16_t z = (int16_t)((raw[2] << 8) | raw[3]);
    int16_t y = (int16_t)((raw[4] << 8) | raw[5]);

    s.magGauss[0] = x / MAG_LSB_PER_GAUSS;
    s.magGauss[1] = y / MAG_LSB_PER_GAUSS;
    s.magGauss[2] = z / MAG_LSB_PER_GAUSS;
    return s;
}
