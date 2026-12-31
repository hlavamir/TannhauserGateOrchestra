// The Tonnetz: a map of all notes in which neighbours sound well together. To the right it goes up in fifths (7 semitones), up right in major thirds (4), down right in
// minor thirds (3). A triangle standing on its side is a major chord, one standing on its tip a minor chord. Every note comes back again and again, always three steps
// or more away. A point is [a, b]: a fifths to the right, b major thirds up right.
const netNote = (a, b) => (((7 * a + 4 * b) % 12) + 12) % 12, netXY = (a, b) => [a + b / 2, -b * Math.sqrt(.75)], netFar = (p, q) => { const a = p[0] - q[0], b = p[1] - q[1]; return a * a + a * b + b * b; };      // squared distance
function netAround(x, y, far) {      // all points near a place
  const o = [], m = -y / Math.sqrt(.75); for (let b = Math.ceil(m - far * 1.2); b <= m + far * 1.2; b++) for (let a = Math.ceil(x - b / 2 - far); a <= x - b / 2 + far; a++) { const [u, v] = netXY(a, b); if (Math.hypot(u - x, v - y) <= far) o.push([a, b]); }
  return o;
}
const netMid = P => { const q = P.map(p => netXY(...p)); return [0, 1].map(k => q.reduce((s, p) => s + p[k], 0) / q.length); };
// Where to show these notes (0 to 11): the closest group they can form, and of all places where that group appears the one nearest to where the camera looks.
function netPlace(notes, x, y) {
  const near = netAround(x, y, 9).map(p => ({ p, n: netNote(...p) })); let best = null;
  for (const s of near) {
    if (!notes.includes(s.n) || Math.hypot(netXY(...s.p)[0] - x, netXY(...s.p)[1] - y) > 5.5) continue;
    const P = [s.p], left = new Set(notes); left.delete(s.n); let spread = 0;
    while (left.size) { let c = null; for (const q of near) if (left.has(q.n)) { let one = 1e9, all = 0; for (const p of P) { const f = netFar(p, q.p); one = Math.min(one, f); all += f; } const cost = one * 1000 + all; if (!c || cost < c.cost) c = { cost, all, q }; } P.push(c.q.p); left.delete(c.q.n); spread += c.all; }
    const m = netMid(P), way = Math.hypot(m[0] - x, m[1] - y), cost = spread * 100 + way + (way > 2.6 ? 1e6 : 0); if (!best || cost < best.cost - 1e-9) best = { cost, P };
  }
  return best ? best.P : [];
}
// What lies at a place: one point, the two ends of a line, or the three corners of a triangle, its root first.
function netHit(x, y) {
  const v = -y / Math.sqrt(.75), b = Math.floor(v), u = x - v / 2, a = Math.floor(u), p = u - a, q = v - b;
  const T = p + q < 1 ? [[a, b], [a + 1, b], [a, b + 1]] : [[a, b + 1], [a + 1, b + 1], [a + 1, b]], w = p + q < 1 ? [1 - p - q, p, q] : [1 - p, p + q - 1, 1 - q];      // how close each corner is, 0 to 1
  const dot = T.find(c => { const [m, n] = netXY(...c); return Math.hypot(m - x, n - y) < .24; }); if (dot) return [dot];
  const low = w.indexOf(Math.min(...w)); return w[low] < .12 ? T.filter((_, i) => i !== low) : T;
}
// The keys for some clicked points. Notes that sound already stay where they are and new ones come in close by, so a step on the map moves as few voices as possible.
// A whole chord also gets its root in the bass, for the players that follow the lowest note.
function netVoice(points, now) {
  const n = points.map(p => netNote(...p)), high = now.filter(k => k >= 50 && k <= 76), stay = high.filter(k => n.includes(k % 12)), gone = high.filter(k => !stay.includes(k)), from = gone.length ? gone : high.length ? high : [60], mid = lim(from.reduce((s, k) => s + k, 0) / from.length, 56, 68);
  const o = [...stay]; for (const x of n) if (!o.some(k => k % 12 === x)) { let k = 48 + x; while (mid - k > 6) k += 12; o.push(k); } if (n.length === 3) o.push(36 + n[0]);
  return [...new Set(o)].sort((a, b) => a - b);
}
// Which notes go when a point, line or triangle is taken away from what is lit. Triangles beside it stay whole: they keep the corners they share with it.
// In the middle of a row every corner is needed. Then only one goes, the one that breaks the fewest others.
function netDrop(points, lit) {
  const ours = points.map(p => netNote(...p)), on = new Set(lit.map(p => p.join())), beside = [];
  for (const [a, b] of lit) for (const T of [[[a, b], [a + 1, b], [a, b + 1]], [[a, b], [a + 1, b], [a + 1, b - 1]]]) if (T.every(p => on.has(p.join()))) { const n = T.map(p => netNote(...p)); if (!ours.every(x => n.includes(x))) beside.push(n); }
  const need = ours.map(x => beside.filter(n => n.includes(x)).length), least = Math.min(...need); return least ? [ours[need.lastIndexOf(least)]] : ours.filter((_, i) => !need[i]);
}
// The view: the camera glides after the chord like something on a soft spring. It is drawn only while something changes.
const net = { x: .5, y: -.29, zoom: 1, vx: 0, vy: 0, vz: 0, to: [.5, -.29, 1], lit: new Map(), names: ROOTS[0], sharp: false, notes: [], root: -1, stale: true, size: 0, pick: null, keys: [], mouse: null, over: [], raf: 0, last: 0 };
const SHARPS = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'], NET = 68, LAZY = 3.4;      // NET: length of a side in layout pixels, LAZY: how fast the camera follows
function netChord(notes, chord) {
  const n = [...new Set(notes.map(x => x % 12))]; net.stale = true; for (const l of net.lit.values()) l.to = 0; net.notes = n; netWake(); const same = net.pick && net.pick.length === n.length && net.pick.every(p => n.includes(netNote(...p))); if (!same) net.pick = null; if (!n.length) return;
  const P = same ? net.pick : netPlace(n, net.to[0], net.to[1]), m = netMid(P), far = Math.max(...P.map(p => Math.hypot(netXY(...p)[0] - m[0], netXY(...p)[1] - m[1]))); net.to = [...m, Math.min(1, 1.72 / Math.max(far, .1))];
  for (const p of P) { const k = p.join(), l = net.lit.get(k) || { v: 0 }; l.to = 1; net.lit.set(k, l); }
  net.root = chord.root ?? -1; if (chord.root != null) { net.sharp = chord.of.includes('♯'); net.names = (net.sharp ? SHARPS : ROOTS[0]).slice(); for (const x of n) net.names[x] = spell(chord.of, (x - chord.root + 12) % 12); }
}
// A loop of its own, as fast as the screen, but only while something moves
function netWake() { net.stale = true; if (!net.raf) { net.last = 0; net.raf = requestAnimationFrame(netLoop); } }
function netLoop() { const now = performance.now(), step = net.last ? Math.min(8, (now - net.last) * .06) : 1; net.last = now; net.raf = 0; netDraw($('#net'), Math.min(4, (devicePixelRatio || 1) * SCALE), step); if (net.stale) net.raf = requestAnimationFrame(netLoop); }
function netDraw(k, sharp, step) {      // canvas, canvas pixels per layout pixel, time since the last picture in sixtieths of a second
  const S = k.clientWidth, px = Math.round(S * sharp); if (!px) return; if (px !== net.size) { net.size = k.width = k.height = px; net.stale = true; }
  if (!net.stale) return;
  const dt = step / 60, e = Math.exp(-LAZY * dt); let busy = false;
  for (const [p, v, i] of [['x', 'vx', 0], ['y', 'vy', 1], ['zoom', 'vz', 2]]) { const d = net[p] - net.to[i], t = (net[v] + LAZY * d) * dt; net[p] = net.to[i] + (d + t) * e; net[v] = (net[v] - LAZY * t) * e; if (Math.abs(d) + Math.abs(net[v]) > .002) busy = true; else { net[p] = net.to[i]; net[v] = 0; } }
  for (const [key, l] of net.lit) { l.v += (l.to - l.v) * (1 - Math.pow(l.to ? .72 : .9, step)); if (Math.abs(l.to - l.v) > .01) busy = true; else { l.v = l.to; if (!l.to) net.lit.delete(key); } }
  net.stale = busy; net.over = net.mouse ? netAt(net.mouse, S) : [];
  const g = k.getContext('2d'), z = NET * net.zoom, at = (a, b) => { const [x, y] = netXY(a, b); return [S / 2 + (x - net.x) * z, S / 2 + (y - net.y) * z]; }, on = (a, b) => net.lit.get(a + ',' + b)?.v || 0;
  g.setTransform(sharp, 0, 0, sharp, 0, 0); g.globalCompositeOperation = 'source-over'; g.clearRect(0, 0, S, S); g.textAlign = 'center'; g.textBaseline = 'middle'; g.lineJoin = 'round';
  const P = netAround(net.x, net.y, S / 2 / z * 1.42 + 1.2), path = (...q) => { g.beginPath(); q.forEach((p, i) => g[i ? 'lineTo' : 'moveTo'](...at(...p))); };
  const major = (a, b) => [[a, b], [a + 1, b], [a, b + 1]], minor = (a, b) => [[a, b], [a + 1, b], [a + 1, b - 1]], full = T => Math.min(...T.map(p => on(...p)));
  g.globalCompositeOperation = 'lighter';
  for (const [a, b] of P) for (const T of [major(a, b), minor(a, b)]) { const v = full(T); if (v < .01) continue; const q = T.map(p => at(...p)), x = (q[0][0] + q[1][0] + q[2][0]) / 3, y = (q[0][1] + q[1][1] + q[2][1]) / 3;
    const h = g.createRadialGradient(x, y, 0, x, y, z * 1.25); h.addColorStop(0, `rgba(255,122,26,${.3 * v})`); h.addColorStop(.45, `rgba(255,96,20,${.11 * v})`); h.addColorStop(1, 'rgba(255,80,20,0)'); g.fillStyle = h; g.fillRect(x - z * 1.25, y - z * 1.25, z * 2.5, z * 2.5);
    path(...T); g.closePath(); g.fillStyle = `rgba(217,166,43,${.42 * v})`; g.fill(); }
  g.globalCompositeOperation = 'source-over';
  for (const [a, b] of P) for (const q of [[a + 1, b], [a, b + 1], [a + 1, b - 1]]) { const v = Math.min(on(a, b), on(...q)), [x, y] = at(a, b), [u, w] = at(...q), c = 13 / NET, dx = (u - x) * c, dy = (w - y) * c; g.lineWidth = 1 + .6 * v; g.beginPath(); g.moveTo(x + dx, y + dy); g.lineTo(u - dx, w - dy); g.strokeStyle = 'rgba(230,223,206,.15)'; g.stroke(); if (v > .01) { g.strokeStyle = `rgba(240,190,80,${.9 * v})`; g.stroke(); } }
  if (net.over.length > 1) { path(...net.over); if (net.over.length > 2) { g.closePath(); g.fillStyle = 'rgba(230,223,206,.09)'; g.fill(); } g.strokeStyle = 'rgba(230,223,206,.5)'; g.lineWidth = 1.2; g.stroke(); }      // what a click would play
  // the chords one step away: they share two notes with the one that is played
  g.font = FONT.replace('11.5', (10 * net.zoom).toFixed(1));
  for (const [a, b] of P) {
    const up = major(a, b), down = minor(a, b), say = (T, near, name) => { const v = Math.max(...near.map(full)) * (1 - full(T)); if (v < .02) return; const q = T.map(p => at(...p)); g.fillStyle = `rgba(230,223,206,${.62 * v})`; g.fillText(name, (q[0][0] + q[1][0] + q[2][0]) / 3, (q[0][1] + q[1][1] + q[2][1]) / 3 + .5); };
    say(up, [down, minor(a - 1, b + 1), minor(a, b + 1)], (net.sharp ? SHARPS : ROOTS[0])[netNote(a, b)]); say(down, [up, major(a, b - 1), major(a + 1, b - 1)], (net.sharp ? SHARPS : ROOTS[1])[netNote(a, b)] + 'm');
  }
  g.font = FONT.replace('11.5', (12.5 * net.zoom).toFixed(1)); const r = 12.5 * net.zoom;
  for (const [a, b] of P) { const v = on(a, b), n = netNote(a, b), [x, y] = at(a, b), disc = (c, R) => { g.fillStyle = c; g.beginPath(); g.arc(x, y, R, 0, 7); g.fill(); };
    if (v > .01) { disc(`rgba(217,166,43,${v})`, r); if (n === net.root) { g.strokeStyle = `rgba(240,200,110,${.9 * v})`; g.lineWidth = 1.2; g.beginPath(); g.arc(x, y, r + 3.5, 0, 7); g.stroke(); } }
    if (net.over.some(p => p[0] === a && p[1] === b)) { disc(v > .5 ? '#f0be50' : '#24221f', r); g.strokeStyle = 'rgba(230,223,206,.7)'; g.lineWidth = 1; g.beginPath(); g.arc(x, y, r, 0, 7); g.stroke(); }
    g.fillStyle = v > .5 ? '#17130a' : `rgba(230,223,206,${net.notes.includes(n) ? .85 : .5})`; g.fillText(net.names[n], x, y + .5); }
  g.globalCompositeOperation = 'destination-in'; { const f = g.createRadialGradient(S / 2, S / 2, S * .32, S / 2, S / 2, S * .62); f.addColorStop(0, '#000'); f.addColorStop(1, '#0000'); g.fillStyle = f; g.fillRect(0, 0, S, S); }      // the map goes on beyond the window
}
// ---------- a second keyboard: click plays, Shift-click adds or takes away, a click on what was clicked before stops it ----------
const netAt = ([x, y], S) => netHit((x - S / 2) / NET / net.zoom + net.x, (y - S / 2) / NET / net.zoom + net.y);
function netPlay(points, add) {
  const now = net.pick ? net.keys : chordNow, lit = [...net.lit].filter(([, l]) => l.to).map(([k]) => k.split(',').map(Number)), has = n => net.notes.includes(n), fresh = points.filter(p => !has(netNote(...p)));
  let keys, pick;
  if (add && net.notes.length) {
    if (fresh.length) { pick = [...lit, ...fresh]; const mid = now.filter(k => k >= 48); keys = [...now, ...netVoice(fresh, mid.length ? [lim(Math.round(mid.reduce((s, k) => s + k, 0) / mid.length), 50, 76)] : []).filter(k => k >= 48 && fresh.some(p => netNote(...p) === k % 12))]; }
    else { const gone = netDrop(points, lit); pick = lit.filter(p => !gone.includes(netNote(...p))); keys = now.filter(k => !gone.includes(k % 12)); }
  } else if (net.pick && !fresh.length && net.notes.length === points.length) { pick = []; keys = []; }
  else { pick = points; keys = netVoice(points, now); }
  net.pick = pick.length ? pick : null; net.keys = [...new Set(keys)].sort((a, b) => a - b); clearTimeout(chordT); netChord(net.keys, readChord(net.keys)); holdKeys(net.keys);
}
function netMouse() {
  const k = $('#net'), pos = e => { const r = k.getBoundingClientRect(); return [(e.clientX - r.left) / SCALE, (e.clientY - r.top) / SCALE]; }, move = e => { const was = net.over.join(';'); net.mouse = pos(e); if (netAt(net.mouse, k.clientWidth).join(';') !== was) netWake(); };
  k.onpointermove = move; k.onpointerleave = () => { net.mouse = null; netWake(); }; k.onpointerdown = e => { if (e.button) return; move(e); netPlay(netAt(net.mouse, k.clientWidth), e.shiftKey); };
}
