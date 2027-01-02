const $ = s => document.querySelector(s), el = (t, c, x) => { const e = document.createElement(t); if (c) e.className = c; if (x != null) e.textContent = x; return e; };
const lim = (x, a, b) => Math.min(b, Math.max(a, x)), copy = x => JSON.parse(JSON.stringify(x));
// White light taken apart by a lens: from infrared over red and yellow to white in the middle, and on over cyan and blue to ultraviolet. No green, it stays inside the white.
const TONE = ['#c4373f', '#ee5a34', '#f59a48', '#f5dc9e', '#c3ebf5', '#63b6f3', '#5f84f4', '#9a70ec'];      // labels and meters
const LIGHT = [['#f02a14', '#90081c'], ['#ff5c18', '#f02a0c'], ['#ffa840', '#ff6418'], ['#fff0c8', '#ffac4c'], ['#dcfaff', '#50ccff'], ['#50d0ff', '#1488ff'], ['#1c90ff', '#1c50ff'], ['#3c58ff', '#5a1ed0']];
const col = i => TONE[i];
const hz = f => f >= 1000 ? (f / 1000).toFixed(f < 9950 ? 1 : 0) + ' kHz' : Math.round(f) + ' Hz';
const pct = x => Math.round(x * 100) + '%', sec = x => x < 1 ? Math.round(x * 1000) + ' ms' : x.toFixed(1) + ' s', rate = x => x < 1 ? (1 / x).toFixed(x > .1 ? 1 : 0) + ' s' : x.toFixed(1) + ' Hz';
const panTxt = x => Math.abs(x) < .02 ? 'Centre' : (x < 0 ? 'L ' : 'R ') + Math.round(Math.abs(x) * 100), bi = x => Math.abs(x) < .01 ? 'As set' : (x > 0 ? '+' : '−') + Math.round(Math.abs(x) * 100) + '%';
const noteName = n => ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'][n % 12] + (Math.floor(n / 12) - 2);      // like Live: middle C is C3
const NOTES = { all: 'All notes', high: 'Highest', low: 'Lowest', mid: 'Middle', wander: 'Wandering' };
const BODY = { none: 'None', string: 'Giant string', metal: 'Bowed metal', glass: 'Glass', choir: 'Choir', breath: 'Breath' };
const BEAT = ['1/16', '1/8T', '1/8', '1/4T', '1/8D', '1/4', '1/4D', '1/2', '1 bar', '2 bars', '4 bars', '8 bars'];      // T: triplet, D: dotted
const ORDER = { random: 'Random', up: 'Up', down: 'Down', updown: 'Up Down', downup: 'Down Up', converge: 'Converge', diverge: 'Diverge', played: 'Played' };
// key, label, min, max, default, format, logarithmic?, whole steps?
const TABS = {
  Notes: [['notes', 'Follows', NOTES], ['octave', 'Octave', 'step'], ['arp', 'Arp', 'arp'], ['wanderOrder', 'Pattern', ORDER], ['wanderTime', 'Time', 'time'], ['wanderSync', 'Sync', 'sync'], ['wanderChance', 'Chance', 0, 1, 1, pct]],
  Timing: [['swell', 'Attack', .01, 8, 1, sec, 1], ['decay', 'Decay', .01, 15, 1, sec, 1], ['sus', 'Sustain', 0, 1, 1, pct], ['release', 'Release', .1, 10, 4, sec, 1], ['ampRate', 'Amp LFO speed', .01, 8, .06, rate, 1], ['drift', 'Amp LFO depth', 0, 1, .2, pct]],
  Character: [['body', 'Resonant body', BODY], ['amount', 'Amount', 0, 1, .6, pct], ['ring', 'Ring', .1, 10, 1.5, sec, 1], ['tone', 'Brightness', 0, 1, .5, pct]],
  Grains: [['size', 'Size', 20, 1000, 220, x => Math.round(x) + ' ms', 1], ['density', 'Overlap', 1, 8, 4, x => x.toFixed(1) + '×'], ['delay', 'Delay', 0, 3, .1, sec], ['spray', 'Scatter', 0, 2, .15, sec], ['reverse', 'Reverse', 0, 1, 0, pct], ['feedback', 'Feedback', 0, .85, 0, pct]],
  Filter: [['hp', 'High-pass', 20, 8000, 40, hz, 1], ['lp', 'Low-pass', 60, 18000, 6000, hz, 1], ['res', 'Resonance', 0, 1, .1, pct], ['lfoRate', 'LFO speed', .01, 8, .1, rate, 1], ['lfoDepth', 'LFO depth', 0, 3, .3, x => x.toFixed(1) + ' oct']],
  Space: [['pan', 'Position', -1, 1, 0, panTxt], ['width', 'Width', 0, 1, .4, pct], ['distance', 'Distance', 0, 1, .35, pct], ['panRate', 'Pan LFO speed', .01, 4, .06, rate, 1], ['panDepth', 'Pan LFO depth', 0, 1, 0, pct]],
};
const EXTRA = {};      // tabs that are not about players: name -> function that fills the space below. With .last it comes after the others
let attach = (w, o, player, def) => {}, bring = (setup, all) => {}, eachFrame = () => {};      // for mod.js, which only the plugin has: a knob was made, the settings of all players were replaced (or everything), a picture is drawn
const WTIME = [['wanderTime', 'Time', .1, 30, 4, sec, 1], ['wanderBeat', 'Time', 0, 11, 5, v => BEAT[v], 0, 1]];      // free, synced
const MAC = [['alien', 'Alien', -1, 1, 0, bi], ['motion', 'Motion', -1, 1, 0, bi], ['swell', 'Attack', -1, 1, 0, bi], ['distance', 'Distance', -1, 1, 0, bi],
  ['room', 'Room length', 1, 15, 5, sec, 1], ['guard', 'Space guard', 0, 1, .7, pct], ['mix', 'Dry/Wet', 0, 1, 1, pct], ['volume', 'Volume', 0, 1, .8, pct]];
