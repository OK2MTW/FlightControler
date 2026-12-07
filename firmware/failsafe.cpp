#include "failsafe.h"

FailsafeController failsafeController;

void FailsafeController::update(bool linkOk, const Settings &s) {
    // Bez kalibrace, pri vypnuti ve web UI nebo pri platnem spojeni se
    // rozsireny failsafe (rizeny sestup) neaktivuje. Zakladni stabilizace
    // pri ztrate signalu (kniply na neutraly, plna stabilizace, motor
    // vypnut) bezi v stabilizer.cpp vzdy. Plyn tento modul neridi vubec -
    // motor je pri ztrate signalu vzdy vypnuty (stabilizer.cpp).
    if (!s.failsafeEnabled || !s.cal.selfcheckValid || linkOk) {
        _active = false;
        _pitchTargetDeg = 0.0f;
        _rudderPercent = 0;
        return;
    }
    _active = true;
    _pitchTargetDeg = s.failsafePitchTargetDeg;
    _rudderPercent = (int16_t)s.rudderFailsafePct;
}
