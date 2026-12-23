// Napodobenina API modulu (/api/*) - tvar odpovÄ›dĂ­ odpovĂ­dĂˇ
// firmware/webui.cpp. Stav (nastavenĂ­, bÄ›ĹľĂ­cĂ­ kalibrace...) je spoleÄŤnĂ˝ pro
// celĂ˝ server; scĂ©nĂˇĹ™ a "zmrazenĂ­" ÄŤasu si nese kaĹľdĂ˝ prohlĂ­ĹľeÄŤ v cookie.
import crypto from 'node:crypto';

// Rozsahy = PARAM_TABLE v firmware/settings.cpp
export const LIMITS = {
  gain_rudder: [0.1, 1], gain_elevator: [0.1, 1], gain_aileron: [0.1, 1], kd_angle: [0, 1],
  gain_roll_to_rudder: [0, 1], max_correction: [0, 1], max_altitude_m: [0, 600], k_alt: [0.1, 2],
  alt_climb_thresh: [1, 15], alt_time_budget: [5, 30], kp_descent: [0.05, 1],
  rudder_alt_limit: [20, 100], alt_hysteresis: [1, 20], failsafe_pitch: [-15, 0],
  rudder_failsafe: [5, 20],
  pilot_priority: [0.1, 1], return_time: [0.5, 10], pitch_limit: [10, 60], hdg_max_bank: [0, 15], rescue_pitch: [-15, 0], rescue_throttle: [0, 100],
  autotrim_min_alt: [0, 100],
  batt_r1: [0, 1000], batt_r2: [0.1, 1000],
};

// VĂ˝chozĂ­ hodnoty = firmware/settings.h
const DEFAULT_SETTINGS = {
  gain_rudder: 0.4, gain_elevator: 0.4, gain_aileron: 0.4, kd_angle: 0.1, gain_roll_to_rudder: 0,
  max_correction: 1, pilot_priority: 0.5, return_time: 3, pitch_limit: 30, hdg_max_bank: 10, rescue_pitch: -3, rescue_throttle: 40, autotrim_min_alt: 30,
  max_altitude_m: 200, k_alt: 0.5, alt_climb_thresh: 5, alt_time_budget: 10, kp_descent: 0.3,
  rudder_alt_limit: 60, alt_hysteresis: 5, failsafe_pitch: -3, rudder_failsafe: 20,
  batt_r1: 10, batt_r2: 1,
  alt_limit_enabled: true, failsafe_enabled: true, fs_gain_floor: true, sc_every_boot: false, batt_adc_enabled: true, matek_curr: true, batt_capacity: 2200, has_ailerons: true,
  baro_rate_hz: 5, input_protocol: 0, output_mode: 0, dshot_mode: 0, dshot_reversed: false,
  mag_remap_x: 1, mag_remap_y: 2, mag_remap_z: 3,
  rev_aL: false, rev_aR: false, rev_el: false, rev_ru: false,
  mode_low: 0, mode_mid: 1, mode_high: 2,
  ch_throttle: 3, ch_aileronL: 1, ch_aileronR: 6, ch_elevator: 2, ch_rudder: 4,
  ch_mode: 7, ch_emergency: 8, ch_autotrim: 9, ch_arm: 5,
  ep_min_aL: -100, ep_max_aL: 100, ep_min_aR: -100, ep_max_aR: 100,
  ep_min_el: -100, ep_max_el: 100, ep_min_ru: -100, ep_max_ru: 100,
  // Auto Trim (jen ke cteni, null = osa bez korekce) - ukazka: bez motoru hotovo, s motorem jen kridelka a vyskovka
  at_g_aL: 1.4, at_g_aR: -1.2, at_g_el: 3.1, at_g_ru: -0.6, at_p_aL: 1.8, at_p_aR: -1.5, at_p_el: 1.2, at_p_ru: null,
  at_pe_aL: 45, at_pe_aR: 45, at_pe_el: 45, at_pe_ru: null,
  nt_aL: 0, nt_aR: 0, nt_el: 4, nt_ru: -2, // neutrĂˇly gimbalĹŻ (jen ke ÄŤtenĂ­, null = nekalibrovĂˇno)
};

export const MODULE_VERSION = '1.4.0';
export const NEWER_VERSION = '1.3.0';

