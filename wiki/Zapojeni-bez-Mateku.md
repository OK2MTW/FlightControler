# Zapojení bez Mateku (přímé PWM)

> **Netestováno.** Autor tohle zapojení zatím nevyzkoušel na stole ani
> ve vzduchu. Firmware ho podporuje, ale jde jen o návrh. Před letem
> vše důkladně ověřte na stole.

Varianta bez převodníku Matek CRSF-PWM-6: serva dostávají PWM signál
přímo z modulu a ESC je připojený přímo na GP4 v digitálním režimu
DShot. Ušetří se jeden díl a vodiče. Výchozí zapojení s Matekem je na
stránce [Hardware a zapojení](Hardware-a-zapojeni).

<img src="img/zapojeni-prime-pwm.png" alt="Schéma zapojení bez Mateku: serva a ESC přímo z modulu" width="800">

## Signály jen 3,3 V

Všechny výstupy modulu mají **logickou úroveň 3,3 V**. Většina
současných serv a ESC ji přečte, ale ne všechny. Starší nebo levná
serva mohou cukat, nereagovat nebo reagovat jen někdy. Každé servo
i ESC proto na stole vyzkoušejte (Test serv v aplikaci, všechny
výchylky, i při běžícím motoru). Když servo 3,3 V nezvládá, použijte
převodník úrovní, jiné servo, nebo výchozí zapojení s Matekem.

## Piny

| Pin modulu | Připojení | Signál |
|---|---|---|
| GP2 | křidélko L | PWM 50 Hz, 1000–2000 µs |
| GP3 | křidélko P | PWM 50 Hz, 1000–2000 µs |
| GP5 | výškovka | PWM 50 Hz, 1000–2000 µs |
| GP6 | směrovka | PWM 50 Hz, 1000–2000 µs |
| GP4 | ESC (plyn) | DShot300 nebo DShot600 |
| 5V, GND | rozbočovač 5 V z BEC | napájení modulu |

Přijímač (GP20, GP21) a GY-86 (3V3, GND, GP8, GP9) se zapojují stejně
jako ve [výchozím zapojení](Hardware-a-zapojeni). Kanál 3 (plyn) se
ovládá vždy jen jedním vodičem k ESC.

## Napájení

Bez Mateku chybí deska, která rozvádí 5 V do serv. Použijte
**rozbočovač serv** (lišta nebo pájený spoj), kde jsou všechna `+`
a všechna `−` propojená:

- 5 V do lišty dává BEC v ESC. Pokud ESC BEC nemá (běžné u DShot ESC
  pro multikoptéry), přidejte samostatný BEC 5 V.
- Z lišty se napájí serva, modul (pin 5V) a přes modul přijímač.
- Signálové vodiče serv nejdou do lišty, ale přímo na piny modulu.
- BEC musí utáhnout proud všech serv najednou (při zablokování serva
  i několik ampér).

Matek měřil napětí baterie. Bez něj se měří děličem na **GP0**
(Vbat → 10 kΩ → GP0 → 1 kΩ → GND, do ~34 V). Hodnoty se zadávají
v aplikaci (Konfigurace → Měření napětí baterie).

## ESC s DShot

- ESC musí DShot umět (např. BLHeli_S, BLHeli_32, Bluejay, AM32).
  Starší ESC (BLHeli 14 s PWM) nastavte na *Standardní PWM*.
- Firmware posílá DShot jen jednosměrně, bez otáček zpět.
- Směr otáčení lze obrátit v aplikaci (*Obrácený směr otáčení*).

## Nastavení v aplikaci

1. **Konfigurace → Výstupní režim:** *Přímé PWM (GP2/GP3/GP5/GP6)*.
   Po uložení se modul sám restartuje.
2. **Konfigurace → Výstup ESC (throttle, kanál 3, GP4):** *DShot300*
   nebo *DShot600*.
3. **Test serv:** ověřte každé servo a směr výchylek.
4. Projděte [Kalibraci](Kalibrace) a [Před prvním letem](Pred-prvnim-letem).

Při přímém PWM vede firmware na serva jen čtyři kanály (křidélko L
a P, výškovka, směrovka) a plyn na GP4. Další kanály, které by Matek
poslal na volné výstupy (klapky, podvozek), tady nejsou.
