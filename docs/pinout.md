---
title: Pinout - Waveshare ESP32-C3-Zero stabilizátor
status: v2.5 - ověřeno oficiální dokumentací (docs.waveshare.com/ESP32-C3-Zero) a na HW
---

# Pinout – Waveshare ESP32-C3-Zero (CRSF/SBUS stabilizátor)

Fyzicky použitá deska byla identifikována jako **Waveshare ESP32-C3-Zero**
(prodáváno mj. přes Botland.cz) - potvrzeno oficiální dokumentací a
reálným testem na hardwaru. Předchozí verze tohoto dokumentu vycházela
z obrázku pro jiný, vizuálně podobný klon ("Super Mini") a měla chybný
údaj o poloze LED - viz README-status.md, sekce o nálezech z bring-up testu.

## Zapojení v systému

```
ELRS/SBUS přijímač <--UART(CRSF nebo SBUS, přepínatelné)-->  ESP32-C3  <--UART (CRSF)-->  Matek CRSF->6xPWM
                                                                  |
                                                                  +-- I2C (400kHz) --> GY-86
                                                                  |                     ├─ MPU-6050  (0x68) gyro+accel
                                                                  |                     ├─ HMC5883L  (0x1E, bypass) kompas
                                                                  |                     └─ MS5611    (0x77/0x76) baro
                                                                  +-- WiFi --> konfigurační web UI (jen na zemi)
                                                                  +-- WS2812 LED (GPIO10) --> stavová signalizace
```

## Piny modulu (dle oficiálního pinoutu, 18 pinů na headeru)

| Header pin | GPIO | Funkce v projektu | Poznámka |
|---|---|---|---|
| 1 | 5V | napájení | z BEC výstupu Matek převodníku |
| 2 | GND | zem | společná se vším |
| 3 | 3V3(OUT) | napájení GY-86 | z onboard LDO regulátoru |
| 4 | GP0 | **měření napětí baterie (ADC1_0)** | v2.4: odporový dělič Vbat → R1 (10k) → GP0 → R2 (1k) → GND, do ~34 V; hodnoty R1/R2 nastavitelné ve web UI, měření jde vypnout (`battAdcEnabled`), viz functional-spec.md "Napětí baterie" |
| 5 | GP1 | volný / rezerva (ADC1_1) | pro externí buzzer apod. |
| 6 | GP2 | UART_PWM RX **NEBO** přímé PWM (Aileron L) | v2.3: dle zvoleného výstupního režimu (viz functional-spec.md). Ve výchozím režimu "Konvertor" k Matek převodníku (TX pin) - Matek telemetrii SKUTEČNĚ generuje (potvrzeno na HW, i s GPS na jeho AUX UART) a posílá ji sem; ESP32 ji čte a kombinuje s vlastní telemetrií. V režimu "Přímé PWM" je to servo výstup Aileron L (50Hz PWM) |
| 7 | GP3 | UART_PWM TX **NEBO** přímé PWM (Aileron R) | v2.3: dle zvoleného výstupního režimu. Ve výchozím režimu k Matek převodníku (RX pin, posílá upravený CRSF rámec, 420000 baud). V režimu "Přímé PWM" servo výstup Aileron R |
| 8 | GP4 | **ESC výstup (throttle, CH3)** | v2.2/v2.3: digitální DShot300/600 NEBO standardní PWM (50Hz) - volitelné, nezávislé na výstupním režimu servo kanálů výše. Alternativa k throttle přes Matek PWM6, ne náhrada - nepoužívat obě zapojení současně na stejný ESC |
| 9 | GP5 | volný / rezerva **NEBO** přímé PWM (Elevator) | dříve SPI MISO (v1), uvolněno; bez ADC dle oficiálního pinoutu. V2.3 "Přímé PWM" režimu servo výstup Elevator |
| 10 | GP6 | volný / rezerva **NEBO** přímé PWM (Rudder) | dříve SPI MOSI (v1), uvolněno. V2.3 "Přímé PWM" režimu servo výstup Rudder |
| 11 | GP7 | volný / rezerva | dříve SPI CS (v1), uvolněno |
| 12 | GP8 | **I2C SDA** | k GY-86 SDA (400kHz Fast Mode) |
| 13 | GP9 | **I2C SCL** | k GY-86 SCL. Současně BOOT tlačítko (strapping pin) - viz níže |
| 14 | GP10 | **WS2812 RGB LED** | onboard, potvrzeno oficiální dokumentací i testem. Vyžaduje RMT/časovaný protokol (Adafruit_NeoPixel), ne `digitalWrite()` |
| 15 | GP18 (USB DM) | nepoužívat | nativní USB, nekonfigurovat jako GPIO |
| 16 | GP19 (USB DP) | nepoužívat | nativní USB, nekonfigurovat jako GPIO |
| 17 | GP20 | **UART0 RX - vstup od přijímače** | ELRS/SBUS přijímač (výstupní pin přijímače sem) |
| 18 | GP21 | **UART0 TX - vstup od přijímače** | telemetrie zpět k ELRS RX (jen CRSF režim); v SBUS režimu nepoužito |

