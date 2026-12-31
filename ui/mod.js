// Modulation: the LFO page, the sources under the keys (L1 to L4 and M, the wheel), and the two places every knob has for them.
// Plugin only. The shapes are the ones in src/mod.h, number for number: tests/lfo.sh compares them.
const LSHAPE = { sine: 'Sine', tri: 'Triangle', square: 'Square', down: 'Saw down', up: 'Saw up', noise: 'Noise', random: 'Random' };
const chance = (i, k) => { let x = Math.imul(i | 0, 374761393) + Math.imul(k + 1, 668265263) >>> 0; x = Math.imul(x ^ x >>> 13, 1274126177) >>> 0; x = (x ^ x >>> 16) >>> 0; return x / 2147483647.5 - 1; };
const perlin = (x, k) => { const f = Math.floor(x), t = x - f, a = chance(f, k) * t, b = chance(f + 1, k) * (t - 1); return a + (b - a) * t * t * t * (t * (t * 6 - 15) + 10); };
const lfoAt = (shape, x, k) => { const p = x - Math.floor(x); return shape === 'sine' ? Math.sin(p * 2 * Math.PI) : shape === 'tri' ? p < .25 ? 4 * p : p < .75 ? 2 - 4 * p : 4 * p - 4 : shape === 'square' ? p < .5 ? 1 : -1 : shape === 'down' ? 1 - 2 * p : shape === 'up' ? 2 * p - 1
  : shape === 'noise' ? Math.tanh(2.6 * (perlin(x, k) + perlin(x + .5, k + 8))) : chance(Math.floor(x), k); };
//@end of shapes
const SRC = [['L1', '#d6e8a0'], ['L2', '#9ad05c'], ['L3', '#4fb36f'], ['L4', '#2f9c8c'], ['M', '#d9a62b']], WHEEL = 4;
const MODIX = new Map(window.FO.params.flatMap(([g, k, can], i) => can ? [[g + '.' + k, i]] : []));      // which knobs can be moved, and their number
let MOD = new Map(), chosen = null, srcNowV = [0, 0, 0, 0, 0], turnsNow = [0, 0, 0, 0]; const places = new Map();      // MOD: knob -> [first, second], each { src, amt } or null. places: the knobs on the page
const bothWays = src => src !== WHEEL && S.macros[`l${src + 1}Both`] > .5, amount = (src, a) => (bothWays(src) ? '±' : a < 0 ? '−' : '+') + Math.round(Math.abs(a) * 100) + '%';

