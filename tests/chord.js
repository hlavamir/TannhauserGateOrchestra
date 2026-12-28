// Are chords named the way a musician would?
const chordName = new Function(require('fs').readFileSync(__dirname + '/../ui/chord.js', 'utf8') + ';return chordName')();
const T = { '48 55 60 63 67': 'Cm', '44 51 56 60 67': 'A♭maj7', '41 53 56 60 63': 'Fm7', '43 50 55 58 65': 'Gm7', '46 53 58 62 69': 'B♭maj7', '60 64 67': 'C', '64 67 72': 'C/E', '55 60 64': 'C/G', '57 60 64': 'Am', '60 64 69': 'Am/C', '60 64 67 69': 'C6', '57 60 64 67': 'Am7', '64 67 69 72': 'Am7/E',
  '60 62 67': 'Csus2', '55 60 62': 'Gsus4', '60 63 66 69': 'Cdim7', '63 66 69 72': 'E♭dim7', '60 64 68': 'Caug', '60 63 66 70': 'Cm7♭5', '51 54 58 60': 'E♭m6', '48 58 64': 'C7', '48 58 63': 'Cm7', '48 59 64': 'Cmaj7', '48 58 63 62': 'Cm9', '48 55 58 62 63 65': 'Cm11', '50 60 64 67': 'D9sus4', '55 53 57 60 64': 'Fmaj9', '49 53 56': 'D♭', '49 52 56': 'C♯m', '56 59 63': 'G♯m', '59 63 56': 'G♯m',
  '54 58 61': 'F♯', '52 56 58 61': 'B♭m7♭5/E', '48 55': 'C5', '55 60': 'C5', '48 60': '', '60': '', '': '', '60 61 62': '', '60 64': '', '51 56 60': 'A♭/E♭', '53 55 59 62': 'G7/F', '60 65 68': 'Fm/C', '52 57 61': 'A/E', '49 57 64': 'A/C♯', '54 62 69': 'D/F♯', '48 64 67 71 74': 'Cmaj9', '48 53 58 63': 'Cm11', '50 57 60 64 65': 'Dm9', '48 56 59 63': 'G♯m/C' };
let bad = 0, n = 0; for (const k in T) { n++; const is = chordName(k ? k.split(' ').map(Number) : []); if (is !== T[k]) { bad++; console.log(`FAIL  ${k} is called "${is}", not "${T[k]}"`); } }
// moving a chord up by a semitone twelve times must keep its kind
for (let t = 0; t < 12; t++) { const q = chordName([48, 63, 67, 70, 74].map(x => x + t)); if (!/^[A-G][♭♯]?m9$/.test(q)) { bad++; console.log('FAIL ', t, q); } }
console.log(bad ? 'FAIL  chord names' : `ok    ${n} chords are named as expected`); process.exit(bad ? 1 : 0);
