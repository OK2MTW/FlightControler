#include "webui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_https_server.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <ArduinoJson.h>
#include "web_assets.h"
#include "server_cert.h"   // generuje tools/gen_certs.ps1 (neni v gitu)
#include "settings.h"
#include "shared_state.h"
#include "crsf.h"
#include <atomic>

// ESP-IDF esp_http_server (misto Arduino WebServer) - bezi ve vlastnim
// tasku s nizkou prioritou (viz webUiBegin), umi soubezna spojeni a je
// zakladem pro HTTPS (esp_https_server, stejne API handleru).
static httpd_handle_t g_httpServer = nullptr;   // port 80 - zalozni pristup, stazeni CA
static httpd_handle_t g_httpsServer = nullptr;  // port 443 - hlavni pristup (certifikat vlastni CA, viz docs/https-certifikat.md)
static std::atomic<uint32_t> g_restartAtMs{0};
static std::atomic<uint32_t> g_tlsSessions{0};  // pocet uspesnych TLS handshaku od startu (diagnostika, [diag] tls=)

// Vola esp_https_server po uspesnem TLS handshaku / zavreni spojeni.
static void onTlsSession(esp_https_server_user_cb_arg_t *arg) {
    if (arg->user_cb_state == HTTPD_SSL_USER_CB_SESS_CREATE) g_tlsSessions.fetch_add(1);
}
uint32_t webUiTlsSessionCount() { return g_tlsSessions.load(); } // 0 = zadny planovany restart (po OTA)

