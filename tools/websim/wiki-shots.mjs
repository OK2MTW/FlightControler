// Snímky web UI pro wiki projektu - vybrané stránky, stavy a postupy.
// Výstup: wiki/img/<jméno>.png (A55, DPR 2 = menší soubory než shots.mjs).
//
//   node tools/websim/wiki-shots.mjs              všechny snímky
//   node tools/websim/wiki-shots.mjs ota gains    jen snímky, jejichž jméno obsahuje "ota" nebo "gains"
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { takeShot, closeBrowser } from './shots.mjs';
import { startServer } from './server.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const OUT = path.resolve(HERE, '../../wiki/img');

// Rozbalí sbalovací bloky (selektor bloku nebo prvku v něm); 'all' = všechny na stránce
const openFolds = async (p, sel) => {
  await p.evaluate(s => {
    const cards = s === 'all' ? [...document.querySelectorAll('.card.fold')]
                              : [document.querySelector(s).closest('.card.fold')];
    cards.forEach(c => c && c.classList.add('open'));
  }, sel);
  await p.waitForTimeout(400);
};
const openAndClick = async (p, sel, wait = 1500) => { await openFolds(p, sel); await p.click(sel); await p.waitForTimeout(wait); };
// Zavře výchozí rozbalený blok a otevře jen ten s prvkem sel (snímek konkrétního bloku nahoře)
const onlyFold = async (p, sel) => {
  await p.evaluate(s => {
    const target = document.querySelector(s).closest('.card.fold');
    target.closest('section').querySelectorAll('.card.fold').forEach(c => c.classList.toggle('open', c === target));
    target.querySelector('h2').scrollIntoView({ block: 'start' }); // h2 má scroll-margin pod lepivou lištou
  }, sel);
  await p.waitForTimeout(400); // doběhne animace šipky u nadpisu bloku
};
// Označí blok s prvkem sel pro výřez (clip: '[data-shot]')
const markCard = (p, sel) => p.evaluate(s => document.querySelector(s).closest('.card').setAttribute('data-shot', ''), sel);
// Blok Chování režimů: nechá vidět jen vybrané posuvníky (indexy .srow) a případně závěrečnou nápovědu
const modesPart = async (p, keep, hint) => {
  await onlyFold(p, '#modes-list');
  await p.evaluate(([k, h]) => {
    const card = document.querySelector('#modes-list').closest('.card');
    document.querySelectorAll('#modes-list .srow').forEach((r, i) => { r.style.display = k.includes(i) ? '' : 'none'; });
    card.querySelector(':scope > .hint').style.display = h ? '' : 'none';
    card.setAttribute('data-shot', '');
  }, [keep, hint]);
};
const openDetails = p => p.evaluate(() => document.querySelectorAll('section#ota details').forEach(d => d.open = true));

