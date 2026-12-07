# Simulátor web UI na PC

Ladění vzhledu web UI bez modulu a bez nahrávání FW, plus snímky obrazovky
pro manuál a wiki. Potřebuje jen Node.js a Microsoft Edge (nebo Chrome).

## Spuštění

```powershell
.\tools\websim.ps1
```

Otevře se `http://localhost:8080/sim`. Při prvním spuštění se nainstaluje
`playwright-core`, a to jen do `tools/websim/node_modules`, mimo git.

- Web UI se čte přímo z `firmware/web/`. Po uložení `index.html` se telefon
  v simulátoru sám obnoví.
- Odpovědi modulu (`/api/*`) napodobuje `tools/websim/mock.mjs`. Jejich tvar
  odpovídá `firmware/webui.cpp`.
- Nastavení jde měnit a ukládat. Selfcheck, kalibrace kompasu, průvodce
  gimbaly i nahrání FW „probíhají“ podobně jako na modulu.
- Do firmwaru se ze simulátoru nedostane nic. Soubory jsou mimo
  `firmware/web/`.

## Ovládací panel

| Volba | Význam |
|---|---|
| Telefon | Samsung Galaxy A55 (384×832, DPR 2,81), Pixel 8 (412×915), iPhone 15 (393×852), iPhone SE (375×667) |
| Zobrazení | Aplikace (PWA), prohlížeč Chrome s adresním řádkem, nebo jen obsah. Lišty telefonu jsou přibližné. |
| Na šířku | Otočení telefonu |
| Stránka UI | Přímý skok na stránku; funguje i adresa `/#/gains` |
| Scénář | normální stav, failsafe, výškový strop, nekalibrovaný model, chyba senzorů, modul nedostupný, novější FW v telefonu |
| Zastavit pohyb | Telemetrie stojí, takže snímky vycházejí pokaždé stejně |
| Vypadat jako přes HTTPS | Skryje banner „není HTTPS“, protože simulátor běží přes http |
| Reset stavu modulu | Vrátí výchozí nastavení a zruší běžící kalibrace |
| Otevřít v nové kartě | Pro DevTools (F12 → režim zařízení): přesné vykreslení s DPR a dotykem |
| 📷 Uložit snímek | PNG v plném rozlišení telefonu do `docs/img/ui/<telefon>/` |

Rámeček telefonu v panelu má správné CSS rozměry, ale nevykresluje
s DPR telefonu. Snímky i DevTools už ano.

## Snímky pro manuál a wiki

```powershell
.\tools\websim.ps1 -Shots                                   # A55, všechny stránky + ukázkové stavy
.\tools\websim.ps1 -Shots -ShotArgs '--devices','all'       # všechny telefony
.\tools\websim.ps1 -Shots -ShotArgs '--pages','gains,calib','--scenarios','normal,offline','--full'
```

- Výstup: `docs/img/ui/<telefon>/<stránka>[-<scénář|stav>].png`.
- `--full` uloží celou délku stránky.
- Ukázkové stavy (běžící selfcheck, kalibrace kompasu, průvodci, neuložené
  změny) jsou v `STATES` v `tools/websim/shots.mjs` a dají se doplnit.
- `docs/img/` je jen pracovní výstup, do gitu nepatří.

### Snímky pro wiki

```powershell
node tools\websim\wiki-shots.mjs                 # všechny snímky wiki do wiki/img
node tools\websim\wiki-shots.mjs kalibrace ota   # jen snímky, jejichž jméno obsahuje slovo
```

- Vybraný seznam snímků (stránky, scénáře, postupy kalibrace, FC Info)
  je v `SHOTS` v `tools/websim/wiki-shots.mjs`. Jména souborů jsou
  pevná, stránky wiki na ně odkazují (`wiki/*.md`, `README.md`).
- A55 s DPR 2 (menší soubory než `shots.mjs`). Verze v záhlaví je
  `MODULE_VERSION` v `mock.mjs` – před snímky pro wiki ji srovnat
  s `VERSION`.
- Po změně UI snímky přegenerovat a commitnout, pak `tools\publish-wiki.ps1`
  ([build.md](build.md#wiki)).
- Spouštět přímo přes `node` nebo `& .\tools\websim.ps1` – přes
  `powershell -File` se pole `-ShotArgs` předá špatně.
- **Velikost ve wiki:** snímek je nejvýš jedna obrazovka telefonu
  (768 × 1664 px). Delší obsah se nesnímá celý, ale jako výřez bloku
  (`clip` v `SHOTS`, např. návod na certifikát). Ve stránkách se vkládá
  `<img src="img/x.png" alt="…" width="260">`, aby obrázek nezabral
  víc než asi 80 % výšky obrazovky.

### Schéma zapojení

```powershell
node tools\websim\zapojeni.mjs   # wiki/img/zapojeni.* a zapojeni-prime-pwm.* (svg + png)
```

Vlastní kresba modulů a vodičů (ne fotky výrobců, proto je pod licencí
projektu). Rozmístění a trasy vodičů jsou v souřadnicích přímo ve
skriptu.

## Údržba

- Nové pole v `/api/telemetry` nebo `/api/settings` přidej i do `mock.mjs`.
- Nová stránka (TABS v `index.html`) patří i do `PAGES` v `devices.mjs`.
- Změnu `mock.mjs` si běžící simulátor načte sám a obnoví telefon. Stav
  simulovaného modulu se při tom vrátí na výchozí. Změna `server.mjs`
  vyžaduje restart simulátoru.
- Tlačítko ve sbaleném bloku nejde ve snímcích kliknout. V `STATES`
  (`shots.mjs`) proto použij `clickIn(p, '#id')`, které blok nejdřív
  rozbalí.
