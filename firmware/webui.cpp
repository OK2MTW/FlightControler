#include "webui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <ArduinoJson.h>
#include "html_page.h"
#include "settings.h"
#include "shared_state.h"
#include "crsf.h"
#include <atomic>

static WebServer server(80);

static void settingsToJson(const Settings &s, JsonDocument &doc) {
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        doc[PARAM_TABLE[i].key] = s.*(PARAM_TABLE[i].member);
    }
    doc["alt_limit_enabled"] = s.altLimitEnabled;
    doc["failsafe_enabled"] = s.failsafeEnabled;
    doc["batt_adc_enabled"] = s.battAdcEnabled;
    doc["has_ailerons"] = s.hasAilerons;
    doc["baro_rate_hz"] = s.baroRateHz;
    doc["input_protocol"] = (int)s.inputProtocol;
    doc["output_mode"] = (int)s.outputMode;
    doc["dshot_mode"] = (int)s.dshotMode;
    doc["dshot_reversed"] = s.dshotReversed;
    doc["mag_remap_x"] = s.magRemapX;
    doc["mag_remap_y"] = s.magRemapY;
    doc["mag_remap_z"] = s.magRemapZ;

    doc["rev_aL"] = s.reverse[AXIS_AILERON_L];
    doc["rev_aR"] = s.reverse[AXIS_AILERON_R];
    doc["rev_el"] = s.reverse[AXIS_ELEVATOR];
    doc["rev_ru"] = s.reverse[AXIS_RUDDER];

    doc["mode_low"] = (int)s.modeLow;
    doc["mode_mid"] = (int)s.modeMid;
    doc["mode_high"] = (int)s.modeHigh;

    doc["ch_throttle"] = s.map.throttle;
    doc["ch_aileronL"] = s.map.aileronL;
    doc["ch_aileronR"] = s.map.aileronR;
    doc["ch_elevator"] = s.map.elevator;
    doc["ch_rudder"] = s.map.rudder;
    doc["ch_mode"] = s.map.chMode;
    doc["ch_emergency"] = s.map.chEmergency;
    doc["ch_selfcheck"] = s.map.chSelfcheck;

    doc["ep_min_aL"] = crsfToPercent(s.cal.endpointMin[AXIS_AILERON_L]);
    doc["ep_max_aL"] = crsfToPercent(s.cal.endpointMax[AXIS_AILERON_L]);
    doc["ep_min_aR"] = crsfToPercent(s.cal.endpointMin[AXIS_AILERON_R]);
    doc["ep_max_aR"] = crsfToPercent(s.cal.endpointMax[AXIS_AILERON_R]);
    doc["ep_min_el"] = crsfToPercent(s.cal.endpointMin[AXIS_ELEVATOR]);
    doc["ep_max_el"] = crsfToPercent(s.cal.endpointMax[AXIS_ELEVATOR]);
    doc["ep_min_ru"] = crsfToPercent(s.cal.endpointMin[AXIS_RUDDER]);
    doc["ep_max_ru"] = crsfToPercent(s.cal.endpointMax[AXIS_RUDDER]);
}

static uint8_t clampChNum(long v) {
    if (v < 1) return 1;
    if (v > CRSF_NUM_CHANNELS) return CRSF_NUM_CHANNELS;
    return (uint8_t)v;
}

