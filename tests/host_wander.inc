// When does a wandering player change its note? Measured in the sound the plugin gives back, against a pretend song position.
struct Song {      // two steady tones in, one wandering player out; finds the moments where the other one starts
    Inst p; ProcessContext c = {}; std::vector<float> out; std::vector<double> beat; double ph[2] = {}, bpm = 120; double at = 0; bool on = false, first = true;
    explicit Song(VST3::Hosting::Module::Ptr m) : p(m) {
        p.go(48000); p.ctx = &c; for (int i = 0; i < NP; i++) setP(p, P("on", i), i == 0);
        for (auto [k, v] : std::vector<std::pair<const char*, double>>{{"notes", kWander}, {"octave", 0}, {"body", 0}, {"level", 1}, {"size", 40}, {"density", 4}, {"delay", 0}, {"spray", 0}, {"reverse", 0}, {"feedback", 0}, {"hp", 20}, {"lp", 18000}, {"res", 0}, {"lfoDepth", 0}, {"panDepth", 0}, {"pan", 0}, {"distance", 0}, {"swell", .01}, {"entry", 0}, {"drift", 0}, {"wanderChance", 1}}) setP(p, P(k, 0), v);
        setP(p, mRoom, 1); setP(p, mGuard, 0);
    }
    void run(double secs) {
        std::vector<float> L(441), R(441); for (int n = (int)(secs * 48000 / 441); n > 0; n--) {
            for (int i = 0; i < 441; i++) { double x = 0; for (int k = 0; k < 2; k++) { ph[k] += mtof(k ? 66 : 48) / 48000; x += std::sin(TAU * ph[k]) * .15; } L[i] = R[i] = (float)x; beat.push_back(at + i * bpm / 60 / 48000); }
            c.state = ProcessContext::kTempoValid | ProcessContext::kTimeSigValid | ProcessContext::kProjectTimeMusicValid | (on ? ProcessContext::kPlaying : 0); c.tempo = bpm; c.projectTimeMusic = at;
            std::vector<Inst::N> ev; if (first) ev = {{0, 48, true}, {0, 66, true}}; first = false; p.run(L.data(), R.data(), 441, ev); out.insert(out.end(), L.begin(), L.end()); if (on) at += 441 * bpm / 60 / 48000;
        }
    }
    std::vector<size_t> changes(size_t from) {      // samples, latency taken off
        std::vector<size_t> v; int was = 0; const int W = 1024; const auto power = [&](size_t s, double f) { double a = 0, b = 0; for (int i = 0; i < W; i++) { const double w = .5 - .5 * std::cos(TAU * i / W), t = TAU * f * i / 48000; a += out[s + i] * w * std::cos(t); b += out[s + i] * w * std::sin(t); } return a * a + b * b; };
        std::vector<double> e[2]; double full[2] = {}; for (size_t s = from; s + W < out.size(); s += 96) for (int k = 0; k < 2; k++) { e[k].push_back(power(s, mtof(k ? 66 : 48))); full[k] = std::max(full[k], e[k].back()); }
        bool low[2] = {}; for (size_t i = 0; i < e[0].size(); i++) for (int k = 0; k < 2; k++) {      // a note starts when it rises to 10 dB below its full level after it was gone; the one before may still fade
            if (e[k][i] < full[k] * .035) low[k] = true; else if (low[k] && e[k][i] > full[k] * .1) { low[k] = false; if (was) v.push_back(from + i * 96 + W / 2 - Orchestra::latencyFor(48000)); was = 1; }
        }
        return v;
    }
};
// Which notes does a wanderer with a pattern play, one per eighth note? The keys go down in the order 57, 48, 62, 53. None is an overtone of another.
static void patternTest(VST3::Hosting::Module::Ptr m) {
    const int KEY[4] = {57, 48, 62, 53}, UP[4] = {48, 53, 57, 62}; const std::vector<std::vector<int>> want = {{}, {0, 1, 2, 3}, {3, 2, 1, 0}, {0, 1, 2, 3, 2, 1}, {3, 2, 1, 0, 1, 2}, {0, 3, 1, 2}, {2, 1, 3, 0}, {2, 0, 3, 1}};
    for (int order = 0; order < NORDER; order++) {
        Song s(m); s.on = true; setP(s.p, P("wanderSync", 0), 1); setP(s.p, P("wanderBeat", 0), 2); setP(s.p, P("wanderOrder", 0), order); std::vector<float> L(441), R(441); double ph[4] = {}, at = 0; const int n = 13;
        for (int b = 0; b * 441 < 12000 * n; b++) { std::vector<Inst::N> ev; for (int i = 0; i < 4; i++) if (b == i / 2) ev.push_back({i % 2 * 200, KEY[i], true}); for (int i = 0; i < 441; i++) { double x = 0; for (int k = 0; k < 4; k++) { ph[k] += mtof(UP[k]) / 48000; x += std::sin(TAU * ph[k]) * .1; } L[i] = R[i] = (float)x; }
            s.c.state = ProcessContext::kTempoValid | ProcessContext::kProjectTimeMusicValid | ProcessContext::kPlaying; s.c.tempo = 120; s.c.projectTimeMusic = at; at += 441 / 24000.; s.p.run(L.data(), R.data(), 441, ev); s.out.insert(s.out.end(), L.begin(), L.end()); }
        std::vector<int> got; for (int k = 0; k < n; k++) { int best = 0; double most = 0; for (int q = 0; q < 4; q++) { double a = 0, b = 0; for (int i = 0; i < 4096; i++) { const double w = .5 - .5 * std::cos(TAU * i / 4096), v = s.out[(size_t)(k * 12000 + 7600 + i)] * w; a += v * std::cos(TAU * mtof(UP[q]) * i / 48000); b += v * std::sin(TAU * mtof(UP[q]) * i / 48000); } if (a * a + b * b > most) { most = a * a + b * b; best = q; } } got.push_back(best); }
        std::string line; bool ok = true; for (int k = 0; k < n; k++) { line += std::to_string(got[(size_t)k] + 1); if (order) ok &= got[(size_t)k] == want[(size_t)order][(size_t)k % want[(size_t)order].size()]; else if (k) ok &= got[(size_t)k] != got[(size_t)k - 1]; } CHECK(ok, "pattern %s: notes %s, counted from the lowest", CH_ORDER[order], line.c_str());
    }
}
// Arp: the other players repeat their note or chord on the beat. Loudness just before a beat against just after it.
static void arpTest(VST3::Hosting::Module::Ptr m) {
    const auto play = [&](int follows, int arp, double chance, double attack, double release, int beat) {
        auto s = std::make_unique<Song>(m); s->on = true; setP(s->p, P("notes", 0), follows); setP(s->p, P("arp", 0), arp); setP(s->p, P("wanderChance", 0), chance); setP(s->p, P("swell", 0), attack); setP(s->p, P("release", 0), release); setP(s->p, P("wanderSync", 0), 1); setP(s->p, P("wanderBeat", 0), beat); s->run(8); return s;
    };
    const auto rms = [](Song& s, double at, double len) { double e = 0; const size_t a = (size_t)((at) * 48000) + 192, n = (size_t)(len * 48000); for (size_t i = a; i < a + n; i++) e += s.out[i] * s.out[i]; return std::sqrt(e / n) + 1e-9; };
    const auto pulse = [&](Song& s, double step, double& depth, double& late, double& even) { depth = 1e9; late = 0; double lo = 1e9, hi = 0; for (double t = 2; t < 7.5; t += step) { const double before = rms(s, t - .012, .01); double top = 0; for (double x = 0; x < step * .6; x += .01) top = std::max(top, rms(s, t + x, .02)); double x = 0; while (rms(s, t + x, .02) < top / 2 && x < step) x += .002; depth = std::min(depth, 20 * std::log10(top / before)); late = std::max(late, x); lo = std::min(lo, top); hi = std::max(hi, top); } even = 20 * std::log10(hi / lo); };
    double d, l, e; for (auto [follows, what] : std::vector<std::pair<int, const char*>>{{kLow, "lowest"}, {kMid, "middle"}, {kHigh, "highest"}, {kAll, "all notes"}}) { auto s = play(follows, 1, 1, .01, 4, 5); pulse(*s, .5, d, l, e); CHECK(d > 6 && l < .03 && e < 6, "arp, %s: again every 1/4, %.0f dB above what is left of the one before, there after %.0f ms, all within %.1f dB", what, d, l * 1000, e); }
    { auto s = play(kLow, 1, 1, 4, 10, 0); pulse(*s, .125, d, l, e); CHECK(d > 4 && l < .06, "1/16 with a slow attack and a long release still pulses (%.0f dB, %.0f ms)", d, l * 1000); }
    { auto a = play(kLow, 1, 1, .01, .15, 7), b = play(kLow, 1, 1, .01, 8, 7); const double x = rms(*a, 3.75, .05) / rms(*a, 3.2, .05), y = rms(*b, 3.75, .05) / rms(*b, 3.2, .05); CHECK(x < .02 && y > .1, "a short release makes it staccato, a long one not (%.0f and %.0f dB)", 20 * std::log10(x), 20 * std::log10(y)); }
    { auto s = play(kLow, 1, 0, .01, .5, 5); CHECK(rms(*s, 4, 2) < 1e-4, "0%%: only the first one"); }
    { auto s = play(kLow, 1, .5, .01, .3, 2); int n = 0; for (double t = 1; t < 7.9; t += .25) n += rms(*s, t + .05, .05) > .01; CHECK(n > 6 && n < 22, "50%%: %d of 28 steps", n); }
    { bool deep = true; for (int n = 0; n < 128; n++) { const int k = n + home(n); deep &= k >= 28 && k < 40 && (k - n) % 12 == 0; } auto a = play(kBass, 0, 1, .01, 4, 5), b = play(kLow, 0, 1, .01, 4, 5); double x = 0; for (double t = 2; t < 7; t += .5) x = std::max(x, rms(*a, t, .4)); CHECK(deep && x > .001 && a->out != b->out, "Bass: every note lands between 41 and 78 Hz"); }
    { auto s = play(kLow, 0, 1, .01, 4, 5); double lo = 1e9, hi = 0; for (double t = 2; t < 7.5; t += .02) { const double r = rms(*s, t, .05); lo = std::min(lo, r); hi = std::max(hi, r); } CHECK(hi / lo < 2, "arp off: a held note stays (%.1f dB up and down)", 20 * std::log10(hi / lo)); }
    { auto a = play(kWander, 0, 1, .01, 4, 5), b = play(kWander, 1, 1, .01, 4, 5); CHECK(a->out == b->out, "a wandering player does not care"); }
}
// The envelope of a player, read from the engine itself.
static void envelopeTest() {
    static float z[MAXBLOCK], a[MAXBLOCK], b[MAXBLOCK]; double ph = 0; const auto fresh = [&](Settings& st) { auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); for (auto& q : st.players) q.on = false; auto& q = st.players[0]; q.on = true; q.notes = kLow; q.drift = 0; q.swell = .2; q.release = 1; return o; };
    const auto run = [&](Orchestra& o, const Settings& st, double secs) { std::vector<double> v; for (int k = 0; k < secs * 375; k++) { for (int i = 0; i < 128; i++) { ph += 130.8 / 48000; z[i] = (float)(std::sin(TAU * ph) * .2); } step(o, z, z, a, b, st); v.push_back(o.p[0].sw); } return v; };
    const auto on = [](Orchestra& o, const Settings& st, std::vector<int> c) { NoteList n; for (int x : c) { o.press(x); n.v[n.n++] = x; } o.chord(n, st); };
    { Settings st; auto o = fresh(st); auto& q = st.players[0]; q.sustain = .5; q.decay = .6; q.swell = .4; on(*o, st, {48}); auto v = run(*o, st, 2); const int top = (int)(std::max_element(v.begin(), v.end()) - v.begin()); CHECK(std::fabs(v[74] - .5) < .02 && std::fabs(top / 375. - .4) < .01 && v[(size_t)top] > .9999 && std::fabs(v[(size_t)top + 225] - .525) < .01 && std::fabs(v.back() - .5) < .01, "attack 0.4 s: half after 0.2 s, full after %.2f s; decay to a sustain of 50%% (%.2f)", top / 375., v.back());
      on(*o, st, {48}); v = run(*o, st, .4); double step = 0; for (size_t i = 1; i < v.size(); i++) step = std::max(step, std::fabs(v[i] - v[i - 1])); CHECK(v[0] > .49 && std::fabs(v[74] - .75) < .02 && v.back() > .99 && step < .01, "the same key again: from %.2f to the top within the attack", v[0]); }
    { Settings st; auto o = fresh(st); auto& q = st.players[0]; q.arp = true; q.wanderSync = true; q.wanderBeat = 5; q.wanderChance = 1; q.swell = .1; q.release = 1.9; o->bpm = 120; on(*o, st, {48}); const auto v = run(*o, st, 6); double low = 9, high = 0, step = 0, back = 0; int n = 0;
      for (size_t i = 1500; i + 1 < v.size(); i++) { step = std::max(step, std::fabs(v[i] - v[i - 1])); if (v[i] < v[i - 1] && v[i] <= v[i + 1]) { low = std::min(low, v[i]); high = std::max(high, v[i]); n++; size_t k = i; while (k + 1 < v.size() && v[k] < 1) k++; if (k + 1 < v.size()) back = std::max(back, (k - i) / 375.); } }
      CHECK(n >= 3 && low > .38 && high < .43 && std::fabs(back - .1) < .008 && step < .025, "arp: %d steps start again at %.2f, not at 0, and reach the top in %.2f s; largest jump %.3f", n, low, back, step); }
    { Settings st; auto o = fresh(st); auto& q = st.players[0]; q.sustain = 0; q.decay = .1; q.swell = .01; q.notes = kWander; q.wanderSync = true; q.wanderBeat = 5; q.wanderChance = 1; o->bpm = 120; on(*o, st, {48, 52, 55}); const auto v = run(*o, st, 6); int n = 0; for (size_t i = 1500; i < v.size(); i++) n += v[i] > .8 && v[i - 1] <= .8; CHECK(n >= 3 && n <= 5, "sustain 0: a wandering player starts its envelope at every note (%d in 2 s)", n); }
    { Settings st; auto o = fresh(st); on(*o, st, {48}); auto v = run(*o, st, 1); on(*o, st, {36, 55}); v = run(*o, st, .5); double low = 9; for (double x : v) low = std::min(low, x); CHECK(low == 1 && o->p[0].rise == 1, "another chord at full sustain: the volume stays, only the new note fades in"); }
    { Settings st; auto o = fresh(st); auto& q = st.players[0]; q.drift = .9; q.ampRate = 2; on(*o, st, {48}); run(*o, st, 2); int n = 0; double was = 0, slope = 0, lo = 1e9, hi = 0; for (int k = 0; k < 1500; k++) { run(*o, st, 1 / 375.); const double g = o->p[0].g / o->p[0].lvlG; if (k > 1) { if (slope > 0 && g < was) n++; slope = g - was; } was = g; lo = std::min(lo, g); hi = std::max(hi, g); } CHECK(n >= 7 && n <= 9 && std::fabs(lo / hi - .1) < .02, "amp LFO, 2 Hz and 90%%: %d waves in 4 s, down to %.0f%%", n, lo / hi * 100); }
}
int wanderTest(VST3::Hosting::Module::Ptr m) {
    envelopeTest(); patternTest(m); arpTest(m);
    const auto grid = [&](const char* what, Song& s, size_t from, double len, int want) {
        const auto v = s.changes(from); double lo = 1, hi = -1; for (size_t x : v) { const double b = s.beat[x] / len, late = (b - std::round(b)) * len * 60 / s.bpm; lo = std::min(lo, late); hi = std::max(hi, late); }      // low notes need about 30 ms to ring up, so all come a little late, but equally
        CHECK(std::abs((int)v.size() - want) <= 2 && lo > 0 && hi < .055 && hi - lo < .045, "%s: %d changes, heard %.0f to %.0f ms after the beat", what, (int)v.size(), lo * 1000, hi * 1000);
    };
    const auto sync = [&](Song& s, int beat) { setP(s.p, P("wanderSync", 0), 1); setP(s.p, P("wanderBeat", 0), beat); };
    { Song s(m); sync(s, 5); s.on = true; s.at = 7.37; s.bpm = 100; s.run(12); grid("every 1/4 at 100 BPM, started between beats", s, 9600, 1, 20); }
    { Song s(m); sync(s, 3); s.on = true; s.run(8); grid("1/4 triplets at 120 BPM", s, 9600, 2. / 3, 23); }
    { Song s(m); sync(s, 0); s.on = true; s.run(6); grid("1/16 at 120 BPM", s, 9600, .25, 47); }
    { Song s(m); sync(s, 8); s.c.timeSigNumerator = 3; s.c.timeSigDenominator = 4; s.on = true; s.run(12); grid("every bar in 3/4", s, 9600, 3, 8); }
    { Song s(m); s.c.timeSigNumerator = 4; s.c.timeSigDenominator = 4; sync(s, 5); s.on = true; s.run(4); const size_t a = s.out.size(); s.bpm = 75; s.run(8); grid("after a tempo change to 75 BPM", s, a + 4800, 1, 10); for (int i = 0; i < 4; i++) { s.at = 2; s.run(1.6); } grid("while the song loops", s, a + 4800, 1, 17); }
    { Song s(m); sync(s, 5); s.run(8); const auto v = s.changes(9600); double lo = 9, hi = 0; for (size_t i = 1; i < v.size(); i++) { const double d = (v[i] - v[i - 1]) / 48000.; lo = std::min(lo, d); hi = std::max(hi, d); } CHECK(v.size() >= 14 && lo > .46 && hi < .54, "song stopped: keeps going at the tempo (%d changes, %.2f to %.2f s apart)", (int)v.size(), lo, hi); }
    // free: the engine itself, over a long time
    const auto free = [&](double time, double chance, double secs, double& lo, double& hi, bool& other) {
        auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); Settings st; for (auto& q : st.players) q.on = false; auto& q = st.players[0]; q.on = true; q.notes = kWander; q.wanderTime = time; q.wanderChance = chance; NoteList c; c.n = 4; for (int i = 0; i < 4; i++) c.v[i] = 48 + i * 4; o->chord(c, st); static float z[MAXBLOCK], a[MAXBLOCK], b[MAXBLOCK];
        int n = 0, was = -1; double last = -1; lo = 1e9; hi = 0; other = true; for (int k = 0; k < secs * 375; k++) { step(*o, z, z, a, b, st); const int x = o->p[0].notes.v[0]; if (was >= 0 && x != was) { const double t = k / 375.; if (last >= 0) { lo = std::min(lo, t - last); hi = std::max(hi, t - last); } last = t; n++; } was = x; } return n;
    };
    double lo, hi; bool ot; int n = free(1, 1, 300, lo, hi, ot); CHECK(n > 275 && n < 325 && lo > .49 && hi < 1.51, "free, 1 s, 100%%: %d changes in 300 s, %.2f to %.2f s apart, always another note", n, lo, hi);
    n = free(1, .25, 600, lo, hi, ot); CHECK(n > 115 && n < 185, "free, 1 s, 25%%: %d changes in 600 s", n); n = free(4, .75, 1200, lo, hi, ot); CHECK(n > 190 && n < 260, "as it was before, 4 s and 75%%: %d changes in 1200 s", n); n = free(.1, 0, 60, lo, hi, ot); CHECK(n == 0, "0%%: never moves");
    { auto o = std::make_unique<Orchestra>(); o->prepare(48000, 7); Settings st; auto& q = st.players[0]; q.notes = kWander; q.wanderTime = 30; q.wanderChance = 1; NoteList c; c.n = 2; c.v[0] = 48; c.v[1] = 60; o->chord(c, st); static float z[MAXBLOCK], a[MAXBLOCK], b[MAXBLOCK]; for (int k = 0; k < 750; k++) step(*o, z, z, a, b, st); q.wanderTime = .5; const int x = o->p[0].notes.v[0]; int k = 0; while (k < 3000 && o->p[0].notes.v[0] == x) { step(*o, z, z, a, b, st); k++; } CHECK(k / 375. < .76, "turning the time down works at once, not after the old wait (%.2f s)", k / 375.); }
    {   // a set saved before these settings existed: everything it holds comes back, the new ones start as the old behaviour
        Inst a(m); setP(a, P("level", 3), .33); setP(a, P("wanderTime", 3), 20); setP(a, P("wanderSync", 3), 1); setP(a, P("swell", 3), 2); setP(a, P("entry", 3), 1.5); a.go(48000); std::vector<float> z(512), y(512); a.run(z.data(), y.data(), 512); MemoryStream s; a.comp->getState(&s); const char* d = s.getData(); const int size = (int)s.getSize(); int32 count; memcpy(&count, d + 8, 4);
        std::vector<char> old(d, d + 12); int32 kept = 0; for (int i = 0; i < count; i++) { int32 id; memcpy(&id, d + 12 + i * 12, 4); if (id >= 100 && id % 100 >= 28) continue; old.insert(old.end(), d + 12 + i * 12, d + 24 + i * 12); kept++; } old.insert(old.end(), d + 12 + count * 12, d + size); memcpy(&old[8], &kept, 4); const int32 two = 2; memcpy(&old[4], &two, 4);
        Inst b(m); MemoryStream o(old.data(), (int)old.size()); const auto val = [&](const char* k, int who = 3) { const int i = P(k, who); return toPlain(def(i), b.ctl->getParamNormalized(idOf(i))); }; const bool ok = b.comp->setState(&o) == kResultOk; CHECK(ok && count - kept == 88 && val("wanderOrder") == kRandom && std::fabs(val("level") - .33) < 1e-6 && std::fabs(val("wanderTime", 4) - 4) < 1e-6 && val("wanderSync", 4) == 0 && std::fabs(val("wanderChance", 4) - .75) < 1e-6 && val("sus") == 1, "a set from before opens as it was");
        CHECK(std::fabs(val("swell") - 3.5) < 1e-6 && val("entry") == 0 && val("wanderSync") == 1 && val("wanderBeat") == 5 && val("wanderChance") == 1, "its late entry is a longer attack now (%.1f s), and an arp would start with 1/4", val("swell"));
    }
    std::printf("%d failed\n", fails); return fails;
}
