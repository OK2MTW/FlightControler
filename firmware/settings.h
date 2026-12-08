#pragma once
#include <stdint.h>
#include <stddef.h>
#include "config.h"

// ---------------------------------------------------------------------
// Režimy letu (CH7) - viz docs/functional-spec.md
// ---------------------------------------------------------------------
// Názvy pro pilota (od FW 1.3.3), chování od FW 1.3.5 (stabilizer.cpp):
//   MODE_OFF      "Vypnuto"           telemetrie ARM MAN
//   MODE_FULL     "Vyrovnání + směr"  ARM HDG  (navíc drží směr z gyra)
//   MODE_ALT_BANK "Vyrovnání"         ARM STAB (priorita pilota, návrat,
//                                      sklon jen tlumení a meze)
//   CH8           "Záchrana"          ARM RESCUE (MODE_FULL s plnými gainy,
//                                      kniply na neutrály, motor vypnutý do
//                                      srovnání, pak do rescue_throttle)
enum FlightMode : uint8_t {
    MODE_OFF      = 0,   // Vypnuto - čistý passthrough
    MODE_FULL     = 1,   // Vyrovnání + směr (aileron+elevator+rudder)
    MODE_ALT_BANK = 2,   // Vyrovnání (aileron+elevator), rudder passthrough
};
// Jen pro zobrazení (telemetrie, LED, web UI): aktivní CH8 Záchrana.
// Mixer v ní jede automatickou stabilizaci (viz stabilizer.cpp).
#define FLIGHT_MODE_RESCUE 3
// Jen pro zobrazení: právě běží Auto Trim (CH9, autotrim.h).
#define FLIGHT_MODE_AUTOTRIM 4

// Vstupní protokol od přijímače - viz docs/functional-spec.md
enum RxProtocol : uint8_t {
    RX_CRSF = 0,  // obousměrný, s telemetrií
    RX_SBUS = 1,  // jednosměrný, bez telemetrie
};

// Výstup ESC pro throttle (CH3, GPIO4, viz config.h PIN_DSHOT_ESC) -
// nezávislý na ServoOutputMode níže (viz "plná kombinace" v
// docs/functional-spec.md). Jednosměrné (bez eRPM/zpětné telemetrie).
enum DshotMode : uint8_t {
    DSHOT_OUT_OFF = 0,
    DSHOT_OUT_300 = 1,
    DSHOT_OUT_600 = 2,
    DSHOT_OUT_PWM = 3,   // v2.3: standardní servo/ESC PWM (50Hz, 1000-2000us) místo digitálního DShotu
};

// v2.3: výstup pro 4 servo kanály (aileronL/R, elevator, rudder) - viz
// docs/functional-spec.md "Výstupní režim". Změna vyžaduje restart
// (GP2/GP3/GP5/GP6 mění typ periferie z UART na PWM, nelze bezpečně
// přepnout za běhu).
enum ServoOutputMode : uint8_t {
    OUTPUT_CRSF_CONVERTER = 0, // výchozí - CRSF rámec na UART k Matek převodníku (jako dosud)
    OUTPUT_DIRECT_PWM     = 1, // přímý PWM ze 4 GPIO, Matek převodník se pro serva nepoužívá
};

// Mapování logických funkcí na CRSF kanály (1..16, 1-indexováno)
struct ChannelMap {
    uint8_t throttle    = 3;
    uint8_t aileronL    = 1;
    uint8_t aileronR    = 6;
    uint8_t elevator    = 2;
    uint8_t rudder      = 4;
    uint8_t chMode      = 7;   // 3-poloha
    uint8_t chEmergency = 8;   // 2-poloha
    uint8_t chAutotrim  = 9;   // 2-poloha, Auto Trim (do FW 1.3.x selfcheck)
    uint8_t chArm       = 5;   // 2-poloha ARM/DISARM (ELRS AUX1 = ARM), viz arming.h
};

// Index do polí endpointMin/Max a reverse - musí odpovídat pořadí zde
enum StabAxis : uint8_t {
    AXIS_AILERON_L = 0,
    AXIS_AILERON_R = 1,
    AXIS_ELEVATOR  = 2,
    AXIS_RUDDER    = 3,
    AXIS_COUNT     = 4,
};

