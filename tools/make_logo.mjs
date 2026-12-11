// The 6 Snowflake 7 logo is not drawn: it is a flake grown by the firmware's own Reiter automaton (web/6snowflake7.wasm),
// written out as hexagons. node tools/make_logo.mjs [CODE] > web/icons/icon.svg
import fs from 'fs';
const here = new URL('../web/6snowflake7.wasm', import.meta.url);
const { instance } = await WebAssembly.instantiate(fs.readFileSync(here), {});
const e = instance.exports, mem = () => e.memory.buffer;
e.wasm_init();
const code = process.argv[2] || '58G-3ABC';
const buf = e.wasm_buf(); const b = new Uint8Array(mem(), buf, 32);
b.set(new TextEncoder().encode(code + '\0'));
const c = e.wasm_parse_code(buf);
if (c) e.wasm_load_code(c, 0);
for (let t = 0; t < 200000 && e.wasm_get(6); t += 10) e.wasm_step(t);
const D = e.wasm_flake_dim(), R = (D - 1) / 2, NO = e.wasm_nofreeze();
const map = new Uint16Array(mem(), e.wasm_flake_map(), D * D);
let maxStep = 1;
for (const v of map) if (v !== NO && v > maxStep) maxStep = v;
const S = 1, h3 = Math.sqrt(3);
let polys = [], maxr = 0;
for (let r = -R; r <= R; r++) for (let q = -R; q <= R; q++) {
  const v = map[(r + R) * D + (q + R)];
  if (v === NO) continue;
  const x = S * h3 * (q + r / 2), y = S * 1.5 * r;
  maxr = Math.max(maxr, Math.hypot(x, y) + S);
  const age = v / maxStep;                          // 0: the first ice, 1: the last tips
  const a = (0.55 + 0.45 * age).toFixed(2);
  const pts = [];
  for (let k = 0; k < 6; k++) { const an = Math.PI / 180 * (60 * k - 30); pts.push((x + S * 1.02 * Math.cos(an)).toFixed(1) + ',' + (y + S * 1.02 * Math.sin(an)).toFixed(1)); }
  polys.push(`<polygon points="${pts.join(' ')}" fill-opacity="${a}"/>`);
}
const vb = (maxr * 1.12).toFixed(1);
process.stdout.write(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="-${vb} -${vb} ${2 * vb} ${2 * vb}" role="img" aria-label="6 Snowflake 7: a grown snow crystal">
<title>6 Snowflake 7</title>
<defs><radialGradient id="g"><stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#cfe9ff"/></radialGradient></defs>
<rect x="-${vb}" y="-${vb}" width="${2 * vb}" height="${2 * vb}" rx="${(vb * 0.36).toFixed(1)}" fill="#0b1628"/>
<g fill="url(#g)">${polys.join('')}</g>
</svg>
`);
console.error(`flake ${code}: ${polys.length} cells, ${maxStep} steps`);
