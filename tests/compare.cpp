// Runs the C++ engine on input written by compare.js and reports the difference to the JavaScript engine.
#include "../src/params.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace fo;
int main(int argc, char** argv) {
    if (argc < 2) { for (int i = 0; i < NPAR; i++) std::printf("%d %s\n", playerOf(i), def(i).key); return 0; }
    FILE* f = std::fopen(argv[1], "rb"); int32_t h[2]; if (!f || std::fread(h, 4, 2, f) != 2) return 2;   // blocks, seed
    auto o = std::make_unique<Orchestra>(); o->prepare(48000, h[1]); Settings s; NoteList c; std::vector<double> v(NPAR); constexpr int N = 64; float io[4][N], out[2][N]; if (o->N != N) return 2;
    double worst = 0, e = 0, d = 0, ms = 0; int bad = -1;
    for (int b = 0; b < h[0]; b++) {
        int32_t flags; if (std::fread(&flags, 4, 1, f) != 1) return 2;
        if (flags & 1) { if (std::fread(v.data(), 8, NPAR, f) != (size_t)NPAR) return 2; toSettings([&](int i) { return v[i]; }, s); }
        if (flags & 8) { double x[4]; if (std::fread(x, 8, 4, f) != 4) return 2; o->glide((int)x[0], x[1], x[2], (int)x[3]); int32_t n, k; if (std::fread(&n, 4, 1, f) != 1) return 2; while (n--) { if (std::fread(&k, 4, 1, f) != 1) return 2; o->press(k); } }
        if (flags & 2) { int32_t n; if (std::fread(&n, 4, 1, f) != 1 || n > MAXNOTES || std::fread(c.v, 4, n, f) != (size_t)n) return 2; c.n = n; o->chord(c, s); }
        if (flags & 4) { double x[2]; if (std::fread(x, 8, 2, f) != 2) return 2; o->bend(x[0], x[1]); }
        if (std::fread(io, 4, 4 * N, f) != 4 * N) return 2;
        auto t = std::chrono::steady_clock::now(); o->process(io[0], io[1], out[0], out[1], s); ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        for (int k = 0; k < 2; k++) for (int i = 0; i < N; i++) { const double q = out[k][i] - io[2 + k][i]; e += (double)io[2 + k][i] * io[2 + k][i]; d += q * q; if (std::fabs(q) > worst) worst = std::fabs(q); if (bad < 0 && std::fabs(q) > 1e-4) bad = b; }
    }
    std::printf("difference %.0f dB below the signal, largest %.1e, first block over 1e-4: %d, cpu %.1f%%\n", 10 * std::log10(e / (d + 1e-30)), worst, bad, ms / (h[0] * N / 48.) * 100);
    return d < e * 1e-8 ? 0 : 1;
}
