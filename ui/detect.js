// Guess the chord notes in a recording. Good enough to tune the players; not a transcription.
function detectNotes(x, sr) {
  const N = 16384, hop = Math.floor(sr * .25), win = new Float32Array(N), out = [];
  for (let i = 0; i < N; i++) win[i] = .5 - .5 * Math.cos(2 * Math.PI * i / N);
  const cos = new Float64Array(N / 2), sin = new Float64Array(N / 2);
  for (let i = 0; i < N / 2; i++) { cos[i] = Math.cos(2 * Math.PI * i / N); sin[i] = -Math.sin(2 * Math.PI * i / N); }
  const re = new Float64Array(N), im = new Float64Array(N), mag = new Float64Array(N / 2);
  const frames = [], rmsv = [];
  for (let s = 0; s < x.length; s += hop) {
    let e = 0;
    for (let i = 0; i < N; i++) { const v = x[s + i - N / 2] || 0; e += v * v; re[i] = v * win[i]; im[i] = 0; }
    rmsv.push(Math.sqrt(e / N));
    for (let i = 1, j = 0; i < N; i++) { let b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { const t = re[i]; re[i] = re[j]; re[j] = t; } }
    for (let len = 2; len <= N; len <<= 1) { const h = len >> 1, st = N / len;
      for (let i = 0; i < N; i += len) for (let k = 0; k < h; k++) { const c = cos[k * st], d = sin[k * st], a = i + k, b = a + h, tr = re[b] * c - im[b] * d, ti = re[b] * d + im[b] * c; re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti; } }
    for (let i = 0; i < N / 2; i++) mag[i] = Math.pow(re[i] * re[i] + im[i] * im[i], .3);
    const at = f => { const c = f * N / sr, a = Math.max(1, Math.round(c * .985)), b = Math.min(N / 2 - 1, Math.round(c * 1.015)); let m = 0; for (let i = a; i <= b; i++) if (mag[i] > m) m = mag[i]; return m; };
    const wipe = (f, k) => { const c = f * N / sr, a = Math.max(0, Math.floor(c * .975) - 1), b = Math.min(N / 2 - 1, Math.ceil(c * 1.025) + 1); for (let i = a; i <= b; i++) mag[i] *= k; };
    const got = []; let first = 0;
    for (let n = 0; n < 6; n++) {
      let best = 0, bm = 0;
      for (let m = 33; m <= 88; m++) { const f = 440 * Math.pow(2, (m - 69) / 12), h1 = at(f); let v = h1 * 1.2; for (let h = 2; h <= 5; h++) v += at(f * h) * .55 / h; const up = Math.max(at(f * 1.0595), at(f / 1.0595)); if (up > h1 * 1.15) v *= .5; if (v > best) { best = v; bm = m; } }
      if (!n) first = best; if (best < first * .5) break;
      got.push(bm); const f = 440 * Math.pow(2, (bm - 69) / 12); wipe(f, .05); for (let h = 2; h <= 8; h++) wipe(f * h, .45);
    }
    frames.push(got);
  }
  // Find chord changes by comparing the second before with the second after,
  // then keep the notes that hold for a good part of each section.
  const loud = Math.max(...rmsv, 1e-9), F = frames.length, on = rmsv.map(v => v > loud * .06);
  const hist = (a, b) => { const c = {}; for (let i = Math.max(0, a); i < Math.min(F, b); i++) if (on[i]) for (const n of frames[i]) c[n] = (c[n] || 0) + 1; return c; };
  const D = frames.map((_, i) => { const a = hist(i - 4, i), b = hist(i, i + 4); let lo = 0, hi = 0; for (const n of new Set([...Object.keys(a), ...Object.keys(b)])) { lo += Math.min(a[n] || 0, b[n] || 0); hi += Math.max(a[n] || 0, b[n] || 0); } return hi ? 1 - lo / hi : 0; });
  const cuts = [0];
  for (let i = 1; i < F; i++) {
    if (on[i] !== on[i - 1]) { if (i - cuts[cuts.length - 1] >= 2) cuts.push(i); else cuts[cuts.length - 1] = Math.max(i, 0); continue; }
    if (D[i] > .5 && D[i] === Math.max(...D.slice(Math.max(0, i - 3), i + 4)) && i - cuts[cuts.length - 1] >= 4) cuts.push(i);
  }
  const segs = [];
  cuts.forEach((a, k) => {
    const b = k + 1 < cuts.length ? cuts[k + 1] : F, c = hist(a, b); let act = 0; for (let i = a; i < b; i++) act += on[i] ? 1 : 0;
    const notes = act < (b - a) * .5 ? [] : Object.keys(c).map(Number).filter(n => c[n] >= Math.max(1, act * .22)).sort((x, y) => x - y);
    const last = segs[segs.length - 1];
    if (last && last.notes.length && notes.length) { const both = notes.filter(n => last.notes.includes(n)).length, all = new Set([...notes, ...last.notes]).size; if (both / all >= .65) { last.notes = [...new Set([...notes, ...last.notes])].sort((x, y) => x - y); return; } }
    if (!last || last.notes.join() !== notes.join()) segs.push({ t: k ? Math.max(0, a * hop / sr - .05) : 0, notes });
  });
  return segs;
}