// ---------- the places at a knob ----------
attach = (w, o, g, d) => {
  const ix = MODIX.get(g + '.' + d[0]); if (ix == null) return;
  const c = el('span', 'kc'), box = el('span', 'slots'), K = { ix, w, o, box, size: parseInt(o.k.style.width), seen: '' }; o.k.replaceWith(c); c.append(o.k); K.c = c;
  if (w.classList.contains('kn')) { const t = el('span', 'kt'); o.out.replaceWith(t); t.append(o.out, box); } else w.append(box);
  w.dataset.mod = ix; places.set(ix, K); showSlots(K);
};
function showSlots(K) {
  const m = MOD.get(K.ix); K.box.innerHTML = ''; K.seen = ''; K.w.classList.toggle('has', !!m);
  for (let p = 0; p < 2; p++) {
    const s = m && m[p], b = el('button', 'sl' + (s ? '' : ' free'), s ? SRC[s.src][0] : ''); b.dataset.place = p; if (!s) { b.tabIndex = -1; b.disabled = false; b.setAttribute('aria-label', 'Free place for modulation'); K.box.append(b); continue; }
    b.style.setProperty('--c', SRC[s.src][1]); if (chosen && chosen.ix === K.ix && chosen.place === p) b.classList.add('sel');
    b.setAttribute('aria-label', `${sourceName(s.src)}, ${amount(s.src, s.amt)}`); b.title = `${sourceName(s.src)} moves this by ${amount(s.src, s.amt)}. Drag it up or down with the right mouse button to change that. Drag it with the left one to another knob, or anywhere else to remove it, or press Delete. Double-click to reset`;
    b.onpointerdown = e => grabSlot(e, K.ix, p, b); b.onfocus = () => { if (b.matches(':focus-visible')) choose(K.ix, p); }; b.ondblclick = () => { setSlot(K.ix, p, { src: s.src, amt: .25 }); }; K.box.append(b);
  }
  if (!m && K.ring) { K.ring.remove(); K.ring = null; }
}
const sourceName = src => src === WHEEL ? 'The modulation wheel' : 'LFO ' + (src + 1), shown = ix => { const K = places.get(ix); return K && K.w.isConnected ? K : null; }, repaint = ix => { const K = shown(ix); if (K) showSlots(K); };
function choose(ix, place) { const was = chosen; chosen = ix == null ? null : { ix, place }; for (const c of [was, chosen]) if (c) { const K = shown(c.ix); if (K) [...K.box.children].forEach((b, p) => b.classList.toggle('sel', !!chosen && chosen.ix === c.ix && chosen.place === p && !b.classList.contains('free'))); } }
const send = (ix, p) => { const s = (MOD.get(ix) || [])[p]; return [ix, p, s ? s.src : -1, s ? s.amt : 0]; };
function setSlot(ix, place, s) {
  const m = MOD.get(ix) || [null, null]; m[place] = s; if (!m[0]) { m[0] = m[1]; m[1] = null; }      // the second one moves up
  if (m[0]) MOD.set(ix, m); else MOD.delete(ix); post({ mod: [...send(ix, 0), ...send(ix, 1)] }); repaint(ix);
}
function showMods(list) { MOD = new Map(); for (let i = 0; i + 3 < list.length; i += 4) { const m = MOD.get(list[i]) || [null, null]; m[list[i + 1]] = { src: list[i + 2], amt: list[i + 3] }; MOD.set(list[i], m); } for (const m of MOD.values()) if (!m[0]) { m[0] = m[1]; m[1] = null; } choose(null); for (const K of places.values()) if (K.w.isConnected) showSlots(K); }
// A setup brings its own values for the players and most of the main knobs. What moved them goes with the old ones.
forget = all => { const main = MAC.map(d => d[0]).filter(k => k !== 'volume' && k !== 'mix'); for (const ix of [...MOD.keys()]) { const [g, k] = window.FO.params[ix]; if (g >= 0 || all && main.includes(k)) MOD.delete(ix); } chosen = null; post({ mod: [...MOD.keys()].flatMap(ix => [...send(ix, 0), ...send(ix, 1)]), all: 1 }); };