struct CalibrationData {
    // 6-bodová kalibrace akcelerometru: offset [g] a scale (bezrozměrné) per osa X,Y,Z
    float accelOffset[3] = {0.0f, 0.0f, 0.0f};
    float accelScale[3]  = {1.0f, 1.0f, 1.0f};
    bool  accelValid     = false;

    // Kalibrace magnetometru (rotace ve všech směrech, INAV styl):
    // hard-iron offset [Gauss] + jednoduché per-osé škálování, v syrové
    // (fyzické) ose senzoru - před aplikací magRemapX/Y/Z, viz níže.
    float magOffset[3] = {0.0f, 0.0f, 0.0f};
    float magScale[3]  = {1.0f, 1.0f, 1.0f};
    bool  magValid      = false;

    // Selfcheck: referenční orientace, nulový drift gyra a nulová výška
    float refRollDeg  = 0.0f;
    float refPitchDeg = 0.0f;
    float gyroBiasDps[3] = {0.0f, 0.0f, 0.0f};
    float baroZeroPressurePa = 101325.0f;
    bool  selfcheckValid = false;

    // Naučené koncové hodnoty (CRSF 11-bit) - index dle StabAxis
    uint16_t endpointMin[AXIS_COUNT] = {CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN, CRSF_CHANNEL_MIN};
    uint16_t endpointMax[AXIS_COUNT] = {CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX, CRSF_CHANNEL_MAX};

    // --- od CAL2 (FW 1.3.0) ---
    // Vlastní neutrál (střed s trimem) každé osy, zaznamenaný průvodcem
    // kalibrace gimbalů (gimbal_cal.h). Platnost po osách (bit = StabAxis);
    // po migraci z CAL1 jsou neutrály neplatné -> selfcheck neprojde,
    // dokud pilot neprojde průvodce znovu.
    uint16_t neutral[AXIS_COUNT] = {CRSF_CHANNEL_MID, CRSF_CHANNEL_MID, CRSF_CHANNEL_MID, CRSF_CHANNEL_MID};
    uint8_t  neutralValidMask = 0;
    // Selfcheck ověřil, že kniply v klidu sedí s neutrály (selfcheck.cpp).
    // Smaže se při nové kalibraci gimbalů nebo neprošlé kontrole neutrálů.
    // Reference senzorů (selfcheckValid) tím zůstává platná - jen nejde ARM.
    bool     neutralsVerified = false;
};

// Auto Trim (od FW 1.4.0, autotrim.h): korekce výstupu každého kanálu
// v % výchylky, přičtená ve všech režimech. Dva body podle výkonu motoru:
// bez motoru (klouzání) a s motorem (výkon měření v powerEnginePct). Bit
// masky = osa (StabAxis) má změřenou korekci. Výchozí stav = vše 0,
// neplatné (bez korekce). Platí jen pro osu s platným neutrálem.
#define AUTOTRIM_MAX_PCT 20.0f   // největší korekce osy [% výchylky]
struct AutoTrimData {
    float glidePct[AXIS_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f};
    float powerPct[AXIS_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f};
    float powerEnginePct[AXIS_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f}; // výkon motoru 0..100 při měření
    uint8_t glideMask = 0;
    uint8_t powerMask = 0;
};

// Osy, které musí mít platný neutrál (bez aileronů jen elevator + rudder).
inline uint8_t requiredNeutralMask(bool hasAilerons) {
    uint8_t m = (1u << AXIS_ELEVATOR) | (1u << AXIS_RUDDER);
    if (hasAilerons) m |= (1u << AXIS_AILERON_L) | (1u << AXIS_AILERON_R);
    return m;
}

// ---------------------------------------------------------------------
// Kompletní konfigurace - viz docs/parameters.md pro popis a rozsahy.
// Výchozí hodnoty odpovídají sloupci "Výchozí" v parameters.md.
// ---------------------------------------------------------------------
struct Settings {
    ChannelMap map;
    RxProtocol inputProtocol = RX_CRSF;
    ServoOutputMode outputMode = OUTPUT_CRSF_CONVERTER;
    DshotMode dshotMode = DSHOT_OUT_OFF;
    bool dshotReversed = false;

    // Přemapování syrových os magnetometru na logické X/Y/Z (musí
    // odpovídat orientaci akcelerometru/gyra, na GY-86 deskách bývá
    // HMC5883L pootočený vůči MPU-6050). Kódování: 1/-1=+-raw[0](X),
    // 2/-2=+-raw[1](Y), 3/-3=+-raw[2](Z). Výchozí 1,2,3 = identita,
    // ověřit/upravit dle reálného chování (viz web UI).
    int8_t magRemapX = 1;
    int8_t magRemapY = 2;
    int8_t magRemapZ = 3;

