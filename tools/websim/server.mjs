// Simulátor web UI na PC - bez modulu, bez kompilace FW.
//   node tools/websim/server.mjs [--port 8080] [--open]
// Ovládací stránka: http://localhost:8080/sim
// Web UI se čte živě z firmware/web/ (F5 = poslední verze), /api/* napodobuje mock.mjs.
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawn } from 'node:child_process';
// mock.mjs se po uložení načte znovu (stav modulu se tím vrátí na výchozí)
let mock = await import('./mock.mjs');
export function resetMock() { mock.resetState(); }
import { DEVICES, SCENARIOS, PAGES } from './devices.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const WEB = path.resolve(HERE, '../../firmware/web');

const MIME = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8',
  '.css': 'text/css', '.png': 'image/png', '.webmanifest': 'application/manifest+json',
  '.json': 'application/json', '.crt': 'application/x-x509-ca-cert', '.svg': 'image/svg+xml',
};

function cookies(req) {
  const o = {};
  (req.headers.cookie || '').split(';').forEach(c => { const i = c.indexOf('='); if (i > 0) o[c.slice(0, i).trim()] = decodeURIComponent(c.slice(i + 1)); });
  return o;
}
function sendJson(res, obj, code = 200) {
  res.writeHead(code, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' });
  res.end(JSON.stringify(obj));
}
function readBody(req) {
  return new Promise(resolve => { const ch = []; req.on('data', d => ch.push(d)); req.on('end', () => resolve(Buffer.concat(ch))); });
}
function sendFile(res, file, transform) {
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); res.end('Not found'); return; }
    const ext = path.extname(file).toLowerCase();
    if (transform) data = transform(data.toString('utf8'));
    res.writeHead(200, { 'Content-Type': MIME[ext] || 'application/octet-stream', 'Cache-Control': 'no-store' });
    res.end(data);
  });
}

// Živé obnovení: změna v firmware/web/ -> ovládací stránka znovu načte telefon
const sseClients = new Set();
let watchTimer = null;
try {
  fs.watch(WEB, { recursive: true }, () => {
    clearTimeout(watchTimer);
    watchTimer = setTimeout(() => { for (const c of sseClients) c.write('data: reload\n\n'); }, 150);
  });
} catch { /* bez sledování - obnovit ručně */ }
let mockTimer = null;
try {
  fs.watch(path.join(HERE, 'mock.mjs'), () => {
    clearTimeout(mockTimer);
    mockTimer = setTimeout(async () => {
      try {
        mock = await import('./mock.mjs?v=' + Date.now());
        console.log('mock.mjs znovu načten');
        for (const c of sseClients) c.write('data: reload\n\n');
      } catch (e) { console.error('mock.mjs - chyba, zůstává předchozí verze:', e.message); }
    }, 200);
  });
} catch { /* bez sledování - restartovat simulátor ručně */ }

async function handleApi(req, res, p, ck) {
  const scenario = ck.simScenario || 'normal';
  const frozen = ck.simFreeze === '1';
  // modul nedostupný: spojení se zavře bez odpovědi -> fetch v prohlížeči selže jako na WiFi bez modulu
  if (scenario === 'offline' || mock.isRebooting()) { req.socket.destroy(); return; }
  await new Promise(r => setTimeout(r, 15 + Math.random() * 25)); // trocha latence jako ESP

  if (p === '/api/telemetry') return sendJson(res, mock.getTelemetry(scenario, frozen));
  if (p === '/api/param_limits') return sendJson(res, mock.LIMITS);
  if (p === '/api/version') return sendJson(res, mock.getVersion());
  if (p === '/api/settings') {
    if (req.method === 'POST') return sendJson(res, mock.postSettings(JSON.parse((await readBody(req)).toString() || '{}')));
    return sendJson(res, mock.getSettings());
  }
  if (p === '/api/action' && req.method === 'POST') {
    const b = JSON.parse((await readBody(req)).toString() || '{}');
    return sendJson(res, mock.postAction(b.action));
  }
  if (p === '/api/servotest' && req.method === 'POST') {
    return sendJson(res, mock.postServoTest(JSON.parse((await readBody(req)).toString() || '{}')));
  }
  if (p === '/api/ota' && req.method === 'POST') {
    const body = await readBody(req);
    await new Promise(r => setTimeout(r, 1500));
    if (body.length < 1024) { res.writeHead(500, { 'Content-Type': 'text/plain' }); res.end('Soubor je příliš malý'); return; }
    sendJson(res, { ok: true, msg: 'OK - restartuji...' });
    mock.otaDone();
    return;
  }
  res.writeHead(404); res.end('Nothing matches the given URI');
}

