// ---------------------------------------------------------------------------
// Orchestra engine. Plain JavaScript with no browser dependencies, so it can be
// tested offline and later ported to C++.
// Signal path per player:
//   own tape (with feedback) > grains (+octave) > note focus > body > HP > LP
//   > swell > guard EQ > pan/width > distance (dry + shared room)
// ---------------------------------------------------------------------------
const NP = 8;                         // players
const BLOCK = 64;
const LOOK = BLOCK / 2;               // how far the limiter looks ahead
const NB = 8;                         // guard bands
const BAND_HZ = [62, 125, 250, 500, 1000, 2000, 4000, 8000];
const TAU = Math.PI * 2;
const mtof = m => 440 * Math.pow(2, (m - 69) / 12);
const clamp = (x, a, b) => x < a ? a : x > b ? b : x;
const HANN = new Float32Array(2049);
for (let i = 0; i <= 2048; i++) HANN[i] = 0.5 - 0.5 * Math.cos(TAU * i / 2048);

// Resonant bodies: partial ratios, partial gains, how fast upper partials die,
// how much breath noise excites them.
const BODIES = {
  none:   null,
  string: { comb: true, noise: 0.10 },
  metal:  { r: [1, 2, 2.756, 4.07, 5.404, 8.933], g: [1, .55, .9, .6, .7, .45], damp: .22, noise: .22 },
  glass:  { r: [1, 2, 2.32, 4.25, 6.63, 9.38],    g: [1, .35, .8, .7, .5, .35], damp: .10, noise: .16 },
  choir:  { r: [1, 2, 3, 4, 5, 6],                g: [1, .8, .6, .5, .4, .3],   damp: .05, noise: .08, vowel: true },
  breath: { r: [1, 2, 3, 4, 5, 7],                g: [.8, 1, .8, .6, .5, .4],   damp: .04, noise: .9, short: true },
};
const SLOTS = 10, MOST = 5, PARTIALS = 6, MAXGRAINS = 32, OLD = 3, FREE = -99;      // FREE = no note in this slot
const GLIDE = 6;                      // a glide is over (a 400th of the way left) after its set time
const STAY = { off: 0, k: 0, at: 0 }; // no glide. off: semitones away at the start, k: speed per second, at: tape position
const FADE = 1 / 16;                  // per block: notes, bodies and focus change over in about 20 ms

const ease = x => 1 - Math.sqrt(1 - x);      // smoothers run once per block of 1.3 ms. x: how much of the way they go in two blocks

class Svf {                           // zero-delay state variable filter
  constructor() { this.a = 0; this.b = 0; }
}

class PadSynth {                      // stand-in for the Peak: 3 detuned saws + LP per voice
  constructor(sr) { this.sr = sr; this.v = []; }
  chord(notes) {
    for (const v of this.v) if (!notes.includes(v.n)) v.gate = 0;
    for (const n of notes) {
      const old = this.v.find(v => v.n === n && v.gate);
      if (old) continue;
      const f = mtof(n) / this.sr;
      this.v.push({ n, gate: 1, e: 0, ph: [Math.random(), Math.random(), Math.random()],
        inc: [f, f * 1.0045, f * 0.9957], l1: 0, l2: 0, r1: 0, r2: 0, lfo: Math.random() * TAU });
    }
    if (this.v.length > 24) this.v.splice(0, this.v.length - 24);
  }
  render(L, R, n) {
    const att = 1 - Math.exp(-1 / (0.12 * this.sr)), rel = 1 - Math.exp(-1 / (0.55 * this.sr));
    for (const v of this.v) {
      v.lfo += 0.9 * n / this.sr;
      const cut = clamp(mtof(v.n) * (3.2 + 1.6 * Math.sin(v.lfo)), 200, 7000);
      const c = 1 - Math.exp(-TAU * cut / this.sr);
      for (let i = 0; i < n; i++) {
        v.e += (v.gate - v.e) * (v.gate ? att : rel);
        let s = [0, 0, 0];
        let a = 0, b = 0, d = 0;
        for (let k = 0; k < 3; k++) {
          let p = v.ph[k] + v.inc[k]; if (p >= 1) p -= 1; v.ph[k] = p;
          let x = 2 * p - 1; const dt = v.inc[k];
          if (p < dt) { const t = p / dt; x -= t + t - t * t - 1; }
          else if (p > 1 - dt) { const t = (p - 1) / dt; x -= t * t + t + t + 1; }
          if (k === 0) a = x; else if (k === 1) b = x; else d = x;
        }
        const l = (a * .7 + b) * v.e * .055, r = (a * .7 + d) * v.e * .055;
        v.l1 += c * (l - v.l1); v.l2 += c * (v.l1 - v.l2);
        v.r1 += c * (r - v.r1); v.r2 += c * (v.r1 - v.r2);
        L[i] += v.l2; R[i] += v.r2;
      }
    }
    this.v = this.v.filter(v => v.gate || v.e > 1e-4);
  }
}

