#include "crsf.h"
#include <string.h>

uint8_t crsfCrc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            if (crc & 0x80) crc = (uint8_t)((crc << 1) ^ 0xD5);
            else crc = (uint8_t)(crc << 1);
        }
    }
    return crc;
}

void crsfUnpackChannels(const uint8_t *payload, uint16_t channels[CRSF_NUM_CHANNELS]) {
    uint32_t bitsBuffer = 0;
    uint8_t bitsMerged = 0;
    uint8_t byteIndex = 0;
    for (int ch = 0; ch < CRSF_NUM_CHANNELS; ch++) {
        while (bitsMerged < 11) {
            bitsBuffer |= (uint32_t)payload[byteIndex++] << bitsMerged;
            bitsMerged += 8;
        }
        channels[ch] = (uint16_t)(bitsBuffer & 0x7FF);
        bitsBuffer >>= 11;
        bitsMerged -= 11;
    }
}

void crsfPackChannels(const uint16_t channels[CRSF_NUM_CHANNELS], uint8_t payload[22]) {
    uint32_t bitsBuffer = 0;
    uint8_t bitsMerged = 0;
    uint8_t byteIndex = 0;
    for (int ch = 0; ch < CRSF_NUM_CHANNELS; ch++) {
        bitsBuffer |= (uint32_t)(channels[ch] & 0x7FF) << bitsMerged;
        bitsMerged += 11;
        while (bitsMerged >= 8) {
            payload[byteIndex++] = (uint8_t)(bitsBuffer & 0xFF);
            bitsBuffer >>= 8;
            bitsMerged -= 8;
        }
    }
}

uint8_t crsfBuildFrame(uint8_t out[CRSF_MAX_FRAME_LEN], uint8_t addr, uint8_t type,
                        const uint8_t *payload, uint8_t payloadLen) {
    // rámec: [addr][len][type][payload...][crc]; len = type+payload+crc
    uint8_t frameLen = 2 + 1 + payloadLen + 1; // addr+len bajty nejsou v "len"
    if (frameLen > CRSF_MAX_FRAME_LEN) return 0;

    out[0] = addr;
    out[1] = (uint8_t)(1 + payloadLen + 1);
    out[2] = type;
    if (payloadLen > 0) memcpy(out + 3, payload, payloadLen);
    uint8_t crc = crsfCrc8(out + 2, (uint8_t)(1 + payloadLen)); // type+payload
    out[3 + payloadLen] = crc;
    return (uint8_t)(3 + payloadLen + 1);
}

int16_t crsfToPercent(uint16_t crsfValue) {
    int32_t p = ((int32_t)crsfValue - CRSF_CHANNEL_MID) * 100 / (CRSF_CHANNEL_MAX - CRSF_CHANNEL_MID);
    if (p > 100) p = 100;
    if (p < -100) p = -100;
    return (int16_t)p;
}

uint16_t percentToCrsf(int16_t percent) {
    if (percent > 100) percent = 100;
    if (percent < -100) percent = -100;
    int32_t v = CRSF_CHANNEL_MID + (int32_t)percent * (CRSF_CHANNEL_MAX - CRSF_CHANNEL_MID) / 100;
    if (v < CRSF_CHANNEL_MIN) v = CRSF_CHANNEL_MIN;
    if (v > CRSF_CHANNEL_MAX) v = CRSF_CHANNEL_MAX;
    return (uint16_t)v;
}

void CrsfParser::reset() {
    _state = WAIT_SYNC;
    _len = 0;
    _collected = 0;
}

bool CrsfParser::processByte(uint8_t b) {
    switch (_state) {
        case WAIT_SYNC:
            if (b == CRSF_ADDR_FLIGHT_CONTROLLER || b == CRSF_ADDR_CRSF_RECEIVER) {
                _buf[0] = b;
                _state = WAIT_LEN;
            }
            return false;

        case WAIT_LEN:
            if (b < 2 || b > CRSF_MAX_FRAME_LEN - 2) {
                // neplatná délka, resynchronizuj
                _state = WAIT_SYNC;
                return false;
            }
            _len = b;
            _collected = 0;
            _state = COLLECT;
            return false;

        case COLLECT:
            _buf[1 + _collected] = b;
            _collected++;
            if (_collected >= _len) {
                _state = WAIT_SYNC;
                // _buf[1] = type, _buf[2.._len-1] = payload, _buf[_len] = crc
                uint8_t crc = crsfCrc8(&_buf[1], (uint8_t)(_len - 1));
                if (crc == _buf[_len]) {
                    _type = _buf[1];
                    // memmove, ne memcpy - zdrojový a cílový rozsah se překrývají
                    memmove(_buf, &_buf[1], _len);
                    return true;
                }
                return false;
            }
            return false;
    }
    return false;
}

void CrsfRateTracker::onFrame(uint32_t nowMs) {
    if (_haveSample) {
        uint32_t interval = nowMs - _lastFrameMs;
        if (interval > 0 && interval < 1000) {
            // jednoduchý IIR filtr (rychlá adaptace, ale odolné vůči jednotlivému výpadku)
            _avgIntervalMs = (_avgIntervalMs * 3 + interval) / 4;
        }
    }
    _lastFrameMs = nowMs;
    _haveSample = true;
}

uint32_t CrsfRateTracker::failsafeTimeoutMs() const {
    uint32_t t = _avgIntervalMs * 6;
    if (t < 100) t = 100;
    if (t > 1000) t = 1000;
    return t;
}
