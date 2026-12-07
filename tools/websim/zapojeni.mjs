// Schémata zapojení pro wiki: vlastní kresba modulů propojených barevnými vodiči.
//   wiki/img/zapojeni.svg/.png           výchozí zapojení s převodníkem Matek CRSF-PWM-6
//   wiki/img/zapojeni-prime-pwm.svg/.png alternativa bez Mateku (přímé PWM, ESC DShot)
//
//   node tools/websim/zapojeni.mjs
//
// Kresba je stylizovaná (ne fotky výrobců), proto je pod licencí projektu.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const OUT = path.resolve(HERE, '../../wiki/img');
const W = 1300, H = 930;

const C = {
  v5: '#e0262b', gnd: '#222', v33: '#f28c28', inp: '#f2c200', out: '#2a7de1',
  scl: '#27a845', sda: '#9b4dca', pad: '#d9a520', text: '#222',
};

// ---------- pevné rozmístění společných dílů ----------
// ESP32-C3-Zero
const E = { x: 680, y: 280, w: 180, h: 330 };
const pinY = i => 330 + i * 30;
const LEFT = ['5V', 'GND', '3V3', 'GP0', 'GP1', 'GP2', 'GP3', 'GP4', 'GP5'];
const RIGHT = ['GP21', 'GP20', 'GP19', 'GP18', 'GP10', 'GP9', 'GP8', 'GP7', 'GP6'];
const eL = 695, eR = 845;
const espPin = n => LEFT.includes(n) ? [eL, pinY(LEFT.indexOf(n))] : [eR, pinY(RIGHT.indexOf(n))];
// Happymodel EP1
const R = { x: 1100, y: 120, w: 130, h: 115 };
const rPad = { GND: [1112, 140], '5V': [1112, 165], RX: [1112, 190], TX: [1112, 215] };
// GY-86 (pořadí pinů podle popisu na desce)
const G = { x: 690, y: 690, w: 230, h: 110 };
const GPADS = ['VCC_IN', '3.3V', 'GND', 'SCL', 'SDA', 'FSYNC', 'INTA', 'DRDY'];
const GUSED = ['3.3V', 'GND', 'SCL', 'SDA'];
const gPad = n => [708 + GPADS.indexOf(n) * 26, 705];
// levý panel (Matek nebo rozbočovač serv)
const M = { x: 300, y: 300, w: 200, h: 340 };

