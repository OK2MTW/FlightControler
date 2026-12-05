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

// Rozsahy: ±4g, ±500 dps (stejná volba jako v předchozí verzi s MPU-6500)
#define ACCEL_LSB_PER_G   8192.0f
#define GYRO_LSB_PER_DPS  65.5f

Mpu6050 mpu6050;

bool Mpu6050::begin() {
    i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_1, 0x80); // reset
    delay(100);
    i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_1, 0x01); // probuzení, PLL clock
    i2cWriteReg(MPU6050_ADDR, REG_PWR_MGMT_2, 0x00);
    delay(10);

    // DLPF_CFG=3 (42Hz) - potlačení vibrací motoru při vzletu na 100% PWM.
    // Alternativa DLPF_CFG=4 (20Hz) pro ještě silnější filtraci, pokud by
    // 42Hz nestačilo na reálném HW.
    i2cWriteReg(MPU6050_ADDR, REG_CONFIG, 0x03);
    i2cWriteReg(MPU6050_ADDR, REG_SMPLRT_DIV, 0x00);
    i2cWriteReg(MPU6050_ADDR, REG_GYRO_CONFIG, 0x08);  // FS_SEL=1 -> ±500 dps
    i2cWriteReg(MPU6050_ADDR, REG_ACCEL_CONFIG, 0x08); // AFS_SEL=1 -> ±4g

    // I2C bypass mód - zpřístupní HMC5883L (jinak schovaný za MPU-6050).
    // Musí být I2C_MST_EN=0, aby BYPASS_EN skutečně propojil sběrnice.
    i2cWriteReg(MPU6050_ADDR, REG_USER_CTRL, 0x00);
    i2cWriteReg(MPU6050_ADDR, REG_INT_PIN_CFG, 0x02); // BYPASS_EN=1

    uint8_t whoAmI = 0;
    _ok = i2cReadRegs(MPU6050_ADDR, REG_WHO_AM_I, &whoAmI, 1) &&
          (whoAmI == 0x68 || whoAmI == 0x72 || whoAmI == 0x73); // tolerovat klony
    return _ok;
}

ImuSample Mpu6050::read() {
    ImuSample s;
    s.valid = _ok;
    if (!_ok) {
        s.accelG[0] = s.accelG[1] = s.accelG[2] = 0;
        s.gyroDps[0] = s.gyroDps[1] = s.gyroDps[2] = 0;
        return s;
    }

    // Dva oddělené 6B burst-ready (accel, gyro) - registr teploty (0x41-0x42)
    // se vynechává dle zadání, aby se ušetřil I2C čas.
    uint8_t accelRaw[6], gyroRaw[6];
    bool okA = i2cReadRegs(MPU6050_ADDR, REG_ACCEL_XOUT_H, accelRaw, 6);
    bool okG = i2cReadRegs(MPU6050_ADDR, REG_GYRO_XOUT_H, gyroRaw, 6);
    s.valid = okA && okG;
    if (!s.valid) {
        s.accelG[0] = s.accelG[1] = s.accelG[2] = 0;
        s.gyroDps[0] = s.gyroDps[1] = s.gyroDps[2] = 0;
        return s;
    }

    int16_t ax = (int16_t)((accelRaw[0] << 8) | accelRaw[1]);
    int16_t ay = (int16_t)((accelRaw[2] << 8) | accelRaw[3]);
    int16_t az = (int16_t)((accelRaw[4] << 8) | accelRaw[5]);
    int16_t gx = (int16_t)((gyroRaw[0] << 8) | gyroRaw[1]);
    int16_t gy = (int16_t)((gyroRaw[2] << 8) | gyroRaw[3]);
    int16_t gz = (int16_t)((gyroRaw[4] << 8) | gyroRaw[5]);

    s.accelG[0] = ax / ACCEL_LSB_PER_G;
    s.accelG[1] = ay / ACCEL_LSB_PER_G;
    s.accelG[2] = az / ACCEL_LSB_PER_G;
    s.gyroDps[0] = gx / GYRO_LSB_PER_DPS;
    s.gyroDps[1] = gy / GYRO_LSB_PER_DPS;
    s.gyroDps[2] = gz / GYRO_LSB_PER_DPS;
    return s;
}
