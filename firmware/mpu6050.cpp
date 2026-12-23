#include "mpu6050.h"
#include "i2c_bus.h"
#include <Arduino.h>

#define MPU6050_ADDR      0x68

#define REG_SMPLRT_DIV    0x19
#define REG_CONFIG        0x1A
#define REG_GYRO_CONFIG   0x1B
#define REG_ACCEL_CONFIG  0x1C
#define REG_INT_PIN_CFG   0x37
#define REG_USER_CTRL     0x6A
#define REG_PWR_MGMT_1    0x6B
#define REG_PWR_MGMT_2    0x6C
#define REG_ACCEL_XOUT_H  0x3B
#define REG_GYRO_XOUT_H   0x43
#define REG_WHO_AM_I      0x75

// Rozsahy (od FW 1.8.0): ±8 g, ±2000 dps. Při ±500 dps se gyro v rychlém
// výkrutu nebo vývrtce zahltilo a odhad polohy se ztratil (tools/stab-sim).
// Kalibrace a nula gyra se ukládají v g a °/s, změna rozsahu je nemění.
#define ACCEL_LSB_PER_G   4096.0f
#define GYRO_LSB_PER_DPS  16.4f
#define BAD_LIMIT         5      // tolik chybných čtení po sobě -> znovu nastavit senzor
#define REINIT_PERIOD_MS  250

Mpu6050 mpu6050;

bool Mpu6050::configure() {
    bool ok = i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_1, 0x01); // probuzení, PLL clock
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_2, 0x00);
    // DLPF_CFG=3 (42Hz) - potlačení vibrací motoru při vzletu na 100% PWM.
    // Alternativa DLPF_CFG=4 (20Hz) pro ještě silnější filtraci, pokud by
    // 42Hz nestačilo na reálném HW.
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_CONFIG, 0x03);
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_SMPLRT_DIV, 0x00);
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_GYRO_CONFIG, 0x18);  // FS_SEL=3 -> ±2000 dps
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_ACCEL_CONFIG, 0x10); // AFS_SEL=2 -> ±8 g
    // I2C bypass mód - zpřístupní HMC5883L (jinak schovaný za MPU-6050).
    // Musí být I2C_MST_EN=0, aby BYPASS_EN skutečně propojil sběrnice.
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_USER_CTRL, 0x00);
    ok = ok && i2cWriteReg(MPU6050_ADDR, REG_INT_PIN_CFG, 0x02); // BYPASS_EN=1
    uint8_t whoAmI = 0;
    return ok && i2cReadRegs(MPU6050_ADDR, REG_WHO_AM_I, &whoAmI, 1) &&
           (whoAmI == 0x68 || whoAmI == 0x72 || whoAmI == 0x73); // tolerovat klony
}

bool Mpu6050::begin() {
    i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_1, 0x80); // reset
    delay(100);
    i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_1, 0x01);
    delay(10);
    const bool ok = configure();
    if (!ok) _badCount = BAD_LIMIT; // read() to bude zkoušet dál
    return ok;
}

void Mpu6050::noteBad(uint32_t nowMs) {
    if (_badCount < BAD_LIMIT) { _badCount++; return; }
    if (nowMs - _lastReinitMs < REINIT_PERIOD_MS) return;
    _lastReinitMs = nowMs;
    if (configure()) _badCount = 0;
}

ImuSample Mpu6050::read(uint32_t nowMs) {
    ImuSample s = {{0, 0, 0}, {0, 0, 0}, false};
    if (_badCount >= BAD_LIMIT) { noteBad(nowMs); return s; }

    // Dva oddělené 6B burst-ready (accel, gyro) - registr teploty (0x41-0x42)
    // se vynechává dle zadání, aby se ušetřil I2C čas.
    uint8_t raw[12];
    bool ok = i2cReadRegs(MPU6050_ADDR, REG_ACCEL_XOUT_H, raw, 6) &&
              i2cReadRegs(MPU6050_ADDR, REG_GYRO_XOUT_H, raw + 6, 6);
    bool allZero = true;
    for (int i = 0; i < 12; i++) if (raw[i]) allZero = false;
    if (!ok || allZero) { noteBad(nowMs); return s; }
    _badCount = 0;

    for (int i = 0; i < 3; i++) {
        s.accelG[i] = (int16_t)((raw[2 * i] << 8) | raw[2 * i + 1]) / ACCEL_LSB_PER_G;
        s.gyroDps[i] = (int16_t)((raw[6 + 2 * i] << 8) | raw[7 + 2 * i]) / GYRO_LSB_PER_DPS;
    }
    s.valid = true;
    return s;
}
