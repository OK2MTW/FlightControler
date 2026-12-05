#pragma once
#include <stdint.h>
#include <stddef.h>
#include "config.h"

// ---------------------------------------------------------------------
// Režimy letu (CH7) - viz docs/functional-spec.md
// ---------------------------------------------------------------------
enum FlightMode : uint8_t {
    MODE_OFF      = 0,   // vypnuto - čistý passthrough
    MODE_FULL     = 1,   // plná stabilizace (aileron+elevator+rudder)
    MODE_ALT_BANK = 2,   // výška a náklon (aileron+elevator), rudder passthrough
};

// Vstupní protokol od přijímače - viz docs/functional-spec.md
enum RxProtocol : uint8_t {
    RX_CRSF = 0,  // obousměrný, s telemetrií
    RX_SBUS = 1,  // jednosměrný, bez telemetrie
};

// Výstup ESC pro throttle (CH3, GPIO4, viz config.h PIN_DSHOT_ESC) -
// nezávislý na ServoOutputMode níže (viz "plná kombinace" v
// docs/functional-spec.md). Jednosměrné (bez eRPM/zpětné telemetrie).
enum DshotMode : uint8_t {
    DSHOT_OUT_OFF = 0,
    DSHOT_OUT_300 = 1,
    DSHOT_OUT_600 = 2,
    DSHOT_OUT_PWM = 3,   // v2.3: standardní servo/ESC PWM (50Hz, 1000-2000us) místo digitálního DShotu
};

// v2.3: výstup pro 4 servo kanály (aileronL/R, elevator, rudder) - viz
// docs/functional-spec.md "Výstupní režim". Změna vyžaduje restart
// (GP2/GP3/GP5/GP6 mění typ periferie z UART na PWM, nelze bezpečně
// přepnout za běhu).
enum ServoOutputMode : uint8_t {
    OUTPUT_CRSF_CONVERTER = 0, // výchozí - CRSF rámec na UART k Matek převodníku (jako dosud)
    OUTPUT_DIRECT_PWM     = 1, // přímý PWM ze 4 GPIO, Matek převodník se pro serva nepoužívá
};

// Mapování logických funkcí na CRSF kanály (1..16, 1-indexováno)
struct ChannelMap {
    uint8_t throttle    = 3;
    uint8_t aileronL    = 1;
    uint8_t aileronR    = 6;
    uint8_t elevator    = 2;
    uint8_t rudder      = 4;
    uint8_t chMode      = 7;   // 3-poloha
    uint8_t chEmergency = 8;   // 2-poloha
    uint8_t chSelfcheck = 9;   // 2-poloha
};

// Index do polí endpointMin/Max a reverse - musí odpovídat pořadí zde
enum StabAxis : uint8_t {
    AXIS_AILERON_L = 0,
    AXIS_AILERON_R = 1,
    AXIS_ELEVATOR  = 2,
    AXIS_RUDDER    = 3,
    AXIS_COUNT     = 4,
};

struct CalibrationData {
    // 6-bodová kalibrace akcelerometru: offset [g] a scale (bezrozměrné) per osa X,Y,Z
    float accelOffset[3] = {0.0f, 0.0f, 0.0f};
    float accelScale[3]  = {1.0f, 1.0f, 1.0f};
    bool  accelValid     = false;

    // Kalibrace magnetometru (rotace ve všech směrech, INAV styl):
    // hard-iron offset [Gauss] + jednoduché per-osé škálování, v syrové
    // (fyzické) ose senzoru - před aplikací magRemapX/Y/Z, viz níže.
    float magOffset[3] = {0.0f, 0.0f, 0.0f};
    float magScale[3]  = {1.0f, 1.0f, 1.0f};
    bool  magValid      = false;

    // Selfcheck: referenční orientace, nulový drift gyra a nulová výška
    float refRollDeg  = 0.0f;
    float refPitchDeg = 0.0f;
    float gyroBiasDps[3] = {0.0f, 0.0f, 0.0f};
    float baroZeroPressurePa = 101325.0f;
    bool  selfcheckValid = false;

    // Naučené koncové hodnoty (CRSF 11-bit) - index dle StabAxis
    uint16_t endpointMin[AXIS_COUNT] = {CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN};
    uint16_t endpointMax[AXIS_COUNT] = {CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX};
};

// ---------------------------------------------------------------------
// Kompletní konfigurace - viz docs/parameters.md pro popis a rozsahy.
// Výchozí hodnoty odpovídají sloupci "Výchozí" v parameters.md.
// ---------------------------------------------------------------------
struct Settings {
    ChannelMap map;
    RxProtocol inputProtocol = RX_CRSF;
    ServoOutputMode outputMode = OUTPUT_CRSF_CONVERTER;
    DshotMode dshotMode = DSHOT_OUT_OFF;
    bool dshotReversed = false;

