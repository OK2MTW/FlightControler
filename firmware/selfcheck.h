#pragma once
#include <stdint.h>
#include "config.h"
#include "settings.h"
#include "ahrs.h"
#include "beeper.h"

// ---------------------------------------------------------------------
// Selfcheck sekvence - viz docs/functional-spec.md a docs/algorithm.md.
// Spouští se CH9=+100 při throttle=-100 (motor vypnutý), model musí
// stát vodorovně a v klidu na zemi.
//   REFERENCE (5s prumerovani roll/pitch, gyro bias, nulova vyska)
//   -> 3x kratke pipnuti
//   -> ulozeni do NVS
// Kalibrace koncových výchylek gimbalů je od selfcheck ODDĚLENÁ - viz
// gimbal_cal.h (samostatný web UI průvodce, nezávislý na CH9/throttle
// timingu selfcheck).
// ---------------------------------------------------------------------
// Proč selfcheck neprošel (poslední pokus) - zobrazuje web UI.
enum SelfcheckError : uint8_t {
    SC_ERR_NONE        = 0,
    SC_ERR_THROTTLE    = 1, // plyn opustil minimum - přerušeno
    SC_ERR_NO_NEUTRALS = 2, // chybí neutrály gimbalů (projít kalibraci gimbalů)
    SC_ERR_NEUTRAL     = 3, // knipl osy errorAxis() není v neutrálu (±SELFCHECK_NEUTRAL_TOL)
    SC_ERR_ARMED       = 4, // selfcheck jen v DISARM
};

// Tolerance kontroly neutrálů (CRSF jednotky): 41 ~ 5 % plné výchylky
#define SELFCHECK_NEUTRAL_TOL 41

enum SelfcheckPhase : uint8_t {
    SC_IDLE      = 0,
    SC_REFERENCE = 1,
    SC_BEEP_SHORT = 2,
};

#define SELFCHECK_REFERENCE_MS 5000

class SelfcheckSequence {
public:
    // Volat kazdy RT cyklus. throttlePercent a ch9High jsou aktualni
    // pilotni vstupy (uz po pripadnem failsafe override neni relevantni -
    // volat jen kdyz je spojeni v poradku, viz firmware.ino).
    // Pri dokonceni (SC_BEEP_SHORT->IDLE) nastavi settingsChanged=true a
    // volajici musi settingsSave() zavolat.
    // rawGyroDps = NEKALIBROVANÉ (bez odečtení bias) gyro rychlosti z IMU -
    // pouze z nich lze v REFERENCE fázi spočítat samotný nulový drift.
    // chIn = surové kanály (kontrola neutrálů), armed = modul je ARM
    // (selfcheck jen v DISARM, viz arming.h).
    // Neprošlá kontrola neutrálů nastaví cal.neutralsVerified=false
    // (settingsChanged=true) - nejde ARM, dokud selfcheck neprojde.
    // Reference senzorů (selfcheckValid) zůstává z posledního úspěchu.
    void update(uint32_t nowMs, bool ch9High, int16_t throttlePercent,
                const uint16_t chIn[CRSF_NUM_CHANNELS], bool armed,
                const AhrsState &ahrsState, const float rawGyroDps[3], float baroPressurePa,
                Settings &settingsOut, bool &settingsChanged);

    bool active() const { return _phase != SC_IDLE; }
    SelfcheckPhase phase() const { return _phase; }
    SelfcheckError lastError() const { return _lastError; }
    uint8_t errorAxis() const { return _errAxis; }       // StabAxis pro SC_ERR_NEUTRAL
    bool doneThisBoot() const { return _doneThisBoot; } // úspěšný selfcheck od zapnutí

    // Ruční spuštění z web UI (jednorázový příznak). Stejná bezpečnostní
    // podmínka platí jako pro CH9 - throttle musí být <= -95 v okamžiku
    // zpracování, jinak se požadavek beze změny stavu jen zahodí.
    void requestManualStart() { _manualTriggerPending = true; }

    // Behem aktivni sekvence ma prednost pred normalnim throttle vystupem.
    bool throttleOverrideActive() const { return _phase != SC_IDLE; }
    int16_t throttleOverridePercent() const { return _throttleOverride; }

private:
    SelfcheckPhase _phase = SC_IDLE;
    uint32_t _phaseStartMs = 0;
    bool _prevCh9High = false;
    bool _manualTriggerPending = false;
    int16_t _throttleOverride = -100;
    SelfcheckError _lastError = SC_ERR_NONE;
    uint8_t _errAxis = 0;
    bool _doneThisBoot = false;

    // akumulace pro REFERENCE fazi
    float _accumRoll = 0, _accumPitch = 0, _accumPressure = 0;
    float _accumGyro[3] = {0, 0, 0};
    uint32_t _accumCount = 0;

    void abort();
    // Vrátí false a nastaví _lastError/_errAxis, pokud kniply nesedí s neutrály.
    bool checkNeutrals(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s);
};

extern SelfcheckSequence selfcheckSequence;
