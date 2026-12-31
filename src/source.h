// The instrument inside: a small subtractive synth and a small sampler that can stand in for the audio input.
// Both feed the players exactly like sound from outside does. Nothing in here allocates while playing.
// The sound does not depend on how a block is cut into pieces: slow changes follow each voice's own clock.
#pragma once
#include "engine.h"
#include <string>

namespace fo {

enum Sound { kExternal, kSynth, kSampler };
enum Wave { kSaw, kSquare, kTri, kSine };

struct Sample { std::vector<float> l, r; double sr = 48000; };      // stereo, evened out in loudness
struct Shape { double cut = 18000, res = 0, env = 0, a = .01, d = 1, s = 1, r = .4, vel = .5, level = .8; };      // filter, envelope, output
struct SourceSet {
    int sound = kExternal, wave = kSaw, wave2 = kSquare, pitch2 = -12, root = 60;
    double detune = 12, mix = .35, sub = .25, noise = 0, tune = 0, start = 0, end = 1, loopAt = .3, glide = 0, from = 0; bool loop = true;      // glide in seconds, 0 = off. from: where a new note begins, start: where the recording does
    Shape syn, smp;
};

class Source {
  public:
    static constexpr int NV = 32, POLY = 16, STEP = 16;      // voices in memory, voices sounding, samples between filter updates
    void prepare(double rate, uint32_t seed) {
        sr = rate; rnd.s = seed; count = 0; for (auto& x : v) x = V(); swapping = false; before.n = latest.n = 0; time = 0; struck = INT64_MIN / 2; bend(1, 1, 1);
        soft = 1 - std::exp(-1 / (.004 * sr)); quick = 1 / (.012 * sr);
    }
    const Sample* sample() const { return smp; }
    // A new sample waits until the voices still playing the old one have faded.
    bool swap(const Sample* s) {
        swapping = true; bool busy = false; for (auto& x : v) if (x.note >= 0 && x.kind == kSampler) { x.kill = true; busy = true; }
        if (busy) return false;
        smp = s; swapping = false; return true;
    }
    bool active() const { for (auto& x : v) if (x.note >= 0) return true; return false; }
    void only(int sound) { for (auto& x : v) if (x.note >= 0 && x.kind != sound) x.kill = true; }      // the other source was chosen
    // The pitch wheel: how the pitch factor moves during the next n samples.
    void bend(double from, double to, int n) { bent = from; bending = (to - from) / n; }
    // Returns how many semitones away from its pitch the note starts, if it glides.
    double on(int note, double vel, const SourceSet& st) {
        if (st.sound == kExternal || (st.sound == kSampler && (!smp || swapping || smp->l.size() < 8))) return 0;
        V *b = nullptr, *old = nullptr; int n = 0;
        for (auto& x : v) { if (x.note < 0) { b = b ? b : &x; continue; } if (x.kill) continue; if (x.note == note && x.held) x.held = false; n++; if (!old || (x.held < old->held) || (x.held == old->held && x.born < old->born)) old = &x; }
        if (n >= POLY && old) old->kill = true;
        if (!b) { b = &v[0]; for (auto& x : v) if (x.fade * x.e < b->fade * b->e) b = &x; }
        *b = V(); b->note = note; b->held = true; b->kind = st.sound; b->vel = vel; b->born = ++count;
        if (st.sound == kSampler) b->pos = std::min(st.from, st.end) * (double)(smp->l.size() - 1); else { b->ph[0] = b->ph[1] = rnd(); b->ph[2] = b->ph[3] = rnd(); }
        if (st.sound != kSynth) return 0;
        b->away = cameFrom(note, (int)(b - v), b->born) - note; if (st.glide <= 0) b->away = 0;
        if (b->away) { b->pitch = std::pow(2., b->away / 12); b->near = std::exp(-GLIDE / st.glide * STEP / sr); }
        return b->away;
    }
    template <class F> void release(F&& still) { for (auto& x : v) if (x.note >= 0 && x.held && !still(x.note)) x.held = false; }
    // at: how far into the current bend this piece begins
    void render(float* L, float* R, int n, const SourceSet& st, int at = 0) { const double b = bent + bending * at; for (auto& x : v) if (x.note >= 0) { if (x.kind == kSynth) voice<true>(x, L, R, n, st, st.syn, b); else voice<false>(x, L, R, n, st, st.smp, b); } time += n; }

