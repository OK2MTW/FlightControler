#include "ms5611.h"
#include "i2c_bus.h"
#include <Arduino.h>

#define CMD_RESET       0x1E
#define CMD_CONVERT_D1  0x48 // pressure, OSR=4096
#define CMD_CONVERT_D2  0x58 // temperature, OSR=4096
#define CMD_ADC_READ    0x00
#define CMD_PROM_BASE   0xA2 // C1..C6 na 0xA2, 0xA4, ... 0xAC (0xA0=reserved, 0xAE=CRC)

#define MS5611_CONV_TIME_US 9000 // OSR4096 max ~8.22ms dle datasheetu + rezerva

Ms5611 ms5611;

bool Ms5611::readProm() {
    for (int i = 0; i < 6; i++) {
        uint8_t cmd = (uint8_t)(CMD_PROM_BASE + i * 2);
        if (!i2cWriteCommand(_addr, cmd)) return false;
        uint8_t buf[2];
        if (!i2cReadBytes(_addr, buf, 2)) return false;
        _cal[i] = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    }
    return true;
}

bool Ms5611::startConversion(uint8_t cmd) {
    if (!i2cWriteCommand(_addr, cmd)) return false;
    _convStartMicros = micros();
    return true;
}

bool Ms5611::readAdc(uint32_t &out) {
    if (!i2cWriteCommand(_addr, CMD_ADC_READ)) return false;
    uint8_t buf[3];
    if (!i2cReadBytes(_addr, buf, 3)) return false;
    out = ((uint32_t)buf[0] << 16) | ((uint32_t)buf[1] << 8) | buf[2];
    return true;
}

bool Ms5611::begin() {
    _addr = 0x77;
    bool resetOk = i2cWriteCommand(_addr, CMD_RESET);
    if (!resetOk) {
        _addr = 0x76;
        resetOk = i2cWriteCommand(_addr, CMD_RESET);
    }
    if (!resetOk) {
        _ok = false;
        return false;
    }
    delay(3); // reset potřebuje ~2.8ms - jen jednou při startu, mimo RT smyčku

    _ok = readProm();
    if (_ok) {
        _state = startConversion(CMD_CONVERT_D1) ? ST_WAIT_D1 : ST_IDLE;
    }
    return _ok;
}

void Ms5611::computeCompensated() {
    // MS5611 datasheet, 1. řád kompenzace. C1..C6 = _cal[0..5].
    int64_t dT = (int64_t)_d2 - ((int64_t)_cal[4] << 8);
    int64_t TEMP = 2000 + (dT * (int64_t)_cal[5]) / 8388608LL;
    int64_t OFF = ((int64_t)_cal[1] << 16) + ((((int64_t)_cal[3]) * dT) >> 7);
    int64_t SENS = ((int64_t)_cal[0] << 15) + ((((int64_t)_cal[2]) * dT) >> 8);

    // 2. řád - nízkoteplotní korekce (datasheet: aktivní pod 20 °C, s
    // další korekcí pod -15 °C). Bez ní zbývá teplotně závislá chyba
    // tlaku, která se navenek projeví jako pozvolný drift vypočtené
    // výšky o několik metrů během prvních minut po zapnutí, dokud se
    // čip senzoru tepelně neustálí ("self-heating") - i po ručním
    // vynulování by se tak výška dál "plazila". Viz README-status.md.
    if (TEMP < 2000) {
        int64_t t2 = (dT * dT) >> 31;
        int64_t tempDiff = TEMP - 2000;
        int64_t off2 = (5 * tempDiff * tempDiff) / 2;
        int64_t sens2 = (5 * tempDiff * tempDiff) / 4;
        if (TEMP < -1500) {
            int64_t tempDiff2 = TEMP + 1500;
            off2 += 7 * tempDiff2 * tempDiff2;
            sens2 += (11 * tempDiff2 * tempDiff2) / 2;
        }
        TEMP -= t2;
        OFF -= off2;
        SENS -= sens2;
    }

    int64_t P = (((int64_t)_d1 * SENS) >> 21) - OFF;
    P = P >> 15;

    _temperatureC = TEMP / 100.0f;
    _pressurePa = (float)P; // výsledek formule je numericky přímo v Pa (0.01 mbar jednotky)
}

bool Ms5611::update(uint32_t nowMicros) {
    if (!_ok) return false;

    switch (_state) {
        case ST_IDLE:
            _state = startConversion(CMD_CONVERT_D1) ? ST_WAIT_D1 : ST_IDLE;
            return false;

        case ST_WAIT_D1:
            if (nowMicros - _convStartMicros < MS5611_CONV_TIME_US) return false;
            if (!readAdc(_d1)) { _state = ST_IDLE; return false; }
            _state = startConversion(CMD_CONVERT_D2) ? ST_WAIT_D2 : ST_IDLE;
            return false;

        case ST_WAIT_D2:
            if (nowMicros - _convStartMicros < MS5611_CONV_TIME_US) return false;
            if (!readAdc(_d2)) { _state = ST_IDLE; return false; }
            computeCompensated();
            _state = startConversion(CMD_CONVERT_D1) ? ST_WAIT_D1 : ST_IDLE;
            return true; // čerstvý tlak k dispozici
    }
    return false;
}
