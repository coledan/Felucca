// Kid mode in Node: boots into kid mode (the robot knight on navy, idling), white keys play the 8 drums, light their
// keys, flash the drum's picture and then the knight's move; every hit goes into a loop that the first hit starts
// (32 hits at most, the oldest going); PLAY stops and restarts it, EDIT held clears it; black keys stay silent;
// OCT- + REC held 3 s switches to the full Felucca and back. Writes screen PNGs.
import fs from "fs";
import zlib from "zlib";
const wasm = process.argv[2] || "build/emu/felucca.wasm", out = process.argv[3] || ".";
const B = { EDIT: 4, HOME: 6, PLAY: 10, REC: 11, OCTDN: 12 };
let fails = 0;
const check = (what, ok) => { console.log(`kid: ${what.padEnd(84)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };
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
const rgb = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
const NAVY = rgb(27, 31, 59), METAL = rgb(214, 218, 232), EYE = rgb(110, 240, 255);
const COL = [rgb(255,107,154), rgb(255,159,67), rgb(255,201,60), rgb(79,163,247), rgb(195,199,214), rgb(60,199,180), rgb(91,216,107), rgb(179,155,255)];
const NAMES = ["kick", "lowtom", "snare", "clap", "rim", "hat_closed", "hat_open", "crash"];
const count = (fb, c) => fb.reduce((n, v) => n + (v === c), 0);
const same = (a, b) => a.every((v, i) => v === b[i]);
const knight = (fb) => fb[5 * 240 + 5] === NAVY && count(fb, METAL) > 800;
const white = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];   // the 16 white keys from F3
const black = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
const BAR = 16 * 44100 * 15 / 110 / 44.1;                                    // ms: the loop, 16 1/16s at 110 BPM
const tap = (k, ms = 60) => { ex.web_keys(1 << k); render(ms); ex.web_keys(0); };
const hold = (b, ms) => { ex.web_buttons(1 << b); render(ms); ex.web_buttons(0); render(50); };
const clear = () => hold(B.EDIT, 1700);
const loop = () => ({ hits: ex.web_kid_loop() & 255, run: (ex.web_kid_loop() >> 8) & 1 });

render(1500);
const home = screen(); png(home, "kid_home");
check(`boots into kid mode: the knight on navy (${count(home, METAL)} metal px, eyes ${count(home, EYE)} px)`, knight(home) && count(home, EYE) > 0);
check("silent at rest, no loop", peak === 0 && loop().run === 0 && loop().hits === 0);
render(700); const home2 = screen(); png(home2, "kid_idle_2");
check("idle: the knight breathes (the picture changes while nothing plays)", knight(home2) && !same(home, home2));

for (let z = 0; z < 8; z++) {
  peak = 0;
  ex.web_keys(1 << white[z]); render(40);
  const lit = ex.web_lit_keys(), both = ((lit >> white[z]) & 1) && ((lit >> white[z + 8]) & 1);   // the drum's two keys
  const popped = screen(); png(popped, `hit_${z + 1}_${NAMES[z]}_1_pop`);
  render(150); const flash = screen(); png(flash, `hit_${z + 1}_${NAMES[z]}_2_flash`);
  ex.web_keys(0); render(250);
  const move = screen(); png(move, `hit_${z + 1}_${NAMES[z]}_3_move`);
  check(`drum ${z + 1} ${NAMES[z]}: sounds (${peak.toFixed(3)}), keys light, flashes its colour, pops then settles`,
        peak > 0.01 && both && flash[5 * 240 + 5] === COL[z] && popped[5 * 240 + 5] === COL[z] && !same(popped, flash));
  check(`drum ${z + 1} ${NAMES[z]}: then the knight's move, eyes in the drum's colour (${count(move, COL[z])} px)`,
        knight(move) && count(move, COL[z]) > 0 && count(move, EYE) === 0);
  render(500);
  check(`drum ${z + 1} ${NAMES[z]}: then back to the knight (cyan eyes)`, knight(screen()) && count(screen(), EYE) > 0);
  clear();
}
check("EDIT held: the loop is cleared and stops", loop().hits === 0 && loop().run === 0);
render(3000);                                                                // (the crash's tail dies away)

// the loop: one kick starts it; a bar later it sounds again
peak = 0; tap(white[0]); 
check(`the first hit starts the loop (hits ${loop().hits}, running ${loop().run})`, loop().hits === 1 && loop().run === 1);
render(BAR * 0.6); peak = 0; render(BAR * 0.3);
const quiet = peak; peak = 0; render(BAR * 0.2);
check(`one bar later the kick comes round again (quiet ${quiet.toFixed(3)}, then ${peak.toFixed(3)})`, quiet < 0.01 && peak > 0.01);
{ // as it comes round the knight does the kick's move (eyes pink), then dances again
  let seen = false; for (let i = 0; i < 260 && !seen; i++) { render(10); seen = knight(screen()) && count(screen(), COL[0]) > 0; }
  if (seen) png(screen(), "loop_kick_move");
  check("the loop's kick: the knight does the kick's move as it comes round", seen);
}
{ // the knight dances while the loop plays
  const frames = new Set(); for (let i = 0; i < 12; i++) { render(70); frames.add(screen().join(",")); png(screen(), `dance_${i}`); }
  check(`while the loop plays the knight dances (${frames.size} frames in 0.8 s)`, frames.size >= 3);
}
ex.web_buttons(1 << B.PLAY); render(40); ex.web_buttons(0); render(400); peak = 0; render(BAR * 1.5);
check(`PLAY stops the loop, its hits kept (hits ${loop().hits}, running ${loop().run}, peak ${peak.toFixed(3)})`, loop().run === 0 && loop().hits === 1 && peak < 0.005);
peak = 0; ex.web_buttons(1 << B.PLAY); render(80); ex.web_buttons(0);
check(`PLAY again: it starts again from the top (peak ${peak.toFixed(3)})`, loop().run === 1 && peak > 0.01);
{ // 40 hits: 32 kept at most, the oldest going
  for (let i = 0; i < 40; i++) { tap(white[i % 16], 30); render(40); }
  check(`40 hits: ${loop().hits} kept (32 at most)`, loop().hits === 32);
}
{ // mashing: 10 keys 20 ms apart -> the screen changes at most every ~100 ms, ends on the newest
  render(700);
  let changes = 0, prev = screen()[5 * 240 + 5];
  for (let i = 0; i < 10; i++) { ex.web_keys(1 << white[(i * 2) % 16]); render(10); ex.web_keys(0); render(10);
    const c = screen()[5 * 240 + 5]; if (c !== prev) { changes++; prev = c; } }
  render(200);
  check(`mashing 10 keys in 200 ms: ${changes} flash changes (no strobe), ends on the newest`,
        changes <= 2 && screen()[5 * 240 + 5] === COL[((9 * 2) % 16) % 8]);
}
clear(); render(4000); peak = 0;
ex.web_keys(1 << black[0]); render(150); ex.web_keys(0); render(200);
check(`a black key is silent, and starts no loop (peak ${peak.toFixed(3)})`, peak < 0.001 && loop().hits === 0);
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(1500); ex.web_buttons(0); render(300);
check("OCT- + REC for 1.5 s: still kid mode", knight(screen()));
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(3300); ex.web_buttons(0); render(500);
const normal = screen(); png(normal, "normal_ui");
check(`OCT- + REC for 3 s: the full Felucca (HOME LED ${(ex.web_lit_buttons() >> B.HOME) & 1})`,
      normal[5 * 240 + 5] !== NAVY && ((ex.web_lit_buttons() >> B.HOME) & 1) === 1);
ex.web_buttons((1 << B.OCTDN) | (1 << B.REC)); render(3300); ex.web_buttons(0); render(500);
check("held again: back to kid mode, the knight", knight(screen()));
console.log(fails ? `kid: ${fails} FAILED` : "kid: all ok");
process.exit(fails ? 1 : 0);
