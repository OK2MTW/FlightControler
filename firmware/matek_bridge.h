#pragma once
// ---------------------------------------------------------------------
// USB most k Matek převodníku (od FW 1.5.0)
//
// PC pošle na USB sériovou linku řádek "#matek-bridge". ESP pak přestane
// Mateku posílat kanály i přeposílat rámce od přijímače a bajty mezi USB
// a UARTem k Mateku (420000 Bd) jen předává oběma směry. Slouží k
// nahrání FW do desky se zavaděčem FCBL v2 (rádiový režim jede na
// stejném UARTu a stejné rychlosti) a ke čtení čísla modulu
// (tools/matekfw.py).
//
// Bezpečnost: most jde zapnout jen v DISARM a ve výstupním režimu přes
// Matek; ARM ho okamžitě ukončí. Matek bez kanálů přejde do failsafe a
// motor vypne (jeho vlastní FW). Bez dat z PC se most po
// MATEK_BRIDGE_IDLE_MS sám ukončí.
// ---------------------------------------------------------------------
#include <Arduino.h>

// Volá RT smyčka v každém průchodu. refuse = důvod, proč most nesmí běžet
// (nullptr = smí). Vrací true, dokud most běží - pak RT smyčka na UART k
// Mateku nic nepíše a nečte z něj.
bool matekBridgeUpdate(Stream &usb, HardwareSerial &pwm, uint32_t nowMs, const char *refuse);

bool matekBridgeActive();
