#pragma once
#include <stdint.h>
#include "config.h"
#include "settings.h"
#include "ahrs.h"

// ---------------------------------------------------------------------
// Auto Trim (od FW 1.4.0) - viz docs/algorithm.md "Auto Trim".
//
// Pilot ve vzduchu (ARM, výška >= autotrim_min_alt, kniply puštěné)
// přepne CH9 nahoru. Modul jednorázově (nezávisle na režimu CH7):
//   1) LEVEL: kniply na neutrály, plné gainy, drží náklon na referenci
//      a sklon, který model měl při zapnutí (±10° od reference);
//   2) MEASURE: když je model klidný, průměruje korekci, kterou
//      stabilizace přidává na křidélka L, R a výškovku = chybějící trim;
//      výsledek se hned přičte ke korekci (křidélka každé servo zvlášť);
//   3) RUD_LEVEL / RUD_MEASURE: totéž pro směrovku, s drženým směrem
//      (křidélka už model srovnala s novou korekcí).
// Plyn zůstává pilotovi (modul ho nepřidává ani nedrží). Průměrný výkon
// motoru rozhodne, který bod se změří: do 5 % bez motoru (klouzání),
// jinak s motorem. Pohyb kniplem, vypnutí CH9, Záchrana, ztráta signálu,
// DISARM, výškový strop, velký náklon nebo pokles pod min. výšku běh
// přeruší; korekce se pak nemění (po dokončených křidélkách a výškovce
// zůstanou ty, směrovka ne). Do flash se zapisuje až po DISARM.
// ---------------------------------------------------------------------

enum AutoTrimPhase : uint8_t {
    AT_IDLE        = 0,
    AT_LEVEL       = 1, // srovnání (křidélka, výškovka)
    AT_MEASURE     = 2, // měření křidélek a výškovky
    AT_RUD_LEVEL   = 3, // ustálení s drženým směrem
    AT_RUD_MEASURE = 4, // měření směrovky
};

// Výsledek posledního pokusu (web UI, telemetrie FM, [diag]).
enum AutoTrimResult : uint8_t {
    AT_RES_NONE       = 0,
    AT_RES_OK         = 1,  // hotovo
    AT_RES_LIMITED    = 2,  // hotovo, ale korekce oříznutá mezí - zopakovat
    AT_RES_PARTIAL    = 3,  // křidélka a výškovka hotové, směrovka ne (viz detail)
    AT_ERR_NOT_READY  = 10, // nespustí se: DISARM, Záchrana, strop, kalibrace, kniply
    AT_ERR_ALT        = 11, // nízko pod autotrim_min_alt / chyba barometru
    AT_ERR_STICK      = 12, // pilot pohnul kniplem
    AT_ERR_SWITCH     = 13, // CH9 vypnut před koncem
    AT_ERR_ABORT      = 14, // ztráta signálu, Záchrana, DISARM, výškový strop, IMU
    AT_ERR_CALM       = 15, // model se v čase neustálil (poryvy)
    AT_ERR_UPSET      = 16, // velký náklon / rychlá rotace
    AT_ERR_THROTTLE   = 17, // změna plynu během měření
};

struct AutoTrimInputs {
    bool switchHigh = false;      // CH9 nahoře
    bool armed = false;
    bool linkOk = false;
    bool rescue = false;          // CH8 Záchrana
    bool altLimitActive = false;  // výškový strop zasahuje razantně
    bool imuOk = false;
    bool calOk = false;           // akcelerometr, selfcheck, ověřené neutrály
    bool baroOk = false;
    float altitudeM = 0.0f;
    bool sticksCentered = false;  // autoTrimSticksCentered()
    float enginePct = 0.0f;       // výkon motoru podle plynu pilota 0..100
    AhrsState ahrs;
    float corrPct[AXIS_COUNT] = {0, 0, 0, 0}; // stabDebug.trimCorrPct (výstup tohoto cyklu)
};

class AutoTrimController {
public:
    // Volat každý RT cyklus PO stabilizerCompute (korekce tohoto cyklu).
    // Při změně korekcí nastaví changed=true (volající publikuje nastavení);
    // uložit do flash až po DISARM (takeDirty()).
    void update(uint32_t nowMs, const AutoTrimInputs &in, Settings &s, bool &changed);

    bool active() const { return _phase != AT_IDLE; }
    bool rudderPhase() const { return _phase == AT_RUD_LEVEL || _phase == AT_RUD_MEASURE; }
    float pitchTargetDeg() const { return _pitchTargetDeg; } // absolutní cílový sklon za běhu
    AutoTrimPhase phase() const { return _phase; }
    AutoTrimResult lastResult() const { return _result; }
    AutoTrimResult lastDetail() const { return _detail; } // důvod u AT_RES_PARTIAL
    uint8_t resultSeq() const { return _seq; }
    bool lastWasPower() const { return _lastPower; }
    // Text pro FM: 0 nic, 1 běží, 2 hotovo, 3 částečně, 4 chyba (3 s po konci)
    uint8_t fmState(uint32_t nowMs) const;
    // Korekce změněné od posledního uložení (uložit po DISARM)
    bool takeDirty() { bool d = _dirty; _dirty = false; return d; }

private:
    AutoTrimPhase _phase = AT_IDLE;
    AutoTrimResult _result = AT_RES_NONE;
    AutoTrimResult _detail = AT_RES_NONE;
    uint8_t _seq = 0;
    bool _prevSwitch = true;   // true = po zapnutí nejdřív CH9 dolů, pak nahoru
    bool _dirty = false;
    bool _limited = false;
    bool _power = false;
    bool _lastPower = false;
    uint32_t _startMs = 0, _phaseMs = 0, _calmSinceMs = 0, _lastMs = 0, _endMs = 0;
    bool _calm = false;
    uint32_t _calmTimeMs = 0;  // nasbíraný klidný čas v měření
    float _pitchTargetDeg = 0.0f;
    float _sum[AXIS_COUNT] = {0, 0, 0, 0};
    float _engSum = 0.0f, _engMin = 0.0f, _engMax = 0.0f, _engAvg = 0.0f;
    uint32_t _n = 0;

    void setPhase(AutoTrimPhase p, uint32_t nowMs);
    void resetAccum();
    void finish(AutoTrimResult r, uint32_t nowMs);
    void fail(AutoTrimResult err, uint32_t nowMs); // po hotových křidélkách = částečně
    void applyAxis(Settings &s, uint8_t axis, float measuredPct);
};

extern AutoTrimController autoTrim;

// Korekce osy [% výchylky] pro daný výkon motoru 0..100. Bez změřeného
// bodu 0; chybí-li jeden bod, platí ten druhý pro všechen plyn; mezi
// klouzáním (0 %) a výkonem měření s motorem lineárně, nad ním beze změny.
float autoTrimPct(const Settings &s, uint8_t axis, float enginePct);

// Kniply (povinné osy) do STICK_DEADBAND od vlastních neutrálů.
bool autoTrimSticksCentered(const uint16_t chIn[CRSF_NUM_CHANNELS], const Settings &s);

// Smaže korekce vybraných os (bit = StabAxis) v obou bodech.
void autoTrimClearAxes(Settings &s, uint8_t axisMask);

// Nastavení z web UI: korekce převezme z aktuálních (oldS) - mění je jen
// RT task - a smaže je u os, kde se změnil kanál, inverze, koncové
// výchylky, neutrál nebo volba "model má ailerony". Vrací true, pokud
// něco smazala.
bool autoTrimCarryOver(const Settings &oldS, Settings &newS);
