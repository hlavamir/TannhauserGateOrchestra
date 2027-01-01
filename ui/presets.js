// Seats: who plays what. Shared by the interface and the offline test.
const NAMES = ['Floor', 'Low brass', 'Cellos', 'Voices', 'Metal', 'Glass', 'High strings', 'Air'];
const BASE = { on: true, solo: false, level: .7, notes: 'all', octave: 0, body: 'none', amount: .6, ring: 1.5, tone: .5,
  size: 220, density: 4, delay: .1, spray: .15, reverse: 0, feedback: 0, hp: 40, lp: 6000, res: .1, lfoRate: .1, lfoDepth: .3,
  pan: 0, width: .4, panRate: .06, panDepth: 0, distance: .35, swell: 1, decay: 1, sus: 1, release: 4, entry: 0, drift: .2, ampRate: .06, wanderTime: 4, wanderSync: 1, wanderBeat: 5, wanderChance: 1, wanderOrder: 'random', arp: 0 };
const ROAM = { wanderSync: 0, wanderBeat: 8, wanderChance: .75 };      // a wandering player in a setup takes its time
const MACROS = { alien: 0, motion: 0, swell: 0, distance: 0, room: 5, guard: .7, mix: 1, volume: .8, film: .8 };
// The instrument inside. Belongs to the plugin only; choosing a setup leaves it alone.
const SOUND = { sound: 'synth', wave: 'saw', wave2: 'square', pitch2: -12, detune: 12, blend: .35, sub: .25, noise: 0, synCut: 1800, synRes: .15, synEnv: 1.5, synA: .03, synD: 1.5, synS: .75, synR: .6, synVel: .5, synLevel: .8,
  root: 60, tune: 0, start: 0, end: 1, loop: 1, loopAt: .3, smpCut: 18000, smpRes: 0, smpEnv: 0, smpA: .005, smpD: 1, smpS: 1, smpR: .4, smpVel: .5, smpLevel: .8,
  glide: .01, bendRange: 2,
  // the LFOs. Each starts with another shape and speed
  l1Shape: 'sine', l1Rate: .2, l1Sync: 0, l1Beat: 8, l1Both: 1, l2Shape: 'tri', l2Rate: .07, l2Sync: 0, l2Beat: 10, l2Both: 1, l3Shape: 'noise', l3Rate: .5, l3Sync: 0, l3Beat: 7, l3Both: 1, l4Shape: 'random', l4Rate: 2, l4Sync: 1, l4Beat: 5, l4Both: 1,
  // the macros: value and polarity
  ...Object.fromEntries([1, 2, 3, 4, 5, 6, 7, 8].flatMap(k => [['u' + k, 0], [`u${k}Both`, 0]])) };
