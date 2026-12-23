#include "stabilizer.h"
#include "crsf.h"
#include "failsafe.h"
#include "altitude_limit.h"
#include "selfcheck.h"
#include "gimbal_cal.h"
#include "accel_cal.h"
#include "mag_cal.h"
#include "landing.h"
#include "autotrim.h"
#include "flight_phase.h"
#include <string.h>
#include <math.h>

StabilizerDebug stabDebug;

// Gainy jsou podil 0..1 (web UI 0-100 %). Pri gainu g da stabilizace
// plnou (100%) korekci pri chybe GAIN_FULL_ANGLE_DEG / g, napr.
// 100 % -> 15°, 40 % -> 37,5°, 20 % -> 75°. Viz docs/parameters.md.
#define GAIN_FULL_ANGLE_DEG           15.0f  // chyba uhlu, ktera pri gainu 100 % da 100% korekce
#define GAIN_FULL_YAW_RATE_DPS        50.0f  // yaw rate, ktera pri gainu rudder 100 % da 100% korekce
#define RATE_FULL_DEFLECTION_DPS     250.0f  // gyro rate (aileron/elevator D clen) pri Kd=100 % -> 100%
#define EMERGENCY_GAIN                1.0f  // CH8 - nejtvrdsi stabilizace (100 %), plna autorita
#define LINK_LOST_GAIN_FLOOR          0.3f  // spodni mez gainu pri ztrate signalu (Settings::linkLostGainFloor)

// --- Pilotovane rezimy (FW 1.3.5), viz docs/algorithm.md ---
#define STICK_DEADBAND_PCT             5.0f  // knipl blize neutralu = "pusteny" (navrat, drzeni smeru)
#define LEVEL_TOL_DEG                  5.0f  // model "srovnany" pro zapnuti drzeni smeru
#define HDG_ENGAGE_MS                  500   // tak dlouho pusteno a srovnano, nez se zapne drzeni smeru
#define HDG_FULL_ERR_DEG              15.0f  // odchylka smeru, ktera pri gainu rudder 100 % da 100% smerovky
#define HDG_BANK_START_DEG             5.0f  // od teto odchylky smeru pomaha i naklon (kridelka)
#define HDG_BANK_PER_DEG               0.5f  // ° naklonu na 1° odchylky nad HDG_BANK_START_DEG
#define YAW_WASHOUT_TAU_S              1.5f  // tlumic smerovky "zapomene" ustalene zataceni za ~tolik s

// --- Motor v Zachrane (FW 1.3.7) ---
// Model se "srovnava" (motor vypnuty, jako volnobeh pri vybirani vyvrtky):
#define RESCUE_UPSET_ROLL_DEG         30.0f  // naklon od reference nad timto
#define RESCUE_UPSET_RATE_DPS         60.0f  // nebo rotace kterekoli osy nad timto
//   ... nebo sklon za mezi sklonu (pitch_limit).
// Srovnano (motor smi podle plynu pilota, do rescue_throttle):
#define RESCUE_LEVEL_ROLL_DEG         10.0f  // naklon do tohoto
#define RESCUE_LEVEL_PITCH_DEG        15.0f  // sklon do tohoto od cile Zachrany
#define RESCUE_LEVEL_RATE_DPS         20.0f  // rotace vsech os pod timto
#define RESCUE_LEVEL_HOLD_MS          1000   // tak dlouho srovnano, nez se motor povoli

