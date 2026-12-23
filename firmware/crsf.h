#pragma once
#include <stdint.h>
#include "config.h"

// ---------------------------------------------------------------------
// CRSF protokol - parser, (de)packovani kanalu, telemetrie.
// Viz docs/algorithm.md a docs/functional-spec.md.
// ---------------------------------------------------------------------

#define CRSF_ADDR_FLIGHT_CONTROLLER 0xC8
#define CRSF_ADDR_CRSF_RECEIVER     0xEC
#define CRSF_ADDR_RADIO_TRANSMITTER 0xEA

#define CRSF_FRAMETYPE_GPS            0x02
#define CRSF_FRAMETYPE_VARIO          0x07
#define CRSF_FRAMETYPE_BATTERY_SENSOR 0x08
#define CRSF_FRAMETYPE_BARO_ALTITUDE  0x09
#define CRSF_FRAMETYPE_LINK_STATISTICS 0x14
#define CRSF_FRAMETYPE_RC_CHANNELS    0x16
#define CRSF_FRAMETYPE_ATTITUDE       0x1E
#define CRSF_FRAMETYPE_FLIGHT_MODE    0x21
#define CRSF_FRAMETYPE_COMMAND        0x32

uint8_t crsfCrc8(const uint8_t *data, uint8_t len);

// Rozbalí 22 bajtů RC_CHANNELS payloadu do 16 x 11-bit hodnot (172..1811).
void crsfUnpackChannels(const uint8_t *payload, uint16_t channels[CRSF_NUM_CHANNELS]);

// Zabalí 16 x 11-bit hodnot do 22 bajtů RC_CHANNELS payloadu.
void crsfPackChannels(const uint16_t channels[CRSF_NUM_CHANNELS], uint8_t payload[22]);

// Sestaví kompletní CRSF rámec (sync+len+type+payload+crc) do bufferu out.
// Vrací celkovou délku rámce, nebo 0 při přetečení.
uint8_t crsfBuildFrame(uint8_t out[CRSF_MAX_FRAME_LEN], uint8_t addr, uint8_t type,
                        const uint8_t *payload, uint8_t payloadLen);

// Pomocné funkce pro převod mezi CRSF 11-bit hodnotou a procenty -100..100
int16_t crsfToPercent(uint16_t crsfValue);
uint16_t percentToCrsf(int16_t percent);

// Throttle se v uživatelské specifikaci (failsafe/výškový strop) popisuje
// jako "výkon motoru" 0..100 % (0=vypnuto, 100=plný plyn) - intuitivnější
// než surová stick škála -100..100 (kde -100=vypnuto). Tyto funkce
// převádí mezi oběma škálami; interní CRSF kanál vždy pracuje se stick
// škálou -100..100.
inline int16_t enginePercentToStickPercent(float enginePercent) {
    if (enginePercent < 0) enginePercent = 0;
    if (enginePercent > 100) enginePercent = 100;
    return (int16_t)(enginePercent * 2.0f - 100.0f);
}
inline float stickPercentToEnginePercent(int16_t stickPercent) {
    return (stickPercent + 100) / 2.0f;
}

// ---------------------------------------------------------------------
// Neblokující stavový parser příchozích rámců (volá se opakovaně s
// jedním bajtem). Když je rámec kompletní a CRC sedí, frameReady()
// vrátí true a payload je dostupný přes type()/payload()/payloadLen().
// Parser NIKDY neblokuje - jen konzumuje bajty, které už jsou v bufferu.
// ---------------------------------------------------------------------
class CrsfParser {
public:
    void reset();
    // Zpracuje jeden přijatý bajt. Vrátí true, pokud tím vznikl kompletní platný rámec.
    bool processByte(uint8_t b);

    uint8_t type() const { return _type; }
    const uint8_t *payload() const { return _buf + 1; } // za type bajtem
    uint8_t payloadLen() const { return _len >= 2 ? _len - 2 : 0; } // len bez type a crc

private:
    enum State { WAIT_SYNC, WAIT_LEN, COLLECT };
    State _state = WAIT_SYNC;
    uint8_t _buf[CRSF_MAX_FRAME_LEN];
    uint8_t _len = 0;       // deklarovaná délka (type+payload+crc)
    uint8_t _collected = 0;
    uint8_t _type = 0;
};

// ---------------------------------------------------------------------
// Sleduje interval mezi přijatými RC rámci, aby se firmware přizpůsobil
// aktuální packet rate ELRS přijímače (viz "Adaptace na ELRS packet
// rate" ve functional-spec.md) a odvodil rozumný failsafe timeout.
// ---------------------------------------------------------------------
class CrsfRateTracker {
public:
    void onFrame(uint32_t nowMs);
    uint32_t avgIntervalMs() const { return _avgIntervalMs; }
    // Timeout pro detekci ztráty spojení - násobek průměrného intervalu,
    // s rozumnou minimální i maximální mezí.
    uint32_t failsafeTimeoutMs() const;

private:
    uint32_t _lastFrameMs = 0;
    uint32_t _avgIntervalMs = 20; // výchozí odhad (odpovídá ~50Hz) do prvních rámců
    bool _haveSample = false;
};
