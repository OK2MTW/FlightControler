// Vkládá se do index.html JEN v simulátoru (server.mjs), před skript aplikace.
// Do firmware se nedostane.
(function () {
  const cookie = n => (document.cookie.match('(?:^|; )' + n + '=([^;]*)') || [])[1] || '';
  const scenario = cookie('simScenario') || 'normal';
  const https = cookie('simHttps') !== '0'; // výchozí: vypadat jako přes HTTPS

  // 1) Síť: GitHub -> lokální napodobenina, HTTPS test -> rychlé selhání
  const GH = 'https://raw.githubusercontent.com/OK2MTW/FlightControler-firmware/main/';
  const nativeFetch = window.fetch.bind(window);
  window.fetch = function (url, opts) {
    if (typeof url === 'string') {
      if (url.startsWith(GH)) url = '/__sim/gh/' + url.slice(GH.length);
      else if (url.startsWith('https://' + location.hostname + '/')) return Promise.reject(new TypeError('sim: no https'));
    }
    return nativeFetch(url, opts);
  };

  // 2) Service worker v simulátoru vypnout (jinak by držel starou verzi stránky)
  if (navigator.serviceWorker) {
    navigator.serviceWorker.getRegistrations().then(rs => rs.forEach(r => r.unregister())).catch(() => {});
  }

  // 3) Vzhled "jako přes HTTPS" (výchozí) - simulátor běží přes http://localhost,
  //    banner "není HTTPS" a hláška o instalaci by rušily snímky do manuálu.
  if (https) {
    const st = document.createElement('style');
    st.textContent = '#sec-banner{display:none!important}';
    document.documentElement.appendChild(st);
    window.addEventListener('load', () => {
      const el = document.getElementById('app-state');
      if (el) el.innerHTML = '<span class="badge warn">Instalace přes menu prohlížeče</span> (návod níže) - nebo je už nainstalovaná';
    });
  }

  // 4) Scénář "novější FW v telefonu": uložit do IndexedDB a jednou načíst znovu
  if (scenario === 'fwnew' && !sessionStorage.getItem('simSeeded')) {
    const r = indexedDB.open('flightcontroler', 1);
    r.onupgradeneeded = () => r.result.createObjectStore('kv');
    r.onsuccess = () => {
      const tx = r.result.transaction('kv', 'readwrite');
      tx.objectStore('kv').put({
        version: '2026-12-20_0900', size: 262144, sha256: '-', notes: 'Ukázková verze ze simulátoru',
        date: '2026-12-20', blob: new Blob([new Uint8Array(262144)], { type: 'application/octet-stream' }),
      }, 'fw');
      tx.oncomplete = () => { sessionStorage.setItem('simSeeded', '1'); location.reload(); };
    };
  } else if (scenario !== 'fwnew' && sessionStorage.getItem('simSeeded')) {
    sessionStorage.removeItem('simSeeded');
    indexedDB.deleteDatabase('flightcontroler');
  }
  // automatická kontrola GitHubu jen na vyžádání (tlačítko), ne při každém offline
  if (scenario === 'offline') localStorage.setItem('fc.ghLastCheck', String(Date.now()));
})();
