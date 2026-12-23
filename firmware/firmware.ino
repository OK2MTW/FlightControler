// ---------------------------------------------------------------------
// Letecký stabilizátor - ESP32-C3 Super Mini + GY-86
// Viz docs/ (pinout.md, functional-spec.md, algorithm.md, parameters.md)
//
// Architektura: dva FreeRTOS tasky na jediném jádru ESP32-C3.
//  - rtTask (vyšší priorita, 500 Hz): vstup CRSF/SBUS, úprava kanálů,
//    GY-86 (MPU-6050+HMC5883L+MS5611), AHRS, stabilizace, failsafe,
//    výškový strop, selfcheck. NIKDY neblokuje (žádné dlouhé delay(),
//    neblokující I2C i mutexy). Hlídána task watchdogem.
//  - webTask (nízká priorita): WiFi AP + konfigurační web UI.
// ---------------------------------------------------------------------
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <string.h>

#include "config.h"
#include "settings.h"
#include "shared_state.h"
#include "crsf.h"
#include "sbus.h"
#include "i2c_bus.h"
#include "mpu6050.h"
#include "hmc5883l.h"
#include "baro.h"
#include "ahrs.h"
#include "stabilizer.h"
#include "flight_phase.h"
#include "failsafe.h"
#include "landing.h"
#include "altitude_limit.h"
#include "selfcheck.h"
#include "gimbal_cal.h"
#include "arming.h"
#include "autotrim.h"
#include "accel_cal.h"
#include "mag_cal.h"
#include "telemetry.h"
#include "webui.h"
#include "status_led.h"
#include "dshot_esc.h"
#include "pwm_servo.h"
#include "battery.h"
#include "matek_bridge.h"
#include "matek_ident.h"

static HardwareSerial &SerialRx = Serial0;   // vstup od přijímače, GPIO20/21 (CRSF nebo SBUS)
static HardwareSerial SerialPwm(1);          // UART_PWM, GPIO2/3 (UART1), vždy CRSF

static Settings g_settings;
static CrsfParser elrsParser;
static CrsfParser matekTelemetryParser; // telemetrie prichazejici OD Matek prevodniku (napr. GPS)
static SbusParser sbusParser;
static CrsfRateTracker rateTracker;
static uint16_t chIn[CRSF_NUM_CHANNELS];
static bool haveChannels = false;
static uint32_t lastFrameMs = 0;
static RxProtocol activeProtocol = RX_CRSF;
static uint32_t rxByteCount = 0; // diagnostika (web UI Monitor) - viz shared_state.h
// diagnostika [diag] řádku (viz krok 9c v rtTaskFunc)
static uint32_t diagMatekTxFrames = 0;
static uint32_t diagMatekRxBytes = 0;
static uint32_t diagLastPrintMs = 0;
static int16_t diagOut[5] = {0, 0, 0, 0, 0};
static uint8_t diagSysState = 0;
static float diagGyroMaxDps = 0;  // max |rate| za posledni [diag] periodu
static float diagAccDevMaxG = 0;  // max | |a| - 1 g | za posledni [diag] periodu
static uint8_t diagFlightMode = 0;
static uint32_t diagRxLinkStats = 0;
static uint32_t diagMatekRxFrames = 0;
static uint8_t diagMatekLastType = 0;

// Baterie z telemetrie Matek převodníku (CRSF 0x08 BATTERY_SENSOR, viz krok
// 5b) - druhý, nezávislý zdroj napětí vedle vlastního ADC na GP0 (battery.h).
struct MatekBattery {
    float voltageV = 0.0f;
    float currentA = 0.0f;
    uint32_t capacityMah = 0;
    uint8_t remainingPct = 0;
    uint32_t lastMs = 0;   // 0 = zatím nepřišel žádný rámec
};
static MatekBattery matekBatt;
#define MATEK_BATT_STALE_MS 5000 // starší hodnota se ve web UI nezobrazí (převodník odpojen / přestal posílat)

// CRSF 0x08 payload (big-endian): napětí u16 [0.1 V], proud u16 [0.1 A],
// spotřebovaná kapacita u24 [mAh], zbývající kapacita u8 [%].
// Úprava rámce 0x08 od Mateku podle nastavení (před zobrazením i před
// přeposláním do vysílače): bez proudového senzoru (pin Curr nezapojený)
// vynulovat proud, spotřebu i zbývající %, aby se neposílal šum. Se
// senzorem a zadanou kapacitou spočítat zbývající % z kapacity.
static void adjustMatekBattery(uint8_t *p, uint8_t len, const Settings &s) {
    if (len < 8) return;
    if (!s.matekCurrentSensor) {
        for (int i = 2; i < 8; i++) p[i] = 0;
        return;
    }
    if (s.battCapacityMah > 0) {
        uint32_t used = ((uint32_t)p[4] << 16) | ((uint32_t)p[5] << 8) | p[6];
        p[7] = used >= s.battCapacityMah ? 0 : (uint8_t)(100 - (used * 100) / s.battCapacityMah);
    }
}

static void parseMatekBattery(const uint8_t *p, uint8_t len, uint32_t nowMs) {
    if (len < 8) return;
    matekBatt.voltageV = ((p[0] << 8) | p[1]) / 10.0f;
    matekBatt.currentA = ((p[2] << 8) | p[3]) / 10.0f;
    matekBatt.capacityMah = ((uint32_t)p[4] << 16) | ((uint32_t)p[5] << 8) | p[6];
    matekBatt.remainingPct = p[7];
    matekBatt.lastMs = nowMs | 1; // |1 - nowMs==0 by jinak znamenal "nikdy"
}

static void applyAccelCalibration(ImuSample &s, const Settings &set) {
    if (!set.cal.accelValid) return;
    for (int i = 0; i < 3; i++) {
        s.accelG[i] = (s.accelG[i] - set.cal.accelOffset[i]) * set.cal.accelScale[i];
    }
}

// Odečte nulový drift gyra zjištěný v REFERENCE fázi selfcheck (viz
// selfcheck.cpp). Bez selfcheck kalibrace zůstává gyro neupravené -
// to je vědomě bezpečná strana (žádná korekce != špatná korekce).
static void applyGyroBias(ImuSample &s, const Settings &set) {
    if (!set.cal.selfcheckValid) return;
    for (int i = 0; i < 3; i++) {
        s.gyroDps[i] -= set.cal.gyroBiasDps[i];
    }
}

// (Re)inicializuje UART pro zvolený vstupní protokol a vyresetuje
// stav parseru - volá se při startu i při změně nastavení za běhu.
static void initReceiverUart(RxProtocol proto) {
    if (proto == RX_SBUS) {
        // 100000 baud, 8E2, invertovaný signál (řešeno softwarově)
        SerialRx.begin(SBUS_BAUDRATE, SERIAL_8E2, PIN_UART_ELRS_RX, PIN_UART_ELRS_TX, true);
        sbusParser.reset();
    } else {
        // TX buffer pro telemetrii (vlastní + přeposlané od Matek rámce) -
        // zápis se bez volného místa zahodí, RT smyčka nečeká (telemetry.h).
        // Jde nastavit jen před prvním begin() - při změně protokolu za
        // běhu core jen zaloguje chybu a buffer zůstane.
        SerialRx.setTxBufferSize(512);
        SerialRx.begin(CRSF_BAUDRATE, SERIAL_8N1, PIN_UART_ELRS_RX, PIN_UART_ELRS_TX);
        elrsParser.reset();
    }
    activeProtocol = proto;
    haveChannels = false;
    rxByteCount = 0; // reset diagnostiky při (re)startu UARTu, viz shared_state.h
}