    // Gainy jsou podíl 0,1..1 (web UI 10-100 %, minimum 10 % - stabilizace
    // se vypíná režimem, ne gainem). 100 % = nejtvrdší
    // stabilizace (= nouzový režim CH8): plná výchylka při chybě 15°
    // (aileron/elevator), resp. při 50 °/s vybočení (rudder). 40 % =
    // plná výchylka při 37,5°, běžné létání. Viz stabilizer.cpp.
    float gainRudder   = 0.4f;
    float gainElevator = 0.4f;
    float gainAileron  = 0.4f;
    float kdAngle       = 0.1f;  // 100 % = plná výchylka při rotaci 250 °/s

    // Max. korekce (autorita): o kolik % výchylky smí stabilizace posunout
    // kormidlo proti kniplu pilota. 1.0 = bez omezení. Nouzový režim CH8
    // ji ignoruje (tvrdá stabilizace s plnou autoritou).
    float maxCorrection = 1.0f;

    // Model bez aileronů (rudder+elevator, časté u cvičných/kluzáků s
    // velkým V dihedry) - roll korekce se pak NEposílá na aileronL/R
    // (tam stejně není servo), ale místo toho se část podle
    // gainRollToRudder přimíchá do rudder (rudder u takových modelů
    // sám vyvolává náklon přes dihedrální efekt). Uplatní se JEN když
    // hasAilerons=false - viz stabilizer.cpp. Výchozí gainRollToRudder=0
    // (vypnuto) - beze změny chování, dokud si to uživatel nezapne.
    bool  hasAilerons     = true;
    float gainRollToRudder = 0.0f;

    bool reverse[AXIS_COUNT] = {false, false, false, false};

    FlightMode modeLow  = MODE_OFF;
    FlightMode modeMid  = MODE_FULL;
    FlightMode modeHigh = MODE_ALT_BANK;

    float maxAltitudeM = 200.0f;
    float kAlt          = 0.5f;

    float altLimitClimbThresholdMs = 5.0f;
    float altLimitTimeBudgetS      = 10.0f;
    float kpDescent                = 0.3f;
    float rudderAltLimitPct        = 60.0f;
    float altLimitHysteresisM      = 5.0f;
    bool  altLimitEnabled          = true;

    float failsafePitchTargetDeg   = -3.0f;
    float rudderFailsafePct        = 20.0f;
    bool  failsafeEnabled          = true;
    // Při ztrátě signálu se gainy zvednou aspoň na LINK_LOST_GAIN_FLOOR
    // (stabilizer.cpp), jen s platnou kalibrací akcelerometru.
    bool  linkLostGainFloor        = true;

    // Selfcheck po každém zapnutí: ARM jde až po selfchecku v tomto běhu
    // modulu (uložený selfcheck z dřívějška nestačí). Výchozí vypnuto.
    bool  selfcheckEveryBoot       = false;

    uint8_t baroRateHz = 5;  // povolené hodnoty: 1, 5, 10

    // Měření napětí baterie (GP0/ADC1_0, viz battery.h) - klasický
    // odporový dělič Vbat -> R1 -> ADC pin -> R2 -> GND. Výchozí 10k/1k
    // (poměr 11:1) pokryje až ~34 V (6S s rezervou). Hodnoty v kΩ.
    // battAdcEnabled = uživatelský vypínač (např. dělič není zapojen -
    // plovoucí ADC pin pak ukazuje nesmyslné napětí). Nezávislé na
    // výstupním režimu; napětí od Matek převodníku (CRSF 0x08) je druhý
    // zdroj zobrazovaný vedle tohoto, viz firmware.ino MatekBattery.
    bool  battAdcEnabled    = true;
    float battDividerR1kOhm = 10.0f;
    float battDividerR2kOhm = 1.0f;

    CalibrationData cal;

    // "FCS3" - verze layoutu pro NVS validaci. FCS2 (FW 1.1.0): gainy
    // přeškálované na 0..1 + maxCorrection. FCS3 (FW 1.3.0): ARM kanál,
    // bez stropu plynu ve failsafe, spodní mez gainů. Starší layout se
    // zahodí (výchozí hodnoty), kalibrace má vlastní blob a zůstane.
    static const uint32_t MAGIC = 0x46435333;
    uint32_t magic = MAGIC;