// How often a synced wanderer may move, in quarter notes. The last four are bars.
const BEATS = [.25, 1 / 3, .5, 2 / 3, .75, 1, 1.5, 2, 4, 8, 16, 32], BARS = 8;
// The octaves (in semitones) that bring a note into the octave that begins at floor.
const home = (note, floor) => floor + ((note - floor) % 12 + 12) % 12 - note;
// How far a player moves its notes. A chord moves as one, its lowest note decides.
const shiftOf = (q, n) => !q.fixed ? 12 * q.octave : n.length ? home(n[0], q.floor) : 0;
const repeats = q => !!q.arp && q.notes !== 'wander';      // plays its note or chord again at every step. A wanderer moves by itself
class Player {
  constructor(sr, i, len) {
    this.sr = sr; this.i = i;
    this.bl = new Float32Array(len); this.br = new Float32Array(len);
    this.grains = []; this.next = 0;
    this.gl = new Float32Array(BLOCK); this.gr = new Float32Array(BLOCK);
    this.fbl = new Float32Array(BLOCK); this.fbr = new Float32Array(BLOCK);
    this.x = new Float32Array(BLOCK); this.ol = new Float32Array(BLOCK); this.or = new Float32Array(BLOCK);
    // note focus: 8 harmonics, stereo
    this.fo = new Float64Array(8 * 4); this.tone = { note: FREE, slide: STAY }; this.fm = 0; this.fx = new Float64Array(4); this.old = Array.from({ length: OLD }, () => ({ x: new Float64Array(8 * 4), tone: null, g: 0, cut: false, brief: false }));      // the note in focus and the ones it has left
    // body
    this.slots = [];
    for (let s = 0; s < SLOTS; s++) this.slots.push({ note: FREE, slide: STAY, dying: false, taken: false, on: 0, ex: 0, lvl: 0, fade: 0, pd: 0,      // note = the sounding note, octave included
     
      y: new Float64Array(PARTIALS * 2), c: new Float64Array(PARTIALS * 3), dl: new Float32Array(4096), w: 0, lp: 0, vib: Math.random() * TAU });
    this.x1 = 0; this.x2 = 0; this.hpx = 0; this.hpy = 0; this.agc = 1; this.eIn = 0; this.eOut = 0; this.slowIn = 0; this.nenv = 0;
    this.body = 'none';
    this.bm = new Float64Array(NB); this.bg = 0; this.bodyDry = 1; this.bodyWet = 0; this.res = 0; this.resG = 1; this.lv = -1; this.fb = 0; this.mixv = null;      // last block's values, so that every change glides
    this.f = []; for (let k = 0; k < 6; k++) this.f.push(new Svf());
    this.an = []; for (let k = 0; k < NB; k++) this.an.push(new Svf());
    this.eqL = []; this.eqR = []; for (let k = 0; k < NB; k++) { this.eqL.push(new Svf()); this.eqR.push(new Svf()); }
    this.E = new Float64Array(NB); this.db = new Float64Array(NB); this.tdb = new Float64Array(NB);
    this.dl = 0; this.dr = 0; this.eF = 0; this.lvlG = 1;
    this.sw = 0; this.up = 1; this.hold = 0; this.moved = false; this.rise = 1; this.lift = 0; this.vol = 0; this.from = 0; this.begin = 0; this.gone = 0; this.before = FREE;      // tape position of the last change of notes and the one before; how much of them left, the lowest of them
    this.ph = Math.random(); this.pph = Math.random(); this.drift = Math.random() * TAU; this.aph = this.drift / TAU;
    this.wander = (Math.random() * 97) | 0; this.turn = 0; this.start = -512000; this.wanderT = 0; this.step = 0; this.stepLen = 0; this.span = 0; this.gate = 0; this.level = 0; this.on = 0;
    this.hp = 40; this.lp = 8000; this.pan = 0; this.w = .5; this.dist = .3; this.g = 0; this.amt = 0;
    this.notes = [];
    this.k = 0.6 + 0.8 * ((i * 5 + 3) % 8) / 7;       // how strongly this player follows the macros
  }
}

class Room {                          // 8-line feedback delay network
  constructor(sr) {
    this.sr = sr; this.len = 16384; this.m = this.len - 1; this.w = 0;
    this.d = []; this.lp = new Float64Array(8); this.base = [1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797].map(x => x * sr / 48000 * 1.7);
    for (let i = 0; i < 8; i++) this.d.push(new Float32Array(this.len));
    this.ap = [241, 353, 509, 677].map(x => ({ n: x, b: [new Float32Array(1024), new Float32Array(1024)] }));
    this.ph = 0; this.v = new Float64Array(8);
  }
  process(iL, iR, oL, oR, n, t60) {
    const g = this.base.map(b => Math.pow(10, -3 * b / (t60 * this.sr)));
    this.ph += n / this.sr;
    const off = this.base.map((b, i) => b + 9 * Math.sin(this.ph * (0.31 + i * .083) * TAU + i));
    const step = this.base.map((b, i) => (b + 9 * Math.sin((this.ph + n / this.sr) * (0.31 + i * .083) * TAU + i) - off[i]) / n);
    const v = this.v, m = this.m;
    for (let s = 0; s < n; s++) {
      let a = iL[s], b = iR[s];
      for (const p of this.ap) {
        const r = (this.w - p.n) & 1023, q = this.w & 1023;
        const da = p.b[0][r], db = p.b[1][r];
        const na = a - .62 * da, nb = b - .62 * db;
        p.b[0][q] = na; p.b[1][q] = nb; a = da + .62 * na; b = db + .62 * nb;
      }
      let sum = 0;
      for (let i = 0; i < 8; i++) {
        const pos = this.w - off[i] - step[i] * s + this.len, ip = Math.floor(pos), fr = pos - ip;
        const x = this.d[i][ip & m] * (1 - fr) + this.d[i][(ip + 1) & m] * fr;
        this.lp[i] += .42 * (x * g[i] - this.lp[i]); v[i] = this.lp[i] * .75 + x * g[i] * .25; sum += v[i];
      }
      const h = sum * .25;            // Householder feedback matrix
      let l = 0, r = 0;
      for (let i = 0; i < 8; i++) {
        this.d[i][this.w & m] = v[i] - h + (i & 1 ? b : a) * .5;
        if (i & 1) r += (i & 2 ? -v[i] : v[i]); else l += (i & 2 ? -v[i] : v[i]);
      }
      oL[s] += l * .7; oR[s] += r * .7;
      this.w++;
    }
  }
}

class Orchestra {
  constructor(sr) {
    this.sr = sr;
    let len = 1; while (len < 5.4 * sr) len *= 2;
    this.len = len; this.mask = len - 1; this.w = 0;
    this.p = []; for (let i = 0; i < NP; i++) this.p.push(new Player(sr, i, len));
    this.synth = new PadSynth(sr); this.room = new Room(sr);
    this.bends = new Float64Array(len / BLOCK * 2).fill(1); this.crooked = -2 * len; this.slides = Array(128).fill(STAY); this.pressed = new Uint32Array(128); this.presses = 0; this.now = 1;      // bend at every block border of the tape; when it was last bent; bend in the middle of this block
    this.notes = []; this.state = null; this.inEnv = 0; this.inSlow = 0; this.idle = 1; this.quiet = 1;
    this.sl = new Float32Array(BLOCK); this.srr = new Float32Array(BLOCK);
    this.rl = new Float32Array(BLOCK); this.rr = new Float32Array(BLOCK);
    this.lim = { w: 0, hot: LOOK + 1, hold: 1, sum: LOOK, l: new Float64Array(512), r: new Float64Array(512), need: new Float64Array(512).fill(1), held: new Float64Array(512).fill(1) }; this.out = 1; this.dry = 0; this.wet = 1; this.peak = 0;
    this.bandW = BAND_HZ.map(f => this.svfc(f, 1.2));
    this.eqg = BAND_HZ.map(f => Math.tan(Math.PI * Math.min(f, sr * .45) / sr));
    this.beat = 0; this.bpm = 120; this.bar = 4;      // song position in quarter notes, tempo, quarter notes per bar. There is no host here, so it just runs at 120
    this.fast = 0; this.ref = 0; this.lev = 1e-6; this.gap = true; this.rise = 0;
    this.setBlockRates();
  }
  setBlockRates() { this.dt = BLOCK / this.sr; }
  svfc(f, q) { const g = Math.tan(Math.PI * Math.min(f, this.sr * .45) / this.sr), k = 1 / q, a1 = 1 / (1 + g * (g + k)); return { a1, a2: g * a1, a3: g * g * a1, k }; }
  setState(s) { this.state = s; }
  synthChord(n) { this.synth.chord(n); }

