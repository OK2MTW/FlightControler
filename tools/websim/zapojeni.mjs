// Schéma zapojení pro wiki: vlastní kresba modulů propojených barevnými vodiči.
// Výstup: wiki/img/zapojeni.svg (zdroj) a wiki/img/zapojeni.png (pro wiki).
//
//   node tools/websim/zapojeni.mjs
//
// Kresba je stylizovaná (ne fotky výrobců), proto je pod licencí projektu.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const OUT = path.resolve(HERE, '../../wiki/img');
const W = 1300, H = 900;

const C = {
  v5: '#e0262b', gnd: '#222', v33: '#f28c28', inp: '#f2c200', out: '#2a7de1',
  scl: '#27a845', sda: '#9b4dca', pad: '#d9a520', text: '#222',
};
const out = [];
const add = s => out.push(s);
const txt = (x, y, s, o = {}) => add(`<text x="${x}" y="${y}" font-size="${o.size || 13}" fill="${o.fill || C.text}" text-anchor="${o.anchor || 'start'}"${o.bold ? ' font-weight="700"' : ''}${o.rot ? ` transform="rotate(${o.rot} ${x} ${y})"` : ''}>${s}</text>`);
const pts = p => p.map(q => q.join(',')).join(' ');
// Vodič: bílé lemování, aby byla křížení čitelná
const wire = (p, color, o = {}) => {
  add(`<polyline points="${pts(p)}" fill="none" stroke="#fff" stroke-width="${(o.w || 5) + 5}" stroke-linejoin="round" stroke-linecap="round"/>`);
  add(`<polyline points="${pts(p)}" fill="none" stroke="${color}" stroke-width="${o.w || 5}" stroke-linejoin="round" stroke-linecap="round"${o.dash ? ` stroke-dasharray="${o.dash}"` : ''}/>`);
};
const dot = (x, y, color) => add(`<circle cx="${x}" cy="${y}" r="6" fill="${color}" stroke="#fff" stroke-width="2"/>`);
const pad = (x, y, r = 7) => add(`<circle cx="${x}" cy="${y}" r="${r}" fill="${C.pad}" stroke="#8a6a10" stroke-width="1.5"/>`);
// Servokabel: tři souběžné vodiče a konektor
const cable = (p, colors) => colors.forEach((c, i) => {
  const o = (i - 1) * 5;
  const q = p.map(([x, y]) => [x, y + o]);
  add(`<polyline points="${pts(q)}" fill="none" stroke="${c}" stroke-width="4" stroke-linejoin="round"/>`);
});

// ---------- ESP32-C3-Zero ----------
const E = { x: 680, y: 280, w: 180, h: 330 };
const pinY = i => 330 + i * 30;
const LEFT = ['5V', 'GND', '3V3', 'GP0', 'GP1', 'GP2', 'GP3', 'GP4', 'GP5'];
const RIGHT = ['GP21', 'GP20', 'GP19', 'GP18', 'GP10', 'GP9', 'GP8', 'GP7', 'GP6'];
const USED = new Set(['5V', 'GND', '3V3', 'GP2', 'GP3', 'GP21', 'GP20', 'GP9', 'GP8']);
const eL = 695, eR = 845;
const espPin = n => LEFT.includes(n) ? [eL, pinY(LEFT.indexOf(n))] : [eR, pinY(RIGHT.indexOf(n))];

// ---------- Matek CRSF-PWM-6 ----------
const M = { x: 300, y: 200, w: 200, h: 440 };
const mPad = { '4V5': [485, 330], 'G': [485, 360], 'Tx1': [485, 480], 'Rx1': [485, 510], 'Vbat': [485, 600] };
const chY = i => 230 + i * 40;

// ---------- Happymodel EP1 ----------
const R = { x: 1100, y: 120, w: 130, h: 115 };
const rPad = { GND: [1112, 140], '5V': [1112, 165], RX: [1112, 190], TX: [1112, 215] };

