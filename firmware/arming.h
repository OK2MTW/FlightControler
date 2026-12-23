#pragma once
#include <stdint.h>
#include "config.h"
#include "settings.h"

// ---------------------------------------------------------------------
// ARM / DISARM motoru v modulu (FW 1.3.0) - povinné pro všechny.
// Přepínač na kanálu Settings::map.chArm (výchozí CH5 = ELRS AUX1, viz
// expresslrs.org Switch Configs). Nahoře (> +50 %) = ARM, dole = DISARM.
//
// ARM jen na HRANĚ přepínače DISARM -> ARM a jen když současně platí:
//   - kalibrace akcelerometru,
//   - selfcheck (reference) + neutrály gimbalů ověřené selfcheckem,
//     při nastavení "selfcheck po každém zapnutí" i selfcheck v tomto běhu,
//   - signál OK,
//   - plyn na minimu (<= -95 %),
//   - neběží žádný průvodce kalibrace ani selfcheck.
// Přepínač nahoře už při zapnutí (nebo když hrana přišla při nesplněné
// podmínce) = zůstává DISARM, pilot musí přepnout dolů a znovu nahoru.
//
// DISARM = plyn -100 do Mateku i na GP4 (stabilizer.cpp), serva a
// stabilizace běží normálně. Ztráta signálu stav ARM drží (ve vzduchu
// má pilot po návratu signálu plyn hned); motor je bez signálu vypnutý
// i tak (stabilizer.cpp).
// ---------------------------------------------------------------------

// Proč teď nejde ARM (první nesplněná podmínka) - web UI, telemetrie.
enum ArmBlock : uint8_t {
    ARM_BLOCK_NONE        = 0, // ARM lze (nebo už je ARM)
    ARM_BLOCK_ACCEL       = 1, // chybí kalibrace akcelerometru
    ARM_BLOCK_SELFCHECK   = 2, // chybí selfcheck (reference)
    ARM_BLOCK_NEUTRALS    = 3, // chybí neutrály gimbalů / neověřil je selfcheck
    ARM_BLOCK_BOOT_SC     = 4, // nastaven selfcheck po zapnutí, v tomto běhu ještě neproběhl
    ARM_BLOCK_NO_LINK     = 5, // není signál
    ARM_BLOCK_THROTTLE    = 6, // plyn není na minimu
    ARM_BLOCK_WIZARD      = 7, // běží průvodce kalibrace / selfcheck
    ARM_BLOCK_IMU         = 9, // senzor MPU-6050 neodpovídá (od FW 1.8.0)
    ARM_BLOCK_SWITCH      = 8, // přepínač je nahoře bez platné hrany - přepnout dolů a znovu nahoru
};

struct ArmInputs {
    bool linkOk = false;
    bool imuOk = true;           // MPU-6050 dává platná data
    bool switchHigh = false;     // kanál ARM > +50 %
    int16_t throttlePercent = -100;
    bool calibrationBusy = false; // selfcheck / průvodce kalibrace
    bool selfcheckThisBoot = false;
};

class ArmingController {
public:
    void update(const ArmInputs &in, const Settings &s);

    bool armed() const { return _armed; }
    ArmBlock block() const { return _block; }
    // Kalibrace (akcelerometr, selfcheck, neutrály) je v pořádku - jinak
    // telemetrie hlásí "NO SC".
    bool calibrationReady() const { return _calReady; }

    // Kalibrační podmínky ARM (bez stavu přepínače, plynu a signálu).
    static ArmBlock calibrationBlock(const Settings &s, bool selfcheckThisBoot);

private:
    bool _armed = false;
    bool _prevSwitchHigh = true; // přepínač nahoře při zapnutí není hrana
    bool _calReady = false;
    ArmBlock _block = ARM_BLOCK_SWITCH;
};

extern ArmingController armingController;
