#include "telemetry.h"
#include "crsf.h"
#include "settings.h"
#include "shared_state.h"
#include <math.h>
#include <string.h>

#define DEG2RAD 0.017453292519943295f

static TelemetryStats g_stats;

// Poslední příjem rámce daného typu od Matek (index = typ rámce, 0 = nikdy).
static uint32_t g_externalLastMs[256] = {0};

static bool externalActive(uint8_t type, uint32_t nowMs) {
    uint32_t t = g_externalLastMs[type];
    return t != 0 && (nowMs - t) < TELEM_EXTERNAL_HOLD_MS;
}

// Zapíše celý rámec, jen pokud se vejde do TX bufferu - nikdy neblokuje.
static bool writeFrame(HardwareSerial &port, uint8_t type, const uint8_t *payload, uint8_t len) {
    uint8_t frame[CRSF_MAX_FRAME_LEN];
    uint8_t frameLen = crsfBuildFrame(frame, CRSF_ADDR_FLIGHT_CONTROLLER, type, payload, len);
    if (frameLen == 0) return false;
    if (port.availableForWrite() < (int)frameLen) {
        g_stats.dropped++;
        return false;
    }
    port.write(frame, frameLen);
    return true;
}

void telemetryForward(HardwareSerial &port, uint8_t type, const uint8_t *payload, uint8_t len, uint32_t nowMs) {
    g_externalLastMs[type] = nowMs | 1; // |1 - 0 znamená "nikdy"
    if (writeFrame(port, type, payload, len)) g_stats.fwdFrames++;
}

const TelemetryStats &telemetryStats() { return g_stats; }

// ---------------------------------------------------------------------
// Vlastní rámce
// ---------------------------------------------------------------------
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)(v & 0xFF); }

static bool sendAttitude(HardwareSerial &port, const TelemetryInputs &in) {
    // CRSF 0x1E: pitch, roll, yaw - int16 BE v radiánech * 10000
    float yawDeg = 0;
    if (in.headingValid) {
        yawDeg = in.headingDeg;
        if (yawDeg > 180.0f) yawDeg -= 360.0f; // rozsah -pi..pi
    }
    uint8_t p[6];
    put16(p + 0, (uint16_t)(int16_t)(in.pitchDeg * DEG2RAD * 10000.0f));
    put16(p + 2, (uint16_t)(int16_t)(in.rollDeg * DEG2RAD * 10000.0f));
    put16(p + 4, (uint16_t)(int16_t)(yawDeg * DEG2RAD * 10000.0f));
    return writeFrame(port, CRSF_FRAMETYPE_ATTITUDE, p, sizeof(p));
}

static bool sendBaroAltitude(HardwareSerial &port, const TelemetryInputs &in) {
    // CRSF 0x09 (ELRS/EdgeTX varianta): výška - bit15=0: dm + 10000
    // (-1000..+2276.7 m), bit15=1: celé metry; stoupání int16 cm/s.
    uint16_t altEncoded;
    int32_t decimeters = (int32_t)(in.altitudeM * 10.0f) + 10000;
    if (decimeters >= 0 && decimeters <= 0x7FFE) {
        altEncoded = (uint16_t)decimeters;
    } else {
        int32_t meters = (int32_t)in.altitudeM;
        if (meters < 0) meters = 0;
        if (meters > 0x7FFF) meters = 0x7FFF;
        altEncoded = 0x8000 | (uint16_t)meters;
    }
    float cms = in.climbRateMs * 100.0f;
    if (cms > 32767.0f) cms = 32767.0f;
    if (cms < -32768.0f) cms = -32768.0f;
    uint8_t p[4];
    put16(p + 0, altEncoded);
    put16(p + 2, (uint16_t)(int16_t)cms);
    return writeFrame(port, CRSF_FRAMETYPE_BARO_ALTITUDE, p, sizeof(p));
}

static bool sendBattery(HardwareSerial &port, const TelemetryInputs &in) {
    // CRSF 0x08: napětí u16 BE (0.1 V), proud u16 (0.1 A), kapacita u24
    // (mAh), zbývá u8 (%). Dělič na GP0 měří jen napětí - zbytek 0.
    float dv = in.battVoltage * 10.0f + 0.5f;
    if (dv < 0) dv = 0;
    if (dv > 65535.0f) dv = 65535.0f;
    uint8_t p[8] = {0};
    put16(p + 0, (uint16_t)dv);
    return writeFrame(port, CRSF_FRAMETYPE_BATTERY_SENSOR, p, sizeof(p));
}