    // --- Rozšíření ZA magic (od FW 1.3.2) ---------------------------------
    // Nová pole se přidávají jen sem na konec. Starší kratší blob se stejnou
    // MAGIC se načte celý (settingsLoad) a nová pole zůstanou výchozí, takže
    // se nastavení při aktualizaci nemaže. Délka FCS3 = SETTINGS_LEN_FCS3.

    // Matek CRSF-PWM-6: je na jeho pinu Curr zapojený proudový senzor?
    // Bez něj (výchozí) modul v rámci 0x08 od Mateku vynuluje proud,
    // spotřebovanou kapacitu i zbývající % (nezapojený vstup dává šum).
    bool     matekCurrentSensor = false;
    // Kapacita baterie [mAh], 0 = nezadaná. Se senzorem proudu z ní modul
    // počítá zbývající % (100 - spotřeba/kapacita) místo hodnoty z Mateku.
    uint16_t battCapacityMah = 0;

    // --- od FW 1.3.5: pilotované režimy (Vyrovnání, Vyrovnání + směr) ---
    // Priorita pilota: korekce × k, k = 1 - |výchylka kniplu od neutrálu| / P
    // (0..1). Podíl 0,1..1 (web UI 10-100 %); při výchylce P je k = 0.
    float pilotPriority = 0.5f;
    // Plynulý návrat: po puštění kniplu se cílový náklon vrátí k vodorovné
    // poloze (reference ze selfchecku) za tuto dobu [s].
    float returnTimeS = 3.0f;
    // Mez sklonu [°] od reference: výškovka v pilotovaných režimech jen
    // tlumí a za touto mezí vrací (úhel sklonu se drží jen v Záchraně
    // a při ztrátě signálu).
    float pitchLimitDeg = 30.0f;
    // Vyrovnání + směr: největší náklon pro opravu směru [°], 0 = jen
    // směrovkou.
    float hdgMaxBankDeg = 10.0f;

    // --- od FW 1.3.6 ---
    // Záchrana (CH8): cílový sklon přídě [°] od reference. Motor je vypnutý,
    // model musí klouzat - mírně dolů, aby neztratil rychlost a vztlak.
    float rescuePitchDeg = -3.0f;

    // --- od FW 1.3.7 ---
    // Záchrana (CH8, spojení funguje): nejvyšší výkon motoru [% výkonu
    // 0..100]. Dokud se model srovnává, motor je vypnutý; po srovnání jede
    // podle plynu pilota, nejvýš do této meze. 0 = motor vypnutý celou dobu.
    // Při ztrátě signálu je motor vypnutý vždy (nezávisle na této mezi).
    float rescueThrottleMaxPct = 40.0f;

    // --- od FW 1.4.0: Auto Trim (CH9, autotrim.h) ---
    // Nejnižší výška [m] nad místem ARM, od které se Auto Trim spustí.
    float autotrimMinAltM = 30.0f;
    // Naměřené korekce. Mění je jen RT task (Auto Trim, smazání,
    // zneplatnění) - web UI je jen zobrazuje (settingsFromJson je nečte).
    AutoTrimData trim;
};

// Délka bloku nastavení FW 1.3.0-1.3.1 (konec = pole magic).
#define SETTINGS_LEN_FCS3 (offsetof(Settings, magic) + sizeof(uint32_t))

// Popisovač jednoho float parametru pro clamping a web API (jediný zdroj pravdy pro rozsahy)
struct ParamDesc {
    const char* key;
    float Settings::*member;
    float minVal;
    float maxVal;
};

extern const ParamDesc PARAM_TABLE[];
extern const size_t PARAM_TABLE_COUNT;

// Ořízne všechny rozsahem omezené hodnoty (float tabulka + baroRateHz + kanály).
// Volá se vždy po načtení z NVS i po každém zápisu z web UI.
void settingsClampAll(Settings &s);

// Nastaví jeden float parametr podle klíče (ořízne do rozsahu). Vrací true, pokud klíč existuje.
bool settingsSetByKey(Settings &s, const char* key, float value);

void settingsLoad(Settings &s);
void settingsSave(const Settings &s);
void settingsSaveCalibration(const Settings &s); // ukládá jen cal blob (volá se z selfcheck/accel-cal)
