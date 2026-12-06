# Předávací stav (handoff)

Aktualizuje se na konci každé session příkazem `/predani`. Nová session
začíná `/navaz` (univerzální start) nebo promptem z oddílu „Start další
session“ níže.

**Poslední aktualizace:** 2026-12-06. Poslední commit před handoffem:
`cfd3d5c`.

## Start další session

Zkopíruj do nové session (nebo jen napiš `/navaz`):

```
Navazuji na předchozí práci na FlightControleru. Přečti si CLAUDE.md a docs/HANDOFF.md.
Minule jsme dokončili simulátor web UI na PC (tools\websim.ps1). Teď chci ladit
vizuální stránku web UI v simulátoru – začni krátkým shrnutím, co v UI vidíš
za slabá místa (rozložení na A55, sticky lišta, dlouhé texty), a navrhni úpravy.
```

## Stav projektu (stručně)

- **Běží na stole** (bez letu):
  - modul a senzory;
  - výstup na Matek;
  - HTTPS web UI na `https://192.168.4.1`;
  - aplikace v telefonu (PWA, offline start);
  - OTA ze souboru i z GitHubu.
  - Podrobně viz [README-status.md](README-status.md).
- **Telemetrie do vysílače** je hotová ve FW, ale neověřená s vysílačem.
- **Simulátor web UI** je hotový a ověřený
  ([websim.md](websim.md)). Web UI používá přímé odkazy na stránky
  `/#/<stránka>`. Tato změna `index.html` ještě není nahraná v modulu,
  dostane se tam s příštím FW.
- **Měřeno na HW:**
  - halda ~137 kB v klidu, OTA běží při ~32 kB;
  - flash 61 % (~790 kB volno);
  - telemetrie 17 vlastních rámců/s bez zahazování.

## Na čem se pracuje / další krok

1. **Ladění vzhledu web UI v simulátoru**. Uživatel o to požádal, simulátor
   k tomu vznikl. Známé drobnosti:
   - sticky lišta má pevné `top:64px`, při zalomení hlavičky se může
     překrýt;
   - na A55 se zalamují popisky sliderů;
   - web UI nemá žádné `@media` breakpointy.
2. Po odladění: vygenerovat snímky (`tools\websim.ps1 -Shots`) pro
   manuál/wiki. Kam s wiki, zatím nerozhodnuto (zatím `docs/img/ui/`).

## Otevřené body (čekají na uživatele / HW)

- Test telemetrie s vysílačem (EdgeTX → Telemetrie → Objevit senzory).
- Matek hlásí ~5,5 V, nejspíš napájení z BEC. Ověřit zapojení VBAT
  Mateku.
- Neověřené automatické vypnutí WiFi po 5 min nečinnosti.
- Záloha `certs/private/ca.key` (uživatel). Certifikát serveru platí do
  9. 3. 2029.
- Vědomá rizika:
  - privátní klíč serveru je fakticky veřejný (je v .bin ve veřejném
    repu);
  - heslo WiFi `stabilizer123` je stejné pro všechny moduly.

## Odloženo – nevyvíjet bez pokynu

- **UI ve vysílači** (EdgeTX, TX16S bez dotyku a Pocket 128×64, včetně
  selfcheck) je hotové jako spec v [vysilac-ui-spec.md](vysilac-ui-spec.md).
  Před začátkem zjistit verze EdgeTX/ELRS u uživatele.
- **Konfigurace Mateku** z web UI i z vysílače.
- **10kanálový Matek**: projekt na něj není připravený.
- **Obecný mixer pro víceservové modely**: samostatný budoucí projekt
  ([future-multiservo-mixer-project.md](future-multiservo-mixer-project.md)).

## Historie sessions (nejnovější nahoře)

- **2026-12-06:**
  - HTTPS stabilizace: 2 TLS spojení, jen IP; captive portal a DNS
    zrušeny.
  - Kompas jen telemetrie.
  - Plná telemetrie.
  - PWA.
  - FW z GitHubu (veřejné repo a `release.ps1`).
  - Dokumentace.
  - Specifikace UI ve vysílači.
  - Simulátor web UI na PC.
  - Navazování sessions (CLAUDE.md, HANDOFF.md, `/navaz`, `/predani`).
- **2026-12-05:**
  - Import do gitu.
  - Fáze 0–3: esp_http_server, gzip assets, OTA, HTTPS s vlastní CA.
  - Baterie z Mateku.
- **2026-10-24/25:** první bring-up na HW (zjištění: ESC bez DShotu,
  Matek odpovídá telemetrií).
