#include "settings.h"
#include <Preferences.h>
#include <string.h>

static const char *NVS_NAMESPACE = "fcstab";
static const char *NVS_KEY_BLOB  = "cfg";
static const char *NVS_KEY_CAL   = "cal";

// Kalibrace (accel/mag/selfcheck) se ukládá ZVLÁŠŤ od zbytku Settings,
// s vlastní magic hodnotou nezávislou na Settings::MAGIC. Zbytek
// Settings (gainy, mapování kanálů, DShot, ...) se bude s vývojem
// projektu dál měnit velikostí struktury, což by jinak při každé
// změně tiše smazalo i hodiny práce strávené kalibrací - viz
// docs/README-status.md. CAL_MAGIC se mění, jen pokud se změní
// samotný layout CalibrationData (mnohem stabilnější než zbytek Settings).
#define CAL_MAGIC 0x43414C31u // "CAL1"
struct CalBlob {
    uint32_t magic;
    CalibrationData data;
};

const ParamDesc PARAM_TABLE[] = {
    // Gainy, Kd a max. korekce jsou podíl 0..1, web UI je ukazuje jako 0-100 %.
    // Význam 100 % viz stabilizer.cpp (GAIN_FULL_*) a docs/parameters.md.
    {"gain_rudder",      &Settings::gainRudder,               0.0f,   1.0f},
    {"gain_elevator",    &Settings::gainElevator,             0.0f,   1.0f},
    {"gain_aileron",     &Settings::gainAileron,              0.0f,   1.0f},
    {"kd_angle",         &Settings::kdAngle,                  0.0f,   1.0f},
    {"gain_roll_to_rudder", &Settings::gainRollToRudder,      0.0f,   1.0f},
    {"max_correction",   &Settings::maxCorrection,            0.0f,   1.0f},
    {"max_altitude_m",   &Settings::maxAltitudeM,             0.0f,   600.0f},
    {"k_alt",            &Settings::kAlt,                     0.1f,   2.0f},
    {"alt_climb_thresh", &Settings::altLimitClimbThresholdMs, 1.0f,   15.0f},
    {"alt_time_budget",  &Settings::altLimitTimeBudgetS,      5.0f,   30.0f},
    {"kp_descent",       &Settings::kpDescent,                0.05f,  1.0f},
    {"rudder_alt_limit", &Settings::rudderAltLimitPct,        20.0f,  100.0f},
    {"alt_hysteresis",   &Settings::altLimitHysteresisM,      1.0f,   20.0f},
    {"failsafe_pitch",   &Settings::failsafePitchTargetDeg,   -15.0f, 0.0f},
    {"rudder_failsafe",  &Settings::rudderFailsafePct,        5.0f,   20.0f},
    {"failsafe_thr_cap", &Settings::failsafeThrottleCapPct,   0.0f,   60.0f},
    {"failsafe_thr_to",  &Settings::failsafeThrottleTimeoutS, 3.0f,   30.0f},
    {"batt_r1",          &Settings::battDividerR1kOhm,        0.0f,   1000.0f},
    {"batt_r2",          &Settings::battDividerR2kOhm,        0.1f,   1000.0f},
};
const size_t PARAM_TABLE_COUNT = sizeof(PARAM_TABLE) / sizeof(PARAM_TABLE[0]);

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t clampChannel(uint8_t ch) {
    if (ch < 1) return 1;
    if (ch > CRSF_NUM_CHANNELS) return CRSF_NUM_CHANNELS;
    return ch;
}