const MAC_HELP = { alien: 'From recognisable instrument to unknown one. Moves all players, each by a different amount.', motion: 'Scales the depth of the players\' own LFOs.', swell: 'Makes all players fade in slower or faster.', distance: 'Moves the whole orchestra closer or further away.', room: 'How long the shared room rings.', guard: 'Turns players down only where they collide in pitch range and stereo position.', mix: 'From only the original sound (0%) to only the orchestra (100%).', volume: 'Output volume.' };
const FILM = .8;      // strength of the film look

let S = copy(PRESETS['Full orchestra']), tab = 'Notes', sel = 0, hov = -1, rep = null, dirty = true, presetName = 'Full orchestra';
let playing = false, chordNow = [], latched = new Set();
// web.js or plugin.js provides: persist(), keyClick(note), store(), restore()
const changed = () => { dirty = true; };
const say = t => { $('#msg').textContent = $('#msg').title = t; };

// ---------- one fixed layout, scaled to the window ----------
const LW = 1360, LH = 850; let SCALE = 1, SHARP = 2;      // SHARP: canvas pixels per layout pixel
function fit() {
  SCALE = Math.min(innerWidth / LW, innerHeight / LH); $('#app').style.transform = `translate(${Math.max(0, (innerWidth - LW * SCALE) / 2)}px,${Math.max(0, (innerHeight - LH * SCALE) / 2)}px) scale(${SCALE})`;
  const s = Math.min(6, Math.max(1, Math.ceil((devicePixelRatio || 1) * SCALE))); if (s !== SHARP) { SHARP = s; painters.forEach(f => f()); macroPainters.forEach(f => f()); }
  netWake();
}
addEventListener('resize', fit);

// ---------- knobs ----------
function knob(def, get, set, color, size, reset) {
  const [key, label, a, b, , fmt, log, whole] = def, k = el('canvas', 'k'), px = 2; k.style.width = k.style.height = size + 'px';
  k.tabIndex = 0; k.setAttribute('role', 'slider'); k.setAttribute('aria-valuemin', a); k.setAttribute('aria-valuemax', b);
  const out = el('span', 'v'), to = v => log ? Math.log(v / a) / Math.log(b / a) : (v - a) / (b - a), from = n => { const v = log ? a * Math.pow(b / a, n) : a + n * (b - a); return whole ? Math.round(v) : v; };
  const draw = () => {
    const v = get(), n = lim(to(v), 0, 1), g = k.getContext('2d'), c = size, r = size * px / 2 - 4, A = .75 * Math.PI, W = 1.5 * Math.PI, z = a < 0 ? .5 : 0;
    if (k.width !== size * SHARP) k.width = k.height = size * SHARP;
    g.setTransform(SHARP / px, 0, 0, SHARP / px, 0, 0); g.clearRect(0, 0, 999, 999); g.lineCap = 'butt'; const R = r + 1;
    g.strokeStyle = '#e6dfce38'; g.lineWidth = 1.6; g.beginPath(); g.arc(c, c, R, A, A + W); g.stroke();
    g.strokeStyle = '#e6dfce'; g.lineWidth = size > 40 ? 3.4 : 3; g.beginPath(); g.arc(c, c, R, A + W * Math.min(z, n), A + W * Math.max(z, n) + .001); g.stroke();
    const t = A + W * n; g.lineWidth = size > 40 ? 3.4 : 3; g.beginPath(); g.moveTo(c + Math.cos(t) * R * .28, c + Math.sin(t) * R * .28); g.lineTo(c + Math.cos(t) * R * .74, c + Math.sin(t) * R * .74); g.stroke();
    out.textContent = fmt(v); k.setAttribute('aria-valuenow', +v.toFixed(3)); k.setAttribute('aria-valuetext', fmt(v));
  };
  const put = (n, all) => { set(from(lim(n, 0, 1)), all); draw(); changed(); };
  k.onpointerdown = e => { k.setPointerCapture(e.pointerId); let y = e.clientY, n = to(get()); k.onpointermove = m => { n = lim(n + (y - m.clientY) / (m.altKey ? 700 : 170), 0, 1); y = m.clientY; put(n, m.shiftKey); }; k.onpointerup = k.onpointercancel = () => { k.onpointermove = null; }; };
  k.ondblclick = e => { set(reset(), e.shiftKey); draw(); changed(); };
  k.onkeydown = e => { const d = { ArrowUp: .02, ArrowRight: .02, ArrowDown: -.02, ArrowLeft: -.02, PageUp: .1, PageDown: -.1 }[e.key]; if (d) { e.preventDefault(); put(to(get()) + (whole ? Math.sign(d) * Math.max(Math.abs(d), 1 / (b - a)) : d), e.shiftKey); } };
  draw(); return { k, out, draw, at: () => lim(to(get()), 0, 1) };
}