static void settingsFromJson(const JsonDocument &doc, Settings &s) {
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        if (doc[PARAM_TABLE[i].key].is<float>() || doc[PARAM_TABLE[i].key].is<int>()) {
            settingsSetByKey(s, PARAM_TABLE[i].key, doc[PARAM_TABLE[i].key].as<float>());
        }
    }
    if (!doc["alt_limit_enabled"].isNull()) s.altLimitEnabled = doc["alt_limit_enabled"].as<bool>();
    if (!doc["failsafe_enabled"].isNull()) s.failsafeEnabled = doc["failsafe_enabled"].as<bool>();
    if (!doc["batt_adc_enabled"].isNull()) s.battAdcEnabled = doc["batt_adc_enabled"].as<bool>();
    if (!doc["has_ailerons"].isNull()) s.hasAilerons = doc["has_ailerons"].as<bool>();
    if (!doc["baro_rate_hz"].isNull()) s.baroRateHz = (uint8_t)doc["baro_rate_hz"].as<int>();
    if (!doc["input_protocol"].isNull()) s.inputProtocol = (RxProtocol)doc["input_protocol"].as<int>();
    if (!doc["output_mode"].isNull()) s.outputMode = (ServoOutputMode)doc["output_mode"].as<int>();
    if (!doc["dshot_mode"].isNull()) s.dshotMode = (DshotMode)doc["dshot_mode"].as<int>();
    if (!doc["dshot_reversed"].isNull()) s.dshotReversed = doc["dshot_reversed"].as<bool>();
    if (!doc["mag_remap_x"].isNull()) s.magRemapX = (int8_t)doc["mag_remap_x"].as<int>();
    if (!doc["mag_remap_y"].isNull()) s.magRemapY = (int8_t)doc["mag_remap_y"].as<int>();
    if (!doc["mag_remap_z"].isNull()) s.magRemapZ = (int8_t)doc["mag_remap_z"].as<int>();

    if (!doc["rev_aL"].isNull()) s.reverse[AXIS_AILERON_L] = doc["rev_aL"].as<bool>();
    if (!doc["rev_aR"].isNull()) s.reverse[AXIS_AILERON_R] = doc["rev_aR"].as<bool>();
    if (!doc["rev_el"].isNull()) s.reverse[AXIS_ELEVATOR] = doc["rev_el"].as<bool>();
    if (!doc["rev_ru"].isNull()) s.reverse[AXIS_RUDDER] = doc["rev_ru"].as<bool>();

    if (!doc["mode_low"].isNull()) s.modeLow = (FlightMode)doc["mode_low"].as<int>();
    if (!doc["mode_mid"].isNull()) s.modeMid = (FlightMode)doc["mode_mid"].as<int>();
    if (!doc["mode_high"].isNull()) s.modeHigh = (FlightMode)doc["mode_high"].as<int>();

    if (!doc["ch_throttle"].isNull()) s.map.throttle = clampChNum(doc["ch_throttle"].as<long>());
    if (!doc["ch_aileronL"].isNull()) s.map.aileronL = clampChNum(doc["ch_aileronL"].as<long>());
    if (!doc["ch_aileronR"].isNull()) s.map.aileronR = clampChNum(doc["ch_aileronR"].as<long>());
    if (!doc["ch_elevator"].isNull()) s.map.elevator = clampChNum(doc["ch_elevator"].as<long>());
    if (!doc["ch_rudder"].isNull()) s.map.rudder = clampChNum(doc["ch_rudder"].as<long>());
    if (!doc["ch_mode"].isNull()) s.map.chMode = clampChNum(doc["ch_mode"].as<long>());
    if (!doc["ch_emergency"].isNull()) s.map.chEmergency = clampChNum(doc["ch_emergency"].as<long>());
    if (!doc["ch_selfcheck"].isNull()) s.map.chSelfcheck = clampChNum(doc["ch_selfcheck"].as<long>());

    if (!doc["ep_min_aL"].isNull()) s.cal.endpointMin[AXIS_AILERON_L] = percentToCrsf(doc["ep_min_aL"].as<int>());
    if (!doc["ep_max_aL"].isNull()) s.cal.endpointMax[AXIS_AILERON_L] = percentToCrsf(doc["ep_max_aL"].as<int>());
    if (!doc["ep_min_aR"].isNull()) s.cal.endpointMin[AXIS_AILERON_R] = percentToCrsf(doc["ep_min_aR"].as<int>());
    if (!doc["ep_max_aR"].isNull()) s.cal.endpointMax[AXIS_AILERON_R] = percentToCrsf(doc["ep_max_aR"].as<int>());
    if (!doc["ep_min_el"].isNull()) s.cal.endpointMin[AXIS_ELEVATOR] = percentToCrsf(doc["ep_min_el"].as<int>());
    if (!doc["ep_max_el"].isNull()) s.cal.endpointMax[AXIS_ELEVATOR] = percentToCrsf(doc["ep_max_el"].as<int>());
    if (!doc["ep_min_ru"].isNull()) s.cal.endpointMin[AXIS_RUDDER] = percentToCrsf(doc["ep_min_ru"].as<int>());
    if (!doc["ep_max_ru"].isNull()) s.cal.endpointMax[AXIS_RUDDER] = percentToCrsf(doc["ep_max_ru"].as<int>());
}