// ---------- GY-86 ----------
const G = { x: 700, y: 690, w: 170, h: 105 };
const GPADS = ['VCC_IN', '3.3V', 'GND', 'SCL', 'SDA', 'FSYNC', 'INTA', 'DRDY'];
const gPad = n => [715 + GPADS.indexOf(n) * 20, 705];

// ===== kresba =====
add(`<rect width="${W}" height="${H}" fill="#fff"/>`);
txt(40, 42, 'Schéma zapojení – výchozí režim s převodníkem Matek CRSF-PWM-6', { size: 20, bold: true });

// Motor, ESC, baterie
add(`<circle cx="100" cy="185" r="42" fill="#b9bec4" stroke="#666" stroke-width="3"/><circle cx="100" cy="185" r="14" fill="#777"/>`);
txt(150, 190, 'motor');
[-8, 0, 8].forEach(o => add(`<line x1="${100 + o}" y1="227" x2="${100 + o}" y2="280" stroke="#222" stroke-width="4"/>`));
add(`<rect x="45" y="280" width="120" height="70" rx="8" fill="#8d949b" stroke="#555" stroke-width="2"/>`);
txt(105, 322, 'ESC', { anchor: 'middle', size: 22, bold: true, fill: '#fff' });
wire([[80, 350], [80, 560]], C.gnd, { w: 8 });
wire([[130, 350], [130, 560]], C.v5, { w: 8 });
add(`<rect x="40" y="560" width="170" height="90" rx="6" fill="#f5d000" stroke="#8a7400" stroke-width="2"/>`);
txt(125, 612, 'BATERIE', { anchor: 'middle', size: 18, bold: true });
// volitelné měření napětí baterie Matekem
wire([[175, 560], [175, 530], [260, 530], [260, 690], [550, 690], [550, 600], [485, 600]], C.v5, { w: 3, dash: '8 6' });
txt(270, 712, 'Vbat – měření baterie (volitelné, do 36 V)', { size: 12 });

// Matek (využití výstupů jako u autora; CH5 záměrně volný)
const CH_USE = ['křidélko L', 'výškovka', 'plyn (ESC)', 'směrovka', 'volný', 'křidélko P'];
add(`<rect x="${M.x}" y="${M.y}" width="${M.w}" height="${M.h}" rx="10" fill="#1f4fa0" stroke="#163a75" stroke-width="2"/>`);
txt(M.x + M.w / 2, M.y - 12, 'Matek CRSF-PWM-6', { anchor: 'middle', size: 15, bold: true });
for (let i = 0; i < 6; i++) {
  [320, 340, 360].forEach(x => pad(x, chY(i), 5));
  txt(375, chY(i) + 5, 'CH' + (i + 1) + ' ' + CH_USE[i], { fill: i === 4 ? '#9fb4e0' : '#fff', size: 12 });
}
txt(338, 470, 'S + −', { fill: '#cfe0ff', size: 11, anchor: 'middle' });
add(`<rect x="380" y="500" width="60" height="60" rx="4" fill="#111"/>`);
Object.entries(mPad).forEach(([n, [x, y]]) => { pad(x, y); txt(x - 12, y + 4, n, { anchor: 'end', fill: '#fff', size: 12 }); });

// Serva a ESC do konektorů CH1..CH4 a CH6 (pořadí S, +, − shora)
const servo = (y, label) => {
  add(`<rect x="180" y="${y - 16}" width="60" height="32" rx="4" fill="#2b3a55"/><rect x="186" y="${y - 22}" width="10" height="44" rx="3" fill="#eee"/>`);
  cable([[240, y], [312, y]], ['#e07b00', '#d22', '#5a3a1a']);
};
const connector = y => add(`<rect x="310" y="${y - 10}" width="58" height="20" rx="2" fill="#111" opacity=".85"/>`);
servo(chY(0), 'servo');
servo(chY(1), 'servo');
servo(chY(3), 'servo');
servo(chY(5), 'servo');
cable([[165, chY(2)], [312, chY(2)]], ['#fff', '#d22', '#222']);
[0, 1, 2, 3, 5].forEach(i => connector(chY(i)));


