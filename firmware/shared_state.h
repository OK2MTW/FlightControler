#pragma once
#include <stdint.h>
#include "settings.h"

// ---------------------------------------------------------------------
// Veškerá výměna dat mezi RT taskem (stabilizace) a web/WiFi taskem jde
// přes tento modul. Kritická vlastnost: RT task NIKDY neblokuje na
// mutexu - používá xSemaphoreTake s timeoutem 0. Pokud se mu nepodaří
// zámek získat, prostě daný cyklus přeskočí (stará telemetrie /
// nezměněná nastavení o jeden cyklus později nejsou bezpečnostní
// problém; zablokování RT smyčky by bylo).
// ---------------------------------------------------------------------

enum SystemState : uint8_t {
    SYS_NORMAL     = 0,
    SYS_SELFCHECK  = 1,
    SYS_FAILSAFE   = 2,
    SYS_ALT_LIMIT  = 3,
    SYS_NO_LINK_STAB = 4, // ztrata signalu, zakladni stabilizace (rozsireny failsafe neaktivni)
};

struct TelemetrySnapshot {
    float rollDeg = 0, pitchDeg = 0, yawRateDps = 0;
    float headingDeg = 0;
    bool headingValid = false;
    float altitudeM = 0, climbRateMs = 0;
    float battVoltage = 0; // viz battery.h - napětí baterie z odporového děliče (GP0)
    bool battActive = false; // false = vypnuto uživatelem ve web UI
    // Baterie z telemetrie Matek převodníku (CRSF 0x08) - nezávislá na ADC výše
    bool matekBattValid = false; // false = rámec 0x08 nepřišel posledních 5 s (Matek ho posílá jen jako odpověď na rámce, bez vysílače řidčeji)
    float matekBattVoltage = 0, matekBattCurrent = 0;
    uint32_t matekBattCapacityMah = 0;
    uint8_t matekBattRemainingPct = 0;
    // převodník na výstupu (matek_ident.h): druh, verze vlastního FW, FCBL, číslo modulu
    uint8_t matekKind = 0;
    uint8_t matekVer[3] = {0, 0, 0};
    uint8_t matekBl = 0;
    uint16_t matekId = 0;
    bool imuOk = false, baroOk = false, magOk = false, i2cHealthy = true;
    bool crsfLinkOk = false;
    uint32_t crsfFrameIntervalMs = 0;
    uint8_t flightMode = 0;
    SystemState sysState = SYS_NORMAL;
    bool landDetected = false;    // detekce dosednuti pri ztrate signalu (landing.h)
    uint32_t landStillMs = 0;     // jak dlouho trva klid (kandidat na dosednuti)
    uint8_t landProof = 0;        // viz landing.h LandProof
    // Monitor stabilizace (od FW 1.3.5) - viz stabilizer.h StabilizerDebug
    bool stabActive = false;
    float stabKRoll = 1, stabKPitch = 1, stabKYaw = 1;
    float stabCorrRoll = 0, stabCorrPitch = 0, stabCorrRud = 0;
    float stabRollTargetDeg = 0;
    bool stabHdgHold = false;
    float stabHdgErrDeg = 0;
    bool stabRescueMotorOn = false;
    // Auto Trim (od FW 1.4.0) - viz autotrim.h
    uint8_t autotrimPhase = 0;    // AutoTrimPhase
    uint8_t autotrimResult = 0;   // AutoTrimResult (poslední pokus)
    uint8_t autotrimDetail = 0;   // důvod u částečného výsledku
    uint8_t autotrimSeq = 0;      // roste s každým výsledkem
    bool autotrimPower = false;   // poslední měření s motorem (jinak bez motoru)
    float trimAppliedPct[AXIS_COUNT] = {0, 0, 0, 0}; // právě přičtená korekce
    uint32_t loopCount = 0;
    uint32_t lastLoopDurationUs = 0;
    uint8_t selfcheckPhase = 0;   // viz selfcheck.h SelfcheckPhase
    uint8_t accelCalState = 0;    // viz accel_cal.h AccelCalStepState
    uint8_t accelCalStep = 0;     // počet hotových poloh 0..6
    uint8_t accelCalErr = 0;      // viz accel_cal.h AccelCalError (poslední měření / výsledek)
    int8_t accelCalNeedAxis = -1; // požadavek na polohu v kroku, viz AccelCalWizard::needAxis()
    int8_t accelCalNeedSign = 0;
    uint8_t accelCalUsedMask = 0;
    float accelRawG[3] = {0, 0, 0};        // nekalibrovaný akcelerometr (živá kontrola polohy v UI)
    float accelCalResOffset[3] = {0, 0, 0}; // poslední výsledek kalibrace (i neplatný)
    float accelCalResScale[3] = {1, 1, 1};
    bool selfcheckValid = false;
    uint8_t selfcheckErr = 0;     // viz selfcheck.h SelfcheckError (poslední pokus)
    uint8_t selfcheckErrAxis = 0; // StabAxis pro SC_ERR_NEUTRAL
    bool armed = false;           // viz arming.h
    uint8_t armBlock = 0;         // viz arming.h ArmBlock
    bool calReady = false;        // kalibrace pro ARM v pořádku (jinak telemetrie NO SC)
    bool neutralsVerified = false; // selfcheck ověřil neutrály gimbalů (settings.h)
    bool accelValid = false;
    uint8_t magCalState = 0;      // viz mag_cal.h MagCalState
    uint32_t magCalRemainingMs = 0;
    bool magValid = false;