  // New harmony. Every player looks only at its own notes:
  //   the same as before: it plays on as if nothing had happened
  //   new ones: its envelope starts again from where it is, and the new notes fade in with the attack
  //   gone ones: they are released, by also reading the tape from before the change for a while (see the grains)
  //   back again during that release: the new sound rises from where the release has got to, over what still rings
  chord(notes) {
    const s = [...new Set(notes)].sort((a, b) => a - b);
    if (s.join() === this.notes.join() || !this.state) return;
    const off = this.notes.length > 0; this.notes = s;
    for (const p of this.p) {
      const q = this.state.players[p.i]; if (p.notes.length && s.includes(p.notes[0])) p.wander = s.indexOf(p.notes[0]);      // a wanderer stays on its note if it can
      const rung = p.hold > .03, anew = off ? this.idle : !rung; if (anew && s.length) p.start = this.w;
      if (q.wanderOrder !== 'random' && s.length && this.landing(p)) { p.turn = 0; p.wander = this.seat(q.wanderOrder, 0); p.wanderT = q.wanderTime; }      // a pattern begins at its beginning, even if the fingers land one by one
      if (repeats(q) && s.length && this.landing(p)) p.wanderT = q.wanderTime;
      const now = this.pick(p, q.notes), left = s.length ? p.notes.filter(n => !now.includes(n)).length : p.notes.length, fresh = s.length ? now.filter(n => !p.notes.includes(n)).length : 0;
      if (left || fresh) p.moved = off && this.landing(p);
      if (off && left && !this.gap) { p.begin = p.from; p.from = this.w; p.gone = left / p.notes.length; p.before = p.notes[0]; p.hold = Math.max(p.hold, p.sw); }
      if (!s.length) continue;
      if (fresh || anew || !off) { this.strike(p); p.span = this.stepTime(q); p.gate = p.span * .5; }
      if (this.idle && !rung) { p.sw = 0; p.up = p.rise = 1; continue; }
      const start = !off ? p.sw > .03 ? Math.min(1, p.hold / p.sw) : 1 : this.landing(p) ? 1 : 1 - .65 * fresh / now.length;
      if (start < p.rise) { p.rise = start; p.lift = 1 - start; }
    }
  }

  // The envelope starts again, always from where it is: the attack leads from there to the top. One that is still on its way up goes on.
  strike(p) { if (!(p.up > 0)) p.up = p.sw < .999 ? 1 - p.sw : 0; }

  // Free: about every wanderTime seconds, each time a little different. Synced: exactly on the beat grid.
  // At each of these moments the player moves to another note of the chord with the set chance. Players that repeat play theirs again instead.
  stepTime(q) { return q.wanderSync ? BEATS[q.wanderBeat] * (q.wanderBeat >= BARS ? this.bar / 4 : 1) * 60 / this.bpm : q.wanderTime; }
  roam(p, q) {
    let due = false; const n = this.notes.length;
    if (q.wanderSync) {
      const len = BEATS[q.wanderBeat] * (q.wanderBeat >= BARS ? this.bar / 4 : 1), s = Math.floor(this.beat / len + 1e-6);
      due = len === p.stepLen && s !== p.step; p.step = s; p.stepLen = len;
    } else { p.stepLen = 0; p.wanderT = Math.min(p.wanderT, q.wanderTime * 1.5) - this.dt; if (p.wanderT <= 0) { due = true; p.wanderT = q.wanderTime * (.5 + Math.random()); } }
    const hit = due && Math.random() < q.wanderChance; if (due) { p.span = q.wanderSync ? this.stepTime(q) : p.wanderT; if (hit) p.gate = p.span * .5; }
    if (hit && (q.notes === 'wander' || repeats(q))) this.strike(p);
    if (hit && n > 1) { p.wander = q.wanderOrder !== 'random' ? this.onward(p, q.wanderOrder) : (p.wander % n + 1 + Math.floor(Math.random() * (n - 1))) % n; p.moved = true; }
  }

  // The fingers of a first chord land one by one. For 80 ms a note the player only passes through does not count: it stops instead of being released.
  landing(p) { return this.w - p.start < .08 * this.sr; }

  // Step k of a pattern, as a place in the chord counted from below.
  seat(order, k) {
    const v = this.notes, n = v.length, P = this.pressed;
    switch (order) {
      case 'down': return n - 1 - k;
      case 'updown': return k < n ? k : 2 * n - 2 - k;
      case 'downup': return k < n ? n - 1 - k : k - n + 1;
      case 'diverge': k = n - 1 - k;      // falls through
      case 'converge': return k & 1 ? n - 1 - (k >> 1) : k >> 1;
      case 'played': return [...v.keys()].sort((a, b) => P[v[a]] - P[v[b]] || a - b)[k];
      default: return k;
    }
  }
  // The next step. After a change of chord the player goes on from the note it is on.
  onward(p, order) {
    const n = this.notes.length, len = order === 'updown' || order === 'downup' ? 2 * n - 2 : n; let k = p.turn % len;
    for (let i = 0; i < len && this.seat(order, k) !== p.wander % n; i++) k = (k + 1) % len;
    p.turn = (k + 1) % len; return this.seat(order, p.turn);
  }

  pick(p, mode) {
    const n = this.notes; if (!n.length) return p.notes;
    switch (mode) {
      case 'high': return [n[n.length - 1]];
      case 'low': return [n[0]];
      case 'mid': return [n[Math.floor((n.length - 1) / 2)]];
      case 'wander': return [n[p.wander % n.length]];
      default: return n.slice(-MOST);
    }
  }

  // The pitch wheel: the input of the next block is bent by a factor that moves from one value to the other. All players bend with it.
  bend(from, to) { const b = this.w / BLOCK, m = this.bends.length - 1; this.bends[b & m] = from; this.bends[(b + 1) & m] = to; if (from !== 1 || to !== 1) this.crooked = this.w; }
  // A note of the input starts off semitones away from its pitch and slides there within secs. Call it before chord().
  glide(note, off, secs, ahead) { this.slides[note] = { off, k: GLIDE / Math.max(.001, secs), at: this.w + ahead }; }
  // A key goes down. Call it before chord(). The order matters for the pattern "Played", and a note that is already there starts its envelope again.
  press(note) { this.pressed[note] = ++this.presses; if (this.notes.includes(note)) for (const p of this.p) if (p.notes.includes(note)) this.strike(p); }
  bent(pos) { const b = pos / BLOCK, i = Math.floor(b), m = this.bends.length - 1, a = this.bends[i & m]; return a + (this.bends[(i + 1) & m] - a) * (b - i); }
  hertz(note, s, at) { return mtof(note + (s.off ? s.off * Math.exp(-s.k * Math.max(0, at - s.at) / this.sr) : 0)) * this.now; }      // at: tape position