// ---------- rows ----------
// The octave of a player is a shift (relative) or a place where it always stays (absolute). Changing over keeps the octave it is in right now.
const FLOOR = [16, 96], above = (n, f) => f + ((n - f) % 12 + 12) % 12, whereIs = p => { const n = chordNow.length ? chordNow : [60]; return n[p.notes === 'high' ? n.length - 1 : p.notes === 'mid' ? (n.length - 1) >> 1 : 0]; };
const octaveTo = (p, f) => { while (f < FLOOR[0]) f += 12; while (f > FLOOR[1]) f -= 12; p.floor = f; };
const absolute = (p, on) => { const n = whereIs(p); if (on) { const at = n + 12 * p.octave; octaveTo(p, at - ((at - p.floor) % 12 + 12) % 12); } else p.octave = lim(Math.round((above(n, p.floor) - n) / 12), -2, 2); p.fixed = on ? 1 : 0; };
const nameOf = p => ({ all: 'All', high: 'High', low: 'Low', mid: 'Middle', wander: 'Wandering' })[p.notes] + ' ' + (p.body === 'none' ? 'plain' : ({ string: 'string', metal: 'metal', glass: 'glass', choir: 'choir', breath: 'breath' })[p.body]) + (p.fixed ? ` from ${noteName(p.floor)}` : p.octave ? ` ${p.octave > 0 ? '+' : '−'}${Math.abs(p.octave)} oct` : '');
let meters = [], painters = [], macroPainters = [];
function buildRows() {
  const R = $('#rows'); R.innerHTML = ''; meters = []; painters = []; if (EXTRA[tab]) return EXTRA[tab](R);
  const h = el('div', 'row head'); h.append(el('span'), el('span', '', 'Player'), el('span'), el('span', '', 'Level')); const hc = el('div', 'ctl ' + tab.toLowerCase()); TABS[tab].forEach(d => hc.append(el('span', '', d[1]))); h.append(hc); R.append(h);
  S.players.forEach((p, i) => {
    const r = el('div', 'row' + (i === sel ? ' sel' : '') + (p.on ? '' : ' off')); r.onpointerdown = () => select(i);
    const no = el('span', 'no', i + 1); no.style.color = col(i); const nm = el('span', 'nm', nameOf(p));
    const os = el('div', 'os'), on = el('button', 'onb'), so = el('button', 'solo', 'Solo');
    on.setAttribute('aria-pressed', p.on); on.setAttribute('aria-label', `Player ${i + 1} on`); const flip = () => { p.on = !p.on; on.setAttribute('aria-pressed', p.on); r.classList.toggle('off', !p.on); changed(); }; for (const b of [on, no, nm]) { b.title = 'Switch this player on or off'; b.onclick = flip; }      // number and name work like the button
    so.setAttribute('aria-pressed', p.solo); so.onclick = () => { p.solo = !p.solo; so.setAttribute('aria-pressed', p.solo); changed(); }; os.append(on, so);
    const mkKnob = d => { const o = knob(d, () => p[d[0]], (v, all) => { if (all) { const dv = d[6] ? v / p[d[0]] : v - p[d[0]]; S.players.forEach(q => q[d[0]] = lim(d[6] ? q[d[0]] * dv : q[d[0]] + dv, d[2], d[3])); painters.forEach(f => f()); } else p[d[0]] = v; }, col(i), 30, () => (PRESETS[presetName] || PRESETS['Full orchestra']).players[i][d[0]]); o.k.setAttribute('aria-label', `Player ${i + 1} ${d[1]}`); o.k.title = 'Shift-drag to move all players. Double-click to reset.'; painters.push(o.draw); const w = el('div', 'kn'); w.append(o.k, o.out); attach(w, o, i, d); return w; };
    const lv = el('div', 'lv'), mt = el('div', 'mt'), bar = el('i'); bar.style.background = col(i); mt.append(bar); meters.push(bar); lv.append(mkKnob(['level', 'Level', 0, 1, .7, pct]), mt);
    const c = el('div', 'ctl ' + tab.toLowerCase()), roams = []; let time, order, arp; const roam = () => { const w = p.notes === 'wander'; roams.forEach(x => { x.style.visibility = w || p.arp ? '' : 'hidden'; }); if (order) order.style.visibility = w ? '' : 'hidden'; if (arp) arp(w); };      // only a player that takes steps shows when, only a wandering one in which order
    for (const d of TABS[tab]) {
      if (typeof d[2] === 'object') { const s = el('select'); s.setAttribute('aria-label', `Player ${i + 1} ${d[1]}`); for (const k in d[2]) s.append(new Option(d[2][k], k)); s.value = p[d[0]]; s.onchange = () => { p[d[0]] = s.value; nm.textContent = nameOf(p); roam(); changed(); }; if (d[0] === 'wanderOrder') { order = s; s.title = 'The order in which this player goes through the chord. Converge: from the outer notes inwards. Diverge: from the middle outwards. Played: as you pressed the keys'; } if (d[0] === 'notes') s.title = 'The notes of your chord this player takes.'; c.append(s); }
      else if (d[2] === 'time') { const w = el('div'), k = WTIME.map(mkKnob); w.title = 'The time from one step to the next'; w.append(...k); w.show = () => k.forEach((x, j) => { x.hidden = j !== +p.wanderSync; }); w.show(); time = w; roams.push(w); c.append(w); }
      else if (d[2] === 'arp') { const b = el('button', 'sync'); b.setAttribute('aria-label', `Player ${i + 1} arp`); arp = w => { b.disabled = w; b.textContent = w || p.arp ? 'On' : 'Off'; b.setAttribute('aria-pressed', !!(w || p.arp)); b.title = w ? 'A wandering player always moves from note to note' : 'Plays the same note or chord again and again. The envelope in the Timing tab shapes each one'; }; b.onclick = () => { p.arp = p.arp ? 0 : 1; roam(); changed(); }; c.append(b); }
      else if (d[2] === 'sync') { const b = el('button', 'sync'), f = () => { b.textContent = p.wanderSync ? 'Synced' : 'Free'; b.setAttribute('aria-pressed', !!p.wanderSync); }; b.setAttribute('aria-label', `Player ${i + 1} steps follow the tempo`); b.title = 'Free: seconds, a little different each time. Synced: note lengths, exactly on the beat'; b.onclick = () => { p.wanderSync = p.wanderSync ? 0 : 1; f(); time.show(); changed(); }; f(); roams.push(b); c.append(b); }
      else if (d[2] === 'step') {
        const w = el('div', 'step'), a = el('button', '', '−'), b = el('button', '', '+'), t = el('button', 'oct'), who = `Player ${i + 1}`;
        const f = () => { t.textContent = p.fixed ? `${noteName(p.floor)}–${noteName(p.floor + 11)}` : p.octave ? (p.octave > 0 ? '+' : '−') + Math.abs(p.octave) + ' oct' : 'Original'; t.setAttribute('aria-pressed', !!p.fixed); t.setAttribute('aria-label', `${who} stays in one octave: ${t.textContent}`); nm.textContent = nameOf(p);
          t.title = p.fixed ? 'Absolute: whatever you play, this player stays in this octave. Drag to move it by semitones, click for a shift instead' : 'Relative: moves what you play by octaves. Click to make this player stay in one octave'; };
        const go = by => { if (p.fixed) { const n = p.floor + 12 * by; if (n >= FLOOR[0] && n <= FLOOR[1]) p.floor = n; } else p.octave = lim(p.octave + by, -2, 2); f(); changed(); }, semi = by => { p.floor = lim(p.floor + by, ...FLOOR); f(); changed(); };
        a.setAttribute('aria-label', `${who} octave down`); b.setAttribute('aria-label', `${who} octave up`); a.onclick = () => go(-1); b.onclick = () => go(1);
        let pulled = false; t.onpointerdown = e => { pulled = false; if (!p.fixed) return; t.setPointerCapture(e.pointerId); let y = e.clientY; t.onpointermove = m => { const by = Math.trunc((y - m.clientY) / 8); if (by) { pulled = true; y -= by * 8; semi(by); } }; t.onpointerup = t.onpointercancel = () => { t.onpointermove = null; }; };
        t.onclick = () => { if (pulled) { pulled = false; return; } absolute(p, !p.fixed); f(); changed(); };
        t.onkeydown = e => { const by = { ArrowUp: 1, ArrowDown: -1 }[e.key]; if (by && p.fixed) { e.preventDefault(); semi(by); } };
        f(); w.append(a, t, b); c.append(w); }
      else { const w = mkKnob(d); if (d[0] === 'wanderChance') { w.title = 'How likely it is that something happens at a step: a wandering player moves on, the others play again'; roams.push(w); } c.append(w); }
    }
    roam();
    r.append(no, nm, os, lv, c); R.append(r);
  });
}
function select(i) { sel = i; document.querySelectorAll('#rows .row:not(.head)').forEach((r, k) => r.classList.toggle('sel', k === i)); }
const ICONS = {
  'Sound source': '<path d="M2 8.5C3.6 2.6 6.4 2.6 8.5 8.5s4.9 5.9 6.5 0"/>',
  Notes: '<circle cx="5.4" cy="12.6" r="2.3"/><path d="M7.7 12.6V2.6c.6 2.3 4.6 2.4 4.6 6"/>',
  Character: '<path d="M5 2.6h7l3 4.2-6.5 7.8L2 6.8ZM2 6.8h13"/>',
  Grains: [[4, 5, 1.3], [9, 3.4, .9], [13.4, 6.2, 1.2], [7.6, 8.4, 1.4], [3.2, 11, .9], [11.6, 11.2, 1.3], [7, 13.6, 1]].map(([x, y, r]) => `<circle class="dot" cx="${x}" cy="${y}" r="${r}"/>`).join(''),
  Filter: '<path d="M2 7h5c1.4 0 1.7-2.6 3-2.6 2.1 0 2.2 5.6 5 9.2"/>',
  Space: '<circle class="dot" cx="8.5" cy="8.5" r="1.3"/><path d="M5.7 5.4a4.4 4.4 0 0 0 0 6.2M11.3 5.4a4.4 4.4 0 0 1 0 6.2M3.3 3a7.8 7.8 0 0 0 0 11M13.7 3a7.8 7.8 0 0 1 0 11"/>',
  Macros: [[4.4, 5], [12.6, 5], [4.4, 12.4], [12.6, 12.4]].map(([x, y]) => `<circle cx="${x}" cy="${y}" r="2.7"/><path d="M${x} ${y}V${y - 2.7}"/>`).join(''),
  LFOs: '<path d="M1.8 8.5 5 4l5 9 3.2-4.5h2"/>',
  Timing: '<circle cx="8.5" cy="8.5" r="6.2"/><path d="M8.5 4.8v3.7l2.5 1.7"/>',
}, icon = (inside, c = '') => `<svg class="ic ${c}" viewBox="0 0 17 17" aria-hidden="true">${inside}</svg>`;
function buildTabs() { const T = $('#tabs'); T.innerHTML = ''; const more = l => Object.keys(EXTRA).filter(t => !!EXTRA[t].last === l); for (const t of [...more(false), ...Object.keys(TABS), ...more(true)]) { const b = el('button', '', t); b.insertAdjacentHTML('afterbegin', icon(ICONS[t])); b.insertAdjacentHTML('beforeend', icon('<path d="M6.5 4.5l4 4-4 4"/>', 'go')); b.setAttribute('role', 'tab'); b.setAttribute('aria-selected', t === tab); b.onclick = () => { tab = t; buildTabs(); buildRows(); }; T.append(b); } }
function buildMacros() { const M = $('#macros'); M.innerHTML = ''; macroPainters = []; for (const d of MAC) { const o = knob(d, () => S.macros[d[0]], v => { S.macros[d[0]] = v; }, '', 58, () => d[4]); macroPainters.push(o.draw); o.k.setAttribute('aria-label', d[1]); const w = el('div', 'mk'); w.title = MAC_HELP[d[0]] + ' Double-click to reset.'; w.append(o.k, el('b', '', d[1]), o.out); attach(w, o, -1, d); M.append(w); } }
function buildAll() { buildTabs(); buildRows(); buildMacros(); showName(); $('#bypass').setAttribute('aria-pressed', S.bypass); changed(); }

