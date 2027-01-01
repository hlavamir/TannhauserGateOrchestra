// Does the orchestra stay fluid? Plays a chord, lets it go for a moment, and plays the same or another one.
// Prints the quietest moment from letting go until 2.5 s after the new chord, in dB against the level before.
// Also: a player whose note stays the same must not notice a change of chord, and a note that comes back during
// its release must rise from there.
//   fluid <setup file>
#include "steps.h"
#include <cstdio>
#include <memory>
#include <vector>
using namespace fo;
int main(int argc, char** argv) {
    FILE* f = argc > 1 ? std::fopen(argv[1], "rb") : nullptr; std::vector<double> v(NPAR); if (!f || std::fread(v.data(), 8, NPAR, f) < 100) return 2;
    const int A[5] = {48, 55, 60, 64, 67}, B[5] = {48, 53, 57, 60, 65}; const int RUNS = 3;
    int bad = 0; Settings s; toSettings([&](int i) { return v[i]; }, s); SourceSet ss; toSource([&](int i) { return factory(i); }, ss); ss.sound = kSynth;
    int plucked = 0; for (auto& p : s.players) plucked += p.on && p.level > 0 && p.sustain < .1; const double limit = plucked > 3 ? -25 : -10;      // a setup that mostly plucks is meant to have gaps
    std::printf("%-34s", "quietest moment, dB. Gap:"); const double gaps[] = {0, .1, .3, .6}; for (double g : gaps) std::printf("%6.1f", g); std::printf(" s\n");
    for (int other = 0; other < 2; other++) for (int latched = 0; latched < 2; latched++) {
        std::printf("%-34s", other ? latched ? "another chord, notes latched" : "another chord, notes let go" : latched ? "the same chord, notes latched" : "the same chord, notes let go");
        for (double g : gaps) {
            double sum = 0;
            for (int run = 0; run < RUNS; run++) {
                auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7 + run); Source src; src.prepare(48000, 11 + run); float a[2][128], b[2][128]; std::vector<double> e;
                const int off = 7 * 375, on = off + (int)(g * 375), end = on + 940;
                for (int k = 0; k < end; k++) {
                    NoteList n; n.n = 5;
                    if (k == off && g > 0) { src.release([](int) { return false; }); if (!latched) { n.n = 0; o->chord(n, s); } }
                    if (k == 0 || k == on) { for (int i = 0; i < 5; i++) n.v[i] = k && other ? B[i] : A[i]; src.release([&](int q) { return n.has(q); }); for (int i = 0; i < 5; i++) if (!k || g > 0 || other) src.on(n.v[i], .8, ss); n.n = 5; o->chord(n, s); }
                    std::memset(a, 0, sizeof a); src.render(a[0], a[1], 128, ss); step(*o, a[0], a[1], b[0], b[1], s); double x = 0; for (int i = 0; i < 128; i++) x += b[0][i] * b[0][i] + b[1][i] * b[1][i]; e.push_back(x);
                }
                const auto mean = [&](int from, int n) { double x = 0; for (int i = 0; i < n; i++) x += e[from + i]; return x / n; };
                double low = 1e9; for (int k = off; k + 75 <= end; k += 15) low = std::min(low, mean(k, 75)); sum += 10 * std::log10(low / mean(off - 1125, 1125) + 1e-12);
            }
            std::printf("%6.0f", sum / RUNS); if (!(sum / RUNS > limit)) bad++;
        }
        std::printf("\n");
    }
    const auto level = [](const Player& p) { return std::max(p.sw, p.hold); };
    auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); Source src; src.prepare(48000, 11); float a[2][128], b[2][128];
    const auto play = [&](double secs) { for (int k = 0; k < secs * 375; k++) { std::memset(a, 0, sizeof a); src.render(a[0], a[1], 128, ss); step(*o, a[0], a[1], b[0], b[1], s); } };
    const auto chord = [&](std::vector<int> c) { NoteList n; for (int x : c) n.v[n.n++] = x; src.release([&](int q) { return n.has(q); }); for (int x : c) src.on(x, .8, ss); o->chord(n, s); };
    for (int i = 0; i < NP; i++) { s.players[i].on = true; s.players[i].solo = false; s.players[i].notes = i < 3 ? kLow : i < 6 ? kHigh : kAll; s.players[i].arp = false; s.players[i].sustain = 1; s.players[i].release = std::max(2.5, s.players[i].release); }      // from here on it is about the engine: notes that are held
    chord({48, 55, 60}); play(9); struct Was { double sw, hold, rise; int64_t from; } was[NP]; const auto keep = [&] { for (int i = 0; i < NP; i++) was[i] = {o->p[i].sw, o->p[i].hold, o->p[i].rise, o->p[i].from}; };
    keep(); chord({48, 53, 64}); int same = 0, moved = 0; for (int i = 0; i < NP; i++) { const Player& p = o->p[i]; const bool s_ = p.sw == was[i].sw && p.hold == was[i].hold && p.rise == was[i].rise && p.from == was[i].from; (i < 3 ? same : moved) += i < 3 ? s_ : !s_; }
    std::printf("%s  the bass note stays: its 3 players play on (%d), the 5 others change (%d)\n", same == 3 && moved == 5 ? "ok  " : "FAIL", same, moved); bad += same != 3 || moved != 5;
    play(9); chord({}); play(1); for (int i = 0; i < NP; i++) was[i].hold = o->p[i].hold, was[i].sw = level(o->p[i]); chord({48, 53, 64}); bool rise = true; double r0 = o->p[4].rise;
    for (int i = 0; i < NP; i++) { const Player& p = o->p[i]; rise &= was[i].hold > .02 && was[i].hold < .9 && std::fabs(p.rise * p.sw - was[i].hold) < 1e-9 && level(p) == was[i].sw && p.hold == was[i].hold; } play(9); for (int i = 0; i < NP; i++) rise &= o->p[i].rise > .9 && o->p[i].sw > .8;
    std::printf("%s  let go for a second, then the same chord: nothing that rings changes, player 5 rises from %.2f to %.2f\n", rise ? "ok  " : "FAIL", r0, o->p[4].rise); bad += !rise;
    std::printf(bad ? "FAIL  not fluid\n" : "ok    fluid\n"); return bad;
}
