// Simulované telefony: rozměr viewportu v CSS px + poměr pixelů (DPR).
// Fyzické rozlišení = width*dpr x height*dpr. Hodnoty odpovídají profilům
// zařízení v Chrome/Edge DevTools (A55 dopočteno z 1080x2340).
export const DEVICES = {
  a55:      { label: 'Samsung Galaxy A55',  width: 384, height: 832, dpr: 2.8125 },
  pixel8:   { label: 'Google Pixel 8',      width: 412, height: 915, dpr: 2.625 },
  iphone15: { label: 'iPhone 15',           width: 393, height: 852, dpr: 3 },
  iphonese: { label: 'iPhone SE (malý)',    width: 375, height: 667, dpr: 2 },
};

// Scénáře stavu modulu - viz mock.mjs
export const SCENARIOS = {
  normal:    'Normální stav (vše OK, ARM)',
  disarm:    'Na zemi, motor zamčený (DISARM)',
  nolink:    'Ztráta signálu → základní stabilizace',
  failsafe:  'Ztráta signálu → failsafe (řízený sestup)',
  landed:    'Ztráta signálu → dosednuto',
  altlimit:  'Výškový strop aktivní',
  uncal:     'Nekalibrovaný model (nový modul)',
  sensors:   'Chyba senzorů',
  offline:   'Modul nedostupný (telefon mimo WiFi)',
  fwnew:     'V telefonu je novější FW z GitHubu',
};

// Stránky web UI (musí odpovídat TABS v firmware/web/index.html)
export const PAGES = {
  status: 'Stav', channels: 'Konfigurace', monitor: 'Monitor', gains: 'Stabilizace',
  altlimit: 'Řízení výšky', failsafe: 'Failsafe', calib: 'Kalibrace',
  orient: 'Orientace', servotest: 'Test serv', ota: 'FC Info',
};
