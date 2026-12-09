// The browser build (web/6snowflake7.wasm): imports nothing, boots, grows a flake, plays it audibly without clipping,
// and a flake code survives a round trip.  node tests/wasm_smoke.mjs web/6snowflake7.wasm
import fs from 'fs';
const m = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const imports = WebAssembly.Module.imports(m);
if (imports.length) { console.error('imports:', imports.map((i) => i.name).join(' ')); process.exit(1); }
const e = (await WebAssembly.instantiate(m, {})).exports;
const fail = (s) => { console.error('FAIL:', s); process.exit(1); };
e.wasm_init();
let t = 0;
const audio = (frames) => {
  let peak = 0, ss = 0;
  for (let i = 0; i < frames / 512; i++) {
    e.wasm_step(t += 12);
    const a = new Int16Array(e.memory.buffer, e.wasm_audio_process(512), 1024);
    for (const v of a) { peak = Math.max(peak, Math.abs(v)); ss += v * v; }
  }
  return { peak, db: 10 * Math.log10(ss / frames / 2 / 32768 / 32768 + 1e-12) };
};
audio(44100 * 4);
if (e.wasm_get(6)) fail('the first flake is still growing after 4 s');
const buf = e.wasm_buf();
new Uint8Array(e.memory.buffer, buf, 16).set(new TextEncoder().encode('0RG-3ABC\0'));
const code = e.wasm_parse_code(buf) >>> 0;
if (!code) fail('could not parse 0RG-3ABC');
e.wasm_load_code(code, 1);
audio(44100 * 3);
if ((e.wasm_get(5) >>> 0) !== code) fail('the loaded code is not the current one');
if (!e.wasm_get(0)) fail('not playing after loading a code with play');
const a = audio(44100 * 20);
if (a.peak >= 32767) fail(`clipped (peak ${a.peak})`);
if (a.db < -45) fail(`too quiet: ${a.db.toFixed(1)} dBFS`);
console.log(`browser build ok: plays at ${a.db.toFixed(1)} dBFS RMS, peak ${a.peak}`);
