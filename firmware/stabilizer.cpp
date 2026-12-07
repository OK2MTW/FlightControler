#include "stabilizer.h"
#include "crsf.h"
#include "failsafe.h"
#include "altitude_limit.h"
#include "selfcheck.h"
#include "gimbal_cal.h"
#include "accel_cal.h"
#include "mag_cal.h"
#include "landing.h"
#include <string.h>

StabilizerDebug stabDebug;

// Gainy jsou podil 0..1 (web UI 0-100 %). Pri gainu g da stabilizace
// plnou (100%) korekci pri chybe GAIN_FULL_ANGLE_DEG / g, napr.
// 100 % -> 15°, 40 % -> 37,5°, 20 % -> 75°. Viz docs/parameters.md.
#define GAIN_FULL_ANGLE_DEG           15.0f  // chyba uhlu, ktera pri gainu 100 % da 100% korekce
#define GAIN_FULL_YAW_RATE_DPS        50.0f  // yaw rate, ktera pri gainu rudder 100 % da 100% korekce
#define RATE_FULL_DEFLECTION_DPS     250.0f  // gyro rate (aileron/elevator D clen) pri Kd=100 % -> 100%
#define EMERGENCY_GAIN                1.0f  // CH8 - nejtvrdsi stabilizace (100 %), plna autorita
#define LINK_LOST_GAIN_FLOOR          0.3f  // spodni mez gainu pri ztrate signalu (Settings::linkLostGainFloor)

// Vlastni neutral osy v procentech (kalibrace gimbalu), bez platneho stred.
static int16_t neutralPercent(const Settings &s, uint8_t axis) {
    if (!(s.cal.neutralValidMask & (1u << axis))) return 0;
    return crsfToPercent(s.cal.neutral[axis]);
}

static float clampCorrection(float v, float maxPct) {
    if (v > maxPct) return maxPct;
    if (v < -maxPct) return -maxPct;
    return v;
}

static int16_t clampPercent(int32_t v) {
    if (v > 100) return 100;
    if (v < -100) return -100;
    return (int16_t)v;
}

static FlightMode resolveMode(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s, bool &emergency) {
    int16_t modeVal = crsfToPercent(chIn[s.map.chMode - 1]);
    int16_t emergencyVal = crsfToPercent(chIn[s.map.chEmergency - 1]);

    FlightMode base;
    if (modeVal < -33) base = s.modeLow;
    else if (modeVal > 33) base = s.modeHigh;
    else base = s.modeMid;

    emergency = emergencyVal > 50;
    if (emergency) return MODE_FULL;
    return base;
}

static uint16_t clampToEndpoint(int16_t correctedPercent, const Settings &s, uint8_t axis) {
    uint16_t v = percentToCrsf(correctedPercent);
    if (v < s.cal.endpointMin[axis]) v = s.cal.endpointMin[axis];
    if (v > s.cal.endpointMax[axis]) v = s.cal.endpointMax[axis];
    return v;
}

