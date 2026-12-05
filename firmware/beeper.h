#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// Zvukové potvrzení selfcheck přes ESC na GP4 - DShot příkaz BEACON
// (ESC zapípá samo, motor se NEROZTOČÍ). Dřívější varianta posílala
// krátké pulzy throttle +15 % (= 57,5 % výkonu u DShot/PWM ESC), což
// motor reálně roztočilo - nebezpečné s nasazenou vrtulí.
// Throttle během selfcheck zůstává celou dobu na -100. U ESC přes Matek
// převodník nebo se standardním PWM se nepípá vůbec (PWM nemá žádný
// ekvivalent příkazu) - selfcheck pak signalizuje jen stavová LED.
// ---------------------------------------------------------------------
class EscBeeper {
public:
    void startShortBeeps(uint8_t count); // 3x pípnutí po potvrzení referenční fáze
    bool active() const { return _beepsRemaining > 0; }

    // Volat každý RT cyklus, dokud active(). Na začátku každého pípnutí
    // požádá ESC výstup o BEACON příkaz; přes 'done' signalizuje konec.
    void update(uint32_t nowMs, bool &done);

private:
    uint8_t _beepsRemaining = 0;
    uint32_t _nextBeepMs = 0;
    bool _started = false;
};

extern EscBeeper beeper;