// ESP32-C3-Zero
add(`<rect x="${E.x}" y="${E.y}" width="${E.w}" height="${E.h}" rx="10" fill="#1d1f24" stroke="#000" stroke-width="2"/>`);
add(`<rect x="742" y="266" width="56" height="26" rx="8" fill="#c9cdd2" stroke="#888" stroke-width="2"/>`);
add(`<rect x="745" y="420" width="50" height="50" rx="3" fill="#3a3d44"/>`);
txt(770, 448, 'C3', { anchor: 'middle', fill: '#bbb', size: 12 });
add(`<rect x="762" y="380" width="16" height="16" fill="#f4f4f4"/>`);
add(`<rect x="735" y="560" width="70" height="22" rx="3" fill="#d8d0c0"/>`);
txt(E.x + E.w / 2, 255, 'Waveshare ESP32-C3-Zero', { anchor: 'middle', size: 15, bold: true });
LEFT.forEach((n, i) => { pad(eL, pinY(i)); txt(708, pinY(i) + 4, n, { fill: USED.has(n) ? '#fff' : '#777', size: 12 }); });
RIGHT.forEach((n, i) => { pad(eR, pinY(i)); txt(832, pinY(i) + 4, n, { anchor: 'end', fill: USED.has(n) ? '#fff' : '#777', size: 12 }); });

// EP1
add(`<rect x="${R.x}" y="${R.y}" width="${R.w}" height="${R.h}" rx="8" fill="#14306a" stroke="#0b1d44" stroke-width="2"/>`);
txt(R.x + R.w / 2, R.y - 12, 'Happymodel EP1 (ELRS 2,4 GHz)', { anchor: 'middle', size: 15, bold: true });
add(`<rect x="1150" y="150" width="34" height="34" rx="2" fill="#111"/><circle cx="1212" cy="215" r="7" fill="#c9cdd2" stroke="#777"/>`);
add(`<polyline points="1212,215 1262,255 1262,300" fill="none" stroke="#333" stroke-width="3"/><line x1="1262" y1="300" x2="1262" y2="360" stroke="#333" stroke-width="6"/>`);
txt(1255, 380, 'anténa', { size: 11, anchor: 'middle' });
Object.entries(rPad).forEach(([n, [x, y]]) => { pad(x, y, 6); txt(x + 12, y + 4, n, { fill: '#fff', size: 12 }); });

// GY-86
add(`<rect x="${G.x}" y="${G.y}" width="${G.w}" height="${G.h}" rx="6" fill="#2357b5" stroke="#173d82" stroke-width="2"/>`);
add(`<rect x="730" y="752" width="30" height="30" fill="#111"/><rect x="775" y="752" width="34" height="26" rx="3" fill="#c9cdd2" stroke="#888"/><rect x="822" y="756" width="20" height="20" fill="#111"/>`);
GPADS.forEach(n => {
  const [x, y] = gPad(n); pad(x, y, 6);
  const used = ['3.3V', 'GND', 'SCL', 'SDA'].includes(n);
  txt(x + 4, y + 13, n, { rot: 90, size: 10, fill: used ? '#fff' : '#9fb4e0' });
});
txt(G.x + G.w / 2, G.y + G.h + 20, 'GY-86 (MPU-6050, HMC5883L, MS5611)', { anchor: 'middle', size: 15, bold: true });

