#pragma once
#include <Arduino.h>

// Mobilně optimalizované web UI (jedna stránka, vanilla JS, žádné
// externí závislosti - CDN by v AP režimu bez internetu stejně nešlo
// načíst). Viz docs/functional-spec.md - "Web UI".
const char INDEX_HTML[] PROGMEM = R"HTMLPAGE(<!DOCTYPE html>
<html lang="cs">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1">
<title>Stabilizator</title>
<style>
  :root{--bg:#12161c;--card:#1b212b;--fg:#e8ecf1;--muted:#8a94a3;--accent:#3d8bfd;--ok:#3fbf6f;--warn:#e0a83e;--bad:#e0524e;--border:#2a323f;}
  *{box-sizing:border-box;}
  body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;padding-bottom:40px;}
  header{padding:14px 16px;background:var(--card);position:sticky;top:0;z-index:5;border-bottom:1px solid var(--border);}
  header h1{font-size:17px;margin:0;}
  header .fwline{font-size:11px;color:var(--muted,#8a94a6);margin-top:2px;}
  header .fwline.off{color:#e5484d;}
  .tabbar{display:flex;align-items:center;gap:8px;padding:8px 12px;background:var(--card);position:sticky;top:64px;z-index:4;border-bottom:1px solid var(--border);}
  .tab-arrow{flex:0 0 auto;width:42px;height:38px;padding:0;margin:0;border-radius:8px;background:#2a323f;color:var(--fg);border:none;font-size:20px;line-height:1;}
  .tab-arrow:active{background:var(--accent);}
  .tab-label{flex:1 1 auto;text-align:center;font-size:14px;font-weight:600;}
  section{display:none;padding:14px;max-width:520px;margin:0 auto;}
  section.active{display:block;}
  .card{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:14px;margin-bottom:12px;}
  .card h2{font-size:14px;margin:0 0 10px;color:var(--muted);text-transform:uppercase;letter-spacing:.05em;}
  .row{display:flex;justify-content:space-between;align-items:center;padding:8px 0;border-bottom:1px solid var(--border);gap:10px;}
  .row:last-child{border-bottom:none;}
  .row label{flex:1 1 auto;font-size:14px;}
  .row .val{font-variant-numeric:tabular-nums;color:var(--muted);min-width:48px;text-align:right;font-size:13px;}
  input[type=range]{flex:1 1 55%;accent-color:var(--accent);}
  input[type=number]{width:80px;background:#0f1319;border:1px solid var(--border);color:var(--fg);border-radius:6px;padding:6px;}
  select{background:#0f1319;color:var(--fg);border:1px solid var(--border);border-radius:6px;padding:6px;}
  .toggle{position:relative;width:46px;height:26px;flex:0 0 auto;}
  .toggle input{opacity:0;width:100%;height:100%;position:absolute;margin:0;}
  .toggle span{position:absolute;inset:0;background:#333c48;border-radius:13px;transition:.15s;pointer-events:none;}
  .toggle span:before{content:"";position:absolute;width:20px;height:20px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.15s;}
  .toggle input:checked + span{background:var(--accent);}
  .toggle input:checked + span:before{transform:translateX(20px);}
  button{background:var(--accent);color:#fff;border:none;border-radius:8px;padding:11px 16px;font-size:14px;width:100%;margin-top:8px;transition:transform 80ms,opacity 80ms,background 150ms;}
  button:active{transform:scale(0.96);opacity:0.8;}
  button.secondary{background:#333c4a;border:1px solid #4a5568;}
  button.danger{background:var(--bad);}
  button.btn-sent{background:var(--ok)!important;}
  .status-grid{display:grid;grid-template-columns:1fr 1fr;gap:8px;}
  .stat{background:#0f1319;border-radius:8px;padding:10px;}
  .stat .l{font-size:11px;color:var(--muted);text-transform:uppercase;}
  .stat .v{font-size:18px;margin-top:2px;}
  .badge{display:inline-block;padding:3px 9px;border-radius:20px;font-size:12px;}
  .badge.ok{background:rgba(63,191,111,.15);color:var(--ok);}
  .badge.warn{background:rgba(224,168,62,.15);color:var(--warn);}
  .badge.bad{background:rgba(224,82,78,.15);color:var(--bad);}
  .hint{font-size:12px;color:var(--muted);margin-top:6px;}
  .chbar-row{display:flex;align-items:center;gap:8px;padding:5px 0;border-bottom:1px solid var(--border);}
  .chbar-label{width:112px;flex:0 0 auto;font-size:12px;color:var(--muted);}
  .chbar-wrap{flex:1 1 auto;height:16px;background:#0f1319;border-radius:4px;position:relative;overflow:hidden;}
  .chbar-mid{position:absolute;top:0;bottom:0;left:50%;width:1px;background:#3a4250;}
  .chbar-fill{position:absolute;top:0;bottom:0;background:var(--accent);}
  .chbar-val{width:36px;flex:0 0 auto;text-align:right;font-size:12px;font-variant-numeric:tabular-nums;color:var(--muted);}
  .wizard-orient{font-size:15px;text-align:center;padding:20px 0;}
  .cube-stage{perspective:500px;display:flex;justify-content:center;padding:26px 0;}
  .cube{position:relative;width:172px;height:134px;transform-style:preserve-3d;transition:transform 120ms linear;}
  .cube .f{position:absolute;backface-visibility:hidden;display:flex;align-items:center;justify-content:center;color:#fff;font-size:15px;font-weight:700;overflow:hidden;border-radius:4px;}
  .cube .f svg{width:100%;height:100%;display:block;}
  .cube .f-front,.cube .f-back{width:172px;height:134px;top:0;left:0;}
  .cube .f-front{transform:translateZ(8px);}
  .cube .f-back{transform:rotateY(180deg) translateZ(8px);}
  .cube .f-top,.cube .f-bottom{width:172px;height:16px;top:59px;left:0;background:#2c4a6e;}
  .cube .f-top{transform:rotateX(90deg) translateZ(67px);}
  .cube .f-bottom{transform:rotateX(-90deg) translateZ(67px);}
  .cube .f-right,.cube .f-left{width:16px;height:134px;top:0;left:78px;background:#6e2c3a;}
  .cube .f-right{transform:rotateY(90deg) translateZ(86px);}
  .cube .f-left{transform:rotateY(-90deg) translateZ(86px);}
  .save-bar{position:fixed;left:0;right:0;bottom:0;padding:10px 14px;background:var(--card);border-top:1px solid var(--border);display:none;}
  .save-bar.show{display:block;}
</style>
</head>
<body>
<header><h1>Letecký stabilizátor</h1><div class="fwline" id="hdr-fw">FW: -</div></header>
<div class="tabbar">
  <button id="tabPrev" class="tab-arrow" aria-label="Předchozí záložka">‹</button>
  <div id="tabLabel" class="tab-label">Stav</div>
  <button id="tabNext" class="tab-arrow" aria-label="Další záložka">›</button>
</div>

<section id="status">
  <div class="card">
    <h2>Live stav</h2>
    <div class="status-grid">
      <div class="stat"><div class="l">Spojení</div><div class="v" id="st-link">-</div></div>
      <div class="stat"><div class="l">Režim</div><div class="v" id="st-mode">-</div></div>
      <div class="stat"><div class="l">Roll / Pitch</div><div class="v" id="st-attitude">-</div></div>
      <div class="stat"><div class="l">Výška</div><div class="v" id="st-alt">-</div></div>
      <div class="stat"><div class="l">Stoupání</div><div class="v" id="st-climb">-</div></div>
      <div class="stat"><div class="l">Systémový stav</div><div class="v" id="st-sys">-</div></div>
      <div class="stat"><div class="l">IMU</div><div class="v" id="st-imu">-</div></div>
      <div class="stat"><div class="l">Baro</div><div class="v" id="st-baro">-</div></div>
      <div class="stat"><div class="l">Kompas (heading)</div><div class="v" id="st-heading">-</div></div>
      <div class="stat"><div class="l">I2C sběrnice</div><div class="v" id="st-i2c">-</div></div>
      <div class="stat"><div class="l">Baterie (ADC GP0)</div><div class="v" id="st-batt">-</div></div>
      <div class="stat"><div class="l">Baterie (Matek)</div><div class="v" id="st-mbatt">-</div></div>
      <div class="stat"><div class="l">Volná RAM (min)</div><div class="v" id="st-heap">-</div></div>
    </div>
    <div class="hint">Aktualizuje se každou sekundu.</div>
  </div>
  <div class="card">
    <h2>Test na zemi</h2>
    <div class="row"><label>Nevypínat WiFi</label><span class="v" id="st-wifikeep">-</span></div>
    <button id="btn-wifikeep">Zapnout</button>
    <div class="hint">Dokud je zapnuto, WiFi se nevypne po 5 minutách ani při throttle nad 15 % - pro test motoru a serv z UI. Platí jen do vypnutí modulu, po zapnutí je vždy vypnuto. Před letem vypnout.</div>
  </div>
  <div class="card">
    <h2>Měření napětí baterie</h2>
    <div id="batt-toggle"></div>
    <div class="hint" id="batt-auto-hint"></div>
    <div id="batt-divider"></div>
    <div class="hint" id="batt-max-hint"></div>
    <div class="hint">Odporový dělič na GP0: Vbat → R1 → (ADC pin) → R2 → GND. Zadejte skutečné hodnoty použitých rezistorů v kΩ - podle nich se přepočítává naměřené napětí. Výchozí 10k/1k pokryje až ~34 V (6S s rezervou).</div>
  </div>
</section>

<section id="channels">
  <div class="card"><h2>Vstupní protokol</h2><div id="rx-protocol"></div>
    <div class="hint">SBUS umožní připojit i jiné typy přijímačů, ale bez telemetrie zpět. Změna se projeví okamžitě.</div>
  </div>
  <div class="card"><h2>Výstupní režim (aileron L/R, elevator, rudder)</h2><div id="output-mode"></div>
    <div class="hint">"Konvertor (CRSF)" = jako dosud, CRSF rámec na Matek CRSF→PWM převodník. "Přímé PWM" = 4 servo výstupy přímo z modulu (GP2, GP3, GP5, GP6), Matek převodník se pro serva vůbec nepoužívá - jen přepojíte serva na tyto piny místo do převodníku. Kanál 3 (throttle/ESC na GP4) funguje NEZÁVISLE na této volbě, viz níže. <b>Změna vyžaduje restart modulu</b> (proběhne automaticky po uložení).</div>
  </div>
  <div class="card"><h2>Výstup ESC (throttle, kanál 3, GP4)</h2><div id="dshot-out"></div>
    <div class="hint">Nezávislé na výstupním režimu výše. "Standardní PWM" = běžný servo/ESC signál (50Hz) přímo z modulu. "DShot300/600" = digitální signál pro ESC s DShot vstupem. Použijte JEN jeden fyzický vodič k ESC podle zvoleného režimu (buď Matek PWM6, pokud je zvolen "Konvertor" výše, nebo tento pin GP4). Vše jednosměrné, bez zpětné (eRPM) telemetrie.</div>
  </div>
  <div class="card"><h2>Mapování kanálů (1-16)</h2><div id="ch-map"></div></div>
  <div class="hint" style="text-align:center;margin:-4px 0 8px">Živý monitor přijatých hodnot je v záložce "Monitor".</div>
  <div class="card"><h2>Režim CH7 (3-poloha)</h2><div id="mode-map"></div></div>
  <div class="card"><h2>Naučené koncové výchylky (%)</h2><div id="endpoints"></div>
    <div class="hint">Vyplní se kalibrací gimbalů (záložka Kalibrace), zde jen doladění.</div>
  </div>
</section>

<section id="monitor">
  <div class="card">
    <h2>Živý monitor kanálů</h2>
    <div class="row"><label>Přijímač</label><span class="v" id="mon-link">-</span></div>
    <div class="row"><label>Syrové bajty od RX (celkem)</label><span class="val" id="mon-bytes">-</span></div>
    <div class="hint" id="mon-bytes-hint"></div>
    <div id="mon-channels"></div>
    <div class="hint">Surové hodnoty přijaté od RX (-100..100), PŘED úpravou stabilizací. Popisky odpovídají aktuálnímu mapování kanálů (záložka Kanály). Obnovuje se 5x/s.</div>
  </div>
</section>

<section id="gains">
  <div class="card"><h2>Gainy a inverze</h2><div id="gains-list"></div></div>
</section>

<section id="altlimit">
  <div class="card"><h2>Maximální letová výška</h2><div id="altlimit-list"></div></div>
</section>

<section id="failsafe">
  <div class="card"><h2>Failsafe (ztráta spojení)</h2><div id="failsafe-list"></div></div>
</section>

<section id="calib">
  <div class="card">
    <h2>Selfcheck (vyrovnání nulových referencí)</h2>
    <div class="row"><label>Kalibrace platná</label><span class="badge" id="cal-selfcheck">-</span></div>
    <div class="row"><label>Aktuální fáze</label><span class="val" id="cal-scphase">-</span></div>
    <div class="hint">Jen vyrovnání referenční orientace, nulového driftu gyra a nulové výšky - NEOBSAHUJE kalibraci gimbalů (ta je samostatně níže). Spouští se přepínačem CH9 NEBO tlačítkem níže - v obou případech jen když je throttle na -100 (motor vypnutý). Model musí stát vodorovně a v klidu na zemi po celou dobu (~5 s).</div>
    <button id="btn-selfcheck-start">Spustit selfcheck ručně</button>
  </div>
  <div class="card">
    <h2>Kalibrace koncových výchylek gimbalů</h2>
    <div class="hint">Samostatný průvodce - KAŽDÝ gimbal (aileron L, aileron R, elevator, rudder) se kalibruje zvlášť, bez časového limitu. Vyžaduje throttle na -100 pro spuštění; po celou dobu průvodce se nic neposílá na PWM převodník ani DShot, takže throttle stick může při manipulaci s rudder (sdílí packu na mode-2 vysílači) klidně mírně vybočit.</div>
    <div id="gimbal-cal-wizard">
      <button id="btn-gimbal-cal-start">Spustit kalibraci gimbalů</button>
    </div>
  </div>
  <div class="card">
    <h2>6-bodová kalibrace akcelerometru</h2>
    <div class="row"><label>Kalibrace platná</label><span class="badge" id="cal-accel">-</span></div>
    <div id="accel-wizard">
      <button id="btn-accel-start">Spustit kalibraci</button>
    </div>
  </div>
  <div class="card">
    <h2>Kalibrace magnetometru (kompas)</h2>
    <div class="row"><label>Kalibrace platná</label><span class="badge" id="cal-mag">-</span></div>
    <div id="mag-wizard">
      <div class="hint">Po spuštění cca 20 s volně otáčejte senzorem ve všech směrech (nejlépe "osmičkou"), ať pokryjete co nejvíc orientací.</div>
      <button id="btn-mag-start">Spustit kalibraci</button>
    </div>
  </div>
  <div class="card">
    <h2>Orientace magnetometru vůči akcelerometru</h2>
    <div id="mag-remap"></div>
    <div class="hint">HMC5883L na GY-86 desce bývá pootočený vůči MPU-6050. Výchozí (+X/+Y/+Z = identita) je jen odhad - upravte podle skutečného chování headingu v záložce Orientace (otočte senzor doleva/doprava a sledujte, jestli se yaw točí správným směrem).</div>
  </div>
  <div class="card">
    <h2>Nulování výšky</h2>
    <div class="row"><label>Aktuální výška</label><span class="val" id="cal-alt">-</span></div>
    <button id="btn-zero-alt">Vynulovat výšku teď</button>
    <div class="hint">Výška se automaticky nuluje při zapnutí modulu (aktuální tlak = 0 m). Toto tlačítko ji přenuluje kdykoli ručně - dočasné, netýká se persistentní reference ze selfcheck.</div>
  </div>
</section>

<section id="servotest">
  <div class="card">
    <h2>Test serv</h2>
    <div class="hint">Jen na zemi! Dokud je aktivní, přepíše se výstup aileron L/R, elevator a rudder na hodnoty níže - normální mix od gimbalů i stabilizace se ignoruje. Throttle se tímto NIKDY nemění. Failsafe a výškový strop mají i tak přednost na rudder. Odchod ze záložky test automaticky vypne.</div>
    <div class="row"><label>Aktivní</label><div class="toggle"><input type="checkbox" id="st-active"><span></span></div></div>
    <div class="row"><label>Aileron L</label><input type="range" min="-100" max="100" step="1" value="0" id="st-aL"><span class="val" id="st-aL-v">0</span></div>
    <div class="row"><label>Aileron R</label><input type="range" min="-100" max="100" step="1" value="0" id="st-aR"><span class="val" id="st-aR-v">0</span></div>
    <div class="row"><label>Elevator</label><input type="range" min="-100" max="100" step="1" value="0" id="st-el"><span class="val" id="st-el-v">0</span></div>
    <div class="row"><label>Rudder</label><input type="range" min="-100" max="100" step="1" value="0" id="st-ru"><span class="val" id="st-ru-v">0</span></div>
    <button id="st-center" class="secondary">Vše na střed (0)</button>
  </div>
</section>

<section id="orient">
  <div class="card">
    <h2>Orientace senzoru (živě)</h2>
    <div id="orient-gate" class="hint">Vyžaduje dokončenou 6-bodovou kalibraci akcelerometru (záložka Kalibrace).</div>
    <div id="orient-viz" style="display:none">
      <div class="cube-stage" id="orient-cube-stage"></div>
      <div class="hint">3D rekonstrukce GY-86 (poměr stran 21.5×16.8×2mm), osy X/Y dle potisku na desce - orientační, ne pixelová kopie fotky. Nakloňte/otočte fyzický senzor a ověřte, že se model natáčí stejným směrem. Yaw (Z) je odvozen z nekalibrovaného kompasu - relativní otočení by mělo sedět, absolutní směr ne nutně.</div>
      <div class="row"><label>Roll</label><span class="val" id="orient-roll">-</span></div>
      <div class="row"><label>Pitch</label><span class="val" id="orient-pitch">-</span></div>
      <div class="row"><label>Yaw (heading, nekalibrováno)</label><span class="val" id="orient-yaw">-</span></div>
      <div style="display:flex;justify-content:center;padding:8px 0 4px">
        <svg viewBox="0 0 120 120" width="140" height="140">
          <circle cx="60" cy="60" r="54" fill="#0f1319" stroke="#2a323f" stroke-width="2"/>
          <line x1="60" y1="10" x2="60" y2="22" stroke="#4a5568" stroke-width="3"/>
          <text x="60" y="102" font-size="9" fill="#8a94a3" text-anchor="middle">FIX = příď senzoru (nahoře)</text>
          <g id="compassNeedle">
            <line x1="60" y1="60" x2="60" y2="18" stroke="#3d8bfd" stroke-width="3"/>
            <text x="60" y="14" font-size="13" font-weight="700" fill="#3d8bfd" text-anchor="middle">N</text>
          </g>
          <circle cx="60" cy="60" r="3" fill="#e8ecf1"/>
        </svg>
      </div>
      <div class="hint">Šedá značka nahoře je pevná - vždy představuje "příď" senzoru (stejný fixní směr jako natočení krychle nahoře, bez yaw). Modrá šipka "N" ukazuje, kde je teď sever vůči této pevné značce - otočíte-li senzor tak, aby ukazoval na sever (heading = 0°), šipka N musí mířit přesně nahoru, na fixní značku. Pokud míří jinam, prohoďte/otočte mag_remap v záložce Kalibrace.</div>
    </div>
  </div>
</section>

<section id="ota">
  <div class="card">
    <h2>Aktualizace firmware přes web UI</h2>
    <div class="row"><label>Aktuálně nahraná verze</label><span class="val" id="ota-version">-</span></div>
    <div class="row"><label>Oddíl / běží</label><span class="val" id="ota-partition">-</span></div>
    <div class="hint">Datum a čas kompilace běžícího firmware. Každá úspěšná aktualizace přes WiFi přepne oddíl (app0 ↔ app1), takže je nahrání poznat i u stejného souboru.</div>
    <div class="hint">Nahrajte balíček <code>build/ota/FlightControler-…bin</code> (nebo <code>build/firmware.ino.bin</code>), NE <code>.merged.bin</code> - ten je jen pro nahrání přes USB.</div>
    <input type="file" id="ota-file" accept=".bin">
    <button id="ota-upload">Nahrát a flashnout</button>
    <div class="hint" id="ota-status"></div>
  </div>
</section>

<div class="save-bar" id="saveBar">
  <button id="saveBtn">Uložit nastavení</button>
</div>

<script>
const $=s=>document.querySelector(s);
let settings={}, limits={}, dirty=false;
let magWizardWasRunning=false;
let gimbalCalWasRunning=false;
let lastRxByteCount=-1; // -1 = jeste nenacteno, aby prvni poll neukazal falesne "prestalo rust"

function markDirty(){dirty=true;$('#saveBar').classList.add('show');}

const TABS=[
  {id:'status',label:'Stav'},
  {id:'channels',label:'Kanály'},
  {id:'monitor',label:'Monitor'},
  {id:'gains',label:'Gainy'},
  {id:'altlimit',label:'Výška'},
  {id:'failsafe',label:'Failsafe'},
  {id:'calib',label:'Kalibrace'},
  {id:'servotest',label:'Test serv'},
  {id:'orient',label:'Orientace'},
  {id:'ota',label:'FW update'},
];
let tabIndex=0;
let pollTimer=null;
function setPollRate(ms){
  if(pollTimer) clearInterval(pollTimer);
  pollTimer=setInterval(pollStatus,ms);
}
function showTab(i){
  const prevId = TABS[tabIndex] ? TABS[tabIndex].id : null;
  tabIndex=(i+TABS.length)%TABS.length;
  document.querySelectorAll('section').forEach(s=>s.classList.remove('active'));
  $('#'+TABS[tabIndex].id).classList.add('active');
  $('#tabLabel').textContent=TABS[tabIndex].label;
  // Bezpecnostni pojistka - odchod ze zalozky testu serv jej automaticky
  // deaktivuje, aby nezustal aktivni test zapomenut na pozadi.
  if(prevId==='servotest' && TABS[tabIndex].id!=='servotest'){
    const chk=document.getElementById('st-active');
    if(chk && chk.checked){ chk.checked=false; sendServoTest(); }
  }
  // Rychlé dotazování (10x/s) jen na zivych zalozkach, ktere to
  // potrebuji - jinak zbytecne zatezuje jediny (synchronni) webserver
  // ESP32 a zpomaluje odezvu tlacitek/nastaveni na ostatnich zalozkach.
  const live = (TABS[tabIndex].id==='monitor' || TABS[tabIndex].id==='orient' || TABS[tabIndex].id==='calib');
  setPollRate(live ? 100 : 1000);
}
$('#tabPrev').addEventListener('click',()=>showTab(tabIndex-1));
$('#tabNext').addEventListener('click',()=>showTab(tabIndex+1));

function chLabel(n){
  const map=[['ch_throttle','Throttle'],['ch_aileronL','Aileron L'],['ch_aileronR','Aileron R'],
    ['ch_elevator','Elevator'],['ch_rudder','Rudder'],['ch_mode','CH7 režim'],
    ['ch_emergency','CH8 nouzová'],['ch_selfcheck','CH9 selfcheck']];
  for(const [k,l] of map){ if(settings[k]==n) return 'CH'+n+' · '+l; }
  return 'CH'+n;
}
function chBarRow(n,v){
  const c=Math.max(-100,Math.min(100,v));
  const fillLeft = c>=0 ? 50 : 50+c/2;
  const fillWidth = Math.abs(c)/2;
  return '<div class="chbar-row"><div class="chbar-label">'+chLabel(n)+'</div>'+
    '<div class="chbar-wrap"><div class="chbar-mid"></div><div class="chbar-fill" style="left:'+fillLeft+'%;width:'+fillWidth+'%"></div></div>'+
    '<div class="chbar-val">'+v+'</div></div>';
}

function sliderRow(key,label,step,unit){
  const lim=limits[key]||[0,1];
  const v=settings[key];
  return `<div class="row"><label>${label}</label>
    <input type="range" min="${lim[0]}" max="${lim[1]}" step="${step}" value="${v}" data-key="${key}" oninput="onNum(this)">
    <span class="val" id="v_${key}">${v}${unit||''}</span></div>`;
}
function toggleRow(key,label){
  const v=settings[key];
  return `<div class="row"><label>${label}</label><div class="toggle">
    <input type="checkbox" data-key="${key}" ${v?'checked':''} onchange="onBool(this)"><span></span></div></div>`;
}
function numRow(key,label,min,max,unit,step){
  const v=settings[key];
  return `<div class="row"><label>${label}</label>
    <input type="number" min="${min}" max="${max}" step="${step||'any'}" value="${v}" data-key="${key}" onchange="onNum(this)">
    <span class="val">${unit||''}</span></div>`;
}
function selectRow(key,label,options){
  const v=settings[key];
  let opts=options.map(o=>`<option value="${o.v}" ${o.v==v?'selected':''}>${o.l}</option>`).join('');
  return `<div class="row"><label>${label}</label><select data-key="${key}" onchange="onNum(this)">${opts}</select></div>`;
}
window.onNum=function(el){
  const k=el.dataset.key;
  const v=parseFloat(el.value);
  settings[k]=v;
  const vs=document.getElementById('v_'+k);
  if(vs) vs.textContent=v;
  updateBattMaxHint();
  markDirty();
};

function renderBattery(){
  $('#batt-toggle').innerHTML = toggleRow('batt_adc_enabled','Měření zapnuto');
  $('#batt-auto-hint').textContent = 'Vlastní měření ESP32 přes dělič na GP0, nezávislé na výstupním režimu. Napětí od Matek převodníku (jeho telemetrie) se v záložce Stav zobrazuje zvlášť. Pokud dělič není zapojený, měření vypněte - plovoucí pin ukazuje nesmyslnou hodnotu.';
  $('#batt-divider').innerHTML =
    numRow('batt_r1','R1 (horní, k baterii)',0,1000,' kΩ')+
    numRow('batt_r2','R2 (dolní, k zemi)',0.1,1000,' kΩ');
  updateBattMaxHint();
}
function updateBattMaxHint(){
  const hint=$('#batt-max-hint');
  if(!hint) return;
  const r1=settings['batt_r1']||0, r2=(settings['batt_r2']&&settings['batt_r2']>0.01)?settings['batt_r2']:0.01;
  const maxV = 3.1 * (r1+r2)/r2; // 3.1V ~ bezpecna horni mez ADC pinu ESP32 (max 3.3V)
  hint.textContent = 'Podporovaný rozsah s tímto děličem: cca 0–'+maxV.toFixed(1)+' V (pro 6S je potřeba mít maximum nad ~25,2 V).';
}
window.onBool=function(el){
  settings[el.dataset.key]=el.checked;
  markDirty();
};

function renderChannels(){
  $('#rx-protocol').innerHTML = selectRow('input_protocol','Vstupní protokol',
    [{v:0,l:'CRSF (s telemetrií)'},{v:1,l:'SBUS (bez telemetrie)'}]);

  $('#output-mode').innerHTML = selectRow('output_mode','Režim',
    [{v:0,l:'Konvertor (CRSF na Matek)'},{v:1,l:'Přímé PWM (GP2/GP3/GP5/GP6)'}]);

  $('#dshot-out').innerHTML = selectRow('dshot_mode','Režim',
    [{v:0,l:'Vypnuto'},{v:1,l:'DShot300'},{v:2,l:'DShot600'},{v:3,l:'Standardní PWM'}]) +
    toggleRow('dshot_reversed','Obrácený směr otáčení (jen DShot)');

  const map=[['ch_throttle','Throttle'],['ch_aileronL','Aileron L'],['ch_aileronR','Aileron R'],
    ['ch_elevator','Elevator'],['ch_rudder','Rudder'],['ch_mode','CH7 režim'],
    ['ch_emergency','CH8 nouzová stab.'],['ch_selfcheck','CH9 selfcheck']];
  $('#ch-map').innerHTML=map.map(([k,l])=>numRow(k,l,1,16,'')).join('');

  const modeOpts=[{v:0,l:'Vypnuto'},{v:1,l:'Plná stabilizace'},{v:2,l:'Výška a náklon'}];
  $('#mode-map').innerHTML =
    selectRow('mode_low','Pozice -100',modeOpts)+
    selectRow('mode_mid','Pozice 0',modeOpts)+
    selectRow('mode_high','Pozice +100',modeOpts);

  const axes=[['aL','Aileron L'],['aR','Aileron R'],['el','Elevator'],['ru','Rudder']];
  $('#endpoints').innerHTML=axes.map(([k,l])=>
    numRow('ep_min_'+k,l+' min',-100,100,'%')+numRow('ep_max_'+k,l+' max',-100,100,'%')
  ).join('');
}

function renderMagRemap(){
  const opts=[{v:1,l:'+X (surová osa 0)'},{v:-1,l:'-X (surová osa 0)'},
    {v:2,l:'+Y (surová osa 1)'},{v:-2,l:'-Y (surová osa 1)'},
    {v:3,l:'+Z (surová osa 2)'},{v:-3,l:'-Z (surová osa 2)'}];
  $('#mag-remap').innerHTML =
    selectRow('mag_remap_x','Logická X',opts)+
    selectRow('mag_remap_y','Logická Y',opts)+
    selectRow('mag_remap_z','Logická Z',opts);
}

function renderGains(){
  $('#gains-list').innerHTML =
    toggleRow('has_ailerons','Model má ailerony')+
    '<div class="hint">Vypnuto = model bez aileronů (jen rudder+elevator, typicky cvičné/kluzáky s velkým V dihedry). Roll korekce se pak neposílá na aileronL/R, ale místo toho se přimíchá do rudder podle gainu níže.</div>'+
    sliderRow('gain_rudder','Gain rudder',0.05)+
    sliderRow('gain_elevator','Gain elevator',0.05)+
    sliderRow('gain_aileron','Gain aileron (L+R)',0.05)+
    sliderRow('gain_roll_to_rudder','Gain roll→rudder (jen bez aileronů)',0.05)+
    sliderRow('kd_angle','Kd (tlumení)',0.02)+
    toggleRow('rev_aL','Inverze aileron L')+
    toggleRow('rev_aR','Inverze aileron R')+
    toggleRow('rev_el','Inverze elevator')+
    toggleRow('rev_ru','Inverze rudder');
}

function renderAltLimit(){
  $('#altlimit-list').innerHTML =
    toggleRow('alt_limit_enabled','Aktivní')+
    sliderRow('max_altitude_m','Max. výška',5,' m')+
    sliderRow('k_alt','Zesílení měkkého stropu (Kalt)',0.05)+
    sliderRow('alt_climb_thresh','Práh stoupání',0.5,' m/s')+
    sliderRow('alt_time_budget','Časový rámec sestupu',1,' s')+
    sliderRow('kp_descent','Adaptace úhlu (Kp)',0.02)+
    sliderRow('rudder_alt_limit','Rudder pro ~40m kruh',2,' %')+
    sliderRow('alt_hysteresis','Hystereze návratu',1,' m');
}

function renderFailsafe(){
  $('#failsafe-list').innerHTML =
    toggleRow('failsafe_enabled','Aktivní')+
    sliderRow('failsafe_pitch','Nose-down úhel',0.5,' °')+
    sliderRow('rudder_failsafe','Rudder kroužení',1,' %')+
    sliderRow('failsafe_thr_cap','Strop throttle',1,' %')+
    sliderRow('failsafe_thr_to','Timeout throttle',1,' s')+
    selectRow('baro_rate_hz','Perioda telemetrie výšky',[{v:1,l:'1 Hz'},{v:5,l:'5 Hz'},{v:10,l:'10 Hz'}]);
}

function loadAll(){
  Promise.all([fetch('/api/param_limits').then(r=>r.json()), fetch('/api/settings').then(r=>r.json())])
    .then(([l,s])=>{limits=l; settings=s; renderChannels(); renderGains(); renderAltLimit(); renderFailsafe(); renderMagRemap(); renderBattery(); dirty=false; $('#saveBar').classList.remove('show');});
  loadVersion().catch(()=>{});
}

let versionLoaded=false, linkToModule=true;
function fmtUptime(s){return s<120?s+' s':(s<7200?Math.round(s/60)+' min':(s/3600).toFixed(1)+' h');}
function loadVersion(){
  return fetch('/api/version',{cache:'no-store'}).then(r=>r.json()).then(v=>{
    $('#ota-version').textContent=v.build;
    $('#ota-partition').textContent=(v.partition||'?')+' / '+fmtUptime(v.uptimeS||0);
    const h=$('#hdr-fw'); h.classList.remove('off');
    h.textContent='FW '+v.build+' · '+(v.partition||'?')+(v.chipId?' · modul '+v.chipId:'');
    versionLoaded=true;
    return v;
  });
}
// Po úspěšném nahrání počká na restart modulu a ověří, že běží z druhého
// oddílu (OTA ho vždy přepne). Modul je při restartu ~2-5 s nedostupný,
// u telefonu se navíc může na chvíli odpojit WiFi.
function otaWaitForReboot(before){
  const t0=Date.now();
  const tick=()=>{
    const el=(Date.now()-t0)/1000|0;
    if(el>90){$('#ota-status').textContent='Modul neodpovídá ani po 90 s. Zkontrolujte připojení k WiFi modulu a obnovte stránku.';return;}
    loadVersion().then(v=>{
      if(v.uptimeS>el+5){ // ještě starý běh (restart zatím neproběhl)
        $('#ota-status').textContent='Čekám na restart modulu... '+el+' s';setTimeout(tick,1000);return;
      }
      const ok=v.partition!==before.partition;
      $('#ota-status').textContent=ok
        ? '✓ Hotovo - modul běží z nového firmware: '+v.build+' (oddíl '+v.partition+').'
        : '⚠ Modul se restartoval, ale běží ze stejného oddílu ('+v.partition+') - nový firmware se nespustil, běží původní.';
    }).catch(()=>{
      $('#ota-status').textContent='Čekám na restart modulu... '+el+' s (při odpojení se připojte znovu k WiFi modulu)';
      setTimeout(tick,1500);
    });
  };
  setTimeout(tick,2000);
}

$('#saveBtn').addEventListener('click',()=>{
  fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(settings)})
    .then(r=>r.json()).then(s=>{settings=s; dirty=false; $('#saveBar').classList.remove('show'); loadAll();});
});

function fmtLink(ok){return ok?'<span class="badge ok">OK</span>':'<span class="badge bad">Ztraceno</span>';}
function fmtSys(s){const m=['Normal','Selfcheck','Failsafe','Výškový limit'];return m[s]||s;}
function fmtMode(m){return ['Vypnuto','Plná stabilizace','Výška a náklon'][m]||m;}

function pollStatus(){
  fetch('/api/telemetry').then(r=>r.json()).then(t=>{
    // spojení s modulem obnoveno (restart po aktualizaci, návrat WiFi) -> znovu načíst verzi FW
    if(!linkToModule||!versionLoaded){linkToModule=true; loadVersion().catch(()=>{});}
    $('#st-link').innerHTML=fmtLink(t.crsfLinkOk);
    $('#st-mode').textContent=fmtMode(t.flightMode);
    $('#st-attitude').textContent=t.rollDeg.toFixed(1)+' / '+t.pitchDeg.toFixed(1)+' °';
    $('#st-alt').textContent=t.altitudeM.toFixed(1)+' m';
    $('#st-climb').textContent=t.climbRateMs.toFixed(1)+' m/s';
    $('#st-sys').textContent=fmtSys(t.sysState);
    wifiKeepOn=!!t.wifiKeepOn;
    $('#st-wifikeep').textContent=wifiKeepOn?'ZAPNUTO':'vypnuto';
    $('#btn-wifikeep').textContent=wifiKeepOn?'Vypnout':'Zapnout';
    $('#st-imu').innerHTML=t.imuOk?'<span class="badge ok">OK</span>':'<span class="badge bad">Chyba</span>';
    $('#st-baro').innerHTML=t.baroOk?'<span class="badge ok">OK</span>':'<span class="badge bad">Chyba</span>';
    $('#st-heading').textContent=t.headingValid?t.headingDeg.toFixed(0)+'°':'-';
    $('#st-i2c').innerHTML=t.i2cHealthy?'<span class="badge ok">OK</span>':'<span class="badge warn">Recovery</span>';
    $('#st-batt').textContent=t.battActive?(t.battVoltage.toFixed(2)+' V'):'Vypnuto';
    $('#st-mbatt').textContent=!t.matekBattValid?'—':
      (t.matekBattVoltage.toFixed(1)+' V'+(t.matekBattCurrent>0?' / '+t.matekBattCurrent.toFixed(1)+' A':'')+
       (t.matekBattCapacityMah>0?' / '+t.matekBattCapacityMah+' mAh':''));
    if(t.heapFree!==undefined)$('#st-heap').textContent=Math.round(t.heapFree/1024)+' kB ('+Math.round(t.heapMin/1024)+')';
    $('#cal-selfcheck').outerHTML='<span class="badge '+(t.selfcheckValid?'ok':'warn')+'" id="cal-selfcheck">'+(t.selfcheckValid?'ANO':'NE')+'</span>';
    $('#cal-accel').outerHTML='<span class="badge '+(t.accelValid?'ok':'warn')+'" id="cal-accel">'+(t.accelValid?'ANO':'NE')+'</span>';
    const scNames=['Nečinný','Referenční fáze','Krátké pípnutí'];
    $('#cal-scphase').textContent=scNames[t.selfcheckPhase]||t.selfcheckPhase;
    $('#cal-mag').outerHTML='<span class="badge '+(t.magValid?'ok':'warn')+'" id="cal-mag">'+(t.magValid?'ANO':'NE')+'</span>';
    const GIMBAL_AXIS_NAMES=['Aileron L','Aileron R','Elevator','Rudder'];
    if(t.gimbalCalState===1){ // GIMBAL_CAL_CAPTURING
      gimbalCalWasRunning=true;
      const isLast = t.gimbalCalStep>=GIMBAL_AXIS_NAMES.length-1;
      $('#gimbal-cal-wizard').innerHTML =
        '<div class="wizard-orient">Vychylte gimbal <b>'+GIMBAL_AXIS_NAMES[t.gimbalCalStep]+'</b><br>do obou krajních poloh (libovolně dlouho).</div>'+
        '<div class="row"><label>Zaznamenané min / max</label><span class="val">'+t.gimbalCalMinPercent+'% / '+t.gimbalCalMaxPercent+'%</span></div>'+
        '<button id="btn-gimbal-cal-next">'+(isLast?'Uložit a dokončit':'Uložit a další osa')+'</button>'+
        '<button id="btn-gimbal-cal-cancel" class="secondary">Zrušit</button>';
      bindGimbalCalActiveButtons();
    } else if(gimbalCalWasRunning && t.gimbalCalState===0){
      gimbalCalWasRunning=false;
      $('#gimbal-cal-wizard').innerHTML='<div class="hint">Kalibrace gimbalů ukončena (potvrzené osy jsou uložené).</div><button id="btn-gimbal-cal-start">Spustit znovu</button>';
      bindGimbalCalStartButton();
    }
    $('#cal-alt').textContent=t.altitudeM.toFixed(1)+' m';
    if(t.magCalState===1){ // MAG_CAL_RUNNING
      $('#mag-wizard').innerHTML='<div class="wizard-orient">Otáčejte senzorem ve všech směrech...<br><b>'+Math.ceil(t.magCalRemainingMs/1000)+' s</b> zbývá</div>';
    } else if(magWizardWasRunning && t.magCalState===2){ // prave dobehlo -> MAG_CAL_DONE
      $('#mag-wizard').innerHTML='<div class="hint">Kalibrace dokončena a uložena.</div><button id="btn-mag-start">Spustit znovu</button>';
      bindMagStartButton();
    }
    magWizardWasRunning = (t.magCalState===1);

    if(t.channels){
      $('#mon-link').innerHTML = t.haveChannels ? fmtLink(t.crsfLinkOk) : '<span class="badge warn">Žádná data od RX</span>';
      $('#mon-channels').innerHTML = t.channels.map((v,i)=>chBarRow(i+1,v)).join('');
      $('#mon-bytes').textContent = t.rxByteCount;
      const growing = t.rxByteCount > lastRxByteCount;
      lastRxByteCount = t.rxByteCount;
      $('#mon-bytes-hint').textContent = t.rxByteCount===0
        ? 'Stále 0 - po drátu nechodí vůbec nic. Zkontrolujte zapojení (TX/RX křížem) a napájení přijímače.'
        : (growing ? 'Roste - data po drátu chodí. Pokud kanály přesto neukazují validní hodnoty, zkontrolujte nastavení protokolu (CRSF/SBUS) a rychlost.'
                   : 'Přestalo růst - data přestala chodit (přijímač se odpojil/ztratil napájení, nebo se přestal měnit vstupní tok).');
    }

    if(t.accelValid){
      $('#orient-gate').style.display='none';
      $('#orient-viz').style.display='block';
      $('#orient-roll').textContent=t.rollDeg.toFixed(1)+'°';
      $('#orient-pitch').textContent=t.pitchDeg.toFixed(1)+'°';
      $('#orient-yaw').textContent=t.headingValid?t.headingDeg.toFixed(0)+'°':'—';
      const cube=document.getElementById('orientCube');
      // Roll = otáčení kolem osy X (svislá na kostce) -> CSS rotateY.
      // Pitch = otáčení kolem osy Y (vodorovná na kostce) -> CSS rotateX.
      // Yaw = heading z (nekalibrovaného) kompasu -> CSS rotateZ, jen
      // pokud je k dispozici platný vzorek. Znaménka jsou nejlepší odhad
      // z fotky desky - pokud se model natáčí opačně, prohodit zde.
      const yawPart = t.headingValid ? (' rotateZ('+(-t.headingDeg)+'deg)') : '';
      if(cube) cube.style.transform='rotateX('+(-t.pitchDeg)+'deg) rotateY('+t.rollDeg+'deg)'+yawPart;
      const needle=document.getElementById('compassNeedle');
      if(needle){
        needle.style.opacity = t.headingValid ? '1' : '0.25';
        needle.setAttribute('transform','rotate('+(t.headingValid?-t.headingDeg:0)+' 60 60)');
      }
    }else{
      $('#orient-gate').style.display='block';
      $('#orient-viz').style.display='none';
    }
  }).catch(()=>{
    if(linkToModule){linkToModule=false; const h=$('#hdr-fw'); h.classList.add('off'); h.textContent='Modul nedostupný - připojte se k WiFi FlightStabilizer-XXXX';}
  });
}
showTab(0); // nastaví i pocatecni pollovaci frekvenci dle zalozky
pollStatus();
loadAll();

// Vizualni potvrzeni kliknuti - dokud nedorazi odpoved, tlacitko ukazuje
// "Odesílám...", pak kratce zezelena s "Odesláno" a vrati se do puvodniho
// stavu. Bez tohohle neni videt, jestli klik vubec neco udelal.
function flashButton(btn, sentLabel){
  if(!btn) return;
  const orig=btn.textContent;
  btn.disabled=true;
  btn.textContent='Odesílám...';
  return ()=>{
    btn.classList.add('btn-sent');
    btn.textContent=sentLabel||'Odesláno ✓';
    setTimeout(()=>{btn.classList.remove('btn-sent'); btn.textContent=orig; btn.disabled=false;},1200);
  };
}

function postAction(action, btn){
  const done = flashButton(btn);
  fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:action})})
    .then(()=>{ if(done) done(); })
    .catch(()=>{ if(done) done(); });
}

$('#btn-accel-start').addEventListener('click',(e)=>{
  postAction('start_accel_cal', e.target);
  startAccelWizardUi();
});

$('#btn-selfcheck-start').addEventListener('click',(e)=>postAction('start_selfcheck', e.target));
$('#btn-zero-alt').addEventListener('click',(e)=>postAction('zero_altitude', e.target));
var wifiKeepOn=false;
$('#btn-wifikeep').addEventListener('click',(e)=>postAction(wifiKeepOn?'wifi_keep_off':'wifi_keep_on', e.target));

function sendServoTest(){
  const cmd={
    active: $('#st-active').checked,
    aileronL: parseInt($('#st-aL').value,10),
    aileronR: parseInt($('#st-aR').value,10),
    elevator: parseInt($('#st-el').value,10),
    rudder: parseInt($('#st-ru').value,10),
  };
  fetch('/api/servotest',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cmd)}).catch(()=>{});
}
['st-aL','st-aR','st-el','st-ru'].forEach(id=>{
  const el=document.getElementById(id);
  el.addEventListener('input',()=>{
    document.getElementById(id+'-v').textContent=el.value;
    if($('#st-active').checked) sendServoTest();
  });
});
$('#st-active').addEventListener('change',sendServoTest);
$('#st-center').addEventListener('click',(e)=>{
  ['st-aL','st-aR','st-el','st-ru'].forEach(id=>{
    document.getElementById(id).value=0;
    document.getElementById(id+'-v').textContent='0';
  });
  const done=flashButton(e.target,'Vynulováno ✓');
  if($('#st-active').checked) sendServoTest();
  if(done) setTimeout(done,150);
});

function bindMagStartButton(){
  const btn=document.getElementById('btn-mag-start');
  if(btn) btn.addEventListener('click',(e)=>postAction('start_mag_cal', e.target));
}
bindMagStartButton();

function bindGimbalCalStartButton(){
  const btn=document.getElementById('btn-gimbal-cal-start');
  if(btn) btn.addEventListener('click',(e)=>postAction('start_gimbal_cal', e.target));
}
bindGimbalCalStartButton();
function bindGimbalCalActiveButtons(){
  const next=document.getElementById('btn-gimbal-cal-next');
  if(next) next.addEventListener('click',(e)=>postAction('gimbal_cal_next_step', e.target));
  const cancel=document.getElementById('btn-gimbal-cal-cancel');
  if(cancel) cancel.addEventListener('click',(e)=>postAction('gimbal_cal_cancel', e.target));
}

const ORIENTS=['+X nahoru','-X nahoru','+Y nahoru','-Y nahoru','+Z nahoru','-Z nahoru'];
// Krok -> CSS transformace karty tak, aby vyznačená osa mířila nahoru
// (proti gravitaci). Prázdný řetězec = deska leží naplocho jako na
// referenční fotce (přední strana nahoru = +Z). Znaménka jsou nejlepší
// odhad dle fotek desky - řiďte se primárně textem a šipkami na kartě,
// natočení je jen vizuální pomůcka.
const STEP_TRANSFORMS=['rotateX(-90deg)','rotateX(90deg)','rotateY(-90deg)','rotateY(90deg)','',''];
function boardFrontSvg(){
  return '<svg viewBox="0 0 160 160">'+
    '<defs><marker id="arrX2" markerWidth="8" markerHeight="8" refX="4" refY="4" orient="auto"><path d="M0,0 L8,4 L0,8 Z" fill="#3d8bfd"/></marker>'+
    '<marker id="arrY2" markerWidth="8" markerHeight="8" refX="4" refY="4" orient="auto"><path d="M0,0 L8,4 L0,8 Z" fill="#e0524e"/></marker></defs>'+
    '<rect x="10" y="10" width="140" height="140" rx="10" fill="#0d3b1f" stroke="#1f6b3a" stroke-width="2"/>'+
    '<circle cx="26" cy="26" r="4" fill="#c9a227"/><circle cx="26" cy="134" r="4" fill="#c9a227"/>'+
    '<rect x="88" y="60" width="42" height="42" rx="3" fill="#181818" stroke="#4a4a4a"/>'+
    '<text x="109" y="79" font-size="7" fill="#ccc" text-anchor="middle">INVENSENSE</text>'+
    '<text x="109" y="88" font-size="7" fill="#ccc" text-anchor="middle">MPU-6050</text>'+
    '<line x1="60" y1="80" x2="60" y2="32" stroke="#3d8bfd" stroke-width="3" marker-end="url(#arrX2)"/>'+
    '<text x="66" y="30" font-size="12" fill="#3d8bfd">X</text>'+
    '<line x1="60" y1="80" x2="104" y2="80" stroke="#e0524e" stroke-width="3" marker-end="url(#arrY2)"/>'+
    '<text x="106" y="92" font-size="12" fill="#e0524e">Y</text>'+
    '<circle cx="60" cy="80" r="3" fill="#fff"/></svg>';
}
function boardBackSvg(){
  const pins=['VCC_IN','3.3V','GND','SCL','SDA','FSYNC','INTA','DRDY'];
  let rows=pins.map((p,i)=>'<circle cx="30" cy="'+(20+i*16)+'" r="4" fill="#c9a227"/><text x="42" y="'+(24+i*16)+'" font-size="9" fill="#ccc">'+p+'</text>').join('');
  return '<svg viewBox="0 0 160 160"><rect x="10" y="10" width="140" height="140" rx="10" fill="#152233" stroke="#33465c" stroke-width="2"/>'+rows+'</svg>';
}
// 3D kvádr (poměr stran dle reálných rozměrů GY-86, 21.5x16.8x2mm) -
// na rozdíl od ploché karty zůstávají i boční hrany (+-X, +-Y) viditelné
// při otočení o 90°, protože mají skutečnou (byť tenkou) plochu.
function boardCubeHtml(id){
  return '<div class="cube" id="'+id+'">'+
    '<div class="f f-front">'+boardFrontSvg()+'</div>'+
    '<div class="f f-back">'+boardBackSvg()+'</div>'+
    '<div class="f f-top">+X</div>'+
    '<div class="f f-bottom">-X</div>'+
    '<div class="f f-right">+Y</div>'+
    '<div class="f f-left">-Y</div>'+
  '</div>';
}
document.getElementById('orient-cube-stage').innerHTML = boardCubeHtml('orientCube');

function startAccelWizardUi(){
  let step=0;
  const el=$('#accel-wizard');
  function render(){
    if(step>=6){el.innerHTML='<div class="hint">Kalibrace dokončena a uložena.</div>';return;}
    el.innerHTML='<div class="wizard-orient">Natočte senzor: <b>'+ORIENTS[step]+'</b><br>a nechte modul v klidu.</div>'+
      '<div class="cube-stage" id="calCubeStage"></div>'+
      '<button id="btn-capture">Potvrdit a měřit (2 s)</button>';
    document.getElementById('calCubeStage').innerHTML = boardCubeHtml('calCube');
    document.getElementById('calCube').style.transform = STEP_TRANSFORMS[step];
    $('#btn-capture').addEventListener('click',()=>{
      fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'accel_cal_capture'})});
      el.innerHTML='<div class="wizard-orient">Měřím...</div>';
      setTimeout(()=>{step++;render();},2200);
    });
  }
  render();
}

$('#ota-upload').addEventListener('click',()=>{
  const f=$('#ota-file').files[0];
  if(!f){$('#ota-status').textContent='Vyberte soubor .bin';return;}
  const fd=new FormData(); fd.append('firmware',f);
  const before={partition:($('#ota-partition').textContent||'').split(' ')[0]};
  const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota');
  xhr.timeout=120000;
  xhr.upload.addEventListener('progress',(e)=>{
    if(e.lengthComputable){
      const pct=Math.round(e.loaded/e.total*100);
      $('#ota-status').textContent='Nahrávám... '+pct+'% ('+e.loaded+' / '+e.total+' B)';
    } else {
      $('#ota-status').textContent='Nahrávám... ('+e.loaded+' B)';
    }
  });
  xhr.addEventListener('load',()=>{
    $('#ota-status').textContent='HTTP '+xhr.status+': '+xhr.responseText;
    if(xhr.status===200) otaWaitForReboot(before);
  });
  xhr.addEventListener('error',()=>{
    $('#ota-status').textContent='Chyba přenosu (spojení přerušeno) - zkuste znovu, případně blíž k modulu.';
  });
  xhr.addEventListener('timeout',()=>{
    $('#ota-status').textContent='Chyba přenosu - vypršel časový limit.';
  });
  xhr.addEventListener('abort',()=>{
    $('#ota-status').textContent='Přenos zrušen.';
  });
  $('#ota-status').textContent='Nahrávám... 0%';
  xhr.send(fd);
});
</script>
</body>
</html>
)HTMLPAGE";
