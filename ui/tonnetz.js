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
// The view: the camera glides after the chord like something on a soft spring. It is drawn only while something changes.
const net = { x: .5, y: -.29, zoom: 1, vx: 0, vy: 0, vz: 0, to: [.5, -.29, 1], lit: new Map(), names: ROOTS[0], sharp: false, notes: [], root: -1, stale: true, size: 0 };
const SHARPS = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'], NET = 68, LAZY = 3.4;      // NET: length of a side in layout pixels, LAZY: how fast the camera follows
function netChord(notes, chord) {
  const n = [...new Set(notes.map(x => x % 12))]; net.stale = true; for (const l of net.lit.values()) l.to = 0; net.notes = n; if (!n.length) return;
  const P = netPlace(n, net.to[0], net.to[1]), m = netMid(P), far = Math.max(...P.map(p => Math.hypot(netXY(...p)[0] - m[0], netXY(...p)[1] - m[1]))); net.to = [...m, Math.min(1, 1.72 / Math.max(far, .1))];
  for (const p of P) { const k = p.join(), l = net.lit.get(k) || { v: 0 }; l.to = 1; net.lit.set(k, l); }
  net.root = chord.root ?? -1; if (chord.root != null) { net.sharp = chord.of.includes('♯'); net.names = (net.sharp ? SHARPS : ROOTS[0]).slice(); for (const x of n) net.names[x] = spell(chord.of, (x - chord.root + 12) % 12); }
}
function netDraw(k, sharp, step) {      // canvas, canvas pixels per layout pixel, time since the last picture in sixtieths of a second
  const S = k.clientWidth, px = Math.round(S * sharp); if (!px) return; if (px !== net.size) { net.size = k.width = k.height = px; net.stale = true; }
  if (!net.stale) return;
  const dt = step / 60, e = Math.exp(-LAZY * dt); let busy = false;
  for (const [p, v, i] of [['x', 'vx', 0], ['y', 'vy', 1], ['zoom', 'vz', 2]]) { const d = net[p] - net.to[i], t = (net[v] + LAZY * d) * dt; net[p] = net.to[i] + (d + t) * e; net[v] = (net[v] - LAZY * t) * e; if (Math.abs(d) + Math.abs(net[v]) > .002) busy = true; else { net[p] = net.to[i]; net[v] = 0; } }
  for (const [key, l] of net.lit) { l.v += (l.to - l.v) * (1 - Math.pow(l.to ? .72 : .9, step)); if (Math.abs(l.to - l.v) > .01) busy = true; else { l.v = l.to; if (!l.to) net.lit.delete(key); } }
  net.stale = busy;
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
  // the chords one step away: they share two notes with the one that is played
  g.font = FONT.replace('11.5', (10 * net.zoom).toFixed(1));
  for (const [a, b] of P) {
    const up = major(a, b), down = minor(a, b), say = (T, near, name) => { const v = Math.max(...near.map(full)) * (1 - full(T)); if (v < .02) return; const q = T.map(p => at(...p)); g.fillStyle = `rgba(230,223,206,${.62 * v})`; g.fillText(name, (q[0][0] + q[1][0] + q[2][0]) / 3, (q[0][1] + q[1][1] + q[2][1]) / 3 + .5); };
    say(up, [down, minor(a - 1, b + 1), minor(a, b + 1)], (net.sharp ? SHARPS : ROOTS[0])[netNote(a, b)]); say(down, [up, major(a, b - 1), major(a + 1, b - 1)], (net.sharp ? SHARPS : ROOTS[1])[netNote(a, b)] + 'm');
  }
  g.font = FONT.replace('11.5', (12.5 * net.zoom).toFixed(1)); const r = 12.5 * net.zoom;
  for (const [a, b] of P) { const v = on(a, b), n = netNote(a, b), [x, y] = at(a, b), disc = (c, R) => { g.fillStyle = c; g.beginPath(); g.arc(x, y, R, 0, 7); g.fill(); };
    if (v > .01) { disc(`rgba(217,166,43,${v})`, r); if (n === net.root) { g.strokeStyle = `rgba(240,200,110,${.9 * v})`; g.lineWidth = 1.2; g.beginPath(); g.arc(x, y, r + 3.5, 0, 7); g.stroke(); } }
    g.fillStyle = v > .5 ? '#17130a' : `rgba(230,223,206,${net.notes.includes(n) ? .85 : .5})`; g.fillText(net.names[n], x, y + .5); }
  g.globalCompositeOperation = 'destination-in'; { const f = g.createRadialGradient(S / 2, S / 2, S * .32, S / 2, S / 2, S * .62); f.addColorStop(0, '#000'); f.addColorStop(1, '#0000'); g.fillStyle = f; g.fillRect(0, 0, S, S); }      // the map goes on beyond the window
}