static void settingsToJson(const Settings &s, JsonDocument &doc) {
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        doc[PARAM_TABLE[i].key] = s.*(PARAM_TABLE[i].member);
    }
    doc["alt_limit_enabled"] = s.altLimitEnabled;
    doc["failsafe_enabled"] = s.failsafeEnabled;
    doc["fs_gain_floor"] = s.linkLostGainFloor;
    doc["sc_every_boot"] = s.selfcheckEveryBoot;
    doc["batt_adc_enabled"] = s.battAdcEnabled;
    doc["matek_curr"] = s.matekCurrentSensor;
    doc["batt_capacity"] = s.battCapacityMah;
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
    doc["ch_autotrim"] = s.map.chAutotrim;
    doc["ch_arm"] = s.map.chArm;

    doc["ep_min_aL"] = crsfToPercent(s.cal.endpointMin[AXIS_AILERON_L]);
    doc["ep_max_aL"] = crsfToPercent(s.cal.endpointMax[AXIS_AILERON_L]);
    doc["ep_min_aR"] = crsfToPercent(s.cal.endpointMin[AXIS_AILERON_R]);
    doc["ep_max_aR"] = crsfToPercent(s.cal.endpointMax[AXIS_AILERON_R]);
    doc["ep_min_el"] = crsfToPercent(s.cal.endpointMin[AXIS_ELEVATOR]);
    doc["ep_max_el"] = crsfToPercent(s.cal.endpointMax[AXIS_ELEVATOR]);
    doc["ep_min_ru"] = crsfToPercent(s.cal.endpointMin[AXIS_RUDDER]);
    doc["ep_max_ru"] = crsfToPercent(s.cal.endpointMax[AXIS_RUDDER]);

    // Neutrály gimbalů - jen ke čtení (nastavuje je průvodce kalibrace
    // gimbalů), null = osa nemá platný neutrál.
    static const char *NT_KEYS[AXIS_COUNT] = {"nt_aL", "nt_aR", "nt_el", "nt_ru"};
    for (int i = 0; i < AXIS_COUNT; i++) {
        if (s.cal.neutralValidMask & (1u << i)) doc[NT_KEYS[i]] = crsfToPercent(s.cal.neutral[i]);
        else doc[NT_KEYS[i]] = nullptr;
    }

    // Auto Trim - jen ke čtení (měří modul za letu), null = osa bez korekce.
    // at_g_* bez motoru, at_p_* s motorem, at_pe_* výkon motoru měření.
    static const char *AX[AXIS_COUNT] = {"aL", "aR", "el", "ru"};
    for (int i = 0; i < AXIS_COUNT; i++) {
        char k[12];
        snprintf(k, sizeof(k), "at_g_%s", AX[i]);
        if (s.trim.glideMask & (1u << i)) doc[k] = roundf(s.trim.glidePct[i] * 10) / 10; else doc[k] = nullptr;
        snprintf(k, sizeof(k), "at_p_%s", AX[i]);
        if (s.trim.powerMask & (1u << i)) doc[k] = roundf(s.trim.powerPct[i] * 10) / 10; else doc[k] = nullptr;
        snprintf(k, sizeof(k), "at_pe_%s", AX[i]);
        if (s.trim.powerMask & (1u << i)) doc[k] = roundf(s.trim.powerEnginePct[i]); else doc[k] = nullptr;
    }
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
    if (!doc["fs_gain_floor"].isNull()) s.linkLostGainFloor = doc["fs_gain_floor"].as<bool>();
    if (!doc["sc_every_boot"].isNull()) s.selfcheckEveryBoot = doc["sc_every_boot"].as<bool>();
    if (!doc["batt_adc_enabled"].isNull()) s.battAdcEnabled = doc["batt_adc_enabled"].as<bool>();
    if (!doc["matek_curr"].isNull()) s.matekCurrentSensor = doc["matek_curr"].as<bool>();
    if (!doc["batt_capacity"].isNull()) {
        int c = doc["batt_capacity"].as<int>();
        s.battCapacityMah = (uint16_t)(c < 0 ? 0 : (c > 30000 ? 30000 : c));
    }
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
    if (!doc["ch_autotrim"].isNull()) s.map.chAutotrim = clampChNum(doc["ch_autotrim"].as<long>());
    else if (!doc["ch_selfcheck"].isNull()) s.map.chAutotrim = clampChNum(doc["ch_selfcheck"].as<long>()); // aplikace z FW 1.3.x
    if (!doc["ch_arm"].isNull()) s.map.chArm = clampChNum(doc["ch_arm"].as<long>());

    if (!doc["ep_min_aL"].isNull()) s.cal.endpointMin[AXIS_AILERON_L] = percentToCrsf(doc["ep_min_aL"].as<int>());
    if (!doc["ep_max_aL"].isNull()) s.cal.endpointMax[AXIS_AILERON_L] = percentToCrsf(doc["ep_max_aL"].as<int>());
    if (!doc["ep_min_aR"].isNull()) s.cal.endpointMin[AXIS_AILERON_R] = percentToCrsf(doc["ep_min_aR"].as<int>());
    if (!doc["ep_max_aR"].isNull()) s.cal.endpointMax[AXIS_AILERON_R] = percentToCrsf(doc["ep_max_aR"].as<int>());
    if (!doc["ep_min_el"].isNull()) s.cal.endpointMin[AXIS_ELEVATOR] = percentToCrsf(doc["ep_min_el"].as<int>());
    if (!doc["ep_max_el"].isNull()) s.cal.endpointMax[AXIS_ELEVATOR] = percentToCrsf(doc["ep_max_el"].as<int>());
    if (!doc["ep_min_ru"].isNull()) s.cal.endpointMin[AXIS_RUDDER] = percentToCrsf(doc["ep_min_ru"].as<int>());
    if (!doc["ep_max_ru"].isNull()) s.cal.endpointMax[AXIS_RUDDER] = percentToCrsf(doc["ep_max_ru"].as<int>());
}

// ---------------------------------------------------------------------
// Pomocne funkce pro esp_http_server
// ---------------------------------------------------------------------

// Nacte cele telo pozadavku (JSON z web UI) do 'out'. Odmitne prazdne a
// prilis velke telo (ochrana RAM - nastaveni ma ~2 kB).
static bool readBody(httpd_req_t *req, String &out, size_t maxLen = 4096) {
    size_t len = req->content_len;
    if (len == 0 || len > maxLen) return false;
    out = "";
    out.reserve(len);
    char buf[512];
    size_t got = 0;
    int timeouts = 0;
    while (got < len) {
        size_t want = len - got;
        if (want > sizeof(buf)) want = sizeof(buf);
        int r = httpd_req_recv(req, buf, want);
        if (r == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 3) continue;
        if (r <= 0) return false;
        out.concat(buf, (unsigned int)r);
        got += (size_t)r;
    }
    return true;
}