void stabilizerCompute(uint32_t nowMs, float dtS,
                        const uint16_t chIn[CRSF_NUM_CHANNELS],
                        uint16_t chOut[CRSF_NUM_CHANNELS],
                        const Settings &s,
                        const AhrsState &ahrsState,
                        bool linkOk,
                        bool imuOk,
                        bool armed,
                        SystemState &sysStateOut,
                        uint8_t &flightModeOut) {
    memcpy(chOut, chIn, sizeof(uint16_t) * CRSF_NUM_CHANNELS);

    int16_t pilotThrottle  = crsfToPercent(chIn[s.map.throttle - 1]);
    int16_t pilotAileronL  = crsfToPercent(chIn[s.map.aileronL - 1]);
    int16_t pilotAileronR  = crsfToPercent(chIn[s.map.aileronR - 1]);
    int16_t pilotElevator  = crsfToPercent(chIn[s.map.elevator - 1]);
    int16_t pilotRudder    = crsfToPercent(chIn[s.map.rudder - 1]);

    // --- Ztrata signalu: zakladni stabilizace (vzdy, nelze vypnout) ---
    // Posledni polohy kniplu ani posledni CH7/CH8 se nepouzivaji: pilot
    // mohl v okamziku ztraty drzet plnou vychylku nebo mit stabilizaci
    // vypnutou. Kniply na vlastni neutraly (stred s trimem z kalibrace
    // gimbalu, bez ni stred), vynucena plna stabilizace (MODE_FULL, i z
    // ALT_BANK), gainy aspon LINK_LOST_GAIN_FLOOR. Motor se vypina nize.
    const bool linkLost = !linkOk;
    if (linkLost) {
        pilotAileronL = neutralPercent(s, AXIS_AILERON_L);
        pilotAileronR = neutralPercent(s, AXIS_AILERON_R);
        pilotElevator = neutralPercent(s, AXIS_ELEVATOR);
        pilotRudder = neutralPercent(s, AXIS_RUDDER);
    }
#if LAND_DETECT_ACT
    const bool landedAct = linkLost && landingDetector.landed();
#else
    const bool landedAct = false; // stinovy rezim - detekce jen hlasi
#endif

    bool emergency = false;
    FlightMode mode = resolveMode(chIn, s, emergency);
    if (linkLost) {
        emergency = false;
        // bez IMU neni co stabilizovat - serva na stred; po dosednuti
        // (jen kdyz je akce povolena) stabilizace nezasahuje
        mode = (imuOk && !landedAct) ? MODE_FULL : MODE_OFF;
    }
    bool scActive = selfcheckSequence.active();
    // Behem selfcheck (model musi stat v klidu), 6-bodove kalibrace
    // akcelerometru (senzor je zamerne naklopeny do neletovych poloh) i
    // kalibrace koncovych vychylek gimbalu (pilot vychyluje gimbaly mimo
    // normalni rozsah) nesmi stabilizace zasahovat do rizeni.
    if (scActive || accelCalWizard.active() || magCalWizard.active() || gimbalCalWizard.active()) mode = MODE_OFF;

    // CH8 Záchrana se hlásí zvlášť (jen zobrazení, mixer jede MODE_FULL)
    flightModeOut = (emergency && mode == MODE_FULL) ? FLIGHT_MODE_RESCUE : (uint8_t)mode;

    // --- AHRS korekce (pocitaji se vzdy, pouziji se jen pokud je rezim pouzije) ---
    float gainAil = emergency ? EMERGENCY_GAIN : s.gainAileron;
    float gainElev = emergency ? EMERGENCY_GAIN : s.gainElevator;
    float gainRud = emergency ? EMERGENCY_GAIN : s.gainRudder;
    // Spodni mez gainu pri ztrate signalu - jen s kalibraci akcelerometru
    // (bez ni neni poloha spolehliva a tvrdsi zasah by mohl skodit).
    if (linkLost && s.linkLostGainFloor && s.cal.accelValid) {
        if (gainAil < LINK_LOST_GAIN_FLOOR) gainAil = LINK_LOST_GAIN_FLOOR;
        if (gainElev < LINK_LOST_GAIN_FLOOR) gainElev = LINK_LOST_GAIN_FLOOR;
        if (gainRud < LINK_LOST_GAIN_FLOOR) gainRud = LINK_LOST_GAIN_FLOOR;
    }
    // Max. korekce (autorita stabilizace) v % vychylky; CH8 ji ignoruje.
    float maxCorrPct = emergency ? 100.0f : s.maxCorrection * 100.0f;

    float rollError = s.cal.refRollDeg - ahrsState.rollDeg;
    float rollCorrection = gainAil * (rollError / GAIN_FULL_ANGLE_DEG) * 100.0f
                          - s.kdAngle * (ahrsState.rollRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;
    rollCorrection = clampCorrection(rollCorrection, maxCorrPct);

    float pitchTargetOffsetDeg = 0.0f; // pricte se k pitchError nize (failsafe / vyskovy strop)

    // Failsafe se aktualizuje zde (ma vsechna potrebna data). Vyskovy strop
    // (altitudeLimitController) se aktualizuje jiz drive v firmware.ino,
    // protoze potrebuje aktualni vysku/klesavou rychlost z baro, ktere
    // tento modul primo nezna - zde uz jen cteme jeho aktualni stav.
    failsafeController.update(linkOk, s);

    // pitch offset = nejvic konzervativni (nejzapornejsi = nejvic nose-down) ze vsech zdroju
    if (failsafeController.active()) {
        if (failsafeController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = failsafeController.pitchTargetDeg();
    }
    if (altitudeLimitController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = altitudeLimitController.pitchTargetDeg();

    float pitchError = (s.cal.refPitchDeg + pitchTargetOffsetDeg) - ahrsState.pitchDeg;
    float pitchCorrection = gainElev * (pitchError / GAIN_FULL_ANGLE_DEG) * 100.0f
                           - s.kdAngle * (ahrsState.pitchRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;
    pitchCorrection = clampCorrection(pitchCorrection, maxCorrPct);

    float rudderRateCorrection = -gainRud * (ahrsState.yawRateDps / GAIN_FULL_YAW_RATE_DPS) * 100.0f;

    // Model bez aileronu (viz settings.h hasAilerons) - cast roll korekce
    // (jen proporcionalni slozka, ne rate/D clen) se primicha do rudder
    // misto na neexistujici aileronL/R. U modelu s velkym V dihedry (typicke
    // pro tenhle typ draku) rudder sam vyvolava naklon, takze tohle
    // castecne nahrazuje funkci aileronu. Gain=0 (vychozi) = bez vlivu.
    float rollToRudderCorrection = (!s.hasAilerons)
        ? s.gainRollToRudder * (rollError / GAIN_FULL_ANGLE_DEG) * 100.0f
        : 0.0f;
    float rudderCorrection = clampCorrection(rudderRateCorrection + rollToRudderCorrection, maxCorrPct);

    // --- Mixovani dle rezimu ---
    int16_t outAileronL = pilotAileronL;
    int16_t outAileronR = pilotAileronR;
    int16_t outElevator = pilotElevator;
    int16_t outRudder = pilotRudder;

    if (s.hasAilerons && (mode == MODE_FULL || mode == MODE_ALT_BANK)) {
        float ailL = rollCorrection * (s.reverse[AXIS_AILERON_L] ? -1.0f : 1.0f);
        float ailR = rollCorrection * (s.reverse[AXIS_AILERON_R] ? -1.0f : 1.0f);
        outAileronL = clampPercent((int32_t)(pilotAileronL + ailL));
        outAileronR = clampPercent((int32_t)(pilotAileronR + ailR));
    }
    if (mode == MODE_FULL || mode == MODE_ALT_BANK) {
        float elev = pitchCorrection * (s.reverse[AXIS_ELEVATOR] ? -1.0f : 1.0f);
        outElevator = clampPercent((int32_t)(pilotElevator + elev));
    }
    if (mode == MODE_FULL) {
        float rud = rudderCorrection * (s.reverse[AXIS_RUDDER] ? -1.0f : 1.0f);
        outRudder = clampPercent((int32_t)(pilotRudder + rud));
    }

    // --- Test serv (web UI, jen na zemi) - prepise normalni mix pro 4
    // servo kanaly. Throttle se NIKDY netyka. Bezpecnostni prepisy nize
    // (failsafe/vyskovy strop na rudder) maji porad prednost.
    ServoTestCommand servoTest = sharedServoTestGet();
    if (servoTest.active) {
        outAileronL = clampPercent(servoTest.aileronL);
        outAileronR = clampPercent(servoTest.aileronR);
        outElevator = clampPercent(servoTest.elevator);
        outRudder = clampPercent(servoTest.rudder);
    }

    // --- Rudder override (failsafe / agresivni vyskovy sestup maji prednost pred mixem) ---
    if (landedAct) {
        // po dosednuti zadne krouzeni - serva na stred
    } else if (altitudeLimitController.aggressiveActive()) {
        outRudder = clampPercent(altitudeLimitController.rudderOverridePercent());
    } else if (failsafeController.active()) {
        outRudder = clampPercent(failsafeController.rudderOverridePercent());
    }

    chOut[s.map.aileronL - 1] = clampToEndpoint(outAileronL, s, AXIS_AILERON_L);
    chOut[s.map.aileronR - 1] = clampToEndpoint(outAileronR, s, AXIS_AILERON_R);
    chOut[s.map.elevator - 1] = clampToEndpoint(outElevator, s, AXIS_ELEVATOR);
    chOut[s.map.rudder - 1]   = clampToEndpoint(outRudder, s, AXIS_RUDDER);

    // --- Throttle: selfcheck > DISARM / ztrata signalu / vyskovy strop (motor vypnut) > pilot ---
    int16_t outThrottle = pilotThrottle;
    // Ztrata spojeni (s failsafe i bez) -> motor VZDY vypnout, i za cenu
    // ztraty modelu (nesmi letet dal mezi lidi, do zastavby, nad letiste).
    // Spoleh na failsafe Matek prevodniku nefunguje (ESP32 mu posila ramce
    // dal) a DShot/PWM ESC na GP4 vlastni failsafe nema vubec.
    if (!linkOk) outThrottle = -100;
    // DISARM (arming.h) - plyn -100 do Mateku i na GP4
    if (!armed) outThrottle = -100;
    if (altitudeLimitController.aggressiveActive() && -100 < outThrottle) outThrottle = -100;
    // Zamek motoru po dosednuti: po navratu signalu se motor rozbehne az
    // po stazeni plynu na minimum (aby se neroztocil v ruce). Pri obnove
    // signalu ve vzduchu (bez detekovaneho dosednuti) ma pilot plyn hned.
    static bool motorLockAfterLanding = false;
    if (landedAct) motorLockAfterLanding = true;
    if (motorLockAfterLanding && linkOk && pilotThrottle <= -95) motorLockAfterLanding = false;
    if (motorLockAfterLanding) outThrottle = -100;
    if (scActive) outThrottle = selfcheckSequence.throttleOverridePercent();
    chOut[s.map.throttle - 1] = percentToCrsf(clampPercent(outThrottle));

    // --- stav pro telemetrii/web UI ---
    if (scActive) sysStateOut = SYS_SELFCHECK;
    else if (failsafeController.active()) sysStateOut = SYS_FAILSAFE;
    else if (altitudeLimitController.aggressiveActive()) sysStateOut = SYS_ALT_LIMIT;
    else if (linkLost) sysStateOut = SYS_NO_LINK_STAB;
    else sysStateOut = SYS_NORMAL;

    stabDebug.rollErrDeg = rollError;
    stabDebug.pitchErrDeg = pitchError;
    stabDebug.rollCorrPct = rollCorrection;
    stabDebug.pitchCorrPct = pitchCorrection;
    stabDebug.rollPitchActive = (mode == MODE_FULL || mode == MODE_ALT_BANK);
}