export function startServer(port = 8080) {
  const server = http.createServer(async (req, res) => {
    const url = new URL(req.url, 'http://x');
    const p = decodeURIComponent(url.pathname);
    const ck = cookies(req);
    try {
      if (p.startsWith('/api/')) return await handleApi(req, res, p, ck);

      // --- simulátor ---
      if (p === '/sim' || p === '/sim/') return sendFile(res, path.join(HERE, 'sim.html'));
      if (p === '/__sim/inject.js') return sendFile(res, path.join(HERE, 'inject.js'));
      if (p === '/__sim/config') return sendJson(res, { DEVICES, SCENARIOS, PAGES });
      if (p === '/__sim/reset' && req.method === 'POST') { mock.resetState(); return sendJson(res, { ok: true }); }
      if (p === '/__sim/events') {
        res.writeHead(200, { 'Content-Type': 'text/event-stream', 'Cache-Control': 'no-store', Connection: 'keep-alive' });
        res.write(': ok\n\n'); sseClients.add(res); req.on('close', () => sseClients.delete(res)); return;
      }
      if (p === '/__sim/shot' && req.method === 'POST') {
        const o = JSON.parse((await readBody(req)).toString() || '{}');
        try {
          const shots = await import('./shots.mjs');
          const file = await shots.takeShot(o, 'http://localhost:' + req.socket.localPort);
          return sendJson(res, { ok: true, file: path.relative(path.resolve(HERE, '../..'), file) });
        } catch (e) { return sendJson(res, { ok: false, error: e.message.split(String.fromCharCode(10))[0] }); }
      }
      if (p === '/__sim/gh/latest.json') return sendJson(res, mock.ghLatest());
      if (p.startsWith('/__sim/gh/') && p.endsWith('.bin')) {
        res.writeHead(200, { 'Content-Type': 'application/octet-stream' }); res.end(mock.FAKE_FW); return;
      }

      // --- web UI z firmware/web/ ---
      if (p === '/sw.js') { res.writeHead(404); res.end(); return; } // service worker v simulátoru ne
      const rel = p === '/' ? 'index.html' : p.slice(1);
      const file = path.resolve(WEB, rel);
      if (!file.startsWith(WEB + path.sep)) { res.writeHead(403); res.end(); return; }
      if (rel === 'index.html') {
        return sendFile(res, file, html => html.replace('<head>', '<head>\n<script src="/__sim/inject.js"></script>'));
      }
      return sendFile(res, file);
    } catch (e) {
      console.error(e); try { res.writeHead(500); res.end(String(e)); } catch { }
    }
  });
  return new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(port, '127.0.0.1', () => resolve(server));
  });
}

// Spuštění z příkazové řádky
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const pi = args.indexOf('--port');
  const port = pi >= 0 ? +args[pi + 1] : 8080;
  startServer(port).then(() => {
    const u = `http://localhost:${port}/sim`;
    console.log(`Simulátor web UI běží: ${u}   (Ctrl+C = konec)`);
    console.log(`Web UI zdroj: ${WEB}`);
    if (args.includes('--open')) spawn('cmd', ['/c', 'start', '', u], { detached: true, stdio: 'ignore' });
  }).catch(e => { console.error('Nelze spustit server:', e.message); process.exit(1); });
}