  private:
    struct V {
        int note = -1, kind = 0, tick = 0, stage = 0; bool held = false, kill = false, fresh = true; uint64_t born = 0; double vel = 0, e = 0, fade = 1, pos = 0, ph[4] = {}, low = 0;
        double g = 0, dg = 0, k2 = 1, m1 = 0, m2 = 0, sub = 0, noise = 0, amp = 0; Svf f[4];
        double away = 0, near = 0, pitch = 1, dp = 0;      // glide: semitones still to go, what is left of them after one step, the same as a factor
    };
    // Keys pressed within 80 ms belong together. Each new note comes from the nearest note of the group before that no other one came from.
    struct Key { int note, voice; uint64_t born; bool used; }; struct Keys { int n = 0; Key k[POLY]; } before, latest; int64_t time = 0, struck = 0;
    double cameFrom(int note, int voice, uint64_t born) {
        if (time - struck > .08 * sr) { if (latest.n) before = latest; latest.n = 0; struck = time; }
        if (latest.n < POLY) latest.k[latest.n++] = {note, voice, born, false};
        Key* b = nullptr; double least = 1e9, from = note;
        for (int i = 0; i < before.n; i++) { Key& k = before.k[i]; const V& x = v[k.voice]; const double p = k.note + (x.note == k.note && x.born == k.born ? x.away : 0), far = k.note == note ? -1 : std::fabs(p - note) + (k.used ? 1000 : 0); if (far < least) { least = far; b = &k; from = p; } }
        if (b) b->used = true;
        return from;
    }
    static double sine(double p) {      // one turn = 1. Polynomial, closer than -80 dB to the real thing
        double x = p < .5 ? p : p - 1; x = x > .25 ? .5 - x : x < -.25 ? -.5 - x : x; const double y = x * TAU, q = y * y; return y * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72))));
    }
    static double edge(double p, double inc) { if (p < inc) { const double t = p / inc; return t + t - t * t - 1; } if (p > 1 - inc) { const double t = (p - 1) / inc; return t * t + t + t + 1; } return 0; }
    static double wave(int w, double p, double inc) {
        switch (w) {
            case kSaw: return 2 * p - 1 - edge(p, inc);
            case kSquare: { double q = p + .5; if (q >= 1) q -= 1; return .75 * ((p < .5 ? 1 : -1) + edge(p, inc) - edge(q, inc)); }
            case kTri: return 1.3 * (p < .5 ? 4 * p - 1 : 3 - 4 * p);
            default: return 1.3 * sine(p);
        }
    }
    static float at(const std::vector<float>& b, double pos) {      // four-point curve through the samples
        const int64_t i = (int64_t)pos, m = (int64_t)b.size() - 1; const double t = pos - (double)i; const auto x = [&](int64_t k) { return (double)b[(size_t)(k < 0 ? 0 : k > m ? m : k)]; };
        const double a = x(i - 1), c = x(i), d = x(i + 1), e = x(i + 2); return (float)(c + .5 * t * (d - a + t * (2 * a - 5 * c + 4 * d - e + t * (3 * (c - d) + e - a))));
    }
    template <bool SYN> void voice(V& x, float* L, float* R, int n, const SourceSet& st, const Shape& q, double wheel) {
        const double up = 1 / (std::max(.001, q.a) * sr), dc = 1 - std::exp(-3 / (q.d * sr)), rc = 1 - std::exp(-6.9 / (q.r * sr)), top = std::min(18000., sr * .45);
        const double hz = mtof(x.note), spread = std::pow(2., st.detune / 2400), hz2 = hz * std::pow(2., st.pitch2 / 12.), inc[4] = {hz / spread / sr, hz * spread / sr, hz2 * spread / sr, hz2 / spread / sr}, il = hz * .5 / sr;
        const double lv = q.level * (1 - q.vel + q.vel * x.vel), T[5] = {std::cos(st.mix * PI / 2), std::sin(st.mix * PI / 2), st.sub * 1.4, st.noise * .8, lv * lv * (SYN ? .17 : 1.)};
        // sampler: positions in the recording, in samples
        const double len = SYN ? 0 : (double)smp->l.size() - 1, a = std::min(st.start, st.end) * len, b = std::max({std::max(st.start, st.end) * len, a + std::min(len - a, .01 * (SYN ? 1 : smp->sr))}), rate = SYN ? 0 : smp->sr / sr * std::pow(2., (x.note - st.root + st.tune / 100) / 12);
        const double ls = clampd(st.loopAt * len, a, std::max(a, b - .02 * (SYN ? 1 : smp->sr))), xf = SYN ? 0 : std::min((b - ls) * .4, .35 * smp->sr), round = b - ls - xf, tail = std::max(1., .008 * sr * rate);
        if (x.fresh) { x.fresh = false; x.m1 = T[0]; x.m2 = T[1]; x.sub = T[2]; x.noise = T[3]; x.amp = T[4]; }
        for (int i = 0; i < n; i++) {
            // envelope
            if (!x.held) x.e -= x.e * rc; else if (x.stage == 0) { x.e += up; if (x.e >= 1) { x.e = 1; x.stage = 1; } } else x.e += (q.s - x.e) * dc;
            if (x.kill) x.fade -= quick;
            if ((!x.held && x.e < 3e-5) || x.fade <= 0) { x.note = -1; return; }
            if (x.tick-- == 0) {      // aim for where the filter should be one step from now
                x.tick = STEP - 1; const double f = clampd(q.cut * std::pow(2., q.env * x.e + (x.note + x.away - 60) / 30.), 20, top), g = std::tan(PI * f / sr); if (x.g == 0) x.g = g; x.dg = (g - x.g) / STEP; x.k2 = .765 * (1 - q.res) + .07 * q.res;
                if (x.away) { x.away *= x.near; if (std::fabs(x.away) < 1e-3) x.away = 0; x.dp = (std::pow(2., x.away / 12) - x.pitch) / STEP; } else if (x.dp) { x.dp = 0; x.pitch = 1; }
            }
            x.g += x.dg; x.m1 += (T[0] - x.m1) * soft; x.m2 += (T[1] - x.m2) * soft; x.sub += (T[2] - x.sub) * soft; x.noise += (T[3] - x.noise) * soft; x.amp += (T[4] - x.amp) * soft;
            const double turn = x.pitch * wheel; x.pitch += x.dp; wheel += bending;
            double l, r;
            if constexpr (SYN) {
                const double in[4] = {std::min(.45, inc[0] * turn), std::min(.45, inc[1] * turn), std::min(.45, inc[2] * turn), std::min(.45, inc[3] * turn)};
                l = wave(st.wave, x.ph[0], in[0]) * x.m1 + wave(st.wave2, x.ph[2], in[2]) * x.m2; r = wave(st.wave, x.ph[1], in[1]) * x.m1 + wave(st.wave2, x.ph[3], in[3]) * x.m2;
                for (int k = 0; k < 4; k++) { x.ph[k] += in[k]; if (x.ph[k] >= 1) x.ph[k] -= 1; }
                const double s = sine(x.low) * x.sub; x.low += il * turn; if (x.low >= 1) x.low -= 1; l += s; r += s;
                if (x.noise > 1e-4) { l += (rnd() * 2 - 1) * x.noise; r += (rnd() * 2 - 1) * x.noise; }
            } else {
                double p = x.pos, w = 1; if (st.loop && p >= b) p = ls + std::fmod(p - ls, std::max(1., round));      // the end was moved to before this point
                if (!st.loop) { if (p >= b) { x.note = -1; return; } w = std::min(1., (b - p) / tail); }
                l = at(smp->l, p) * w; r = at(smp->r, p) * w;
                if (st.loop && xf > 1 && p > b - xf) {      // the end of the loop melts into its beginning
                    const double t = (p - (b - xf)) / xf, u = std::cos(t * PI / 2), z = std::sin(t * PI / 2), o = p - round; l = l * u + at(smp->l, o) * z; r = r * u + at(smp->r, o) * z;
                }
                p += rate * turn; if (st.loop && p >= b) p -= std::max(1., round); x.pos = p;
            }
            const double g = x.g, amp = x.e * x.fade * x.fade * (3 - 2 * x.fade) * x.amp; L[i] = (float)(L[i] + low(x.f, l, g, x.k2) * amp); R[i] = (float)(R[i] + low(x.f + 2, r, g, x.k2) * amp);
        }
    }
    static double low(Svf* f, double in, double g, double k2) {      // 24 dB per octave; the second half carries the resonance
        for (int s = 0; s < 2; s++) { const double k = s ? k2 : 1.848, a1 = 1 / (1 + g * (g + k)), v3 = in - f[s].b, v1 = a1 * (f[s].a + g * v3), v2 = f[s].b + g * v1; f[s].a = 2 * v1 - f[s].a; f[s].b = 2 * v2 - f[s].b; in = v2; }
        return in;
    }
    V v[NV]; double sr = 48000, soft = .005, quick = .003; Rng rnd; uint64_t count = 0; const Sample* smp = nullptr; bool swapping = false; double bent = 1, bending = 0;
};

