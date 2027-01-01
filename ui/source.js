// The "Sound source" tab: sound from outside, the small synth or the small sampler. Plugin only.
const WAVE = { saw: 'Saw', square: 'Square', tri: 'Triangle', sine: 'Sine' }, SOURCES = { external: 'External', synth: 'Synth', sampler: 'Sampler' };
const noteName = n => ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][n % 12] + (Math.floor(n / 12) - 2);      // like Live: middle C is C3
const semi = v => v ? (v > 0 ? '+' : '−') + Math.abs(v) + ' st' : 'Original', cent = v => (Math.abs(v) < .5 ? '0' : (v < 0 ? '−' : '') + Math.round(Math.abs(v))) + ' ct', fine = x => x < .0995 ? (x * 1000).toFixed(x < .00995 ? 1 : 0) + ' ms' : sec(x);
const D = (k, label, a, b, f, log, whole) => [k, label, a, b, SOUND[k], f, log, whole];
const shape = p => [D(p + 'Cut', 'Cutoff', 40, 18000, hz, 1), D(p + 'Res', 'Resonance', 0, 1, pct), D(p + 'Env', 'Envelope', 0, 6, x => x.toFixed(1) + ' oct'), D(p + 'A', 'Attack', .001, 10, fine, 1), D(p + 'D', 'Decay', .01, 15, fine, 1), D(p + 'S', 'Sustain', 0, 1, pct), D(p + 'R', 'Release', .01, 15, fine, 1), D(p + 'Vel', 'Velocity', 0, 1, pct), D(p + 'Level', 'Level', 0, 1, pct)];
const SYNTH = [D('pitch2', 'Pitch 2', -24, 24, semi, 0, 1), D('blend', 'Blend', 0, 1, pct), D('detune', 'Detune', 0, 50, cent), D('sub', 'Sub', 0, 1, pct), D('noise', 'Noise', 0, 1, pct), D('glide', 'Glide', .01, 5, v => v < .0105 ? 'Off' : fine(v), 1)];
const BEND = D('bendRange', 'Pitch bend', 0, 24, v => v ? '±' + v + ' st' : 'Off', 0, 1);
const SAMPLER = [D('root', 'Root note', 0, 127, noteName, 0, 1), D('tune', 'Fine tune', -50, 50, cent), D('start', 'Start', 0, 1, pct), D('end', 'End', 0, 1, pct)], LOOPAT = D('loopAt', 'Loop from', 0, 1, pct);
const HELP = { pitch2: 'Pitch of wave 2 against wave 1.', blend: 'From only wave 1 to only wave 2.', detune: 'Spreads both waves apart, left against right.', sub: 'A sine one octave below.', glide: 'How long notes take to slide from the chord before to the new one.', bendRange: 'How far the pitch wheel bends the sound and all players. With sound from outside, set the same range as on that instrument.', root: 'The key that plays the recording at its own pitch.', loopAt: 'Where the loop begins. It always ends at End.', Cut: 'Low-pass filter. Higher notes open it a little.', Env: 'How far the envelope opens the filter.', Vel: 'How much softer a soft touch sounds.' };
let recording = { name: '', peaks: [] }, inBar = null, inNow = 0;
const isOutside = () => S.macros.sound === 'external';