    // Přemapování syrových os magnetometru na logické X/Y/Z (musí
    // odpovídat orientaci akcelerometru/gyra, na GY-86 deskách bývá
    // HMC5883L pootočený vůči MPU-6050). Kódování: 1/-1=+-raw[0](X),
    // 2/-2=+-raw[1](Y), 3/-3=+-raw[2](Z). Výchozí 1,2,3 = identita,
    // ověřit/upravit dle reálného chování (viz web UI).
    int8_t magRemapX = 1;
    int8_t magRemapY = 2;
    int8_t magRemapZ = 3;

    float gainRudder   = 1.0f;
    float gainElevator = 1.0f;
    float gainAileron  = 1.0f;
    float kdAngle       = 0.1f;

    // Model bez aileronů (rudder+elevator, časté u cvičných/kluzáků s
    // velkým V dihedry) - roll korekce se pak NEposílá na aileronL/R
    // (tam stejně není servo), ale místo toho se část podle
    // gainRollToRudder přimíchá do rudder (rudder u takových modelů
    // sám vyvolává náklon přes dihedrální efekt). Uplatní se JEN když
    // hasAilerons=false - viz stabilizer.cpp. Výchozí gainRollToRudder=0
    // (vypnuto) - beze změny chování, dokud si to uživatel nezapne.
    bool  hasAilerons     = true;
    float gainRollToRudder = 0.0f;

    bool reverse[AXIS_COUNT] = {false, false, false, false};

    FlightMode modeLow  = MODE_OFF;
    FlightMode modeMid  = MODE_FULL;
    FlightMode modeHigh = MODE_ALT_BANK;

    float maxAltitudeM = 200.0f;
    float kAlt          = 0.5f;

    float altLimitClimbThresholdMs = 5.0f;
    float altLimitTimeBudgetS      = 10.0f;
    float kpDescent                = 0.3f;
    float rudderAltLimitPct        = 60.0f;
    float altLimitHysteresisM      = 5.0f;
    bool  altLimitEnabled          = true;

    float failsafePitchTargetDeg   = -3.0f;
    float rudderFailsafePct        = 20.0f;
    float failsafeThrottleCapPct   = 40.0f;
    float failsafeThrottleTimeoutS = 10.0f;
    bool  failsafeEnabled          = true;

    uint8_t baroRateHz = 5;  // povolené hodnoty: 1, 5, 10

    // Měření napětí baterie (GP0/ADC1_0, viz battery.h) - klasický
    // odporový dělič Vbat -> R1 -> ADC pin -> R2 -> GND. Výchozí 10k/1k
    // (poměr 11:1) pokryje až ~34 V (6S s rezervou). Hodnoty v kΩ.
    // battAdcEnabled = uživatelský vypínač (např. dělič není zapojen).
    // Efektivně je měření AKTIVNÍ jen když je to TRUE A SOUČASNĚ
    // outputMode != OUTPUT_CRSF_CONVERTER - Matek převodník už vlastní
    // napětí baterie posílá svou telemetrií (viz functional-spec.md
    // "kombinovaná telemetrie"), takže s ním by šlo o duplicitní/
    // konfliktní zdroj stejné informace.
    bool  battAdcEnabled    = true;
    float battDividerR1kOhm = 10.0f;
    float battDividerR2kOhm = 1.0f;

    CalibrationData cal;

    static const uint32_t MAGIC = 0x46435331; // "FCS1" - verze layoutu pro NVS validaci
    uint32_t magic = MAGIC;
};

// Popisovač jednoho float parametru pro clamping a web API (jediný zdroj pravdy pro rozsahy)
struct ParamDesc {
    const char* key;
    float Settings::*member;
    float minVal;
    float maxVal;
};

extern const ParamDesc PARAM_TABLE[];
extern const size_t PARAM_TABLE_COUNT;

// Ořízne všechny rozsahem omezené hodnoty (float tabulka + baroRateHz + kanály).
// Volá se vždy po načtení z NVS i po každém zápisu z web UI.
void settingsClampAll(Settings &s);

// Nastaví jeden float parametr podle klíče (ořízne do rozsahu). Vrací true, pokud klíč existuje.
bool settingsSetByKey(Settings &s, const char* key, float value);

void settingsLoad(Settings &s);
void settingsSave(const Settings &s);
void settingsSaveCalibration(const Settings &s); // ukládá jen cal blob (volá se z selfcheck/accel-cal)
