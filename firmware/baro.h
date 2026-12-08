#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Výška z MS5611 (GY-86) vůči nulové referenci, + filtrovaná
// klesavá/stoupavá rychlost pro výškový strop.
// Vnitřní vzorkování senzoru běží na své vlastní ~50Hz kadenci (dané
// konverzním časem MS5611, viz ms5611.h/.cpp), NEZÁVISLE na
// nastavení baroRateHz - to teď řídí jen periodu ODESÍLÁNÍ telemetrie
// (1/5/10 Hz), ne samotné měření. Viz docs/functional-spec.md.
//
// Nulová reference (od FW 1.4.0): při prvním platném čtení po begin() se
// automaticky nastaví na aktuální tlak (auto-zero - letadlo na zemi při
// zapnutí) a znovu při každém ARM (firmware.ino) a selfchecku. Tlak
// uložený selfcheckem se po zapnutí už nepoužívá - atmosférický tlak se
// mezi dny mění (1 hPa ~ 8 m), výška by po zapnutí ukazovala desítky m.
// Výška je relativní k místu ARM a může být i záporná (svah, kopec).
// setZeroReference() / zeroNow() lze volat i ručně (web UI "vynulovat
// výšku") - čistě dočasná hodnota do příštího zapnutí.
// ---------------------------------------------------------------------
class AltitudeTracker {
public:
    bool begin();

    // Volat každý RT cyklus (neblokující - MS5611 má vlastní neblokující
    // stavový automat). Vrací true, pokud v tomto volání proběhlo čerstvé
    // měření (interní kadence ~50 Hz, ne řízeno parametrem).
    bool update(uint32_t nowMs);

    // Nastaví aktuální tlak jako nulovou výškovou referenci (volá selfcheck
    // nebo ruční "vynulovat výšku" akce z web UI).
    void setZeroReference(float zeroPressurePa);
    // Nula = současný (filtrovaný) tlak - volá se při ARM.
    void zeroNow();
    // Znovu zapne auto-zero na příští čerstvé čtení (volá se např. po
    // factory reset, aby se nepoužila výchozí "hladina moře" konstanta).
    void requestAutoZero() { _autoZeroPending = true; }
    float zeroPressurePa() const { return _zeroPressurePa; }

    float altitudeM() const { return _altitudeM; }
    float climbRateMs() const { return _climbRateMs; }
    float lastPressurePa() const { return _lastPressurePa; }
    bool valid() const { return _sensorOk; }

private:
    bool _sensorOk = false;
    bool _autoZeroPending = false;
    float _zeroPressurePa = 101325.0f;
    float _lastPressurePa = 101325.0f;
    float _filteredPressurePa = 101325.0f;
    bool _filterInit = false;
    float _altitudeM = 0.0f;
    float _climbRateMs = 0.0f;
    float _lastAltitudeForRate = 0.0f;
    uint32_t _lastRateCalcMs = 0;
};

extern AltitudeTracker altitudeTracker;
