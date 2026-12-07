// Service worker aplikace FlightControler (PWA).
// - Uloží do telefonu stránku, manifest a ikony -> nainstalovaná aplikace
//   se otevře i bez připojení k modulu (např. na mobilních datech).
// - Statické soubory: nejdřív síť (modul) s krátkým časovým limitem, při
//   úspěchu se uložená kopie obnoví (po aktualizaci FW tak telefon dostane
//   novou verzi stránky); bez modulu se použije uložená kopie.
// - /api/* jde vždy přímo na modul (nic se neukládá - živá data).
// - Dotazy na jiné servery (GitHub - stažení FW) jdou mimo service worker.
const CACHE = 'fc-app-v1';
const SHELL = ['/', '/manifest.webmanifest', '/icon-192.png', '/icon-512.png'];
const NET_TIMEOUT_MS = 3000;

// Instalace: soubory po jednom (modul má na HTTPS jen 2 spojení a při
// dalším zavře nejstarší - addAll() se 4 dotazy najednou pak selhal celý
// a aplikace se bez modulu nespustila). Každý soubor 3 pokusy; chyba
// jednotlivého souboru instalaci nezastaví - co chybí, doplní se při
// dalším otevření s modulem (fetch níže ukládá každou úspěšnou odpověď).
async function cacheShell() {
  const c = await caches.open(CACHE);
  for (const path of SHELL) {
    for (let i = 0; i < 3; i++) {
      try {
        const res = await fetch(path, { cache: 'no-cache' });
        if (res.ok) { await c.put(path, res); break; }
      } catch (err) { /* další pokus */ }
    }
  }
}

self.addEventListener('install', e => {
  e.waitUntil(cacheShell().then(() => self.skipWaiting()));
});

self.addEventListener('activate', e => {
  e.waitUntil(
    caches.keys()
      .then(keys => Promise.all(keys.filter(k => k !== CACHE).map(k => caches.delete(k))))
      .then(() => self.clients.claim())
  );
});

function fromNetwork(req) {
  const ctl = new AbortController();
  const t = setTimeout(() => ctl.abort(), NET_TIMEOUT_MS);
  return fetch(req, { signal: ctl.signal, cache: 'no-cache' }).finally(() => clearTimeout(t));
}

self.addEventListener('fetch', e => {
  const req = e.request;
  if (req.method !== 'GET') return;
  const url = new URL(req.url);
  if (url.origin !== self.location.origin) return;   // GitHub apod.
  if (url.pathname.startsWith('/api/')) return;      // živá data z modulu
  if (url.pathname === '/sw.js') return;

  const key = req.mode === 'navigate' ? '/' : url.pathname;
  e.respondWith(
    fromNetwork(req)
      .then(res => {
        if (res.ok) {
          const copy = res.clone();
          caches.open(CACHE).then(c => c.put(key, copy));
        }
        return res;
      })
      .catch(() => caches.match(key).then(r => r || Response.error()))
  );
});