  process(inL, inR, outL, outR) {
    const N = BLOCK, st = this.state, dt = this.dt, sr = this.sr;
    const sl = this.sl, srr = this.srr;
    for (let i = 0; i < N; i++) { sl[i] = inL ? inL[i] : 0; srr[i] = inR ? inR[i] : sl[i]; }
    this.synth.render(sl, srr, N);
    let e = 0; for (let i = 0; i < N; i++) e += sl[i] * sl[i] + srr[i] * srr[i];
    this.inEnv += (e / N - this.inEnv) * ease(.05); this.inSlow += (e / N - this.inSlow) * ease(.004);
    this.quiet = this.inEnv < 1e-7 ? this.quiet + dt : 0; this.idle = this.quiet > 1.5; this.gaps(e / N);
    outL.fill(0); outR.fill(0); this.rl.fill(0); this.rr.fill(0);
    if (!st) return;
    { const b = this.w / N, k = this.bends.length - 1; this.now = (this.bends[b & k] + this.bends[(b + 1) & k]) / 2; }
    const m = st.macros, anySolo = st.players.some(q => q.solo && q.on);
    for (const p of this.p) this.player(p, st.players[p.i], m, anySolo, sl, srr, outL, outR);
    this.guard(st, m);
    this.room.process(this.rl, this.rr, outL, outR, N, m.room);
    // at the usual 80% volume, fully dry is exactly as loud as the input
    const dg = st.bypass ? 1 : Math.cos(m.mix * Math.PI / 2) / 1.28, wg = st.bypass ? 0 : Math.sin(m.mix * Math.PI / 2), og = st.bypass ? 1 : m.volume * 1.6;
    let pk = 0;
    for (let i = 0; i < N; i++) {
      this.dry += (dg - this.dry) * .002; this.wet += (wg - this.wet) * .002; this.out += (og - this.out) * .002;
      let l = (outL[i] * this.wet + sl[i] * this.dry) * this.out, r = (outR[i] * this.wet + srr[i] * this.dry) * this.out;
      // limiter: sees peaks 0.7 ms before they arrive and turns down smoothly, so loud chords are not clipped
      const a = Math.max(Math.abs(l), Math.abs(r)), q0 = !st.bypass && a > .89 ? .89 / a : 1, o = this.lim, w = o.w, back = (w - LOOK) & 511; o.need[w] = q0; o.l[w] = l; o.r[w] = r; o.hot = q0 < 1 ? 0 : o.hot + 1;
      let m = 1; if (o.hot <= LOOK) for (let k = 0; k <= LOOK; k++) m = Math.min(m, o.need[(w - k) & 511]); else o.hot = LOOK + 1;
      o.hold = Math.min(m, o.hold + (1 - o.hold) * 6e-5); o.sum += o.hold - o.held[back]; o.held[w] = o.hold;
      const lg = o.sum / LOOK; l = o.l[back] * lg; r = o.r[back] * lg; o.w = (w + 1) & 511;
      outL[i] = l; outR[i] = r; const q = Math.max(Math.abs(l), Math.abs(r)); if (q > pk) pk = q;
    }
    this.peak = Math.max(this.peak * (1 - ease(.03)), pk);
    this.w += N; this.beat += dt * this.bpm / 60;
  }

  // The sound itself stops while the notes stay: bridge it like a change of notes, with what was there just before.
  gaps(e) {
    const sr = this.sr; this.fast += (e - this.fast) * ease(.2); this.ref += (e - this.ref) * ease(e > this.ref ? .05 : .01);
    if (this.gap) { if (this.fast > this.lev * .1 && this.fast > 1e-7) { this.gap = false; this.rise = this.w - Math.floor(.05 * sr); } else this.lev *= 1 - ease(.002); return; }
    if (this.fast > this.ref * .06 || this.ref < 1e-7) return;
    this.gap = true; this.lev = this.ref; if (!this.notes.length) return;
    for (const p of this.p) if (this.w - p.from > .3 * sr) { p.begin = Math.max(p.from, this.rise); p.from = this.w - Math.floor(.2 * sr); p.gone = 1; p.before = p.notes.length ? p.notes[0] : FREE; p.hold = Math.max(p.hold, p.sw); }
  }

