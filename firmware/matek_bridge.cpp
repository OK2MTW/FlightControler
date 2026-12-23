#include "matek_bridge.h"
#include "config.h"
#include <string.h>

static bool s_active = false;
static uint32_t s_lastUsbMs = 0;
static char s_line[32];
static uint8_t s_lineLen = 0;

bool matekBridgeActive() { return s_active; }

// Přesune, co je k dispozici, z jednoho portu do druhého (max. 256 B na
// průchod - RT smyčka běží každé 2 ms, 420000 Bd je ~84 B za 2 ms).
static int pump(Stream &from, Stream &to) {
    uint8_t buf[256];
    int n = 0;
    while (n < (int)sizeof(buf) && from.available() > 0) {
        int c = from.read();
        if (c < 0) break;
        buf[n++] = (uint8_t)c;
    }
    if (n > 0) to.write(buf, n);
    return n;
}

bool matekBridgeUpdate(Stream &usb, HardwareSerial &pwm, uint32_t nowMs, const char *refuse) {
    if (s_active) {
        if (refuse) {
            s_active = false;
            usb.printf("\n#bridge off: %s\n", refuse);
            return false;
        }
        if (pump(usb, pwm) > 0) s_lastUsbMs = nowMs;
        pump(pwm, usb);
        if (nowMs - s_lastUsbMs >= MATEK_BRIDGE_IDLE_MS) {
            s_active = false;
            usb.print("\n#bridge off: idle\n");
            return false;
        }
        return true;
    }

    // mimo most: čekat na řádek "#matek-bridge" (jiné řádky se zahodí)
    while (usb.available() > 0) {
        int c = usb.read();
        if (c < 0) break;
        if (c == '\n' || c == '\r') {
            s_line[s_lineLen] = 0;
            bool cmd = s_lineLen > 0 && strcmp(s_line, "#matek-bridge") == 0;
            s_lineLen = 0;
            if (!cmd) continue;
            if (refuse) {
                usb.printf("#bridge refused: %s\n", refuse);
                continue;
            }
            while (pwm.available() > 0) pwm.read(); // staré bajty od Mateku zahodit
            s_active = true;
            s_lastUsbMs = nowMs;
            usb.print("#bridge on\n");
            return true;
        }
        if (s_lineLen < sizeof(s_line) - 1) s_line[s_lineLen++] = (char)c;
        else s_lineLen = 0;
    }
    return false;
}
