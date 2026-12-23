#pragma once
// ---------------------------------------------------------------------
// Rozpoznání převodníku na výstupu přes Matek (od FW 1.6.0)
//
// ESP posílá Mateku občas PING (CRSF 0x32, Command ID 0xA5, sub 0x10 -
// stejný jako fcfw.lua / tools/matekfw.py). Vlastní FW se zavaděčem FCBL
// odpoví 0x90: stav (0 aplikace / 1 zavaděč), verze, verze FCBL, typ
// zařízení ("I" FC IO, "S" CRSF-PWM Stabilizer) a číslo modulu.
// Původní FW Mateku na PING neodpovídá, ale posílá telemetrii (0x08) -
// převodník, který je slyšet a na 3 PINGy mlčí, je "původní Matek".
// Bez rámců od převodníku 3 s = nepřipojen.
// ---------------------------------------------------------------------
#include <Arduino.h>

enum MatekKind : uint8_t {
    MATEK_NONE = 0,        // žádné rámce od převodníku
    MATEK_UNKNOWN = 1,     // rámce chodí, rozpoznávání běží
    MATEK_ORIGINAL = 2,    // původní FW Mateku (na PING mlčí)
    MATEK_FCIO = 3,        // I/O modul FC IO (vlastní FW)
    MATEK_STAB = 4,        // CRSF-PWM Stabilizer (vlastní FW)
    MATEK_OWN_OTHER = 5,   // vlastní FW s FCBL, neznámý typ (starší bez typu zařízení)
    MATEK_BOOTLOADER = 6,  // zavaděč FCBL (probíhá / nedoběhlo nahrání FW)
};

struct MatekIdent {
    MatekKind kind = MATEK_NONE;
    uint8_t ver[3] = {0, 0, 0}; // verze FW (vlastní FW)
    uint8_t bl = 0;             // verze FCBL (0 = neznámá)
    uint16_t id = 0;            // číslo modulu (0 = nezapsané / neznámé)
};

// Každý rámec od převodníku (typ + payload bez CRC rámce). Vrací true,
// když je to odpověď na PING od ESP, kterou nemá smysl posílat do vysílače.
bool matekIdentOnFrame(uint8_t type, const uint8_t *payload, uint8_t len, uint32_t nowMs);

// Příkaz 0x32 od přijímače (z vysílače) pro převodník - jeho odpovědi pak
// do vysílače jdou vždy (fcfw.lua čeká na 0x90).
void matekIdentNoteRadioCommand(uint32_t nowMs);

// Má-li ESP teď poslat PING, zapíše rámec do out a vrátí jeho délku (jinak 0).
uint8_t matekIdentPoll(uint32_t nowMs, uint8_t *out, uint8_t outSize);

const MatekIdent &matekIdent();

// Krátký text pro [diag]: none, ?, orig, fcio0.4.0/bl2/id1, stab1.1.0/bl2/id3, bl2
void matekIdentText(char *buf, size_t n);