// ===== vodiče =====
const [m4, mG, mTx, mRx] = [mPad['4V5'], mPad.G, mPad.Tx1, mPad.Rx1];
wire([m4, espPin('5V')], C.v5);
wire([mG, espPin('GND')], C.gnd);
// přijímač: napájení odbočkou z 5V a GND
wire([[630, 330], [630, 165], rPad['5V']], C.v5); dot(630, 330, C.v5);
wire([[600, 360], [600, 140], rPad.GND], C.gnd); dot(600, 360, C.gnd);
wire([espPin('GP21'), [1000, 330], [1000, 190], rPad.RX], C.out);
wire([rPad.TX, [1030, 215], [1030, 360], espPin('GP20')], C.inp);
txt(1040, 272, 'CRSF / SBUS', { size: 12 });
txt(1040, 288, 'z přijímače', { size: 12 });
txt(905, 322, 'telemetrie', { size: 12 });
// Matek UART
wire([mTx, espPin('GP2')], C.inp);
wire([espPin('GP3'), mRx], C.out);
txt(505, 472, 'telemetrie', { size: 11 });
txt(505, 530, 'CRSF do Mateku', { size: 11 });
// GY-86 napájení a I2C
wire([espPin('3V3'), [650, 390], [650, 660], [gPad('3.3V')[0], 660], gPad('3.3V')], C.v33);
wire([[620, 360], [620, 675], [gPad('GND')[0], 675], gPad('GND')], C.gnd); dot(620, 360, C.gnd);
wire([espPin('GP9'), [920, 480], [920, 680], [gPad('SCL')[0], 680], gPad('SCL')], C.scl);
wire([espPin('GP8'), [900, 510], [900, 665], [gPad('SDA')[0], 665], gPad('SDA')], C.sda);

// znovu pady na koncích vodičů (vodiče je překryly)
[...Object.values(mPad), ...['5V', 'GND', '3V3', 'GP2', 'GP3', 'GP21', 'GP20', 'GP9', 'GP8'].map(espPin)].forEach(([x, y]) => pad(x, y));
Object.values(rPad).forEach(([x, y]) => pad(x, y, 6));
['3.3V', 'GND', 'SCL', 'SDA'].map(gPad).forEach(([x, y]) => pad(x, y, 6));

// Legenda
const LEG = [
  [C.v5, '5 V'], [C.gnd, 'GND (společná zem)'], [C.v33, '3,3 V (z modulu)'],
  [C.inp, 'signál do modulu'], [C.out, 'signál z modulu'], [C.scl, 'I2C SCL'], [C.sda, 'I2C SDA'],
];
add(`<rect x="960" y="420" width="300" height="${30 + LEG.length * 24}" rx="8" fill="#f6f7f9" stroke="#ccc"/>`);
txt(975, 442, 'Barvy vodičů', { bold: true, size: 13 });
LEG.forEach(([c, s], i) => { const y = 462 + i * 24; add(`<line x1="975" y1="${y}" x2="1015" y2="${y}" stroke="${c}" stroke-width="5"/>`); txt(1025, y + 4, s, { size: 13 }); });

// Poznámky
[
  'Napájení: BEC regulátoru (ESC) dává 5 V do Mateku přes konektor CH3. Ploška 4V5 (= 5V − 0,3 V) napájí modul a z něj přijímač.',
  'GY-86 se napájí z výstupu 3V3 modulu do pinu 3.3V (VCC_IN zůstává volný). FSYNC, INTA a DRDY zůstávají nezapojené. Se SBUS přijímačem se zapojuje jen jeho signál na GP20.',
  'Výstupy Mateku jako u autora, CH5 záměrně volný (v ELRS je to přepínač ARM). Režim Přímé PWM (bez Mateku): serva na GP2, GP3, GP5, GP6.',
].forEach((s, i) => txt(40, 850 + i * 18, s, { size: 12 }));

const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="Segoe UI, Arial, sans-serif">\n${out.join('\n')}\n</svg>\n`;
fs.mkdirSync(OUT, { recursive: true });
const svgFile = path.join(OUT, 'zapojeni.svg');
fs.writeFileSync(svgFile, svg);

// PNG přes Edge (playwright-core)
const { chromium } = await import('playwright-core');
let b;
for (const channel of ['msedge', 'chrome']) { try { b = await chromium.launch({ channel }); break; } catch { /* další */ } }
const p = await b.newPage({ viewport: { width: W, height: H }, deviceScaleFactor: 1.5 });
await p.setContent(`<html><body style="margin:0">${svg}</body></html>`);
await p.screenshot({ path: path.join(OUT, 'zapojeni.png'), clip: { x: 0, y: 0, width: W, height: H } });
await b.close();
console.log('wiki/img/zapojeni.svg, wiki/img/zapojeni.png');