// Which note is this recording? Looks at two places in it and only answers if both agree.
inline double pitchAt(const Sample& s, size_t from, size_t win) {      // in Hz, 0 = no clear pitch (YIN)
    const size_t most = (size_t)(s.sr / 32), least = (size_t)(s.sr / 2200); if (from + win + most >= s.l.size()) return 0;
    std::vector<double> x(win + most), d(most, 1); for (size_t i = 0; i < x.size(); i++) x[i] = s.l[from + i] + s.r[from + i];
    double sum = 0; for (size_t t = 1; t < most; t++) { double q = 0; for (size_t i = 0; i < win; i++) { const double e = x[i] - x[i + t]; q += e * e; } sum += q; d[t] = sum > 0 ? q * (double)t / sum : 1; }
    for (size_t t = std::max<size_t>(2, least); t + 1 < most; t++) if (d[t] < .16) { while (t + 2 < most && d[t + 1] < d[t]) t++; const double a = d[t - 1], b = d[t], c = d[t + 1], z = a - 2 * b + c; return s.sr / ((double)t + (z > 0 ? .5 * (a - c) / z : 0)); }
    return 0;
}
inline bool findPitch(const Sample& s, int& note, double& cents) {
    const size_t win = (size_t)(s.sr * .06), hop = win; if (s.l.size() < win * 3) return false;
    double most = 0; size_t loud = 0; for (size_t i = 0; i + win < s.l.size(); i += hop) { double e = 0; for (size_t k = i; k < i + win; k += 4) e += s.l[k] * s.l[k] + s.r[k] * s.r[k]; if (e > most) { most = e; loud = i; } }
    double first = 0; for (int k = 0; k < 6; k++) { const double f = pitchAt(s, loud + (size_t)(k * .05 * s.sr), win); if (f <= 0) continue; if (first > 0 && std::fabs(12 * std::log2(f / first)) < .4) { const double m = 69 + 12 * std::log2((f + first) / 880); note = (int)std::lround(m); cents = (m - note) * 100; return note >= 0 && note < 128; } first = f; }
    return false;
}
bool loadAudio(const std::string& path, Sample& s, bool& cut);      // sample_mac.mm. cut: longer than two minutes, only the beginning is used

}  // namespace fo