static void rtTaskFunc(void *) {
    // Watchdog se registruje až těsně před hlavní smyčku (viz níže) -
    // jednorázová inicializace senzorů (I2C timeouty při chybějícím/
    // neodpovídajícím GY-86) může v nejhorším případě trvat déle než
    // RT_WATCHDOG_MS, a to není totéž jako zaseknutá stabilizace za
    // letu. Kdyby watchdog hlídal i tuhle fázi, hrozí boot-loop dřív,
    // než se vůbec rozběhne web/WiFi task.

    // Veškerá inicializace periferií probíhá v tomto tasku (vyšší priorita),
    // aby I2C/UART transakce nebyly nikdy rušeny web taskem.
    // POZN.: UART k Matek převodníku (GP2/GP3) se inicializuje až níže,
    // AŽ PO settingsLoad() - závisí na ServoOutputMode (viz níže).
    statusLedInit();
    batteryInit();

    Serial.println("[rt] start");
    i2cBusInit();
    bool imuOk = mpu6050.begin(); // dál živý stav senzoru (výpadek > IMU_LOST_MS = false)
     // nastaví i I2C bypass pro HMC5883L
    Serial.printf("[rt] mpu6050 begin: %d\n", imuOk);
    bool magOk = hmc5883l.begin();
    Serial.printf("[rt] hmc5883l begin: %d\n", magOk);
    bool baroOk = altitudeTracker.begin();
    Serial.printf("[rt] baro begin: %d\n", baroOk);

    settingsLoad(g_settings);
    Serial.println("[rt] settings loaded");
    sharedSettingsPublishApplied(g_settings);
    // Výška se po zapnutí vždy nuluje na první čtení (auto-zero, baro.cpp)
    // a znovu při každém ARM - tlak uložený selfcheckem se od FW 1.4.0
    // nepoužívá (změna počasí mezi dny = desítky metrů chyby).
    initReceiverUart(g_settings.inputProtocol);
    dshotEscApply(g_settings.dshotMode);
    dshotEscSetReversed(g_settings.dshotReversed);

    // Výstup pro serva (GP2/GP3/GP5/GP6) - buď UART k Matek převodníku
    // (výchozí), nebo přímý PWM (viz settings.h ServoOutputMode). Volba
    // se rozhoduje jen tady při startu - změna za běhu vyžaduje restart
    // (viz "2) jednorázové akce" níže), protože nejde bezpečně přepnout
    // typ periferie (UART <-> LEDC) na stejných pinech za chodu.
    if (g_settings.outputMode == OUTPUT_DIRECT_PWM) {
        pwmServoInit();
    } else {
        SerialPwm.setRxBufferSize(1024); // rezerva pro USB most (matek_bridge.h)
        SerialPwm.begin(CRSF_BAUDRATE, SERIAL_8N1, PIN_UART_PWM_RX, PIN_UART_PWM_TX);
    }
    Serial.println("[rt] receiver uart ready, entering loop");

    uint32_t lastLoopMs = 0;
    uint32_t lastMagReadMs = 0;
    uint32_t loopCount = 0;
    // vytížení RT smyčky [us] za poslední sekundu do [diag] (perioda 2000 us);
    // průchod, který sám vypisuje [diag], se nepočítá
    struct { uint32_t n = 0, sum = 0, max = 0, over = 0, ahrsSum = 0, ahrsMax = 0, stabSum = 0, stabMax = 0; } perf;
    RequestedAction pendingNeutralAction = ACTION_NONE; // Uložit/Ověřit středy, krok 6d
    uint8_t ntResult = 0, ntResultAxis = 0, ntResultSeq = 0;

    TickType_t lastWake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(RT_LOOP_PERIOD_MS);

    esp_task_wdt_add(NULL); // od teď už jsme v opakující se RT smyčce - hlídat

    for (;;) {
        uint32_t loopStartUs = micros();
        uint32_t nowMs = millis();
        float dtS = (lastLoopMs == 0) ? (1.0f / RT_LOOP_HZ) : ((nowMs - lastLoopMs) / 1000.0f);
        if (dtS <= 0.0f) dtS = 1.0f / RT_LOOP_HZ;
        lastLoopMs = nowMs;

        // ESP32-C3 nemá FPU: regulace a pomalá část filtru se do 2 ms najednou
        // nevejdou (změřeno), proto se střídají. Gyro se čte a integruje
        // každý cyklus (500 Hz), regulace a výstup na serva 250 Hz.
        const bool mixTurn = (loopCount & 1) != 0;

        // 1) neblokující převzetí případných nových nastavení z web UI
        Settings pending;
        if (sharedSettingsApplyPending(pending)) {
            RxProtocol oldProto = g_settings.inputProtocol;
            ServoOutputMode oldOutputMode = g_settings.outputMode;
            DshotMode oldDshotMode = g_settings.dshotMode;
            bool oldDshotReversed = g_settings.dshotReversed;
            // Korekce Auto Trimu mění jen RT task - převzít aktuální, smazat
            // u os se změněným kanálem / inverzí / koncovými výchylkami.
            const bool trimCleared = autoTrimCarryOver(g_settings, pending);
            g_settings = pending;
            if (trimCleared) settingsSave(g_settings);
            if (g_settings.outputMode != oldOutputMode) {
                // GP2/GP3/GP5/GP6 mění typ periferie (UART <-> LEDC PWM) -
                // nelze bezpečně přepnout za běhu, vyžaduje čistý restart.
                // Nastavení je už uložené v NVS (viz webui.cpp handlePostSettings),
                // takže po restartu naběhne rovnou ve zvoleném režimu.
                Serial.println("[rt] zmena vystupniho rezimu servo (Matek/primy PWM) - restartuji...");
                delay(100);
                ESP.restart();
            }
            if (g_settings.inputProtocol != oldProto) {
                initReceiverUart(g_settings.inputProtocol);
            }
            if (g_settings.dshotMode != oldDshotMode) {
                dshotEscApply(g_settings.dshotMode);
            }
            if (g_settings.dshotReversed != oldDshotReversed) {
                dshotEscSetReversed(g_settings.dshotReversed);
            }
            sharedSettingsPublishApplied(g_settings);
        }

        // 2) jednorázové akce vyžádané z web UI
        RequestedAction act = sharedTakeAction();
        // V ARM se kalibrace ani reset nastavení nespouští (model může
        // letět, průvodci vypínají stabilizaci). Zrušení a nulování výšky ano.
        if (armingController.armed() &&
            (act == ACTION_START_ACCEL_CAL || act == ACTION_ACCEL_CAL_CAPTURE_STEP ||
             act == ACTION_START_MAG_CAL || act == ACTION_START_GIMBAL_CAL ||
             act == ACTION_GIMBAL_CAL_NEXT_STEP || act == ACTION_FACTORY_RESET ||
             act == ACTION_NEUTRALS_SAVE || act == ACTION_NEUTRALS_CHECK ||
             act == ACTION_AUTOTRIM_CLEAR)) {
            if (act == ACTION_NEUTRALS_SAVE || act == ACTION_NEUTRALS_CHECK) {
                ntResult = NT_RES_NOT_ALLOWED;
                ntResultSeq++;
            }
            Serial.printf("[rt] akce %u odmitnuta - modul je ARM\n", (unsigned)act);
            act = ACTION_NONE;
        }
        if (act == ACTION_START_ACCEL_CAL) {
            accelCalWizard.start();
        } else if (act == ACTION_ACCEL_CAL_CAPTURE_STEP) {
            accelCalWizard.requestCapture();
        } else if (act == ACTION_ACCEL_CAL_CANCEL) {
            accelCalWizard.cancel();
        } else if (act == ACTION_START_SELFCHECK) {
            selfcheckSequence.requestManualStart();
        } else if (act == ACTION_START_MAG_CAL) {
            magCalWizard.start();
        } else if (act == ACTION_MAG_CAL_CANCEL) {
            magCalWizard.cancel();
        } else if (act == ACTION_ZERO_ALTITUDE) {
            altitudeTracker.zeroNow();
        } else if (act == ACTION_AUTOTRIM_CLEAR) {
            autoTrimClearAxes(g_settings, (uint8_t)((1u << AXIS_COUNT) - 1));
            settingsSave(g_settings);
            sharedSettingsPublishApplied(g_settings);
        } else if (act == ACTION_FACTORY_RESET) {
            bool outputModeChanged = (g_settings.outputMode != OUTPUT_CRSF_CONVERTER);
            g_settings = Settings();
            settingsClampAll(g_settings);
            settingsSave(g_settings);
            sharedSettingsPublishApplied(g_settings);
            altitudeTracker.requestAutoZero(); // ne setZeroReference() - vyhne se vychozi "hladine more" konstante
            if (outputModeChanged) {
                // stejny duvod jako u 1) vyse - GP2/GP3/GP5/GP6 mění typ periferie
                Serial.println("[rt] factory reset zmenil vystupni rezim servo - restartuji...");
                delay(100);
                ESP.restart();
            }
            initReceiverUart(g_settings.inputProtocol);
            dshotEscApply(g_settings.dshotMode);
            dshotEscSetReversed(g_settings.dshotReversed);
        } else if (act == ACTION_START_GIMBAL_CAL) {
            gimbalCalWizard.requestStart();
        } else if (act == ACTION_GIMBAL_CAL_NEXT_STEP) {
            gimbalCalWizard.requestNextStep();
        } else if (act == ACTION_GIMBAL_CAL_CANCEL) {
            gimbalCalWizard.cancel();
        } else if (act == ACTION_NEUTRALS_SAVE || act == ACTION_NEUTRALS_CHECK) {
            pendingNeutralAction = act; // provede se níže, až jsou známé kanály a signál
        }

        // 3) MPU-6050 - jedno čtení, sdílené pro AHRS (kalibrované) i cal. wizard (surové)
        ImuSample rawSample = mpu6050.read(nowMs);
        {
            // krátký výpadek I2C stabilizaci nevypíná, delší ano (řídí pilot)
            static uint32_t lastImuMs = 0;
            if (rawSample.valid) lastImuMs = nowMs;
            const bool ok = rawSample.valid || (imuOk && nowMs - lastImuMs < IMU_LOST_MS);
            if (ok != imuOk) Serial.printf("[rt] IMU %s\n", ok ? "obnovena" : "VYPADEK - ridi pilot");
            imuOk = ok;
        }
        ImuSample calibratedSample = rawSample;
        applyAccelCalibration(calibratedSample, g_settings);
        applyGyroBias(calibratedSample, g_settings);
        {
            // nová nula gyra ze selfchecku -> zapomenout dolaďovanou (attitude_filter.h)
            static float lastBias[3] = {0, 0, 0};
            if (memcmp(lastBias, g_settings.cal.gyroBiasDps, sizeof(lastBias)) != 0) {
                memcpy(lastBias, g_settings.cal.gyroBiasDps, sizeof(lastBias));
                ahrs.resetGyroBias();
            }
            // ARM a plyn (předchozí průchod) - fáze letu a detekce rozletu
            const float thrPct = haveChannels ? (float)crsfToPercent(chIn[g_settings.map.throttle - 1]) : -100.0f;
            const uint32_t t0 = micros();
            ahrs.update(calibratedSample, dtS, armingController.armed(), thrPct, nowMs, !mixTurn);
            const uint32_t us = micros() - t0;
            perf.ahrsSum += us;
            if (us > perf.ahrsMax) perf.ahrsMax = us;
        }

        bool accelCalJustFinished = false;
        if (accelCalWizard.active()) {
            accelCalWizard.update(rawSample, nowMs, g_settings, accelCalJustFinished);
            if (accelCalJustFinished) {
                settingsClampAll(g_settings);
                settingsSave(g_settings);
                sharedSettingsPublishApplied(g_settings);
            }
        }

        // 3b) HMC5883L - jen 10-20 Hz, informativní heading (viz ahrs.h)
        if (nowMs - lastMagReadMs >= (1000 / 15)) {
            lastMagReadMs = nowMs;
            MagSample magSample = hmc5883l.read();
            ahrs.updateHeading(magSample, g_settings);

            bool magCalJustFinished = false;
            if (magCalWizard.active()) {
                magCalWizard.update(magSample, nowMs, g_settings, magCalJustFinished);
                if (magCalJustFinished) {
                    settingsClampAll(g_settings);
                    settingsSave(g_settings);
                    sharedSettingsPublishApplied(g_settings);
                }
            }
        }

        // 4) MS5611 - neblokující stavový automat, vlastní ~50Hz kadence
        altitudeTracker.update(nowMs);

        // 4b) napětí baterie (GP0/ADC1_0, odporový dělič) - neblokující, viz battery.h
        batteryUpdate(g_settings);

        // 4c) USB most k Mateku (matek_bridge.h) - nahrání FW / číslo modulu z PC.
        // Jen v DISARM a s výstupem přes Matek; po dobu mostu ESP na UART
        // k Mateku nic nepíše a nečte z něj (Matek bez kanálů = failsafe).
        const char *bridgeRefuse = nullptr;
        if (g_settings.outputMode != OUTPUT_CRSF_CONVERTER) bridgeRefuse = "output not via Matek";
        else if (armingController.armed()) bridgeRefuse = "armed";
        else if (gimbalCalWizard.active()) bridgeRefuse = "gimbal calibration";
        const bool bridge = matekBridgeUpdate(Serial, SerialPwm, nowMs, bridgeRefuse);

        // 5) neblokující zpracování příchozích bajtů od přijímače (CRSF nebo SBUS)
        while (SerialRx.available()) {
            uint8_t b = (uint8_t)SerialRx.read();
            rxByteCount++; // diagnostika (web UI Monitor) - roste bez ohledu na platnost rámce
            if (activeProtocol == RX_SBUS) {
                if (sbusParser.processByte(b)) {
                    memcpy(chIn, sbusParser.channels(), sizeof(chIn));
                    haveChannels = true;
                    lastFrameMs = nowMs;
                    rateTracker.onFrame(nowMs);
                }
            } else {
                if (elrsParser.processByte(b)) {
                    if (elrsParser.type() == CRSF_FRAMETYPE_RC_CHANNELS && elrsParser.payloadLen() >= 22) {
                        crsfUnpackChannels(elrsParser.payload(), chIn);
                        haveChannels = true;
                        lastFrameMs = nowMs;
                        rateTracker.onFrame(nowMs);
                    } else if (g_settings.outputMode == OUTPUT_CRSF_CONVERTER && !bridge) {
                        // Ostatní rámce od přijímače (hlavně LINK_STATISTICS) přeposlat
                        // Matek převodníku beze změny - ten jinak vidí jen RC_CHANNELS
                        // a nemusí spojení považovat za platné (skutečný ELRS
                        // přijímač mu LINK_STATISTICS posílá vždy).
                        if (elrsParser.type() == CRSF_FRAMETYPE_LINK_STATISTICS) diagRxLinkStats++;
                        if (elrsParser.type() == CRSF_FRAMETYPE_COMMAND) matekIdentNoteRadioCommand(nowMs);
                        uint8_t fwd[CRSF_MAX_FRAME_LEN];
                        uint8_t fwdLen = crsfBuildFrame(fwd, CRSF_ADDR_FLIGHT_CONTROLLER, elrsParser.type(),
                                                        elrsParser.payload(), elrsParser.payloadLen());
                        if (fwdLen > 0) SerialPwm.write(fwd, fwdLen);
                    }
                }
            }
        }

        // 5b) telemetrie přicházející OD Matek převodníku (např. GPS modul
        // připojený na jeho AUX UART) - přečte a přepošle k přijímači,
        // jen v CRSF režimu (SBUS je jednosměrný, není kam to poslat) A JEN
        // pokud je aktivní OUTPUT_CRSF_CONVERTER (v OUTPUT_DIRECT_PWM se
        // UART k Matek vůbec nezapojuje, GP2/GP3 slouží jako PWM výstup).
        // Čte se vždy (i v SBUS režimu), aby se nepřeteklo UART1 RX FIFO.
        // RC_CHANNELS typ se ignoruje (Matek by ho posílat neměl, jen
        // obrana proti nesmyslnému vstupu). Kombinuje se s vlastní
        // telemetrií (Attitude/BaroAltitude) v kroku 10 - každý typ
        // rámce se posílá samostatně, přijímač je jen předá dál k TX.
        while (g_settings.outputMode == OUTPUT_CRSF_CONVERTER && !bridge && SerialPwm.available()) {
            uint8_t b = (uint8_t)SerialPwm.read();
            diagMatekRxBytes++;
            if (matekTelemetryParser.processByte(b)) {
                diagMatekRxFrames++;
                diagMatekLastType = matekTelemetryParser.type();
                // rozpoznání převodníku (matek_ident.h); odpověď na vlastní PING ESP do vysílače neposílat
                const bool pingReply = matekIdentOnFrame(matekTelemetryParser.type(), matekTelemetryParser.payload(),
                                                         matekTelemetryParser.payloadLen(), nowMs);
                const uint8_t *fwdPayload = matekTelemetryParser.payload();
                uint8_t fwdLen = matekTelemetryParser.payloadLen();
                uint8_t battBuf[64]; // CRSF rámec má nejvýš 64 B
                if (matekTelemetryParser.type() == CRSF_FRAMETYPE_BATTERY_SENSOR && fwdLen <= sizeof(battBuf)) {
                    memcpy(battBuf, fwdPayload, fwdLen);
                    adjustMatekBattery(battBuf, fwdLen, g_settings);
                    fwdPayload = battBuf;
                    parseMatekBattery(fwdPayload, fwdLen, nowMs);
                }
                if (activeProtocol == RX_CRSF && !pingReply && matekTelemetryParser.type() != CRSF_FRAMETYPE_RC_CHANNELS) {
                    // typ od Matek má přednost před vlastním rámcem stejného typu (telemetry.h)
                    telemetryForward(SerialRx, matekTelemetryParser.type(), fwdPayload, fwdLen, nowMs);
                }
            }
        }

        bool linkOk = haveChannels && (nowMs - lastFrameMs) < rateTracker.failsafeTimeoutMs();
        // SBUS přijímač umí sám hlásit ztrátu spojení k vysílači (na rozdíl
        // od CRSF, kde to poznáme jen z absence rámců) - zohlednit hned.
        if (activeProtocol == RX_SBUS && sbusParser.failsafe()) linkOk = false;

        // 6) výškový strop - potřebuje běžet nezávisle na stavu RX spojení
        altitudeLimitController.update(nowMs, altitudeTracker.altitudeM(), altitudeTracker.climbRateMs(), g_settings);

        // 6b) automatické vypnutí WiFi AP (viz functional-spec.md) - poté, co
        // uplyne 5 minut od startu NEBO se zapne throttle nad 15 %, se WiFi
        // natrvalo vypne (dokud nepřijde napěťový restart), s výjimkou gesta
        // "throttle + aspoň jeden aileron kanál + elevator + rudder na
        // minimu" pro znovu-zapnutí na zemi. Latch přežívá i výpadek RX
        // spojení. Během aktivní kalibrace gimbalů (gimbalCalWizard) NEBO
        // probíhajícího OTA přenosu (webUiOtaInProgress) se WiFi vypnutí
        // úplně potlačí (ani 5min časovač, ani throttle>15%) - pilot
        // potřebuje web UI po celou dobu průvodce (throttle stick může
        // kvůli manipulaci s rudder, sdílená packa na mode-2 vysílači,
        // nechtěně vybočit), a přerušení WiFi uprostřed OTA přenosu firmware
        // by shodilo spojení a přenos selhal ("Chyba přenosu").
        {
            static bool wifiOffLatched = false;
            static uint32_t throttleHighSinceMs = 0; // 0 = throttle pod prahem
            bool suppressAutoOff = gimbalCalWizard.active() || webUiOtaInProgress() || sharedGetWifiKeepOn();
            if (!wifiOffLatched) {
                // 5 min od startu NEBO od poslední aktivity ve web UI (co je
                // později) - otevřené web UI se dotazuje na telemetrii, takže
                // při práci na zemi WiFi "pod rukama" nezmizí.
                uint32_t idleSinceMs = sharedGetLastWebActivityMs(); // 0 = od startu žádná aktivita
                // (web task může aktivitu zapsat až po přečtení nowMs - pak by
                // rozdíl podtekl na obří číslo, proto ochrana idleSinceMs > nowMs)
                bool timeExpired = !suppressAutoOff && idleSinceMs <= nowMs &&
                                   (nowMs - idleSinceMs) >= WIFI_AUTO_OFF_MS;
                // throttle musí být nad prahem souvisle WIFI_AUTO_OFF_THROTTLE_HOLD_MS
                // při platném spojení - krátký zákmit (např. hned po startu
                // přijímače) WiFi neshodí
                bool throttleAbove = linkOk &&
                    crsfToPercent(chIn[g_settings.map.throttle - 1]) > WIFI_AUTO_OFF_THROTTLE_PCT;
                if (!throttleAbove) throttleHighSinceMs = 0;
                else if (throttleHighSinceMs == 0) throttleHighSinceMs = nowMs | 1;
                bool throttleHigh = !suppressAutoOff && throttleHighSinceMs != 0 &&
                    nowMs - throttleHighSinceMs >= WIFI_AUTO_OFF_THROTTLE_HOLD_MS;
                if (timeExpired || throttleHigh) {
                    Serial.printf("[rt] wifi auto-off: %s, throttle CH%u=%d%%, ch1-8:",
                                  timeExpired ? "5 min" : "throttle",
                                  (unsigned)g_settings.map.throttle,
                                  haveChannels ? crsfToPercent(chIn[g_settings.map.throttle - 1]) : 0);
                    for (int i = 0; i < 8; i++) Serial.printf(" %d", haveChannels ? crsfToPercent(chIn[i]) : 0);
                    Serial.println();
                    wifiOffLatched = true;
                    sharedSetWifiShouldBeOff(true);
                }
            } else if (haveChannels) {
                // aileronL/aileronR nemusí být fyzicky svázané se stejnou
                // packou 1:1 (různé mixy na vysílači) - stačí, když na
                // minimu je ALESPOŇ JEDEN z nich, jinak by gesto na
                // některých vysílačích nebylo prakticky proveditelné.
                bool gesture =
                    crsfToPercent(chIn[g_settings.map.throttle - 1]) <= WIFI_GESTURE_STICK_THRESH &&
                    crsfToPercent(chIn[g_settings.map.elevator - 1]) <= WIFI_GESTURE_STICK_THRESH &&
                    crsfToPercent(chIn[g_settings.map.rudder - 1]) <= WIFI_GESTURE_STICK_THRESH &&
                    (crsfToPercent(chIn[g_settings.map.aileronL - 1]) <= WIFI_GESTURE_STICK_THRESH ||
                     crsfToPercent(chIn[g_settings.map.aileronR - 1]) <= WIFI_GESTURE_STICK_THRESH);
                if (gesture) {
                    wifiOffLatched = false;
                    sharedSetWifiShouldBeOff(false);
                }
            }
        }

        // 6c) ARM / DISARM (arming.h) - i bez kanálů (pak DISARM / drží stav)
        {
            ArmInputs ai;
            ai.linkOk = linkOk;
            ai.imuOk = imuOk;
            ai.switchHigh = haveChannels && crsfToPercent(chIn[g_settings.map.chArm - 1]) > 50;
            ai.throttlePercent = haveChannels ? crsfToPercent(chIn[g_settings.map.throttle - 1]) : -100;
            ai.calibrationBusy = selfcheckSequence.active() || accelCalWizard.active() ||
                                 magCalWizard.active() || gimbalCalWizard.active();
            ai.selfcheckThisBoot = selfcheckSequence.doneThisBoot();
            bool wasArmed = armingController.armed();
            armingController.update(ai, g_settings);
            if (armingController.armed() != wasArmed) {
                Serial.printf("[rt] %s\n", armingController.armed() ? "ARM" : "DISARM");
                if (armingController.armed()) {
                    // výška relativně k místu ARM (při každém ARM, i opakovaném)
                    altitudeTracker.zeroNow();
                } else if (autoTrim.takeDirty()) {
                    // korekce Auto Trimu do flash až po DISARM (ne za letu)
                    settingsSave(g_settings);
                    Serial.println("[rt] auto trim ulozen");
                }
            }
        }

        // 6d) Uložit / Ověřit středy (web UI) - jen DISARM (odfiltrováno výše),
        // signál OK, plyn na minimu, neběží průvodce ani selfcheck
        if (pendingNeutralAction != ACTION_NONE) {
            const bool save = (pendingNeutralAction == ACTION_NEUTRALS_SAVE);
            pendingNeutralAction = ACTION_NONE;
            const bool busy = selfcheckSequence.active() || accelCalWizard.active() ||
                              magCalWizard.active() || gimbalCalWizard.active();
            uint8_t axis = 0;
            if (!linkOk || busy || crsfToPercent(chIn[g_settings.map.throttle - 1]) > -95) {
                ntResult = NT_RES_NOT_ALLOWED;
            } else if (save) {
                ntResult = neutralsSave(chIn, g_settings, axis);
                if (ntResult == NT_RES_SAVED) {
                    settingsClampAll(g_settings);
                    settingsSave(g_settings);
                    sharedSettingsPublishApplied(g_settings);
                }
            } else {
                ntResult = neutralsCheck(chIn, g_settings, axis);
                bool ok = (ntResult == NT_RES_VERIFIED);
                if (g_settings.cal.neutralsVerified != ok) {
                    g_settings.cal.neutralsVerified = ok;
                    settingsSaveCalibration(g_settings);
                    sharedSettingsPublishApplied(g_settings);
                }
            }
            ntResultAxis = axis;
            ntResultSeq++;
            Serial.printf("[rt] stredy %s: vysledek %u osa %u\n", save ? "ulozit" : "overit",
                          (unsigned)ntResult, (unsigned)axis);
        }

        static SystemState sysState = SYS_NORMAL; // platí i v cyklu bez regulace
        static uint8_t flightMode = 0;

        if (haveChannels) {
            int16_t throttlePercent = crsfToPercent(chIn[g_settings.map.throttle - 1]);

            // 7) selfcheck sekvence (jen vyrovnani nulovych referenci -
            // roll/pitch, gyro bias, nulova vyska; NEobsahuje kalibraci
            // koncovych vychylek gimbalu, viz gimbal_cal.h/krok 7b nize).
            // Od FW 1.4.0 jen z web UI.
            bool scChanged = false;
            selfcheckSequence.update(nowMs, throttlePercent,
                                      chIn, armingController.armed(),
                                      ahrs.state(), rawSample.gyroDps, altitudeTracker.lastPressurePa(),
                                      g_settings, scChanged);
            if (scChanged) {
                settingsClampAll(g_settings);
                altitudeTracker.setZeroReference(g_settings.cal.baroZeroPressurePa);
                settingsSave(g_settings);
                sharedSettingsPublishApplied(g_settings);
            }

            // 7b) kalibrace koncových výchylek gimbalů (web UI průvodce,
            // nezávislá na selfcheck/CH9 - viz gimbal_cal.h)
            bool gcChanged = false;
            gimbalCalWizard.update(chIn, g_settings.map, throttlePercent, g_settings, gcChanged);
            if (gcChanged) {
                settingsClampAll(g_settings);
                settingsSave(g_settings);
                sharedSettingsPublishApplied(g_settings);
            }

            // 8) hlavní mixer (každý druhý cyklus)
            if (mixTurn) {
            static uint32_t lastMixMs = 0;
            const float mixDtS = lastMixMs && nowMs != lastMixMs ? (nowMs - lastMixMs) / 1000.0f : 2.0f / RT_LOOP_HZ;
            lastMixMs = nowMs;
            uint16_t chOut[CRSF_NUM_CHANNELS];
            const bool imuValid = imuOk;
            {
                FlightPhaseInputs fp;
                fp.armed = armingController.armed();
                fp.enginePct = linkOk ? stickPercentToEnginePercent(throttlePercent) : 0.0f;
                fp.baroOk = altitudeTracker.valid();
                fp.altitudeM = altitudeTracker.altitudeM();
                flightPhase.update(nowMs, fp, ahrs.state());
            }
            const uint32_t stabT0 = micros();
            stabilizerCompute(nowMs, mixDtS, chIn, chOut, g_settings, ahrs.state(), linkOk, imuValid,
                              armingController.armed(), sysState, flightMode);
            {
                const uint32_t us = micros() - stabT0;
                perf.stabSum += us;
                if (us > perf.stabMax) perf.stabMax = us;
            }

            // 8a) Auto Trim (CH9, autotrim.h) - z korekci tohoto cyklu; nove
            // korekce plati od pristiho cyklu, do flash az po DISARM (6c)
            {
                AutoTrimInputs at;
                at.switchHigh = crsfToPercent(chIn[g_settings.map.chAutotrim - 1]) > 50;
                at.armed = armingController.armed();
                at.linkOk = linkOk;
                at.rescue = linkOk && crsfToPercent(chIn[g_settings.map.chEmergency - 1]) > 50;
                at.altLimitActive = altitudeLimitController.aggressiveActive();
                at.imuOk = imuValid;
                at.calOk = g_settings.cal.accelValid && g_settings.cal.selfcheckValid && g_settings.cal.neutralsVerified;
                at.baroOk = altitudeTracker.valid();
                at.altitudeM = altitudeTracker.altitudeM();
                at.sticksCentered = autoTrimSticksCentered(chIn, g_settings);
                at.enginePct = stickPercentToEnginePercent(throttlePercent);
                at.ahrs = ahrs.state();
                for (int i = 0; i < AXIS_COUNT; i++) at.corrPct[i] = stabDebug.trimCorrPct[i];
                bool atChanged = false;
                autoTrim.update(nowMs, at, g_settings, atChanged);
                if (atChanged) sharedSettingsPublishApplied(g_settings);
            }

            // 8b) detekce dosednuti pri ztrate signalu (landing.h) - stinovy
            // rezim: jen hlasi, stabilizer.cpp ji pouzije az s LAND_DETECT_ACT
            {
                LandingInputs li;
                li.linkOk = linkOk;
                li.imuOk = imuValid && rawSample.valid;
                li.accelG = calibratedSample.accelG;
                li.rollRateDps = ahrs.state().rollRateDps;
                li.pitchRateDps = ahrs.state().pitchRateDps;
                li.yawRateDps = ahrs.state().yawRateDps;
                li.rollDeg = ahrs.state().rollDeg;
                li.pitchDeg = ahrs.state().pitchDeg;
                li.baroOk = altitudeTracker.valid();
                li.altitudeM = altitudeTracker.altitudeM();
                li.climbRateMs = altitudeTracker.climbRateMs();
                li.rollErrDeg = stabDebug.rollErrDeg;
                li.pitchErrDeg = stabDebug.pitchErrDeg;
                li.rollCorrPct = stabDebug.rollCorrPct;
                li.pitchCorrPct = stabDebug.pitchCorrPct;
                li.stabActive = stabDebug.rollPitchActive;
                li.rollCorrUsed = g_settings.hasAilerons;
                li.failsafeActive = failsafeController.active();
                li.failsafeRudderPct = failsafeController.rudderOverridePercent();
                landingDetector.update(nowMs, li);

                // podklady pro nastaveni prahu (landing.h) - max. za 1 s do [diag]
                float r = fmaxf(fabsf(li.rollRateDps), fmaxf(fabsf(li.pitchRateDps), fabsf(li.yawRateDps)));
                if (r > diagGyroMaxDps) diagGyroMaxDps = r;
                const float *a = calibratedSample.accelG;
                float accDev = fabsf(sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) - 1.0f);
                if (accDev > diagAccDevMaxG) diagAccDevMaxG = accDev;
            }

            // 9) odeslání upravených kanálů na servo výstup - buď CRSF
            // rámec na Matek převodník, nebo přímé PWM ze 4 GPIO (viz
            // settings.h ServoOutputMode). Během aktivní kalibrace
            // koncových výchylek gimbalů se NEODESÍLÁ vůbec nic (ani na
            // servo výstup, ani na ESC) - pilot může mít throttle jinde
            // než -100 kvůli manipulaci s gimbaly (rudder sdílí packu s
            // throttle na mode-2 vysílači), nechceme riskovat roztočení
            // motoru (viz gimbal_cal.h).
            if (!gimbalCalWizard.active()) {
                if (g_settings.outputMode == OUTPUT_CRSF_CONVERTER) {
                    if (!bridge) { // USB most: Matek dostává jen data z PC
                        uint8_t payload[22];
                        crsfPackChannels(chOut, payload);
                        uint8_t frame[CRSF_MAX_FRAME_LEN];
                        uint8_t frameLen = crsfBuildFrame(frame, CRSF_ADDR_FLIGHT_CONTROLLER, CRSF_FRAMETYPE_RC_CHANNELS, payload, 22);
                        if (frameLen > 0) {
                            SerialPwm.write(frame, frameLen);
                            diagMatekTxFrames++;
                        }
                        // občasný PING pro rozpoznání převodníku (matek_ident.h)
                        frameLen = matekIdentPoll(nowMs, frame, sizeof(frame));
                        if (frameLen > 0) SerialPwm.write(frame, frameLen);
                    }
                } else { // OUTPUT_DIRECT_PWM
                    pwmServoWrite(AXIS_AILERON_L, crsfToPercent(chOut[g_settings.map.aileronL - 1]));
                    pwmServoWrite(AXIS_AILERON_R, crsfToPercent(chOut[g_settings.map.aileronR - 1]));
                    pwmServoWrite(AXIS_ELEVATOR,  crsfToPercent(chOut[g_settings.map.elevator - 1]));
                    pwmServoWrite(AXIS_RUDDER,    crsfToPercent(chOut[g_settings.map.rudder - 1]));
                }

                // 9b) ESC výstup (throttle, GP4) - NEZÁVISLÝ na volbě výše
                // (viz dshot_esc.h "plná kombinace"), stejná (už failsafe/
                // selfcheck/výškovým stropem upravená) throttle hodnota.
                dshotEscSendThrottle(crsfToPercent(chOut[g_settings.map.throttle - 1]));
            }
            diagOut[0] = crsfToPercent(chOut[g_settings.map.aileronL - 1]);
            diagOut[1] = crsfToPercent(chOut[g_settings.map.aileronR - 1]);
            diagOut[2] = crsfToPercent(chOut[g_settings.map.elevator - 1]);
            diagOut[3] = crsfToPercent(chOut[g_settings.map.rudder - 1]);
            diagOut[4] = crsfToPercent(chOut[g_settings.map.throttle - 1]);
            diagSysState = (uint8_t)sysState;
            diagFlightMode = flightMode;
            } // mixTurn
        }

        // 9c) diagnostika na USB sériovou linku 1x za sekundu - jen když je
        // připojený host (jinak by zápis do USB CDC mohl zdržet RT smyčku).
        // Bring-up/test na stole bez WiFi (ta se vypíná při throttle > 15 %).
        const bool diagNow = Serial && !bridge && nowMs - diagLastPrintMs >= 1000;
        if (diagNow) {
            const uint32_t pn = perf.n ? perf.n : 1;
            diagLastPrintMs = nowMs;
            char matekTxt[32];
            matekIdentText(matekTxt, sizeof(matekTxt));
            Serial.printf("[diag] link=%d out=%s esc=%d/%d gcal=%d sys=%d mode=%d AilL=%d AilR=%d Ele=%d Rud=%d Thr=%d matekTx=%lu matekRx=%luB/%luf(last 0x%02X) rxLinkStats=%lu wifiKeep=%d heap=%u/%u tls=%lu batt=%.2f matekBatt=%.1f(%s) telem=own%lu/fwd%lu/drop%lu/supp%lu land=%d still=%.1f proof=%u gmax=%.1f adev=%.3f arm=%d blk=%u alt=%.1f at=%u/%u trim=%.1f/%.1f/%.1f/%.1f matek=%s roll=%.1f pitch=%.1f aw=%.2f fl=%d hold=%d unc=%.0f air=%d lch=%.1f loop=%lu/%luus n=%lu over=%lu ahrs=%lu/%lu stab=%lu/%lu\n",
                          (int)linkOk, g_settings.outputMode == OUTPUT_CRSF_CONVERTER ? "crsf" : "pwm",
                          (int)g_settings.dshotMode, (int)dshotEscActive(), (int)gimbalCalWizard.active(),
                          diagSysState, diagFlightMode, diagOut[0], diagOut[1], diagOut[2], diagOut[3], diagOut[4],
                          (unsigned long)diagMatekTxFrames, (unsigned long)diagMatekRxBytes,
                          (unsigned long)diagMatekRxFrames, diagMatekLastType,
                          (unsigned long)diagRxLinkStats, (int)sharedGetWifiKeepOn(),
                          (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
                          (unsigned long)webUiTlsSessionCount(), batteryVoltage(), matekBatt.voltageV,
                          (matekBatt.lastMs != 0 && nowMs - matekBatt.lastMs < MATEK_BATT_STALE_MS) ? "ok" : "stale",
                          (unsigned long)telemetryStats().ownFrames, (unsigned long)telemetryStats().fwdFrames,
                          (unsigned long)telemetryStats().dropped, (unsigned long)telemetryStats().suppressed,
                          (int)landingDetector.landed(), landingDetector.stillMs() / 1000.0f,
                          (unsigned)landingDetector.proofMask(), diagGyroMaxDps, diagAccDevMaxG,
                          (int)armingController.armed(), (unsigned)armingController.block(),
                          altitudeTracker.altitudeM(), (unsigned)autoTrim.phase(), (unsigned)autoTrim.lastResult(),
                          stabDebug.trimAppliedPct[AXIS_AILERON_L], stabDebug.trimAppliedPct[AXIS_AILERON_R],
                          stabDebug.trimAppliedPct[AXIS_ELEVATOR], stabDebug.trimAppliedPct[AXIS_RUDDER], matekTxt,
                          ahrs.state().rollDeg, ahrs.state().pitchDeg, ahrs.state().accelWeight,
                          (int)ahrs.state().inFlight, (int)ahrs.state().dynHold,
                          ahrs.state().uncertaintyDeg, (int)flightPhase.airborne(), flightPhase.launchFactor(),
                          (unsigned long)(perf.sum / pn), (unsigned long)perf.max, (unsigned long)perf.n, (unsigned long)perf.over,
                          (unsigned long)(perf.ahrsSum / pn), (unsigned long)perf.ahrsMax,
                          (unsigned long)(perf.stabSum / pn), (unsigned long)perf.stabMax);
            perf = {};
            diagGyroMaxDps = 0;
            diagAccDevMaxG = 0;
        }

        // 10) vlastní telemetrie zpět k přijímači - jen v CRSF režimu (SBUS
        // je jednosměrný). Vše, co modul měří a má zapnuté; nekoliduje s
        // rámci od Matek (krok 5b) - viz telemetry.h.
        if (activeProtocol == RX_CRSF) {
            TelemetryInputs ti;
            ti.imuOk = imuOk;
            ti.rollDeg = ahrs.state().rollDeg;
            ti.pitchDeg = ahrs.state().pitchDeg;
            // kurz z kompasu jen jako informace a jen zkalibrovaný (jinak yaw=0)
            ti.headingValid = hmc5883l.ok() && ahrs.state().headingValid && g_settings.cal.magValid;
            ti.headingDeg = ahrs.state().headingDeg;
            ti.baroOk = altitudeTracker.valid();
            ti.altitudeM = altitudeTracker.altitudeM();
            ti.climbRateMs = altitudeTracker.climbRateMs();
            ti.baroRateHz = g_settings.baroRateHz;
            ti.battActive = batteryActive();
            ti.battVoltage = batteryVoltage();
            ti.linkOk = linkOk;
            ti.sysState = (uint8_t)sysState;
            ti.flightMode = flightMode;
            ti.armed = armingController.armed();
            ti.calReady = armingController.calibrationReady();
            ti.autotrimFm = autoTrim.fmState(nowMs);
            telemetryUpdate(SerialRx, ti, nowMs);
        }

        // 11) stavová LED (WS2812, GPIO10) - viz status_led.h pro prioritu barev.
        statusLedUpdate(nowMs, sysState, flightMode, linkOk, armingController.calibrationReady(),
                         armingController.armed(), !sharedGetWifiShouldBeOff());

        // 12) publikace telemetrie pro web UI (neblokující)
        loopCount++;
        TelemetrySnapshot snap;
        snap.rollDeg = ahrs.state().rollDeg;
        snap.pitchDeg = ahrs.state().pitchDeg;
        snap.yawRateDps = ahrs.state().yawRateDps;
        snap.headingDeg = ahrs.state().headingDeg;
        snap.headingValid = ahrs.state().headingValid;
        snap.altitudeM = altitudeTracker.altitudeM();
        snap.climbRateMs = altitudeTracker.climbRateMs();
        snap.battVoltage = batteryVoltage();
        snap.battActive = batteryActive();
        snap.matekBattValid = matekBatt.lastMs != 0 && (nowMs - matekBatt.lastMs) < MATEK_BATT_STALE_MS;
        snap.matekBattVoltage = matekBatt.voltageV;
        snap.matekBattCurrent = matekBatt.currentA;
        snap.matekBattCapacityMah = matekBatt.capacityMah;
        snap.matekBattRemainingPct = matekBatt.remainingPct;
        {
            const MatekIdent &mi = matekIdent();
            snap.matekKind = g_settings.outputMode == OUTPUT_CRSF_CONVERTER ? (uint8_t)mi.kind : 0;
            for (int i = 0; i < 3; i++) snap.matekVer[i] = mi.ver[i];
            snap.matekBl = mi.bl;
            snap.matekId = mi.id;
        }
        snap.imuOk = imuOk;
        snap.baroOk = baroOk;
        snap.magOk = hmc5883l.ok(); // false i po opakovaném selhání čtení za běhu
        snap.i2cHealthy = i2cBusHealthy();
        snap.crsfLinkOk = linkOk;
        snap.crsfFrameIntervalMs = rateTracker.avgIntervalMs();
        snap.flightMode = flightMode;
        snap.sysState = sysState;
        snap.landDetected = landingDetector.landed();
        snap.landStillMs = landingDetector.stillMs();
        snap.landProof = landingDetector.proofMask();
        snap.stabActive = stabDebug.active;
        snap.stabKRoll = stabDebug.kRoll;
        snap.stabKPitch = stabDebug.kPitch;
        snap.stabKYaw = stabDebug.kYaw;
        snap.stabCorrRoll = stabDebug.rollCorrPct;
        snap.stabCorrPitch = stabDebug.pitchCorrPct;
        snap.stabCorrRud = stabDebug.rudCorrPct;
        snap.stabRollTargetDeg = stabDebug.rollTargetDeg;
        snap.stabHdgHold = stabDebug.hdgHold;
        snap.stabHdgErrDeg = stabDebug.hdgErrDeg;
        snap.stabRescueMotorOn = stabDebug.rescueMotorOn;
        snap.autotrimPhase = (uint8_t)autoTrim.phase();
        snap.autotrimResult = (uint8_t)autoTrim.lastResult();
        snap.autotrimDetail = (uint8_t)autoTrim.lastDetail();
        snap.autotrimSeq = autoTrim.resultSeq();
        snap.autotrimPower = autoTrim.lastWasPower();
        for (int i = 0; i < AXIS_COUNT; i++) snap.trimAppliedPct[i] = stabDebug.trimAppliedPct[i];
        snap.loopCount = loopCount;
        snap.lastLoopDurationUs = micros() - loopStartUs;
        snap.selfcheckPhase = (uint8_t)selfcheckSequence.phase();
        snap.accelCalState = (uint8_t)accelCalWizard.state();
        snap.accelCalStep = accelCalWizard.currentStep();
        snap.accelCalErr = (uint8_t)accelCalWizard.lastError();
        snap.accelCalNeedAxis = accelCalWizard.needAxis();
        snap.accelCalNeedSign = accelCalWizard.needSign();
        snap.accelCalUsedMask = accelCalWizard.usedMask();
        for (int i = 0; i < 3; i++) {
            snap.accelRawG[i] = rawSample.accelG[i];
            snap.accelCalResOffset[i] = accelCalWizard.resultOffset()[i];
            snap.accelCalResScale[i] = accelCalWizard.resultScale()[i];
        }
        snap.selfcheckValid = g_settings.cal.selfcheckValid;
        snap.selfcheckErr = (uint8_t)selfcheckSequence.lastError();
        snap.selfcheckErrAxis = selfcheckSequence.errorAxis();
        snap.armed = armingController.armed();
        snap.armBlock = (uint8_t)armingController.block();
        snap.calReady = armingController.calibrationReady();
        snap.neutralsVerified = g_settings.cal.neutralsVerified;
        snap.accelValid = g_settings.cal.accelValid;
        snap.magCalState = (uint8_t)magCalWizard.state();
        snap.magCalRemainingMs = magCalWizard.remainingMs(nowMs);
        snap.magValid = g_settings.cal.magValid;
        snap.gimbalCalState = (uint8_t)gimbalCalWizard.state();
        snap.gimbalCalStep = gimbalCalWizard.currentStep();
        snap.gimbalCalMinPercent = crsfToPercent(gimbalCalWizard.currentMinRaw());
        snap.gimbalCalMaxPercent = crsfToPercent(gimbalCalWizard.currentMaxRaw());
        snap.gimbalCalCurPercent = crsfToPercent(gimbalCalWizard.currentRaw());
        snap.gimbalCalErr = (uint8_t)gimbalCalWizard.lastError();
        snap.ntResult = ntResult;
        snap.ntResultAxis = ntResultAxis;
        snap.ntResultSeq = ntResultSeq;
        snap.haveChannels = haveChannels;
        snap.rxByteCount = rxByteCount;
        if (haveChannels) {
            for (int i = 0; i < CRSF_NUM_CHANNELS; i++) snap.channelsPercent[i] = crsfToPercent(chIn[i]);
        }
        sharedStatePublish(snap);

        esp_task_wdt_reset();
        if (!diagNow) {
            const uint32_t us = micros() - loopStartUs;
            perf.n++;
            perf.sum += us;
            if (us > perf.max) perf.max = us;
            if (us > RT_LOOP_PERIOD_MS * 1000UL) perf.over++;
        }
        vTaskDelayUntil(&lastWake, period);
    }
}

