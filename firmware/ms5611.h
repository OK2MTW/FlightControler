#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// MS5611 (součást GY-86, I2C adresa 0x77 nebo 0x76) - barometr.
// Neblokující stavový automat - konverze OSR4096 trvá ~9ms, rozprostřena
// přes více volání update() (žádný delay() v RT smyčce). Naplní se
// D1(tlak)+D2(teplota) střídavě, výsledná kompenzace proběhne po každém
// dokončeném D1 čtení (D2/teplota se používá z posledního platného
// měření - teplota se mění pomalu, nemusí se přepočítávat každý cyklus).
// Kompenzace odpovídá 1. řádu dle MS5611 datasheetu (bez druhořadé
// nízkoteplotní korekce) - ověřit přesnost na reálném HW.
// ---------------------------------------------------------------------
class Ms5611 {
public:
    bool begin(); // zkusí 0x77, pak 0x76
    // Volat každý RT cyklus (neblokující). Vrací true, pokud v tomto
    // volání došlo k dokončení nového D1 (tlak) měření.
    bool update(uint32_t nowMicros);

    float pressurePa() const { return _pressurePa; }
    float temperatureC() const { return _temperatureC; }
    bool valid() const { return _ok; }

private:
    enum State { ST_IDLE, ST_WAIT_D1, ST_WAIT_D2 };
    State _state = ST_IDLE;
    uint8_t _addr = 0x77;
    bool _ok = false;
    uint16_t _cal[6] = {0, 0, 0, 0, 0, 0}; // C1..C6 z PROM
    uint32_t _d1 = 0, _d2 = 0;
    uint32_t _convStartMicros = 0;
    float _pressurePa = 101325.0f;
    float _temperatureC = 15.0f;

    bool readProm();
    bool startConversion(uint8_t cmd);
    bool readAdc(uint32_t &out);
    void computeCompensated();
};

extern Ms5611 ms5611;
