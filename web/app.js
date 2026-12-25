/* 6 Snowflake 7 studio: the FM-1 firmware (web/6snowflake7.wasm, the same C) runs here on the page's thread; its audio goes
 * to an AudioWorklet through a short queue. Nothing here composes or synthesises: the firmware does it all. */
'use strict';
(() => {
  const SR = 44100, CHUNK = 512;
  const $ = (id) => document.getElementById(id);
  const reduceMotion = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const PG = { HOME: 0, HABIT: 1, W1: 2, W2: 3, VOICE: 4, ENV: 5, SHIM: 6, SONG: 7, MIX: 8, DRUMS: 9, GALLERY: 10, ARP: 11, GLOBAL: 12, CODE: 13 };
  const BTN = { OCT_DOWN: 0, OCT_UP: 1 };
  const STORE_KEY = 'sixfold-store-v3', THUMB_KEY = 'sixfold-thumbs';

  let ex = null;            // the wasm exports
  const mem8 = () => new Uint8Array(ex.memory.buffer);
  const cstr = (p) => { const m = mem8(); let e = p; while (m[e]) e++; return new TextDecoder().decode(m.subarray(p, e)); };
  const get = (id) => ex.wasm_get(id) >>> 0;
  const text = (id, arg = 0) => cstr(ex.wasm_text(id, arg >>> 0));
  const knob = (pg, k) => ex.wasm_knob_get(pg, k);
  const knobSet = (pg, k, v) => ex.wasm_knob_set(pg, k, v | 0);
  const knobText = (pg, k) => cstr(ex.wasm_knob_text(pg, k));
  const codeText = (c) => cstr(ex.wasm_code_text(c));   // codes are plain numbers here (34 bits)
  const curCode = () => ex.wasm_code(0);
  function parseCode(s) {
    const p = ex.wasm_buf(), b = new TextEncoder().encode(String(s).slice(0, 20) + '\0');
    mem8().set(b.subarray(0, 32), p);
    return ex.wasm_parse_code(p);
  }

  /* ------------------------------------------------------------------ settings in localStorage */
  let lastStore = '';
  function storeLoad() {
    try {
      const s = localStorage.getItem(STORE_KEY);
      if (!s) return false;
      const bytes = Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
      if (bytes.length !== ex.wasm_store_size()) return false;
      mem8().set(bytes, ex.wasm_store_ptr());
      ex.wasm_store_loaded();
      lastStore = s;
      return true;
    } catch (e) { return false; }
  }
  function storeSave() {
    const b = mem8().subarray(ex.wasm_store_ptr(), ex.wasm_store_ptr() + ex.wasm_store_size());
    let s = '';
    for (const x of b) s += String.fromCharCode(x);
    s = btoa(s);
    if (s !== lastStore) { try { localStorage.setItem(STORE_KEY, s); lastStore = s; } catch (e) { /* private mode */ } }
  }
  let thumbs = {};
  try { thumbs = JSON.parse(localStorage.getItem(THUMB_KEY) || '{}'); } catch (e) { thumbs = {}; }

  /* ------------------------------------------------------------------ audio */
  const WORKLET = `
class SnowOut extends AudioWorkletProcessor {
  constructor() { super(); this.q = []; this.c = null; this.pos = 0; this.used = 0; this.n = 0;
    this.step = 44100 / sampleRate; this.port.onmessage = (e) => this.q.push(e.data); }
  process(_, outs) {
    const L = outs[0][0], R = outs[0][1] || outs[0][0];
    for (let i = 0; i < L.length; i++) {
      if (!this.c || this.pos >= this.c.length / 2) {
        if (this.c) { this.pos -= this.c.length / 2; this.used += this.c.length / 2; }
        this.c = this.q.shift() || null;
        if (!this.c) { L[i] = R[i] = 0; this.pos = 0; continue; }
      }
      const j = Math.floor(this.pos), f = this.pos - j, c = this.c, n = c.length / 2, k = j + 1 < n ? j + 1 : j;
      L[i] = c[2 * j] + (c[2 * k] - c[2 * j]) * f;
      R[i] = c[2 * j + 1] + (c[2 * k + 1] - c[2 * j + 1]) * f;
      this.pos += this.step;
    }
    if (++this.n % 8 === 0) this.port.postMessage(this.used + Math.floor(this.pos));
    return true;
  }
}
registerProcessor('snow67-out', SnowOut);`;
  let ctx = null, node = null, spNode = null, spQueue = [], sent = 0, used = 0, vol = 0.8;
  let idleT0 = performance.now(), idleSent = 0, rec = null;

  async function startAudio() {
    if (ctx) { if (ctx.state !== 'running') await ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    try { ctx = new AC({ sampleRate: SR, latencyHint: 'interactive' }); } catch (e) { ctx = new AC(); }
    try {
      const url = URL.createObjectURL(new Blob([WORKLET], { type: 'application/javascript' }));
      await ctx.audioWorklet.addModule(url);
      node = new AudioWorkletNode(ctx, 'snow67-out', { numberOfInputs: 0, outputChannelCount: [2] });
      node.port.onmessage = (e) => { used = e.data; };
      node.connect(ctx.destination);
    } catch (e) {                                  // no AudioWorklet: a ScriptProcessor pulls the same queue
      spNode = ctx.createScriptProcessor(4096, 0, 2);
      const step = SR / ctx.sampleRate; let c = null, pos = 0;
      spNode.onaudioprocess = (ev) => {
        const L = ev.outputBuffer.getChannelData(0), R = ev.outputBuffer.getChannelData(1);
        for (let i = 0; i < L.length; i++) {
          if (!c || pos >= c.length / 2) { if (c) { pos -= c.length / 2; used += c.length / 2; } c = spQueue.shift() || null; if (!c) { L[i] = R[i] = 0; pos = 0; continue; } }
          const j = Math.floor(pos); L[i] = c[2 * j]; R[i] = c[2 * j + 1]; pos += step;
        }
      };
      spNode.connect(ctx.destination);
    }
    sent = used = 0;
    if (ctx.state !== 'running') await ctx.resume();
  }

  function renderChunk(send) {
    ex.wasm_step(Math.floor(performance.now()) >>> 0);
    const p = ex.wasm_audio_process(CHUNK);
    const pcm = new Int16Array(ex.memory.buffer, p, CHUNK * 2);
    if (!send) return;
    const f = new Float32Array(CHUNK * 2), g = vol / 32768;
    for (let i = 0; i < f.length; i++) f[i] = pcm[i] * g;
    if (rec) rec.push(Int16Array.from(pcm));
    if (node) node.port.postMessage(f, [f.buffer]); else spQueue.push(f);
    sent += CHUNK;
  }
  function pump() {
    if (!ex) return;
    if (ctx && ctx.state === 'running') {
      const target = (document.hidden ? 1.5 : spNode ? 0.25 : 0.12) * SR;
      let n = 0;
      while (sent - used < target && n++ < 64) renderChunk(true);
      if (n === 0) ex.wasm_step(Math.floor(performance.now()) >>> 0);
    } else {                                       // no sound yet: the firmware still runs in real time, silently
      const want = Math.floor((performance.now() - idleT0) / 1000 * SR);
      let n = 0;
      while (idleSent < want && n++ < 16) { renderChunk(false); idleSent += CHUNK; }
      if (idleSent < want) idleSent = want;
      if (n === 0) ex.wasm_step(Math.floor(performance.now()) >>> 0);
    }
  }

  /* ------------------------------------------------------------------ the flake */
  const fc = document.createElement('canvas'); fc.width = fc.height = 720;   // the flake, drawn for the gallery's pictures
  const fx = fc.getContext('2d');
  let geo = null;
  function buildGeo() {
    const D = ex.wasm_flake_dim(), R = (D - 1) / 2, W = fc.width, s = (W * 0.47) / (Math.sqrt(3) * R);
    const cells = [];
    for (let r = -R; r <= R; r++) for (let q = -R; q <= R; q++) {
      const d = (Math.abs(q) + Math.abs(r) + Math.abs(q + r)) / 2;
      if (d > R) continue;
      const x = s * Math.sqrt(3) * (q + r / 2), y = s * 1.5 * r;
      const ang = (Math.atan2(y, x) * 180 / Math.PI + 30 + 360) % 360;
      cells.push({ i: (r + R) * D + (q + R), x: W / 2 + x, y: W / 2 + y, d, sec: Math.floor(ang / 60) % 6 });
    }
    const hex = [];
    for (let k = 0; k < 6; k++) { const a = Math.PI / 180 * (60 * k - 30); hex.push([Math.cos(a) * s * 1.04, Math.sin(a) * s * 1.04]); }
    geo = { D, R, cells, hex, s };
  }
  function drawFlake(into, size) {
    const c = into || fx, W = size || fc.width, sc = W / fc.width;
    const NO = ex.wasm_nofreeze(), map = new Uint16Array(ex.memory.buffer, ex.wasm_flake_map(), geo.D * geo.D);
    let maxStep = 1;
    for (const cl of geo.cells) { const v = map[cl.i]; if (v !== NO && v > maxStep) maxStep = v; }
    const playing = !into && get(0) && !get(6);
    let arm = -1, rad = 0, played = 0;
    if (playing) {
      const st = get(1), spsec = get(3) * 16;
      arm = Math.min(5, Math.floor(st / spsec));
      rad = get(23) ? Math.floor((st % spsec) * (get(8) + 1) / spsec) : geo.R;
      played = arm;
    }
    c.clearRect(0, 0, W, W);
    c.save(); c.scale(sc, sc);
    for (const cl of geo.cells) {
      const v = map[cl.i];
      if (v === NO) continue;
      const age = v / maxStep;
      let fill;
      if (playing && cl.sec === arm && cl.d <= rad) fill = `hsl(39 100% ${62 + 20 * age}%)`;
      else if (playing && cl.sec < played) fill = `hsl(205 70% ${78 + 18 * age}%)`;
      else fill = `hsl(212 ${55 - 30 * age}% ${66 + 30 * age}%)`;
      c.fillStyle = fill;
      c.beginPath();
      const h = geo.hex;
      c.moveTo(cl.x + h[0][0], cl.y + h[0][1]);
      for (let k = 1; k < 6; k++) c.lineTo(cl.x + h[k][0], cl.y + h[k][1]);
      c.fill();
    }
    c.restore();
  }

  /* ------------------------------------------------------------------ the Habit Pad */
  const pad = $('pad'), px = pad.getContext('2d');
  const NK_COL = ['#5d86b8', '#3496b0', '#6c9aa3', '#9fb7d9', '#cfe1f5', '#7ea6cf'];
  let padBg = null;
  function padBackground() {
    const W = pad.width, H = pad.height, img = px.createImageData(W, H), names = {};
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const t = Math.min(31, Math.floor(x / W * 32)), h = Math.min(31, Math.floor((1 - y / H) * 32));
      const n = ex.wasm_nakaya(t, h), col = NK_COL[n % 6], o = (y * W + x) * 4;
      img.data[o] = parseInt(col.slice(1, 3), 16) * 0.42; img.data[o + 1] = parseInt(col.slice(3, 5), 16) * 0.42;
      img.data[o + 2] = parseInt(col.slice(5, 7), 16) * 0.5; img.data[o + 3] = 255;
      (names[n] = names[n] || []).push([x, y]);
    }
    padBg = { img, labels: Object.entries(names).map(([n, pts]) => {
      let sx = 0, sy = 0; for (const p of pts) { sx += p[0]; sy += p[1]; }
      return { name: text(4, +n), x: sx / pts.length, y: sy / pts.length };
    }) };
  }
  function drawPad() {
    const W = pad.width, H = pad.height, t = knob(PG.HOME, 0), h = knob(PG.HOME, 1);
    px.putImageData(padBg.img, 0, 0);
    px.font = '600 13px system-ui'; px.textAlign = 'center'; px.fillStyle = 'rgba(234,244,255,.85)';
    for (const l of padBg.labels) px.fillText(l.name, l.x, l.y);
    px.fillStyle = 'rgba(188,214,242,.8)'; px.textAlign = 'left'; px.fillText('0 °C', 6, H - 6);
    px.textAlign = 'right'; px.fillText('−30 °C', W - 6, H - 6);
    px.textAlign = 'left'; px.fillText('↑ more moisture', 6, 16);
    const x = t / 127 * W, y = (1 - h / 127) * H;
    px.strokeStyle = '#ffc46b'; px.lineWidth = 3; px.beginPath(); px.arc(x, y, 11, 0, 7); px.stroke();
    px.fillStyle = '#ffc46b'; px.beginPath(); px.arc(x, y, 3, 0, 7); px.fill();
    const hab = text(4, ex.wasm_nakaya(t >> 2, h >> 2));
    pad.setAttribute('aria-valuetext', `${knobText(PG.HOME, 0).replace('-', '−')}, humidity ${Math.round(h * 100 / 127)} percent: ${hab.toLowerCase()} weather`);
  }
  function padSet(t, h) { knobSet(PG.HOME, 0, Math.max(0, Math.min(127, t))); knobSet(PG.HOME, 1, Math.max(0, Math.min(127, h))); drawPad(); }
  function padPointer(e) {
    const r = pad.getBoundingClientRect();
    padSet(Math.round((e.clientX - r.left) / r.width * 127), Math.round((1 - (e.clientY - r.top) / r.height) * 127));
  }
  pad.addEventListener('pointerdown', (e) => { pad.setPointerCapture(e.pointerId); padPointer(e); });
  pad.addEventListener('pointermove', (e) => { if (e.buttons) padPointer(e); });
  pad.addEventListener('keydown', (e) => {
    const t = knob(PG.HOME, 0), h = knob(PG.HOME, 1), d = e.shiftKey ? 16 : 4;
    const m = { ArrowRight: [d, 0], ArrowLeft: [-d, 0], ArrowUp: [0, d], ArrowDown: [0, -d] }[e.key];
    if (m) { e.preventDefault(); padSet(t + m[0], h + m[1]); }
  });

  /* ------------------------------------------------------------------ controls */
  const forms = $('forms');
  for (let i = 0; i < 6; i++) {
    const l = document.createElement('label');
    l.innerHTML = `<input type="radio" name="form" value="${i}"><span></span>`;
    forms.appendChild(l);
  }
  forms.addEventListener('change', (e) => { knobSet(PG.SONG, 0, +e.target.value); setTimeout(() => caption(true), 150); });
  const scales = $('scales');                    // major, Lydian, Dorian, minor: the same flake in another light
  for (let i = 0; i < 4; i++) {
    const l = document.createElement('label');
    l.innerHTML = `<input type="radio" name="scale" value="${i}"><span>${['Major', 'Lydian', 'Dorian', 'Minor'][i]}</span>`;
    scales.appendChild(l);
  }
  scales.addEventListener('change', (e) => { knobSet(PG.SONG, 1, +e.target.value); setTimeout(() => caption(true), 150); });

  const MOVES = [
    ['Permafrost', 'freeze the rooms (toggle)', true], ['Thaw', 'everything droops and darkens'],
    ['Icefall', 'icicles tumble'], ['Avalanche', 'a rush down, once'],
    ['Whiteout', 'a gust of wind'], ['Hush', 'the drums step out']];
  const moves = $('moves');
  MOVES.forEach(([name, what, toggle], i) => {
    const b = document.createElement('button');
    b.type = 'button'; b.setAttribute('aria-pressed', 'false');
    b.innerHTML = `<b>${name}</b><small>${what}</small>`;
    const down = () => { if (toggle) { ex.wasm_perf(i, 1); ex.wasm_perf(i, 0); return; } ex.wasm_perf(i, 1); b.setAttribute('aria-pressed', 'true'); };
    const up = () => { if (toggle) return; ex.wasm_perf(i, 0); b.setAttribute('aria-pressed', 'false'); };
    b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.setPointerCapture(e.pointerId); down(); });
    for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, up);
    b.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); down(); } });
    b.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') up(); });
    if (toggle) b.dataset.freeze = '1';
    moves.appendChild(b);
  });

  const PEDAL_NOTES = {
    'RIME': 'frost on every attack', 'HEXAD': 'an octave and a fifth above, glittering', 'KOCH': 'echoes at a third and a ninth of the beat',
    'LAKE': 'the twang of a frozen lake', 'SNOW': 'a soft, muffled room', 'CAVE': 'a long ice cave, dripping',
    'WIND': 'wind across the field', 'DECAY': 'how long the rooms ring'};
  const sliders = [];
  function slider(parent, pg, k, note) {
    const lbl = cstr(ex.wasm_knob_label(pg, k)), kind = ex.wasm_knob_kind(pg, k);
    if (!lbl || kind === 13) return;
    const id = `k${pg}-${k}`, d = document.createElement('div');
    d.className = 'sl';
    const max = ex.wasm_knob_max(pg, k), min = kind === 4 ? 39 : 0;
    d.innerHTML = `<label for="${id}"><span>${lbl[0] + lbl.slice(1).toLowerCase()}</span><output id="${id}o"></output></label>` +
      `<input type="range" id="${id}" min="${min}" max="${max}" step="1">` + (note ? `<small>${note}</small>` : '');
    parent.appendChild(d);
    const inp = d.querySelector('input'), out = d.querySelector('output');
    const show = () => { const t = knobText(pg, k); out.textContent = t; inp.setAttribute('aria-valuetext', t); };
    inp.addEventListener('input', () => { knobSet(pg, k, +inp.value); show(); if (pg === PG.HOME) drawPad(); });
    sliders.push({ inp, pg, k, show, kind });
  }
  // the sound, grouped and named as on the FM-1's pages (the button that opens each page in brackets)
  const SOUND_GROUPS = [
    [PG.W1, 'Weather I (FX)', [0, 1, 2, 3]], [PG.W2, 'Weather II (FX ×2)', [0, 1, 2, 3]],
    [PG.SHIM, 'Shimmer (LFO)', [0, 1, 2, 3]], [PG.MIX, 'Mix (SEQ ×2)', [0, 1, 2, 3]],
    [PG.DRUMS, 'Drums (SEQ ×3)', [0, 1]], [PG.HOME, 'Flake (HOME)', [2, 3]],
  ];
  const SOUND_NOTES = { [`${PG.HOME}-2`]: 'how fast the flake grows, and how bright' };
  function buildPedals() {
    const pedals = $('pedals');
    for (const [pg, name, ks] of SOUND_GROUPS) {
      const g = document.createElement('div'); g.className = 'group';
      g.innerHTML = `<h3>${name}</h3>`;
      const box = document.createElement('div'); box.className = 'sliders'; g.appendChild(box);
      for (const k of ks) slider(box, pg, k, SOUND_NOTES[`${pg}-${k}`] || PEDAL_NOTES[cstr(ex.wasm_knob_label(pg, k))]);
      pedals.appendChild(g);
    }
  }
  function syncSliders() {
    for (const s of sliders) {
      if (document.activeElement === s.inp) continue;
      let v = knob(s.pg, s.k);
      if (s.kind === 4 && v < 40) v = 39;
      if (+s.inp.value !== v) s.inp.value = v;
      s.show();
    }
  }

  /* ------------------------------------------------------------------ keyboard (F3..G5, 27 keys) */
  const kbd = $('kbd'), keyEls = [];
  const BLACK = [1, 3, 6, 8, 10];                  // semitones above F: F# G# A# C# D#
  let held = 0;
  const portrait = matchMedia('(orientation: portrait)');
  function buildKeys() {                         // portrait: C4 to C5, 13 wide keys; landscape: all 27
    kbd.textContent = ''; keyEls.length = 0;
    const lo = portrait.matches ? 7 : 0, hi = portrait.matches ? 19 : 26, whites = [];
    for (let k = lo; k <= hi; k++) if (!BLACK.includes(k % 12)) whites.push(k);
    const ww = 100 / whites.length;
    for (let k = lo, wi = 0; k <= hi; k++) {
      const el = document.createElement('div');
      if (BLACK.includes(k % 12)) { el.className = 'b'; el.style.left = `calc(${(wi - 0.32) * ww}% + 6px)`; el.style.width = `calc(${ww * 0.64}% - 4px)`; }
      else { el.className = 'w'; el.style.left = `calc(${wi * ww}% + 6px)`; el.style.width = `calc(${ww}% - 2px)`; wi++; }
      el.dataset.k = k;
      kbd.appendChild(el); keyEls[k] = el;
    }
    kbd.setAttribute('aria-label', `Keyboard, ${portrait.matches ? 'C4 to C5' : 'F3 to G5'}. Focus it and use your computer keys.`);
  }
  buildKeys();
  portrait.addEventListener('change', () => { ptrKeys.clear(); kbdHeld = 0; setHeld(0); buildKeys(); });
  function setHeld(m) { held = m; ex.wasm_set_keys(m >>> 0); keyEls.forEach((el, k) => { if (el) el.classList.toggle('on', !!(m >>> k & 1)); }); }
  // each finger (or the mouse) holds its own key until it lifts, so chords work and no press is lost or left stuck
  const ptrKeys = new Map();
  const ptrHeld = () => { let m = 0; for (const k of ptrKeys.values()) m |= 1 << k; return m; };
  let kbdHeld = 0;                                 // keys held from the computer keyboard
  const syncKeys = () => setHeld(ptrHeld() | kbdHeld);
  // a long press plays or holds; it never opens the browser's menu
  document.addEventListener('contextmenu', (e) => { if (e.target.closest('button, .kbd, .knob, .fmb, #pad, #screen')) e.preventDefault(); });
  kbd.addEventListener('pointerdown', (e) => {
    const k = +e.target.dataset.k; if (isNaN(k)) return;
    e.preventDefault(); kbd.focus({ preventScroll: true }); ensureAudio();
    try { kbd.setPointerCapture(e.pointerId); } catch (err) { /* (an old browser: the move events still come) */ }
    ptrKeys.set(e.pointerId, k); syncKeys();
  });
  kbd.addEventListener('pointermove', (e) => {
    if (!ptrKeys.has(e.pointerId)) return;
    const el = document.elementFromPoint(e.clientX, e.clientY), k = el && el.dataset ? +el.dataset.k : NaN;
    if (!isNaN(k) && k !== ptrKeys.get(e.pointerId)) { ptrKeys.set(e.pointerId, k); syncKeys(); }
  });
  const ptrUp = (e) => { if (ptrKeys.delete(e.pointerId)) syncKeys(); };
  for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) kbd.addEventListener(ev, ptrUp);
  const KEYMAP = { a: 7, w: 8, s: 9, e: 10, d: 11, f: 12, t: 13, g: 14, y: 15, h: 16, u: 17, j: 18, k: 19, o: 20, l: 21, p: 22, ';': 23 };
  kbd.addEventListener('keydown', (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const key = e.key.toLowerCase();
    if (key === 'z' || key === 'x') { e.preventDefault(); if (!e.repeat) ex.wasm_tap_btn(key === 'z' ? BTN.OCT_DOWN : BTN.OCT_UP); return; }
    const k = KEYMAP[key];
    if (k === undefined) return;
    e.preventDefault();
    if (!e.repeat) { ensureAudio(); kbdHeld |= 1 << k; syncKeys(); }
  });
  kbd.addEventListener('keyup', (e) => { const k = KEYMAP[e.key.toLowerCase()]; if (k !== undefined) { kbdHeld &= ~(1 << k); syncKeys(); } });
  kbd.addEventListener('blur', () => { kbdHeld = 0; syncKeys(); });   // (a finger still down keeps its key)

  /* ------------------------------------------------------------------ the FM-1's own controls */
  const FM_BTN = [['OCT−', 0], ['OCT+', 1], ['HOME', 8], ['FX', 2], ['EDIT', 6], ['ENV', 4], ['LFO', 5], ['SEQ', 11],
    ['ARP', 10], ['GLO', 7], ['SEL', 3], ['REC', 13], ['SAVE', 9], ['PLAY', 12]];
  const ENC = { SELECT: 0, ALGORITHM: 1, KNOB1: 2, PRESETS: 6 };
  const knobEls = [];
  function knobWidget(parent, enc, name, enc_kind) {
    const d = document.createElement('div');
    d.className = 'knob' + (enc_kind ? ' enc' : '');
    d.innerHTML = `<div class="name"></div><div class="dial" role="slider" tabindex="0"></div><div class="val"></div>` +
      `<div class="pm"><button type="button" aria-label="turn left">−</button><button type="button" aria-label="turn right">+</button></div>`;
    parent.appendChild(d);
    const dial = d.querySelector('.dial'), [minus, plus] = d.querySelectorAll('button');
    const turn = (n) => { ensureAudio(); ex.wasm_turn_enc(enc, n); };
    minus.addEventListener('click', () => turn(-1)); plus.addEventListener('click', () => turn(1));
    dial.addEventListener('keydown', (e) => {
      const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[e.key];
      if (n) { e.preventDefault(); turn(n); }
    });
    dial.addEventListener('wheel', (e) => { e.preventDefault(); turn(e.deltaY < 0 ? 1 : -1); }, { passive: false });
    let y0 = null;
    dial.addEventListener('pointerdown', (e) => { dial.setPointerCapture(e.pointerId); y0 = e.clientY; });
    dial.addEventListener('pointermove', (e) => { if (y0 === null) return; const n = Math.trunc((y0 - e.clientY) / 8); if (n) { turn(n); y0 -= n * 8; } });
    dial.addEventListener('pointerup', () => { y0 = null; });
    knobEls.push({ d, dial, enc, name, enc_kind, angle: 0 });
  }
  function buildFm() {
    const kn = $('knobs');
    for (let k = 0; k < 4; k++) knobWidget(kn, ENC.KNOB1 + k, null, false);
    const en = $('encs');
    knobWidget(en, ENC.SELECT, 'FORM', true);
    knobWidget(en, ENC.ALGORITHM, 'VOICE', true);
    knobWidget(en, ENC.PRESETS, 'PRESET', true);
    const fb = $('fmbtns');
    for (const [lbl, id] of FM_BTN) {
      const b = document.createElement('button');
      b.type = 'button'; b.textContent = lbl; b.dataset.id = id;
      const down = () => { ensureAudio(); ex.wasm_set_btn(id, 1); b.classList.add('held'); };
      const up = () => { ex.wasm_set_btn(id, 0); b.classList.remove('held'); };
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); b.setPointerCapture(e.pointerId); down(); });
      for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, up);
      b.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); down(); } });
      b.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') up(); });
      b.addEventListener('blur', () => { if (b.classList.contains('held')) up(); });
      fb.appendChild(b);
    }
  }
  function updateFm() {
    const pg = get(9);
    for (const k of knobEls) {
      let name = k.name, val = '', ang = 0;
      if (!k.enc_kind) {
        const i = k.enc - ENC.KNOB1;
        name = cstr(ex.wasm_knob_label(pg, i)) || '—';
        val = knobText(pg, i);
        const max = ex.wasm_knob_max(pg, i) || 1;
        ang = -135 + 270 * Math.min(1, knob(pg, i) / max);
      } else if (k.enc === ENC.SELECT && (pg === PG.CODE || pg === PG.GALLERY)) {   // the place / the slot, as knob 1
        name = cstr(ex.wasm_knob_label(pg, 0)); val = knobText(pg, 0);
        ang = pg === PG.CODE ? -135 + 45 * (parseInt(val, 10) - 1) : -135 + 270 * knob(pg, 0) / 7;
      } else if (k.enc === ENC.ALGORITHM && pg === PG.CODE) {                          // the character, as knob 2
        name = cstr(ex.wasm_knob_label(pg, 1)); val = knobText(pg, 1); ang = 0;
      } else if (k.enc === ENC.SELECT) { val = text(1, get(10)); ang = -135 + 54 * get(10); }
      else if (k.enc === ENC.ALGORITHM) { const h = knob(PG.VOICE, 0); val = text(3, h); ang = -135 + 45 * h; }
      else { val = text(8, get(11)); ang = -135 + 24.5 * get(11); }
      if (k.d.dataset.v !== name + val) {
        k.d.dataset.v = name + val;
        k.d.querySelector('.name').textContent = name;
        k.d.querySelector('.val').textContent = val;
        k.dial.setAttribute('aria-label', name);
        k.dial.setAttribute('aria-valuetext', val || 'not used on this page');
        k.d.querySelectorAll('.pm button').forEach((b, j) => b.setAttribute('aria-label', `${name}: turn ${j ? 'right' : 'left'}`));
      }
      k.dial.style.setProperty('--a', `${ang}deg`);
    }
  }

  /* ------------------------------------------------------------------ gallery */
  const gal = $('gallery');
  function thumbFor(code) {
    if (!code || thumbs[code] || get(6) || curCode() !== code) return;
    const c = document.createElement('canvas'); c.width = c.height = 160;
    drawFlake(c.getContext('2d'), 160);
    thumbs[code] = c.toDataURL('image/png');
    try { localStorage.setItem(THUMB_KEY, JSON.stringify(thumbs)); } catch (e) { /* full */ }
  }
  function announce(t) { const r = $('sr'); r.textContent = ''; setTimeout(() => { r.textContent = t; }, 50); }
  let galUndo = null, lastGal = '';                              // { slot, code, timer }: the flake just emptied, for a few seconds
  function drawGallery() {
    gal.textContent = '';
    for (let i = 0; i < get(26); i++) {
      const code = ex.wasm_code(1 + i), li = document.createElement('li');
      const ct = code ? codeText(code) : '';
      const undo = !code && galUndo && galUndo.slot === i;
      li.innerHTML = undo
        ? `<span class="small">Flake ${i + 1} (${codeText(galUndo.code)}) emptied</span><div class="btns"><button type="button" data-a="undo" aria-label="Undo: put ${codeText(galUndo.code)} back in slot ${i + 1}">Undo</button>` +
          `<button type="button" data-a="keep" aria-label="Keep the current flake in slot ${i + 1}">Keep here</button></div>`
        : code
        ? `<img alt="" src="${thumbs[code] || 'icons/icon.svg'}" width="120" height="120" style="width:100%;height:auto;border-radius:50%"><span class="code">${ct}</span>` +
          `<span class="small">${text(1, (code % 4294967296) >>> 29)}</span><div class="btns"><button type="button" data-a="grow" aria-label="Grow flake ${i + 1}, ${ct}">Grow</button>` +
          `<button type="button" data-a="keep" aria-label="Replace flake ${i + 1} with the current flake">Keep here</button>` +
          `<button type="button" data-a="empty" aria-label="Empty slot ${i + 1} (${ct})">Empty</button></div>`
        : `<span class="small">Slot ${i + 1} is empty</span><div class="btns"><button type="button" data-a="keep" aria-label="Keep the current flake in slot ${i + 1}">Keep here</button></div>`;
      li.querySelectorAll('button').forEach((b) => b.addEventListener('click', () => {
        const focusAfter = (a) => { const n = gal.children[i] && gal.children[i].querySelector(`button[data-a="${a}"]`); if (n) n.focus(); };
        if (b.dataset.a === 'grow') { ensureAudio(); ex.wasm_load_code(code, 1); }
        else if (b.dataset.a === 'empty') {
          if (galUndo) clearTimeout(galUndo.timer);
          galUndo = { slot: i, code, timer: setTimeout(() => { galUndo = null; drawGallery(); }, 8000) };
          ex.wasm_gallery_set(i, 0); drawGallery(); storeSave(); focusAfter('undo');
          announce(`Flake ${i + 1} emptied. Undo is there for a few seconds.`);
        } else if (b.dataset.a === 'undo') {
          clearTimeout(galUndo.timer);
          ex.wasm_gallery_set(i, galUndo.code); galUndo = null; drawGallery(); storeSave(); focusAfter('grow');
          announce(`Flake ${i + 1} is back.`);
        } else {
          if (galUndo && galUndo.slot === i) { clearTimeout(galUndo.timer); galUndo = null; }
          thumbFor(curCode()); ex.wasm_gallery_keep(i); drawGallery(); storeSave();
        }
      }));
      gal.appendChild(li);
    }
    lastGal = ''; for (let i = 0; i < get(26); i++) lastGal += ex.wasm_code(1 + i) + ',';
  }

  /* ------------------------------------------------------------------ deep controls */
  const DEEP_NAMES = { [PG.SONG]: 'Song (SEQ)', [PG.VOICE]: 'Voice (EDIT)', [PG.ENV]: 'Envelope (ENV)', [PG.ARP]: 'Drift arp (ARP)', [PG.GLOBAL]: 'Global (GLO)' };
  function buildDeep() {
    const deep = $('deep');
    for (const pg of [PG.SONG, PG.VOICE, PG.ENV, PG.ARP, PG.GLOBAL]) {
      const h = document.createElement('h3'); h.textContent = DEEP_NAMES[pg]; deep.appendChild(h);
      const box = document.createElement('div'); box.className = 'sliders'; deep.appendChild(box);
      for (let k = 0; k < 4; k++) {
        if (pg === PG.SONG && k <= 1) continue;     // the form and scale have their own chips
        if (pg === PG.GLOBAL && k >= 1) continue;   // evolve, motion and start are checkboxes
        slider(box, pg, k);
      }
    }
  }

  /* ------------------------------------------------------------------ status, caption, screen */
  let lastCap = '', lastArm = -2, lastPlaying = -1, lastGrowing = -1, lastCode = -1;
  function caption(force) {
    const playing = get(0), growing = get(6);
    let s;
    if (growing) s = 'A flake is growing…';
    else s = text(10);
    if (force || s !== lastCap) { $('caption').textContent = s; lastCap = s; }
  }
  function facts() {
    const code = curCode();
    $('f-form').textContent = text(1, get(27));
    $('f-key').textContent = `${text(5, get(12))} ${text(6, get(13)).toLowerCase()}`;
    $('f-bpm').textContent = `${get(4)} bpm`;
    $('f-habit').textContent = text(4, get(24)).toLowerCase();
    $('f-ice').textContent = `${get(14)} %`;
    const playing = get(0), st = get(1), spsec = get(3) * 16, arm = Math.min(5, Math.floor(st / Math.max(1, spsec)));
    $('f-arm').textContent = playing ? `${arm + 1} of 6, ${text(2, arm).toLowerCase()}` : '-';
    if (document.activeElement !== $('code') && code) $('code').value = codeText(code);
    const pb = $('btn-play');
    pb.textContent = playing ? 'Stop' : 'Play';
    pb.setAttribute('aria-pressed', playing ? 'true' : 'false');
    forms.querySelectorAll('input').forEach((r) => { r.checked = +r.value === get(10); });
    forms.querySelectorAll('span').forEach((sp, i) => { sp.textContent = text(1, i).toLowerCase().replace(/^\w/, (c) => c.toUpperCase()); });
    $('preset').value = String(get(11));
    $('habit').value = String(knob(PG.VOICE, 0));
    $('evolve').checked = !!knob(PG.GLOBAL, 1);
    $('motion').checked = !!knob(PG.GLOBAL, 2);
    $('autoplay').checked = !knob(PG.GLOBAL, 3);
    scales.querySelectorAll('input').forEach((r) => { r.checked = +r.value === knob(PG.SONG, 1); });
    const fz = moves.querySelector('[data-freeze]');
    fz.setAttribute('aria-pressed', get(20) ? 'true' : 'false');
    scr.setAttribute('aria-label', get(6) ? 'The FM-1 screen: a snow crystal, growing' :
      `The FM-1 screen: a ${text(4, get(24)).toLowerCase()} snow crystal, ${get(14)} percent ice, flake code ${codeText(code)}`);
    if (playing !== lastPlaying || arm !== lastArm) { lastPlaying = playing; lastArm = arm; caption(true); }
  }
  const scr = $('screen'), sx = scr.getContext('2d'), simg = sx.createImageData(240, 240);
  function drawScreen() {
    simg.data.set(new Uint8Array(ex.memory.buffer, ex.wasm_fb_rgba(), 240 * 240 * 4));
    sx.putImageData(simg, 0, 0);
  }

  /* ------------------------------------------------------------------ wiring */
  let started = false;
  async function ensureAudio() {
    if (started && ctx && ctx.state === 'running') return;
    started = true;
    await startAudio();
    $('start-card').classList.add('done');
  }
  function loadFromHash() {
    const m = /flake[=-]([0-9A-Za-z]{3}-?[0-9A-Za-z]{4})/.exec(location.hash);
    if (!m) return false;
    const c = parseCode(m[1]);
    if (c) { ex.wasm_load_code(c, 0); return true; }
    return false;
  }
  function wire() {
    $('btn-start').addEventListener('click', async () => { await ensureAudio(); if (!get(0) && !get(6) && !get(29)) ex.wasm_play(1); $('btn-play').focus(); });
    $('btn-play').addEventListener('click', async () => { await ensureAudio(); ex.wasm_play(get(0) ? 0 : 1); });
    $('btn-grow').addEventListener('click', async () => { await ensureAudio(); ex.wasm_new_flake((Math.random() * 4294967295) >>> 0, 1); caption(true); });
    const load = async () => {
      const c = parseCode($('code').value);
      if (!c) { $('caption').textContent = 'That is not a 6❄7 code. The 1st place is 0 to Q (the form and scale), the 2nd 0 to B (the key); codes use 0–9 and A–Z without I, L, O, U.'; return; }
      await ensureAudio(); ex.wasm_load_code(c, 1);
    };
    $('btn-load').addEventListener('click', load);
    $('code').addEventListener('keydown', (e) => { if (e.key === 'Enter') load(); });
    $('btn-share').addEventListener('click', async () => {
      const url = `${location.origin}${location.pathname}#flake-${codeText(curCode())}`;
      try { history.replaceState(null, '', url); } catch (e) { location.hash = `flake-${codeText(curCode())}`; }
      try { await navigator.clipboard.writeText(url); $('caption').textContent = 'Link copied. Whoever opens it grows the same flake.'; }
      catch (e) { $('caption').textContent = `Share this link: ${url}`; }
    });
    const ps = $('preset');
    for (let i = 0; i < 12; i++) ps.add(new Option(text(8, i).toLowerCase().replace(/(^|\s)\w/g, (c) => c.toUpperCase()), String(i)));
    ps.addEventListener('change', () => { ex.wasm_select_preset(+ps.value); drawPad(); syncSliders(); });
    const hs = $('habit');
    for (let i = 0; i < 7; i++) hs.add(new Option(text(3, i).toLowerCase().replace(/(^|\s)\w/g, (c) => c.toUpperCase()), String(i)));
    hs.addEventListener('change', () => knobSet(PG.VOICE, 0, +hs.value));
    $('evolve').addEventListener('change', (e) => knobSet(PG.GLOBAL, 1, e.target.checked ? 1 : 0));
    $('motion').addEventListener('change', (e) => knobSet(PG.GLOBAL, 2, e.target.checked ? 1 : 0));
    $('autoplay').addEventListener('change', (e) => knobSet(PG.GLOBAL, 3, e.target.checked ? 0 : 1));   // START: PLAY or QUIET
    /* recording: everything the studio plays (the flake, your keys, or both), saved as MP3 (default) or WAV */
    const recFmt = () => $('recfmt').value;
    const recLabel = () => `Record ${recFmt() === 'wav' ? 'a WAV' : 'an MP3'}`;
    $('recfmt').addEventListener('change', () => { if (!rec) $('btn-rec').querySelector('.lbl').textContent = recLabel(); });
    function wavFile(parts) {
      const n = parts.reduce((a, p) => a + p.length, 0), buf = new ArrayBuffer(44 + n * 2), v = new DataView(buf);
      const w = (o, s) => { for (let i = 0; i < s.length; i++) v.setUint8(o + i, s.charCodeAt(i)); };
      w(0, 'RIFF'); v.setUint32(4, 36 + n * 2, true); w(8, 'WAVEfmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true);
      v.setUint16(22, 2, true); v.setUint32(24, SR, true); v.setUint32(28, SR * 4, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true);
      w(36, 'data'); v.setUint32(40, n * 2, true);
      let o = 44; for (const p of parts) for (let i = 0; i < p.length; i++, o += 2) v.setInt16(o, Math.round(p[i] * vol), true);
      return new Blob([buf], { type: 'audio/wav' });
    }
    async function mp3File(parts, progress) {   // in slices, so the sound keeps playing while it encodes
      const enc = new window.lamejs.Mp3Encoder(2, SR, 192), out = [], F = 1152;
      const n = parts.reduce((a, p) => a + p.length, 0) / 2, L = new Int16Array(n), R = new Int16Array(n);
      let j = 0; for (const p of parts) for (let i = 0; i < p.length; i += 2, j++) { L[j] = Math.round(p[i] * vol); R[j] = Math.round(p[i + 1] * vol); }
      for (let i = 0; i < n; i += F) {
        const b = enc.encodeBuffer(L.subarray(i, i + F), R.subarray(i, i + F)); if (b.length) out.push(b);
        if ((i / F) % 20 === 19) { progress(i / n); await new Promise((r) => setTimeout(r, 0)); }
      }
      out.push(enc.flush());
      return new Blob(out, { type: 'audio/mpeg' });
    }
    async function saveFile(blob, name) {
      if (window.SNOW67_ARTIFACT) {        // the Claude viewer saves through its own downloads (MP3 only)
        const dl = window.claude && await window.claude.use('downloads');
        if (!dl) throw new Error('saving is not available here');
        await dl.save({ filename: name, data: blob });
        return;
      }
      const a = document.createElement('a');
      a.href = URL.createObjectURL(blob); a.download = name; a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    }
    $('btn-rec').addEventListener('click', async (e) => {
      const b = e.currentTarget, lbl = b.querySelector('.lbl');
      if (b.dataset.busy) return;
      if (!rec) {
        await ensureAudio(); rec = [];
        lbl.textContent = 'Stop and save'; b.setAttribute('aria-pressed', 'true'); b.classList.add('recording'); $('recfmt').disabled = true;
        announce('Recording.');
        return;
      }
      const parts = rec, fmt = recFmt(), name = `6snowflake7-${codeText(curCode())}.${fmt}`;
      rec = null; b.setAttribute('aria-pressed', 'false'); b.classList.remove('recording');
      try {
        let blob;
        if (fmt === 'wav') blob = wavFile(parts);
        else { b.dataset.busy = '1'; blob = await mp3File(parts, (f) => { lbl.textContent = `Making the MP3 ${Math.round(f * 100)}%`; }); }
        lbl.textContent = recLabel();
        await saveFile(blob, name);
        $('caption').textContent = `Saved ${name}`; announce(`Saved ${name}`);
      } catch (err) {
        const why = err && err.code === 'declined' ? 'not saved' : `could not be saved (${(err && (err.message || err.code)) || 'unknown'})`;
        $('caption').textContent = `The recording ${why}.`; announce(`The recording ${why}.`);
      } finally {
        delete b.dataset.busy; lbl.textContent = recLabel(); $('recfmt').disabled = false;
      }
    });
    /* the page's own shortcuts: Space plays or stops, N grows a new flake (not while typing or playing the keys) */
    addEventListener('keydown', (e) => {
      if (e.metaKey || e.ctrlKey || e.altKey || e.repeat) return;
      const t = e.target;
      if (t && t.closest && t.closest('input, select, textarea, button, a, summary, [role="slider"], .kbd, [contenteditable]')) return;
      if (e.key === ' ') { e.preventDefault(); $('btn-play').click(); }
      else if (e.key === 'n' || e.key === 'N') { e.preventDefault(); $('btn-grow').click(); }
    });
    /* a MIDI keyboard (Web MIDI): the same messages the FM-1 takes on its MIDI input, plugged in or out at any time */
    const midiBtn = $('btn-midi'), midiSel = $('midi-in'), midiState = $('midi-state');
    if (!navigator.requestMIDIAccess || window.SNOW67_ARTIFACT) $('midi-row').hidden = true;
    let midi = null;
    const midiMsg = (ev) => {
      const sel = midiSel.value;
      if (sel && ev.currentTarget && ev.currentTarget.id !== sel) return;
      const d = ev.data; if (!d || !d.length || d[0] >= 0xF0) return;
      if ((d[0] & 0xF0) === 0x90 && d[2]) ensureAudio();
      ex.wasm_midi_in(d[0], d[1] || 0, d[2] || 0);
    };
    const midiList = () => {
      const keep = midiSel.value, names = [];
      while (midiSel.options.length > 1) midiSel.remove(1);
      midi.inputs.forEach((inp) => { inp.onmidimessage = midiMsg; midiSel.add(new Option(inp.name || 'MIDI input', inp.id)); names.push(inp.name || 'a MIDI input'); });
      midiSel.value = [...midiSel.options].some((o) => o.value === keep) ? keep : '';
      $('midi-pick').hidden = names.length < 2;
      midiState.textContent = names.length
        ? `Listening to ${names.join(', ')}. Notes play the lead; CC 1 is the humidity, CC 74 the temperature, CC 71 the Snow room, CC 66 Permafrost.`
        : 'No MIDI keyboard is plugged in. Plug one in and it is found at once.';
    };
    midiBtn.addEventListener('click', async () => {
      ensureAudio();
      if (midi) { midiList(); return; }
      try {
        midi = await navigator.requestMIDIAccess();
        midi.onstatechange = midiList;
        midiBtn.textContent = 'Look for MIDI keyboards again';
        midiList();
      } catch (e) { midiState.textContent = 'This browser did not allow MIDI. Chrome, Edge and Firefox can, from a page served over https.'; }
    });
    addEventListener('hashchange', () => { if (loadFromHash()) caption(true); });
    addEventListener('pagehide', storeSave);
  }

  /* ------------------------------------------------------------------ the loop */
  let lastDraw = 0, lastSlow = 0;
  function frame(now) {
    pump();
    const growing = get(6);
    if (now - lastDraw > 50) { lastDraw = now; drawScreen(); updateFm(); }
    if (growing !== lastGrowing) {   // (once grown, the new score starts a block later: describe it after that)
      lastGrowing = growing;
      if (growing) caption(true); else { setTimeout(() => caption(true), 150); thumbFor(curCode()); }
    }
    {   // the gallery changed on the FM-1's own screen (REC, knob 4 EMPTY): show it here too
      let sig = ''; for (let i = 0; i < get(26); i++) sig += ex.wasm_code(1 + i) + ',';
      if (sig !== lastGal) drawGallery();
    }
    if (curCode() !== lastCode && !growing) { lastCode = curCode(); drawGallery(); }
    if (now - lastSlow > 400) {
      lastSlow = now;
      facts(); syncSliders();
      const pk = get(19); $('meter').firstChild.style.width = `${Math.min(100, pk / 327.67)}%`;
      storeSave();
    }
    requestAnimationFrame(frame);
  }
  setInterval(pump, 20);                           // keeps the queue fed when frames are slow

  async function boot() {
    const src = window.SNOW67_WASM_B64
      ? Uint8Array.from(atob(window.SNOW67_WASM_B64), (c) => c.charCodeAt(0))
      : await (await fetch('6snowflake7.wasm')).arrayBuffer();
    const { instance } = await WebAssembly.instantiate(src, {});
    ex = instance.exports;
    ex.wasm_init();
    storeLoad();
    let fresh = true; try { fresh = !localStorage.getItem(STORE_KEY); } catch (e) { /* no storage */ }
    if (reduceMotion && fresh) knobSet(PG.GLOBAL, 2, 0);
    if (!loadFromHash()) ex.wasm_new_flake((Math.random() * 4294967295) >>> 0, 0);   // a surprise flake each visit
    buildGeo(); padBackground(); drawPad();
    buildPedals(); buildDeep(); buildFm(); wire(); drawGallery(); facts(); syncSliders(); caption(true);
    requestAnimationFrame(frame);
    if (window.SNOW67_ARTIFACT) {   // here only MP3 can be saved, and only where the viewer allows it
      $('recfmt').value = 'mp3'; $('recfmt').hidden = true; $('btn-rec').hidden = true;
      if (window.claude && window.claude.use) window.claude.use('downloads').then((d) => { if (d) $('btn-rec').hidden = false; }).catch(() => {});
    } else if ('serviceWorker' in navigator && location.protocol === 'https:') navigator.serviceWorker.register('sw.js').catch(() => {});
  }
  boot().catch((e) => { $('caption').textContent = `The studio could not start: ${e.message}`; console.error(e); });
})();
