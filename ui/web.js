// Browser prototype: plays the engine itself, with test chords, a small synth on the keys, or a recording.
try { const s = JSON.parse(localStorage.getItem('future-orchestra-1')); if (s && s.S.players.length === 8) { S = s.S; S.bypass = false; S.macros = { ...MACROS, ...S.macros }; S.players = S.players.map(p => ({ ...BASE, ...p })); presetName = s.name === 'Future orchestra' ? 'Full orchestra' : s.name; } } catch {}
let ctx, node, source = 'chords', buf = null, bsrc = null, t0 = 0, segs = [], manual = null, fileName = '';
let held = new Set();
const KB = 'awsedftgyhujkolp', keyNote = e => { const i = KB.indexOf(e.key.toLowerCase()); return i < 0 || e.metaKey || e.ctrlKey ? null : 48 + i; };
addEventListener('keydown', e => { if (/SELECT|INPUT/.test(e.target.tagName)) return; const n = keyNote(e); if (n == null || e.repeat || source !== 'keys') return; held.add(n); sendKeys(); });
addEventListener('keyup', e => { const n = keyNote(e); if (n != null && held.delete(n)) sendKeys(); });
addEventListener('blur', () => { if (held.size) { held.clear(); sendKeys(); } });
function sendKeys() { const n = [...new Set([...latched, ...held])].sort((a, b) => a - b); if (source === 'keys' && n.length && !playing) start(); setChord(n, source === 'keys'); }
function setChord(n, synth) { showChord(n); if (node) node.port.postMessage({ chord: n, synth: synth ? n : [] }); }

let kept = null;
function store() { kept = copy({ S, presetName }); canRestore(presetName); say('Stored. Restore brings this back.'); }
function restore() { S = copy(kept.S); presetName = kept.presetName; buildAll(); say('Restored what you stored.'); }