static esp_err_t sendText(httpd_req_t *req, const char *status, const char *type, const char *body, size_t len) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body, len);
}

static esp_err_t sendJson(httpd_req_t *req, const JsonDocument &doc) {
    String out;
    serializeJson(doc, out);
    return sendText(req, "200 OK", "application/json", out.c_str(), out.length());
}

static esp_err_t sendJsonRaw(httpd_req_t *req, const char *status, const char *json) {
    return sendText(req, status, "application/json", json, strlen(json));
}

// Nacte JSON telo pozadavku; pri chybe rovnou odpovi 400 a vrati false.
static bool readJsonBody(httpd_req_t *req, JsonDocument &doc) {
    String body;
    if (!readBody(req, body) || deserializeJson(doc, body)) {
        sendJsonRaw(req, "400 Bad Request", "{\"error\":\"bad json\"}");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------
// Handlery
// ---------------------------------------------------------------------

// Staticke soubory web UI (firmware/web/ -> web_assets.h, gzip).
static esp_err_t handleAsset(httpd_req_t *req) {
    sharedNoteWebActivity();
    const WebAsset *a = (const WebAsset *)req->user_ctx;
    httpd_resp_set_type(req, a->mime);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    // no-cache = prohlizec si soubor muze drzet, ale pred pouzitim se zepta
    // (po aktualizaci FW se stranka hned zmeni)
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    return httpd_resp_send(req, (const char *)a->gz, a->gzLen);
}

static esp_err_t handleGetSettings(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    Settings s = sharedSettingsGetApplied();
    settingsToJson(s, doc);
    return sendJson(req, doc);
}

static esp_err_t handlePostSettings(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    if (!readJsonBody(req, doc)) return ESP_OK;
    Settings s = sharedSettingsGetApplied();
    settingsFromJson(doc, s);
    settingsClampAll(s);
    sharedSettingsRequestUpdate(s);
    settingsSave(s);

    JsonDocument out;
    settingsToJson(s, out);
    return sendJson(req, out);
}

static esp_err_t handleGetParamLimits(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    for (size_t i = 0; i < PARAM_TABLE_COUNT; i++) {
        JsonArray a = doc[PARAM_TABLE[i].key].to<JsonArray>();
        a.add(PARAM_TABLE[i].minVal);
        a.add(PARAM_TABLE[i].maxVal);
    }
    return sendJson(req, doc);
}

static esp_err_t handleGetTelemetry(httpd_req_t *req) {
    sharedNoteWebActivity();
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
    // převodník (matek_ident.h): 0 nepřipojen, 1 rozpoznává se, 2 původní Matek,
    // 3 FC IO, 4 CRSF-PWM Stabilizer, 5 vlastní FW jiný, 6 zavaděč FCBL
    doc["matekKind"] = t.matekKind;
    {
        char v[12];
        snprintf(v, sizeof(v), "%u.%u.%u", t.matekVer[0], t.matekVer[1], t.matekVer[2]);
        doc["matekFw"] = v;
    }
    doc["matekBl"] = t.matekBl;
    doc["matekId"] = t.matekId;
    doc["wifiKeepOn"] = sharedGetWifiKeepOn();
    doc["imuOk"] = t.imuOk;
    doc["baroOk"] = t.baroOk;
    doc["magOk"] = t.magOk;
    doc["i2cHealthy"] = t.i2cHealthy;
    doc["crsfLinkOk"] = t.crsfLinkOk;
    doc["crsfFrameIntervalMs"] = t.crsfFrameIntervalMs;
    doc["flightMode"] = t.flightMode;
    doc["sysState"] = (int)t.sysState;
    doc["landDetected"] = t.landDetected;
    doc["landStillMs"] = t.landStillMs;
    doc["landProof"] = t.landProof;
    {
        JsonObject st = doc["stab"].to<JsonObject>();
        st["active"] = t.stabActive;
        st["kRoll"] = t.stabKRoll;
        st["kPitch"] = t.stabKPitch;
        st["kYaw"] = t.stabKYaw;
        st["corrRoll"] = t.stabCorrRoll;
        st["corrPitch"] = t.stabCorrPitch;
        st["corrRud"] = t.stabCorrRud;
        st["rollTarget"] = t.stabRollTargetDeg;
        st["hdgHold"] = t.stabHdgHold;
        st["hdgErr"] = t.stabHdgErrDeg;
        st["rescueMotor"] = t.stabRescueMotorOn;
    }
    {
        JsonObject at = doc["autotrim"].to<JsonObject>();
        at["phase"] = t.autotrimPhase;
        at["result"] = t.autotrimResult;
        at["detail"] = t.autotrimDetail;
        at["seq"] = t.autotrimSeq;
        at["power"] = t.autotrimPower;
        JsonArray ap = at["applied"].to<JsonArray>();
        for (int i = 0; i < AXIS_COUNT; i++) ap.add(roundf(t.trimAppliedPct[i] * 10) / 10);
    }
    doc["selfcheckPhase"] = t.selfcheckPhase;
    doc["selfcheckValid"] = t.selfcheckValid;
    doc["selfcheckErr"] = t.selfcheckErr;
    doc["selfcheckErrAxis"] = t.selfcheckErrAxis;
    doc["armed"] = t.armed;
    doc["armBlock"] = t.armBlock;
    doc["calReady"] = t.calReady;
    doc["neutralsVerified"] = t.neutralsVerified;
    doc["accelValid"] = t.accelValid;
    doc["accelCalState"] = t.accelCalState;
    doc["accelCalStep"] = t.accelCalStep;
    doc["accelCalErr"] = t.accelCalErr;
    doc["accelCalNeedAxis"] = t.accelCalNeedAxis;
    doc["accelCalNeedSign"] = t.accelCalNeedSign;
    doc["accelCalUsedMask"] = t.accelCalUsedMask;
    {
        JsonArray raw = doc["accelRaw"].to<JsonArray>();
        JsonArray ro = doc["accelCalOffset"].to<JsonArray>();
        JsonArray rs = doc["accelCalScale"].to<JsonArray>();
        for (int i = 0; i < 3; i++) {
            raw.add(roundf(t.accelRawG[i] * 1000) / 1000);
            ro.add(roundf(t.accelCalResOffset[i] * 1000) / 1000);
            rs.add(roundf(t.accelCalResScale[i] * 1000) / 1000);
        }
    }
    doc["magCalState"] = t.magCalState;
    doc["magCalRemainingMs"] = t.magCalRemainingMs;
    doc["gimbalCalState"] = t.gimbalCalState;
    doc["gimbalCalStep"] = t.gimbalCalStep;
    doc["gimbalCalMinPercent"] = t.gimbalCalMinPercent;
    doc["gimbalCalMaxPercent"] = t.gimbalCalMaxPercent;
    doc["gimbalCalCurPercent"] = t.gimbalCalCurPercent;
    doc["gimbalCalErr"] = t.gimbalCalErr;
    doc["ntResult"] = t.ntResult;
    doc["ntResultAxis"] = t.ntResultAxis;
    doc["ntResultSeq"] = t.ntResultSeq;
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
    return sendJson(req, doc);
}

static esp_err_t handlePostAction(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    if (!readJsonBody(req, doc)) return ESP_OK;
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
    else if (action == "neutrals_save") sharedRequestAction(ACTION_NEUTRALS_SAVE);
    else if (action == "neutrals_check") sharedRequestAction(ACTION_NEUTRALS_CHECK);
    else if (action == "autotrim_clear") sharedRequestAction(ACTION_AUTOTRIM_CLEAR);
    else if (action == "wifi_keep_on") sharedSetWifiKeepOn(true);
    else if (action == "wifi_keep_off") sharedSetWifiKeepOn(false);
    return sendJsonRaw(req, "200 OK", "{\"ok\":true}");
}

static esp_err_t handlePostServoTest(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    if (!readJsonBody(req, doc)) return ESP_OK;
    ServoTestCommand cmd;
    cmd.active = doc["active"] | false;
    cmd.aileronL = (int16_t)(doc["aileronL"] | 0);
    cmd.aileronR = (int16_t)(doc["aileronR"] | 0);
    cmd.elevator = (int16_t)(doc["elevator"] | 0);
    cmd.rudder = (int16_t)(doc["rudder"] | 0);
    sharedServoTestSet(cmd);
    return sendJsonRaw(req, "200 OK", "{\"ok\":true}");
}

static esp_err_t handleGetVersion(httpd_req_t *req) {
    sharedNoteWebActivity();
    JsonDocument doc;
    doc["build"] = FW_BUILD_INFO;
    doc["version"] = FW_VERSION; // porovnava aplikace s nejnovejsim vydanim na GitHubu
    // Oddil, ze ktereho firmware bezi (app0/app1) - kazda uspesna OTA
    // aktualizace ho prepne, takze je poznat i nahrani stejneho souboru.
    const esp_partition_t *running = esp_ota_get_running_partition();
    doc["partition"] = running ? running->label : "?";
    doc["uptimeS"] = (uint32_t)(millis() / 1000);
    doc["resetReason"] = (int)esp_reset_reason();
    char chipId[7];
    snprintf(chipId, sizeof(chipId), "%06llX", (unsigned long long)(ESP.getEfuseMac() >> 24) & 0xFFFFFF);
    doc["chipId"] = chipId;
    doc["secure"] = (req->handle == g_httpsServer); // dotaz prisel pres HTTPS
    doc["certNotAfter"] = SERVER_CERT_NOT_AFTER;
    // Stranka nactena pres HTTP si timto endpointem na https:// overuje, jestli
    // prohlizec certifikatu duveruje (pak prepne na HTTPS) - potrebuje CORS.
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return sendJson(req, doc);
}

// ---------------------------------------------------------------------
// OTA aktualizace firmware - telo pozadavku je primo binarni obraz
// aplikace (build/ota/*.bin), zadny multipart formular. Zapisuje se
// prubezne po 4 kB do neaktivniho oddilu (app0/app1), po overeni
// (Update.end) se prepne bootovaci oddil a modul se restartuje.
// ---------------------------------------------------------------------

// Cteno z RT tasku (viz webUiOtaInProgress()/firmware.ino) - dokud OTA
// prenos bezi, WiFi se NESMI automaticky vypnout (5min casovac ani
// throttle>15%), jinak by se prenos uprostred prerusil.
static std::atomic<bool> otaInProgress{false};

bool webUiOtaInProgress() { return otaInProgress.load(); }

static esp_err_t otaFail(httpd_req_t *req, uint8_t *buf, const String &msg) {
    if (buf) free(buf);
    Update.abort();
    otaInProgress.store(false);
    Serial.printf("[ota] CHYBA: %s\n", msg.c_str());
    String body = "Chyba OTA: " + msg;
    sendText(req, "500 Internal Server Error", "text/plain; charset=utf-8", body.c_str(), body.length());
    return ESP_FAIL; // zavrit spojeni - zbytek tela uz necteme
}

static esp_err_t handleOta(httpd_req_t *req) {
    sharedNoteWebActivity();
    const size_t total = req->content_len;
    const esp_partition_t *target = esp_ota_get_next_update_partition(nullptr);
    char fileName[64] = "?";
    httpd_req_get_hdr_value_str(req, "X-File-Name", fileName, sizeof(fileName));

    if (!target) return otaFail(req, nullptr, "nenalezen OTA oddil (spatna tabulka oddilu?)");
    if (total == 0 || total > target->size) {
        return otaFail(req, nullptr, String("neplatna velikost souboru ") + total + " B (max " + target->size +
                                         " B) - .merged.bin je jen pro USB, pro web pouzijte build/ota/*.bin");
    }

    // Pojistka: OTA potrebuje buffer 4 kB + rezervu pro WiFi/TCP. Pri
    // nedostatku RAM radsi odmitnout, nez riskovat selhani alokace ve WiFi.
    if (ESP.getFreeHeap() < 30000) {
        return otaFail(req, nullptr, String("malo volne pameti (") + ESP.getFreeHeap() +
                                         " B) - zavrete ostatni okna/zalozky s web UI a zkuste znovu");
    }

    otaInProgress.store(true);
    Serial.printf("[ota] START jmeno=%s velikost=%u cil=%s heap=%u\n", fileName, (unsigned)total,
                  target->label, (unsigned)ESP.getFreeHeap());
    if (!Update.begin(total, U_FLASH)) return otaFail(req, nullptr, String("Update.begin: ") + Update.errorString());

    const size_t BUF_SIZE = 4096;
    uint8_t *buf = (uint8_t *)malloc(BUF_SIZE);
    if (!buf) return otaFail(req, nullptr, "malo pameti (buffer)");

    size_t got = 0;
    int timeouts = 0;
    while (got < total) {
        size_t want = total - got;
        if (want > BUF_SIZE) want = BUF_SIZE;
        int r = httpd_req_recv(req, (char *)buf, want);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) {
            if (++timeouts > 3) return otaFail(req, buf, String("vyprsel cas prijmu po ") + got + " B");
            continue;
        }
        if (r <= 0) return otaFail(req, buf, String("spojeni preruseno po ") + got + " B");
        timeouts = 0;
        if (got == 0 && buf[0] != 0xE9) return otaFail(req, buf, "soubor neni firmware ESP32 (chybi hlavicka 0xE9)");
        if (Update.write(buf, (size_t)r) != (size_t)r) {
            return otaFail(req, buf, String("zapis do flash po ") + got + " B: " + Update.errorString());
        }
        if ((got / 65536) != ((got + r) / 65536)) {
            Serial.printf("[ota] prubeh: %u B, heap=%u\n", (unsigned)(got + r), (unsigned)ESP.getFreeHeap());
        }
        got += (size_t)r;
    }
    free(buf);

    if (!Update.end(true)) {
        otaInProgress.store(false);
        Serial.printf("[ota] END chyba overeni: %s\n", Update.errorString());
        String body = String("Chyba OTA: overeni obrazu selhalo - ") + Update.errorString();
        return sendText(req, "500 Internal Server Error", "text/plain; charset=utf-8", body.c_str(), body.length());
    }
    Serial.printf("[ota] END celkem=%u OK, restart za 0.5 s\n", (unsigned)got);
    // Restart az z webUiHandle() (web task), ne tady - odpoved musi
    // nejdriv odejit k prohlizeci. otaInProgress zustava true az do
    // restartu, aby RT task mezitim nevypnul WiFi.
    g_restartAtMs.store(millis() + 500);
    return sendJsonRaw(req, "200 OK", "{\"ok\":true,\"msg\":\"OK - restartuji...\"}");
}

// ---------------------------------------------------------------------
// WiFi AP
// ---------------------------------------------------------------------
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
        Serial.println("[web] WiFi AP vypnuto (5 min bez aktivity web UI nebo throttle > 15 %)");
    }
}

