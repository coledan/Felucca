// Kid mode stage 1 in Node: boots into kid mode, white keys play 8 drum zones and light their keys,
// black keys stay silent, OCT- + REC held 3 s switches to the full Felucca and back. Writes screen PNGs.
import fs from "fs";
import zlib from "zlib";
const wasm = process.argv[2] || "build/emu/felucca.wasm", out = process.argv[3] || ".";
const B = { HOME: 6, PLAY: 10, REC: 11, OCTDN: 12 };
let fails = 0;
const check = (what, ok) => { console.log(`kid: ${what.padEnd(78)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasm), {});
const ex = instance.exports, mem = ex.memory;
ex._initialize(); ex.web_nor_erase(); ex.web_boot();
let peak = 0;
const render = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) { const m = Math.min(128, n - k); ex.web_render(m);
  const l = new Float32Array(mem.buffer, ex.web_out_l(), m); for (let i = 0; i < m; i++) peak = Math.max(peak, Math.abs(l[i])); } };
const screen = () => new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240).map((v) => ((v >> 8) | (v << 8)) & 0xFFFF);
function png(fb, name) {
  const raw = Buffer.alloc(240 * (240 * 3 + 1));
  for (let y = 0; y < 240; y++) { raw[y * 721] = 0; for (let x = 0; x < 240; x++) { const p = fb[y * 240 + x], o = y * 721 + 1 + x * 3;
    raw[o] = ((p >> 11) & 31) * 255 / 31; raw[o + 1] = ((p >> 5) & 63) * 255 / 63; raw[o + 2] = (p & 31) * 255 / 31; } }
  const crc = (b) => { let c, t = []; for (let n = 0; n < 256; n++) { c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
    c = 0xffffffff; for (const x of b) c = t[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (ty, d) => { const len = Buffer.alloc(4); len.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]);
    const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([len, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(240, 0); ih.writeUInt32BE(240, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(`${out}/${name}.png`, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih),
    chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}
const white = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];   // the 16 white keys from F3
const black = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
render(1500);
const home = screen(); png(home, "kid_home");
const navy = home[5 * 240 + 5];
check(`boots into kid mode: the navy screen (${new Set(home).size} colours)`, navy === ((27 >> 3) << 11 | (31 >> 2) << 5 | (59 >> 3)));
check("silent at rest", peak === 0);
const rgb = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
const COL = [rgb(255,107,154), rgb(255,159,67), rgb(255,201,60), rgb(79,163,247), rgb(195,199,214), rgb(60,199,180), rgb(91,216,107), rgb(179,155,255)];
const NAMES = ["kick", "lowtom", "snare", "clap", "rim", "hat_closed", "hat_open", "crash"];
for (let z = 0; z < 8; z++) {
  const k = white[z]; peak = 0;
  ex.web_keys(1 << k); render(45);
  const lit = ex.web_lit_keys(), both = ((lit >> white[z]) & 1) && ((lit >> white[z + 8]) & 1);   // the drum's two keys: 8 white keys apart
  const popped = screen(); png(popped, `flash_${z + 1}_${NAMES[z]}_pop`);
  render(100); const settled = screen(); png(settled, `flash_${z + 1}_${NAMES[z]}`);
  ex.web_keys(0); render(250);
  check(`zone ${z + 1}: sounds (peak ${peak.toFixed(3)}), its keys light, the screen its colour`, peak > 0.01 && both &&
        settled[5 * 240 + 5] === COL[z]);
  check(`zone ${z + 1}: the picture pops, then settles`, popped.some((v, i) => v !== settled[i]));
  render(800);
}
render(400);
check("quiet: back to the kit picture (navy)", screen()[5 * 240 + 5] === navy);
{ // mashing: 10 different keys 20 ms apart -> the screen changes at most every ~100 ms, ends on the newest
  let changes = 0, prev = screen()[5 * 240 + 5];
  for (let i = 0; i < 10; i++) { ex.web_keys(1 << white[(i * 2) % 16]); render(10); ex.web_keys(0); render(10);
    const c = screen()[5 * 240 + 5]; if (c !== prev) { changes++; prev = c; } }
  render(150);
  check(`mashing 10 keys in 200 ms: ${changes} picture changes (no strobe), ends on the newest`,
        changes <= 3 && screen()[5 * 240 + 5] === COL[((9 * 2) % 16) % 8]);
}
render(4000); peak = 0;
ex.web_keys(1 << black[0]); render(150); ex.web_keys(0); render(200);
check(`a black key is silent in stage 1 (peak ${peak.toFixed(3)})`, peak < 0.001);
const before = screen();
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(1500); ex.web_buttons(0); render(300);
check("OCT- + REC for 1.5 s: still kid mode", screen()[5 * 240 + 5] === navy);
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(3300); ex.web_buttons(0); render(500);
const normal = screen(); png(normal, "normal_ui");
check(`OCT- + REC for 3 s: the full Felucca (HOME LED ${(ex.web_lit_buttons() >> B.HOME) & 1})`,
      normal[5 * 240 + 5] !== navy && ((ex.web_lit_buttons() >> B.HOME) & 1) === 1);
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(3300); ex.web_buttons(0); render(500);
check("held again: back to kid mode", screen()[5 * 240 + 5] === navy);
console.log(fails ? `kid: ${fails} FAILED` : "kid: all ok");
process.exit(fails ? 1 : 0);
