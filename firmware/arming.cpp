#include "arming.h"

ArmingController armingController;

ArmBlock ArmingController::calibrationBlock(const Settings &s, bool selfcheckThisBoot) {
    if (!s.cal.accelValid) return ARM_BLOCK_ACCEL;
    if (!s.cal.selfcheckValid) return ARM_BLOCK_SELFCHECK;
    uint8_t req = requiredNeutralMask(s.hasAilerons);
    if ((s.cal.neutralValidMask & req) != req || !s.cal.neutralsVerified) return ARM_BLOCK_NEUTRALS;
    if (s.selfcheckEveryBoot && !selfcheckThisBoot) return ARM_BLOCK_BOOT_SC;
    return ARM_BLOCK_NONE;
}

void ArmingController::update(const ArmInputs &in, const Settings &s) {
    ArmBlock calBlock = calibrationBlock(s, in.selfcheckThisBoot);
    _calReady = (calBlock == ARM_BLOCK_NONE);

    // Bez signálu se nic nemění: ARM se drží (motor je bez signálu vypnutý
    // ve stabilizer.cpp), hrana přepínače se nevyhodnocuje.
    if (!in.linkOk) {
        _block = _armed ? ARM_BLOCK_NONE : ARM_BLOCK_NO_LINK;
        return;
    }

    const bool rising = in.switchHigh && !_prevSwitchHigh;
    _prevSwitchHigh = in.switchHigh;

    if (!in.switchHigh) _armed = false;

    // podmínky pro ARM (první nesplněná = důvod pro UI)
    ArmBlock b = in.imuOk ? calBlock : ARM_BLOCK_IMU;
    if (b == ARM_BLOCK_NONE && in.calibrationBusy) b = ARM_BLOCK_WIZARD;
    if (b == ARM_BLOCK_NONE && in.throttlePercent > -95) b = ARM_BLOCK_THROTTLE;

    if (!_armed && rising && b == ARM_BLOCK_NONE) _armed = true;

    if (_armed) _block = ARM_BLOCK_NONE;
    else if (b == ARM_BLOCK_NONE && in.switchHigh) _block = ARM_BLOCK_SWITCH; // nahoře bez platné hrany
    else _block = b;
}
