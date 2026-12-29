// Plugin host: the engine runs in C++. This file only passes parameter changes to it
// and shows what it reports back.
const post = m => window.webkit.messageHandlers.fo.postMessage(m);
const { params: PAR, enums: ENUM, version } = window.FO;      // [player or -1, key] per parameter, in table order, straight from params.h
const obj = g => g < 0 ? S.macros : S.players[g];
const readP = ([g, k]) => { const v = k === 'bypass' ? S.bypass : obj(g)[k]; return ENUM[k] ? Math.max(0, ENUM[k].indexOf(v)) : +v; };
const writeP = ([g, k], v) => { const x = ENUM[k] ? ENUM[k][v] : k === 'on' || k === 'solo' ? v > .5 : v; if (k === 'bypass') S.bypass = v > .5; else obj(g)[k] = x; };
S.macros = { ...SOUND, ...S.macros }; tab = 'Sound source';
S.macros.source = 'auto'; S.macros.sustain = 0; S.macros.latch = 1; playing = true;
const sent = PAR.map(readP); let srcNow = 'auto', latchNow = 1;

let nameSent = '', nameT = 0;
function persist() {
  if (presetName !== nameSent) { nameSent = presetName; nameT = performance.now() + 400; }
  S.macros.source ??= srcNow; S.macros.sustain ??= 0; S.macros.latch ??= latchNow;      // a setup from the menu has no say in these
  const set = []; PAR.forEach((p, i) => { const v = readP(p); if (Math.abs(v - sent[i]) > 1e-9) { sent[i] = v; set.push(i, v); } });
  if (set.length) post({ set, bulk: set.length > 60, name: presetName });
}
const touch = d => post({ touch: d });
addEventListener('pointerdown', () => touch(1), true); for (const e of ['pointerup', 'pointercancel', 'blur']) addEventListener(e, () => { if (dirty) { dirty = false; persist(); } touch(0); }, true);
addEventListener('contextmenu', e => e.preventDefault());
let flashT = 0; const flash = t => { flashT = performance.now() + 4000; say(t); };
const keyClick = n => { latched.has(n) ? latched.delete(n) : latched.add(n); post({ held: [...latched] }); };
$('#release').onclick = () => { latched.clear(); post({ release: 1 }); };
const showSource = () => { $('#src').hidden = !isOutside();      // with a sound of its own, the plugin always knows the notes
  srcNow = S.macros.source ?? srcNow; latchNow = S.macros.latch ?? latchNow; $('#latch').setAttribute('aria-pressed', latchNow > .5); document.querySelectorAll('#src button').forEach(b => b.setAttribute('aria-pressed', ENUM.source[b.dataset.s] === srcNow)); };
$('#src').onclick = e => { if (e.target.dataset.s) { S.macros.source = ENUM.source[e.target.dataset.s]; showSource(); changed(); } };
$('#latch').onclick = () => { S.macros.latch = latchNow > .5 ? 0 : 1; showSource(); changed(); flash(latchNow ? 'Latch on. The last chord stays until you play the next one or press Release.' : 'Latch off. Players stop following a note when you let go of it.'); };

// ---------- store and restore: the plugin keeps the stored state, so it outlives the window and is saved with the set ----------
const store = () => { post({ store: 1 }); flash('Stored. Restore brings this back.'); }, restore = () => post({ restore: 1 }); let keptNow = '';
$('#version').textContent = 'Version ' + version;

// ---------- hardware ----------
const plainName = n => n.replace(/ MIDI( Out)?$/, ''); let devNow = '', xlNow = 0;
$('#kbsel').onchange = e => post({ kb: e.target.value });
$('#xl').onclick = () => { post({ xl: xlNow === 1 ? 1 : 0 }); flash(xlNow === 1 ? 'Launch Control connected. Use custom mode 4.' : 'Launch Control disconnected.'); };
function showDevices(d) {
  const k = [d.kb, d.kc, ...d.ki].join('|'); if (k !== devNow) { devNow = k; const s = $('#kbsel'); s.innerHTML = '';
    s.append(new Option(d.kb === 'auto' && d.kc ? plainName(d.kc) + ' (auto)' : 'Automatic', 'auto')); for (const n of d.ki) s.append(new Option(plainName(n), n));
    if (d.kb !== 'auto' && d.kb !== 'off' && !d.ki.includes(d.kb)) s.append(new Option(plainName(d.kb) + ' (not connected)', d.kb)); s.append(new Option('Off', 'off')); s.value = d.kb; }
  if (d.x !== xlNow) { xlNow = d.x; const b = $('#xl'); b.hidden = !d.x; b.setAttribute('aria-pressed', d.x === 2); b.title = ['', 'Click to control this orchestra with it', 'Controls this orchestra in custom mode 4. Click to disconnect', 'Connected, but another mode is selected. Choose custom mode 4 on it'][d.x]; }
}

