// How much of one processor core do the engine and the synth need? speed <setup file> <seconds>
#include "steps.h"
#include "../src/denormals.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace fo;
int main(int argc, char** argv) {
    FILE* f = std::fopen(argv[1], "rb"); std::vector<double> v(NPAR); if (!f || std::fread(v.data(), 8, NPAR, f) != (size_t)NPAR) return 2;
    const double secs = argc > 2 ? atof(argv[2]) : 20; Settings s; SourceSet ss; toSettings([&](int i) { return v[i]; }, s); toSource([&](int i) { return factory(i); }, ss); ss.sound = kSynth;
    const int CH[4][5] = {{48, 55, 60, 63, 67}, {44, 51, 56, 60, 67}, {41, 53, 56, 60, 63}, {43, 50, 55, 58, 65}};
    FlushDenormals guard;      // as in the plugin
    auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); Source src; src.prepare(48000, 11); float a[2][128], b[2][128]; double te = 0, ts = 0, worst = 0; const int blocks = (int)(secs * 375);
    for (int k = 0; k < blocks; k++) {
        const int c = k / 1125 % 4; NoteList n; n.n = 5; for (int i = 0; i < 5; i++) n.v[i] = CH[c][i];
        if (k % 1125 == 0) { src.release([&](int x) { return n.has(x); }); for (int i = 0; i < 5; i++) src.on(n.v[i], .8, ss); o->chord(n, s); }
        std::memset(a, 0, sizeof a); const auto t0 = std::chrono::steady_clock::now(); src.render(a[0], a[1], 128, ss); const auto t1 = std::chrono::steady_clock::now(); step(*o, a[0], a[1], b[0], b[1], s); const auto t2 = std::chrono::steady_clock::now();
        const double x = std::chrono::duration<double>(t1 - t0).count(), y = std::chrono::duration<double>(t2 - t1).count(); ts += x; te += y; worst = std::max(worst, x + y);
    }
    std::printf("engine %.2f%%  synth %.2f%% of a core, slowest 2.7 ms took %.0f us\n", te / secs * 100, ts / secs * 100, worst * 1e6);
}
