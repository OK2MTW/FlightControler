#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Neblokující I2C wrapper s auto-recovery pro GY-86 blízko motoru
// (riziko EMI/zamrznutí sběrnice) - viz docs/algorithm.md.
// Wire.setTimeOut() zajišťuje, že jedna transakce nemůže RT smyčku
// zablokovat na neurčito; opakované chyby spustí bit-bang bus recovery.
// ---------------------------------------------------------------------
void i2cBusInit();

bool i2cWriteReg(uint8_t addr7, uint8_t reg, uint8_t value);
bool i2cReadRegs(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t len);

// Pro senzory bez klasického "registr+hodnota" vzoru (např. MS5611,
// který používá jednobajtové příkazy bez odděleného registru).
bool i2cWriteCommand(uint8_t addr7, uint8_t cmd);
bool i2cReadBytes(uint8_t addr7, uint8_t *buf, uint8_t len);

// Bit-bang recovery (až 9 hodinových pulzů na SCL dokud slave nepustí
// SDA, pak ruční STOP condition) + reinit Wire. Volá se automaticky po
// I2C_ERROR_THRESHOLD po sobě jdoucích chybách, lze volat i ručně.
void i2cBusRecover();

bool i2cBusHealthy();