void settingsClampAll(Settings &s) {
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        float &v = s.*(PARAM_TABLE[i].member);
        v = clampf(v, PARAM_TABLE[i].minVal, PARAM_TABLE[i].maxVal);
    }

    // baroRateHz: povoleny jen 1/5/10, jinak nejbližší
    if (s.baroRateHz <= 2) s.baroRateHz = 1;
    else if (s.baroRateHz <= 7) s.baroRateHz = 5;
    else s.baroRateHz = 10;

    if (s.inputProtocol != RX_CRSF && s.inputProtocol != RX_SBUS) s.inputProtocol = RX_CRSF;
    if (s.outputMode != OUTPUT_CRSF_CONVERTER && s.outputMode != OUTPUT_DIRECT_PWM) s.outputMode = OUTPUT_CRSF_CONVERTER;
    if (s.dshotMode != DSHOT_OUT_OFF && s.dshotMode != DSHOT_OUT_300 && s.dshotMode != DSHOT_OUT_600 && s.dshotMode != DSHOT_OUT_PWM) s.dshotMode = DSHOT_OUT_OFF;

    // magRemap* musí být v {-3,-2,-1,1,2,3}, jinak reset na identitu (bezpečný fallback)
    auto validRemap = [](int8_t v) { return v >= -3 && v <= 3 && v != 0; };
    if (!validRemap(s.magRemapX)) s.magRemapX = 1;
    if (!validRemap(s.magRemapY)) s.magRemapY = 2;
    if (!validRemap(s.magRemapZ)) s.magRemapZ = 3;

    // kanály musí být v rozsahu 1..16
    s.map.throttle    = clampChannel(s.map.throttle);
    s.map.aileronL    = clampChannel(s.map.aileronL);
    s.map.aileronR    = clampChannel(s.map.aileronR);
    s.map.elevator    = clampChannel(s.map.elevator);
    s.map.rudder      = clampChannel(s.map.rudder);
    s.map.chMode      = clampChannel(s.map.chMode);
    s.map.chEmergency = clampChannel(s.map.chEmergency);
    s.map.chSelfcheck = clampChannel(s.map.chSelfcheck);

    // endpointy - min musí být < max, jinak reset na plný rozsah (bezpečný fallback)
    for (int i = 0; i < AXIS_COUNT; i++) {
        if (s.cal.endpointMin[i] >= s.cal.endpointMax[i]) {
            s.cal.endpointMin[i] = CRSF_CHANNEL_MIN;
            s.cal.endpointMax[i] = CRSF_CHANNEL_MAX;
        }
    }

    s.magic = Settings::MAGIC;
}

bool settingsSetByKey(Settings &s, const char *key, float value) {
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        if (strcmp(PARAM_TABLE[i].key, key) == 0) {
            s.*(PARAM_TABLE[i].member) = clampf(value, PARAM_TABLE[i].minVal, PARAM_TABLE[i].maxVal);
            return true;
        }
    }
    return false;
}

// Vrací true, pokud se podařilo načíst platný kalibrační blob do 'out'.
static bool loadCalibrationBlob(CalibrationData &out) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) return false;
    bool ok = false;
    if (prefs.getBytesLength(NVS_KEY_CAL) == sizeof(CalBlob)) {
        CalBlob blob;
        prefs.getBytes(NVS_KEY_CAL, &blob, sizeof(blob));
        if (blob.magic == CAL_MAGIC) {
            out = blob.data;
            ok = true;
        }
    }
    prefs.end();
    return ok;
}

static void saveCalibrationBlob(const CalibrationData &cal) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) return;
    CalBlob blob;
    blob.magic = CAL_MAGIC;
    blob.data = cal;
    prefs.putBytes(NVS_KEY_CAL, &blob, sizeof(blob));
    prefs.end();
}

void settingsLoad(Settings &s) {
    Preferences prefs;
    bool mainLoaded = false;
    if (prefs.begin(NVS_NAMESPACE, true)) {
        size_t len = prefs.getBytesLength(NVS_KEY_BLOB);
        if (len == sizeof(Settings)) {
            Settings tmp;
            prefs.getBytes(NVS_KEY_BLOB, &tmp, sizeof(Settings));
            if (tmp.magic == Settings::MAGIC) {
                s = tmp;
                mainLoaded = true;
            }
        }
        prefs.end();
    }
    if (!mainLoaded) {
        // Hlavní blob chybí / má jiný layout (typicky po firmware update,
        // který přidal/změnil nastavení) / je poškozený -> bezpečný
        // výchozí stav pro VŠECHNO KROMĚ kalibrace, viz níže.
        s = Settings();
    }

    // Kalibrace se načítá ZVLÁŠŤ a nezávisle na tom, jestli se povedlo
    // načíst hlavní blob výše - viz komentář u CalBlob. Pokud se
    // kalibrační blob nenajde/neplatí, zůstává bezpečně neplatná
    // (accelValid/selfcheckValid/magValid=false), stabilizace/failsafe
    // zůstanou neaktivní dokud se znovu nezkalibruje - záměrně
    // bezpečná strana selhání.
    CalibrationData cal;
    if (loadCalibrationBlob(cal)) {
        s.cal = cal;
    }

    settingsClampAll(s);
}

void settingsSave(const Settings &s) {
    Preferences prefs;
    if (prefs.begin(NVS_NAMESPACE, false)) {
        prefs.putBytes(NVS_KEY_BLOB, &s, sizeof(Settings));
        prefs.end();
    }
    saveCalibrationBlob(s.cal);
}

void settingsSaveCalibration(const Settings &s) {
    saveCalibrationBlob(s.cal);
}