static void webTaskFunc(void *) {
    Serial.println("[web] start");
    webUiBegin();
    // rezerva zasobniku po nejnarocnejsi fazi (parsovani certifikatu v
    // httpd_ssl_start) - podklad pro pripadne zmenseni 8 kB zasobniku
    Serial.printf("[web] AP started, stack free %u B\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    bool lastWifiShouldBeOff = false;
    for (;;) {
        webUiHandle();
        bool shouldBeOff = sharedGetWifiShouldBeOff();
        if (shouldBeOff != lastWifiShouldBeOff) {
            lastWifiShouldBeOff = shouldBeOff;
            webUiSetRadioEnabled(!shouldBeOff);
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void setup() {
    // Výpisy na USB sériovou linku NESMÍ blokovat: výchozí HWCDC čeká až
    // 20x100 ms, když je kabel v PC, ale port nikdo nečte (např. hned po
    // nahrání přes esptool) - [diag] v RT smyčce pak shodil modul task
    // watchdogem (300 ms, reset reason 6). Timeout 0 = při plném bufferu se
    // výpis zahodí; větší buffer, aby se při běžném čtení nic neztrácelo.
    Serial.setTxBufferSize(4096);
    Serial.setTxTimeoutMs(0);
    Serial.begin(115200); // nativní USB CDC - jen bring-up diagnostika, CRSF/SBUS/PWM jedou na Serial0/Serial1
    delay(200); // krátká rezerva, ať se USB CDC stihne na hostu zaregistrovat pro první výpisy
    Serial.printf("[setup] booting, reset reason=%d\n", (int)esp_reset_reason());

    sharedStateInit();
    // ESP-IDF 5.x API - config struktura misto (timeout_s, panic) dvojice
    esp_task_wdt_config_t wdtConfig = {
        .timeout_ms = RT_WATCHDOG_MS,
        .idle_core_mask = 0,
        .trigger_panic = true,
    };
    // Arduino core 3.x už TWDT inicializuje sám (sdkconfig: 5 s) - init pak
    // selže s ESP_ERR_INVALID_STATE a platil by těch 5 s místo 300 ms.
    // Proto v tom případě běžící TWDT jen přenastavit.
    esp_err_t wdtErr = esp_task_wdt_init(&wdtConfig); // panic (reset) při zaseknutí RT tasku
    if (wdtErr == ESP_ERR_INVALID_STATE) wdtErr = esp_task_wdt_reconfigure(&wdtConfig);
    Serial.printf("[setup] task wdt %ums: %s\n", (unsigned)RT_WATCHDOG_MS, esp_err_to_name(wdtErr));

    xTaskCreate(rtTaskFunc, "rt_stab", 8192, nullptr, 5, nullptr);
    // web task: start AP/serveru (parsovani certifikatu ~2.7 kB zasobniku, namereno) + DNS
    xTaskCreate(webTaskFunc, "web_ui", 5120, nullptr, 1, nullptr);
}

void loop() {
    // Veškerá práce probíhá ve vlastních FreeRTOS taskách výše (stavová
    // LED viz status_led.h/.cpp, volaná z rtTaskFunc).
    vTaskDelay(pdMS_TO_TICKS(1000));
}
