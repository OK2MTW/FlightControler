#include "stabilizer.h"
#include "crsf.h"
#include "failsafe.h"
#include "altitude_limit.h"
#include "selfcheck.h"
#include "gimbal_cal.h"
#include "accel_cal.h"
#include "mag_cal.h"
#include <string.h>

#define ANGLE_FULL_DEFLECTION_DEG     45.0f  // uhel chyby, ktery pri Gain=1.0 da 100% korekce
#define RATE_FULL_DEFLECTION_DPS     250.0f  // gyro rate (aileron/elevator D clen) pri Kd=1.0 -> 100%
#define YAW_RATE_FULL_DEFLECTION_DPS 150.0f  // yaw rate pri Gain=1.0 -> 100% rudder korekce
#define EMERGENCY_MAX_GAIN             3.0f  // CH8 - horni mez rozsahu Gain (viz docs/parameters.md)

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
                        SystemState &sysStateOut,
                        uint8_t &flightModeOut) {
    memcpy(chOut, chIn, sizeof(uint16_t) * CRSF_NUM_CHANNELS);

    static int16_t lastKnownThrottleStick = -100;

    int16_t pilotThrottle  = crsfToPercent(chIn[s.map.throttle - 1]);
    int16_t pilotAileronL  = crsfToPercent(chIn[s.map.aileronL - 1]);
    int16_t pilotAileronR  = crsfToPercent(chIn[s.map.aileronR - 1]);
    int16_t pilotElevator  = crsfToPercent(chIn[s.map.elevator - 1]);
    int16_t pilotRudder    = crsfToPercent(chIn[s.map.rudder - 1]);

    if (linkOk) lastKnownThrottleStick = pilotThrottle;

    bool emergency = false;
    FlightMode mode = resolveMode(chIn, s, emergency);
    bool scActive = selfcheckSequence.active();
    // Behem selfcheck (model musi stat v klidu), 6-bodove kalibrace
    // akcelerometru (senzor je zamerne naklopeny do neletovych poloh) i
    // kalibrace koncovych vychylek gimbalu (pilot vychyluje gimbaly mimo
    // normalni rozsah) nesmi stabilizace zasahovat do rizeni.
    if (scActive || accelCalWizard.active() || magCalWizard.active() || gimbalCalWizard.active()) mode = MODE_OFF;

    flightModeOut = (uint8_t)mode;

    // --- AHRS korekce (pocitaji se vzdy, pouziji se jen pokud je rezim pouzije) ---
    float gainAil = emergency ? EMERGENCY_MAX_GAIN : s.gainAileron;
    float gainElev = emergency ? EMERGENCY_MAX_GAIN : s.gainElevator;
    float gainRud = emergency ? EMERGENCY_MAX_GAIN : s.gainRudder;

    float rollError = s.cal.refRollDeg - ahrsState.rollDeg;
    float rollCorrection = gainAil * (rollError / ANGLE_FULL_DEFLECTION_DEG) * 100.0f
                          - s.kdAngle * (ahrsState.rollRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;

    float pitchTargetOffsetDeg = 0.0f; // pricte se k pitchError nize (failsafe / vyskovy strop)

    // Failsafe se aktualizuje zde (ma vsechna potrebna data). Vyskovy strop
    // (altitudeLimitController) se aktualizuje jiz drive v firmware.ino,
    // protoze potrebuje aktualni vysku/klesavou rychlost z baro, ktere
    // tento modul primo nezna - zde uz jen cteme jeho aktualni stav.
    failsafeController.update(nowMs, linkOk, lastKnownThrottleStick, s);

    // pitch offset = nejvic konzervativni (nejzapornejsi = nejvic nose-down) ze vsech zdroju
    if (failsafeController.active()) {
        if (failsafeController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = failsafeController.pitchTargetDeg();
    }
    if (altitudeLimitController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = altitudeLimitController.pitchTargetDeg();

    float pitchError = (s.cal.refPitchDeg + pitchTargetOffsetDeg) - ahrsState.pitchDeg;
    float pitchCorrection = gainElev * (pitchError / ANGLE_FULL_DEFLECTION_DEG) * 100.0f
                           - s.kdAngle * (ahrsState.pitchRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;

    float rudderRateCorrection = -gainRud * (ahrsState.yawRateDps / YAW_RATE_FULL_DEFLECTION_DPS) * 100.0f;

    // Model bez aileronu (viz settings.h hasAilerons) - cast roll korekce
    // (jen proporcionalni slozka, ne rate/D clen) se primicha do rudder
    // misto na neexistujici aileronL/R. U modelu s velkym V dihedry (typicke
    // pro tenhle typ draku) rudder sam vyvolava naklon, takze tohle
    // castecne nahrazuje funkci aileronu. Gain=0 (vychozi) = bez vlivu.
    float rollToRudderCorrection = (!s.hasAilerons)
        ? s.gainRollToRudder * (rollError / ANGLE_FULL_DEFLECTION_DEG) * 100.0f
        : 0.0f;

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
        float rud = (rudderRateCorrection + rollToRudderCorrection) * (s.reverse[AXIS_RUDDER] ? -1.0f : 1.0f);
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
    if (altitudeLimitController.aggressiveActive()) {
        outRudder = clampPercent(altitudeLimitController.rudderOverridePercent());
    } else if (failsafeController.active()) {
        outRudder = clampPercent(failsafeController.rudderOverridePercent());
    }

    chOut[s.map.aileronL - 1] = clampToEndpoint(outAileronL, s, AXIS_AILERON_L);
    chOut[s.map.aileronR - 1] = clampToEndpoint(outAileronR, s, AXIS_AILERON_R);
    chOut[s.map.elevator - 1] = clampToEndpoint(outElevator, s, AXIS_ELEVATOR);
    chOut[s.map.rudder - 1]   = clampToEndpoint(outRudder, s, AXIS_RUDDER);

    // --- Throttle: selfcheck > failsafe/vyskovy strop (MIN = bezpecnejsi) > pilot ---
    int16_t outThrottle = pilotThrottle;
    if (failsafeController.active()) outThrottle = failsafeController.throttleStickPercent();
    // Ztrata spojeni BEZ aktivniho failsafe (vypnuty ve web UI nebo chybi
    // selfcheck) -> motor vypnout. Drive se posilal posledni znamy throttle
    // donekonecna - spoleh na failsafe Matek prevodniku nefungoval (ESP32 mu
    // posila ramce dal) a DShot/PWM ESC na GP4 vlastni failsafe nema vubec.
    else if (!linkOk) outThrottle = -100;
    if (altitudeLimitController.aggressiveActive() && -100 < outThrottle) outThrottle = -100;
    if (scActive) outThrottle = selfcheckSequence.throttleOverridePercent();
    chOut[s.map.throttle - 1] = percentToCrsf(clampPercent(outThrottle));

    // --- stav pro telemetrii/web UI ---
    if (scActive) sysStateOut = SYS_SELFCHECK;
    else if (failsafeController.active()) sysStateOut = SYS_FAILSAFE;
    else if (altitudeLimitController.aggressiveActive()) sysStateOut = SYS_ALT_LIMIT;
    else sysStateOut = SYS_NORMAL;
}