    uint8_t gimbalCalState = 0;   // viz gimbal_cal.h GimbalCalState
    uint8_t gimbalCalStep = 0;    // 0..AXIS_COUNT-1, viz StabAxis
    int16_t gimbalCalMinPercent = 0;
    int16_t gimbalCalMaxPercent = 0;
    int16_t gimbalCalCurPercent = 0; // aktuální poloha kalibrované osy (budoucí neutrál)
    uint8_t gimbalCalErr = 0;        // viz gimbal_cal.h GimbalCalError
    uint8_t ntResult = 0;            // viz gimbal_cal.h NeutralResult (poslední tlačítko Uložit/Ověřit středy)
    uint8_t ntResultAxis = 0;        // StabAxis pro NT_RES_OFF / NT_RES_EDGE
    uint8_t ntResultSeq = 0;         // roste s každým výsledkem (UI pozná nový)

    // Živý monitor kanálů (web UI diagnostika) - surové přijaté hodnoty
    // od přijímače v procentech (-100..100), NEupravené stabilizací.
    bool haveChannels = false;
    int16_t channelsPercent[CRSF_NUM_CHANNELS] = {0};

    // Diagnostika UART vstupu (web UI) - počet syrových přijatých bajtů
    // OD ZAPNUTÍ, bez ohledu na to, jestli tvoří platný rámec. Pokud
    // roste, po drátu něco chodí (problém je protokol/baud); pokud
    // zůstává na 0, nechodí vůbec nic (problém je zapojení/napájení RX).
    uint32_t rxByteCount = 0;
};

void sharedStateInit();

// RT task: publikuje telemetrii (neblokující).
void sharedStatePublish(const TelemetrySnapshot &snap);
// Web task: přečte poslední publikovanou telemetrii (může chvíli počkat).
TelemetrySnapshot sharedStateRead();

// Web task: zapíše nastavení ke schválení a aplikaci RT taskem.
void sharedSettingsRequestUpdate(const Settings &s);
// Web task: přečte aktuálně aplikovaná nastavení (pro zobrazení ve web UI).
Settings sharedSettingsGetApplied();
// RT task: NEBLOKUJÍCÍ pokus o převzetí čekajících nastavení. Pokud jsou
// k dispozici nová, zkopíruje je do 'out' a vrátí true.
bool sharedSettingsApplyPending(Settings &out);
// RT task: po aplikaci nastavení (nebo při startu) publikuje aktuálně
// platná nastavení pro čtení web taskem (neblokující).
void sharedSettingsPublishApplied(const Settings &s);