function sourcePanel(R) {
  const M = S.macros, box = el('div', 'src'), bar = el('div', 'pick'); inBar = null; R.append(box); box.append(bar);
  for (const k in SOURCES) { const b = el('button', '', SOURCES[k]); b.setAttribute('aria-pressed', M.sound === k); b.onclick = () => { M.sound = k; buildRows(); showSource(); changed(); }; bar.append(b); }
  const mk = (d, size = 48) => { const o = knob(d, () => M[d[0]], v => { M[d[0]] = v; if (['start', 'end', 'loopAt'].includes(d[0])) painters.forEach(f => f()); }, '', size, () => d[4]), w = el('div', 'mk'); o.k.setAttribute('aria-label', d[1]); w.title = ((HELP[d[0]] || HELP[d[0].replace(/^(syn|smp)/, '')] || '') + ' Double-click to reset.').trim(); painters.push(o.draw); w.append(o.k, el('b', '', d[1]), o.out); attach(w, o, -1, d); return w; };
  { const w = mk(BEND, 26); w.className = 'bend'; bar.append(w); }      // for every source: the players bend too
  const line = (...a) => { const g = el('div', 'line'); g.append(...a); box.append(g); return g; };
  if (M.sound === 'external') {
    const t = el('div', 'ext'); t.append(el('p', '', 'The players get their sound from another track, for example your hardware synth.'));
    const o = el('ol'); for (const s of ['In Live, open the Sidechain section on the left of this device.', 'Choose the track, or one chain of a rack, that carries the sound.', 'Play. Notes come from this MIDI track.']) o.append(el('li', '', s)); t.append(o);
    const m = el('div', 'mt'); inBar = el('i'); m.append(inBar); const w = el('div', 'lv'); w.append(el('span', '', 'Incoming sound'), m); t.append(w, notesFrom); box.append(t); return;
  }
  if (M.sound === 'synth') {
    const pick = (k, label) => { const w = el('label', 'mk wave'), s = el('select'); for (const x in WAVE) s.append(new Option(WAVE[x], x)); s.value = M[k]; s.onchange = () => { M[k] = s.value; changed(); }; const c = waveIcon(() => M[k]); painters.push(c.draw); s.addEventListener('change', c.draw); w.append(c.k, el('b', '', label), s); return w; };
    line(pick('wave', 'Wave 1'), pick('wave2', 'Wave 2'), ...SYNTH.map(d => mk(d))); line(...shape('syn').map(d => mk(d))); return;
  }
  const load = el('button', 'load', recording.name ? 'Replace' : 'Load a recording'); load.onclick = () => post({ load: 1 });
  const w = el('div', 'well wave1'), c = el('canvas'), cap = el('div', 'cap'); cap.append(el('span', 'fn', recording.name ? (recording.missing ? 'Not found: ' : '') + recording.name : 'Drop an audio file here'), load); if (recording.missing) cap.firstChild.title = recording.path; w.append(c, cap); painters.push(() => drawRecording(c)); waveDrag(c);
  const lp = el('button', 'sync', M.loop ? 'Loop on' : 'Loop off'); lp.setAttribute('aria-pressed', !!M.loop); lp.onclick = () => { M.loop = M.loop ? 0 : 1; buildRows(); changed(); }; const lw = mk(LOOPAT); lw.classList.toggle('dimmed', !M.loop); lw.querySelector('b').replaceWith(lp); lp.title = HELP.loopAt;
  line(w, ...SAMPLER.map(d => mk(d)), lw).classList.add('smp'); line(...shape('smp').map(d => mk(d))); drawRecording(c);
}
function waveIcon(get) {
  const k = el('canvas', 'wi'); const draw = () => { k.width = 52 * SHARP; k.height = 40 * SHARP; const g = k.getContext('2d'); g.scale(SHARP, SHARP); g.strokeStyle = '#e6dfce'; g.lineWidth = 1.6; g.lineJoin = 'round'; g.beginPath(); const w = get(); for (let i = 0; i <= 88; i++) { const p = (i / 44) % 1, y = w === 'saw' ? 2 * p - 1 : w === 'square' ? (p < .5 ? 1 : -1) * .85 : w === 'tri' ? 1 - 4 * Math.abs((p + .25) % 1 - .5) : Math.sin(p * 2 * Math.PI); g[i ? 'lineTo' : 'moveTo'](4 + i / 2, 20 - y * 11); } g.stroke(); }; draw(); return { k, draw };
}
function drawRecording(c) {
  const w = c.clientWidth, h = c.clientHeight; if (!w) return; c.width = w * SHARP; c.height = h * SHARP; const g = c.getContext('2d'), M = S.macros, P = recording.peaks, a = Math.min(M.start, M.end), b = Math.max(M.start, M.end), l = lim(M.loopAt, a, b); g.scale(SHARP, SHARP);
  if (!P.length) return; const y = (h + 20) / 2, r = (h - 34) / 2;
  if (M.loop) { g.fillStyle = 'rgba(217,166,43,.13)'; g.fillRect(l * w, 22, (b - l) * w, h - 24); }
  for (let x = 0; x < w; x += 2) { const t = x / w, v = P[Math.floor(t * P.length)] * r; g.fillStyle = t >= a && t <= b ? '#e6dfce' : '#e6dfce40'; g.fillRect(x, y - v - .5, 1.2, v * 2 + 1); }
  g.lineWidth = 1; for (const [t, col] of [[a, '#e6dfce'], [b, '#e6dfce'], ...(M.loop ? [[l, '#d9a62b']] : [])]) { const x = lim(t * w, .5, w - .5); g.strokeStyle = col; g.beginPath(); g.moveTo(x, 22); g.lineTo(x, h - 2); g.stroke(); }
}
function waveDrag(c) {      // take the nearest line and move it
  const at = e => { const r = c.getBoundingClientRect(); return lim((e.clientX - r.left) / r.width, 0, 1); }; c.style.cursor = 'ew-resize';
  c.onpointerdown = e => { if (!recording.peaks.length) return; const M = S.macros, t = at(e), k = ['start', 'end', ...(M.loop ? ['loopAt'] : [])].sort((a, b) => Math.abs(M[a] - t) - Math.abs(M[b] - t))[0]; c.setPointerCapture(e.pointerId);
    const go = m => { M[k] = k === 'start' ? Math.min(at(m), M.end - .005) : k === 'end' ? Math.max(at(m), M.start + .005) : lim(at(m), M.start, M.end); M[k] = lim(M[k], 0, 1); painters.forEach(f => f()); changed(); }; go(e); c.onpointermove = go; c.onpointerup = c.onpointercancel = () => { c.onpointermove = null; }; };
}
EXTRA['Sound source'] = sourcePanel;
