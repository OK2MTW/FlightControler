#pragma once
#include "mpu6050.h"
#include "hmc5883l.h"
#include "settings.h"
#include "attitude_filter.h"

// ---------------------------------------------------------------------
// Odhad roll/pitch: od FW 1.7.0 attitude_filter.h (gyro ve 3D + pomalá
// oprava akcelerometrem jen bez zrychlení; do 1.6.0 komplementární filtr,
// který při hodu ukázal příď nahoru). Yaw regulace (rudder)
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
    // diagnostika filtru (attitude_filter.h)
    float accelWeight = 0.0f;  // 0..1 důvěra v akcelerometr v tomto kroku
    bool inFlight = false;     // letové zesílení (po ARM)
    bool dynHold = false;      // pauza akcelerometru po zrychlení / přidání plynu
    float uncertaintyDeg = 0.0f; // od FW 1.8.0, viz AttitudeOutputs
    float confidence = 1.0f;
    float forwardAccG = 0.0f;
    float loadG = 1.0f;
    bool still = false;
    float sinRoll = 0.0f, cosRoll = 1.0f, cosPitch = 1.0f;
};

class Ahrs {
public:
    // armed / throttlePct: fáze letu a detekce rozletu (attitude_filter.h)
    void update(const ImuSample &s, float dtS, bool armed, float throttlePct, uint32_t nowMs, bool full = true);
    // Nová nula gyra ze selfchecku - zapomenout dolaďovanou (attitude_filter)
    void resetGyroBias();
    // Volat jen když je nový vzorek z HMC5883L (10-20 Hz) - používá
    // aktuální rollDeg/pitchDeg pro tilt-kompenzaci headingu. Aplikuje
    // hard-iron/scale kalibraci (s.cal.mag*) a přemapování os
    // (s.magRemapX/Y/Z), protože orientace HMC5883L na GY-86 desce
    // typicky neodpovídá orientaci MPU-6050 - viz settings.h.
    void updateHeading(const MagSample &m, const Settings &s);
    const AhrsState &state() const { return _state; }

private:
    AhrsState _state;
    AttitudeFilter _filter;
};

extern Ahrs ahrs;