// Jednorázové akce vyžádané z web UI (kalibrace, selfcheck, reset...)
// - jednoduché atomické flagy, žádný komplexní stav.
enum RequestedAction : uint8_t {
    ACTION_NONE = 0,
    ACTION_START_ACCEL_CAL = 1,
    ACTION_ACCEL_CAL_CAPTURE_STEP = 2,
    ACTION_FACTORY_RESET = 3,
    ACTION_ACCEL_CAL_CANCEL = 4,
    ACTION_START_SELFCHECK = 5,     // spuštění z web UI (vyžaduje throttle <= -95; od FW 1.4.0 jediný způsob)
    ACTION_START_MAG_CAL = 6,
    ACTION_MAG_CAL_CANCEL = 7,
    ACTION_ZERO_ALTITUDE = 8,       // okamžité (nepersistentní) vynulování zobrazené výšky
    ACTION_START_GIMBAL_CAL = 9,        // viz gimbal_cal.h - vyžaduje throttle <= -95
    ACTION_GIMBAL_CAL_NEXT_STEP = 10,   // potvrzení aktuálního kroku (osy) a přechod na další
    ACTION_GIMBAL_CAL_CANCEL = 11,
    ACTION_NEUTRALS_SAVE = 12,          // uložit středy (gimbal_cal.h neutralsSave)
    ACTION_NEUTRALS_CHECK = 13,         // ověřit středy (gimbal_cal.h neutralsCheck)
    ACTION_AUTOTRIM_CLEAR = 14,         // smazat korekce Auto Trimu (jen DISARM)
};
void sharedRequestAction(RequestedAction a);
RequestedAction sharedTakeAction(); // RT task - neblokující, vrátí a vynuluje pending akci

// ---------------------------------------------------------------------
// Test serv (web UI, jen na zemi) - EFEMÉRNÍ (neukládá se do NVS).
// Přepíše normální mix pro 4 servo kanály, throttle se NIKDY netýká.
// Bezpečnostní pořadí (viz stabilizer.cpp): failsafe/výškový strop na
// rudder mají i tak přednost.
// ---------------------------------------------------------------------
struct ServoTestCommand {
    bool active = false;
    int16_t aileronL = 0, aileronR = 0, elevator = 0, rudder = 0;
};
void sharedServoTestSet(const ServoTestCommand &cmd); // web task
ServoTestCommand sharedServoTestGet();                // RT task - neblokující

// ---------------------------------------------------------------------
// Automatické vypnutí WiFi (viz functional-spec.md) - RT task nastaví
// příznak "mělo by být vypnuto" (po 5 min od startu NEBO throttle > 15 %
// výkonu motoru), web task jej sleduje a WiFi rádio skutečně vypne/
// zapne. Prosté atomické bool vlajky, žádný mutex netřeba.
// ---------------------------------------------------------------------
void sharedSetWifiShouldBeOff(bool off); // RT task
bool sharedGetWifiShouldBeOff();         // web task

// "Test na zemi" (web UI) - dokud je zapnuto, automatické vypnutí WiFi se
// úplně potlačí (5 min i throttle > 15 %), aby šel testovat motor z UI.
// ZÁMĚRNĚ se neukládá do NVS - po každém zapnutí modulu je vypnuto, nehrozí
// zapomenuté WiFi za letu.
void sharedSetWifiKeepOn(bool keep);    // web task
bool sharedGetWifiKeepOn();             // RT task

// Poslední aktivita ve web UI (millis() posledního API požadavku, 0 = od
// startu žádná). 5minutový časovač automatického vypnutí WiFi se počítá
// od tohoto okamžiku (resp. od startu), ne jen od startu - dokud je web UI
// otevřené (dotazuje se na telemetrii), WiFi se po 5 min nevypne. Vypnutí
// při throttle > 15 % platí beze změny (viz firmware.ino krok 6b).
void sharedNoteWebActivity();           // web task (každý API požadavek)
uint32_t sharedGetLastWebActivityMs();  // RT task
