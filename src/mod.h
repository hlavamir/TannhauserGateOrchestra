// Modulation: four LFOs, the modulation wheel and eight macros, and the knobs they move. Works on the settings before the engine sees
// them, so the engine knows nothing about it, and a knob always keeps the value it was set to. ui/mod.js draws the same shapes.
#pragma once
#include "params.h"

namespace fo {

constexpr int NSRC = NLFO + 1 + NUSER, NSLOT = 2;      // the LFOs, the wheel, then the macros; places per knob. Saved with songs, so the order stays
struct Link { int32_t src = -1; float amt = 0; };    // amt: how far it moves the knob, as a part of its whole way. Negative turns it around
struct Links { Link s[NSLOT]; bool any() const { for (auto& x : s) if (x.src >= 0) return true; return false; } };

// Everything without steps. Not the end and the loop of a recording: they would click.
inline bool canMod(int ix) {
    if (def(ix).kind != kLin && def(ix).kind != kLog) return false;
    if (ix >= NM) return (ix - NM) % NQ != qEntry && !isPlace(ix);
    return ix != mBend && ix != mWheel && !isUser(ix) && ix != mFilm && ix != mSampler + 3 && ix != mSampler + 5;
}

// Chance that is the same every time: step i of LFO k, from -1 to 1.
inline double chance(int32_t i, int k) {
    uint32_t x = (uint32_t)i * 374761393u + (uint32_t)(k + 1) * 668265263u; x = (x ^ (x >> 13)) * 1274126177u; x ^= x >> 16; return x / 2147483647.5 - 1;
}
inline double perlin(double x, int k) {
    const double f = std::floor(x), t = x - f, a = chance((int32_t)(int64_t)f, k) * t, b = chance((int32_t)((int64_t)f + 1), k) * (t - 1); return a + (b - a) * t * t * t * (t * (t * 6 - 15) + 10);
}
// The value of a shape at x, counted in turns, from -1 to 1. Noise and Random take a new turn every time, but the same one at the same place of a song.
inline double lfoAt(int shape, double x, int k) {
    const double p = x - std::floor(x);
    switch (shape) {
        case kSine4: return std::sin(p * TAU);
        case kTri4: return p < .25 ? 4 * p : p < .75 ? 2 - 4 * p : 4 * p - 4;
        case kSquare4: return p < .5 ? 1 : -1;
        case kDown4: return 1 - 2 * p;
        case kUp4: return 2 * p - 1;
        case kNoise4: return std::tanh(2.6 * (perlin(x, k) + perlin(x + .5, k + 8)));      // two of them, or it would pass the middle at every turn
        default: return chance((int32_t)(int64_t)std::floor(x), k);
    }
}

struct LfoSet { int shape = 0, beat = 5; double rate = .2; bool sync = false, both = true; };

struct Modulator {
    double x[NLFO] = {}, mid[NSRC] = {}, out[NSRC] = {}; bool fresh = true;      // where each LFO is, in turns; what every source gives right now
    void reset() { *this = Modulator(); }
    // dt in seconds, beat: song position in quarter notes, bar: quarter notes per bar
    void advance(double dt, double beat, double bar, const LfoSet* l, double wheel, const double* user) {
        // Rounds off the edges of a square and the steps of a wheel, twice so that they neither start nor end abruptly. Shapes without edges hardly need it
        const auto to = [&](int k, double v, double secs) { const double s = fresh ? 1 : 1 - std::exp(-dt / secs); mid[k] += (v - mid[k]) * s; out[k] += (mid[k] - out[k]) * s; };
        for (int k = 0; k < NLFO; k++) {
            if (l[k].sync) x[k] = beat / (BEATS[l[k].beat] * (l[k].beat >= BARS ? bar / 4 : 1)); else x[k] = std::fmod(x[k] + (fresh ? 0 : l[k].rate * dt), 1 << 24);
            const int s = l[k].shape; const double v = lfoAt(s, x[k], k); to(k, l[k].both ? v : (v + 1) / 2, s == kSine4 || s == kTri4 || s == kNoise4 ? .0015 : .01);
        }
        to(NLFO, wheel, .012); for (int k = 0; k < NUSER; k++) to(NLFO + 1 + k, user[k], .012); fresh = false;
    }
    double moved(const Def& d, double norm, const Links& s) const { for (auto& q : s.s) if (q.src >= 0) norm += q.amt * out[q.src]; return toPlain(d, norm); }
};

template <class F> void toLfos(F&& v, LfoSet* l) {
    for (int k = 0; k < NLFO; k++) { const int i = mLfo + k * 5; l[k].shape = (int)v(i); l[k].rate = v(i + 1); l[k].sync = v(i + 2) > .5; l[k].beat = (int)clampd(v(i + 3), 0, NBEAT - 1); l[k].both = v(i + 4) > .5; }
}

}  // namespace fo