// name = soubor, page = stránka UI, scenario = stav modulu (mock.mjs), clip = výřez prvku.
// Snímky jsou nejvýš na jednu obrazovku telefonu (ve wiki se nesmí přetékat), delší obsah = výřez.
const SHOTS = [
  // přehled stránek
  { name: 'stav',                 page: 'status' },
  { name: 'stav-failsafe',        page: 'status',   scenario: 'failsafe' },
  { name: 'stav-bez-signalu',     page: 'status',   scenario: 'nolink' },
  { name: 'stav-nekalibrovano',   page: 'status',   scenario: 'uncal' },
  { name: 'stav-chyba-senzoru',   page: 'status',   scenario: 'sensors' },
  { name: 'stav-offline',         page: 'status',   scenario: 'offline' },
  { name: 'konfigurace',          page: 'channels' },
  { name: 'monitor',              page: 'monitor' },
  { name: 'stabilizace',          page: 'gains' },
  { name: 'stabilizace-neulozeno', page: 'gains', run: async p => {
      const r = p.locator('input[type=range]').first();
      await r.focus(); for (let i = 0; i < 5; i++) await p.keyboard.press('ArrowRight'); await p.waitForTimeout(300);
    } },
  { name: 'stabilizace-reakce',   page: 'gains',    run: p => onlyFold(p, '#rev-list') },
  // blok Chování režimů je delší než obrazovka - dva výřezy (pilotované režimy / Záchrana)
  { name: 'stabilizace-rezimy',   page: 'gains', clip: '[data-shot]', run: p => modesPart(p, [0, 1, 2, 3], false) },
  { name: 'stabilizace-zachrana', page: 'gains', clip: '[data-shot]', run: p => modesPart(p, [4, 5], true) },
  { name: 'stabilizace-autotrim', page: 'gains', clip: '[data-shot]', run: async p => {
      await onlyFold(p, '#at-table'); await markCard(p, '#at-table');
      // úvodní nápovědy jsou ve wiki v textu - výřez se vejde na obrazovku
      await p.evaluate(() => document.querySelectorAll('#at-table ~ .hint, #autotrim-list ~ .hint').length &&
        document.querySelector('#autotrim-list').closest('.card').querySelectorAll(':scope > .hint').forEach((h, i, a) => { if (i < a.length - 1) h.style.display = 'none'; }));
    } },
  { name: 'monitor-stabilizace',  page: 'monitor',  clip: '[data-shot]', run: p => markCard(p, '#mon-stab') },
  { name: 'rizeni-vysky',         page: 'altlimit' },
  { name: 'rizeni-vysky-aktivni', page: 'status',   scenario: 'altlimit' },
  { name: 'failsafe',             page: 'failsafe' },
  { name: 'orientace',            page: 'orient' },
  { name: 'test-serv',            page: 'servotest' },
  // kalibrace - postupy
  { name: 'kalibrace',            page: 'calib' },
  { name: 'kalibrace-selfcheck-bezi', page: 'calib', run: p => openAndClick(p, '#btn-selfcheck-start') },
  { name: 'kalibrace-gimbal',     page: 'calib', run: async p => { await onlyFold(p, '#btn-gimbal-cal-start'); await p.click('#btn-gimbal-cal-start'); await p.waitForTimeout(1500); } },
  { name: 'kalibrace-stredy',     page: 'calib', run: async p => { await onlyFold(p, '#btn-nt-check'); await p.click('#btn-nt-check'); await p.waitForTimeout(1500); } },
  { name: 'kalibrace-accel-start', page: 'calib', run: async p => { await onlyFold(p, '#accel-wizard'); await p.click('#btn-accel-start'); await p.waitForTimeout(1500); } },
  { name: 'kalibrace-accel-krok3', page: 'calib', run: async p => {
      await onlyFold(p, '#accel-wizard'); await p.click('#btn-accel-start'); await p.waitForTimeout(800);
      for (let i = 0; i < 2; i++) { await p.click('button[data-act=accel_cal_capture]'); await p.waitForTimeout(2600); }
    } },
  { name: 'kalibrace-kompas',     page: 'calib', run: async p => { await onlyFold(p, '#btn-mag-start'); await p.click('#btn-mag-start'); await p.waitForTimeout(1500); } },
  { name: 'kalibrace-vyska',      page: 'calib', run: p => onlyFold(p, '#btn-zero-alt') },
  // FC Info - aktualizace FW, HTTPS, aplikace
  { name: 'fcinfo',               page: 'ota' },
  { name: 'fcinfo-novy-fw',       page: 'ota', scenario: 'fwnew' },
  { name: 'fcinfo-offline',       page: 'ota', scenario: 'offline' },
  { name: 'fcinfo-soubor',        page: 'ota', run: p => onlyFold(p, '#ota-file') },
  { name: 'fcinfo-https',         page: 'ota', clip: '[data-shot]', run: async p => { await onlyFold(p, '#sec-state'); await openDetails(p); await markCard(p, '#sec-state'); } },
  { name: 'fcinfo-aplikace',      page: 'ota', clip: '[data-shot]', run: async p => { await onlyFold(p, '#app-state'); await openDetails(p); await markCard(p, '#app-state'); } },
];

const filter = process.argv.slice(2);
const list = filter.length ? SHOTS.filter(s => filter.some(f => s.name.includes(f))) : SHOTS;

const server = await startServer(0);
const base = 'http://localhost:' + server.address().port;
try {
  for (const s of list) {
    const file = path.join(OUT, s.name + '.png');
    await takeShot({ device: 'a55', dpr: 2, page: s.page, scenario: s.scenario || 'normal', clip: s.clip, run: s.run, file, reset: true }, base);
    console.log(path.relative(process.cwd(), file));
  }
} finally {
  await closeBrowser();
  server.close();
}
console.log(`Hotovo: ${list.length} snímků v ${OUT}`);
process.exit(0);
