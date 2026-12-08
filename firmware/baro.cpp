#include "baro.h"
#include "ms5611.h"
#include <Arduino.h>
#include <math.h>

AltitudeTracker altitudeTracker;

bool AltitudeTracker::begin() {
    _sensorOk = ms5611.begin();
    if (_sensorOk) {
        _lastRateCalcMs = millis();
        _autoZeroPending = true; // nulová reference se nastaví na první čerstvé čtení níže
    }
    return _sensorOk;
}

void AltitudeTracker::setZeroReference(float zeroPressurePa) {
    _zeroPressurePa = zeroPressurePa;
    _autoZeroPending = false; // explicitní nastavení (selfcheck/web UI/ARM) má přednost před auto-zero
    _filteredPressurePa = zeroPressurePa; // vyhne se krátkému přechodovému skoku výšky, viz update()
    // Výška skočí na 0 - o stejný kus posunout i výchozí bod pro stoupání,
    // jinak by stoupavá rychlost na chvíli ukázala falešný pád/stoupání.
    _lastAltitudeForRate -= _altitudeM;
    _altitudeM = 0.0f;
}

void AltitudeTracker::zeroNow() {
    if (!_sensorOk) return;
    setZeroReference(_filterInit ? _filteredPressurePa : _lastPressurePa);
}

bool AltitudeTracker::update(uint32_t nowMs) {
    if (!_sensorOk) return false;

    bool fresh = ms5611.update(micros());
    if (!fresh) return false;

    float pressurePa = ms5611.pressurePa();
    if (isnan(pressurePa) || pressurePa <= 0) return false;
    _lastPressurePa = pressurePa;

    if (_autoZeroPending) {
        _zeroPressurePa = pressurePa;
        _autoZeroPending = false;
    }

    // Nízkoprůchodový filtr na syrový tlak - jednotlivé vzorky z MS5611
    // (~50Hz, sdíleno I2C sběrnicí blízko motoru/serv) mívají občasné
    // odlehlé hodnoty (šum/EMI), které by se jinak přímo promítly do
    // zobrazené výšky a hlavně do stoupavé rychlosti (viz níže). Filtr
    // běží vždy na SUROVÉM tlaku, ne na už vypočtené výšce.
    if (!_filterInit) {
        _filteredPressurePa = pressurePa;
        _filterInit = true;
    } else {
        _filteredPressurePa = _filteredPressurePa * 0.8f + pressurePa * 0.2f;
    }

    // stejná barometrická aproximace jako dřív (BMP280 verze) - vůči
    // vlastní nulové referenci, ne hladině moře
    _altitudeM = 44330.0f * (1.0f - powf(_filteredPressurePa / _zeroPressurePa, 1.0f / 5.255f));

    uint32_t dtMs = nowMs - _lastRateCalcMs;
    if (dtMs >= 500) { // delší okno než dřív (200ms) - vůči už filtrované výšce dál potlačí zbytkový šum
        float dAlt = _altitudeM - _lastAltitudeForRate;
        float newRate = dAlt / (dtMs / 1000.0f);
        _climbRateMs = _climbRateMs * 0.8f + newRate * 0.2f;
        _lastAltitudeForRate = _altitudeM;
        _lastRateCalcMs = nowMs;
    }
    return true;
}