// ---------- keyboard ----------
const LO = 36, HI = 84, keyEl = {};
let chordT = 0;
function showChord(n) { chordNow = n; for (const k in keyEl) keyEl[k].classList.toggle('on', n.includes(+k));
  clearTimeout(chordT); chordT = setTimeout(() => { const c = readChord(chordNow); $('#chord').textContent = c.name; $('#camelot').textContent = c.code; netChord(chordNow, c); }, 70); }      // fingers never land at the same instant: name the chord once it rests
function buildKeys() {
  const K = $('#keys'), whites = []; for (let n = LO; n <= HI; n++) if (![1, 3, 6, 8, 10].includes(n % 12)) whites.push(n);
  for (let n = LO; n <= HI; n++) { const bl = [1, 3, 6, 8, 10].includes(n % 12), b = el('button', bl ? 'b' : 'w'); b.setAttribute('aria-label', noteName(n)); b.tabIndex = -1;
    if (bl) { const i = whites.indexOf(n - 1); b.style.left = (i + 1 - .3) * 100 / whites.length + '%'; b.style.width = 60 / whites.length + '%'; }
    b.onclick = () => keyClick(n);
    keyEl[n] = b; K.append(b); }
}
$('#bypass').onclick = () => { S.bypass = !S.bypass; $('#bypass').setAttribute('aria-pressed', S.bypass); changed(); };
for (const g in GROUPS) { const o = el('optgroup'); o.label = g; for (const n in GROUPS[g]) o.append(new Option(n, n)); $('#preset').append(o); }
// After Surprise me the menu shows that name. It is not a setup to choose, so it is in the list only while it is true.
const SURPRISE = 'Surprise', showName = () => { const s = $('#preset'); for (const o of [...s.options]) if (!PRESETS[o.value]) o.remove(); if (!PRESETS[presetName]) s.prepend(new Option(presetName === 'Random' ? SURPRISE : presetName, presetName)); s.value = presetName; };
$('#store').onclick = () => { if (dirty) { dirty = false; persist(); } store(); }; $('#restore').onclick = () => { if (dirty) { dirty = false; persist(); } restore(); };
const canRestore = name => { const b = $('#restore'); b.disabled = !name; b.title = name ? `Back to what you stored (${name})` : 'Nothing stored yet'; }; canRestore('');
$('#preset').onchange = e => { if (!PRESETS[e.target.value]) return; presetName = e.target.value; showName(); const old = S.macros; S = copy(PRESETS[presetName]); for (const k of ['volume', 'mix', ...Object.keys(SOUND)]) if (k in old && !S.own.includes(k)) S.macros[k] = old[k]; bring(S, true); buildAll(); };
const roll = () => { const n = 1 + Math.floor(Math.random() * 6), at = { 1: [4], 2: [0, 8], 3: [0, 4, 8], 4: [0, 2, 6, 8], 5: [0, 2, 4, 6, 8], 6: [0, 2, 3, 5, 6, 8] }[n]; $('#pips').innerHTML = at.map(k => `<circle class="dot" cx="${5 + k % 3 * 3.5}" cy="${5 + Math.floor(k / 3) * 3.5}" r="1.15"/>`).join(''); }; roll();
$('#rand').onclick = () => { roll();
  const r = (a, b) => a + Math.random() * (b - a), of = a => a[Math.floor(Math.random() * a.length)], seat = [[0, 24, 260], [-1, 60, 700], [0, 90, 1600], [0, 180, 3000], [0, 300, 5000], [1, 450, 7000], [1, 800, 9000], [2, 2200, 13000]], side = Math.random() < .5 ? 1 : -1;
  S.players.forEach((p, i) => { const s = seat[i], wide = i === 3 || i === 7; Object.assign(p, copy(BASE), { solo: false, fixed: i ? 0 : 1, floor: i ? 48 : 28, notes: i < 2 ? 'low' : of(['all', 'high', 'mid', 'wander', 'wander']), octave: s[0], body: of(['none', 'string', 'metal', 'glass', 'choir', 'breath', 'metal', 'glass']), amount: r(.4, 1), ring: r(.5, 6), tone: r(.2, .9),
    size: i ? Math.exp(r(Math.log(40), Math.log(700))) : r(400, 900), density: r(1.5, 6), delay: r(0, .6), spray: r(.05, 1), reverse: Math.random() < .3 ? r(.2, 1) : 0, feedback: Math.random() < .4 ? r(.2, .6) : 0, hp: s[1] * r(.8, 1.3), lp: s[2] * r(.7, 1.4), res: r(0, .4), lfoRate: Math.exp(r(-3.2, -1)), lfoDepth: r(0, 1.3),
    pan: i === 0 || wide ? 0 : side * (i % 2 ? 1 : -1) * r(.25, .9), width: wide ? 1 : r(.1, .35), panDepth: i > 3 ? r(0, .3) : 0, panRate: Math.exp(r(-3.6, -1.6)), distance: wide ? r(.6, .9) : r(.1, .6), swell: Math.exp(r(-1.5, 1.4)) + (i ? r(0, 2.2) : 0), release: i < 2 ? r(1.5, 3) : r(2.5, 7), drift: r(.1, .7), ampRate: Math.exp(r(-3.4, -2.3)), level: i > 5 ? .48 : i ? .58 : .95 });
    if (p.notes === 'wander') Object.assign(p, { wanderTime: Math.exp(r(-.5, 2.2)), wanderSync: Math.random() < .4 ? 1 : 0, wanderBeat: of([2, 5, 7, 8, 9]), wanderChance: r(.5, 1), wanderOrder: of(['random', 'random', 'random', 'up', 'down', 'updown', 'converge', 'played']) }); }); presetName = SURPRISE; Object.assign(S.macros, atRest(ANY)); bring(given(ANY), false); buildAll(); };

