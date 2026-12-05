#pragma once

// ---------------------------------------------------------------------
// WiFi AP + web konfigurační UI. Běží výhradně ve web/WiFi tasku
// (nízká priorita) - nikdy ve stejném vlákně jako RT smyčka.
// Veškerá komunikace s RT taskem jde přes shared_state.h.
// ---------------------------------------------------------------------
void webUiBegin();
void webUiHandle(); // volat opakovaně ve web tasku (server.handleClient())

// Automatické vypnutí WiFi (viz functional-spec.md / shared_state.h
// sharedGetWifiShouldBeOff()) - volá web task při změně stavu.
// enable=false vypne AP rádio (WiFi.mode(WIFI_OFF)), enable=true jej
// znovu nahodí se stejným SSID/heslem jako při startu.
void webUiSetRadioEnabled(bool enable);

// RT task: true, pokud právě probíhá přenos souboru přes /api/ota (mezi
// UPLOAD_FILE_START a END/ABORTED) - po tuto dobu se WiFi nesmí
// automaticky vypnout (viz firmware.ino, WIFI_AUTO_OFF_MS).
bool webUiOtaInProgress();