// FaleĹˇnĂ˝ "firmware" pro simulovanĂ© staĹľenĂ­ z GitHubu (ovÄ›Ĺ™uje se SHA-256)
export const FAKE_FW = Buffer.alloc(256 * 1024, 0xA5);
const FAKE_FW_SHA = crypto.createHash('sha256').update(FAKE_FW).digest('hex');
export function ghLatest() {
  return {
    version: NEWER_VERSION, file: 'firmware/FlightControler-latest.bin',
    url: 'https://raw.githubusercontent.com/OK2MTW/FlightControler-firmware/main/firmware/FlightControler-latest.bin',
    size: FAKE_FW.length, sha256: FAKE_FW_SHA, date: '2026-12-20',
    notes: 'UkĂˇzkovĂˇ verze ze simulĂˇtoru', source: 'websim',
  };
}

const T0 = Date.now();
const FROZEN_T = 1.7; // s - pevnĂ˝ okamĹľik pro opakovatelnĂ© snĂ­mky

let st;
export function resetState() {
  st = {
    settings: structuredClone(DEFAULT_SETTINGS),
    wifiKeepOn: false,
    altOffset: 0,
    selfcheckStart: 0, selfcheckDone: false,
    accel: null, accelDone: false,
    magCalEnd: 0, magCalDone: false,
    gimbal: null,                // {step, min, max}
    neutralsVerified: true,
    nt: { res: 0, axis: 0, seq: 0 }, // vĂ˝sledek UloĹľit / OvÄ›Ĺ™it stĹ™edy
    servo: null,
    bootAt: Date.now() - 345000, // uptime pĹ™i startu 345 s
    partition: 'app0',
    rebootUntil: 0,
  };
}
resetState();

export function isRebooting() { return Date.now() < st.rebootUntil; }

function clampSettings(input) {
  const s = structuredClone(st.settings);
  for (const [k, v] of Object.entries(input || {})) {
    if (!(k in s)) continue;
    if (LIMITS[k] && typeof v === 'number') s[k] = Math.min(LIMITS[k][1], Math.max(LIMITS[k][0], v));
    else if (typeof s[k] === typeof v) s[k] = v;
  }
  return s;
}

export function getSettings() { return st.settings; }
export function postSettings(body) { st.settings = clampSettings(body); return st.settings; }

export function getVersion() {
  return {
    build: 'Dec  6 2026 14:02:11', version: MODULE_VERSION, partition: st.partition,
    uptimeS: Math.round((Date.now() - st.bootAt) / 1000), resetReason: 1, chipId: 'A1B2C3',
    secure: true, certNotAfter: 'Mar  9 13:24:12 2029 GMT',
  };
}

export function postAction(action) {
  const now = Date.now();
  switch (action) {
    case 'start_selfcheck': st.selfcheckStart = now; st.selfcheckDone = false; break;
    case 'start_mag_cal': st.magCalEnd = now + 30000; st.magCalDone = false; break;
    case 'mag_cal_cancel': st.magCalEnd = 0; break;
    case 'start_gimbal_cal': st.gimbal = { step: 0, min: 0, max: 0 }; break;
    case 'gimbal_cal_next_step': if (st.gimbal) { st.gimbal.step++; st.gimbal.min = st.gimbal.max = 0; if (st.gimbal.step > 3) { st.gimbal = null; st.neutralsVerified = true; } } break;
    case 'gimbal_cal_cancel': st.gimbal = null; break;
    case 'neutrals_save': st.nt = { res: 1, axis: 0, seq: st.nt.seq + 1 }; st.neutralsVerified = true; break;
    case 'neutrals_check': st.nt = { res: 2, axis: 0, seq: st.nt.seq + 1 }; st.neutralsVerified = true; break;
    case 'start_accel_cal': st.accel = { state: 1, step: 0, err: 0, avgEnd: 0 }; break;
    case 'accel_cal_capture': if (st.accel && st.accel.state === 1) { st.accel.state = 2; st.accel.avgEnd = now + 2000; } break;
    case 'accel_cal_cancel': st.accel = null; break;
    case 'wifi_keep_on': st.wifiKeepOn = true; break;
    case 'wifi_keep_off': st.wifiKeepOn = false; break;
    case 'zero_altitude': st.altOffset = lastAlt; break;
    case 'autotrim_clear': for (const k of Object.keys(st.settings)) if (k.startsWith('at_')) st.settings[k] = null; break;
    case 'factory_reset': resetState(); break;
    default: break;
  }
  return { ok: true };
}