// ---------- dragging: a source onto a knob, or an assigned one away from it ----------
let ghost = null, target = null;
function carry(e, src, away) {      // follows the mouse, and lights up the knob under it
  if (!ghost) { ghost = el('div', 'ghost', SRC[src][0]); ghost.style.setProperty('--c', SRC[src][1]); document.body.append(ghost); document.body.classList.add('arm'); choose(null); }
  ghost.style.transform = `translate(${e.clientX + 9 * SCALE}px,${e.clientY + 7 * SCALE}px) scale(${SCALE})`;
  const at = document.elementFromPoint(e.clientX, e.clientY), w = at && at.closest('[data-mod]'); if (w !== target) { if (target) target.classList.remove('over'); target = w; if (w) w.classList.add('over'); }
  ghost.classList.toggle('away', !!away && !w); const b = at && at.closest('.sl'); return w ? { ix: +w.dataset.mod, place: b && w.contains(b) ? +b.dataset.place : -1 } : null;
}
function letGo() { if (ghost) ghost.remove(); if (target) target.classList.remove('over'); ghost = target = null; document.body.classList.remove('arm'); }
function drop(to, src, amt) {      // true: it is there now
  const m = MOD.get(to.ix) || [null, null], same = m.findIndex(s => s && s.src === src); if (same >= 0) { choose(to.ix, same); flash(`${sourceName(src)} is on this knob already. Right-drag its label.`); return false; }
  const free = m.findIndex(s => !s), place = to.place >= 0 && m[to.place] ? to.place : free; if (place < 0) { flash('Both places are taken. Drop it on one to replace it.'); return false; }
  const K = shown(to.ix); if (amt == null) amt = !bothWays(src) && K && K.o.at() > .75 ? -.25 : .25; setSlot(to.ix, place, { src, amt }); choose(to.ix, place); return true;
}
function chip(src) {
  const b = el('button', 'chip', SRC[src][0]); b.style.setProperty('--c', SRC[src][1]); b.title = src === WHEEL ? 'The modulation wheel of your keyboard. Drag it onto a knob' : `LFO ${src + 1}. Drag it onto a knob. A click shows its settings`; b.setAttribute('aria-label', sourceName(src));
  b.onpointerdown = e => { if (e.button) return; const x = e.clientX, y = e.clientY; let to = null, moving = false; b.setPointerCapture(e.pointerId);
    b.onpointermove = m => { if (!moving && Math.hypot(m.clientX - x, m.clientY - y) < 5) return; moving = true; to = carry(m, src); };
    b.onpointerup = b.onpointercancel = u => { b.onpointermove = b.onpointerup = b.onpointercancel = null; const ok = moving && ghost && u.type === 'pointerup'; letGo(); if (ok) { if (to) drop(to, src); } else if (!moving && src !== WHEEL) { tab = 'LFOs'; buildTabs(); buildRows(); } }; };
  return b;
}
// Dragged with the left button it goes to another knob or away, with the right one (or Control held) it sets how far it moves this one
function grabSlot(e, ix, place, b) {
  const range = e.button === 2 || !e.button && e.ctrlKey; if (e.button && !range) return; if (document.activeElement) document.activeElement.blur();
  choose(ix, place); const s = MOD.get(ix)[place], first = s.amt, x = e.clientX, y0 = e.clientY, K = shown(ix); let y = y0, to = null, moving = false; b.setPointerCapture(e.pointerId); const over = new AbortController(), on = (k, f) => addEventListener(k, f, { signal: over.signal }); if (range) document.body.classList.add('range');
  on('pointermove', m => {
    if (!range) { if (moving || Math.hypot(m.clientX - x, m.clientY - y0) >= 5) { moving = true; to = carry(m, s.src, true); } return; }
    s.amt = lim(s.amt + (y - m.clientY) / (m.altKey ? 700 : 170), -1, 1); y = m.clientY; K.o.out.textContent = amount(s.src, s.amt); K.o.out.style.color = SRC[s.src][1]; post({ mod: send(ix, place) });
  });
  const end = u => { over.abort(); document.body.classList.remove('range'); const real = u.type === 'pointerup' && ghost; letGo();
    if (range) { K.o.out.style.color = ''; K.o.draw(); if (s.amt !== first) repaint(ix); } else if (real && !to) free(ix, place); else if (real && to.ix !== ix && drop(to, s.src, first)) { const c = chosen; free(ix, place); choose(c.ix, c.place); } }; on('pointerup', end); on('pointercancel', end);
}
function free(ix, place) { choose(null); setSlot(ix, place, null); }
addEventListener('pointerdown', e => { if (chosen && !(e.target.closest && e.target.closest('.sl'))) choose(null); }, true);
addEventListener('keydown', e => {
  if (e.key === 'Escape') { if (ghost) letGo(); else choose(null); return; }
  if (!chosen || /SELECT|INPUT/.test(e.target.tagName)) return; const { ix, place } = chosen, s = (MOD.get(ix) || [])[place]; if (!s) return;
  if (e.key === 'Delete' || e.key === 'Backspace') { e.preventDefault(); free(ix, place); return; }
  const d = { ArrowUp: .02, ArrowRight: .02, ArrowDown: -.02, ArrowLeft: -.02, PageUp: .1, PageDown: -.1 }[e.key]; if (d && !(e.target.classList && e.target.classList.contains('k'))) { e.preventDefault(); s.amt = lim(s.amt + d, -1, 1); setSlot(ix, place, s); if (e.target.closest && e.target.closest('.sl')) shown(ix).box.children[place].focus(); }
});