// ---------- stage ----------
const cv = $('#stage'), g = cv.getContext('2d'); let W = 0, H = 0; const F0 = 21, F1 = 18000, BZ = [62, 125, 250, 500, 1000, 2000, 4000, 8000];
const PX = 62, RT = 62, TOP = 30, BOT = 46, SPAN = () => H - TOP - BOT;      // room around the grid
const fy = f => H - BOT - SPAN() * Math.log(f / F0) / Math.log(F1 / F0), yf = y => F0 * Math.pow(F1 / F0, (H - BOT - y) / SPAN()), px = x => PX + (W - PX - RT) * (x + 1) / 2, xp = x => (x - PX) / (W - PX - RT) * 2 - 1;
const box = (i, live) => { const p = S.players[i], q = live && rep && playing && !rep.rest ? rep.players[i] : null, c = px(q ? q.pan : p.pan), hw = 13 + p.width * (W - PX) * .3; return { c, l: c - hw, r: c + hw, t: fy(Math.max(q ? q.lp : p.lp, p.hp * 1.05)), b: fy(p.hp), hw }; };
// Every picture costs the same, so it is drawn only as often as it needs to be: like film, about 30 times a second,
// faster while something is dragged, slower when nothing sounds. Calm mode: when nobody has touched the plugin for
// CALM ms, it slows down over EASE ms to 10 pictures a second, and is back at once when the plugin is used.
const CALM = 30000, EASE = 10000; let drawn = 0, step = 1, mouseT = 0, soundT = 0, usedT = 0, wait = 0, mouseAt = '';
function used() { const now = performance.now(), slow = now - usedT > CALM; usedT = now; if (slow && wait) { clearTimeout(wait); next(); } }
for (const e of ['pointerdown', 'pointermove', 'wheel', 'keydown']) addEventListener(e, m => { if (m.buttons) mouseT = performance.now();
  if (e === 'pointermove') { const at = m.screenX + ' ' + m.screenY; if (at === mouseAt) return; mouseAt = at; }      // the page can report a mouse that only rests on it
  used(); }, { capture: true, passive: true });
