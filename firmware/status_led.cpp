#include "status_led.h"
#include "settings.h"
#include <Adafruit_NeoPixel.h>

#define LED_PIN 10
#define FAST_BLINK_MS 150
#define SLOW_BLINK_MS 500

// Pořadí barevných bajtů ověřeno na reálném HW (Waveshare ESP32-C3-Zero
// klon) - je RGB, ne obvyklé NEO_GRB. Pokud se na jiném kusu ukáže
// prohozené R/G, přehodit zpět na NEO_GRB.
static Adafruit_NeoPixel pixel(1, LED_PIN, NEO_RGB + NEO_KHZ800);

enum LedPattern { PATTERN_SOLID, PATTERN_FAST_BLINK, PATTERN_SLOW_BLINK };

static uint32_t lastToggleMs = 0;
static bool blinkOn = true;
static uint32_t currentColorPacked = 0;
static LedPattern currentPattern = PATTERN_SOLID;
static bool initialized = false;

void statusLedInit() {
    pixel.begin();
    pixel.show();
    initialized = true;
}

void statusLedUpdate(uint32_t nowMs, SystemState sysState, uint8_t flightMode,
                      bool linkOk, bool calReady, bool armed, bool wifiActive) {
    if (!initialized) return;

    uint32_t color;
    LedPattern pattern;

    // Priorita nejzávažnějšího stavu - viz status_led.h
    if (sysState == SYS_FAILSAFE) {
        color = pixel.Color(30, 0, 0);
        pattern = PATTERN_FAST_BLINK;
    } else if (sysState == SYS_ALT_LIMIT) {
        color = pixel.Color(25, 0, 25);
        pattern = PATTERN_FAST_BLINK;
    } else if (sysState == SYS_SELFCHECK) {
        color = pixel.Color(25, 20, 0);
        pattern = PATTERN_SLOW_BLINK;
    } else if (sysState == SYS_NO_LINK_STAB) {
        // ztrata signalu, zakladni stabilizace drzi model
        color = pixel.Color(25, 10, 0);
        pattern = PATTERN_FAST_BLINK;
    } else if (!linkOk) {
        color = pixel.Color(25, 10, 0);
        pattern = PATTERN_SLOW_BLINK;
    } else if (!armed && !calReady) {
        // NO SC - nejde ARM (chybí kalibrace / selfcheck / neutrály)
        color = pixel.Color(0, 0, 25);
        pattern = PATTERN_SLOW_BLINK;
    } else if (!armed && wifiActive) {
        // DISARM, WiFi AP pořád vysílá - červená
        color = pixel.Color(30, 0, 0);
        pattern = PATTERN_SOLID;
    } else if (!armed) {
        // DISARM, WiFi už je (automaticky) vypnutá - žlutá
        color = pixel.Color(30, 30, 0);
        pattern = PATTERN_SOLID;
    } else {
        pattern = PATTERN_SOLID;
        if (flightMode == FLIGHT_MODE_AUTOTRIM) { color = pixel.Color(0, 20, 0); pattern = PATTERN_SLOW_BLINK; }
        else if (flightMode == MODE_FULL || flightMode == FLIGHT_MODE_RESCUE) color = pixel.Color(0, 20, 0);
        else if (flightMode == MODE_ALT_BANK) color = pixel.Color(0, 18, 18);
        else color = pixel.Color(8, 8, 8); // MODE_OFF - tlumeně bílá
    }

    bool needShow = false;
    if (color != currentColorPacked || pattern != currentPattern) {
        currentColorPacked = color;
        currentPattern = pattern;
        blinkOn = true;
        lastToggleMs = nowMs;
        needShow = true;
    }

    if (pattern != PATTERN_SOLID) {
        uint32_t period = (pattern == PATTERN_FAST_BLINK) ? FAST_BLINK_MS : SLOW_BLINK_MS;
        if (nowMs - lastToggleMs >= period) {
            lastToggleMs = nowMs;
            blinkOn = !blinkOn;
            needShow = true;
        }
    } else if (!blinkOn) {
        blinkOn = true;
        needShow = true;
    }

    if (needShow) {
        pixel.setPixelColor(0, blinkOn ? currentColorPacked : 0);
        pixel.show();
    }
}