const mk = (macros, rows) => ({ macros: { ...MACROS, ...macros }, bypass: false, players: rows.map((r, i) => ({ ...BASE, lfoRate: [.05, .07, .09, .06, .12, .15, .11, .08][i], panRate: [.03, .05, .04, .035, .07, .09, .06, .045][i], ampRate: [.035, .043, .051, .059, .067, .075, .083, .091][i], ...(r.notes === 'wander' ? ROAM : {}), release: r.notes === 'low' ? 2.5 : BASE.release, ...r })) }); // different LFO speeds, so nobody moves in lockstep
const PRESETS = {
  'Full orchestra': mk({}, [
    { notes: 'low', octave: -1, body: 'string', amount: .5, ring: 3, tone: .25, hp: 30, lp: 260, width: .1, distance: .1, swell: 1.6, size: 400, level: .74 },
    { notes: 'low', body: 'choir', amount: .5, tone: .6, hp: 80, lp: 900, res: .25, lfoDepth: .7, lfoRate: .07, pan: .4, width: .2, distance: .3, swell: 3 },
    { notes: 'mid', body: 'string', amount: .75, ring: 2.5, tone: .5, hp: 120, lp: 2200, pan: .62, width: .2, distance: .3, swell: 1.5, drift: .35 },
    { notes: 'all', body: 'choir', amount: .85, ring: .8, tone: .7, hp: 250, lp: 3800, pan: 0, width: .9, distance: .75, swell: 4.2, size: 350, spray: .4 },
    { notes: 'wander', body: 'metal', amount: .85, ring: 4, tone: .6, hp: 300, lp: 5200, pan: -.6, width: .25, distance: .4, swell: 1.8, panDepth: .15, drift: .5 },
    { notes: 'high', octave: 1, body: 'glass', amount: .9, ring: 3.5, tone: .5, hp: 600, lp: 8000, pan: .75, width: .2, distance: .5, swell: 2.2, delay: .35, feedback: .3, panDepth: .2, drift: .55, level: .62 },
    { notes: 'high', octave: 1, body: 'string', amount: .7, ring: 1.6, tone: .8, hp: 400, lp: 6500, pan: -.35, width: .3, distance: .45, swell: 3.6, drift: .4, level: .62 },
    { notes: 'all', octave: 2, body: 'breath', amount: .6, tone: .8, hp: 2200, lp: 13000, width: 1, distance: .8, swell: 5.7, size: 120, density: 6, spray: .8, reverse: .3, drift: .6, level: .55 },
  ]),
  'Bowed metal': mk({ room: 7 }, [
    { notes: 'low', octave: -1, body: 'metal', amount: .5, ring: 6, tone: .2, hp: 30, lp: 320, width: .1, distance: .2, swell: 2.5 },
    { notes: 'low', body: 'metal', amount: .9, ring: 5, tone: .4, hp: 90, lp: 1400, pan: -.5, width: .2, swell: 3.5 },
    { notes: 'mid', body: 'metal', amount: .95, ring: 6, tone: .7, hp: 200, lp: 5000, pan: .5, width: .2, swell: 2.5, drift: .5 },
    { notes: 'all', body: 'string', amount: .8, ring: 4, tone: .35, hp: 150, lp: 1800, width: .8, distance: .7, swell: 3 },
    { notes: 'wander', body: 'metal', amount: 1, ring: 7, tone: .8, hp: 400, lp: 8000, pan: -.8, width: .15, swell: 2.1, drift: .6, panDepth: .2 },
    { notes: 'wander', octave: 1, body: 'metal', amount: 1, ring: 6, tone: .6, hp: 700, lp: 9000, pan: .85, width: .15, distance: .5, swell: 2.7, drift: .7, level: .6 },
    { notes: 'high', octave: 1, body: 'glass', amount: .8, ring: 5, hp: 800, lp: 9000, pan: .2, width: .3, distance: .6, swell: 3.7, feedback: .35, delay: .5, level: .55 },
    { notes: 'all', octave: 1, body: 'metal', amount: .9, ring: 3, tone: .9, hp: 2500, lp: 12000, width: 1, distance: .85, swell: 4, spray: 1, reverse: .5, level: .5 },
  ]),
  'Glass choir': mk({ room: 8 }, [
    { notes: 'low', octave: -1, body: 'choir', amount: .4, hp: 30, lp: 350, width: .1, distance: .2, swell: 2.5, level: .72 },
    { notes: 'low', body: 'choir', amount: .9, tone: .7, hp: 90, lp: 1600, pan: -.45, width: .25, distance: .5, swell: 3 },
    { notes: 'mid', body: 'choir', amount: .95, tone: .8, hp: 200, lp: 3500, pan: .45, width: .25, distance: .5, swell: 3.3 },
    { notes: 'high', body: 'choir', amount: .95, tone: .9, hp: 300, lp: 5000, pan: -.15, width: .3, distance: .5, swell: 4.4, drift: .4 },
    { notes: 'wander', octave: 1, body: 'glass', amount: .95, ring: 4, hp: 500, lp: 8000, pan: -.75, width: .2, swell: 1.3, delay: .3, feedback: .4, drift: .5, level: .6 },
    { notes: 'high', octave: 1, body: 'glass', amount: .95, ring: 5, tone: .4, hp: 600, lp: 8000, pan: .75, width: .2, swell: 2.1, delay: .5, feedback: .45, drift: .5, level: .6 },
    { notes: 'all', octave: 1, body: 'breath', amount: .7, hp: 900, lp: 7000, width: .9, distance: .8, swell: 5, level: .6 },
    { notes: 'all', octave: 2, body: 'glass', amount: .8, ring: 3, hp: 2500, lp: 14000, width: 1, distance: .9, swell: 6.5, spray: 1, level: .5 },
  ]),
  'Slow brass': mk({ room: 4 }, [
    { notes: 'low', octave: -1, hp: 28, lp: 240, res: .2, width: .05, distance: .1, swell: 2, level: .8, body: 'string', amount: .3 },
    { notes: 'low', hp: 60, lp: 500, res: .35, lfoRate: .05, lfoDepth: 1.3, pan: .35, width: .2, swell: 3.3, level: .75 },
    { notes: 'mid', hp: 90, lp: 800, res: .35, lfoRate: .06, lfoDepth: 1.4, pan: .7, width: .2, swell: 4.3 },
    { notes: 'high', hp: 140, lp: 1200, res: .35, lfoRate: .045, lfoDepth: 1.3, pan: -.4, width: .2, swell: 4.7 },
    { notes: 'all', octave: -1, hp: 60, lp: 700, res: .3, lfoRate: .08, lfoDepth: 1.2, pan: -.7, width: .3, distance: .5, swell: 5.8, level: .65 },
    { notes: 'all', body: 'choir', amount: .5, hp: 300, lp: 2500, width: .9, distance: .8, swell: 5.5, level: .6 },
    { notes: 'high', octave: 1, body: 'breath', amount: .5, hp: 700, lp: 4000, pan: .1, width: .4, distance: .7, swell: 7.4, level: .5 },
    { on: false, notes: 'all', octave: 2, body: 'breath', hp: 2500, lp: 12000, width: 1, distance: .9, swell: 4, level: .45 },
  ]),
  'Broken tape': mk({ room: 5 }, [
    { notes: 'low', octave: -1, hp: 30, lp: 300, width: .1, distance: .1, size: 600, spray: .5, level: .74 },
    { notes: 'all', octave: -1, hp: 80, lp: 1100, res: .3, pan: -.4, width: .4, size: 500, density: 2, spray: 1.2, reverse: .5, swell: .3, lfoDepth: 1 },
    { notes: 'wander', body: 'string', amount: .6, ring: 1, hp: 200, lp: 3000, pan: .6, width: .2, size: 90, density: 2, delay: .25, feedback: .6, swell: .1, drift: .7 },
    { notes: 'all', hp: 250, lp: 2500, width: .8, distance: .6, size: 700, density: 2, reverse: 1, spray: 1.5, swell: .5, level: .65 },
    { notes: 'high', octave: 1, body: 'glass', amount: .6, ring: 1, hp: 500, lp: 6000, pan: -.8, width: .15, size: 60, density: 1.5, delay: .45, feedback: .65, swell: .05, drift: .8, panDepth: .3, level: .6 },
    { notes: 'wander', octave: 1, hp: 500, lp: 5000, res: .4, lfoRate: .6, lfoDepth: 1.2, pan: .85, width: .15, size: 45, density: 1.5, delay: .7, feedback: .6, swell: .05, drift: .8, level: .6 },
    { notes: 'all', octave: 1, body: 'breath', amount: .5, hp: 900, lp: 7000, width: .9, distance: .7, size: 160, reverse: .6, spray: 1, swell: 1, level: .55 },
    { notes: 'all', octave: 2, hp: 2500, lp: 12000, width: 1, distance: .8, size: 40, density: 3, spray: 1.5, reverse: .5, swell: 2, drift: .7, level: .45 },
  ]),
};