document.addEventListener('visibilitychange', () => { if (!document.hidden) used(); });
function next() {
  const now = performance.now(); if (!rep || rep.players.some(p => p.lev > 1e-4) || dirty) soundT = now;
  const fps = now - mouseT < 300 ? 60 : Math.min(now - Math.max(soundT, mouseT) < 6000 ? 30 : 12, 30 - 20 * lim((now - usedT - CALM) / EASE, 0, 1));
  wait = setTimeout(() => { wait = 0; requestAnimationFrame(frame); }, Math.max(0, 1000 / fps - (now - drawn) - 4));
}
const grid = document.createElement('canvas'), snap = v => Math.round(v) + .5;      // the grid never changes, so it is drawn once per window size
function drawGrid(g, d) {
  g.setTransform(d, 0, 0, d, 0, 0); g.textBaseline = 'middle';
  // measuring grid: one line per octave of A and per quarter of the stereo field, the outline and the centre a little clearer
  const L = snap(px(-1)), R = snap(px(1)), T = snap(fy(OCTAVES[9])), U = snap(fy(OCTAVES[0])), M = snap(px(0));
  const lines = (a, l) => { g.strokeStyle = `rgba(230,223,206,${a})`; g.beginPath(); for (const [x, y, u, v] of l) { g.moveTo(x, y); g.lineTo(u, v); } g.stroke(); };
  g.lineWidth = 1; lines(.1, [...OCTAVES.slice(1, -1).map(f => [L, snap(fy(f)), R, snap(fy(f))]), ...[-.75, -.5, -.25, .25, .5, .75].map(x => [snap(px(x)), T, snap(px(x)), U])]);
  lines(.2, [[L, T, R, T], [L, U, R, U], [L, T, L, U], [R, T, R, U], [M, T, M, U]]);
  g.font = SMALL; g.fillStyle = 'rgba(230,223,206,.6)'; g.textAlign = 'right'; for (const f of OCTAVES) g.fillText(f, L - 10, snap(fy(f)));
  const under = U + 16; g.fillText('Hz', L - 10, under); g.textAlign = 'left'; g.fillText('Left', L, under); g.textAlign = 'center'; g.fillText('Centre', M, under); g.textAlign = 'right'; g.fillText('Right', R, under);
}
function note(t, side, x, y, color) {      // a deep player can glow right behind it, so the text brings a dark ground that fades out at the ends
  g.textAlign = side; const w = g.measureText(t).width, l = side === 'left' ? x : x - w, k = g.createLinearGradient(l - 14, 0, l + w + 14, 0), e = 14 / (w + 28);
  for (const [p, a] of [[0, 0], [e, .72], [1 - e, .72], [1, 0]]) k.addColorStop(p, `rgba(12,12,12,${a})`); g.fillStyle = k; g.fillRect(l - 14, y - 9, w + 28, 18); g.fillStyle = color; g.fillText(t, x, y);
}
function frame() {
  { const now = performance.now(); step = Math.min(8, (now - drawn) * .06); drawn = now; }      // time since the last picture, in sixtieths of a second
  if (dirty) { dirty = false; persist(); }
  const d = Math.min(4, (devicePixelRatio || 1) * SCALE), cw = cv.clientWidth, ch = cv.clientHeight, bw = Math.round(cw * d), bh = Math.round(ch * d); if (bw !== cv.width || bh !== cv.height) { cv.width = bw; cv.height = bh; } W = cw; H = ch;
  const solo = S.players.some(p => p.solo && p.on), act = i => S.players[i].on && (!solo || S.players[i].solo); if (film) light(act);
  if (bw !== grid.width || bh !== grid.height) { grid.width = bw; grid.height = bh; drawGrid(grid.getContext('2d'), d); }
  g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, bw, bh); g.drawImage(grid, 0, 0); g.setTransform(d, 0, 0, d, 0, 0); g.font = FONT; g.textBaseline = 'middle'; const U = snap(fy(OCTAVES[0]));
  const order = [...S.players.keys()].sort((a, b) => area(b) - area(a)); let worst = 0;
  if (!film) for (const i of order) { const B = box(i, true); g.globalAlpha = act(i) ? .1 + .6 * lim(loud(i), 0, 1) : .04; g.fillStyle = col(i); g.beginPath(); g.ellipse(B.c, (B.t + B.b) / 2, B.hw, Math.max(3, (B.b - B.t) / 2), 0, 0, 7); g.fill(); g.globalAlpha = 1; }
  for (const i of order) {
    const B = box(i, true), q = rep && rep.players[i], on = act(i), hot = i === sel || i === hov;
    // extent marks: high-pass and low-pass ends
    g.strokeStyle = `rgba(230,223,206,${on ? hot ? .95 : .42 : .14})`; g.lineWidth = 1; g.beginPath(); const c = snap(B.c); for (const y of [B.t, B.b]) { g.moveTo(c - 6, snap(y)); g.lineTo(c + 6, snap(y)); }
    if (hot) { const k = 9, l = snap(B.l), r = snap(B.r), a = snap(B.t), b = snap(B.b); for (const [x, y, sx, sy] of [[l, a, 1, 1], [r, a, -1, 1], [l, b, 1, -1], [r, b, -1, -1]]) { g.moveTo(x + k * sx, y); g.lineTo(x, y); g.lineTo(x, y + k * sy); } } g.stroke();
    // hatch at the side of a player where the space guard is easing it
    if (q && on && playing) BZ.forEach((f, b) => { const cut = -q.db[b]; if (cut < 1.5 || q.E[b] < 1e-6) return; worst = Math.max(worst, cut); const y1 = Math.max(B.t, fy(f * 1.41)), y2 = Math.min(B.b, fy(f / 1.41)); if (y2 - y1 < 3) return; g.save(); g.beginPath(); g.rect(B.l, y1, 9, y2 - y1); g.clip(); g.strokeStyle = `rgba(217,166,43,${lim(cut / 6, .3, 1)})`; g.beginPath(); for (let y = y1 - 9; y < y2 + 9; y += 4) { g.moveTo(B.l, y + 9); g.lineTo(B.l + 9, y); } g.stroke(); g.restore(); });
  }
  // numbers, nudged apart so they stay readable
  const tags = order.map(i => { const B = box(i, true); return { i, x: B.c, y: lim(B.t + 17, 16, H - BOT - 16), a: act(i) }; }).sort((a, b) => a.y - b.y);
  for (let a = 0; a < tags.length; a++) for (let b = 0; b < a; b++) if (Math.abs(tags[a].x - tags[b].x) < 22 && Math.abs(tags[a].y - tags[b].y) < 22) tags[a].y = tags[b].y + 23;
  for (const t of tags) { const hot = t.i === sel || t.i === hov; g.globalAlpha = t.a ? 1 : .35; g.fillStyle = hot ? '#e6dfce' : 'rgba(12,12,12,.62)'; g.strokeStyle = 'rgba(230,223,206,.8)'; g.lineWidth = 1; g.beginPath(); g.arc(t.x, t.y, 9.5, 0, 7); g.fill(); g.stroke(); g.fillStyle = hot ? '#111' : '#e6dfce'; g.textAlign = 'center'; g.fillText(t.i + 1, t.x, t.y + .5); g.globalAlpha = 1; }
  tagPos = tags;
  { const i = hov >= 0 ? hov : sel, p = S.players[i]; note(`${i + 1}  ${nameOf(p)},  ${hz(p.hp)} to ${hz(p.lp)}`, 'left', px(-1) + 10, U - 12, '#e6dfce'); }
  if (worst > 1.5) { note(`Space guard easing overlaps, up to ${worst.toFixed(0)} dB`, 'right', px(1) - 10, U - 12, '#d9a62b'); }
  if (rep) meters.forEach((m, i) => { const v = lim(loud(i), 0, 1).toFixed(2); if (v !== m.v) { m.v = v; m.style.transform = `scaleX(${v})`; } });
  eachFrame(); next();
}
const FONT = '500 11.5px "Avenir Next","Helvetica Neue",system-ui,sans-serif', SMALL = FONT.replace('11.5', '9.5');
const OCTAVES = [27.5, 55, 110, 220, 440, 880, 1760, 3520, 7040, 14080];      // the A of every octave
const loud = i => rep ? (20 * Math.log10(rep.players[i].lev + 1e-6) + 60) / 42 : 0;
let film = null, glow = Array.from({ length: 8 }, () => new Float32Array(8)), dim = new Float32Array(8);
const lin = h => [1, 3, 5].map(k => Math.pow(parseInt(h.slice(k, k + 2), 16) / 255, 2.2)), LA = LIGHT.flatMap(x => lin(x[0])), LB = LIGHT.flatMap(x => lin(x[1]));
const ease = a => 1 - Math.pow(1 - a, step);      // the same speed of change however often it is drawn
function light(act) { const up = ease(.4), down = ease(.12);
  const P = [], Q = [], E0 = [], E1 = []; for (let i = 0; i < 8; i++) {
    const p = S.players[i], B = box(i, true), q = rep && rep.players[i], v = glow[i]; dim[i] += ((act(i) ? 1 : 0) - dim[i]) * ease(.15);
    for (let b = 0; b < 8; b++) { const t = q ? lim((10 * Math.log10(q.E[b] + 1e-9) + 56) / 36, 0, 1.1) : 0; v[b] += (t - v[b]) * (t > v[b] ? up : down); }
    P.push(B.c, B.hw * 1.06, B.t, B.b); E0.push(...v.slice(0, 4)); E1.push(...v.slice(4));
    Q.push(dim[i] * (1.15 - .45 * p.width), lim(q ? q.dist : p.distance, 0, 1), lim(p.spray * .42 + (4.5 - p.density) * .16 + (p.body === 'breath' ? .3 : 0), .06, .92), i * 3.7 + 1);
  }
  const oct = Math.log(F1 / F0) / Math.log(2) / SPAN();     // octaves per pixel
  film({ W, H, dpr: Math.min((devicePixelRatio || 1) * SCALE, 3), t: performance.now() / 1000, film: FILM, room: S.macros.room, map: [Math.log2(F0 / 62) + oct * (H - BOT), -oct], P, Q, E0, E1, A: LA, B: LB });
}
function boot() {
  const n = document.createElement('canvas'); n.width = n.height = 320; const c = n.getContext('2d'), d = c.createImageData(320, 320); for (let i = 0; i < d.data.length; i += 4) { const v = Math.random() + Math.random() - 1; d.data[i] = d.data[i + 1] = d.data[i + 2] = v > 0 ? 235 : 0; d.data[i + 3] = Math.abs(v) * 10; } c.putImageData(d, 0, 0); const noise = `url(${n.toDataURL()})`; $('#paper').style.backgroundImage = noise; document.documentElement.style.setProperty('--grain', 'linear-gradient(#08080866,#08080866),' + noise);      // the same grain, softened: on the darker ground it would stand out
  try { film = makeFilm($('#light')); } catch (e) { console.warn('Film view unavailable:', e.message); }
  buildKeys(); netMouse(); fit(); buildAll(); requestAnimationFrame(frame);
}
let tagPos = [];
const area = i => { const p = S.players[i]; return (13 + p.width * 300) * Math.log(Math.max(1.05, p.lp / p.hp)); };
function hit(x, y) {
  const t = tagPos.find(t => Math.hypot(t.x - x, t.y - y) < 11); if (t) return { i: t.i, m: 'move' };
  const inside = i => { const b = box(i, true); return x > b.l - 6 && x < b.r + 6 && y > b.t - 6 && y < b.b + 6; };
  const i = inside(sel) ? sel : [...S.players.keys()].filter(inside).sort((a, b) => area(a) - area(b))[0]; if (i == null) return null;
  const b = box(i, true); return { i, m: Math.abs(y - b.t) < 7 ? 'top' : Math.abs(y - b.b) < 7 ? 'bottom' : Math.abs(x - b.l) < 7 || Math.abs(x - b.r) < 7 ? 'side' : 'move' };
}
const pos = e => { const r = cv.getBoundingClientRect(); return [(e.clientX - r.left) / SCALE, (e.clientY - r.top) / SCALE]; };
cv.onpointerdown = e => { const [x, y] = pos(e), h = hit(x, y); if (!h) return; select(h.i); cv.setPointerCapture(e.pointerId); const p = S.players[h.i], s = copy(p), f0 = yf(y);
  cv.onpointermove = m => { const [X, Y] = pos(m), k = yf(Y) / f0;
    if (h.m === 'move') { p.pan = lim(s.pan + xp(X) - xp(x), -1, 1); const kk = lim(k, Math.max(20 / s.hp, 60 / s.lp), Math.min(8000 / s.hp, 18000 / s.lp)); p.hp = s.hp * kk; p.lp = s.lp * kk; }
    else if (h.m === 'top') p.lp = lim(s.lp * k, Math.max(60, p.hp * 1.1), 18000); else if (h.m === 'bottom') p.hp = lim(s.hp * k, 20, Math.min(8000, p.lp / 1.1)); else p.width = lim((Math.abs(X - box(h.i, true).c) - 13) / ((W - PX) * .3), 0, 1);
    painters.forEach(f => f()); changed(); };
  cv.onpointerup = cv.onpointercancel = () => { cv.onpointermove = hover; }; };
const hover = e => { const h = hit(...pos(e)); hov = h ? h.i : -1; cv.style.cursor = !h ? 'default' : { move: 'grab', side: 'ew-resize', top: 'ns-resize', bottom: 'ns-resize' }[h.m]; };
cv.onpointermove = hover;

// ---------- support menu ----------
const links = $('#links'), showLinks = on => { links.hidden = !on; $('#support').setAttribute('aria-expanded', on); };
$('#support').onclick = e => { showLinks(links.hidden); if (!links.hidden && !e.detail) links.querySelector('a').focus(); };      // opened with the keyboard: go to the first entry
links.onclick = () => showLinks(false);
addEventListener('pointerdown', e => { if (!e.target.closest || !e.target.closest('.more')) showLinks(false); }, true); addEventListener('blur', () => showLinks(false));
$('.more').onkeydown = e => { if (links.hidden) return; const a = [...links.children], i = a.indexOf(document.activeElement), d = { ArrowDown: 1, ArrowUp: -1 }[e.key];
  if (d) { e.preventDefault(); a[(Math.max(i, d < 0 ? 0 : -1) + d + a.length) % a.length].focus(); } else if (e.key === 'Escape') { showLinks(false); $('#support').focus(); } };