static void handleRoot() {
    server.send_P(200, "text/html", INDEX_HTML);
}

static void handleGetSettings() {
    JsonDocument doc;
    Settings s = sharedSettingsGetApplied();
    settingsToJson(s, doc);
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

static void handlePostSettings() {
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{}");
        return;
    }
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, server.arg("plain"));
    if (err) {
        server.send(400, "application/json", "{\"error\":\"bad json\"}");
        return;
    }
    Settings s = sharedSettingsGetApplied();
    settingsFromJson(doc, s);
    settingsClampAll(s);
    sharedSettingsRequestUpdate(s);
    settingsSave(s);

    JsonDocument out;
    settingsToJson(s, out);
    String outStr;
    serializeJson(out, outStr);
    server.send(200, "application/json", outStr);
}

static void handleGetParamLimits() {
    JsonDocument doc;
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        JsonArray a = doc[PARAM_TABLE[i].key].to<JsonArray>();
        a.add(PARAM_TABLE[i].minVal);
        a.add(PARAM_TABLE[i].maxVal);
    }
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

static void handleGetTelemetry() {
    TelemetrySnapshot t = sharedStateRead();
    JsonDocument doc;
    doc["rollDeg"] = t.rollDeg;
    doc["pitchDeg"] = t.pitchDeg;
    doc["yawRateDps"] = t.yawRateDps;
    doc["headingDeg"] = t.headingDeg;
    doc["headingValid"] = t.headingValid;
    doc["altitudeM"] = t.altitudeM;
    doc["climbRateMs"] = t.climbRateMs;
    doc["battVoltage"] = t.battVoltage;
    doc["battActive"] = t.battActive;
    doc["matekBattValid"] = t.matekBattValid;
    doc["matekBattVoltage"] = t.matekBattVoltage;
    doc["matekBattCurrent"] = t.matekBattCurrent;
    doc["matekBattCapacityMah"] = t.matekBattCapacityMah;
    doc["matekBattRemainingPct"] = t.matekBattRemainingPct;
    doc["wifiKeepOn"] = sharedGetWifiKeepOn();
    doc["imuOk"] = t.imuOk;
    doc["baroOk"] = t.baroOk;
    doc["magOk"] = t.magOk;
    doc["i2cHealthy"] = t.i2cHealthy;
    doc["crsfLinkOk"] = t.crsfLinkOk;
    doc["crsfFrameIntervalMs"] = t.crsfFrameIntervalMs;
    doc["flightMode"] = t.flightMode;
    doc["sysState"] = (int)t.sysState;
    doc["selfcheckPhase"] = t.selfcheckPhase;
    doc["selfcheckValid"] = t.selfcheckValid;
    doc["accelValid"] = t.accelValid;
    doc["accelCalState"] = t.accelCalState;
    doc["accelCalStep"] = t.accelCalStep;
    doc["magCalState"] = t.magCalState;
    doc["magCalRemainingMs"] = t.magCalRemainingMs;
    doc["gimbalCalState"] = t.gimbalCalState;
    doc["gimbalCalStep"] = t.gimbalCalStep;
    doc["gimbalCalMinPercent"] = t.gimbalCalMinPercent;
    doc["gimbalCalMaxPercent"] = t.gimbalCalMaxPercent;
    doc["magValid"] = t.magValid;
    doc["haveChannels"] = t.haveChannels;
    doc["rxByteCount"] = t.rxByteCount;
    JsonArray chArr = doc["channels"].to<JsonArray>();
    for (int i = 0; i < CRSF_NUM_CHANNELS; i++) chArr.add(t.channelsPercent[i]);
    doc["loopCount"] = t.loopCount;
    doc["lastLoopDurationUs"] = t.lastLoopDurationUs;
    // volna RAM (heap) - aktualni a nejnizsi dosazena od startu (watermark),
    // sleduje se kvuli rezerve pro HTTPS/TLS spojeni a dalsi funkce
    doc["heapFree"] = (uint32_t)ESP.getFreeHeap();
    doc["heapMin"] = (uint32_t)ESP.getMinFreeHeap();
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

static void handlePostAction() {
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "application/json", "{}");
        return;
    }
    String action = doc["action"].as<String>();
    if (action == "start_accel_cal") sharedRequestAction(ACTION_START_ACCEL_CAL);
    else if (action == "accel_cal_capture") sharedRequestAction(ACTION_ACCEL_CAL_CAPTURE_STEP);
    else if (action == "accel_cal_cancel") sharedRequestAction(ACTION_ACCEL_CAL_CANCEL);
    else if (action == "start_selfcheck") sharedRequestAction(ACTION_START_SELFCHECK);
    else if (action == "start_mag_cal") sharedRequestAction(ACTION_START_MAG_CAL);
    else if (action == "mag_cal_cancel") sharedRequestAction(ACTION_MAG_CAL_CANCEL);
    else if (action == "zero_altitude") sharedRequestAction(ACTION_ZERO_ALTITUDE);
    else if (action == "factory_reset") sharedRequestAction(ACTION_FACTORY_RESET);
    else if (action == "start_gimbal_cal") sharedRequestAction(ACTION_START_GIMBAL_CAL);
    else if (action == "gimbal_cal_next_step") sharedRequestAction(ACTION_GIMBAL_CAL_NEXT_STEP);
    else if (action == "gimbal_cal_cancel") sharedRequestAction(ACTION_GIMBAL_CAL_CANCEL);
    else if (action == "wifi_keep_on") sharedSetWifiKeepOn(true);
    else if (action == "wifi_keep_off") sharedSetWifiKeepOn(false);
    server.send(200, "application/json", "{\"ok\":true}");
}