// --- Cely let od hodu po pristani (FW 1.8.0), viz docs/algorithm.md ---
#define HDG_RELEASE_ERR_DEG   30.0f  // vetsi odchylka smeru: drzeni pustit a chytit novy smer
#define HDG_RELEASE_TILT_DEG  45.0f  // totez pri naklonu / sklonu nad timto (akrobacie)
#define HDG_MAX_RUDDER_PCT    40.0f  // nejvetsi vychylka smerovky pro drzeni smeru
#define PITCH_SOFT_DEG        10.0f  // za mezi sklonu se povel pilota ven z meze na teto sirce utlumi na 0
#define LAUNCH_FLOOR_DEG       6.0f  // asistence startu: prid nad vodorovnou aspon o tolik
#define LAUNCH_UP_MAX_PCT     30.0f  // ... nejvys takovou vychylkou nahoru
#define LAUNCH_DOWN_MAX_PCT   15.0f  // po hodu smi stabilizace vyskovku dolu nejvys o tolik
#define LOAD_SOFT_G            3.0f  // pretizeni, od ktereho korekce vyskovky slabne ...
#define LOAD_HARD_G            4.5f  // ... a tady konci
#define PULL_RATE_SOFT_DPS    60.0f  // totez podle rychlosti otaceni (serva a senzor maji zpozdeni)
#define PULL_RATE_HARD_DPS   140.0f
#define LOAD_RETURN_PER_S      1.5f  // jak rychle se korekce po odlehceni vraci
#define DIVE_SOFT_DEG        (-25.0f) // od tohoto sklonu dolu se vybira jemneji ...
#define DIVE_HARD_DEG        (-60.0f) // ... tady jen podilem DIVE_PULL_MIN
#define DIVE_PULL_MIN          0.35f
#define SPIN_RATE_DPS        120.0f  // vyvrtka: otaceni kolem svisle osy nad timto ...
#define SPIN_HOLD_MS          300    // ... tak dlouho; konci pod polovinou

#define RAD2DEG 57.29577951308232f
#define DEG2RAD 0.017453292519943295f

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

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int16_t clampPercent(int32_t v) {
    if (v > 100) return 100;
    if (v < -100) return -100;
    return (int16_t)v;
}

