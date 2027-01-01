// Builds everything made from the ui/ folder:
//   build_ui.js web <out.html>                 the browser prototype
//   build_ui.js plugin <out.html> <generated.h>  the plugin's interface and factory settings
const fs = require('fs'), path = require('path'), U = path.join(__dirname, '../ui'), rd = f => fs.readFileSync(path.join(U, f), 'utf8');
const [kind, out, gen] = process.argv.slice(2), web = kind === 'web';
const once = (h, m, s) => { if (h.split(m).length !== 2) throw Error(`${m} must appear exactly once`); return h.split(m).join(s); };
let h = rd('shell.html');
h = once(h, '<!--@@FOOT@@-->\n', rd(web ? 'foot-web.html' : 'foot-plugin.html'));
h = once(h, '<!--@@WORKLET@@-->\n', web ? once(rd('worklet.html'), '//@@DSP@@', rd('dsp.js')) : '');
h = once(h, '//@@SCRIPTS@@\n', [rd('presets.js'), web ? rd('detect.js') : '', rd('chord.js'), rd('tonnetz.js'), rd('ui.js'), rd('film.js'), web ? '' : rd('source.js') + '\n' + rd('mod.js'), rd(web ? 'web.js' : 'plugin.js')].join('\n'));
const put = (f, s) => { fs.mkdirSync(path.dirname(f), { recursive: true }); if (!fs.existsSync(f) || fs.readFileSync(f, 'utf8') !== s) fs.writeFileSync(f, s); };
new Function(h.split('<script>').pop().split('</script>')[0]);      // a page that can't be read stops the build here
put(out, h);
if (gen) {
  const { PRESETS, SOUND, ANY, given } = new Function(rd('presets.js') + ';return {PRESETS, SOUND, ANY, given}')(), P = PRESETS['Full orchestra'];
  const src = fs.readFileSync(path.join(__dirname, '../src/params.h'), 'utf8'), keys = n => [...src.split(`Def ${n}[] = {`)[1].split('};')[0].matchAll(/\{"(\w+)"/g)].map(m => m[1]);
  const en = { notes: ['all', 'high', 'low', 'mid', 'wander', 'bass'], body: ['none', 'string', 'metal', 'glass', 'choir', 'breath'], wanderOrder: ['random', 'up', 'down', 'updown', 'downup', 'converge', 'diverge', 'played'], source: ['auto', 'midi', 'listen'], sound: ['external', 'synth', 'sampler'], wave: ['saw', 'square', 'tri', 'sine'], wave2: ['saw', 'square', 'tri', 'sine'] }; for (const k of [1, 2, 3, 4]) en[`l${k}Shape`] = ['sine', 'tri', 'square', 'down', 'up', 'noise', 'random'];
  const val = (o, k) => { const v = k === 'place' || k === 'bypass' || k === 'source' || k === 'sustain' || k === 'bend' || k === 'wheel' ? 0 : k === 'latch' ? 1 : o[k]; if (v === undefined) throw Error('no factory value for ' + k); return en[k] && typeof v === 'string' ? en[k].indexOf(v) : +v; };
  const MK = keys('MACRO'), PK = keys('PLAYER'), smooth = new Set([...src.matchAll(/\{"(\w+)", "[^"]+", [^,]+, [^,]+, k(?:Lin|Log)/g)].map(m => m[1])), MAIN = ['alien', 'motion', 'swell', 'distance', 'room', 'guard'];
  // A setup that could not be loaded as it is written stops the build
  for (const [n, s] of [...Object.entries(PRESETS), ['Surprise me', given(ANY)]]) {
    const no = why => { throw Error(`Setup "${n}": ${why}`); }, at = {}; if (s.names.length !== 8 || s.names.some(t => !t || t.length > 24)) no('needs eight names of up to 24 characters'); if (s.players && s.players.length !== 8) no('needs eight players');
    for (const p of s.players || []) for (const k in p) if (!PK.includes(k)) no('unknown knob ' + k); else if (en[k] ? !en[k].includes(p[k]) : !Number.isFinite(+p[k])) no(`${k} has no value`);
    for (const [g, k, , amt] of s.moves) { if (g < 0 ? !MAIN.includes(k) : !PK.includes(k) || !smooth.has(k)) no(`nothing can move ${k} here`); if (!(Math.abs(amt) <= 1)) no('moves ' + k + ' too far'); if ((at[g + k] = (at[g + k] || 0) + 1) > 2) no(`more than two move ${k} of player ${g + 1}`); } }
  const spot = {}, MOVES = P.moves.map(([g, k, s, amt]) => { const ix = g < 0 ? MK.indexOf(k) : MK.length + g * PK.length + PK.indexOf(k), place = spot[ix] = (spot[ix] ?? -1) + 1; return `{${ix},${place},${s},${amt}f}`; });
  put(gen, `// Made by tools/build_ui.js from ui/presets.js. Do not edit.
#pragma once
namespace fo {
inline constexpr double FACTORY_MACROS[] = {${MK.map(k => val({ ...SOUND, ...P.macros }, k))}};
inline constexpr double FACTORY_PLAYERS[8][${PK.length}] = {
${P.players.map(p => `    {${PK.map(k => val(p, k))}}`).join(',\n')}};
inline constexpr const char* FACTORY_NAMES[8] = {${P.names.map(t => JSON.stringify(t)).join(', ')}};
inline constexpr struct { int ix, place, src; float amt; } FACTORY_MOVES[] = {${MOVES.join(',')}};
inline constexpr const char* ENUMS_JSON = R"(${JSON.stringify(en)})";
}
`);
}
