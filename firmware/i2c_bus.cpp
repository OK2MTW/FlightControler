#include "i2c_bus.h"
#include "config.h"
#include <Arduino.h>
#include <Wire.h>

#define I2C_ERROR_THRESHOLD 5
#define I2C_TIMEOUT_MS 30

static uint8_t consecutiveErrors = 0;
static bool healthy = true;

static void beginWire() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    Wire.setTimeOut(I2C_TIMEOUT_MS);
}

void i2cBusInit() {
    beginWire();
    consecutiveErrors = 0;
    healthy = true;
}

static void noteResult(bool ok) {
    if (ok) {
        consecutiveErrors = 0;
        healthy = true;
        return;
    }
    healthy = false;
    consecutiveErrors++;
    if (consecutiveErrors >= I2C_ERROR_THRESHOLD) {
        i2cBusRecover();
        consecutiveErrors = 0;
    }
}

bool i2cWriteReg(uint8_t addr7, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr7);
    Wire.write(reg);
    Wire.write(value);
    bool ok = (Wire.endTransmission() == 0);
    noteResult(ok);
    return ok;
}

bool i2cReadRegs(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(addr7);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) { // repeated start, drz sbernici
        noteResult(false);
        return false;
    }
    uint8_t got = Wire.requestFrom(addr7, len);
    if (got != len) {
        noteResult(false);
        return false;
    }
    for (uint8_t i = 0; i < len; i++) buf[i] = (uint8_t)Wire.read();
    noteResult(true);
    return true;
}

bool i2cWriteCommand(uint8_t addr7, uint8_t cmd) {
    Wire.beginTransmission(addr7);
    Wire.write(cmd);
    bool ok = (Wire.endTransmission() == 0);
    noteResult(ok);
    return ok;
}

bool i2cReadBytes(uint8_t addr7, uint8_t *buf, uint8_t len) {
    uint8_t got = Wire.requestFrom(addr7, len);
    if (got != len) {
        noteResult(false);
        return false;
    }
    for (uint8_t i = 0; i < len; i++) buf[i] = (uint8_t)Wire.read();
    noteResult(true);
    return true;
}

void i2cBusRecover() {
    Wire.end();

    // Bit-bang recovery: pokud slave drzi SDA low upostred prerusene
    // transakce, generuj hodinove pulzy na SCL dokud SDA nepustí, pak
    // rucne vygeneruj STOP condition. Provoz jako jediny master na
    // sbernici - beznych push-pull GPIO vystupu je pro tento jednorazovy
    // zachranny ukon dostatecne (neni to normalni I2C provoz).
    pinMode(PIN_I2C_SCL, OUTPUT);
    pinMode(PIN_I2C_SDA, INPUT_PULLUP);
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(5);

    for (int i = 0; i < 9; i++) {
        if (digitalRead(PIN_I2C_SDA) == HIGH) break;
        digitalWrite(PIN_I2C_SCL, LOW);
        delayMicroseconds(5);
        digitalWrite(PIN_I2C_SCL, HIGH);
        delayMicroseconds(5);
    }

    pinMode(PIN_I2C_SDA, OUTPUT);
    digitalWrite(PIN_I2C_SDA, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SDA, HIGH);
    delayMicroseconds(5);

    beginWire();
}

bool i2cBusHealthy() { return healthy; }