static void handlePostServoTest() {
    if (!server.hasArg("plain")) {
        server.send(400, "application/json", "{}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "application/json", "{}");
        return;
    }
    ServoTestCommand cmd;
    cmd.active = doc["active"] | false;
    cmd.aileronL = (int16_t)(doc["aileronL"] | 0);
    cmd.aileronR = (int16_t)(doc["aileronR"] | 0);
    cmd.elevator = (int16_t)(doc["elevator"] | 0);
    cmd.rudder = (int16_t)(doc["rudder"] | 0);
    sharedServoTestSet(cmd);
    server.send(200, "application/json", "{\"ok\":true}");
}

static bool otaHasError = false;
// Cteno z RT tasku (viz webUiOtaInProgress()/firmware.ino) - dokud OTA
// prenos bezi, WiFi se NESMI automaticky vypnout (5min casovac ani
// throttle>15%), jinak by se prenos uprostred prerusil (presne toto
// hlasil pilot jako "Chyba přenosu" - viz README-status.md).
static std::atomic<bool> otaInProgress{false};

static uint32_t otaBytesTotal = 0;

static void handleOtaUpload() {
    HTTPUpload &upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        otaInProgress.store(true);
        otaHasError = false;
        otaBytesTotal = 0;
        // U_FLASH aktualizuje hlavní firmware oblast (ne filesystem).
        bool beginOk = Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
        if (!beginOk) otaHasError = true;
        Serial.printf("[ota] START jmeno=%s begin=%d heap=%u\n",
                      upload.filename.c_str(), beginOk, (unsigned)ESP.getFreeHeap());
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        uint32_t beforeTotal = otaBytesTotal;
        if (!otaHasError) {
            size_t written = Update.write(upload.buf, upload.currentSize);
            otaBytesTotal += written;
            if (written != upload.currentSize) {
                otaHasError = true;
                Serial.printf("[ota] WRITE chyba: zapsano %u z %u, celkem %u, err=%s\n",
                              (unsigned)written, (unsigned)upload.currentSize,
                              (unsigned)otaBytesTotal, Update.errorString());
            }
        }
        // priblizny progress log kazdych ~64KB (bez ohledu na presnou velikost chunku)
        if ((beforeTotal / 65536) != (otaBytesTotal / 65536)) {
            Serial.printf("[ota] prubeh: %u B, heap=%u\n", (unsigned)otaBytesTotal, (unsigned)ESP.getFreeHeap());
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        bool endOk = otaHasError ? false : Update.end(true);
        if (!otaHasError && !endOk) otaHasError = true;
        Serial.printf("[ota] END celkem=%u endOk=%d err=%s\n",
                      (unsigned)otaBytesTotal, endOk, Update.errorString());
        otaInProgress.store(false);
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        Update.end(false);
        otaHasError = true;
        Serial.printf("[ota] ABORTED celkem=%u\n", (unsigned)otaBytesTotal);
        otaInProgress.store(false);
    }
}

bool webUiOtaInProgress() { return otaInProgress.load(); }

static void handleGetVersion() {
    JsonDocument doc;
    doc["build"] = FW_BUILD_INFO;
    // Oddil, ze ktereho firmware bezi (app0/app1) - kazda uspesna OTA
    // aktualizace ho prepne, takze je poznat i nahrani stejneho souboru.
    const esp_partition_t *running = esp_ota_get_running_partition();
    doc["partition"] = running ? running->label : "?";
    doc["uptimeS"] = (uint32_t)(millis() / 1000);
    doc["resetReason"] = (int)esp_reset_reason();
    char chipId[7];
    snprintf(chipId, sizeof(chipId), "%06llX", (unsigned long long)(ESP.getEfuseMac() >> 24) & 0xFFFFFF);
    doc["chipId"] = chipId;
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

static void handleOtaResult() {
    if (otaHasError) {
        server.send(500, "text/plain", String("Chyba OTA: ") + Update.errorString());
    } else {
        server.send(200, "text/plain", "OK - restartuji...");
        delay(200);
        ESP.restart();
    }
}

static char g_apSsid[32];
static bool g_radioEnabled = true;

static void startApRadio() {
    WiFi.mode(WIFI_AP);
    WiFi.setSleep(false); // vypnout WiFi power-save - zlepsuje odezvu/asociaci klientu v AP rezimu
    bool apOk = WiFi.softAP(g_apSsid, "stabilizer123");
    WiFi.setTxPower(WIFI_POWER_19_5dBm); // max vysilaci vykon - lepsi SNR na strane klienta
    Serial.printf("[web] softAP('%s') = %d, IP = %s\n", g_apSsid, apOk, WiFi.softAPIP().toString().c_str());
}

void webUiSetRadioEnabled(bool enable) {
    if (enable == g_radioEnabled) return;
    g_radioEnabled = enable;
    if (enable) {
        startApRadio();
        Serial.println("[web] WiFi AP znovu zapnuto (gesto gimbaly na minimu)");
    } else {
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        Serial.println("[web] WiFi AP vypnuto (5 min od startu nebo throttle > 15 %)");
    }
}

void webUiBegin() {
    uint32_t chipSuffix = (uint32_t)(ESP.getEfuseMac() & 0xFFFF);
    snprintf(g_apSsid, sizeof(g_apSsid), "FlightStabilizer-%04X", (unsigned)chipSuffix);
    startApRadio();

    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/settings", HTTP_GET, handleGetSettings);
    server.on("/api/settings", HTTP_POST, handlePostSettings);
    server.on("/api/param_limits", HTTP_GET, handleGetParamLimits);
    server.on("/api/telemetry", HTTP_GET, handleGetTelemetry);
    server.on("/api/action", HTTP_POST, handlePostAction);
    server.on("/api/servotest", HTTP_POST, handlePostServoTest);
    server.on("/api/version", HTTP_GET, handleGetVersion);
    server.on("/api/ota", HTTP_POST, handleOtaResult, handleOtaUpload);
    server.begin();
}

void webUiHandle() {
    server.handleClient();
}
