#pragma once
#include "mpu6050.h"
#include "hmc5883l.h"
#include "settings.h"

// ---------------------------------------------------------------------
// Komplementární filtr pro odhad roll/pitch. Yaw regulace (rudder)
// nadále nepoužívá kompas (rate-damping z gyroDps[2]) - HMC5883L
// heading je jen informativní telemetrie, viz docs/algorithm.md.
//
// Konvence os (MUSÍ být ověřena na reálném HW dle mechanické montáže
// GY-86 v letadle): X = roll (podélná osa, příď), Y = pitch (osa
// křídel), Z = yaw (svisle dolů). Accel Z ~ +1g v klidu a vodorovně.
// ---------------------------------------------------------------------
struct AhrsState {
    float rollDeg = 0.0f;
    float pitchDeg = 0.0f;
    float rollRateDps = 0.0f;  // přímý přepis z gyra (D člen aileron)
    float pitchRateDps = 0.0f; // přímý přepis z gyra (D člen elevator)
    float yawRateDps = 0.0f;   // přímý přepis z gyra (rudder rate-damping)
    float headingDeg = 0.0f;   // 0-360, jen informativní (přesnost dle kalibrace kompasu)
    bool headingValid = false;
};

class Ahrs {
public:
    void update(const ImuSample &s, float dtS);
    // Volat jen když je nový vzorek z HMC5883L (10-20 Hz) - používá
    // aktuální rollDeg/pitchDeg pro tilt-kompenzaci headingu. Aplikuje
    // hard-iron/scale kalibraci (s.cal.mag*) a přemapování os
    // (s.magRemapX/Y/Z), protože orientace HMC5883L na GY-86 desce
    // typicky neodpovídá orientaci MPU-6050 - viz settings.h.
    void updateHeading(const MagSample &m, const Settings &s);
    const AhrsState &state() const { return _state; }

private:
    AhrsState _state;
    bool _initialized = false;
};

extern Ahrs ahrs;
