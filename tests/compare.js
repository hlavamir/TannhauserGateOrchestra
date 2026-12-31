// compare.js <keys.txt> <out.bin> <setup name | fuzz:seed> : records the JavaScript engine's input, settings and output
const fs = require('fs'), U = __dirname + '/../ui/', [kf, out, what] = process.argv.slice(2);
const M = new Function(fs.readFileSync(U + 'dsp.js', 'utf8') + fs.readFileSync(U + 'presets.js', 'utf8') + ';return {Orchestra,PadSynth,PRESETS}')();
const mul = s => () => { s = s + 0x6D2B79F5 | 0; let t = Math.imul(s ^ s >>> 15, 1 | s); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const en = { notes: ['all', 'high', 'low', 'mid', 'wander'], body: ['none', 'string', 'metal', 'glass', 'choir', 'breath'], wanderOrder: ['random', 'up', 'down', 'updown', 'downup', 'converge', 'diverge', 'played'] };
const keys = fs.readFileSync(kf, 'utf8').trim().split('\n').map(l => l.split(' ')), seed = 7, rE = mul(seed), rT = mul(what.length * 131 + (+what.split(':')[1] || 0));
const as = (r, f) => { Math.random = r; return f(); }, R = rT, pick = a => a[R() * a.length | 0], ext = () => R() < .35 ? 0 : R() < .5 ? 1 : R();
const fuzz = what.startsWith('fuzz'); let st = JSON.parse(JSON.stringify(M.PRESETS[fuzz ? 'Broken tape' : what]));
const rnd = () => { st = JSON.parse(JSON.stringify(st)); st.players.forEach(p => Object.assign(p, { on: R() < .85, arp: R() < .5, notes: pick(en.notes), octave: pick([-2, -1, 0, 1, 2]), body: pick(en.body), amount: ext(), ring: .1 + ext() * 9.9, tone: ext(), size: 20 + ext() * 980, density: 1 + ext() * 7, delay: ext() * 3, spray: ext() * 2, reverse: ext(), feedback: ext() * .85, hp: 20 + ext() * 7980, lp: 60 + ext() * 17940, res: ext(), lfoRate: .01 + ext() * 7.9, lfoDepth: ext() * 3, pan: ext() * 2 - 1, width: ext(), panRate: .01 + ext() * 3.9, panDepth: ext(), distance: ext(), swell: .01 + ext() * 7.9, entry: ext() * 4, drift: ext(), level: ext(), wanderTime: .1 + ext() * 5, wanderSync: R() < .5 ? 1 : 0, wanderBeat: R() * 12 | 0, wanderChance: ext(), wanderOrder: pick(en.wanderOrder), release: .1 + ext() * 9.9 })); Object.assign(st.macros, { alien: R() * 2 - 1, motion: R() * 2 - 1, swell: R() * 2 - 1, distance: R() * 2 - 1, room: 1 + R() * 14, guard: R() }); };
const P = [[48, 55, 60, 63, 67], [44, 51, 56, 60, 67], [41, 53, 56, 60, 63], [43, 50, 55, 58, 65]], n = Math.floor(20 * 375), synth = new M.PadSynth(48000), o = as(rE, () => new M.Orchestra(48000)), buf = [];
const rB = mul(seed + 1), f64 = a => buf.push(Buffer.from(Float64Array.from(a).buffer)); let to = 0, semi = 0, fac = 1;      // fuzz also turns the pitch wheel and lets notes glide
const i32 = a => buf.push(Buffer.from(Int32Array.from(a).buffer)); i32([n, seed]);
for (let b = 0; b < n; b++) {
  const set = b === 0 || fuzz && b % 750 === 0, ch = fuzz ? b % 500 === 0 || b % 500 === 10 : b % 2250 === 0;      // the second one lands while the first is still landing
  const wheel = fuzz && b > 1500, slide = fuzz && ch; i32([set | ch << 1 | wheel << 2 | slide << 3]);
  if (set) { if (fuzz) rnd(); o.setState(st); buf.push(Buffer.from(Float64Array.from(keys, ([g, k]) => { const v = k === 'bypass' || k === 'source' || k === 'sustain' ? 0 : (g < 0 ? st.macros : st.players[g])[k]; return en[k] ? en[k].indexOf(v) : +v; }).buffer)); }
  if (ch) { const c = fuzz ? [...new Set(Array.from({ length: R() * 7 | 0 }, () => 30 + (R() * 60 | 0)))].sort((x, y) => x - y) : b < 6000 ? P[b / 2250 % 4] : []; if (slide) { const g = [c[0] ?? 60, rB() * 48 - 24, rB() * 3, rB() * 128 | 0]; f64(g); o.glide(...g); const keys = c.map(x => [rB(), x]).sort((a, b) => a[0] - b[0]).map(x => x[1]); i32([keys.length, ...keys]); keys.forEach(x => o.press(x)); } i32([c.length, ...c]); as(rT, () => synth.chord(c)); as(rE, () => o.chord(c)); }
  if (wheel) { if (b % 200 === 0) to = rB() < .4 ? 0 : rB() * 48 - 24; semi = Math.abs(to - semi) < 1e-4 ? to : semi + (to - semi) * .2; const g = [fac, Math.pow(2, semi / 12)]; fac = g[1]; f64(g); o.bend(...g); }
  const f = [0, 1, 2, 3].map(() => new Float32Array(128)); synth.render(f[0], f[1], 128); as(rE, () => o.process(f[0], f[1], f[2], f[3])); f.forEach(x => buf.push(Buffer.from(x.buffer)));
}
fs.writeFileSync(out, Buffer.concat(buf));