// 6-bodovĂˇ kalibrace akcelerometru (firmware/accel_cal.cpp): mÄ›Ĺ™enĂ­ trvĂˇ 2 s,
// "senzor" je vĹľdy natoÄŤenĂ˝ pĹ™esnÄ› tak, jak krok chce (poĹ™adĂ­ os Z, X, Y).
const ACC_RAW = [[0.02, -0.01, 1.0], [0.01, 0.02, -0.98], [1.0, 0.03, 0.05], [-0.99, 0, 0.04], [0.02, 1.01, 0.03], [0.01, -0.99, 0.02]];
const ACC_AXIS = [2, 2, 0, 0, 1, 1], ACC_SIGN = [1, -1, 1, -1, 1, -1];
function accelCal() {
  const a = st.accel;
  if (a && a.state === 2 && Date.now() >= a.avgEnd) {
    a.step++; a.state = 1;
    if (a.step >= 6) { a.state = 3; st.accelDone = true; }
  }
  const step = a ? a.step : 0;
  const busy = a && a.state < 3;
  let used = 0;
  for (let i = 0; i + 1 < step; i += 2) used |= 1 << ACC_AXIS[i];
  return {
    accelCalState: a ? a.state : 0, accelCalStep: step, accelCalErr: a ? a.err : 0,
    accelCalNeedAxis: busy && step % 2 ? ACC_AXIS[step - 1] : -1,
    accelCalNeedSign: busy && step % 2 ? -ACC_SIGN[step - 1] : 0,
    accelCalUsedMask: used,
    accelRaw: busy ? ACC_RAW[step] : ACC_RAW[0],
    accelCalOffset: [0.012, -0.008, 0.021], accelCalScale: [0.998, 1.003, 0.991],
  };
}

export function postServoTest(body) { st.servo = body && body.active ? body : null; return { ok: true }; }

export function otaDone() {
  // modul se "restartuje": 3 s nedostupnĂ˝, pak bÄ›ĹľĂ­ z druhĂ©ho oddĂ­lu
  st.rebootUntil = Date.now() + 3000;
  st.bootAt = st.rebootUntil;
  st.partition = st.partition === 'app0' ? 'app1' : 'app0';
}

