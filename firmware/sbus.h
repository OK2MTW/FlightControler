#pragma once
#include <stdint.h>
#include "config.h"

// ---------------------------------------------------------------------
// SBUS parser - alternativní vstupní protokol k CRSF (viz
// docs/functional-spec.md). Jednosměrný, bez telemetrie.
// Rámec: [0x0F][22B kanálů][1B flagy][0x00]. Kanálové kódování (11-bit,
// 172-1811, střed 992) je shodné s CRSF, takže se pro rozbalení znovu
// použije crsfUnpackChannels() z crsf.h/.cpp.
// UART nastavení: 100000 baud, 8E2, invertovaný signál (viz firmware.ino
// - řešeno softwarově přes invert parametr HardwareSerial::begin()).
// ---------------------------------------------------------------------
class SbusParser {
public:
    void reset();
    // Zpracuje jeden přijatý bajt. Vrátí true, pokud tím vznikl kompletní
    // platný rámec (channels() je pak aktuální).
    bool processByte(uint8_t b);

    const uint16_t *channels() const { return _channels; }
    bool frameLost() const { return _frameLost; }   // SBUS FRAME_LOST flag
    bool failsafe() const { return _failsafe; }      // SBUS FAILSAFE flag (přijímač sám hlásí ztrátu spojení)

private:
    enum State { WAIT_START, COLLECT };
    State _state = WAIT_START;
    uint8_t _buf[23]; // 22B kanálů + 1B flagy
    uint8_t _collected = 0;
    uint16_t _channels[CRSF_NUM_CHANNELS];
    bool _frameLost = false;
    bool _failsafe = false;
};