  player(p, q, m, anySolo, sl, srr, outL, outR) {
    const N = BLOCK, sr = this.sr, dt = this.dt, mask = this.mask, k = p.k;
    const audible = q.on && (!anySolo || q.solo) ? 1 : 0;
    p.on += (audible - p.on) * ease(.06);
    const up = (x, a) => a >= 0 ? x + (1 - x) * clamp(a * k, 0, 1) : x * (1 - clamp(-a * k, 0, 1));
    // --- tape ---
    const w0 = this.w, fb0 = p.fb, fbs = (clamp(q.feedback + Math.max(0, m.alien) * .15 * k, 0, .85) - fb0) / N; p.fb += fbs * N; const bl = p.bl, br = p.br;
    for (let i = 0; i < N; i++) {
      const j = (w0 + i) & mask, fb = fb0 + fbs * i;
      bl[j] = sl[i] + Math.tanh(p.fbl[i] * fb); br[j] = srr[i] + Math.tanh(p.fbr[i] * fb);
    }
    if (!audible && p.on < 1e-4) { p.level = p.hold = 0; p.E.fill(0); p.grains.length = 0; p.fbl.fill(0); p.fbr.fill(0); p.lp = clamp(q.lp, 40, 18000); p.hp = clamp(q.hp, 20, 12000); p.pan = q.pan; p.notes = this.pick(p, q.notes); return; }
    // --- grains ---
    const next = this.pick(p, q.notes), up12 = shiftOf(q, next);
    const was = q.fixed && next.length && p.before !== FREE ? Math.pow(2, (home(p.before, q.floor) - up12) / 12) : 1;      // what was played before the change may need other octaves
    const oct = Math.pow(2, up12 / 12), sizeF = clamp(q.size / 1000 * Math.pow(2, -m.alien * k * .8), .02, 1), sizeS = q.fixed && oct > 1 ? Math.min(sizeF, 1.1 / (oct - 1)) : sizeF;      // far up, grains get short (see dur). More of them then, or there would be holes
    const over = q.density, spray = clamp(q.spray + m.alien * .35 * k, 0, 2), cents = 5 + Math.max(0, m.alien) * 28 * k;
    // Until the old chord is released: new sound fades in (p.rise), old sound fades out (p.hold), and the louder of envelope and old sound is the player's volume
    const attack = () => { const a = Math.max(.015, q.swell * Math.pow(4, m.swell * k)); return repeats(q) && p.span > 0 ? Math.min(a, .4 * p.span) : a; };      // shorter where a step leaves no room for it
    const S0 = Math.max(p.sw, p.hold), newG = S0 > 1e-6 ? p.sw / S0 : 1, climb = p.lift / attack() / sr, oldG = S0 > 1e-6 ? p.gone * p.hold / S0 : 0, from = p.from;
    p.next -= N;
    while (p.next <= 0) {
      p.next += Math.max(32, sizeS / over * sr * (0.7 + 0.6 * Math.random()));
      if (p.grains.length < MAXGRAINS) {
        const rate = oct * Math.pow(2, (Math.random() * 2 - 1) * cents / 1200);
        const rev = Math.random() < clamp(q.reverse + Math.max(0, m.alien) * .3 * k, 0, 1);
        let dur = sizeS * sr;
        if (rate > 1) dur = Math.min(dur, 1.1 * sr / (rate - 1));
        dur = Math.floor(dur);
        let back = (q.delay + Math.random() * spray) * sr + 4 + N;
        if (!rev) back += Math.max(0, rate - 1) * dur;
        back = Math.min(back, this.len - N - 8 - (rev ? (rate * Math.max(1, was) + 1) * dur : Math.max(0, 1 - rate * Math.min(1, was)) * dur));
        let pos = w0 + N - back;
        const pan = (Math.random() * 2 - 1) * .8, len = rate * dur, isNew = pos + (rev ? -.5 : .5) * len > from, v = isNew ? newG * Math.min(1, p.rise + climb * dur * .5) * 1.41 : 1.41;      // as loud as it should be in the middle of the grain
        const rate2 = rate * was, dur2 = rate2 > 1 ? Math.floor(Math.min(dur, 1.1 * sr / (rate2 - 1))) : dur, rateN = isNew ? rate : rate2, durN = isNew ? dur : dur2;
        if (!isNew && !rev && was > 1) pos = w0 + N - Math.max(back, Math.min(Math.max(0, rate2 - 1) * dur2 + 4 + N, this.len - N - 8));      // faster than planned: start earlier, or it would overtake the recording
        p.grains.push({ pos, rate: rev ? -rateN : rateN, t: 0, dur: durN, l: Math.sqrt(.5 * (1 - pan)) * v, r: Math.sqrt(.5 * (1 + pan)) * v });
        if (isNew && oldG > 1e-3 && p.grains.length < MAXGRAINS) {      // its twin from just before the change
          const pan2 = (Math.random() * 2 - 1) * .8, len2 = rate2 * dur2, start = from - 2 - Math.random() * Math.min(.4 * sr, Math.max(0, from - p.begin - len2)) - (rev ? 0 : len2);
          if (start - (rev ? len2 : 0) > w0 + N - this.len + dur + 8) p.grains.push({ pos: start, rate: rev ? -rate2 : rate2, t: 0, dur: dur2, l: Math.sqrt(.5 * (1 - pan2)) * 1.41 * oldG, r: Math.sqrt(.5 * (1 + pan2)) * 1.41 * oldG });
        }
      }
    }
    const gl = p.gl, gr = p.gr; gl.fill(0); gr.fill(0);
    const gn = 1 / Math.sqrt(Math.max(1, over) * .42), straight = w0 - this.crooked > this.len;
    for (const g of p.grains) {
      const hs = 2048 / g.dur, a = g.l * gn, b = g.r * gn;
      let pos = g.pos, t = g.t, rate = g.rate; const n = Math.min(N, g.dur - t);
      if (!straight) {      // whenever its piece of tape was recorded, a grain sounds as bent as the wheel is now. It must stay on the tape
        rate *= this.now / this.bent(pos + rate * n * .5); rate = Math.min(Math.max(rate, (w0 + 2 * N + 8 - this.len - pos) / n), (w0 + N - 2 - pos) / n);
      }
      for (let i = 0; i < n; i++) {
        const ip = Math.floor(pos), fr = pos - ip, j = ip & mask, j2 = (ip + 1) & mask, win = HANN[(t * hs) | 0];
        gl[i] += (bl[j] + (bl[j2] - bl[j]) * fr) * win * a; gr[i] += (br[j] + (br[j2] - br[j]) * fr) * win * b;
        pos += rate; t++;
      }
      g.pos = pos; g.t = t;
    }
    if (p.grains.length) p.grains = p.grains.filter(g => g.t < g.dur);
    if (p.gn > 0 && p.gn !== gn) for (let i = 0; i < N; i++) { const k = p.gn / gn, v = k + (1 - k) * (i + 1) / N; gl[i] *= v; gr[i] *= v; }      // another overlap: change over within the block
    p.gn = gn; p.fbl.set(gl); p.fbr.set(gr);
    // --- which notes does this player follow ---
    this.roam(p, q); const notes = this.pick(p, q.notes), upNow = shiftOf(q, notes); p.notes = notes;      // a wanderer may just have moved
    const fall = Math.exp(-6.9 * dt / q.release), slowly = Math.exp((p.hold > 0 ? -.7 / q.release : -6.9 / .4) * dt); const heard = w0 + N * .5 - (q.delay + spray * .5 + Math.abs(oct - 1) * sizeS * .5) * sr;      // where on the tape this player is, on average
    this.focus(p, slowly, notes.length ? { note: notes[0] + upNow, slide: this.slides[notes[0]] } : { note: FREE, slide: STAY }, q.notes !== 'all' && notes.length > 0, heard, gl, gr);
    // --- body ---
    const amtT = q.body === 'none' ? 0 : up(q.amount, m.alien); p.amt += (amtT - p.amt) * ease(.04);
    const swap = q.body !== 'none' && p.body !== q.body;      // a new body: fade the old one out, change, fade in
    if (swap && (p.body === 'none' || p.bg === 0)) { p.body = q.body; p.agc = 1; p.bg = 0; for (const s of p.slots) s.note = FREE; }
    else p.bg = clamp(p.bg + (swap ? -FADE : FADE), 0, 1);
    if (p.amt > 1e-5 && p.body !== 'none') this.bodyFx(p, q, notes, upNow, slowly, heard, gl, gr);
    else { p.bodyDry = 1; p.bodyWet = 0; for (const s of p.slots) s.note = FREE; }
    // --- filters ---
    const mo = m.motion >= 0 ? 1 + m.motion * 1.5 * k : 1 + m.motion, extra = Math.max(0, m.motion) * .3 * k;
    p.ph = (p.ph + q.lfoRate * dt) % 1; p.pph = (p.pph + q.panRate * dt) % 1; p.aph = (p.aph + q.ampRate * dt) % 1; p.drift += dt * (.22 + .05 * p.i);
    const lfo = Math.sin(p.ph * TAU), plfo = Math.sin(p.pph * TAU);
    const lpT = clamp(q.lp * Math.pow(2, lfo * (q.lfoDepth * mo + extra)), 40, 18000);
    const lp0 = p.lp, hp0 = p.hp, res0 = p.res, lg0 = p.resG, f = p.f;
    p.lp *= Math.pow(lpT / p.lp, ease(.25)); p.hp *= Math.pow(clamp(q.hp, 20, 12000) / p.hp, ease(.25)); p.res += (q.res - p.res) * ease(.1); p.resG = 1 / (1 + p.res * .8);
    const lpS = Math.sqrt(p.lp / lp0), hpS = Math.sqrt(p.hp / hp0), lgs = (p.resG - lg0) / N, sub = N / 2;
    for (let part = 1; part <= 2; part++) {                     // two small steps per block, so sweeps stay smooth
     const rs4 = res0 + (p.res - res0) * part / 2, h = this.svfc(hp0 * Math.pow(hpS, part), .707), l = this.svfc(lp0 * Math.pow(lpS, part), .6 + rs4 * rs4 * 11);
     for (let c = 0; c < 2; c++) {
      const x = c ? gr : gl, A = f[c], B = f[2 + c];
      let a = A.a, b = A.b, a2 = B.a, b2 = B.b;
      for (let i = (part - 1) * sub; i < part * sub; i++) {
        const v0 = x[i]; let v3 = v0 - b, v1 = h.a1 * a + h.a2 * v3, v2 = b + h.a2 * a + h.a3 * v3;
        a = 2 * v1 - a; b = 2 * v2 - b; const hp = v0 - h.k * v1 - v2;
        v3 = hp - b2; v1 = l.a1 * a2 + l.a2 * v3; v2 = b2 + l.a2 * a2 + l.a3 * v3;
        a2 = 2 * v1 - a2; b2 = 2 * v2 - b2; x[i] = v2 * (lg0 + lgs * i);
      }
      A.a = a; A.b = b; B.a = a2; B.b = b2;
     }
    }
    // --- auto level: a player that is filtered down to a thin slice still gets heard ---
    let ef = 0; for (let i = 0; i < N; i++) ef += gl[i] * gl[i] + gr[i] * gr[i];
    p.eF += (ef / N - p.eF) * ease(.008);
    if (this.inEnv > 1e-6 && p.eF > 1e-10) { const t = clamp(Math.pow(this.inSlow / p.eF, .36), .5, 11); p.lvlG += (t - p.lvlG) * ease(.006); }
    // --- envelope: attack, decay, sustain. Players that repeat also release it, half a step after each start ---
    const att = attack(), dr = clamp(q.drift * mo + extra, 0, .95), come = 1 - dr * (.5 + .5 * Math.sin(p.aph * TAU)), steps = repeats(q);
    if (p.rise < 1) p.rise = Math.min(1, p.rise + p.lift * dt / att);
    if (!steps) p.span = 0; else if (this.notes.length) { if (p.span === 0) { p.span = this.stepTime(q); p.gate = p.span * .5; } p.gate -= dt; }
    if (steps && !this.notes.length) {}      // no keys, no steps: the sound fades by itself
    else if (steps && p.gate <= 0) { p.up = 0; p.sw *= Math.exp(-6.9 * dt / Math.min(q.release, 4 * p.span)); }
    else if (p.up > 0) { p.sw += p.up * dt / att; if (p.sw >= 1) { p.sw = 1; p.up = 0; } }
    else p.sw += (q.sus - p.sw) * (1 - Math.exp(-3 * dt / q.decay));
    p.hold = p.hold > 1e-3 ? p.hold * fall : 0; p.vol += (Math.max(p.sw, p.hold) - p.vol) * ease(.22);
    p.lv = p.lv < 0 ? q.level : p.lv + (q.level - p.lv) * ease(.12);
    const G = p.vol * come * p.lv * p.lv * 1.9 * p.lvlG * p.on;
    // --- analysis and guard EQ ---
    let es = 0;
    for (let i = 0; i < N; i++) { p.x[i] = (gl[i] + gr[i]) * .5; const s = (gl[i] - gr[i]) * .5; es += p.x[i] * p.x[i] + s * s; }
    for (let b = 0; b < NB; b++) {
      const c = this.bandW[b], S = p.an[b]; let a = S.a, d = S.b, en = 0;
      for (let i = 0; i < N; i++) { const v3 = p.x[i] - d, v1 = c.a1 * a + c.a2 * v3, v2 = d + c.a2 * a + c.a3 * v3; a = 2 * v1 - a; d = 2 * v2 - d; const y = v1 * c.k; en += y * y; }
      S.a = a; S.b = d; en = en / N * G * G * 2; p.E[b] += (en - p.E[b]) * ease(en > p.E[b] ? .035 : .012);
      p.db[b] += (p.tdb[b] - p.db[b]) * ease(.03);
      if (p.db[b] < -.005) this.bell(p, b, gl, gr); else { p.eqL[b].a = p.eqL[b].b = p.eqR[b].a = p.eqR[b].b = 0; p.bm[b] = 0; }
    }
    // --- pan, width, distance ---
    const panT = clamp(q.pan + plfo * clamp(q.panDepth * mo + extra, 0, 1), -1, 1); p.pan += (panT - p.pan) * ease(.1);
    p.w += (q.width - p.w) * ease(.1); const distT = up(q.distance, m.distance); p.dist += (distT - p.dist) * ease(.05);
    const pa = (p.pan + 1) * Math.PI / 4, cl = Math.cos(pa) * 1.414, cr = Math.sin(pa) * 1.414;
    const far = p.dist, now = [cl, cr, p.w, 1 - far * .92, .06 + far * .8], at = p.mixv || now, st = now.map((v, c) => (v - at[c]) / N); p.mixv = now;
    const ac = 1 - Math.exp(-TAU * (17000 * Math.pow(.2, far)) / sr);
    const g0 = p.g; let lev = 0;
    for (let i = 0; i < N; i++) {
      const g = g0 + (G - g0) * i / N, L = at[0] + st[0] * i, R = at[1] + st[1] * i, dry = at[3] + st[3] * i, send = at[4] + st[4] * i, mid = (gl[i] + gr[i]) * .5, side = (gl[i] - gr[i]) * .5 * (at[2] + st[2] * i) * 1.5;
      p.dl += ac * ((mid + side) * L * g - p.dl); p.dr += ac * ((mid - side) * R * g - p.dr);
      outL[i] += p.dl * dry; outR[i] += p.dr * dry; this.rl[i] += p.dl * send; this.rr[i] += p.dr * send;
      lev += p.dl * p.dl + p.dr * p.dr;
    }
    p.g = G; p.level += (Math.sqrt(lev / N / 2) - p.level) * ease(.12);
  }

