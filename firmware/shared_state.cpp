#include "shared_state.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <atomic>

static SemaphoreHandle_t telemetryMutex;
static SemaphoreHandle_t settingsAppliedMutex;
static SemaphoreHandle_t settingsPendingMutex;
static SemaphoreHandle_t actionMutex;
static SemaphoreHandle_t servoTestMutex;

static TelemetrySnapshot g_telemetry;
static Settings g_appliedSettings;
static Settings g_pendingSettings;
static bool g_pendingSettingsValid = false;
static RequestedAction g_pendingAction = ACTION_NONE;
static ServoTestCommand g_servoTest;
static std::atomic<bool> g_wifiShouldBeOff{false};
static std::atomic<bool> g_wifiKeepOn{false};

void sharedStateInit() {
    telemetryMutex = xSemaphoreCreateMutex();
    settingsAppliedMutex = xSemaphoreCreateMutex();
    settingsPendingMutex = xSemaphoreCreateMutex();
    actionMutex = xSemaphoreCreateMutex();
    servoTestMutex = xSemaphoreCreateMutex();
}

void sharedStatePublish(const TelemetrySnapshot &snap) {
    if (xSemaphoreTake(telemetryMutex, 0) == pdTRUE) {
        g_telemetry = snap;
        xSemaphoreGive(telemetryMutex);
    }
    // pri neuspechu proste tento cyklus telemetrii nepublikujeme - bez dopadu na RT smycku
}

TelemetrySnapshot sharedStateRead() {
    TelemetrySnapshot copy;
    if (xSemaphoreTake(telemetryMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        copy = g_telemetry;
        xSemaphoreGive(telemetryMutex);
    }
    return copy;
}

void sharedSettingsRequestUpdate(const Settings &s) {
    if (xSemaphoreTake(settingsPendingMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        g_pendingSettings = s;
        g_pendingSettingsValid = true;
        xSemaphoreGive(settingsPendingMutex);
    }
}

Settings sharedSettingsGetApplied() {
    Settings copy;
    if (xSemaphoreTake(settingsAppliedMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        copy = g_appliedSettings;
        xSemaphoreGive(settingsAppliedMutex);
    }
    return copy;
}

bool sharedSettingsApplyPending(Settings &out) {
    if (xSemaphoreTake(settingsPendingMutex, 0) != pdTRUE) return false;
    bool got = false;
    if (g_pendingSettingsValid) {
        out = g_pendingSettings;
        g_pendingSettingsValid = false;
        got = true;
    }
    xSemaphoreGive(settingsPendingMutex);
    return got;
}

void sharedSettingsPublishApplied(const Settings &s) {
    if (xSemaphoreTake(settingsAppliedMutex, 0) == pdTRUE) {
        g_appliedSettings = s;
        xSemaphoreGive(settingsAppliedMutex);
    }
}

void sharedRequestAction(RequestedAction a) {
    if (xSemaphoreTake(actionMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        g_pendingAction = a;
        xSemaphoreGive(actionMutex);
    }
}

RequestedAction sharedTakeAction() {
    RequestedAction a = ACTION_NONE;
    if (xSemaphoreTake(actionMutex, 0) == pdTRUE) {
        a = g_pendingAction;
        g_pendingAction = ACTION_NONE;
        xSemaphoreGive(actionMutex);
    }
    return a;
}

void sharedServoTestSet(const ServoTestCommand &cmd) {
    if (xSemaphoreTake(servoTestMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        g_servoTest = cmd;
        xSemaphoreGive(servoTestMutex);
    }
}

ServoTestCommand sharedServoTestGet() {
    ServoTestCommand copy; // vychozi = neaktivni, pokud se nepodari zamek ziskat
    if (xSemaphoreTake(servoTestMutex, 0) == pdTRUE) {
        copy = g_servoTest;
        xSemaphoreGive(servoTestMutex);
    }
    return copy;
}

void sharedSetWifiShouldBeOff(bool off) { g_wifiShouldBeOff.store(off); }
bool sharedGetWifiShouldBeOff() { return g_wifiShouldBeOff.load(); }

void sharedSetWifiKeepOn(bool keep) { g_wifiKeepOn.store(keep); }
bool sharedGetWifiKeepOn() { return g_wifiKeepOn.load(); }

static std::atomic<uint32_t> g_lastWebActivityMs{0};
void sharedNoteWebActivity() { g_lastWebActivityMs.store(millis()); }
uint32_t sharedGetLastWebActivityMs() { return g_lastWebActivityMs.load(); }