static const char *flightModeText(const TelemetryInputs &in) {
    switch ((SystemState)in.sysState) {
    case SYS_FAILSAFE:  return "FAILSAFE";
    case SYS_NO_LINK_STAB: return "NO LINK";
    case SYS_ALT_LIMIT: return "ALT LIMIT";
    case SYS_SELFCHECK: return "SELFCHECK";
    default: break;
    }
    if (!in.linkOk) return "NO LINK"; // jeste nikdy neprisly kanaly
    if (!in.armed && !in.calReady) return "NO SC"; // nejde ARM, chybi kalibrace/selfcheck
    // ARM i DISARM nesou rezim (od FW 1.3.4 "DIS xxx" misto "DISARM"),
    // aby skript ve vysilaci ukazal rezim podle mapovani CH7 v modulu.
    const bool a = in.armed;
    // Auto Trim (od FW 1.4.0): běh a 3 s po konci výsledek
    switch (in.autotrimFm) {
    case 1: return a ? "ARM TRIM"      : "DIS TRIM";
    case 2: return a ? "ARM TRIM OK"   : "DIS TRIM OK";
    case 3: return a ? "ARM TRIM PART" : "DIS TRIM PART";
    case 4: return a ? "ARM TRIM ERR"  : "DIS TRIM ERR";
    default: break;
    }
    switch (in.flightMode) {
    case MODE_OFF:           return a ? "ARM MAN"    : "DIS MAN";    // Vypnuto
    case MODE_FULL:          return a ? "ARM HDG"    : "DIS HDG";    // Vyrovnání + směr
    case MODE_ALT_BANK:      return a ? "ARM STAB"   : "DIS STAB";   // Vyrovnání
    case FLIGHT_MODE_RESCUE: return a ? "ARM RESCUE" : "DIS RESCUE"; // CH8 Záchrana
    }
    return a ? "ARM" : "DISARM";
}

static bool sendFlightMode(HardwareSerial &port, const TelemetryInputs &in) {
    // CRSF 0x21: text zakončený nulou (EdgeTX senzor "FM")
    const char *t = flightModeText(in);
    return writeFrame(port, CRSF_FRAMETYPE_FLIGHT_MODE, (const uint8_t *)t, (uint8_t)(strlen(t) + 1));
}

// ---------------------------------------------------------------------
// Plánovač - round-robin podle splatnosti, max. 1 vlastní rámec na volání
// ---------------------------------------------------------------------
enum OwnItem : uint8_t { ITEM_ATTITUDE, ITEM_BARO, ITEM_BATTERY, ITEM_FLIGHT_MODE, ITEM_COUNT };

static const uint8_t ITEM_TYPE[ITEM_COUNT] = {
    CRSF_FRAMETYPE_ATTITUDE, CRSF_FRAMETYPE_BARO_ALTITUDE, CRSF_FRAMETYPE_BATTERY_SENSOR, CRSF_FRAMETYPE_FLIGHT_MODE,
};
static uint32_t g_itemLastMs[ITEM_COUNT] = {0};
static uint8_t g_nextItem = 0;
static uint32_t g_lastOwnMs = 0;

static bool itemEnabled(uint8_t item, const TelemetryInputs &in) {
    switch (item) {
    case ITEM_ATTITUDE:    return in.imuOk;
    case ITEM_BARO:        return in.baroOk;
    case ITEM_BATTERY:     return in.battActive;
    case ITEM_FLIGHT_MODE: return true;
    }
    return false;
}

static uint32_t itemPeriodMs(uint8_t item, const TelemetryInputs &in) {
    switch (item) {
    case ITEM_ATTITUDE:    return 1000 / TELEMETRY_ATTITUDE_HZ;
    case ITEM_BARO:        return 1000 / (in.baroRateHz ? in.baroRateHz : 1);
    case ITEM_BATTERY:     return 1000 / TELEM_BATTERY_HZ;
    case ITEM_FLIGHT_MODE: return 1000 / TELEM_FLIGHT_MODE_HZ;
    }
    return 1000;
}

void telemetryUpdate(HardwareSerial &port, const TelemetryInputs &in, uint32_t nowMs) {
    if (g_lastOwnMs != 0 && nowMs - g_lastOwnMs < TELEM_MIN_GAP_MS) return;

    for (uint8_t k = 0; k < ITEM_COUNT; k++) {
        uint8_t item = (uint8_t)((g_nextItem + k) % ITEM_COUNT);
        if (!itemEnabled(item, in)) continue;
        if (g_itemLastMs[item] != 0 && nowMs - g_itemLastMs[item] < itemPeriodMs(item, in)) continue;

        g_itemLastMs[item] = nowMs | 1;
        g_nextItem = (uint8_t)((item + 1) % ITEM_COUNT);

        // stejný typ posílá Matek -> má přednost, vlastní vynechat
        if (externalActive(ITEM_TYPE[item], nowMs)) {
            g_stats.suppressed++;
            continue;
        }

        bool ok = false;
        switch (item) {
        case ITEM_ATTITUDE:    ok = sendAttitude(port, in); break;
        case ITEM_BARO:        ok = sendBaroAltitude(port, in); break;
        case ITEM_BATTERY:     ok = sendBattery(port, in); break;
        case ITEM_FLIGHT_MODE: ok = sendFlightMode(port, in); break;
        }
        if (ok) g_stats.ownFrames++;
        g_lastOwnMs = nowMs | 1;
        return; // max. 1 vlastní rámec na průchod
    }
}
