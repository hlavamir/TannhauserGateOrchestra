// Live chord detection, for when no MIDI reaches the plugin. Same note scoring as
// ui/detect.js; instead of looking at a finished recording it keeps a running
// confidence per note and reports a chord once it has settled.
#pragma once
#include "engine.h"

namespace fo {

class Listener {
  public:
    NoteList chord;
    // tuned on 36 synthetic chords with a soft, a bright and a slow synth sound: 170 of 171 notes, none wrong, 0.8 s on average
    float rise = .3f, keep = .28f, take = .6f, cut = .42f, octave = .75f; int settle = 1;
    void prepare(double sampleRate) {
        dec = std::max(1, (int)std::lround(sampleRate / 48000)); sr = sampleRate / dec; hop = (int)(sr * .085);
        ring.assign(N, 0); re.assign(N, 0); im.assign(N, 0); mag.assign(N / 2, 0); win.resize(N); cs.resize(N / 2); sn.resize(N / 2);
        for (int i = 0; i < N; i++) win[i] = (float)(.5 - .5 * std::cos(TAU * i / N));
        for (int i = 0; i < N / 2; i++) { cs[i] = (float)std::cos(TAU * i / N); sn[i] = (float)-std::sin(TAU * i / N); }
        w = 0; since = 0; acc = 0; an = 0; loud = 0; still = 0; silent = 99; chord.n = cand.n = 0; std::fill(conf, conf + 128, 0.f); stage = 0;
    }
    // Returns true when the chord changed.
    bool push(const float* l, const float* r, int n) {
        for (int i = 0; i < n; i++) {
            acc += (l[i] + r[i]) * .5f; if (++an < dec) continue;
            ring[w] = acc / dec; w = (w + 1) & (N - 1); acc = 0; an = 0; since++;
        }
        if (!stage && since >= hop) { since = 0; stage = 1; }
        // About 40 small portions, two per 2.7 ms: one big calculation could make a small audio buffer late.
        bool changed = false; budget = std::min(8., budget + n / (sr * dec) / .00134);
        while (stage && budget >= 1) { budget--; changed |= work(); }
        return changed;
    }

  private:
    static constexpr int N = 16384;
    double sr = 48000, loud = 0; int dec = 1, hop = 4096, w = 0, since = 0, an = 0, still = 0, silent = 99; float acc = 0, conf[128];
    std::vector<float> ring, re, im, mag, win, cs, sn; NoteList cand;

    float at(double f) const { const double c = f * N / sr; const int a = std::max(1, (int)std::lround(c * .985)), b = std::min(N / 2 - 1, (int)std::lround(c * 1.015)); float m = 0; for (int i = a; i <= b; i++) m = std::max(m, mag[i]); return m; }
    void wipe(double f, float k) { const double c = f * N / sr; const int a = std::max(0, (int)std::floor(c * .975) - 1), b = std::min(N / 2 - 1, (int)std::ceil(c * 1.025) + 1); for (int i = a; i <= b; i++) mag[i] *= k; }

    int stage = 0, start = 0; double budget = 0, er = 0, first = 0; bool got[128];
    static constexpr int COPY = 4, FFT = 14 * 2, MAG = 4, NOTES = 6;
    // One portion of the analysis. Returns true when the chord changed.
    bool work() {
        int s = stage++ - 1;
        if (s < COPY) { if (!s) { start = w; er = 0; } for (int i = s * N / COPY; i < (s + 1) * N / COPY; i++) { const float v = ring[(start + i) & (N - 1)]; if (i >= N * 3 / 4) er += v * v; re[i] = v * win[i]; im[i] = 0; } return s == COPY - 1 && judge(); }
        if ((s -= COPY) < FFT) { fft(s); return false; }
        if ((s -= FFT) < MAG) { const int top = std::min(N / 2, (int)(11500. * N / sr)); for (int i = s * top / MAG; i < (s + 1) * top / MAG; i++) mag[i] = std::pow(re[i] * re[i] + im[i] * im[i], .3f); if (!s) std::fill(got, got + 128, false); return false; }
        s -= MAG; if (search(s) && s < NOTES - 1) return false;
        stage = 0; return decide();
    }
    bool judge() {                                                  // is anything being played?
        const double rms = std::sqrt(er / (N / 4)); loud = std::max(rms, loud * .995);
        if (rms < 2e-4 || rms < loud * .03) {
            stage = 0;
            if (++silent == 6) { std::fill(conf, conf + 128, 0.f); cand.n = 0; if (chord.n) { chord.n = 0; return true; } }
            return false;
        }
        silent = 0; return false;
    }
    bool search(int n) {                                            // the strongest note left; false when there is none
            double best = 0; int bm = 0;
            for (int m = 33; m <= 88; m++) {
                const double f = mtof(m), h1 = at(f); double v = h1 * 1.2; for (int h = 2; h <= 5; h++) v += at(f * h) * .55 / h;
                if (std::max(at(f * 1.0595), at(f / 1.0595)) > h1 * 1.15) v *= .5;
                if (v > best) { best = v; bm = m; }
            }
            if (!n) first = best;
            if (best < first * cut) return false;
            got[bm] = true; const double f = mtof(bm); wipe(f, .05f); for (int h = 2; h <= 8; h++) wipe(f * h, octave);
            return true;
    }
    bool decide() {
        NoteList now; now.n = 0;
        for (int m = 33; m <= 88; m++) { conf[m] += ((got[m] ? 1.f : 0.f) - conf[m]) * rise; if (conf[m] > (chord.has(m) ? keep : take)) now.v[now.n++] = m; }
        still = now == cand ? still + 1 : 0; cand = now;            // wait until the picture has settled
        if (still < settle || !now.n || now == chord) return false;
        chord = now; return true;
    }
    void fft(int s) {                                               // half a pass at a time
        if (!s) for (int i = 1, j = 0; i < N; i++) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(re[i], re[j]); }
        {
            const int len = 2 << (s / 2), h = len >> 1, st = N / len, half = s & 1;
            const int i0 = len < N ? half * N / 2 : 0, i1 = len < N ? i0 + N / 2 : N, k0 = len < N ? 0 : half * h / 2, k1 = len < N ? h : k0 + h / 2;
            for (int i = i0; i < i1; i += len) for (int k = k0; k < k1; k++) {
                const float c = cs[k * st], d = sn[k * st]; const int a = i + k, b = a + h; const float tr = re[b] * c - im[b] * d, ti = re[b] * d + im[b] * c;
                re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
            }
        }
    }
};

}  // namespace fo