// Called about 30 times a second: r = per player [level, pan, lp, hp, width, distance, 8 energies, 8 guard dB],
// s = player just touched on the Launch Control (or -1), t = anything on it was moved, n = notes in use, h = held keys, m = MIDI has arrived, q = input level, k = name of the stored setup, p = parameters changed by the host
FO.tick = d => {
  if (d.t) used();      // a control moved by hand, unlike automation, which arrives in p
  if (d.s >= 0 && d.s !== sel) select(d.s);
  if (d.p && d.p.length) {
    let redraw = d.p.length > 60;
    for (let i = 0; i < d.p.length; i += 2) { const p = PAR[d.p[i]]; if (!p) continue; writeP(p, d.p[i + 1]); sent[d.p[i]] = readP(p); if (ENUM[p[1]] || ['on', 'solo', 'octave', 'bypass', 'wanderSync', 'loop'].includes(p[1])) redraw = true; }
    if (redraw) { const was = dirty; buildAll(); dirty = was; } else { painters.forEach(f => f()); macroPainters.forEach(f => f()); }
    showSource();
  }
  showDevices(d); if (d.k !== keptNow) canRestore(keptNow = d.k);
  if (d.name && d.name !== presetName && !dirty && performance.now() > nameT) {      // not while a choice made here is still on its way
    presetName = d.name; showName(); }
  if (d.r) rep = { quiet: d.q, players: Array.from({ length: 8 }, (_, i) => { const a = d.r.slice(i * 22, i * 22 + 22); return { lev: a[0], pan: a[1], lp: a[2], hp: a[3], w: a[4], dist: a[5], E: a.slice(6, 14), db: a.slice(14) }; }) };
  if (d.rec) { recording = d.rec; if (tab === 'Sound source') { const was = dirty; buildRows(); dirty = was; } }
  if (d.say) flash(d.say);
  inNow = d.q; if (inBar) inBar.style.transform = `scaleX(${lim((10 * Math.log10(d.q + 1e-9) + 60) / 50, 0, 1)})`;
  if (d.h) latched = new Set(d.h);
  $('#release').hidden = !latched.size && !d.l;
  if (d.n.join() !== chordNow.join()) showChord(d.n);
  if (performance.now() < flashT) return;
  if (!isOutside()) { const empty = S.macros.sound === 'sampler' && !recording.peaks.length, u = empty ? recording.missing ? `The recording ${recording.name} is missing. Load it again in Sound source.` : 'The sampler is empty. Load a recording in Sound source, or drop one on this window.' : latched.size ? 'Playing the keys you clicked.' : d.l ? 'Latch is holding your last chord.' : d.n.length ? 'Playing your notes.' : 'Play some notes, or click the keys below.'; if ($('#msg').textContent !== u) say(u); return; }
  const midi = srcNow === 'midi' || srcNow === 'auto' && d.m, t = latched.size ? 'Players follow the keys you clicked.'
    : midi && !d.m ? 'Waiting for notes. Play your keyboard, or send MIDI here from Live.'
    : d.q < 1e-7 ? 'No sound coming in. Choose a track in the Sidechain section of this device in Live.' : midi ? d.d ? 'Following your keyboard.' : 'Following your MIDI notes.' : d.n.length ? 'Listening. Lit keys are the notes I hear.' : 'Listening for a chord.';
  if ($('#msg').textContent !== t) say(t);
};
{ const g = el('div'); g.id = 'grip'; g.title = 'Drag to resize'; document.body.append(g); document.body.classList.add('plugin');
  // The plugin asks the system where the mouse is. Positions in the page are measured from the window, which is just changing.
  g.onpointerdown = e => { g.setPointerCapture(e.pointerId); post({ grip: 1 }); g.onpointermove = () => post({ grip: 2 }); g.onpointerup = g.onpointercancel = () => { if (g.onpointermove) post({ grip: 0 }); g.onpointermove = null; }; }; }
showSource();