addEventListener('pointerup', () => setTimeout(() => { if (ghost) letGo(); }));      // the page was rebuilt under a drag: nothing may stay hanging at the mouse

// ---------- the rings: the first from where the knob stands, the second from where the first one is right now ----------
function drawRing(K, m) {
  const n = K.o.at(), v = m.map(s => s ? s.amt * srcNowV[s.src] : 0), key = [n, ...v, ...m.map(s => s ? s.src + ' ' + s.amt + bothWays(s.src) : '')].map(x => typeof x === 'number' ? x.toFixed(3) : x).join() + SHARP; if (key === K.seen) return; K.seen = key;
  const big = K.size > 40, pad = big ? 11 : 7, full = K.size + pad * 2, R0 = K.size / 2 - 1.5, near = big ? 3.4 : 2.6, gap = big ? 3.9 : 2.9, A = .75 * Math.PI, W = 1.5 * Math.PI, c = full / 2, a = x => A + W * lim(x, 0, 1);
  if (!K.ring) { K.ring = el('canvas', 'ring'); K.ring.style.cssText = `left:${-pad}px;top:${-pad}px;width:${full}px;height:${full}px`; K.c.append(K.ring); } if (K.ring.width !== full * SHARP) K.ring.width = K.ring.height = full * SHARP;
  const g = K.ring.getContext('2d'); g.setTransform(SHARP, 0, 0, SHARP, 0, 0); g.clearRect(0, 0, full, full); let from = n;
  m.forEach((s, p) => { if (!s) return; const R = R0 + near + gap * p, lo = bothWays(s.src) ? from - Math.abs(s.amt) : Math.min(from, from + s.amt), hi = bothWays(s.src) ? from + Math.abs(s.amt) : Math.max(from, from + s.amt), to = from + v[p], arc = (x, y) => { g.beginPath(); g.arc(c, c, R, a(x), a(y) + .001); g.stroke(); };
    g.lineWidth = big ? 3 : 2.2; g.strokeStyle = '#e6dfce1a'; arc(0, 1); g.strokeStyle = SRC[s.src][1]; g.globalAlpha = .3; arc(lo, hi); g.globalAlpha = 1; arc(Math.min(from, to), Math.max(from, to)); from = lim(to, 0, 1); });
}
const chips = SRC.map((_, i) => chip(i)); $('#chips').append(...chips); let views = [];
eachFrame = () => {
  for (const [ix, K] of places) { if (!K.w.isConnected) { places.delete(ix); continue; } const m = MOD.get(ix); if (m) drawRing(K, m); }
  if (tab === 'LFOs') views.forEach(f => f());
};