static void registerUri(httpd_handle_t h, const char *uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t *), void *ctx = nullptr) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = method;
    u.handler = handler;
    u.user_ctx = ctx;
    esp_err_t err = httpd_register_uri_handler(h, &u);
    if (err != ESP_OK) Serial.printf("[web] registrace %s selhala: %s\n", uri, esp_err_to_name(err));
}

// Stejne handlery na HTTP i HTTPS serveru - HTTP zustava jako zalozni
// pristup (bez nainstalovaneho certifikatu, po jeho vyprseni).
static void registerAll(httpd_handle_t h) {
    for (size_t i = 0; i < WEB_ASSETS_COUNT; i++) {
        registerUri(h, WEB_ASSETS[i].path, HTTP_GET, handleAsset, (void *)&WEB_ASSETS[i]);
    }
    registerUri(h, "/api/settings", HTTP_GET, handleGetSettings);
    registerUri(h, "/api/settings", HTTP_POST, handlePostSettings);
    registerUri(h, "/api/param_limits", HTTP_GET, handleGetParamLimits);
    registerUri(h, "/api/telemetry", HTTP_GET, handleGetTelemetry);
    registerUri(h, "/api/action", HTTP_POST, handlePostAction);
    registerUri(h, "/api/servotest", HTTP_POST, handlePostServoTest);
    registerUri(h, "/api/version", HTTP_GET, handleGetVersion);
    registerUri(h, "/api/ota", HTTP_POST, handleOta);
}

