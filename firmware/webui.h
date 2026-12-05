#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------
// WiFi AP + web konfigurační UI. Běží výhradně ve web/WiFi tasku
// (nízká priorita) - nikdy ve stejném vlákně jako RT smyčka.
// Veškerá komunikace s RT taskem jde přes shared_state.h.
// ---------------------------------------------------------------------
// Server je ESP-IDF esp_http_server s vlastním taskem (priorita 1, pod RT
// smyčkou) - statické soubory z firmware/web/ (gzip, web_assets.h) + JSON API.
void webUiBegin();
void webUiHandle(); // volat opakovaně ve web tasku - jen plánovaný restart po OTA

// Automatické vypnutí WiFi (viz functional-spec.md / shared_state.h
// sharedGetWifiShouldBeOff()) - volá web task při změně stavu.
// enable=false vypne AP rádio (WiFi.mode(WIFI_OFF)), enable=true jej
// znovu nahodí se stejným SSID/heslem jako při startu.
void webUiSetRadioEnabled(bool enable);

// RT task: true, pokud právě probíhá přenos souboru přes /api/ota (od
// začátku příjmu do chyby nebo restartu) - po tuto dobu se WiFi nesmí
// automaticky vypnout (viz firmware.ino, WIFI_AUTO_OFF_MS).
bool webUiOtaInProgress();

// Počet úspěšných TLS handshaků od startu (diagnostika - rychle rostoucí
// číslo = prohlížeč spojení pořád zavírá a navazuje znovu, pomalé UI).
uint32_t webUiTlsSessionCount();
