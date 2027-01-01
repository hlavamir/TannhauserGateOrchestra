// Looks for clicks. Every player of every setup plays alone, fed with a perfectly smooth sound and
// changing chords. A click is a jump that stands out far above everything within 10 ms of it.
//   clicks <setup file>          setups come from tests/clicks.js
//   clicks <setup file> wander   every player wanders, ten times a second
//   clicks <setup file> arp      every player repeats its note or chord, ten times a second, as short and hard as it can
//   clicks <setup file> lfo      hard-edged LFOs move every knob of the player, at up to eight steps a second
//   clicks <setup file> move     also turns knobs, the way a controller would
#include "steps.h"
#include "../src/mod.h"
#include <cstdio>
#include <memory>
using namespace fo;
int main(int argc, char** argv) {
    FILE* f = std::fopen(argv[1], "rb"); std::vector<double> v(NPAR); if (!f || std::fread(v.data(), 8, NPAR, f) != (size_t)NPAR) return 2;
    const bool move = argc > 2 && argv[2][0] == 'm', arp = argc > 2 && argv[2][0] == 'a', wander = argc > 2 && argv[2][0] == 'w', lfo = argc > 2 && argv[2][0] == 'l'; const int CH[5][5] = {{48, 55, 60, 63, 67}, {44, 51, 56, 60, 67}, {41, 53, 56, 60, 63}, {43, 50, 55, 58, 65}, {46, 53, 58, 62, 69}}, SECS = wander || arp || lfo ? 12 : 30, N = 128; int total = 0; double loudest = -200;
    for (int who = 0; who < NP; who++) {
        auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); Settings s; std::vector<double> u = v; if (u[NM + who * NQ] < .5) continue;
        for (int i = 0; i < NP; i++) u[NM + i * NQ] = i == who; toSettings([&](int i) { return u[i]; }, s);
        if (wander) { auto& p = s.players[who]; p.notes = kWander; p.wanderTime = .1; p.wanderChance = 1; }
        if (arp) { auto& p = s.players[who]; if (p.notes == kWander) p.notes = kHigh; p.arp = true; p.wanderTime = .1; p.wanderChance = 1; p.swell = .01; p.release = .1; p.decay = .05; p.sustain = .5; }
        const double still[NUSER] = {}; Modulator mod; LfoSet l[NLFO]; l[0].shape = kSquare4; l[0].rate = 2.3; l[1].shape = kRandom4; l[1].rate = 8; l[2].shape = kUp4; l[2].rate = 3.1; l[3].shape = kNoise4; l[3].rate = 5;
        std::vector<float> out; double env[128] = {}, ph[128] = {}; float a[2][128], b[2][128]; const int blocks = SECS * 375;
        for (int k = 0; k < blocks; k++) {
            const int c = k / 1125 % 5; NoteList n; n.n = 5; for (int i = 0; i < 5; i++) n.v[i] = CH[c][i];
            if (k % 1125 == 0) o->chord(n, s);
            if (move) { const auto cc = [&](double hz, double ph) { return std::round((.5 + .5 * std::sin(TAU * hz * k / 375 + ph)) * 127) / 127; };      // 7-bit steps, up to 0.5 Hz
                auto& p = s.players[who]; p.level = .3 + .7 * cc(.5, 0); p.width = cc(.4, 1); p.pan = cc(.3, 2) * 2 - 1; const double m = std::pow(2., cc(.35, 3) * 3 - 1.5); p.lp = clampd(v[NM + who * NQ + 16] * m, 60, 18000); p.hp = clampd(v[NM + who * NQ + 15] * m, 20, 8000); s.alien = cc(.21, 0) * 2 - 1; s.distance = cc(.27, 1) * 2 - 1; s.volume = .5 + .5 * cc(.31, 2); }
            if (lfo) for (int i = 0; i < 2; i++) { mod.advance(64 / 48000., 0, 4, l, 0, still); if (!i) continue; std::vector<double> q = u; for (int j = 0; j < NQ; j++) { const int ix = NM + who * NQ + j; if (!canMod(ix)) continue; Links t; t.s[0] = {j % 4, .25f}; t.s[1] = {(j + 1) % 4, -.15f}; q[ix] = mod.moved(def(ix), toNorm(def(ix), u[ix]), t); } toSettings([&](int i) { return q[i]; }, s); }
            for (int i = 0; i < N; i++) { double x = 0; for (int q = 36; q < 80; q++) { const bool on = n.has(q); if (!on && env[q] < 1e-7) continue; env[q] += ((on ? 1 : 0) - env[q]) * .00012; ph[q] += mtof(q) / 48000; for (int h = 1; h < 9; h++) x += std::sin(TAU * ph[q] * h) * env[q] * .035 / h; } a[0][i] = a[1][i] = (float)x; }
            step(*o, a[0], a[1], b[0], b[1], s); out.insert(out.end(), b[0], b[0] + N);
        }
        std::vector<float> d(out.size(), 0); for (size_t i = 3; i < out.size(); i++) d[i] = std::fabs(out[i] - 3 * out[i - 1] + 3 * out[i - 2] - out[i - 3]);
        double e = 0; for (float x : out) e += x * x; e = std::sqrt(e / out.size()); int hits = 0; double big = 0; const double floor = move || lfo ? .00316 : .002;      // -54 dB, and -50 dB while every knob is being moved at once
        std::vector<float> w; size_t last = 0; std::string when;
        for (size_t i = 4800; i + 480 < d.size(); i += 240) {
            w.assign(d.begin() + i - 480, d.begin() + i + 480); std::nth_element(w.begin(), w.begin() + 720, w.end()); const float q3 = w[720];
            for (size_t j = i; j < i + 240; j++) if (d[j] > q3 * 12 && d[j] / 3 > e * floor && j - last > 480) { hits++; last = j; big = std::max(big, d[j] / 3.); if (hits <= 6) { char t[24]; std::snprintf(t, 24, " %.2f", j / 48000.); when += t; } }
        }
        total += hits; if (big) loudest = std::max(loudest, 20 * std::log10(big / e)); if (hits) std::printf("   player %d: %3d clicks, largest %.0f dB from its level, at%s s\n", who + 1, hits, 20 * std::log10(big / e), when.c_str());
    }
    std::printf("%d clicks\n", total); return total > 0;
}
