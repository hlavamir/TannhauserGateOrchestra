// Names the chord made by some MIDI notes, for example Cm9 or A♭maj7/C, and gives its Camelot code, for example 5A. Both are '' if it is no chord it knows.
const CHORDS = [      // name, semitones above the root, how unlikely a reading it is, minor?
  ['', [0, 4, 7], 0], ['m', [0, 3, 7], 0, 1], ['dim', [0, 3, 6], .2, 1], ['aug', [0, 4, 8], .2], ['sus4', [0, 5, 7], .5], ['sus2', [0, 2, 7], .8],
  ['7', [0, 4, 7, 10], .6], ['maj7', [0, 4, 7, 11], .6], ['m7', [0, 3, 7, 10], .6, 1], ['m(maj7)', [0, 3, 7, 11], .8, 1], ['m7♭5', [0, 3, 6, 10], .7, 1], ['dim7', [0, 3, 6, 9], .5, 1], ['dim(maj7)', [0, 3, 6, 11], 1.6, 1],
  ['6', [0, 4, 7, 9], 1.2], ['m6', [0, 3, 7, 9], 1.2, 1], ['6/9', [0, 2, 4, 7, 9], 1.3], ['m6/9', [0, 2, 3, 7, 9], 1.4, 1],
  ['7sus4', [0, 5, 7, 10], 1], ['9sus4', [0, 2, 5, 7, 10], 1.2], ['13sus4', [0, 2, 5, 7, 9, 10], 1.6], ['7♭5', [0, 4, 6, 10], 1.3], ['7♯5', [0, 4, 8, 10], 1.2], ['maj7♭5', [0, 4, 6, 11], 1.4], ['maj7♯5', [0, 4, 8, 11], 1.2],
  ['add9', [0, 2, 4, 7], .9], ['m(add9)', [0, 2, 3, 7], .9, 1], ['add11', [0, 4, 5, 7], 1.2], ['m(add11)', [0, 3, 5, 7], 1.2, 1],
  ['9', [0, 2, 4, 7, 10], .8], ['maj9', [0, 2, 4, 7, 11], .8], ['m9', [0, 2, 3, 7, 10], .8, 1], ['m(maj9)', [0, 2, 3, 7, 11], 1, 1], ['m9♭5', [0, 2, 3, 6, 10], 1.2, 1], ['7♭9', [0, 1, 4, 7, 10], 1.2], ['7♯9', [0, 3, 4, 7, 10], 1.2], ['7♯11', [0, 4, 6, 7, 10], 1.4], ['9♯11', [0, 2, 4, 6, 7, 10], 1.5], ['maj7♯11', [0, 4, 6, 7, 11], 1.3], ['maj9♯11', [0, 2, 4, 6, 7, 11], 1.4],
  ['11', [0, 2, 4, 5, 7, 10], 1.5], ['m11', [0, 2, 3, 5, 7, 10], 1.1, 1], ['m11', [0, 3, 5, 7, 10], 1.1, 1], ['maj11', [0, 2, 4, 5, 7, 11], 1.6],
  ['13', [0, 2, 4, 7, 9, 10], 1.4], ['13', [0, 4, 7, 9, 10], 1.4], ['maj13', [0, 2, 4, 7, 9, 11], 1.4], ['maj13', [0, 4, 7, 9, 11], 1.4], ['m13', [0, 2, 3, 7, 9, 10], 1.5, 1], ['m13', [0, 3, 7, 9, 10], 1.5, 1], ['m13', [0, 2, 3, 5, 7, 9, 10], 1.6, 1], ['5', [0, 7], 0],
].flatMap(([name, notes, cost, minor]) => { const has = n => notes.includes(n), c = { name, minor, cost, side: !has(7) ? '' : has(4) ? 'B' : has(3) ? 'A' : '', key: notes.join() }, bare = notes.filter(n => n !== 7); return notes.length > 3 && bare.length < notes.length ? [c, { ...c, cost: cost + 1.5, key: bare.join() }] : [c]; });      // from four notes on, the fifth is often left out
const ROOTS = [['C', 'D♭', 'D', 'E♭', 'E', 'F', 'F♯', 'G', 'A♭', 'A', 'B♭', 'B'], ['C', 'C♯', 'D', 'E♭', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'B♭', 'B']];      // usual names of major and minor roots
const STEPS = [0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6], WHITE = [0, 2, 4, 5, 7, 9, 11];
function spell(root, up) {      // the note some semitones above a named root, so that a third above C♯m is E and not F♭
  const letter = 'CDEFGAB'.indexOf(root[0]), pc = WHITE[letter] + (root[1] === '♭' ? -1 : root[1] === '♯' ? 1 : 0) + up, to = (letter + STEPS[up]) % 7, off = ((pc - WHITE[to]) % 12 + 18) % 12 - 6;
  const name = 'CDEFGAB'[to] + ['♭', '', '♯'][off + 1]; return Math.abs(off) > 1 || ['C♭', 'F♭', 'E♯', 'B♯'].includes(name) ? ROOTS[0][(pc + 12) % 12] : name;
}
// The Camelot wheel goes round in fifths: 8B is C major, 9B is G major, and 8A is A minor, the relative minor of C. Its codes stand for keys, so a chord gets the
// code of the key it is the home chord of. Only chords with a plain major or minor triad have one: not sus, dim, aug or a bare fifth.
const camelot = (root, side) => side && ((root + (side === 'A' ? 3 : 0)) * 7 + 7) % 12 + 1 + side;
function readChord(notes) {
  const low = Math.min(...notes) % 12, pcs = [...new Set(notes.map(n => n % 12))]; let best = null;
  const read = (set, extra) => { for (const r of set) { const key = set.map(n => (n - r + 12) % 12).sort((a, b) => a - b).join(); for (const c of CHORDS) if (c.key === key) { const cost = c.cost + (r === low ? 0 : 2) + extra; if (!best || cost < best.cost) best = { r, c, cost }; } } };
  if (pcs.length < 2) return { name: '', code: '' };
  read(pcs, 0); if (!best && pcs.length > 3) read(pcs.filter(n => n !== low), 1);      // a chord over a bass note of its own
  if (!best) return { name: '', code: '' };
  const root = ROOTS[best.c.minor ? 1 : 0][best.r]; return { name: root + best.c.name + (best.r === low || best.c.name === '5' ? '' : '/' + spell(root, (low - best.r + 12) % 12)), code: camelot(best.r, best.c.side), root: best.r, of: root };
}