let lastAlt = 0;
export function getTelemetry(scenario, frozen) {
  const now = Date.now();
  const t = frozen ? FROZEN_T : (now - T0) / 1000;
  const sin = (p, a) => a * Math.sin(t * 2 * Math.PI / p);
  const r1 = v => Math.round(v * 10) / 10;

  const uncal = scenario === 'uncal';
  const sens = scenario === 'sensors';
  const failsafe = scenario === 'failsafe' || scenario === 'landed';
  const nolink = scenario === 'nolink';
  const landed = scenario === 'landed';
  const altlim = scenario === 'altlimit';
  const disarm = scenario === 'disarm';

  // selfcheck: 5 s REFERENCE, 0,6 s pĂ­pnutĂ­, pak platnĂ˝
  let scPhase = 0;
  if (st.selfcheckStart) {
    const dt = now - st.selfcheckStart;
    if (dt < 5000) scPhase = 1; else if (dt < 5600) scPhase = 2; else { st.selfcheckStart = 0; st.selfcheckDone = true; st.neutralsVerified = true; }
  }
  let magState = 0, magRemain = 0;
  if (st.magCalEnd) {
    if (now < st.magCalEnd) { magState = 1; magRemain = st.magCalEnd - now; }
    else { st.magCalEnd = 0; st.magCalDone = true; }
  }
  if (st.magCalDone && !st.magCalEnd) magState = 2;

  const alt = altlim ? 204.6 + sin(7, 1.5) : 12.4 + sin(9, 1.2);
  lastAlt = alt;
  const roll = sens ? 0 : sin(6, 8) + 0.6;
  const pitch = sens ? 0 : sin(8.5, 4) - 1.1;
  const link = !failsafe && !nolink;
  const pct = v => Math.round(Math.max(-100, Math.min(100, v)));

  const ch = new Array(16).fill(0);
  if (link) {
    ch[0] = pct(sin(4, 35)); ch[5] = -ch[0]; ch[1] = pct(sin(5.5, 25)); ch[3] = pct(sin(7, 20));
    ch[2] = -100; ch[6] = 0; ch[7] = -100; ch[8] = st.selfcheckStart ? 100 : -100;
    // po UloĹľit/OvÄ›Ĺ™it stĹ™edy jsou kniply puĹˇtÄ›nĂ© (malĂˇ odchylka od neutrĂˇlĹŻ)
    if (st.nt.seq) { const n = st.settings; ch[0] = (n.nt_aL ?? 0) + 1; ch[5] = n.nt_aR ?? 0; ch[1] = (n.nt_el ?? 0) - 1; ch[3] = n.nt_ru ?? 0; }
    if (st.servo) { ch[0] = st.servo.aileronL; ch[5] = st.servo.aileronR; ch[1] = st.servo.elevator; ch[3] = st.servo.rudder; }
  }
  if (st.gimbal) {
    const axisCh = [0, 5, 1, 3][st.gimbal.step];
    st.gimbal.min = Math.min(st.gimbal.min, ch[axisCh]); st.gimbal.max = Math.max(st.gimbal.max, ch[axisCh]);
  }

  const selfcheckValid = st.selfcheckDone || !uncal;
  const accelValid = !uncal || st.accelDone;
  const neutralsVerified = st.neutralsVerified && (!uncal || st.selfcheckDone);
  const calReady = selfcheckValid && accelValid && neutralsVerified;
  // ARM drĹľĂ­ i bez signĂˇlu; na zemi (disarm), pĹ™i kalibraci a bez kalibrace DISARM
  const busy = !!(st.selfcheckStart || st.gimbal || st.magCalEnd || (st.accel && st.accel.state < 3));
  const armed = calReady && !disarm && !busy;
  const armBlock = armed ? 0 : !accelValid ? 1 : !selfcheckValid ? 2 : !neutralsVerified ? 3 :
    !link ? 5 : busy ? 7 : 0;
  if (link) ch[4] = armed ? 100 : -100;
  const magValid = st.magCalDone || !uncal;
  const heading = (87 + t * 6) % 360;

  return {
    rollDeg: r1(roll), pitchDeg: r1(pitch), yawRateDps: r1(sin(5, 3)),
    headingDeg: Math.round(heading), headingValid: !sens && magValid,
    altitudeM: r1(alt - st.altOffset), climbRateMs: r1(altlim ? 0.4 : sin(9, 0.8)),
    battVoltage: Math.round((11.84 + sin(20, 0.05)) * 100) / 100, battActive: st.settings.batt_adc_enabled,
    matekKind: 2, matekFw: '0.0.0', matekBl: 0, matekId: 0,   // původní Matek (FC IO je zatím jen lokální)
    matekBattValid: !uncal, matekBattVoltage: 11.8, matekBattCurrent: st.settings.matek_curr ? 3.2 : 0,
    matekBattCapacityMah: st.settings.matek_curr ? 420 : 0, matekBattRemainingPct: st.settings.matek_curr && st.settings.batt_capacity > 0 ? Math.max(0, 100 - Math.floor(42000 / st.settings.batt_capacity)) : 0,
    wifiKeepOn: st.wifiKeepOn,
    imuOk: !sens, baroOk: !sens, magOk: !sens, i2cHealthy: !sens,
    crsfLinkOk: link, crsfFrameIntervalMs: link ? 20 : 0,
    flightMode: 1,
    sysState: st.selfcheckStart ? 1 : failsafe ? 2 : altlim ? 3 : nolink ? 4 : 0,
    stab: {
      active: !st.selfcheckStart && !st.gimbal, kRoll: Math.max(0, Math.min(1, 1 - Math.abs(ch[0]) / 50)), kPitch: 1, kYaw: 1,
      corrRoll: r1(sin(4, 6)), corrPitch: r1(sin(6, 3)), corrRud: r1(sin(5, 4)),
      rollTarget: 0, hdgHold: Math.abs(ch[0]) < 5, hdgErr: r1(sin(7, 2)), rescueMotor: false,
    },
    autotrim: { phase: 0, result: 3, detail: 12, seq: 1, power: true, applied: [1.4, -1.2, 3.1, -0.6] },
    landDetected: landed, landStillMs: landed ? 7000 : 0, landProof: landed ? 1 : 0,
    selfcheckPhase: scPhase, selfcheckValid, selfcheckErr: 0, selfcheckErrAxis: 0,
    armed, armBlock, calReady, neutralsVerified,
    accelValid, ...accelCal(),
    magCalState: magState, magCalRemainingMs: magRemain,
    gimbalCalState: st.gimbal ? 1 : 0, gimbalCalStep: st.gimbal ? st.gimbal.step : 0,
    gimbalCalMinPercent: st.gimbal ? st.gimbal.min : 0, gimbalCalMaxPercent: st.gimbal ? st.gimbal.max : 0,
    gimbalCalCurPercent: st.gimbal ? ch[[0, 5, 1, 3][st.gimbal.step]] : 0, gimbalCalErr: 0,
    ntResult: st.nt.res, ntResultAxis: st.nt.axis, ntResultSeq: st.nt.seq,
    magValid,
    haveChannels: link, rxByteCount: link ? Math.round(123456 + t * 3200) : 98765,
    channels: ch,
    loopCount: Math.round(t * 500), lastLoopDurationUs: 850,
    heapFree: 61000, heapMin: 42000,
  };
}