// ---------- transport ----------
const PROG = [[48, 55, 60, 63, 67], [44, 51, 56, 60, 67], [41, 53, 56, 60, 63], [43, 50, 55, 58, 65]];
// Some embedded viewers have no AudioWorklet. Run the same engine on the page itself there.
function fallbackNode() {
  const s = el('script'); s.textContent = '{' + $('#dsp').textContent.split('class OrchestraNode')[0] + ';window.OrchestraEngine = Orchestra;}'; document.head.append(s);
  const o = new OrchestraEngine(ctx.sampleRate), n = ctx.createScriptProcessor(4096, 2, 2);
  n.port = { postMessage: d => { if (d.state) o.setState(copy(d.state)); if (d.chord) o.chord(d.chord); if (d.synth) o.synthChord(d.synth); } };
  n.onaudioprocess = e => { const a = e.inputBuffer, b = e.outputBuffer, c = [a.getChannelData(0), a.getChannelData(1), b.getChannelData(0), b.getChannelData(1)]; for (let i = 0; i < 4096; i += 128) o.process(...c.map(x => x.subarray(i, i + 128))); rep = o.report(); };
  return n;
}
async function loadWorklet() {
  if (!ctx.audioWorklet) return false;
  const code = $('#dsp').textContent;      // a page opened from disk may refuse one of these, so try both
  for (const url of [URL.createObjectURL(new Blob([code], { type: 'text/javascript' })), 'data:text/javascript;charset=utf-8,' + encodeURIComponent(code)]) { try { await ctx.audioWorklet.addModule(url); return true; } catch {} }
  return false;
}
async function start() {
  try {
    if (!ctx) {
      ctx = new AudioContext({ sampleRate: 48000 });
      if (!await loadWorklet()) node = fallbackNode(); else {
      node = new AudioWorkletNode(ctx, 'orchestra', { numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2] });
      node.port.onmessage = e => { rep = e.data; }; node.onprocessorerror = () => say('The sound engine stopped with an error. Reload the page.');
      }
      node.connect(ctx.destination); node.port.postMessage({ state: S });
    }
    await ctx.resume(); playing = true; $('#play').textContent = 'Stop'; begin();
  } catch (err) { say('Sound could not start: ' + err.message); }
}
function begin() {
  if (bsrc) { bsrc.stop(); bsrc = null; } t0 = ctx.currentTime; lastStep = -1;
  if (source === 'file' && buf) { bsrc = ctx.createBufferSource(); bsrc.buffer = buf; bsrc.loop = true; bsrc.connect(node); bsrc.start(); say(`Playing ${fileName}. The highlighted keys are the notes I detected; click keys to correct them.`); }
  else if (source === 'chords') say('Playing test chords. Drag the shapes, or solo a player to hear it alone.');
  else say('Click keys to hold notes, or play A W S E D F T G Y H U J K on your computer keyboard.');
  if (source === 'keys') sendKeys();
}
function stop() { playing = false; $('#play').textContent = 'Play'; if (bsrc) { bsrc.stop(); bsrc = null; } setChord([], true); say('Stopped. The room rings out.'); }
function setSource(s) { source = s; manual = null; document.querySelectorAll('#src button').forEach(b => b.setAttribute('aria-pressed', b.dataset.s === s)); if (s !== 'file') latched.clear(); if (s === 'file' && !buf) { $('#file').click(); say('Choose a recording, or drop one anywhere on this page.'); } setChord([], true); if (playing) begin(); }
let lastStep = -1;
setInterval(() => {
  if (!playing) return; const t = ctx.currentTime - t0;
  if (source === 'chords') { const k = Math.floor(t / 7); if (k !== lastStep) { lastStep = k; setChord(PROG[k % 4], true); } }
  else if (source === 'file' && buf && !manual) { const x = t % buf.duration; let k = 0; for (let i = 0; i < segs.length; i++) if (segs[i].t <= x) k = i; if (segs[k] && segs[k].notes.join() !== chordNow.join()) setChord(segs[k].notes, false); }
}, 40);
async function loadFile(f) {
  if (!f) return; say(`Reading ${f.name}…`);
  try {
    const b = await new OfflineAudioContext(2, 1, 48000).decodeAudioData(await f.arrayBuffer());
    const n = Math.min(b.length, 48000 * 180), x = new Float32Array(n), c0 = b.getChannelData(0), c1 = b.getChannelData(b.numberOfChannels > 1 ? 1 : 0); let e = 0; for (let i = 0; i < n; i++) { x[i] = (c0[i] + c1[i]) / 2; e = Math.max(e, Math.abs(c0[i]), Math.abs(c1[i])); }
    if (e < 1e-4) return say(`${f.name} is silent.`);
    const g = .4 / e; for (let c = 0; c < b.numberOfChannels; c++) { const d = b.getChannelData(c); for (let i = 0; i < d.length; i++) d[i] *= g; }
    segs = detectNotes(x, 48000); buf = b; fileName = f.name; setSource('file'); if (!playing) await start();
  } catch { say(`${f.name} could not be read as audio. WAV, AIFF, FLAC or MP3 should work.`); }
}
$('#play').onclick = () => playing ? stop() : source === 'file' && !buf ? $('#file').click() : start();
$('#src').onclick = e => e.target.dataset.s && setSource(e.target.dataset.s);
$('#load').onclick = () => $('#file').click(); $('#file').onchange = e => { loadFile(e.target.files[0]); e.target.value = ''; };
addEventListener('dragover', e => { e.preventDefault(); document.body.classList.add('drop'); }); addEventListener('dragleave', () => document.body.classList.remove('drop'));
addEventListener('drop', e => { e.preventDefault(); document.body.classList.remove('drop'); loadFile(e.dataTransfer.files[0]); });
const keyClick = n => { if (source === 'chords') setSource('keys'); if (source === 'file' && !manual) { manual = true; latched = new Set(chordNow); } latched.has(n) ? latched.delete(n) : latched.add(n); if (source === 'file') say('Players now follow your notes. Press Recording to go back to the detected ones.'); sendKeys(); };
const holdKeys = n => { if (source === 'chords') setSource('keys'); if (source === 'file') manual = true; latched = new Set(n); sendKeys(); };      // from the Tonnetz
const persist = () => { if (node) node.port.postMessage({ state: S }); try { localStorage.setItem('future-orchestra-1', JSON.stringify({ S, name: presetName })); } catch {} };
say('Press Play to hear the test chords.');
links.querySelectorAll('a').forEach(a => { a.target = '_blank'; a.rel = 'noopener'; });      // the music plays on
