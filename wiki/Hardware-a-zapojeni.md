# Hardware a zapojení

## Díly

| Díl | K čemu |
|---|---|
| **Waveshare ESP32-C3-Zero** | řídicí modul: procesor, WiFi, USB-C, RGB LED |
| **GY-86** | senzory na I2C: MPU-6050 (gyro + akcelerometr), HMC5883L (kompas), MS5611 (barometr) |
| **RC přijímač** | autor používá Happymodel EP1 (ELRS 2,4 GHz); obecně ELRS/Crossfire s výstupem CRSF (umí telemetrii zpět), nebo jakýkoli přijímač se SBUS (bez telemetrie) |
| **Matek CRSF-PWM-6** | převodník CRSF → PWM pro serva a ESC (výchozí zapojení) |
| ESC + motor | ověřeno s BLHeli 14 ESC přes standardní PWM |

Matek převodník není povinný: modul umí poslat 4 servo kanály přímo
jako PWM (režim **Přímé PWM**), viz stránka
[Zapojení bez Mateku](Zapojeni-bez-Mateku) (zatím netestováno).

### Waveshare ESP32-C3-Zero

Malý modul s čipem ESP32-C3, USB-C, tlačítky BOOT
a RESET a RGB LED WS2812 na GP10.

<img src="https://docs.waveshare.com/assets/images/ESP32-C3-Zero-1db1b760eb92cc4cd09a0cb796a246e9.webp" alt="Waveshare ESP32-C3-Zero" width="320">

<img src="https://docs.waveshare.com/assets/images/ESP32-C3-Zero-Pinout-c3426b401a37b8255c56fe67d09708d6.webp" alt="Pinout ESP32-C3-Zero" width="600">

