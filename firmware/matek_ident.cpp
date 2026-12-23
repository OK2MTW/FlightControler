#include "matek_ident.h"
#include "crsf.h"
#include <stdio.h>

#define PING_FAST_MS      1000   // rozpoznávání: PING každou sekundu
#define PING_SLOW_MS     10000   // rozpoznáno: kontrola výměny / nového FW
#define PING_MISSES          3   // bez odpovědi -> původní Matek
#define SILENCE_MS        3000   // bez rámců -> nepřipojen
#define REPLY_WINDOW_MS    500   // odpověď na vlastní PING
#define RADIO_CMD_HOLD_MS 2000   // po příkazu z vysílače se odpovědi předávají

static MatekIdent s_id;
static uint32_t s_lastFrameMs = 0, s_lastPingMs = 0, s_lastRadioCmdMs = 0;
static uint8_t s_misses = 0;
static bool s_waiting = false;

static uint8_t crc8ba(const uint8_t *d, uint8_t n, uint8_t crc) {
    while (n--) {
        crc ^= *d++;
        for (int i = 0; i < 8; i++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xBA) : (uint8_t)(crc << 1);
    }
    return crc;
}

const MatekIdent &matekIdent() { return s_id; }

void matekIdentNoteRadioCommand(uint32_t nowMs) { s_lastRadioCmdMs = nowMs | 1; }

bool matekIdentOnFrame(uint8_t type, const uint8_t *p, uint8_t len, uint32_t nowMs) {
    s_lastFrameMs = nowMs | 1;
    if (s_id.kind == MATEK_NONE) s_id.kind = MATEK_UNKNOWN;
    // 0x32: dest EA, orig C8, 0xA5, sub, data..., crcBA
    if (type != CRSF_FRAMETYPE_COMMAND || len < 6 || p[2] != 0xA5 || p[3] != 0x90) return false;
    const uint8_t *d = p + 4;
    const uint8_t n = (uint8_t)(len - 5); // data bez crcBA
    if (d[0] == 1) {
        s_id = MatekIdent();
        s_id.kind = MATEK_BOOTLOADER;
        s_id.bl = n >= 2 ? d[1] : 0;
    } else if (d[0] == 0 && n >= 4) {
        MatekIdent m;
        m.ver[0] = d[1]; m.ver[1] = d[2]; m.ver[2] = d[3];
        m.bl = n >= 5 ? d[4] : 0;
        uint8_t dev = n >= 6 ? d[5] : 0;
        m.kind = dev == 0x49 ? MATEK_FCIO : dev == 0x53 ? MATEK_STAB : MATEK_OWN_OTHER;
        m.id = n >= 8 ? (uint16_t)(d[6] | (d[7] << 8)) : 0;
        s_id = m;
    } else {
        return false;
    }
    s_misses = 0;
    const bool ours = s_waiting && nowMs - s_lastPingMs < REPLY_WINDOW_MS;
    s_waiting = false;
    const bool radio = s_lastRadioCmdMs != 0 && nowMs - s_lastRadioCmdMs < RADIO_CMD_HOLD_MS;
    return ours && !radio;
}

uint8_t matekIdentPoll(uint32_t nowMs, uint8_t *out, uint8_t outSize) {
    if (s_lastFrameMs == 0 || nowMs - s_lastFrameMs >= SILENCE_MS) {
        s_id = MatekIdent(); // nepřipojen: po připojení rozpoznat znovu
        s_misses = 0;
        s_waiting = false;
        return 0;
    }
    if (s_waiting && nowMs - s_lastPingMs >= REPLY_WINDOW_MS) {
        s_waiting = false;
        if (++s_misses >= PING_MISSES) {
            s_id = MatekIdent();
            s_id.kind = MATEK_ORIGINAL;
            s_misses = PING_MISSES;
        }
    }
    const bool known = s_id.kind != MATEK_UNKNOWN;
    if (s_waiting || (s_lastPingMs != 0 && nowMs - s_lastPingMs < (known ? PING_SLOW_MS : PING_FAST_MS))) return 0;
    // po příkazu z vysílače nepřidávat vlastní PING (fcfw.lua právě nahrává)
    if (s_lastRadioCmdMs != 0 && nowMs - s_lastRadioCmdMs < RADIO_CMD_HOLD_MS) return 0;

    uint8_t pl[5] = {0xC8, 0xEA, 0xA5, 0x10, 0};
    const uint8_t t = CRSF_FRAMETYPE_COMMAND;
    pl[4] = crc8ba(pl, 4, crc8ba(&t, 1, 0));
    if (outSize < CRSF_MAX_FRAME_LEN) return 0;
    uint8_t len = crsfBuildFrame(out, CRSF_ADDR_FLIGHT_CONTROLLER, CRSF_FRAMETYPE_COMMAND, pl, sizeof(pl));
    if (len) {
        s_lastPingMs = nowMs | 1;
        s_waiting = true;
    }
    return len;
}

void matekIdentText(char *buf, size_t n) {
    const MatekIdent &m = s_id;
    switch (m.kind) {
    case MATEK_NONE:       snprintf(buf, n, "none"); break;
    case MATEK_UNKNOWN:    snprintf(buf, n, "?"); break;
    case MATEK_ORIGINAL:   snprintf(buf, n, "orig"); break;
    case MATEK_BOOTLOADER: snprintf(buf, n, "bl%u", m.bl); break;
    default:
        snprintf(buf, n, "%s%u.%u.%u/bl%u/id%u",
                 m.kind == MATEK_FCIO ? "fcio" : m.kind == MATEK_STAB ? "stab" : "own",
                 m.ver[0], m.ver[1], m.ver[2], m.bl, m.id);
        break;
    }
}
