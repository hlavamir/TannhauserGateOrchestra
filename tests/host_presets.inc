// The setups: how loud each is, and whether every macro can be heard without breaking anything.
struct Setup { std::string name; std::vector<std::pair<int, double>> v; std::vector<Move> m; std::vector<std::string> names; };
static std::vector<Setup> readSetups(const char* f) {
    std::vector<Setup> a; std::ifstream in(f); for (std::string l; std::getline(in, l);) { const std::string t = l.size() > 2 ? l.substr(2) : ""; std::istringstream s(t); s.imbue(std::locale::classic());
        if (l[0] == 'S') a.push_back({t, {}, {}, {}}); else if (l[0] == 'V') { int i; double v; s >> i >> v; a.back().v.push_back({i, v}); } else if (l[0] == 'M') { Move q; s >> q.ix >> q.place >> q.src >> q.amt; a.back().m.push_back(q); } else a.back().names.push_back(t); }
    return a;
}
// What can be measured of a sound: level, peak, 10 bands, how wide, how much it moves, how much of it is attacks
struct Heard { double rms = -200, peak = 0, band[10] = {}, side = 0, moves = 0, sway = 0, rough = 0, soon = 0; };
static Heard hear(const std::vector<float>& l, const std::vector<float>& r, size_t from, size_t to) {
    Heard h; double e = 0, s = 0, m = 0; for (size_t i = from; i < to; i++) { e += l[i] * l[i] + r[i] * r[i]; s += (l[i] - r[i]) * (l[i] - r[i]); m += (l[i] + r[i]) * (l[i] + r[i]); } for (size_t i = 0; i < l.size(); i++) h.peak = std::max({h.peak, (double)std::fabs(l[i]), (double)std::fabs(r[i])});
    h.rms = 10 * std::log10(e / (2. * (to - from)) + 1e-20); h.side = 10 * std::log10((s + 1e-12) / (m + 1e-12));
    for (int b = 0; b < 10; b++) {      // three filters in a row, or the bass would leak into the bands of the treble
        const double f = 31.25 * std::pow(2, b), w = TAU * f / 48000, q = std::sin(w) / 2, a0 = 1 + q; double z[3][4] = {}, sum = 0;
        for (size_t i = from; i < to; i++) { double x = l[i] + r[i]; for (auto& c : z) { const double y = (q * x - q * c[1] + 2 * std::cos(w) * c[2] - (1 - q) * c[3]) / a0; c[1] = c[0]; c[0] = x; c[3] = c[2]; c[2] = y; x = y; } sum += x * x; } h.band[b] = 10 * std::log10(sum / (double)(to - from) + 1e-12); }
    std::vector<double> v; for (size_t i = from; i + 2400 <= to; i += 2400) { double x = 0; for (size_t j = i; j < i + 2400; j++) x += l[j] * l[j] + r[j] * r[j]; v.push_back(10 * std::log10(x / 4800 + 1e-9)); } for (size_t i = 1; i < v.size(); i++) h.moves += std::fabs(v[i] - v[i - 1]) / (double)(v.size() - 1);
    std::vector<double> w; for (size_t i = from; i + 2400 <= to; i += 2400) { double x = 1e-9, y = 1e-9; for (size_t j = i; j < i + 2400; j++) x += l[j] * l[j], y += r[j] * r[j]; w.push_back(10 * std::log10(x / y)); } double mean = 0; for (double x : w) mean += x / (double)w.size(); for (double x : w) h.sway += (x - mean) * (x - mean) / (double)w.size(); h.sway = std::sqrt(h.sway);      // from side to side
    { double a = 0, z = 0; size_t n = 0; for (size_t i = from; i + 480 <= to; i += 240, n++) { double x = 1e-9; for (size_t j = i; j < i + 240; j++) { const double y = l[j] + r[j] - (j > 7 ? l[j - 8] + r[j - 8] : 0); x += y * y; } const double y = 10 * std::log10(x); if (n) a += std::fabs(y - z); z = y; } h.rough = a / (double)n; }      // flicker within a few milliseconds, in the treble: grains
    for (int c = 0; c < 3; c++) { double x = 1e-9, y = 1e-9; for (size_t i = 0; i < 24000; i++) { const size_t a = (size_t)(c * 4 + .05) * 48000 + 2400 + i, b = (size_t)(c * 4 + 2) * 48000 + i * 3; x += l[a] * l[a] + r[a] * r[a]; y += l[b] * l[b] + r[b] * r[b]; } h.soon += 10 * std::log10(x / y) / 3; }      // how much of a chord is there at once
    return h;
}
static double different(const Heard& a, const Heard& b) {      // in dB: how far apart two sounds are. The loudest bands count most, as the ear hears them: music falls by some 4 dB per octave and still seems even
    const auto ear = [](const Heard& h, int i) { return h.band[i] + 4 * std::min(i, 8); }; double top = -200, d = 0, n = 0; for (int i = 0; i < 10; i++) top = std::max({top, ear(a, i), ear(b, i)}); for (int i = 0; i < 10; i++) { const double w = std::pow(10, (std::max(ear(a, i), ear(b, i)) - top) / 25); d += w * std::fabs(a.band[i] - b.band[i]); n += w; }
    return d / n + std::fabs(a.side - b.side) * .3 + std::fabs(a.moves - b.moves) * 2 + std::fabs(a.sway - b.sway) + std::fabs(a.rough - b.rough) * 1.5 + std::fabs(a.soon - b.soon) * .5;
}
static std::array<std::vector<float>, 2> performBoth(Inst& p, double secs, const std::vector<Ev>& ev) {      // as perform(), but both sides
    std::array<std::vector<float>, 2> out; std::vector<float> L(512), R(512); const int64 total = (int64)(secs * p.sr); for (int64 at = 0; at < total; at += 512) { std::vector<Inst::N> due; for (auto& e : ev) { const int64 s = (int64)(e.t * p.sr); if (s >= at && s < at + 512) due.push_back({(int)(s - at), e.n, e.on}); }
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); p.run(L.data(), R.data(), 512, due); out[0].insert(out[0].end(), L.begin(), L.end()); out[1].insert(out[1].end(), R.begin(), R.end()); } return out;
}
static int presetTest(VST3::Hosting::Module::Ptr m, const char* file, int only) {
    const auto all = readSetups(file); CHECK(all.size() == 16, "%d setups", (int)all.size()); const int CH[3][4] = {{45, 52, 60, 64}, {41, 48, 57, 60}, {43, 50, 59, 62}};
    for (size_t n = 0; n < all.size(); n++) {
        if (only >= 0 && (int)n != only) continue; const Setup& s = all[n]; double secs = 0;
        const auto play = [&](const std::array<double, NUSER>& at, int up = 0) {
            Inst p(m, true); openState(p, withMoves(stateOf(p), s.m)); p.go(48000); for (auto& [i, v] : s.v) setP(p, i, v); for (int k = 0; k < NUSER; k++) if (at[(size_t)k] >= 0) setP(p, mUser + k, at[(size_t)k]);
            std::vector<Ev> e; for (int c = 0; c < 3; c++) for (int k : CH[c]) { e.push_back({c * 4., k + up, true}); e.push_back({c * 4. + 3.9, k + up, false}); } const auto t0 = std::chrono::steady_clock::now(); auto o = performBoth(p, 13, e); secs = std::max(secs, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); return o; };
        std::array<double, NUSER> rest; rest.fill(-1); const auto base = play(rest); const size_t A = 48000 * 2, B = 48000 * 12; const Heard h = hear(base[0], base[1], A, B); double early = 0; { const Heard q = hear(base[0], base[1], 24000, 72000); early = q.rms; }
        std::printf("      %-18s %6.1f dB  peak %.2f  first second %6.1f  side %5.1f  moves %.2f  |", s.name.c_str(), h.rms, h.peak, early, h.side, h.moves); for (double b : h.band) std::printf(" %.0f", b); std::printf("\n");
        CHECK(h.rms > -27 && h.rms < -15 && h.peak < .99, "%s: as loud as the others (%.1f dB, peak %.2f)", s.name.c_str(), h.rms, h.peak); CHECK(early > -42, "%s: something is there in the first second and a half (%.1f dB)", s.name.c_str(), early);
        { const auto high = play(rest, 24); const Heard q = hear(high[0], high[1], A, B); const auto deep = [](const Heard& x) { return std::max(x.band[0], x.band[1]) - std::max({x.band[3], x.band[4], x.band[5]}); }; CHECK(deep(h) > -3 && deep(q) > -3, "   there is deep bass under it, wherever one plays: below 90 Hz %+.0f dB against the middle, two octaves higher %+.0f dB", deep(h), deep(q)); }
        for (int k = 0; k < NUSER; k++) { const bool both = [&] { for (auto& [i, v] : s.v) if (i == mUserBoth + k) return v > .5; return false; }(); for (double to : both ? std::vector<double>{0, 1} : std::vector<double>{1}) { auto a = rest; a[(size_t)k] = to; const auto x = play(a); const Heard q = hear(x[0], x[1], A, B); const double d = different(h, q);
            CHECK(d > 1.2 && q.rms > -36 && q.rms < -11 && q.peak < 1.0, "   %-16s %s  changes it by %.1f, %+.1f dB, peak %.2f", s.names[(size_t)k].c_str(), both ? to > .5 ? "+" : "-" : " ", d, q.rms - h.rms, q.peak); } }
        std::array<double, NUSER> top; top.fill(1); const auto x = play(top); const Heard q = hear(x[0], x[1], A, B); bool fine = true; for (auto& c : x) for (float v : c) fine &= std::isfinite(v); CHECK(fine && q.peak <= 1.0 && q.rms < -9, "   all at once: %.1f dB, peak %.2f", q.rms, q.peak); std::printf("      %.1f%% of a core at most\n", secs / 13 * 100);
    }
    std::printf("%d failed\n", fails); return fails;
}