*Foto a pinout: © Waveshare, zobrazeno přímo z
[dokumentace výrobce](https://docs.waveshare.com/ESP32-C3-Zero).*

### Matek CRSF-PWM-6

Převodník CRSF → 6× PWM (25 × 16 mm, 1,3 g). Kromě serv umí měřit
napětí baterie a posílá ho telemetrií zpět. Autor má na výstupech CH1
křidélko L, CH2 výškovku, CH3 plyn (ESC), CH4 směrovku a CH6 křidélko P.
CH5 nechává záměrně volný: v ELRS je to AUX1, který ELRS bere jako
přepínač ARM ([ExpressLRS – Switch Configs](https://www.expresslrs.org/software/switch-config/)), a modul ho od FW 1.3.0 čte jako ARM / DISARM motoru (viz
[Stabilizace a režimy](Stabilizace-a-rezimy#arm--disarm-od-fw-130)).

<img src="img/crsf-pwm-6.webp" alt="Matek CRSF-PWM-6, horní a spodní strana" width="400">

*Foto: autor projektu (horní strana, spodní strana s pady pro ST-Link C, G, D, 3).
Popis výrobce: [stránka Matek](https://www.mateksys.com/?portfolio=crsf-pwm).*

### GY-86 (senzorová deska)

Deska GY-86 nemá jednoho výrobce, prodává ji mnoho obchodů pod stejným
názvem. Rozměr je cca 21,5 × 17 mm, na desce jsou čipy MPU-6050
(gyro + akcelerometr), HMC5883L (kompas, značení L883) a MS5611
(barometr, kovové pouzdro) a stabilizátor 3,3 V. Pozor na klony
s jinými čipy (např. jiný kompas) – firmware počítá přesně s těmito
třemi. Šipky X/Y na desce ukazují osy senzoru.

<img src="https://cdn.elecbee.com/image/catalog/Sensor-and-Detector-Module/GY-86-10DOF-MS5611-HMC5883L-MPU6050-Module-MWC-Flight-Control-Sensor-Module-1172532-descriptionImage2.jpeg" alt="GY-86 – strana se součástkami" width="300"> <img src="https://cdn.elecbee.com/image/catalog/Sensor-and-Detector-Module/GY-86-10DOF-MS5611-HMC5883L-MPU6050-Module-MWC-Flight-Control-Sensor-Module-1172532-descriptionImage3.jpeg" alt="GY-86 – spodní strana s popisem pinů" width="300">

*Foto: © Elecbee, zobrazeno přímo ze
[stránky obchodu](https://www.elecbee.com/ko/product-detail/gy-86-10dof-ms5611-hmc5883l-mpu6050-module-mwc-flight-control-sensor-module_25487).*

Používají se jen piny napájení, GND, SCL a SDA. FSYNC, INTA a DRDY
zůstávají nezapojené.

### Happymodel EP1 (přijímač ELRS 2,4 GHz)

Malý přijímač ExpressLRS 2,4 GHz s výstupem CRSF, který autor
používá. Má 4 pájecí plošky: GND, 5V (VCC), TX a RX.

<img src="https://www.myfpvstore.com/wp-content/uploads/2021/12/ep1_rx-connected.jpg" alt="Happymodel EP1 s anténou" width="300">

<img src="https://www.expresslrs.org/assets/images/EPWiring.png" alt="Zapojení přijímače Happymodel EP" width="500">

*Foto: © MyFPV Store ([zdroj](https://www.myfpvstore.com/radios/happymodel-expresslrs-nano-2-4ghz-ep1-rx)),
schéma: © ExpressLRS ([zdroj](https://www.expresslrs.org/quick-start/receivers/hmep2400/)),
zobrazeno přímo z jejich webů. Na schématu „FC“ znamená tento modul.*

Zapojení k modulu (TX a RX se kříží):

| EP1 | Modul ESP32-C3-Zero |
|---|---|
| GND | GND |
| 5V (VCC) | 5V |
| TX | GP20 (RX modulu) |
| RX | GP21 (TX modulu, telemetrie) |

## Schéma

<img src="img/zapojeni.png" alt="Schéma zapojení modulu, přijímače, senzoru GY-86 a převodníku Matek" width="800">

Kreslené schéma výchozího zapojení s převodníkem Matek. Podrobnosti
k pinům jsou v tabulkách níže. Čárkovaně je alternativa: ESC
s digitálním vstupem (DShot) přímo na GP4 místo kanálu CH3 Mateku
(netestováno, vždy jen jeden vodič k ESC). WiFi slouží pro web UI v telefonu (jen na
zemi) a vestavěná RGB LED ukazuje stav.

## Piny modulu

| GPIO | Funkce |
|---|---|
| 5V | napájení modulu (z BEC Mateku nebo ESC) |
| GND | společná zem všech dílů |
| 3V3 | napájení GY-86 |
| GP0 | měření napětí baterie přes odporový dělič (volitelné) |
| GP2 | od Mateku (telemetrie), nebo PWM Aileron L |
| GP3 | do Mateku (CRSF), nebo PWM Aileron R |
| GP4 | výstup ESC (plyn) – volitelný, místo kanálu na Mateku |
| GP5 | PWM Elevator (jen režim Přímé PWM) |
| GP6 | PWM Rudder (jen režim Přímé PWM) |
| GP8 | I2C SDA → GY-86 |
| GP9 | I2C SCL → GY-86 (zároveň tlačítko BOOT) |
| GP10 | vestavěná RGB LED |
| GP20 | RX ← výstup přijímače |
| GP21 | TX → přijímač (telemetrie, jen CRSF) |

### GY-86

| GY-86 | Modul |
|---|---|
| 3.3V | 3V3 |
| GND | GND |
| SDA | GP8 |
| SCL | GP9 |

Napájení jde na pin **3.3V** desky (obchází její stabilizátor),
VCC_IN zůstává volný. Kompas a barometr jsou na desce GY-86 na stejné
sběrnici, stačí tyto 4 vodiče.

### Měření baterie (volitelné)

Dělič Vbat → R1 → GP0 → R2 → GND. Výchozí 10 kΩ / 1 kΩ měří do ~34 V
(6S s rezervou). Hodnoty rezistorů se zadávají v aplikaci (Konfigurace →
Měření napětí baterie). Bez zapojeného děliče měření vypněte.

## Doporučení

- Vodiče SDA/SCL ke GY-86 co nejkratší a zkroucené, dál od motoru
  a silových kabelů. Firmware umí zaseknutou I2C sběrnici obnovit, ale
  rušení je lepší nemít.
- Všechny signály jsou 3,3 V. Přijímač i převodník musí 3,3 V logiku
  snést (běžné, ale ověřte).
- Keramickou anténu modulu nezakrývejte (kov, jiná deska).
- Senzor GY-86 pevně přichyťte k modelu. Natočení v modelu může být
  libovolné, vyrovná ho kalibrace.

Podrobný pinout: [docs/pinout.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/pinout.md).

## Stavová LED

| Barva | Význam |
|---|---|
| červená, rychle bliká | failsafe – řízený sestup |
| purpurová, rychle bliká | výškový strop – razantní sestup |
| žlutá, pomalu bliká | probíhá selfcheck |
| oranžová, rychle bliká | ztráta signálu – základní stabilizace |
| oranžová, pomalu bliká | od zapnutí ještě nepřišel signál z přijímače |
| modrá, pomalu bliká | `NO SC` – chybí kalibrace (akcelerometr, gimbaly, selfcheck), nejde ARM |
| červená trvale | DISARM, WiFi zapnutá |
| žlutá trvale | DISARM, WiFi vypnutá |
| zelená / azurová / tlumeně bílá | ARM: Vyrovnání + směr nebo Záchrana / Vyrovnání / Vypnuto |