void webUiBegin() {
    uint32_t chipSuffix = (uint32_t)(ESP.getEfuseMac() & 0xFFFF);
    snprintf(g_apSsid, sizeof(g_apSsid), "FlightStabilizer-%04X", (unsigned)chipSuffix);
    startApRadio();

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = 80;
    cfg.ctrl_port = 32768;          // HTTPS server (faze 3) dostane jiny ctrl_port
    cfg.task_priority = 1;          // stejne jako web task - NIKDY nad RT smyckou (priorita 5)
    cfg.stack_size = 8192;          // ArduinoJson dokumenty + OTA
    cfg.max_uri_handlers = 32;       // soubory webu + API
    cfg.max_open_sockets = 5;
    cfg.lru_purge_enable = true;    // pri plnem poctu spojeni zavrit nejstarsi (prohlizece otviraji vic spojeni)
    cfg.recv_wait_timeout = 10;     // s - OTA pres slabsi WiFi
    cfg.send_wait_timeout = 10;
    esp_err_t err = httpd_start(&g_httpServer, &cfg);
    Serial.printf("[web] httpd start port %u: %s\n", (unsigned)cfg.server_port, esp_err_to_name(err));
    if (err == ESP_OK) registerAll(g_httpServer);
    // Captive portal + vlastni DNS byly vyzkouseny a zruseny (2026-12-06):
    // na Androidu se okno neotevrelo, na PC delalo problemy. Web se otevira
    // rucne na https://192.168.4.1.

    // HTTPS (TLS, certifikat vlastni CA). Kazde otevrene TLS spojeni si
    // vezme ~45 kB RAM (buffery mbedTLS 2x16 kB jsou dane predkompilovanou
    // knihovnou, nejdou zmensit). Namereno na HW: 2 spojeni + OTA = volna
    // RAM az 1.6 kB (!) - tehdy ale jeste s wildcard DNS (aplikace telefonu
    // zkousely HTTPS na modul). 1 spojeni se neosvedcilo: Chrome si k
    // nacitani stranky otevre i druhe (prípravne) spojeni, LRU purge pak
    // zabije prvni uprostred handshaku -> ERR_SOCKET_NOT_CONNECTED na
    // mobilu i PC. Proto 2 spojeni + LRU; OTA hlida pojistka volne RAM.
    httpd_ssl_config_t ssl = HTTPD_SSL_CONFIG_DEFAULT();
    ssl.httpd.task_priority = 1;     // NIKDY nad RT smyckou (TLS handshake je narocny na CPU)
    ssl.httpd.stack_size = 10240;
    ssl.httpd.ctrl_port = 32769;     // jiny nez HTTP server
    ssl.httpd.max_uri_handlers = 32;
    ssl.httpd.max_open_sockets = 2;
    ssl.httpd.lru_purge_enable = true;
    ssl.httpd.recv_wait_timeout = 10;
    ssl.httpd.send_wait_timeout = 10;
    ssl.servercert = (const uint8_t *)SERVER_CERT_PEM;
    ssl.servercert_len = sizeof(SERVER_CERT_PEM);   // vcetne koncove nuly (pozadavek mbedTLS pro PEM)
    ssl.prvtkey_pem = (const uint8_t *)SERVER_KEY_PEM;
    ssl.prvtkey_len = sizeof(SERVER_KEY_PEM);
    ssl.session_tickets = false;     // predkompilovane mbedTLS v Arduino core je nepodporuje (ESP_ERR_NOT_SUPPORTED)
    ssl.user_cb = onTlsSession;
    uint32_t heapBefore = ESP.getFreeHeap();
    err = httpd_ssl_start(&g_httpsServer, &ssl);
    Serial.printf("[web] https start port 443: %s (heap %u -> %u)\n", esp_err_to_name(err),
                  (unsigned)heapBefore, (unsigned)ESP.getFreeHeap());
    if (err == ESP_OK) registerAll(g_httpsServer);
    else g_httpsServer = nullptr;
}

void webUiHandle() {
    // Pozadavky obsluhuje vlastni task esp_http_server - tady jen
    // naplanovany restart po uspesne OTA aktualizaci (odpoved uz odesla).
    uint32_t at = g_restartAtMs.load();
    if (at != 0 && (int32_t)(millis() - at) >= 0) {
        Serial.println("[web] restart po OTA aktualizaci");
        Serial.flush();
        ESP.restart();
    }
}