static float wrap180(float d) {
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    return d;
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

// Priorita pilota: k = 1 - |vychylka od neutralu| / P, oriznuto na 0..1.
static float pilotK(float devPct, float priority) {
    float p = priority * 100.0f;
    if (p < 1.0f) p = 1.0f;
    return clampf(1.0f - devPct / p, 0.0f, 1.0f);
}

// --- Stav pilotovanych rezimu (mezi volanimi) ---
// Plynuly navrat cile naklonu: pri drzeni kniplu cil sleduje model, po
// pusteni se linearne vrati k referenci za returnTimeS.
static bool rollStickWasHeld = false;
static bool rollReturning = false;
static float rollReturnStartDeg = 0.0f;
static uint32_t rollReturnStartMs = 0;
// Drzeni smeru (Vyrovnani + smer): smer z integrace gyra (kompas ne).
static float headingIntDeg = 0.0f;
static bool hdgHold = false;
static float hdgTargetDeg = 0.0f;
static uint32_t hdgCalmSinceMs = 0;
static bool hdgCalm = false;
// Washout tlumice smerovky (dolni propust yaw rate; tlumi se jen zmena)
static float yawRateLowPassDps = 0.0f;
// Predchozi rezim - pri zmene se stav vynuluje
static int8_t lastPilotMode = -1;
// Zachrana: motor povolen az po srovnani (zacina se vzdy s vypnutym)
static bool rescueWasActive = false;
static bool rescueMotorAllowed = false;
static bool rescueLevelCalm = false;
static uint32_t rescueLevelSinceMs = 0;
// Vyvrtka v automaticke stabilizaci (Zachrana, ztrata signalu)
static bool spinActive = false;
static uint32_t spinSinceMs = 0;

static void resetPilotState(float yawRateDps) {
    rollStickWasHeld = false;
    rollReturning = false;
    hdgHold = false;
    hdgCalm = false;
    yawRateLowPassDps = yawRateDps;
}

static float rollTargetFollow(float refDeg, float rollDeg, bool stickHeld, float returnS, uint32_t nowMs) {
    if (stickHeld) {
        rollStickWasHeld = true;
        rollReturning = false;
        return rollDeg;
    }
    if (rollStickWasHeld) {
        rollStickWasHeld = false;
        rollReturning = true;
        rollReturnStartDeg = rollDeg;
        rollReturnStartMs = nowMs;
    }
    if (rollReturning) {
        float t = (float)(nowMs - rollReturnStartMs) / (returnS * 1000.0f);
        if (t >= 1.0f) {
            rollReturning = false;
        } else {
            return refDeg + (rollReturnStartDeg - refDeg) * (1.0f - t);
        }
    }
    return refDeg;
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

    const bool linkLost = !linkOk;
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
    const bool calBusy = scActive || accelCalWizard.active() || magCalWizard.active() || gimbalCalWizard.active();
    if (calBusy) mode = MODE_OFF;
    // Bez senzoru neni podle ceho stabilizovat (posledni hodnoty by drzely
    // stalou vychylku): rizeni ma pilot, i v Zachrane (motor v ni zustava
    // vypnuty). Po obnoveni senzoru se rezim vrati sam.
    if (!imuOk) mode = MODE_OFF;

    // Auto Trim (CH9, autotrim.h): bez ohledu na rezim CH7 jako Zachrana
    // (kniply na neutraly, plne gainy, drzi naklon a sklon), ale plyn
    // zustava pilotovi. Zachrana i ztrata signalu maji prednost.
    const bool trimRun = autoTrim.active() && !linkLost && !emergency && !calBusy && imuOk;
    if (trimRun) mode = MODE_FULL;

    // --- Ztrata signalu a Zachrana (CH8): kniply na vlastni neutraly ---
    // Pri ztrate signalu se posledni polohy kniplu nepouzivaji (pilot mohl
    // drzet plnou vychylku). Zachrana ignoruje vsechny povely pilota krome
    // CH8 (od FW 1.3.5). Motor se v obou pripadech vypina nize.
    const bool rescue = emergency && mode == MODE_FULL;
    if (linkLost || rescue || trimRun) {
        pilotAileronL = neutralPercent(s, AXIS_AILERON_L);
        pilotAileronR = neutralPercent(s, AXIS_AILERON_R);
        pilotElevator = neutralPercent(s, AXIS_ELEVATOR);
        pilotRudder = neutralPercent(s, AXIS_RUDDER);
    }
    // Automaticka stabilizace (bez pilota): drzi naklon i sklon, bez
    // priority pilota. Jinak pilotovane rezimy (Vyrovnani, Vyrovnani + smer).
    const bool autoStab = linkLost || rescue || trimRun;
    const bool stabOn = (mode == MODE_FULL || mode == MODE_ALT_BANK);

    // CH8 Záchrana a Auto Trim se hlásí zvlášť (jen zobrazení, mixer jede MODE_FULL)
    flightModeOut = rescue ? FLIGHT_MODE_RESCUE : (trimRun ? FLIGHT_MODE_AUTOTRIM : (uint8_t)mode);

    // --- gainy a autorita ---
    const bool fullGain = emergency || trimRun;
    float gainAil = fullGain ? EMERGENCY_GAIN : s.gainAileron;
    float gainElev = fullGain ? EMERGENCY_GAIN : s.gainElevator;
    float gainRud = fullGain ? EMERGENCY_GAIN : s.gainRudder;
    // Spodni mez gainu pri ztrate signalu - jen s kalibraci akcelerometru
    // (bez ni neni poloha spolehliva a tvrdsi zasah by mohl skodit).
    if (linkLost && s.linkLostGainFloor && s.cal.accelValid) {
        if (gainAil < LINK_LOST_GAIN_FLOOR) gainAil = LINK_LOST_GAIN_FLOOR;
        if (gainElev < LINK_LOST_GAIN_FLOOR) gainElev = LINK_LOST_GAIN_FLOOR;
        if (gainRud < LINK_LOST_GAIN_FLOOR) gainRud = LINK_LOST_GAIN_FLOOR;
    }
    // Max. korekce (autorita stabilizace) v % vychylky; Zachrana a Auto Trim ji ignoruji.
    float maxCorrPct = fullGain ? 100.0f : s.maxCorrection * 100.0f;

    // --- vychylky kniplu od vlastnich neutralu (priorita pilota) ---
    float devAil = fmaxf(fabsf((float)(pilotAileronL - neutralPercent(s, AXIS_AILERON_L))),
                         fabsf((float)(pilotAileronR - neutralPercent(s, AXIS_AILERON_R))));
    float devEle = fabsf((float)(pilotElevator - neutralPercent(s, AXIS_ELEVATOR)));
    float devRud = fabsf((float)(pilotRudder - neutralPercent(s, AXIS_RUDDER)));
    // Naklon ovlada pilot kridelky, model bez kridelek smerovkou
    float devRoll = s.hasAilerons ? devAil : devRud;
    float kRoll = 1.0f, kPitch = 1.0f, kYaw = 1.0f;
    if (!autoStab) {
        kRoll = pilotK(devRoll, s.pilotPriority);
        kPitch = pilotK(devEle, s.pilotPriority);
        kYaw = pilotK(devRud, s.pilotPriority);
    }

    // --- stav pilotovanych rezimu: reset pri zmene rezimu ---
    int8_t pilotModeNow = (stabOn && !autoStab) ? (int8_t)mode : -1;
    if (pilotModeNow != lastPilotMode) {
        resetPilotState(ahrsState.yawRateDps);
        lastPilotMode = pilotModeNow;
    }

    // Smer z integrace gyra (rychlost zmeny kurzu z rotaci tela; kompas se
    // nepouziva). Nula gyra je ze selfchecku (applyGyroBias). Drift se
    // neresi - drzi se natoceni, ne trat.
    {
        float phi = ahrsState.rollDeg * DEG2RAD;
        float theta = ahrsState.pitchDeg * DEG2RAD;
        float ct = cosf(theta);
        if (ct < 0.2f) ct = 0.2f; // svisly let - nepresne, jen nesmi pretect
        float psiDot = (ahrsState.pitchRateDps * sinf(phi) + ahrsState.yawRateDps * cosf(phi)) / ct;
        headingIntDeg = wrap180(headingIntDeg + psiDot * dtS);
    }

    const bool hdgMode = !autoStab && mode == MODE_FULL;

    // Duvera v polohu: po vypadku senzoru nebo zahlceni gyra se nejdriv jen
    // tlumi rotace, uhel se reguluje az po srovnani odhadu.
    const float conf = ahrsState.confidence;
    const float cosRoll = cosf(ahrsState.rollDeg * DEG2RAD);
    const float cosPitch = cosf(ahrsState.pitchDeg * DEG2RAD);
    // Skoro svisly let: naklon neni definovany (preskakuje o 180°)
    const float rollAngleK = conf * clampf(cosPitch / 0.5f, 0.0f, 1.0f);
    // Vyskovka meni sklon jen u modelu kridly vodorovne; na boku zataci a na
    // zadech by tahala prid k zemi - nejdriv srovnat naklon.
    const float pitchAngleK = conf * clampf(cosRoll, 0.0f, 1.0f);
    const float launch = (!autoStab && stabOn) ? flightPhase.launchFactor() : 0.0f;

    // --- Vyvrtka (jen bez pilota) ---
    if (!autoStab || trimRun) spinActive = false, spinSinceMs = 0;
    else {
        const float yr = fabsf(ahrsState.yawRateDps);
        if (yr < SPIN_RATE_DPS * 0.5f) { spinActive = false; spinSinceMs = 0; }
        else if (yr > SPIN_RATE_DPS) {
            if (spinSinceMs == 0) spinSinceMs = nowMs | 1;
            else if (nowMs - spinSinceMs >= SPIN_HOLD_MS) spinActive = true;
        }
    }

    // --- Drzeni smeru (jen Vyrovnani + smer) ---
    float hdgErr = 0.0f;
    float hdgBankDeg = 0.0f;
    if (hdgMode) {
        // jen za letu: v ruce by se zapamatoval smer pred hodem
        const bool holdOk = flightPhase.airborne() && conf > 0.5f
            && fabsf(ahrsState.rollDeg - s.cal.refRollDeg) < HDG_RELEASE_TILT_DEG && fabsf(ahrsState.pitchDeg) < HDG_RELEASE_TILT_DEG
            && !(hdgHold && fabsf(wrap180(hdgTargetDeg - headingIntDeg)) > HDG_RELEASE_ERR_DEG);
        bool sticksFree = holdOk && devRud < STICK_DEADBAND_PCT && (!s.hasAilerons || devAil < STICK_DEADBAND_PCT);
        if (!sticksFree) {
            hdgHold = false;
            hdgCalm = false;
        } else if (!hdgHold) {
            bool level = fabsf(ahrsState.rollDeg - s.cal.refRollDeg) < LEVEL_TOL_DEG && !rollReturning;
            if (!level) {
                hdgCalm = false;
            } else if (!hdgCalm) {
                hdgCalm = true;
                hdgCalmSinceMs = nowMs;
            } else if (nowMs - hdgCalmSinceMs >= HDG_ENGAGE_MS) {
                hdgHold = true;
                hdgTargetDeg = headingIntDeg;
            }
        }
        if (hdgHold) {
            hdgErr = wrap180(hdgTargetDeg - headingIntDeg);
            if (s.hasAilerons && s.hdgMaxBankDeg > 0.0f) {
                float b = clampf((fabsf(hdgErr) - HDG_BANK_START_DEG) * HDG_BANK_PER_DEG, 0.0f, s.hdgMaxBankDeg);
                hdgBankDeg = hdgErr > 0 ? b : -b;
            }
        }
    } else {
        hdgHold = false;
        hdgCalm = false;
    }

    // Auto Trim, faze smerovky: drzi smer z integrace gyra jen smerovkou
    // (kridelka drzi model vodorovne), ustalena vychylka = trim smerovky.
    static bool trimHdgSet = false;
    static float trimHdgTargetDeg = 0.0f;
    const bool trimRud = trimRun && autoTrim.rudderPhase();
    if (trimRud) {
        if (!trimHdgSet) {
            trimHdgSet = true;
            trimHdgTargetDeg = headingIntDeg;
        }
        hdgErr = wrap180(trimHdgTargetDeg - headingIntDeg);
    } else {
        trimHdgSet = false;
    }

    // --- Naklon (kridelka) ---
    float rollTargetDeg = s.cal.refRollDeg;
    if (!autoStab && stabOn) {
        rollTargetDeg = rollTargetFollow(s.cal.refRollDeg, ahrsState.rollDeg,
                                         devRoll >= STICK_DEADBAND_PCT, s.returnTimeS, nowMs)
                        + hdgBankDeg;
    }
    float rollError = rollTargetDeg - ahrsState.rollDeg;
    float rollCorrection = kRoll * (rollAngleK * gainAil * (rollError / GAIN_FULL_ANGLE_DEG) * 100.0f
                          - s.kdAngle * (ahrsState.rollRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f);
    rollCorrection = clampCorrection(rollCorrection, maxCorrPct);
    if (spinActive) rollCorrection = 0.0f; // odtrzene kridlo: kridelka vyvrtku zhorsuji

    // --- Sklon (vyskovka) ---
    float pitchTargetOffsetDeg = 0.0f; // pricte se k referenci (failsafe / vyskovy strop)

    // Failsafe se aktualizuje zde (ma vsechna potrebna data). Vyskovy strop
    // (altitudeLimitController) se aktualizuje jiz drive v firmware.ino,
    // protoze potrebuje aktualni vysku/klesavou rychlost z baro, ktere
    // tento modul primo nezna - zde uz jen cteme jeho aktualni stav.
    failsafeController.update(linkOk, s);

    // pitch offset = nejvic konzervativni (nejzapornejsi = nejvic nose-down) ze vsech zdroju
    if (failsafeController.active()) {
        if (failsafeController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = failsafeController.pitchTargetDeg();
    }
    // Zachrana: motor je vypnuty, model musi klouzat - pric mirne dolu
    // (rescue_pitch, vychozi -3°), aby neztratil rychlost a vztlak
    if (rescue && s.rescuePitchDeg < pitchTargetOffsetDeg) pitchTargetOffsetDeg = s.rescuePitchDeg;
    if (altitudeLimitController.pitchTargetDeg() < pitchTargetOffsetDeg) pitchTargetOffsetDeg = altitudeLimitController.pitchTargetDeg();

    float pitchError;
    float pitchCorrection;
    if (autoStab) {
        // Zachrana a ztrata signalu: drzi uhel sklonu. Auto Trim drzi sklon
        // z okamziku zapnuti (autotrim.h), vyskovy strop ho smi jen snizit.
        float pitchTargetDeg = s.cal.refPitchDeg + pitchTargetOffsetDeg;
        if (trimRun) {
            pitchTargetDeg = autoTrim.pitchTargetDeg();
            if (pitchTargetOffsetDeg < 0.0f) pitchTargetDeg = fminf(pitchTargetDeg, s.cal.refPitchDeg + pitchTargetOffsetDeg);
        }
        pitchError = pitchTargetDeg - ahrsState.pitchDeg;
        pitchCorrection = pitchAngleK * gainElev * (pitchError / GAIN_FULL_ANGLE_DEG) * 100.0f
                        - s.kdAngle * (ahrsState.pitchRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;
    } else {
        // Pilotovane rezimy: uhel se nedrzi (nebojovat s trimem rychlosti
        // vetrone), jen tlumeni (Kd, s prioritou pilota) a meze sklonu.
        // Meze a vyskovy strop prioritou pilota oslabene nejsou.
        float upper = s.cal.refPitchDeg + s.pitchLimitDeg;
        float lower = s.cal.refPitchDeg - s.pitchLimitDeg;
        if (pitchTargetOffsetDeg < 0.0f) {
            float altCap = s.cal.refPitchDeg + pitchTargetOffsetDeg;
            if (altCap < upper) upper = altCap;
        }
        if (ahrsState.pitchDeg > upper) pitchError = upper - ahrsState.pitchDeg;
        else if (ahrsState.pitchDeg < lower) pitchError = lower - ahrsState.pitchDeg;
        else pitchError = 0.0f;
        // Za mezi se tlumi i povel pilota, ktery vede dal ven (ne na zadech),
        // jinak by plny knipl mez pretlacil az do ztraty rychlosti.
        if (stabOn && pitchError != 0.0f && pitchAngleK > 0.3f) {
            const float dev = (float)(pilotElevator - neutralPercent(s, AXIS_ELEVATOR));
            const float up = s.reverse[AXIS_ELEVATOR] ? -dev : dev;
            if (up * pitchError < 0.0f) {
                const float keep = 1.0f - clampf(fabsf(pitchError) / PITCH_SOFT_DEG, 0.0f, 1.0f) * conf;
                pilotElevator = clampPercent(lroundf(neutralPercent(s, AXIS_ELEVATOR) + dev * keep));
            }
        }
        pitchCorrection = pitchAngleK * gainElev * (pitchError / GAIN_FULL_ANGLE_DEG) * 100.0f
                        - kPitch * s.kdAngle * (ahrsState.pitchRateDps / RATE_FULL_DEFLECTION_DPS) * 100.0f;
    }
    if (launch > 0.0f) {
        // Asistence startu: po hodu s motorem neklesnout pridi pod mirne
        // stoupani (pilot ji kniplem prebije) a netlacit vyskovku dolu.
        const float floorErr = s.cal.refPitchDeg + LAUNCH_FLOOR_DEG - ahrsState.pitchDeg;
        if (floorErr > 0.0f && pitchTargetOffsetDeg >= 0.0f)
            pitchCorrection += launch * kPitch * pitchAngleK
                             * clampf(EMERGENCY_GAIN * (floorErr / GAIN_FULL_ANGLE_DEG) * 100.0f, 0.0f, LAUNCH_UP_MAX_PCT);
        const float downMax = 100.0f + launch * (LAUNCH_DOWN_MAX_PCT - 100.0f);
        if (pitchCorrection < -downMax) pitchCorrection = -downMax;
    }
    // Pretizeni: vybirani strmhlaveho letu nesmi ulomit kridlo. Slabne jen
    // korekce stabilizace, povel pilota ne.
    // Omezeni rychle ubere a pomalu se vraci, jinak by vyskovka kmitala.
    {
        static float loadK = 1.0f;
        float k = (LOAD_HARD_G - ahrsState.loadG) / (LOAD_HARD_G - LOAD_SOFT_G);
        if (ahrsState.loadG > 1.5f)
            k = fminf(k, (PULL_RATE_HARD_DPS - ahrsState.pitchRateDps) / (PULL_RATE_HARD_DPS - PULL_RATE_SOFT_DPS));
        // strmhlavy let = velka rychlost: zacit s mensi vychylkou
        k = fminf(k, 1.0f - (1.0f - DIVE_PULL_MIN) * clampf((DIVE_SOFT_DEG - ahrsState.pitchDeg) / (DIVE_SOFT_DEG - DIVE_HARD_DEG), 0.0f, 1.0f));
        k = clampf(k, 0.0f, 1.0f);
        if (k < loadK) loadK = k;
        else loadK = fminf(k, loadK + LOAD_RETURN_PER_S * dtS);
        if (pitchCorrection > 0.0f) pitchCorrection *= loadK;
    }
    if (spinActive && pitchCorrection > 0.0f) pitchCorrection = 0.0f; // nejdriv zastavit rotaci smerovkou, netahat
    pitchCorrection = clampCorrection(pitchCorrection, maxCorrPct);

    // --- Smerovka ---
    float yawRateForDamping = ahrsState.yawRateDps;
    if (hdgMode) {
        // washout: tlumi se jen zmena rychlosti otaceni, ustalene zataceni ne
        float a = dtS / (YAW_WASHOUT_TAU_S + dtS);
        yawRateLowPassDps += (ahrsState.yawRateDps - yawRateLowPassDps) * a;
        yawRateForDamping = ahrsState.yawRateDps - yawRateLowPassDps;
    }
    float rudderRateCorrection = -kYaw * gainRud * (yawRateForDamping / GAIN_FULL_YAW_RATE_DPS) * 100.0f;
    float rudderHdgCorrection = (hdgHold || trimRud) ? clampf(gainRud * (hdgErr / HDG_FULL_ERR_DEG) * 100.0f, -HDG_MAX_RUDDER_PCT, HDG_MAX_RUDDER_PCT) : 0.0f;

    // Model bez aileronu (viz settings.h hasAilerons) - cast roll korekce
    // (jen proporcionalni slozka, ne rate/D clen) se primicha do rudder
    // misto na neexistujici aileronL/R. U modelu s velkym V dihedry (typicke
    // pro tenhle typ draku) rudder sam vyvolava naklon, takze tohle
    // castecne nahrazuje funkci aileronu. Gain=0 (vychozi) = bez vlivu.
    float rollToRudderCorrection = (!s.hasAilerons)
        ? kRoll * s.gainRollToRudder * (rollError / GAIN_FULL_ANGLE_DEG) * 100.0f
        : 0.0f;
    float rudderCorrection = clampCorrection(rudderRateCorrection + rudderHdgCorrection + rollToRudderCorrection, maxCorrPct);

    // --- Mixovani dle rezimu ---
    int16_t outAileronL = pilotAileronL;
    int16_t outAileronR = pilotAileronR;
    int16_t outElevator = pilotElevator;
    int16_t outRudder = pilotRudder;

    if (s.hasAilerons && stabOn) {
        float ailL = rollCorrection * (s.reverse[AXIS_AILERON_L] ? -1.0f : 1.0f);
        float ailR = rollCorrection * (s.reverse[AXIS_AILERON_R] ? -1.0f : 1.0f);
        outAileronL = clampPercent((int32_t)(pilotAileronL + ailL));
        outAileronR = clampPercent((int32_t)(pilotAileronR + ailR));
    }
    if (stabOn) {
        float elev = pitchCorrection * (s.reverse[AXIS_ELEVATOR] ? -1.0f : 1.0f);
        outElevator = clampPercent((int32_t)(pilotElevator + elev));
    }
    float rudderApplied = 0.0f;
    if (mode == MODE_FULL) {
        rudderApplied = rudderCorrection;
    } else if (mode == MODE_ALT_BANK && !s.hasAilerons) {
        // Vyrovnani u modelu bez kridelek srovnava smerovkou (jinak je
        // smerovka pilotova)
        rudderApplied = clampCorrection(rollToRudderCorrection, maxCorrPct);
    }
    if (rudderApplied != 0.0f) {
        float rud = rudderApplied * (s.reverse[AXIS_RUDDER] ? -1.0f : 1.0f);
        outRudder = clampPercent((int32_t)(pilotRudder + rud));
    }
    // Korekce stabilizace na vystupu kazdeho kanalu (pro Auto Trim: v jeho
    // behu jsou kniply na neutralech, takze je to presne chybejici trim)
    stabDebug.trimCorrPct[AXIS_AILERON_L] = (float)(outAileronL - pilotAileronL);
    stabDebug.trimCorrPct[AXIS_AILERON_R] = (float)(outAileronR - pilotAileronR);
    stabDebug.trimCorrPct[AXIS_ELEVATOR] = (float)(outElevator - pilotElevator);
    stabDebug.trimCorrPct[AXIS_RUDDER] = (float)(outRudder - pilotRudder);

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
    } else if (failsafeController.active() && !spinActive) {
        outRudder = clampPercent(failsafeController.rudderOverridePercent());
    }

    // (servo kanaly se zapisi az nize - Auto Trim korekce zavisi na
    // vyslednem vykonu motoru)

    // --- Throttle: selfcheck > DISARM / ztrata signalu / vyskovy strop (motor vypnut) > Zachrana (omezeni) > pilot ---
    int16_t outThrottle = pilotThrottle;
    // Ztrata spojeni (s failsafe i bez) -> motor VZDY vypnout,
    // i za cenu ztraty modelu (nesmi letet dal mezi lidi, do zastavby, nad
    // letiste). Spoleh na failsafe Matek prevodniku nefunguje (ESP32 mu
    // posila ramce dal) a DShot/PWM ESC na GP4 vlastni failsafe nema vubec.
    if (!linkOk) outThrottle = -100;
    // Zachrana (CH8, spojeni funguje - pilot ji muze kdykoli ukoncit):
    // dokud se model srovnava, motor vypnuty (volnobeh jako pri vybirani
    // vyvrtky, nezrychlovat ve strmhlavem letu). Po srovnani plyn pilota,
    // nejvys rescue_throttle. Modul plyn nikdy neprida, jen omezi.
    bool rescueMotorOn = false;
    if (emergency) {
        if (!rescueWasActive) {
            rescueMotorAllowed = false;
            rescueLevelCalm = false;
        }
        float rollDev = fabsf(ahrsState.rollDeg - s.cal.refRollDeg);
        float pitchDev = fabsf(ahrsState.pitchDeg - (s.cal.refPitchDeg + s.rescuePitchDeg));
        float maxRate = fmaxf(fabsf(ahrsState.rollRateDps),
                        fmaxf(fabsf(ahrsState.pitchRateDps), fabsf(ahrsState.yawRateDps)));
        bool upset = rollDev > RESCUE_UPSET_ROLL_DEG || maxRate > RESCUE_UPSET_RATE_DPS
                  || fabsf(ahrsState.pitchDeg - s.cal.refPitchDeg) > s.pitchLimitDeg || !imuOk;
        bool level = rollDev < RESCUE_LEVEL_ROLL_DEG && pitchDev < RESCUE_LEVEL_PITCH_DEG
                  && maxRate < RESCUE_LEVEL_RATE_DPS;
        if (upset) {
            rescueMotorAllowed = false;
            rescueLevelCalm = false;
        } else if (!rescueMotorAllowed) {
            if (!level) {
                rescueLevelCalm = false;
            } else if (!rescueLevelCalm) {
                rescueLevelCalm = true;
                rescueLevelSinceMs = nowMs;
            } else if (nowMs - rescueLevelSinceMs >= RESCUE_LEVEL_HOLD_MS) {
                rescueMotorAllowed = true;
            }
        }
        rescueMotorOn = rescueMotorAllowed && s.rescueThrottleMaxPct > 0.0f;
        if (!rescueMotorOn) {
            outThrottle = -100;
        } else {
            int16_t cap = enginePercentToStickPercent(s.rescueThrottleMaxPct);
            if (outThrottle > cap) outThrottle = cap;
        }
    }
    rescueWasActive = emergency;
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

    // --- Auto Trim: korekce kanalu ve vsech rezimech (autotrim.h) ---
    // Podle skutecneho vykonu motoru na vystupu: pri vypnutem motoru
    // (ztrata signalu, Zachrana pri srovnavani, DISARM) bod bez motoru.
    // Test serv ji nepouziva (ukazuje presne zadane hodnoty).
    const float trimEnginePct = stickPercentToEnginePercent(clampPercent(outThrottle));
    for (uint8_t a = 0; a < AXIS_COUNT; a++) {
        stabDebug.trimAppliedPct[a] = servoTest.active ? 0.0f : autoTrimPct(s, a, trimEnginePct);
    }
    chOut[s.map.aileronL - 1] = clampToEndpoint(clampPercent(lroundf(outAileronL + stabDebug.trimAppliedPct[AXIS_AILERON_L])), s, AXIS_AILERON_L);
    chOut[s.map.aileronR - 1] = clampToEndpoint(clampPercent(lroundf(outAileronR + stabDebug.trimAppliedPct[AXIS_AILERON_R])), s, AXIS_AILERON_R);
    chOut[s.map.elevator - 1] = clampToEndpoint(clampPercent(lroundf(outElevator + stabDebug.trimAppliedPct[AXIS_ELEVATOR])), s, AXIS_ELEVATOR);
    chOut[s.map.rudder - 1]   = clampToEndpoint(clampPercent(lroundf(outRudder + stabDebug.trimAppliedPct[AXIS_RUDDER])), s, AXIS_RUDDER);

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
    stabDebug.rollPitchActive = stabOn;
    // Monitor (web UI): co stabilizace prave dela
    stabDebug.active = stabOn;
    stabDebug.kRoll = kRoll;
    stabDebug.kPitch = kPitch;
    stabDebug.kYaw = kYaw;
    stabDebug.rudCorrPct = rudderApplied;
    stabDebug.rollTargetDeg = rollTargetDeg;
    stabDebug.hdgHold = hdgHold;
    stabDebug.hdgErrDeg = hdgErr;
    stabDebug.rescueMotorOn = rescueMotorOn;
    stabDebug.spinRecovery = spinActive;
    stabDebug.launchFactor = launch;
}
