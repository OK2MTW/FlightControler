#pragma once
#include <stdint.h>
#include "shared_state.h"

// ---------------------------------------------------------------------
// Stavová LED (WS2812 RGB, GPIO10) - barva a blikání podle toho, co
// stabilizátor zrovna dělá. Priorita zobrazení (nejzávažnější vyhrává,
// LED je jen jedna, nejde zobrazit víc stavů najednou):
//   1. FAILSAFE (řízený sestup) aktivní -> červená, rychlé blikání
//   2. Výškový strop - razantní sestup -> purpurová, rychlé blikání
//   3. Selfcheck aktivní              -> žlutá, pomalé blikání
//   4. Ztráta signálu, základní stabilizace -> oranžová, rychlé blikání
//   4b. Není spojení s přijímačem (ještě nepřišly kanály) -> oranžová, pomalé blikání
//   5. Není platná selfcheck kalibrace -> modrá, pomalé blikání
//   6. Model v klidu na zemi (throttle na minimu A žádný pohyb):
//        WiFi AP aktivní   -> červená, trvale
//        WiFi AP vypnutá   -> žlutá, trvale
//   7. Za letu (throttle běží NEBO se model hýbe) - normální provoz dle
//      CH7 režimu:
//        MODE_OFF      -> tlumeně bílá, trvale
//        MODE_FULL     -> zelená, trvale
//        MODE_ALT_BANK -> azurová (cyan), trvale
// Aktualizace je neblokující a vnitřně rate-limitovaná (WS2812 update
// se posílá jen při změně barvy/fáze blikání, ne každý RT cyklus).
// ---------------------------------------------------------------------
void statusLedInit();
void statusLedUpdate(uint32_t nowMs, SystemState sysState, uint8_t flightMode,
                      bool linkOk, bool selfcheckValid,
                      bool wifiActive, bool flightActive);