  bell(p, b, gl, gr) {
    const g = this.eqg[b], A = Math.pow(10, p.db[b] / 40), k = 1 / (1.1 * A), a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2, m1 = k * (A * A - 1), m0 = p.bm[b], ms = (m1 - m0) / BLOCK; p.bm[b] = m1;
    for (let c = 0; c < 2; c++) {
      const x = c ? gr : gl, S = c ? p.eqR[b] : p.eqL[b]; let a = S.a, d = S.b;
      for (let i = 0; i < BLOCK; i++) { const v0 = x[i], v3 = v0 - d, v1 = a1 * a + a2 * v3, v2 = d + a2 * a + a3 * v3; a = 2 * v1 - a; d = 2 * v2 - d; x[i] = v0 + (m0 + ms * i) * v1; }
      S.a = a; S.b = d;
    }
  }

  // Pull one note's harmonics out of the full chord. A note it leaves is released; a wanderer's own moves are quicker.
  focus(p, fall, to, want, heard, gl, gr) {
    const N = BLOCK, m0 = p.fm, m1 = clamp(m0 + (want ? FADE : -FADE), 0, 1); p.fm = m1; if (!m0 && !m1) return;
    if (!m0) { p.fo.fill(0); p.fx.fill(0); p.tone = to; for (const o of p.old) o.g = 0; }
    else if (want && to.note !== p.tone.note) {
      let b = p.old[0]; for (const o of p.old) if (o.g < b.g) b = o;
      if (b.g > 0) b.cut = true;                            // all in use: end the quietest first
      else { b.x.set(p.fo); p.fo.fill(0); b.tone = p.tone; b.g = 1; b.cut = this.landing(p); b.brief = p.moved; p.tone = to; }
    }
    const L = p.x, R = p.ol; L.set(gl); R.set(gr);
    for (let i = 0; i < N; i++) { const d = 1 - m0 - (m1 - m0) * i / N; gl[i] = L[i] * d; gr[i] = R[i] * d; }
    this.harmonics(p.fo, p.fx, this.hertz(p.tone.note, p.tone.slide, heard), m0, m1, L, R, gl, gr);
    const quick = Math.min(fall, Math.exp(-6.9 * this.dt / .4));
    for (const o of p.old) if (o.g > 0) { const g0 = o.g; o.g = o.cut ? Math.max(0, g0 - FADE) : g0 > 2e-3 ? g0 * (o.brief ? quick : fall) : 0; this.harmonics(o.x, p.fx, this.hertz(o.tone.note, o.tone.slide, heard), m0 * g0, m1 * o.g, L, R, gl, gr); }
    p.fx[0] = L[N - 1]; p.fx[1] = L[N - 2]; p.fx[2] = R[N - 1]; p.fx[3] = R[N - 2];
  }
  harmonics(x, s, hz, from, to, L, R, gl, gr) {
    const sr = this.sr, step = (to - from) / BLOCK, bw = clamp(hz * .035, 5, 40), r = Math.exp(-Math.PI * bw / sr), b0 = (1 - r * r) / 2;
    for (let h = 0; h < 8; h++) {
      const f = hz * (h + 1); if (f > sr * .42) { x.fill(0, h * 4, h * 4 + 4); continue; }
      const a1 = 2 * r * Math.cos(TAU * f / sr), a2 = -r * r, o = h * 4, hg = 1.6 * Math.pow(h + 1, -.4);
      let l1 = x[o], l2 = x[o + 1], r1 = x[o + 2], r2 = x[o + 3], xl1 = s[0], xl2 = s[1], xr1 = s[2], xr2 = s[3];
      for (let i = 0; i < BLOCK; i++) {
        const yl = b0 * (L[i] - xl2) + a1 * l1 + a2 * l2; xl2 = xl1; xl1 = L[i]; l2 = l1; l1 = yl; const v = (from + step * i) * hg; gl[i] += yl * v;
        const yr = b0 * (R[i] - xr2) + a1 * r1 + a2 * r2; xr2 = xr1; xr1 = R[i]; r2 = r1; r1 = yr; gr[i] += yr * v;
      }
      x[o] = l1; x[o + 1] = l2; x[o + 2] = r1; x[o + 3] = r2;
    }
  }