GPIO12–17 (interní) jsou obsazené stackovanou 4MB flash pamětí a
**nejsou vyvedené** na header vůbec - nejde s nimi nic dělat, ani
omylem zkusit použít.

## Zapojení GY-86 (senzor)

| GY-86 pin | → Header pin | GPIO |
|---|---|---|
| 3.3V (ne VCC_IN) | 3 | 3V3(OUT) |
| GND | 2 | GND |
| SDA | 12 | GP8 |
| SCL | 13 | GP9 |

HMC5883L a MS5611 jsou na GY-86 desce interně napojené na stejnou
I2C sběrnici jako MPU-6050 (HMC5883L přes I2C bypass mód, viz
functional-spec.md) - stačí těchto 4 vodiče, žádné další piny.
Napájení jde na pin 3.3V desky GY-86 (obchází její stabilizátor),
VCC_IN zůstává volný - ověřeno na HW u autora (12/2026).

## Napájení

| Pin | Popis |
|-----|-------|
| 5V (header pin 1) | napájení modulu, doporučeno z BEC výstupu Matek CRSF→PWM převodníku |
| 3V3(OUT) (header pin 3) | 3.3V výstup z onboard LDO – napájí GY-86 (3.3V logika) |
| GND (header pin 2) | společná zem – ESP32, GY-86, přijímač, Matek převodník |

## Důležité poznámky / omezení

- **Strapping piny GPIO2, GPIO8, GPIO9** (dáno čipem ESP32-C3, nezávisí
  na desce): GPIO9 je navíc na této desce zapojen jako BOOT tlačítko.
  Deska nemá USB-UART převodník, ale vestavěný USB (USB-Serial-JTAG)
  ESP32-C3 umí čip do nahrávacího režimu přepnout sám – BOOT je potřeba
  jen výjimečně (firmware po startu hned spadne a USB port zmizí), viz
  build.md.
- **EMI blízko motoru**: GY-86 komunikuje jen přes I2C, citlivější na
  rušení než SPI. Vzlet běží na 100 % PWM (viz functional-spec.md) -
  doporučuji krátké/kroucené vodiče SDA/SCL a blokovací kondenzátor u
  GY-86. Firmware implementuje I2C timeout + bus recovery (algorithm.md).
- SBUS na GP20 vyžaduje invertovaný signál - řešeno softwarově
  (`invert=true` v `Serial0.begin()`), žádný externí invertor netřeba.
- Všechny piny jsou **3.3V logika** - GY-86 i RC přijímač/PWM převodník
  musí být 3.3V kompatibilní (běžné u moderních modulů, ale ověřit).
- Keramická anténa (WiFi/BT) na desce nesmí být ničím zakrytá (plech,
  jiná deska nad ní) - ovlivnilo by dosah WiFi konfiguračního rozhraní.
- WiFi (konfigurační web UI) doporučeno zapínat jen na zemi/před letem.
  Připojení (SSID, heslo, IP adresa): viz
  [functional-spec.md – Připojení k WiFi a Web UI](functional-spec.md#připojení-k-wifi-a-web-ui).

## Volné piny (prosinec 2026)

| GPIO | Stav |
|---|---|
| GP1 (ADC1_1) | volný vždy |
| GP7 | volný vždy |
| GP5, GP6 | volné jen v režimu „Konvertor“ (Matek); v režimu „Přímé PWM“ = Elevator/Rudder |
| GP4 | volný, pokud je výstup ESC vypnutý |

GP0 = baterie, GP2/3 = Matek UART nebo PWM, GP8/9 = I2C, GP10 = LED,
GP20/21 = přijímač, GP18/19 = USB.

## Otevřené body

- Využití volných pinů – do budoucna např. externí buzzer, GPS modul.
- Telemetrie zpět do vysílače (GP21) je potřeba – modul posílá vlastní
  i přeposílá telemetrii z Mateku (viz functional-spec.md "Telemetrie");
  zobrazení ve vysílači zatím neověřeno.
