#include "sbus.h"
#include "crsf.h"

#define SBUS_START_BYTE 0x0F
#define SBUS_END_BYTE   0x00

void SbusParser::reset() {
    _state = WAIT_START;
    _collected = 0;
}

bool SbusParser::processByte(uint8_t b) {
    if (_state == WAIT_START) {
        if (b == SBUS_START_BYTE) {
            _state = COLLECT;
            _collected = 0;
        }
        return false;
    }

    // COLLECT: index 0..21 = kanálová data, index 22 = flagy, pak end byte
    if (_collected < 23) {
        _buf[_collected] = b;
        _collected++;
        return false;
    }

    // 24. bajt = end byte
    _state = WAIT_START;
    if (b != SBUS_END_BYTE) return false; // nepodporovaná varianta rámce (fast/duplex SBUS), zahodit

    crsfUnpackChannels(_buf, _channels); // stejné 11-bit bit-packing jako CRSF
    uint8_t flags = _buf[22];
    _frameLost = (flags & 0x04) != 0;
    _failsafe = (flags & 0x08) != 0;
    return true;
}
