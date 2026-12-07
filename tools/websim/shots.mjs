// Snímky web UI pro manuál/wiki - ve skutečném rozlišení telefonu.
// Používá nainstalovaný Microsoft Edge (playwright-core, nic se nestahuje).
//
//   node tools/websim/shots.mjs                      A55, všechny stránky, scénář normal + ukázkové stavy
//   node tools/websim/shots.mjs --devices all        všechny telefony
//   node tools/websim/shots.mjs --devices a55,pixel8 --pages gains,calib --scenarios normal,offline
//   node tools/websim/shots.mjs --full               celá délka stránky (ne jen první obrazovka)
//   node tools/websim/shots.mjs --no-states          bez ukázkových stavů (kalibrace, uložení...)
//
// Výstup: docs/img/ui/<telefon>/<stránka>[-<scénář/stav>].png
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { DEVICES, SCENARIOS, PAGES } from './devices.mjs';
import { startServer, resetMock } from './server.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const OUT = path.resolve(HERE, '../../docs/img/ui');

// Rozbalí sbalovací blok, ve kterém je prvek (tlačítko ve sbaleném bloku nejde kliknout)
const openFold = (p, sel) => p.evaluate(s => { const c = document.querySelector(s).closest('.card.fold'); if (c) c.classList.add('open'); }, sel);
const clickIn = async (p, sel) => { await openFold(p, sel); await p.click(sel); };

// Ukázkové stavy, které vyžadují kliknutí (nejdou nastavit jen scénářem)
const STATES = [
  { name: 'accel-krok3', page: 'calib', run: async p => {
      await clickIn(p, '#btn-accel-start'); await p.waitForTimeout(800);
      for (let i = 0; i < 2; i++) { await p.click('button[data-act=accel_cal_capture]'); await p.waitForTimeout(2600); }
    } },
  { name: 'selfcheck-bezi', page: 'calib', run: async p => { await clickIn(p, '#btn-selfcheck-start'); await p.waitForTimeout(1500); } },
  { name: 'kompas-kalibrace', page: 'calib', run: async p => { await clickIn(p, '#btn-mag-start'); await p.waitForTimeout(1500); } },
  { name: 'gimbal-pruvodce', page: 'calib', run: async p => { await clickIn(p, '#btn-gimbal-cal-start'); await p.waitForTimeout(1500); } },
  { name: 'accel-pruvodce', page: 'calib', run: async p => { await clickIn(p, '#btn-accel-start'); await p.waitForTimeout(1500); } },
  { name: 'neulozene-zmeny', page: 'gains', run: async p => {
      const r = p.locator('input[type=range]').first();
      await r.focus(); await p.keyboard.press('ArrowRight'); await p.keyboard.press('ArrowRight'); await p.waitForTimeout(300);
    } },
];

let browser = null;
async function getBrowser() {
  if (browser) return browser;
  const { chromium } = await import('playwright-core');
  for (const channel of ['msedge', 'chrome']) {
    try { browser = await chromium.launch({ channel }); return browser; } catch { /* další */ }
  }
  throw new Error('Nenalezen Microsoft Edge ani Google Chrome');
}
export async function closeBrowser() { if (browser) { await browser.close(); browser = null; } }

function fileName(o) {
  const parts = [o.page];
  if (o.state) parts.push(o.state);
  else if (o.scenario && o.scenario !== 'normal') parts.push(o.scenario);
  if (o.landscape) parts.push('nasirku');
  return path.join(OUT, o.device, parts.join('-') + '.png');
}

// Jeden snímek. o = {device, page, scenario, landscape, https, full, state, run, file?, dpr?, clip?}
// clip = selektor prvku, snímek jen jeho výřezu
// file = vlastní cesta výstupu (wiki-shots.mjs), dpr = jiný poměr pixelů (menší soubory)
export async function takeShot(o, baseUrl) {
  const d = DEVICES[o.device];
  if (!d) throw new Error('Neznámý telefon: ' + o.device);
  const b = await getBrowser();
  const vp = o.landscape ? { width: d.height, height: d.width } : { width: d.width, height: d.height };
  const ctx = await b.newContext({ viewport: vp, deviceScaleFactor: o.dpr || d.dpr, isMobile: true, hasTouch: true, locale: 'cs-CZ' });
  const host = new URL(baseUrl).hostname;
  await ctx.addCookies([
    { name: 'simScenario', value: o.scenario || 'normal', domain: host, path: '/' },
    { name: 'simFreeze', value: '1', domain: host, path: '/' },
    { name: 'simHttps', value: o.https === false ? '0' : '1', domain: host, path: '/' },
  ]);
  const page = await ctx.newPage();
  page.on('dialog', dlg => dlg.dismiss());
  try {
    if (o.reset) resetMock();
    await page.goto(baseUrl + '/#/' + o.page, { waitUntil: 'load' });
    await page.waitForTimeout(o.scenario === 'offline' || o.scenario === 'fwnew' ? 2500 : 1500);
    if (o.run) await o.run(page);
    const file = o.file || fileName(o);
    fs.mkdirSync(path.dirname(file), { recursive: true });
    if (o.clip) {
      // výřez jednoho prvku (souřadnice celé stránky, lepivá lišta zůstane nahoře)
      const r = await page.evaluate(sel => { const b = document.querySelector(sel).getBoundingClientRect(); return { x: 0, y: b.top + scrollY - 6, width: innerWidth, height: b.height + 12 }; }, o.clip);
      await page.screenshot({ path: file, fullPage: true, clip: r });
    } else await page.screenshot({ path: file, fullPage: !!o.full });
    return file;
  } finally {
    await ctx.close();
    if (o.reset) resetMock();
  }
}

// --- příkazová řádka ---
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const arg = (n, def) => { const i = args.indexOf('--' + n); return i >= 0 ? args[i + 1] : def; };
  const list = (v, all) => v === 'all' ? Object.keys(all) : v.split(',');
  const devices = list(arg('devices', 'a55'), DEVICES);
  const pages = list(arg('pages', 'all'), PAGES);
  const scenarios = list(arg('scenarios', 'normal'), SCENARIOS);
  const full = args.includes('--full');
  const withStates = !args.includes('--no-states');

  const server = await startServer(0);
  const base = 'http://localhost:' + server.address().port;
  let n = 0;
  try {
    for (const device of devices) {
      for (const scenario of scenarios) for (const page of pages) {
        const f = await takeShot({ device, page, scenario, full, reset: true }, base); n++;
        console.log(path.relative(process.cwd(), f));
      }
      if (withStates) for (const s of STATES) {
        if (!pages.includes(s.page)) continue;
        const f = await takeShot({ device, page: s.page, scenario: 'normal', state: s.name, run: s.run, full, reset: true }, base); n++;
        console.log(path.relative(process.cwd(), f));
      }
    }
  } finally {
    await closeBrowser();
    server.close();
  }
  console.log(`Hotovo: ${n} snímků v ${OUT}`);
  process.exit(0);
}