function draw(v) {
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
  // Servokabel: tři souběžné vodiče (signál, +, −)
  const cable = (p, colors) => colors.forEach((c, i) => {
    const q = p.map(([x, y]) => [x, y + (i - 1) * 5]);
    add(`<polyline points="${pts(q)}" fill="none" stroke="${c}" stroke-width="4" stroke-linejoin="round"/>`);
  });
  const SERVO = ['#e07b00', '#d22', '#5a3a1a'], ESCW = ['#fff', '#d22', '#222'];
  const servo = y => {
    add(`<rect x="180" y="${y - 16}" width="60" height="32" rx="4" fill="#2b3a55"/><rect x="186" y="${y - 22}" width="10" height="44" rx="3" fill="#eee"/>`);
    cable([[240, y], [312, y]], SERVO);
  };
  const connector = y => add(`<rect x="310" y="${y - 10}" width="58" height="20" rx="2" fill="#111" opacity=".85"/>`);
  const headerRow = (y, label, dim) => {
    [320, 340, 360].forEach(x => pad(x, y, 5));
    txt(375, y + 5, label, { fill: dim ? '#9fb4e0' : '#fff', size: 12 });
  };
  const motor = (cx, cy, toY) => {
    add(`<circle cx="${cx}" cy="${cy}" r="40" fill="#b9bec4" stroke="#666" stroke-width="3"/><circle cx="${cx}" cy="${cy}" r="13" fill="#777"/>`);
    txt(cx + 48, cy + 5, 'motor');
    [-8, 0, 8].forEach(o => add(`<line x1="${cx + o}" y1="${cy + 40}" x2="${cx + o}" y2="${toY}" stroke="#222" stroke-width="4"/>`));
  };
  const escBox = (x, y, w, h, label, o = {}) => {
    add(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="8" fill="#8d949b" stroke="#555" stroke-width="2"${o.dash ? ' stroke-dasharray="7 5"' : ''}/>`);
    txt(x + w / 2, y + h / 2 + 7, label, { anchor: 'middle', size: o.size || 22, bold: true, fill: '#fff' });
  };
  const battery = (x, y) => {
    add(`<rect x="${x}" y="${y}" width="170" height="90" rx="6" fill="#f5d000" stroke="#8a7400" stroke-width="2"/>`);
    txt(x + 85, y + 52, 'BATERIE', { anchor: 'middle', size: 18, bold: true });
  };

  add(`<rect width="${W}" height="${H}" fill="#fff"/>`);
  txt(40, 42, v.title, { size: 20, bold: true });
  if (v.subtitle) txt(40, 68, v.subtitle, { size: 14, fill: '#b02020', bold: true });

  // ---------- levá část podle varianty ----------
  const leftPads = []; // pady levého panelu k překreslení nad vodiči
  if (v.id === 'matek') {
    const chY = i => 230 + i * 40; // CH1..CH6 = 230..430
    motor(100, 175, 280);
    escBox(45, 280, 120, 70, 'ESC');
    wire([[80, 350], [80, 560]], C.gnd, { w: 8 });
    wire([[130, 350], [130, 560]], C.v5, { w: 8 });
    battery(40, 560);
    wire([[175, 560], [175, 530], [260, 530], [260, 690], [550, 690], [550, 600], [485, 600]], C.v5, { w: 3, dash: '8 6' });
    txt(270, 712, 'Vbat – měření baterie (volitelné, do 36 V)', { size: 12 });

    add(`<rect x="${M.x}" y="200" width="${M.w}" height="440" rx="10" fill="#1f4fa0" stroke="#163a75" stroke-width="2"/>`);
    txt(M.x + M.w / 2, 188, 'Matek CRSF-PWM-6', { anchor: 'middle', size: 15, bold: true });
    const USE = ['křidélko L', 'výškovka', 'plyn (ESC)', 'směrovka', 'volný', 'křidélko P'];
    USE.forEach((u, i) => headerRow(chY(i), `CH${i + 1} ${u}`, i === 4));
    txt(338, 470, 'S + −', { fill: '#cfe0ff', size: 11, anchor: 'middle' });
    add(`<rect x="380" y="520" width="60" height="60" rx="4" fill="#111"/>`);
    const mPad = { '5V': [485, 330], 'G': [485, 360], 'Tx1': [485, 480], 'Rx1': [485, 510], 'Vbat': [485, 600] };
    Object.entries(mPad).forEach(([n, [x, y]]) => { pad(x, y); txt(x - 12, y + 4, n, { anchor: 'end', fill: '#fff', size: 12 }); leftPads.push([x, y]); });
    [0, 1, 3, 5].forEach(i => servo(chY(i)));
    cable([[165, chY(2)], [312, chY(2)]], ESCW);
    [0, 1, 2, 3, 5].forEach(i => connector(chY(i)));

    wire([mPad['5V'], espPin('5V')], C.v5);
    wire([mPad.G, espPin('GND')], C.gnd);
    wire([mPad.Tx1, espPin('GP2')], C.inp);
    wire([espPin('GP3'), mPad.Rx1], C.out);
    txt(505, 472, 'telemetrie', { size: 11 });
    txt(505, 530, 'CRSF do Mateku', { size: 11 });

    // alternativa: ESC s DShot přímo na GP4 (místo CH3 Mateku)
    escBox(310, 745, 120, 50, 'ESC DShot', { dash: true, size: 16 });
    txt(300, 815, 'alternativa místo CH3: ESC s DShot na GP4', { size: 12 });
  } else {
    const rowY = { GP2: 440, GP3: 480, GP4: 520, GP5: 560, GP6: 600 };
    motor(105, 330, 490);
    escBox(45, 490, 120, 60, 'ESC');
    wire([[80, 550], [80, 700]], C.gnd, { w: 8 });
    wire([[130, 550], [130, 700]], C.v5, { w: 8 });
    battery(40, 700);

    add(`<rect x="${M.x}" y="${M.y}" width="${M.w}" height="${M.h}" rx="10" fill="#4a5563" stroke="#2e3640" stroke-width="2"/>`);
    txt(M.x + M.w / 2, M.y - 12, 'Rozbočovač serv (5 V z BEC)', { anchor: 'middle', size: 15, bold: true });
    txt(315, 395, 'všechny + a − propojené', { fill: '#dde3ea', size: 11 });
    const rPw = { '+5V': [485, 330], 'GND': [485, 360] };
    Object.entries(rPw).forEach(([n, [x, y]]) => { pad(x, y); txt(x - 12, y + 4, n, { anchor: 'end', fill: '#fff', size: 12 }); leftPads.push([x, y]); });
    const USE = { GP2: 'křidélko L', GP3: 'křidélko P', GP4: 'ESC (DShot)', GP5: 'výškovka', GP6: 'směrovka' };
    Object.entries(rowY).forEach(([g, y]) => {
      add(`<line x1="465" y1="${y}" x2="485" y2="${y}" stroke="#c9b26a" stroke-width="2"/>`);
      headerRow(y, USE[g]);
      pad(485, y, 6); leftPads.push([485, y, 6]);
    });
    ['GP2', 'GP3', 'GP5', 'GP6'].forEach(g => servo(rowY[g]));
    cable([[165, rowY.GP4], [312, rowY.GP4]], ESCW);
    Object.values(rowY).forEach(connector);

    wire([rPw['+5V'], espPin('5V')], C.v5);
    wire([rPw.GND, espPin('GND')], C.gnd);
    wire([espPin('GP2'), [590, 480], [590, 440], [485, 440]], C.out);
    wire([espPin('GP3'), [570, 510], [570, 480], [485, 480]], C.out);
    wire([espPin('GP4'), [550, 540], [550, 520], [485, 520]], C.out);
    wire([espPin('GP5'), [530, 570], [530, 560], [485, 560]], C.out);
    wire([espPin('GP6'), [875, 570], [875, 635], [510, 635], [510, 600], [485, 600]], C.out);
    txt(300, 668, 'signály PWM a DShot z modulu mají jen 3,3 V', { size: 12, fill: '#b02020', bold: true });
  }

  // ---------- ESP32-C3-Zero ----------
  add(`<rect x="${E.x}" y="${E.y}" width="${E.w}" height="${E.h}" rx="10" fill="#1d1f24" stroke="#000" stroke-width="2"/>`);
  add(`<rect x="742" y="266" width="56" height="26" rx="8" fill="#c9cdd2" stroke="#888" stroke-width="2"/>`);
  add(`<rect x="745" y="420" width="50" height="50" rx="3" fill="#3a3d44"/>`);
  txt(770, 448, 'C3', { anchor: 'middle', fill: '#bbb', size: 12 });
  add(`<rect x="762" y="380" width="16" height="16" fill="#f4f4f4"/>`);
  add(`<rect x="735" y="560" width="70" height="22" rx="3" fill="#d8d0c0"/>`);
  txt(E.x + E.w / 2, 255, 'Waveshare ESP32-C3-Zero', { anchor: 'middle', size: 15, bold: true });
  const used = new Set(v.espUsed);
  LEFT.forEach((n, i) => { pad(eL, pinY(i)); txt(708, pinY(i) + 4, n, { fill: used.has(n) ? '#fff' : '#777', size: 12 }); });
  RIGHT.forEach((n, i) => { pad(eR, pinY(i)); txt(832, pinY(i) + 4, n, { anchor: 'end', fill: used.has(n) ? '#fff' : '#777', size: 12 }); });

  // ---------- EP1 ----------
  add(`<rect x="${R.x}" y="${R.y}" width="${R.w}" height="${R.h}" rx="8" fill="#14306a" stroke="#0b1d44" stroke-width="2"/>`);
  txt(R.x + R.w / 2, R.y - 12, 'Happymodel EP1 (ELRS 2,4 GHz)', { anchor: 'middle', size: 15, bold: true });
  add(`<rect x="1150" y="150" width="34" height="34" rx="2" fill="#111"/><circle cx="1212" cy="215" r="7" fill="#c9cdd2" stroke="#777"/>`);
  add(`<polyline points="1212,215 1262,255 1262,300" fill="none" stroke="#333" stroke-width="3"/><line x1="1262" y1="300" x2="1262" y2="360" stroke="#333" stroke-width="6"/>`);
  txt(1255, 380, 'anténa', { size: 11, anchor: 'middle' });
  Object.entries(rPad).forEach(([n, [x, y]]) => { pad(x, y, 6); txt(x + 12, y + 4, n, { fill: '#fff', size: 12 }); });

  // ---------- GY-86 ----------
  add(`<rect x="${G.x}" y="${G.y}" width="${G.w}" height="${G.h}" rx="6" fill="#2357b5" stroke="#173d82" stroke-width="2"/>`);
  add(`<rect x="740" y="765" width="28" height="28" fill="#111"/><rect x="790" y="765" width="34" height="26" rx="3" fill="#c9cdd2" stroke="#888"/><rect x="850" y="770" width="20" height="20" fill="#111"/>`);
  GPADS.forEach(n => {
    const [x, y] = gPad(n); pad(x, y, 7);
    txt(x + 4, y + 14, n, { rot: 90, size: 12, fill: GUSED.includes(n) ? '#fff' : '#9fb4e0', bold: GUSED.includes(n) });
  });
  txt(G.x + G.w / 2, G.y + G.h + 22, 'GY-86 (MPU-6050, HMC5883L, MS5611)', { anchor: 'middle', size: 15, bold: true });

  // ---------- společné vodiče ----------
  // přijímač: napájení odbočkou z 5V a GND
  wire([[630, 330], [630, 165], rPad['5V']], C.v5); dot(630, 330, C.v5);
  wire([[600, 360], [600, 140], rPad.GND], C.gnd); dot(600, 360, C.gnd);
  wire([espPin('GP21'), [1000, 330], [1000, 190], rPad.RX], C.out);
  wire([rPad.TX, [1030, 215], [1030, 360], espPin('GP20')], C.inp);
  txt(1040, 272, 'CRSF / SBUS', { size: 12 });
  txt(1040, 288, 'z přijímače', { size: 12 });
  txt(905, 322, 'telemetrie', { size: 12 });
  if (v.id === 'matek') wire([espPin('GP4'), [575, 540], [575, 770], [430, 770]], C.out, { dash: '10 7' });
  // GY-86: napájení do pinu 3.3V, I2C
  wire([espPin('3V3'), [650, 390], [650, 660], [gPad('3.3V')[0], 660], gPad('3.3V')], C.v33);
  wire([[620, 360], [620, 675], [gPad('GND')[0], 675], gPad('GND')], C.gnd); dot(620, 360, C.gnd);
  wire([espPin('GP9'), [960, 480], [960, 680], [gPad('SCL')[0], 680], gPad('SCL')], C.scl);
  wire([espPin('GP8'), [940, 510], [940, 665], [gPad('SDA')[0], 665], gPad('SDA')], C.sda);

  // pady na koncích vodičů znovu navrch
  leftPads.forEach(([x, y, r]) => pad(x, y, r || 7));
  v.espUsed.map(espPin).forEach(([x, y]) => pad(x, y));
  Object.values(rPad).forEach(([x, y]) => pad(x, y, 6));
  GUSED.map(gPad).forEach(([x, y]) => pad(x, y, 7));

  // ---------- legenda ----------
  const LEG = [
    [C.v5, '5 V'], [C.gnd, 'GND (společná zem)'], [C.v33, '3,3 V (z modulu)'],
    [C.inp, 'signál do modulu'], [C.out, 'signál z modulu'], [C.scl, 'I2C SCL'], [C.sda, 'I2C SDA'],
  ];
  if (v.id === 'matek') LEG.push([C.out, 'alternativní zapojení', '10 7']);
  add(`<rect x="990" y="420" width="280" height="${30 + LEG.length * 24}" rx="8" fill="#f6f7f9" stroke="#ccc"/>`);
  txt(1005, 442, 'Barvy vodičů', { bold: true, size: 13 });
  LEG.forEach(([c, s, dash], i) => {
    const y = 462 + i * 24;
    add(`<line x1="1005" y1="${y}" x2="1045" y2="${y}" stroke="${c}" stroke-width="5"${dash ? ` stroke-dasharray="${dash}"` : ''}/>`);
    txt(1055, y + 4, s, { size: 13 });
  });

  v.notes.forEach((s, i) => txt(40, 858 + i * 18, s, { size: 12 }));
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="Segoe UI, Arial, sans-serif">\n${out.join('\n')}\n</svg>\n`;
}

const VARIANTS = [
  {
    id: 'matek', file: 'zapojeni',
    title: 'Schéma zapojení – výchozí režim s převodníkem Matek CRSF-PWM-6',
    espUsed: ['5V', 'GND', '3V3', 'GP2', 'GP3', 'GP4', 'GP21', 'GP20', 'GP9', 'GP8'],
    notes: [
      'Napájení: 5 V z BEC regulátoru (ESC) přes konektor CH3. Pin 5V je vyvedený ze středních pinů (+) servo konektorů, kam vede kabel z ESC. Ploška 4V5 se nepoužívá (malý proud).',
      'GY-86 se napájí z výstupu 3V3 modulu do pinu 3.3V desky (VCC_IN je volný). FSYNC, INTA a DRDY zůstávají nezapojené.',
      'Výstupy Mateku jako u autora, CH5 záměrně volný. Se SBUS přijímačem se zapojuje jen jeho signál na GP20 (bez telemetrie).',
      'Čárkovaně: ESC s digitálním vstupem (DShot300/600) přímo na GP4 místo CH3 Mateku. Ne obojí najednou. Netestováno.',
    ],
  },
  {
    id: 'prime', file: 'zapojeni-prime-pwm',
    title: 'Alternativní zapojení – bez Mateku, serva a ESC přímo z modulu',
    subtitle: 'Netestováno – zatím jen návrh podle firmware.',
    espUsed: ['5V', 'GND', '3V3', 'GP2', 'GP3', 'GP4', 'GP5', 'GP6', 'GP21', 'GP20', 'GP9', 'GP8'],
    notes: [
      'Výstupy modulu mají jen 3,3 V. Ne každé servo nebo ESC takový signál spolehlivě přečte – ověřte na stole před letem.',
      'Aplikace: Konfigurace → Výstupní režim „Přímé PWM (GP2/GP3/GP5/GP6)“, Výstup ESC „DShot300“ nebo „DShot600“ (ESC musí DShot umět).',
      'Rozbočovač rozvádí 5 V z BEC (v ESC, nebo samostatný BEC, pokud ho ESC nemá) do serv, modulu a přijímače. Měření baterie: dělič na GP0.',
      'GY-86 se napájí z výstupu 3V3 modulu do pinu 3.3V desky (VCC_IN je volný). Se SBUS přijímačem jen signál na GP20.',
    ],
  },
];

fs.mkdirSync(OUT, { recursive: true });
const { chromium } = await import('playwright-core');
let b;
for (const channel of ['msedge', 'chrome']) { try { b = await chromium.launch({ channel }); break; } catch { /* další */ } }
const p = await b.newPage({ viewport: { width: W, height: H }, deviceScaleFactor: 1.5 });
for (const v of VARIANTS) {
  const svg = draw(v);
  fs.writeFileSync(path.join(OUT, v.file + '.svg'), svg);
  await p.setContent(`<html><body style="margin:0">${svg}</body></html>`);
  await p.screenshot({ path: path.join(OUT, v.file + '.png'), clip: { x: 0, y: 0, width: W, height: H } });
  console.log(`wiki/img/${v.file}.svg, wiki/img/${v.file}.png`);
}
await b.close();