  bodyFx(p, q, notes, up, fall, heard, gl, gr) {
    const N = BLOCK, sr = this.sr, B = BODIES[p.body], x = p.x, ol = p.ol, or = p.or; ol.fill(0); or.fill(0);
    // exciter: mono grains plus breath noise that follows their level
    let ein = 0; const hp = 1 - TAU * 35 / sr;
    for (let i = 0; i < N; i++) {
      const v = (gl[i] + gr[i]) * .5; p.hpy = hp * (p.hpy + v - p.hpx); p.hpx = v;
      p.nenv += (Math.abs(v) - p.nenv) * .002; ein += gl[i] * gl[i] + gr[i] * gr[i];
      x[i] = p.hpy + (Math.random() * 2 - 1) * p.nenv * B.noise * 3;
    }
    ein /= N * 2;
    // hand notes to slots; notes that leave the chord keep ringing. If all slots ring, fade the quietest out first and take it then
    const rank = s => s.note === FREE ? 2 : s.dying ? 1 : 0;
    for (const s of p.slots) { s.on = s.note !== FREE && notes.includes(s.note - up) ? 1 : 0; s.taken = false; if (s.on) s.dying = false; else if (s.lvl < 1e-6) s.dying = true; }
    for (const m of notes) {
      const n = m + up; if (p.slots.some(s => s.note === n)) continue;
      let s = null; for (const c of p.slots) if (!c.on && !c.taken && (!s || rank(c) > rank(s) || rank(c) === rank(s) && c.lvl < s.lvl)) s = c;
      if (!s) break;
      s.taken = true; if (s.note !== FREE) { s.dying = true; continue; }
      s.note = n; s.slide = this.slides[m]; s.on = 1; s.ex = s.lvl = s.pd = s.lp = 0; s.fade = 1; s.dying = false; s.y.fill(0); s.dl.fill(0);
    }
    const ring = B.short ? Math.min(q.ring, .5) * .5 : q.ring, tone = q.tone, x1 = p.x1, x2 = p.x2;
    for (const s of p.slots) {
      if (s.note === FREE) continue;
      const f0 = s.fade; s.fade = clamp(f0 + (s.dying ? -FADE : FADE), 0, 1); const fs = (s.fade - f0) / N;
      s.vib += this.dt * TAU * (4.6 + p.i * .13); let lv = 0;
      const ex0 = s.ex; s.ex += (s.on - s.ex) * (s.on || p.moved ? ease(.02) : 1 - fall); const dex = (s.ex - ex0) / N;
      const hz = this.hertz(s.note, s.slide, heard) * (1 + (B.vowel ? .0035 : .0008) * Math.sin(s.vib));
      if (B.comb) {
        const per = clamp(sr / hz, 4, 4000), fb = Math.pow(10, -3 * per / (ring * sr)), c = clamp(.12 + tone * .85, .1, .97), pd1 = per - (1 - c) / c, pd0 = s.pd > 0 ? s.pd : pd1, pds = (pd1 - pd0) / N; s.pd = pd1;
        let lp = s.lp, w = s.w, ex = ex0;
        for (let i = 0; i < N; i++) {
          const pos = w - (pd0 + pds * i) + 8192, ip = Math.floor(pos), fr = pos - ip;
          const d = s.dl[ip & 4095] * (1 - fr) + s.dl[(ip + 1) & 4095] * fr;
          lp += c * (d - lp); ex += dex; const y = x[i] * ex * .3 + lp * fb; s.dl[w & 4095] = y; w++;
          const v = f0 + fs * i; ol[i] += y * v; or[i] += d * v; lv += y * y;
        }
        s.lp = lp; s.w = w & 0xffffff;
      } else for (let k = 0; k < PARTIALS; k++) {
        const f = hz * B.r[k]; if (f > sr * .42) { s.y[k * 2] = s.y[k * 2 + 1] = 0; continue; }
        const t60 = Math.max(.02, ring / (1 + k * B.damp * 3)), r = Math.exp(-6.91 / (t60 * sr)), a1 = 2 * r * Math.cos(TAU * f / sr), a2 = -r * r;
        let g = B.g[k] * Math.pow(.35 + tone * 1.1, k * .6);
        if (B.vowel) { const f1 = 500 + 260 * Math.sin(p.drift * .7), f2 = 1500 + 700 * Math.cos(p.drift * .43); g *= .25 + 1.6 * Math.exp(-Math.pow((f - f1) / 260, 2)) + 1.1 * Math.exp(-Math.pow((f - f2) / 420, 2)); }
        const b0 = (1 - r * r) * .5 * g * Math.sqrt(1 + t60 * 3), pl = k & 1 ? .35 : 1, pr = k & 1 ? 1 : .35;
        let y1 = s.y[k * 2], y2 = s.y[k * 2 + 1], xa = x1, xb = x2, ex = ex0;
        for (let i = 0; i < N; i++) {
          ex += dex; const y = b0 * ex * (x[i] - xb) + a1 * y1 + a2 * y2; xb = xa; xa = x[i]; y2 = y1; y1 = y;
          const v = y * (f0 + fs * i); ol[i] += v * pl; or[i] += v * pr; lv += y * y;
        }
        s.y[k * 2] = y1; s.y[k * 2 + 1] = y2;
      }
      s.lvl += (lv / N - s.lvl) * ease(.02); if (s.dying && s.fade <= 0) s.note = FREE;
    }
    p.x1 = x[N - 1]; p.x2 = x[N - 2];
    // make-up gain: match the body's loudness to what went in, but only while it is being played
    let eo = 0; for (let i = 0; i < N; i++) eo += ol[i] * ol[i] + or[i] * or[i];
    p.eIn += (ein - p.eIn) * ease(.01); p.eOut += (eo / N / 2 - p.eOut) * ease(.01); p.slowIn += (p.eIn - p.slowIn) * ease(.004);
    if (p.eIn > 1e-7 && p.eIn > p.slowIn * .5) { const t = clamp(Math.sqrt(p.eIn / (p.eOut + 1e-10)), .05, 14); p.agc += (t - p.agc) * ease(.012); }
    const d0 = p.bodyDry, w0 = p.bodyWet; p.bodyDry = Math.cos(p.amt * p.bg * Math.PI / 2); p.bodyWet = Math.sin(p.amt * p.bg * Math.PI / 2) * p.agc;
    for (let i = 0; i < N; i++) { const dg = d0 + (p.bodyDry - d0) * i / N, wg = w0 + (p.bodyWet - w0) * i / N; gl[i] = gl[i] * dg + ol[i] * wg; gr[i] = gr[i] * dg + or[i] * wg; }
  }

