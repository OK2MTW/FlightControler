#pragma once
#include <stdint.h>
#include "hmc5883l.h"
#include "settings.h"

// ---------------------------------------------------------------------
// Kalibrace magnetometru rotací ve všech směrech (INAV styl) - na
// rozdíl od 6-bodové akcel. kalibrace se nečeká na diskrétní polohy,
// jen se po dobu MAG_CAL_DURATION_MS zaznamenává min/max na každé ose,
// zatímco uživatel senzorem volně otáčí (ideálně "osmičkou" ve všech
// směrech). Z toho se spočítá hard-iron offset a jednoduché per-osé
// škálování (stejný princip jako INAV - ne plný 3D ellipsoid fit).
// Kalibruje se v SUROVÝCH (fyzických) osách senzoru, před aplikací
// magRemapX/Y/Z - viz ahrs.cpp. Viz docs/functional-spec.md.
// ---------------------------------------------------------------------
#define MAG_CAL_DURATION_MS 20000

enum MagCalState : uint8_t {
    MAG_CAL_IDLE    = 0,
    MAG_CAL_RUNNING = 1,
    MAG_CAL_DONE    = 2,
};

class MagCalWizard {
public:
    void start();
    void cancel();

    // Volat každý cyklus, kdy je k dispozici nový vzorek z HMC5883L.
    // Při dokončení nastaví justFinished=true a settingsOut.cal je
    // aktualizované (nutno uložit).
    void update(const MagSample &s, uint32_t nowMs, Settings &settingsOut, bool &justFinished);

    bool active() const { return _state == MAG_CAL_RUNNING; }
    MagCalState state() const { return _state; }
    uint32_t remainingMs(uint32_t nowMs) const;

private:
    MagCalState _state = MAG_CAL_IDLE;
    uint32_t _startMs = 0;
    bool _haveSample = false;
    float _min[3] = {0, 0, 0};
    float _max[3] = {0, 0, 0};
};

extern MagCalWizard magCalWizard;