// ---------- the LFO page ----------
const LSPEED = k => [[`l${k}Rate`, 'Speed', .01, 20, SOUND[`l${k}Rate`], rate, 1], [`l${k}Beat`, 'Speed', 0, 11, SOUND[`l${k}Beat`], v => BEAT[v], 0, 1]];
const EDGE = .08;      // the shape goes on past both ends of the turn, for this part of the width, and fades
EXTRA.LFOs = R => {
  const M = S.macros, page = el('div', 'lfos'); views = []; R.append(page);
  for (let i = 0; i < 4; i++) {
    const k = i + 1, key = x => `l${k}${x}`, box = el('div', 'lfo'), head = el('header'), c = chip(i), s = el('select'), well = el('div', 'well'), cv = el('canvas', 'wv'), dot = el('i', 'now'), sync = el('button', 'sync'), both = el('button', 'sync');
    for (const x in LSHAPE) s.append(new Option(LSHAPE[x], x)); s.value = M[key('Shape')]; s.setAttribute('aria-label', `LFO ${k} shape`); s.onchange = () => { M[key('Shape')] = s.value; changed(); };
    const flip = (b, x, on, off, title) => { const f = () => { b.textContent = M[key(x)] > .5 ? on : off; b.setAttribute('aria-pressed', M[key(x)] > .5); }; b.title = title; b.onclick = () => { M[key(x)] = M[key(x)] > .5 ? 0 : 1; f(); speed(); for (const [ix, m] of MOD) if (m.some(q => q && q.src === i)) repaint(ix); changed(); }; f(); };
    const knobs = LSPEED(k).map(d => { const o = knob(d, () => M[d[0]], v => { M[d[0]] = v; }, '', 48, () => d[4]), w = el('div', 'mk'); o.k.setAttribute('aria-label', `LFO ${k} speed`); w.title = 'How long one turn takes. Noise and Random take a new direction or value every turn. Double-click to reset.'; painters.push(o.draw); w.append(o.k, el('b', '', d[1]), o.out); attach(w, o, -1, d); return w; }), speed = () => knobs.forEach((w, j) => { w.hidden = j !== +(M[key('Sync')] > .5); });
    flip(sync, 'Sync', 'Synced', 'Free', 'Synced: note lengths, locked to the position in your song. Free: seconds, on its own'); flip(both, 'Both', 'Bipolar', 'Unipolar', 'Bipolar: moves a knob in both directions from where it stands. Unipolar: only in one'); speed();
    head.append(c, s, sync, both); well.append(cv, dot); box.append(head, well, ...knobs); page.append(box); let seen = '', w = 0, h = 0;
    views.push(() => { if (!w) { w = cv.clientWidth; h = cv.clientHeight; } const shape = M[key('Shape')], two = bothWays(i), long = shape === 'noise' || shape === 'random' ? 8 : 1, x = turnsNow[i], start = long > 1 ? Math.floor(x / 8) * 8 : 0, y = v => 14 + (h - 28) * (1 - (v + 1) / 2), side = w * EDGE, wide = w - 2 * side, now = [shape, two, start, SHARP].join();
      if (now !== seen) { seen = now; cv.width = w * SHARP; cv.height = h * SHARP; const g = cv.getContext('2d'); g.scale(SHARP, SHARP); const base = y(two ? 0 : -1), line = () => { g.beginPath(); for (let q = 0; q <= w * 2; q++) g[q ? 'lineTo' : 'moveTo'](q / 2, y(lfoAt(shape, start + (q / 2 - side) / wide * long, i))); };
        line(); g.lineTo(w, base); g.lineTo(0, base); g.closePath(); g.globalAlpha = .13; g.fillStyle = SRC[i][1]; g.fill(); g.globalAlpha = 1; g.lineWidth = 1; g.strokeStyle = '#e6dfce2e'; g.beginPath(); g.moveTo(0, snap(base)); g.lineTo(w, snap(base)); g.stroke(); line(); g.lineWidth = 2; g.lineJoin = 'round'; g.strokeStyle = SRC[i][1]; g.stroke();
        const f = g.createLinearGradient(0, 0, w, 0); for (const [at, v] of [[0, 0], [EDGE - 1.5 / w, .4], [EDGE - 1.5 / w, 1], [1 - EDGE + 1.5 / w, 1], [1 - EDGE + 1.5 / w, .4], [1, 0]]) f.addColorStop(at, `rgba(0,0,0,${v})`); g.globalCompositeOperation = 'destination-in'; g.fillStyle = f; g.fillRect(0, 0, w, h); }
      dot.style.transform = `translate(${(side + (x - start) / long % 1 * wide).toFixed(1)}px,${y(lfoAt(shape, x, i)).toFixed(1)}px)`; });
  }
};
EXTRA.LFOs.last = true;
