#include "telemetry.h"
#include "crsf.h"
#include <math.h>

#define DEG2RAD 0.017453292519943295f

static void sendFrame(HardwareSerial &port, uint8_t type, const uint8_t *payload, uint8_t len) {
    uint8_t frame[CRSF_MAX_FRAME_LEN];
    uint8_t frameLen = crsfBuildFrame(frame, CRSF_ADDR_FLIGHT_CONTROLLER, type, payload, len);
    if (frameLen > 0) port.write(frame, frameLen);
}

void telemetrySendAttitude(HardwareSerial &port, float rollDeg, float pitchDeg) {
    int16_t pitchRad = (int16_t)(pitchDeg * DEG2RAD * 10000.0f);
    int16_t rollRad  = (int16_t)(rollDeg * DEG2RAD * 10000.0f);
    int16_t yawRad = 0; // bez magnetometru nemame heading

    uint8_t payload[6];
    payload[0] = (uint8_t)(pitchRad >> 8);
    payload[1] = (uint8_t)(pitchRad & 0xFF);
    payload[2] = (uint8_t)(rollRad >> 8);
    payload[3] = (uint8_t)(rollRad & 0xFF);
    payload[4] = (uint8_t)(yawRad >> 8);
    payload[5] = (uint8_t)(yawRad & 0xFF);
    sendFrame(port, CRSF_FRAMETYPE_ATTITUDE, payload, sizeof(payload));
}

void telemetrySendBaroAltitude(HardwareSerial &port, float altitudeM, float climbRateMs) {
    // altitude: pokud se vejde do rozsahu decimetru s offsetem +10000 (tj. -1000..+2276.7m),
    // pouzij bit15=0 a jednotky 0.1m; jinak bit15=1 a jednotky primo v metrech.
    uint16_t altEncoded;
    int32_t decimeters = (int32_t)(altitudeM * 10.0f) + 10000;
    if (decimeters >= 0 && decimeters <= 0x7FFE) {
        altEncoded = (uint16_t)decimeters;
    } else {
        int32_t meters = (int32_t)altitudeM;
        if (meters < 0) meters = 0;
        if (meters > 0x7FFF) meters = 0x7FFF;
        altEncoded = 0x8000 | (uint16_t)meters;
    }

    int16_t vspeedCms = (int16_t)(climbRateMs * 100.0f);

    uint8_t payload[4];
    payload[0] = (uint8_t)(altEncoded >> 8);
    payload[1] = (uint8_t)(altEncoded & 0xFF);
    payload[2] = (uint8_t)(vspeedCms >> 8);
    payload[3] = (uint8_t)(vspeedCms & 0xFF);
    sendFrame(port, CRSF_FRAMETYPE_BARO_ALTITUDE, payload, sizeof(payload));
}
