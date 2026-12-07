#pragma once
#include <stdint.h>
#include "config.h"
#include "settings.h"

// ---------------------------------------------------------------------
// Kalibrace koncových výchylek gimbalů (web UI průvodce) - KAŽDÁ OSA
// SAMOSTATNĚ, bez časového limitu. Pořadí kroků: Aileron L, Aileron R,
// Elevator, Rudder (viz StabAxis v settings.h). Pilot v každém kroku
// vychýlí JEN příslušný gimbal do obou krajních poloh (libovolně dlouho),
// pak ve web UI potvrdí ("další osa") - tím se aktuální krok uloží
// NEZÁVISLE (samostatný zápis do NVS za každý krok) a pokračuje se na
// další osu. Na rozdíl od dřívějšího selfcheck-endpoints (viz
// docs/README-status.md) tu není žádný pevný časový limit ani riziko,
// že vychýlení jedné osy (typicky rudder, sdílející páčku s throttle na
// mode-2 vysílači) předčasně přeruší celou kalibraci.
//
// Neutrál (FW 1.3.0): pilot po vychýlení do krajů knipl PUSTÍ (střed
// s trimem) a potvrdí - hodnota v okamžiku potvrzení se uloží jako
// vlastní neutrál osy. Musí ležet uvnitř zaznamenaného rozsahu
// (GIMBAL_NEUTRAL_MARGIN od krajů), jinak se krok neuloží a průvodce
// zůstane na stejné ose (lastError).
//
// Bezpečnost: start vyžaduje throttle <= -95 (model na zemi, motor
// vypnutý) - stejná podmínka jako selfcheck/CH9. Po celou dobu aktivního
// průvodce (active()) se nic neposílá na PWM převodník ani DShot (viz
// podmínka kolem odeslání rámce ve firmware.ino) a stabilizace je vypnutá
// (viz stabilizer.cpp) - pilot může s gimbaly volně manipulovat.
// ---------------------------------------------------------------------
enum GimbalCalState : uint8_t {
    GIMBAL_CAL_IDLE       = 0,
    GIMBAL_CAL_CAPTURING  = 1,
};

enum GimbalCalError : uint8_t {
    GIMBAL_ERR_NONE    = 0,
    GIMBAL_ERR_RANGE   = 1, // malý rozsah (gimbal nebyl vychýlen do krajů)
    GIMBAL_ERR_NEUTRAL = 2, // při potvrzení nebyl knipl puštěný (neutrál u kraje)
};

#define GIMBAL_MIN_RANGE      100  // min. rozsah min..max (CRSF jednotky, ~12 %)
#define GIMBAL_NEUTRAL_MARGIN  40  // neutrál aspoň tak daleko od kraje (~5 %)

class GimbalCalWizard {
public:
    // Jednorázové příznaky z web UI - spotřebují se v následujícím update().
    void requestStart() { _startPending = true; }
    void requestNextStep() { _nextStepPending = true; }
    void cancel() { _state = GIMBAL_CAL_IDLE; _step = 0; _startPending = false; _nextStepPending = false; _lastError = GIMBAL_ERR_NONE; }

    // Volat každý RT cyklus, jen když haveChannels. Při úspěšném uložení
    // kroku (requestNextStep, dostatečný rozsah) nastaví settingsChanged=true,
    // volající musí settingsSave().
    void update(const uint16_t chIn[CRSF_NUM_CHANNELS], const ChannelMap &map,
                int16_t throttlePercent, Settings &settingsOut, bool &settingsChanged);

    bool active() const { return _state != GIMBAL_CAL_IDLE; }
    GimbalCalState state() const { return _state; }
    uint8_t currentStep() const { return _step; } // 0..AXIS_COUNT-1, viz StabAxis
    uint16_t currentMinRaw() const { return _epMin; }
    uint16_t currentMaxRaw() const { return _epMax; }
    uint16_t currentRaw() const { return _cur; }
    GimbalCalError lastError() const { return _lastError; }

private:
    GimbalCalState _state = GIMBAL_CAL_IDLE;
    uint8_t _step = 0;
    bool _startPending = false;
    bool _nextStepPending = false;
    uint16_t _epMin = CRSF_CHANNEL_MID;
    uint16_t _epMax = CRSF_CHANNEL_MID;
    uint16_t _cur = CRSF_CHANNEL_MID;
    GimbalCalError _lastError = GIMBAL_ERR_NONE;
};

extern GimbalCalWizard gimbalCalWizard;