  // Space guard. For every player and band: how much energy sits at the same
  // stereo position? If it is much more than the loudest single player there,
  // turn the pile-up down, quieter players first. Then hold each band to a ceiling.
  guard(st, m) {
    const amt = m.guard, P = this.p;
    for (let b = 0; b < NB; b++) {
      let tot = 0; for (const p of P) tot += p.E[b] * Math.pow(10, p.db[b] / 10);
      const ceil = -19 - Math.max(0, b - 2) * 2.2, over = 10 * Math.log10(tot + 1e-12) - ceil;
      const bus = over > 0 ? -over * .65 : 0;
      for (const p of P) {
        let H = 0, mx = 0;
        for (const o of P) { const s = .22 + .3 * (p.w + o.w), d = (p.pan - o.pan) / s, e = o.E[b] * Math.exp(-d * d); H += e; if (e > mx) mx = e; }
        let db = 0;
        if (H > 1e-8 && p.E[b] > 1e-9) { const pile = 10 * Math.log10(H / (mx * 1.35)); if (pile > 0) db = -pile * (1 + 1.2 * (1 - Math.min(1, p.E[b] / mx))); }
        p.tdb[b] = clamp((db + bus) * amt, -18, 0);
      }
    }
  }

  report() {
    return { peak: this.peak, notes: this.notes, quiet: this.inEnv, players: this.p.map(p => ({ lev: p.level, pan: p.pan, lp: p.lp, hp: p.hp, w: p.w, dist: p.dist, notes: p.notes,
      E: Array.from(p.E, (e, b) => e * Math.pow(10, p.db[b] / 10)), db: Array.from(p.db) })) };
  }
}
