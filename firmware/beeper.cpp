#include "beeper.h"
#include "dshot_esc.h"

// BLHeli beacon tón trvá ~250 ms a ESC během něj další příkazy ignoruje -
// rozestup musí být delší, jinak by se pípnutí slila/ztratila.
#define BEEP_INTERVAL_MS 400

EscBeeper beeper;

void EscBeeper::startShortBeeps(uint8_t count) {
    _beepsRemaining = count;
    _started = false; // _nextBeepMs nastaveno při prvním update()
}

void EscBeeper::update(uint32_t nowMs, bool &done) {
    done = false;
    if (_beepsRemaining == 0) return;

    if (!_started) {
        _started = true;
        _nextBeepMs = nowMs;
    }
    if ((int32_t)(nowMs - _nextBeepMs) < 0) return;

    dshotEscRequestBeacon();
    _beepsRemaining--;
    _nextBeepMs = nowMs + BEEP_INTERVAL_MS;
    if (_beepsRemaining == 0) done = true;
}
