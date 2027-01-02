// Tannhäuser Gate Orchestra: the sound engine. A direct C++ port of ui/dsp.js: at 48 kHz both
// give the same samples (tests/compare.sh checks that). At higher sample rates the
// block and the per-sample smoothers scale, so the sound keeps its timing and tone.
//
// Signal path per player:
//   own tape (with feedback) > grains (+octave) > note focus > body > HP > LP
//   > swell > guard EQ > pan/width > distance (dry + shared room)
//
// Nothing in process() allocates, locks or calls the system.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fo {

constexpr int NP = 8, NB = 8, MAXBLOCK = 256, SLOTS = 10, MOST = 5, PARTIALS = 6, MAXGRAINS = 32, OLD = 3, MAXNOTES = 128;      // MOST: notes of a chord one player takes
constexpr double GLIDE = 6;                        // a glide is over (a 400th of the way left) after its set time
constexpr double FADE = 1. / 16;                    // per block: notes, bodies and focus change over in about 20 ms
inline double ease(double x) { return 1 - std::sqrt(1 - x); }      // smoothers run once per block of 1.3 ms. x: how much of the way they go in two blocks
constexpr double PI = 3.14159265358979323846, TAU = PI * 2;
constexpr double BAND_HZ[NB] = {62, 125, 250, 500, 1000, 2000, 4000, 8000};

inline double mtof(double m) { return 440 * std::pow(2., (m - 69) / 12); }
inline double clampd(double x, double a, double b) { return x < a ? a : x > b ? b : x; }

enum Notes { kAll, kHigh, kLow, kMid, kWander };
// How often a synced wanderer may move, in quarter notes. The last four are bars.
constexpr int NBEAT = 12, BARS = 8;
constexpr double BEATS[NBEAT] = {.25, 1. / 3, .5, 2. / 3, .75, 1, 1.5, 2, 4, 8, 16, 32};
// In which order a wanderer goes through the chord.
enum Order { kRandom, kUp, kDown, kUpDown, kDownUp, kConverge, kDiverge, kPlayed, NORDER };
enum BodyType { kNone, kString, kMetal, kGlass, kChoir, kBreath };

struct Body { bool comb; double noise; double r[PARTIALS], g[PARTIALS]; double damp; bool vowel, brief; };
inline const Body BODIES[6] = {
    {false, 0, {}, {}, 0, false, false},
    {true, .10, {}, {}, 0, false, false},
    {false, .22, {1, 2, 2.756, 4.07, 5.404, 8.933}, {1, .55, .9, .6, .7, .45}, .22, false, false},
    {false, .16, {1, 2, 2.32, 4.25, 6.63, 9.38}, {1, .35, .8, .7, .5, .35}, .10, false, false},
    {false, .08, {1, 2, 3, 4, 5, 6}, {1, .8, .6, .5, .4, .3}, .05, true, false},
    {false, .9, {1, 2, 3, 4, 5, 7}, {.8, 1, .8, .6, .5, .4}, .04, false, true},
};

struct PlayerSet {
    bool on = true, solo = false;
    int notes = kAll, octave = 0, body = kNone;
    double level = .7, amount = .6, ring = 1.5, tone = .5, size = 220, density = 4, delay = .1, spray = .15, reverse = 0, feedback = 0,
           hp = 40, lp = 6000, res = .1, lfoRate = .1, lfoDepth = .3, pan = 0, width = .4, panRate = .06, panDepth = 0, distance = .35,
           swell = 1, decay = 1, sustain = 1, release = 4, drift = .2, ampRate = .06, wanderTime = 4, wanderChance = 1;      // swell: attack, drift: depth of the amp LFO
    bool wanderSync = false; int wanderBeat = 5, wanderOrder = kRandom;
    bool fixed = false; int floor = 48;            // fixed: whatever is played, this player stays in the octave that begins at the note floor. Otherwise it is moved by octave
    bool arp = false;                              // plays its note or chord again at every step. A wanderer moves by itself
    bool repeats() const { return arp && notes != kWander; }
};
struct Settings {
    double alien = 0, motion = 0, swell = 0, distance = 0, room = 5, guard = .7, mix = 1, volume = .8;
    bool bypass = false;
    PlayerSet players[NP];
};

struct NoteList {
    int n = 0;
    int v[MAXNOTES];
    bool has(int x) const { for (int i = 0; i < n; i++) if (v[i] == x) return true; return false; }
    bool operator==(const NoteList& o) const { return n == o.n && std::equal(v, v + n, o.v); }
};

struct Rng {                                       // mulberry32
    uint32_t s = 1;
    double operator()() {
        s += 0x6D2B79F5u; uint32_t t = s;
        t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return (t ^ (t >> 14)) / 4294967296.;
    }
};

typedef double Two __attribute__((vector_size(16)));      // left and right, calculated at the same time
struct Svf { double a = 0, b = 0; };               // zero-delay state variable filter, one channel
struct Svf2 { Two a = {0, 0}, b = {0, 0}; };         // the same in stereo
struct SvfC { double a1, a2, a3, k; };
struct Grain { double pos, rate; int t, dur; double l, r; };

// The octaves (in semitones) that bring a note into the octave that begins at floor.
inline int home(int note, int floor) { return floor + ((note - floor) % 12 + 12) % 12 - note; }
// How far a player moves its notes. A chord moves as one, its lowest note decides.
inline int shiftOf(const PlayerSet& q, const NoteList& n) { return !q.fixed ? 12 * q.octave : n.n ? home(n.v[0], q.floor) : 0; }
constexpr int FREE = -99;                          // no note in this slot
struct Slide { double off = 0, k = 0; int64_t at = 0; };      // a note that starts off semitones away and slides home: from tape position at, k per second
struct Tone { int note = FREE; Slide slide; };                 // a sounding note, octave included
struct Slot {
    int note = FREE; Slide slide; bool dying = false, taken = false; double on = 0, ex = 0, lvl = 0, fade = 0, pd = 0;      // note = the sounding note, octave included
    double y[PARTIALS * 2] = {}; std::vector<float> dl; int w = 0; double lp = 0, vib = 0;
};

struct Old { double x[32], g; Tone tone; bool cut, brief; };   // a note the focus has left, and its gain

struct Player {
    int i = 0;
    std::vector<float> bl, br;
    Grain grains[MAXGRAINS]; int ng = 0; double next = 0, gn = 0;      // gn: how loud a grain is with this overlap
   
    float gl[MAXBLOCK], gr[MAXBLOCK], fbl[MAXBLOCK], fbr[MAXBLOCK], x[MAXBLOCK], ol[MAXBLOCK], oR[MAXBLOCK];
    double fo[32], fx[4], fm; Tone tone; Old old[OLD];      // the note in focus and the ones it has left
    Slot slots[SLOTS];
    double x1, x2, hpx, hpy, agc, eIn, eOut, slowIn, nenv;
    int body;
    Svf2 hpf, lpf, eq[NB]; Svf an[NB];
    double E[NB], db[NB], tdb[NB];
    double bm[NB], bg, bodyDry, bodyWet, res, resG, lv, fb, mixv[5]; bool warm;      // last block's values, so that every change glides
    double dl, dr, eF, lvlG, sw, up, hold, rise, lift, vol, ph, pph, aph, drift, wanderT, step, stepLen, span, gate, level, on, hp, lp, pan, w, dist, g, amt, k;
    int wander, turn; int64_t start; bool moved;      // wander: which note of the chord, turn: how far through its pattern, start: tape position of its last fresh start. For repeats: span: seconds from step to step, gate: how long the note is still held.
    // sw: the envelope. up: how far its attack has to go, 0 when it is over. rise, lift: the same for new notes that come in while others sound. hold: what is left of the notes before. vol: the volume with rounded corners, or low notes would tick
    NoteList notes; int64_t from, begin; double gone; int before;      // from, begin: tape position of the last change of notes and the one before; gone: how much of them left; before: the lowest of them

    void reset(int idx, size_t len, int comb, Rng& rnd) {
        i = idx; bl.assign(len, 0); br.assign(len, 0); ng = 0; next = 0; gn = 0;
        for (auto* b : {gl, gr, fbl, fbr, x, ol, oR}) std::fill(b, b + MAXBLOCK, 0.f);
        std::fill(fo, fo + 32, 0.); std::fill(fx, fx + 4, 0.); fm = 0; tone = Tone(); for (auto& o : old) o = Old();
        std::fill(bm, bm + NB, 0.); bg = bodyWet = res = fb = 0; bodyDry = resG = 1; lv = -1; warm = false;
        for (auto& s : slots) { s = Slot(); s.dl.assign(comb, 0); s.vib = rnd() * TAU; }
        x1 = x2 = hpx = hpy = eIn = eOut = slowIn = nenv = 0; agc = 1; body = kNone;
        hpf = lpf = Svf2();
        for (int b = 0; b < NB; b++) { an[b] = Svf(); eq[b] = Svf2(); E[b] = db[b] = tdb[b] = 0; }
        dl = dr = eF = sw = hold = lift = vol = wanderT = step = stepLen = span = gate = level = on = pan = g = amt = 0; lvlG = rise = up = 1; moved = false; from = begin = 0; gone = 0; before = FREE;
        ph = rnd(); pph = rnd(); drift = rnd() * TAU; aph = drift / TAU; wander = (int)(rnd() * 97); turn = 0; start = -512000;
        hp = 40; lp = 8000; w = .5; dist = .3; notes.n = 0;
        k = .6 + .8 * ((i * 5 + 3) % 8) / 7;       // how strongly this player follows the macros
    }
};

class Room {                                       // 8-line feedback delay network
  public:
    void prepare(double sampleRate, int scale) {
        sr = sampleRate; rs = sr / 48000; len = 16384 * scale; aplen = 1024 * scale; w = 0; ph = 0; lpc = 1 - std::pow(1 - .42, 1 / rs);
        static const double B[8] = {1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797}, A[4] = {241, 353, 509, 677};
        for (int i = 0; i < 8; i++) { base[i] = B[i] * sr / 48000 * 1.7; d[i].assign(len, 0); lp[i] = 0; }
        for (int i = 0; i < 4; i++) { apn[i] = (int)std::lround(A[i] * rs); apl[i].assign(aplen, 0); apr[i].assign(aplen, 0); }
    }
    void process(const float* iL, const float* iR, float* oL, float* oR, int n, double t60) {
        double g[8], off[8], step[8], v[8];
        for (int i = 0; i < 8; i++) g[i] = std::pow(10., -3 * base[i] / (t60 * sr));
        ph += n / sr;
        for (int i = 0; i < 8; i++) {
            off[i] = base[i] + 9 * rs * std::sin(ph * (.31 + i * .083) * TAU + i);
            step[i] = (base[i] + 9 * rs * std::sin((ph + n / sr) * (.31 + i * .083) * TAU + i) - off[i]) / n;
        }
        const int64_t m = len - 1, am = aplen - 1;
        for (int s = 0; s < n; s++) {
            double a = iL[s], b = iR[s];
            for (int p = 0; p < 4; p++) {
                const int64_t r = (w - apn[p]) & am, q = w & am;
                const double da = apl[p][r], db = apr[p][r], na = a - .62 * da, nb = b - .62 * db;
                apl[p][q] = (float)na; apr[p][q] = (float)nb; a = da + .62 * na; b = db + .62 * nb;
            }
            double sum = 0;
            for (int i = 0; i < 8; i++) {
                const double pos = (double)w - off[i] - step[i] * s + len, fl = std::floor(pos), fr = pos - fl; const int64_t ip = (int64_t)fl;
                const double x = d[i][ip & m] * (1 - fr) + d[i][(ip + 1) & m] * fr;
                lp[i] += lpc * (x * g[i] - lp[i]); v[i] = lp[i] * .75 + x * g[i] * .25; sum += v[i];
            }
            const double h = sum * .25;            // Householder feedback matrix
            double l = 0, r = 0;
            for (int i = 0; i < 8; i++) {
                d[i][w & m] = (float)(v[i] - h + (i & 1 ? b : a) * .5);
                const double o = i & 2 ? -v[i] : v[i]; if (i & 1) r += o; else l += o;
            }
            oL[s] = (float)(oL[s] + l * .7); oR[s] = (float)(oR[s] + r * .7); w++;
        }
    }
  private:
    double sr = 48000, rs = 1, lpc = .42, ph = 0, base[8], lp[8]; int len = 0, aplen = 0, apn[4]; int64_t w = 0;
    std::vector<float> d[8], apl[4], apr[4];
};

class Orchestra {
  public:
    Player p[NP];
    int N = 64;                                    // block size; about 1.3 ms at every sample rate
    double peak = 0, inEnv = 0;
    double beat = 0, bpm = 120, bar = 4;           // song position in quarter notes, tempo, quarter notes per bar. Runs on by itself; the plugin sets it from the host
    NoteList notes;

    static int latencyFor(double sr) { return blockFor(sr) * 3 / 2; }      // one block plus the limiter's look-ahead
    static int blockFor(double sr) { return sr < 60000 ? 64 : sr < 120000 ? 128 : 256; }

    void prepare(double sampleRate, uint32_t seed) {
        sr = sampleRate; N = blockFor(sr); const int scale = N / 64; rs = sr / 48000; rnd.s = seed;
        size_t len = 1; while (len < 5.4 * sr) len *= 2;
        tape = (int64_t)len; mask = tape - 1; w = 0; comb = 4096 * scale;
        for (int i = 0; i < NP; i++) p[i].reset(i, len, comb, rnd);
        room.prepare(sr, scale); bends.assign((size_t)(tape / N * 2), 1.); crooked = -2 * tape; for (auto& s : slides) s = Slide(); std::fill(pressed, pressed + 128, 0u); presses = 0;
        notes.n = 0; inEnv = inSlow = 0; idle = true; quiet = 1; out = 1; dry = 0; wet = 1; peak = 0; dt = N / sr; beat = 0; fast = ref = 0; lev = 1e-6; gap = true; rise = 0;
        for (int b = 0; b < NB; b++) { bandW[b] = svfc(BAND_HZ[b], 1.2); eqg[b] = std::tan(PI * std::min(BAND_HZ[b], sr * .45) / sr); }
        for (int i = 0; i <= 2048; i++) hann[i] = (float)(.5 - .5 * std::cos(TAU * i / 2048));
        slow = per(.002); rel = per(6e-5);
        look = N / 2; lw = 0; hot = look + 1; hold = 1; lsum = look; for (auto* b : {ll, lr}) std::fill(b, b + LOOK, 0.); for (auto* b : {need, held}) std::fill(b, b + LOOK, 1.);
    }

    // New harmony. Expects sorted notes without repeats. Every player looks only at its own notes:
    //   the same as before: it plays on as if nothing had happened
    //   new ones: its envelope starts again from where it is, and the new notes fade in with the attack (restart = false: they are there at once)
    //   gone ones: they are released, by also reading the tape from before the change for a while (see the grains)
    //   back again during that release: the new sound rises from where the release has got to, over what still rings
    // late: how many seconds ago the sound itself changed.
    void chord(const NoteList& s, const Settings& st, bool restart = true, double late = 0) {
        if (s == notes) return;
        const bool off = notes.n > 0; notes = s;
        for (auto& q : p) {
            const PlayerSet& set = st.players[q.i]; NoteList now; int left = 0, fresh = 0; const bool rung = q.hold > .03, anew = off ? idle : !rung;
            if (q.notes.n) for (int i = 0; i < s.n; i++) if (s.v[i] == q.notes.v[0]) q.wander = i;      // a wanderer stays on its note if it can
            if (anew && s.n) q.start = w;
            if (set.wanderOrder && s.n && landing(q)) { q.turn = 0; q.wander = seat(set.wanderOrder, 0); q.wanderT = set.wanderTime; }      // a pattern begins at its beginning, even if the fingers land one by one
            if (set.repeats() && s.n && landing(q)) q.wanderT = set.wanderTime;
            pick(q, set.notes, now); if (!s.n) left = q.notes.n; else { for (int i = 0; i < q.notes.n; i++) left += !now.has(q.notes.v[i]); for (int i = 0; i < now.n; i++) fresh += !q.notes.has(now.v[i]); }
            if (left || fresh) q.moved = off && landing(q);
            if (off && left && !gap) { q.begin = q.from; q.from = w - (int64_t)std::floor(late * sr); q.gone = (double)left / q.notes.n; q.before = q.notes.v[0]; q.hold = std::max(q.hold, q.sw); }
            if (s.n && (fresh || anew || !off)) strike(q);
            if (!s.n || !restart) continue;
            if (fresh || anew || !off) { q.span = stepTime(set); q.gate = q.span * .5; }
            if (idle && !rung) { q.sw = 0; q.up = q.rise = 1; continue; }
            const double from = !off ? q.sw > .03 ? std::min(1., q.hold / q.sw) : 1 : landing(q) ? 1 : 1 - .65 * fresh / now.n;
            if (from < q.rise) { q.rise = from; q.lift = 1 - from; }
        }
    }

    // The pitch wheel: the input of the next block is bent by a factor that moves from one value to the other. All players bend with it.
    void bend(double from, double to) { const int64_t b = w / N, m = (int64_t)bends.size() - 1; bends[b & m] = from; bends[(b + 1) & m] = to; if (from != 1 || to != 1) crooked = w; }
    // A note of the input starts off semitones away from its pitch and slides there within secs. ahead: where in the next block it starts. Call it before chord().
    void glide(int note, double off, double secs, int ahead) { if (note >= 0 && note < 128) slides[note] = {off, GLIDE / std::max(.001, secs), w + ahead}; }

    // A key goes down. Call it before chord(). The order matters for the pattern "Played", and a note that is already there starts its envelope again.
    void press(int note) { if (note >= 0 && note < 128) pressed[note] = ++presses; if (notes.has(note)) for (auto& q : p) if (q.notes.has(note)) strike(q); }

    // One block of exactly N samples. Input and output must not overlap.
    void process(const float* inL, const float* inR, float* outL, float* outR, const Settings& st) {
        double e = 0; for (int i = 0; i < N; i++) e += (double)inL[i] * inL[i] + (double)inR[i] * inR[i];
        inEnv += (e / N - inEnv) * ease(.05); inSlow += (e / N - inSlow) * ease(.004);
        quiet = inEnv < 1e-7 ? quiet + dt : 0; idle = quiet > 1.5; gaps(e / N);
        for (auto* b : {outL, outR, rl, rr}) std::fill(b, b + N, 0.f);
        { const int64_t b = w / N, m = (int64_t)bends.size() - 1; now = (bends[b & m] + bends[(b + 1) & m]) / 2; }
        bool anySolo = false; for (auto& q : st.players) anySolo |= q.solo && q.on;
        for (auto& q : p) player(q, st.players[q.i], st, anySolo, inL, inR, outL, outR);
        guard(st.guard);
        room.process(rl, rr, outL, outR, N, st.room);
        // at the usual 80% volume, fully dry is exactly as loud as the input
        const double dg = st.bypass ? 1 : std::cos(st.mix * PI / 2) / 1.28, wg = st.bypass ? 0 : std::sin(st.mix * PI / 2), og = st.bypass ? 1 : st.volume * 1.6;
        double pk = 0;
        for (int i = 0; i < N; i++) {
            dry += (dg - dry) * slow; wet += (wg - wet) * slow; out += (og - out) * slow;
            double l = (outL[i] * wet + inL[i] * dry) * out, r = (outR[i] * wet + inR[i] * dry) * out;
            limiter(l, r, st.bypass); outL[i] = (float)l; outR[i] = (float)r; pk = std::max({pk, std::fabs(l), std::fabs(r)});
        }
        peak = std::max(peak * (1 - ease(.03)), pk); w += N; beat += dt * bpm / 60;
    }

  private:
    // The envelope starts again, always from where it is: the attack leads from there to the top. One that is still on its way up goes on.
    static void strike(Player& p) { if (!(p.up > 0)) p.up = p.sw < .999 ? 1 - p.sw : 0; }

    // The sound itself stops while the notes stay: bridge it like a change of notes, with what was there just before.
    void gaps(double e) {
        fast += (e - fast) * ease(.2); ref += (e - ref) * ease(e > ref ? .05 : .01);
        if (gap) { if (fast > lev * .1 && fast > 1e-7) { gap = false; rise = w - (int64_t)std::floor(.05 * sr); } else lev *= 1 - ease(.002); return; }
        if (fast > ref * .06 || ref < 1e-7) return;
        gap = true; lev = ref; if (!notes.n) return;
        for (auto& q : p) if ((double)(w - q.from) > .3 * sr) { q.begin = std::max(q.from, rise); q.from = w - (int64_t)std::floor(.2 * sr); q.gone = 1; q.before = q.notes.n ? q.notes.v[0] : FREE; q.hold = std::max(q.hold, q.sw); }
    }
    // Sees peaks 0.7 ms before they arrive and turns down smoothly, so loud chords are not clipped.
    static constexpr int LOOK = 512; int look = 32, lw = 0, hot = 33; double hold = 1, lsum = 32, ll[LOOK], lr[LOOK], need[LOOK], held[LOOK];
    void limiter(double& l, double& r, bool off) {
        const double a = std::max(std::fabs(l), std::fabs(r)), q = !off && a > .89 ? .89 / a : 1; need[lw & (LOOK - 1)] = q; ll[lw & (LOOK - 1)] = l; lr[lw & (LOOK - 1)] = r; hot = q < 1 ? 0 : hot + 1;
        double m = 1; if (hot <= look) for (int k = 0; k <= look; k++) m = std::min(m, need[(lw - k) & (LOOK - 1)]); else hot = look + 1;
        hold = std::min(m, hold + (1 - hold) * rel); lsum += hold - held[(lw - look) & (LOOK - 1)]; held[lw & (LOOK - 1)] = hold;
        const double g = lsum / look; l = ll[(lw - look) & (LOOK - 1)] * g; r = lr[(lw - look) & (LOOK - 1)] * g; lw = (lw + 1) & (LOOK - 1);
    }
    double sr = 48000, rs = 1, dt = 0, inSlow = 0, quiet = 1, out = 1, dry = 0, wet = 1, slow = .002, rel = 6e-5, eqg[NB];
    int64_t tape = 0, mask = 0, w = 0; double fast = 0, ref = 0, lev = 1e-6; bool gap = true; int64_t rise = 0; int comb = 4096; bool idle = true;
    std::vector<double> bends; int64_t crooked = 0; Slide slides[128]; uint32_t pressed[128] = {}, presses = 0; double now = 1;      // bend at every block border of the tape; when it was last bent; bend in the middle of this block
    double bent(double pos) const { const double b = pos / N, f = std::floor(b); const int64_t i = (int64_t)f, m = (int64_t)bends.size() - 1; const double a = bends[i & m]; return a + (bends[(i + 1) & m] - a) * (b - f); }
    double hertz(int note, const Slide& s, double at) const { return mtof(note + (s.off ? s.off * std::exp(-s.k * std::max(0., at - (double)s.at) / sr) : 0)) * now; }      // at: tape position
    SvfC bandW[NB]; Rng rnd; Room room; float rl[MAXBLOCK], rr[MAXBLOCK], hann[2049];

    double per(double c) const { return rs == 1 ? c : 1 - std::pow(1 - c, 1 / rs); }   // per-sample smoother, same time at any rate
    SvfC svfc(double f, double q) const { const double g = std::tan(PI * std::min(f, sr * .45) / sr), k = 1 / q, a1 = 1 / (1 + g * (g + k)); return {a1, g * a1, g * g * a1, k}; }

    // Free: about every wanderTime seconds, each time a little different. Synced: exactly on the beat grid.
    // At each of these moments the player moves to another note of the chord with the set chance. Players that repeat play theirs again instead.
    double stepTime(const PlayerSet& q) const { return q.wanderSync ? BEATS[q.wanderBeat] * (q.wanderBeat >= BARS ? bar / 4 : 1) * 60 / bpm : q.wanderTime; }
    void roam(Player& p, const PlayerSet& q) {
        bool due = false;
        if (q.wanderSync) {
            const double len = BEATS[q.wanderBeat] * (q.wanderBeat >= BARS ? bar / 4 : 1), s = std::floor(beat / len + 1e-6);
            due = len == p.stepLen && s != p.step; p.step = s; p.stepLen = len;
        } else { p.stepLen = 0; p.wanderT = std::min(p.wanderT, q.wanderTime * 1.5) - dt; if (p.wanderT <= 0) { due = true; p.wanderT = q.wanderTime * (.5 + rnd()); } }
        const bool hit = due && rnd() < q.wanderChance; if (due) { p.span = q.wanderSync ? stepTime(q) : p.wanderT; if (hit) p.gate = p.span * .5; }
        if (hit && (q.notes == kWander || q.repeats())) strike(p);
        if (hit && notes.n > 1) { p.wander = q.wanderOrder ? onward(p, q.wanderOrder) : (p.wander % notes.n + 1 + (int)(rnd() * (notes.n - 1))) % notes.n; p.moved = true; }
    }

    // The fingers of a first chord land one by one. For 80 ms a note the player only passes through does not count: it stops instead of being released.
    bool landing(const Player& p) const { return (double)(w - p.start) < .08 * sr; }

    // Step k of a pattern, as a place in the chord counted from below.
    int seat(int order, int k) const {
        const int n = notes.n;
        switch (order) {
            case kDown: return n - 1 - k;
            case kUpDown: return k < n ? k : 2 * n - 2 - k;
            case kDownUp: return k < n ? n - 1 - k : k - n + 1;
            case kDiverge: k = n - 1 - k; [[fallthrough]];
            case kConverge: return k & 1 ? n - 1 - k / 2 : k / 2;
            case kPlayed: for (int i = 0; i < n; i++) { int before = 0; for (int j = 0; j < n; j++) before += pressed[notes.v[j]] < pressed[notes.v[i]] || (pressed[notes.v[j]] == pressed[notes.v[i]] && j < i); if (before == k) return i; } return 0;
            default: return k;
        }
    }
    // The next step. After a change of chord the player goes on from the note it is on.
    int onward(Player& p, int order) const {
        const int n = notes.n, len = order == kUpDown || order == kDownUp ? 2 * n - 2 : n; int k = p.turn % len;
        for (int i = 0; i < len && seat(order, k) != p.wander % n; i++) k = (k + 1) % len;
        p.turn = (k + 1) % len; return seat(order, p.turn);
    }

    void pick(Player& q, int mode, NoteList& o) const {
        const NoteList& n = notes; if (!n.n) { o = q.notes; return; }
        const auto one = [&](int x) { o.n = 1; o.v[0] = x; };
        switch (mode) {
            case kHigh: one(n.v[n.n - 1]); break;
            case kLow: one(n.v[0]); break;
            case kMid: one(n.v[(n.n - 1) / 2]); break;
            case kWander: one(n.v[q.wander % n.n]); break;
            default: { const int c = std::min(n.n, MOST); o.n = c; for (int i = 0; i < c; i++) o.v[i] = n.v[n.n - c + i]; }
        }
    }

    void player(Player& p, const PlayerSet& q, const Settings& m, bool anySolo, const float* sl, const float* srr, float* outL, float* outR) {
        const double k = p.k; const bool audible = q.on && (!anySolo || q.solo);
        p.on += ((audible ? 1 : 0) - p.on) * ease(.06);
        const auto up = [&](double x, double a) { return a >= 0 ? x + (1 - x) * clampd(a * k, 0, 1) : x * (1 - clampd(-a * k, 0, 1)); };
        // --- tape ---
        const int64_t w0 = w; const double fb0 = p.fb, fbs = (clampd(q.feedback + std::max(0., m.alien) * .15 * k, 0, .85) - fb0) / N; p.fb += fbs * N; float *bl = p.bl.data(), *br = p.br.data();
        for (int i = 0; i < N; i++) { const int64_t j = (w0 + i) & mask; const double fb = fb0 + fbs * i; const bool echo = fb != 0; bl[j] = (float)(sl[i] + (echo ? std::tanh(p.fbl[i] * fb) : 0)); br[j] = (float)(srr[i] + (echo ? std::tanh(p.fbr[i] * fb) : 0)); }
        NoteList picked;
        if (!audible && p.on < 1e-4) {
            p.level = p.hold = 0; std::fill(p.E, p.E + NB, 0.); p.ng = 0; std::fill(p.fbl, p.fbl + N, 0.f); std::fill(p.fbr, p.fbr + N, 0.f);
            p.lp = clampd(q.lp, 40, 18000); p.hp = clampd(q.hp, 20, 12000); p.pan = q.pan;      // the window shows these, and it comes back in the right place
            pick(p, q.notes, picked); p.notes = picked; return;
        }
        // --- grains ---
        NoteList next; pick(p, q.notes, next); const int up12 = shiftOf(q, next);
        const double was = q.fixed && next.n && p.before != FREE ? std::pow(2., (home(p.before, q.floor) - up12) / 12.) : 1;      // what was played before the change may need other octaves
        const double oct = std::pow(2., up12 / 12.), sizeF = clampd(q.size / 1000 * std::pow(2., -m.alien * k * .8), .02, 1), sizeS = q.fixed && oct > 1 ? std::min(sizeF, 1.1 / (oct - 1)) : sizeF;      // far up, grains get short (see dur). More of them then, or there would be holes
        const double over = q.density, spray = clampd(q.spray + m.alien * .35 * k, 0, 2), cents = 5 + std::max(0., m.alien) * 28 * k;
        // Until the old chord is released: new sound fades in (p.rise), old sound fades out (p.hold), and the louder of envelope and old sound is the player's volume
        const auto attack = [&] { const double a = std::max(.015, q.swell * std::pow(4., m.swell * k)); return q.repeats() && p.span > 0 ? std::min(a, .4 * p.span) : a; };      // shorter where a step leaves no room for it
        const double S0 = std::max(p.sw, p.hold), newG = S0 > 1e-6 ? p.sw / S0 : 1, climb = p.lift / attack() / sr, oldG = S0 > 1e-6 ? p.gone * p.hold / S0 : 0;
        p.next -= N;
        while (p.next <= 0) {
            p.next += std::max(32., sizeS / over * sr * (.7 + .6 * rnd()));
            if (p.ng < MAXGRAINS) {
                const double rate = oct * std::pow(2., (rnd() * 2 - 1) * cents / 1200);
                const bool rev = rnd() < clampd(q.reverse + std::max(0., m.alien) * .3 * k, 0, 1);
                double dur = sizeS * sr; if (rate > 1) dur = std::min(dur, 1.1 * sr / (rate - 1)); dur = std::floor(dur);
                double back = (q.delay + rnd() * spray) * sr + 4 + N;
                if (!rev) back += std::max(0., rate - 1) * dur;
                back = std::min(back, (double)tape - N - 8 - (rev ? (rate * std::max(1., was) + 1) * dur : std::max(0., 1 - rate * std::min(1., was)) * dur));
                const double pan = (rnd() * 2 - 1) * .8; double pos = (double)(w0 + N) - back; const double len = rate * dur; const bool isNew = pos + (rev ? -.5 : .5) * len > (double)p.from; const double v = isNew ? newG * std::min(1., p.rise + climb * dur * .5) * 1.41 : 1.41;      // as loud as it should be in the middle of the grain
                const double rate2 = rate * was, dur2 = rate2 > 1 ? std::floor(std::min(dur, 1.1 * sr / (rate2 - 1))) : dur, rateN = isNew ? rate : rate2, durN = isNew ? dur : dur2;
                if (!isNew && !rev && was > 1) pos = (double)(w0 + N) - std::max(back, std::min(std::max(0., rate2 - 1) * dur2 + 4 + N, (double)tape - N - 8));      // faster than planned: start earlier, or it would overtake the recording
                p.grains[p.ng++] = {pos, rev ? -rateN : rateN, 0, (int)durN, std::sqrt(.5 * (1 - pan)) * v, std::sqrt(.5 * (1 + pan)) * v};
                if (isNew && oldG > 1e-3 && p.ng < MAXGRAINS) {      // its twin from just before the change
                    const double pan2 = (rnd() * 2 - 1) * .8, len2 = rate2 * dur2, start = (double)p.from - 2 - rnd() * std::min(.4 * sr, std::max(0., (double)(p.from - p.begin) - len2)) - (rev ? 0 : len2);
                    if (start - (rev ? len2 : 0) > (double)(w0 + N - tape) + dur + 8) p.grains[p.ng++] = {start, rev ? -rate2 : rate2, 0, (int)dur2, std::sqrt(.5 * (1 - pan2)) * 1.41 * oldG, std::sqrt(.5 * (1 + pan2)) * 1.41 * oldG};
                }
            }
        }
        float *gl = p.gl, *gr = p.gr; std::fill(gl, gl + N, 0.f); std::fill(gr, gr + N, 0.f);
        const double gn = 1 / std::sqrt(std::max(1., over) * .42); const bool straight = w0 - crooked > tape;
        for (int c = 0; c < p.ng; c++) {
            Grain& g = p.grains[c]; const double hs = 2048. / g.dur, a = g.l * gn, b = g.r * gn; double pos = g.pos, rate = g.rate; int t = g.t; const int n = std::min(N, g.dur - t);
            if (!straight) {      // whenever its piece of tape was recorded, a grain sounds as bent as the wheel is now. It must stay on the tape
                rate *= now / bent(pos + rate * n * .5); rate = std::min(std::max(rate, ((double)(w0 + 2 * N + 8 - tape) - pos) / n), ((double)(w0 + N - 2) - pos) / n);
            }
            for (int i = 0; i < n; i++) {
                const double fl = std::floor(pos), fr = pos - fl; const int64_t ip = (int64_t)fl, j = ip & mask, j2 = (ip + 1) & mask; const double win = hann[(int)(t * hs)];
                gl[i] = (float)(gl[i] + (bl[j] + ((double)bl[j2] - bl[j]) * fr) * win * a); gr[i] = (float)(gr[i] + (br[j] + ((double)br[j2] - br[j]) * fr) * win * b);
                pos += rate; t++;
            }
            g.pos = pos; g.t = t;
        }
        { int o = 0; for (int c = 0; c < p.ng; c++) if (p.grains[c].t < p.grains[c].dur) { if (o != c) p.grains[o] = p.grains[c]; o++; } p.ng = o; }
        if (p.gn > 0 && p.gn != gn) for (int i = 0; i < N; i++) { const double k = p.gn / gn, v = k + (1 - k) * (i + 1) / N; gl[i] = (float)(gl[i] * v); gr[i] = (float)(gr[i] * v); }      // another overlap: change over within the block
        p.gn = gn; std::copy(gl, gl + N, p.fbl); std::copy(gr, gr + N, p.fbr);
        // --- which notes does this player follow ---
        roam(p, q); pick(p, q.notes, picked); p.notes = picked; const NoteList& nl = p.notes; const int upNow = shiftOf(q, nl);      // a wanderer may just have moved
        const double fall = std::exp(-6.9 * dt / q.release), slowly = std::exp((p.hold > 0 ? -.7 / q.release : -6.9 / .4) * dt); const double heard = (double)w0 + N * .5 - (q.delay + spray * .5 + std::fabs(oct - 1) * sizeS * .5) * sr;      // where on the tape this player is, on average
        focus(p, slowly, nl.n ? Tone{nl.v[0] + upNow, slides[nl.v[0] & 127]} : Tone(), q.notes != kAll && nl.n, heard, gl, gr);
        // --- body ---
        const double amtT = q.body == kNone ? 0 : up(q.amount, m.alien); p.amt += (amtT - p.amt) * ease(.04);
        const bool swap = q.body != kNone && p.body != q.body;      // a new body: fade the old one out, change, fade in
        if (swap && (p.body == kNone || p.bg == 0)) { p.body = q.body; p.agc = 1; p.bg = 0; for (auto& s : p.slots) s.note = FREE; }
        else p.bg = clampd(p.bg + (swap ? -FADE : FADE), 0, 1);
        if (p.amt > 1e-5 && p.body != kNone) bodyFx(p, q, nl, upNow, slowly, heard, gl, gr);
        else { p.bodyDry = 1; p.bodyWet = 0; for (auto& s : p.slots) s.note = FREE; }
        // --- filters ---
        const double mo = m.motion >= 0 ? 1 + m.motion * 1.5 * k : 1 + m.motion, extra = std::max(0., m.motion) * .3 * k;
        p.ph = std::fmod(p.ph + q.lfoRate * dt, 1.); p.pph = std::fmod(p.pph + q.panRate * dt, 1.); p.aph = std::fmod(p.aph + q.ampRate * dt, 1.); p.drift += dt * (.22 + .05 * p.i);
        const double lfo = std::sin(p.ph * TAU), plfo = std::sin(p.pph * TAU), lpT = clampd(q.lp * std::pow(2., lfo * (q.lfoDepth * mo + extra)), 40, 18000);
        const double lp0 = p.lp, hp0 = p.hp, res0 = p.res, lg0 = p.resG;
        p.lp *= std::pow(lpT / p.lp, ease(.25)); p.hp *= std::pow(clampd(q.hp, 20, 12000) / p.hp, ease(.25)); p.res += (q.res - p.res) * ease(.1); p.resG = 1 / (1 + p.res * .8);
        const double lpS = std::sqrt(p.lp / lp0), hpS = std::sqrt(p.hp / hp0), lgs = (p.resG - lg0) / N; const int sub = N / 2;
        for (int part = 1; part <= 2; part++) {                     // two small steps per block, so sweeps stay smooth
          const double rs4 = res0 + (p.res - res0) * part / 2; const SvfC h = svfc(hp0 * std::pow(hpS, part), .707), l = svfc(lp0 * std::pow(lpS, part), .6 + rs4 * rs4 * 11);
          Two a = p.hpf.a, b = p.hpf.b, a2 = p.lpf.a, b2 = p.lpf.b;
          for (int i = (part - 1) * sub; i < part * sub; i++) {
              const Two v0 = {gl[i], gr[i]}; Two v3 = v0 - b, v1 = h.a1 * a + h.a2 * v3, v2 = b + h.a2 * a + h.a3 * v3;
              a = 2 * v1 - a; b = 2 * v2 - b; const Two hp = v0 - h.k * v1 - v2;
              v3 = hp - b2; v1 = l.a1 * a2 + l.a2 * v3; v2 = b2 + l.a2 * a2 + l.a3 * v3;
              a2 = 2 * v1 - a2; b2 = 2 * v2 - b2; v2 = v2 * (lg0 + lgs * i); gl[i] = (float)v2[0]; gr[i] = (float)v2[1];
          }
          p.hpf = {a, b}; p.lpf = {a2, b2};
        }
        // --- auto level: a player that is filtered down to a thin slice still gets heard ---
        double ef = 0; for (int i = 0; i < N; i++) ef += (double)gl[i] * gl[i] + (double)gr[i] * gr[i];
        p.eF += (ef / N - p.eF) * ease(.008);
        if (inEnv > 1e-6 && p.eF > 1e-10) { const double t = clampd(std::pow(inSlow / p.eF, .36), .5, 11); p.lvlG += (t - p.lvlG) * ease(.006); }
        // --- envelope: attack, decay, sustain. Players that repeat also release it, half a step after each start ---
        const double att = attack(), dr = clampd(q.drift * mo + extra, 0, .95), come = 1 - dr * (.5 + .5 * std::sin(p.aph * TAU)); const bool steps = q.repeats();
        if (p.rise < 1) p.rise = std::min(1., p.rise + p.lift * dt / att);
        if (!steps) p.span = 0; else if (notes.n) { if (p.span == 0) { p.span = stepTime(q); p.gate = p.span * .5; } p.gate -= dt; }
        if (steps && !notes.n) {}      // no keys, no steps: the sound fades by itself
        else if (steps && p.gate <= 0) { p.up = 0; p.sw *= std::exp(-6.9 * dt / std::min(q.release, 4 * p.span)); }
        else if (p.up > 0) { p.sw += p.up * dt / att; if (p.sw >= 1) { p.sw = 1; p.up = 0; } }
        else p.sw += (q.sustain - p.sw) * (1 - std::exp(-3 * dt / q.decay));
        p.hold = p.hold > 1e-3 ? p.hold * fall : 0; p.vol += (std::max(p.sw, p.hold) - p.vol) * ease(.22);
        p.lv = p.lv < 0 ? q.level : p.lv + (q.level - p.lv) * ease(.12);
        const double G = p.vol * come * p.lv * p.lv * 1.9 * p.lvlG * p.on;
        // --- analysis and guard EQ ---
        for (int i = 0; i < N; i++) p.x[i] = (float)(((double)gl[i] + gr[i]) * .5);
        double a[NB], d[NB], en[NB] = {}, A1[NB], A2[NB], A3[NB], K[NB]; for (int b = 0; b < NB; b++) { a[b] = p.an[b].a; d[b] = p.an[b].b; const SvfC& c = bandW[b]; A1[b] = c.a1; A2[b] = c.a2; A3[b] = c.a3; K[b] = c.k; }
        for (int i = 0; i < N; i++) { const double x = p.x[i]; for (int b = 0; b < NB; b++) { const double v3 = x - d[b], v1 = A1[b] * a[b] + A2[b] * v3, v2 = d[b] + A2[b] * a[b] + A3[b] * v3; a[b] = 2 * v1 - a[b]; d[b] = 2 * v2 - d[b]; const double y = v1 * K[b]; en[b] += y * y; } }
        Bell bells[NB]; int nb = 0;
        for (int b = 0; b < NB; b++) {
            p.an[b] = {a[b], d[b]}; const double e = en[b] / N * G * G * 2; p.E[b] += (e - p.E[b]) * ease(e > p.E[b] ? .035 : .012);
            p.db[b] += (p.tdb[b] - p.db[b]) * ease(.03);
            if (p.db[b] < -.005) bells[nb++] = bell(p, b); else { p.eq[b] = Svf2(); p.bm[b] = 0; }
        }
        if (nb) for (int i = 0; i < N; i++) {      // all bands in one go: they can overlap in the processor, one after the other they cannot
            Two x = {gl[i], gr[i]};
            for (int n = 0; n < nb; n++) { Bell& B = bells[n]; const Two v3 = x - B.d, v1 = B.a1 * B.a + B.a2 * v3, v2 = B.d + B.a2 * B.a + B.a3 * v3; B.a = 2 * v1 - B.a; B.d = 2 * v2 - B.d; x = x + (B.m0 + B.ms * i) * v1; }
            gl[i] = (float)x[0]; gr[i] = (float)x[1];
        }
        for (int n = 0; n < nb; n++) p.eq[bells[n].b] = {bells[n].a, bells[n].d};
        // --- pan, width, distance ---
        const double panT = clampd(q.pan + plfo * clampd(q.panDepth * mo + extra, 0, 1), -1, 1); p.pan += (panT - p.pan) * ease(.1);
        p.w += (q.width - p.w) * ease(.1); const double distT = up(q.distance, m.distance); p.dist += (distT - p.dist) * ease(.05);
        const double pa = (p.pan + 1) * PI / 4, cl = std::cos(pa) * 1.414, cr = std::sin(pa) * 1.414, far = p.dist;
        const double now[5] = {cl, cr, p.w, 1 - far * .92, .06 + far * .8}; double at[5], st[5]; for (int c = 0; c < 5; c++) { at[c] = p.warm ? p.mixv[c] : now[c]; st[c] = (now[c] - at[c]) / N; p.mixv[c] = now[c]; } p.warm = true;
        const double ac = 1 - std::exp(-TAU * (17000 * std::pow(.2, far)) / sr), g0 = p.g; double lev = 0;
        for (int i = 0; i < N; i++) {
            const double g = g0 + (G - g0) * i / N, L = at[0] + st[0] * i, R = at[1] + st[1] * i, dry1 = at[3] + st[3] * i, send = at[4] + st[4] * i, mid = ((double)gl[i] + gr[i]) * .5, side = ((double)gl[i] - gr[i]) * .5 * (at[2] + st[2] * i) * 1.5;
            p.dl += ac * ((mid + side) * L * g - p.dl); p.dr += ac * ((mid - side) * R * g - p.dr);
            outL[i] = (float)(outL[i] + p.dl * dry1); outR[i] = (float)(outR[i] + p.dr * dry1); rl[i] = (float)(rl[i] + p.dl * send); rr[i] = (float)(rr[i] + p.dr * send);
            lev += p.dl * p.dl + p.dr * p.dr;
        }
        p.g = G; p.level += (std::sqrt(lev / N / 2) - p.level) * ease(.12);
    }

    struct Bell { Two a, d; double a1, a2, a3, m0, ms; int b; };      // one band of the guard EQ, for one block
    Bell bell(Player& p, int b) const {
        const double g = eqg[b], A = std::pow(10., p.db[b] / 40), k = 1 / (1.1 * A), a1 = 1 / (1 + g * (g + k)), m1 = k * (A * A - 1), m0 = p.bm[b]; p.bm[b] = m1;
        return {p.eq[b].a, p.eq[b].b, a1, g * a1, g * g * a1, m0, (m1 - m0) / N, b};
    }

    // Pull one note's harmonics out of the full chord. A note it leaves is released; a wanderer's own moves are quicker.
    void focus(Player& p, double fall, const Tone& to, bool want, double heard, float* gl, float* gr) {
        const double m0 = p.fm, m1 = clampd(m0 + (want ? FADE : -FADE), 0, 1); p.fm = m1; if (!m0 && !m1) return;
        if (!m0) { std::fill(p.fo, p.fo + 32, 0.); std::fill(p.fx, p.fx + 4, 0.); p.tone = to; for (auto& o : p.old) o.g = 0; }
        else if (want && to.note != p.tone.note) {
            Old* b = &p.old[0]; for (auto& o : p.old) if (o.g < b->g) b = &o;
            if (b->g > 0) b->cut = true;                            // all in use: end the quietest first
            else { std::copy(p.fo, p.fo + 32, b->x); std::fill(p.fo, p.fo + 32, 0.); b->tone = p.tone; b->g = 1; b->cut = landing(p); b->brief = p.moved; p.tone = to; }
        }
        float *L = p.x, *R = p.ol; std::copy(gl, gl + N, L); std::copy(gr, gr + N, R);
        for (int i = 0; i < N; i++) { const double d = 1 - m0 - (m1 - m0) * i / N; gl[i] = (float)(L[i] * d); gr[i] = (float)(R[i] * d); }
        harmonics(p.fo, p.fx, hertz(p.tone.note, p.tone.slide, heard), m0, m1, L, R, gl, gr);
        const double quick = std::min(fall, std::exp(-6.9 * dt / .4));
        for (auto& o : p.old) if (o.g > 0) { const double g0 = o.g; o.g = o.cut ? std::max(0., g0 - FADE) : g0 > 2e-3 ? g0 * (o.brief ? quick : fall) : 0; harmonics(o.x, p.fx, hertz(o.tone.note, o.tone.slide, heard), m0 * g0, m1 * o.g, L, R, gl, gr); }
        p.fx[0] = L[N - 1]; p.fx[1] = L[N - 2]; p.fx[2] = R[N - 1]; p.fx[3] = R[N - 2];
    }
    void harmonics(double* x, const double* s, double hz, double from, double to, const float* L, const float* R, float* gl, float* gr) {
        const double step = (to - from) / N, bw = clampd(hz * .035, 5, 40), r = std::exp(-PI * bw / sr), b0 = (1 - r * r) / 2;
        double A1[8] = {}, HG[8] = {}, l1[8], l2[8], r1[8], r2[8]; const double a2 = -r * r;
        for (int h = 0; h < 8; h++) {
            const double* o = x + h * 4; l1[h] = o[0]; l2[h] = o[1]; r1[h] = o[2]; r2[h] = o[3];
            const double f = hz * (h + 1); if (f > sr * .42) { l1[h] = l2[h] = r1[h] = r2[h] = 0; continue; }
            A1[h] = 2 * r * std::cos(TAU * f / sr); HG[h] = 1.6 * std::pow(h + 1., -.4);
        }
        double xl1 = s[0], xl2 = s[1], xr1 = s[2], xr2 = s[3];
        for (int i = 0; i < N; i++) {
            const double v = from + step * i, il = b0 * (L[i] - xl2), ir = b0 * (R[i] - xr2); xl2 = xl1; xl1 = L[i]; xr2 = xr1; xr1 = R[i]; double yl[8], yr[8], sl = 0, sr_ = 0;
            for (int h = 0; h < 8; h++) { yl[h] = il + A1[h] * l1[h] + a2 * l2[h]; l2[h] = l1[h]; l1[h] = yl[h]; }
            for (int h = 0; h < 8; h++) { yr[h] = ir + A1[h] * r1[h] + a2 * r2[h]; r2[h] = r1[h]; r1[h] = yr[h]; }
            for (int h = 0; h < 8; h++) { sl += yl[h] * HG[h]; sr_ += yr[h] * HG[h]; }
            gl[i] = (float)(gl[i] + sl * v); gr[i] = (float)(gr[i] + sr_ * v);
        }
        for (int h = 0; h < 8; h++) { double* o = x + h * 4; const bool in = HG[h] > 0; o[0] = in ? l1[h] : 0; o[1] = in ? l2[h] : 0; o[2] = in ? r1[h] : 0; o[3] = in ? r2[h] : 0; }      // too high to sound: starts from rest when it is bent back down
    }

    void bodyFx(Player& p, const PlayerSet& q, const NoteList& nl, int up, double fall, double heard, float* gl, float* gr) {
        const Body& B = BODIES[p.body]; float *x = p.x, *ol = p.ol, *oR = p.oR; std::fill(ol, ol + N, 0.f); std::fill(oR, oR + N, 0.f);
        // exciter: mono grains plus breath noise that follows their level
        double ein = 0; const double hp = 1 - TAU * 35 / sr;
        for (int i = 0; i < N; i++) {
            const double v = ((double)gl[i] + gr[i]) * .5; p.hpy = hp * (p.hpy + v - p.hpx); p.hpx = v;
            p.nenv += (std::fabs(v) - p.nenv) * slow; ein += (double)gl[i] * gl[i] + (double)gr[i] * gr[i];
            x[i] = (float)(p.hpy + (rnd() * 2 - 1) * p.nenv * B.noise * 3);
        }
        ein /= N * 2;
        // hand notes to slots; notes that leave the chord keep ringing. If all slots ring, fade the quietest out first and take it then
        for (auto& s : p.slots) { s.on = s.note != FREE && nl.has(s.note - up) ? 1 : 0; s.taken = false; if (s.on) s.dying = false; else if (s.lvl < 1e-6) s.dying = true; }
        for (int c = 0; c < nl.n; c++) {
            const int n = nl.v[c] + up; bool have = false; for (auto& s : p.slots) have |= s.note == n; if (have) continue;
            Slot* best = nullptr; const auto rank = [](const Slot& s) { return s.note == FREE ? 2 : s.dying ? 1 : 0; };
            for (auto& s : p.slots) if (!s.on && !s.taken && (!best || rank(s) > rank(*best) || (rank(s) == rank(*best) && s.lvl < best->lvl))) best = &s;
            if (!best) break;
            best->taken = true; if (best->note != FREE) { best->dying = true; continue; }
            best->note = n; best->slide = slides[nl.v[c] & 127]; best->on = 1; best->ex = best->lvl = best->pd = best->lp = 0; best->fade = 1; best->dying = false; std::fill(best->y, best->y + PARTIALS * 2, 0.); std::fill(best->dl.begin(), best->dl.end(), 0.f);
        }
        const double ring = B.brief ? std::min(q.ring, .5) * .5 : q.ring, tone = q.tone, x1 = p.x1, x2 = p.x2;
        const int cm = comb - 1;
        for (auto& s : p.slots) {
            if (s.note == FREE) continue;
            const double f0 = s.fade; s.fade = clampd(f0 + (s.dying ? -FADE : FADE), 0, 1); const double fs = (s.fade - f0) / N;
            s.vib += dt * TAU * (4.6 + p.i * .13); double lv = 0;
            const double ex0 = s.ex; s.ex += (s.on - s.ex) * (s.on || p.moved ? ease(.02) : 1 - fall); const double dex = (s.ex - ex0) / N;
            const double hz = hertz(s.note, s.slide, heard) * (1 + (B.vowel ? .0035 : .0008) * std::sin(s.vib));
            if (B.comb) {
                const double per0 = clampd(sr / hz, 4, comb - 96), fb = std::pow(10., -3 * per0 / (ring * sr)), c0 = clampd(.12 + tone * .85, .1, .97), c = per(c0), pd1 = per0 - (1 - c) / c, pd0 = s.pd > 0 ? s.pd : pd1, pds = (pd1 - pd0) / N; s.pd = pd1;
                double lp = s.lp, ex = ex0; int wp = s.w; float* dl = s.dl.data();
                for (int i = 0; i < N; i++) {
                    const double pos = wp - (pd0 + pds * i) + 2 * comb, fl = std::floor(pos), fr = pos - fl; const int ip = (int)fl;
                    const double d = dl[ip & cm] * (1 - fr) + dl[(ip + 1) & cm] * fr;
                    lp += c * (d - lp); ex += dex; const double y = x[i] * ex * .3 + lp * fb; dl[wp & cm] = (float)y; wp++;
                    const double v = f0 + fs * i; ol[i] = (float)(ol[i] + y * v); oR[i] = (float)(oR[i] + d * v); lv += y * y;
                }
                s.lp = lp; s.w = wp & 0xffffff;
            } else {                                                // all partials side by side, which the processor does much faster
                double A1[PARTIALS] = {}, A2[PARTIALS] = {}, B0[PARTIALS] = {}, y1[PARTIALS], y2[PARTIALS];
                for (int k = 0; k < PARTIALS; k++) {
                    y1[k] = s.y[k * 2]; y2[k] = s.y[k * 2 + 1];
                    const double f = hz * B.r[k]; if (f > sr * .42) { y1[k] = y2[k] = 0; continue; }
                    const double t60 = std::max(.02, ring / (1 + k * B.damp * 3)), r = std::exp(-6.91 / (t60 * sr)); A1[k] = 2 * r * std::cos(TAU * f / sr); A2[k] = -r * r;
                    double g = B.g[k] * std::pow(.35 + tone * 1.1, k * .6);
                    if (B.vowel) {
                        const double f1 = 500 + 260 * std::sin(p.drift * .7), f2 = 1500 + 700 * std::cos(p.drift * .43), u = (f - f1) / 260, v = (f - f2) / 420;
                        g *= .25 + 1.6 * std::exp(-u * u) + 1.1 * std::exp(-v * v);
                    }
                    B0[k] = (1 - r * r) * .5 * g * std::sqrt(1 + t60 * 3);
                }
                double xa = x1, xb = x2, ex = ex0, e[PARTIALS] = {};
                for (int i = 0; i < N; i++) {
                    ex += dex; const double in = ex * (x[i] - xb), v = f0 + fs * i; xb = xa; xa = x[i]; double y[PARTIALS];
                    for (int k = 0; k < PARTIALS; k++) { y[k] = B0[k] * in + A1[k] * y1[k] + A2[k] * y2[k]; y2[k] = y1[k]; y1[k] = y[k]; e[k] += y[k] * y[k]; }
                    const double even = y[0] + y[2] + y[4], odd = y[1] + y[3] + y[5];
                    ol[i] = (float)(ol[i] + (even + odd * .35) * v); oR[i] = (float)(oR[i] + (even * .35 + odd) * v);
                }
                for (int k = 0; k < PARTIALS; k++) { s.y[k * 2] = y1[k]; s.y[k * 2 + 1] = y2[k]; lv += e[k]; }
            }
            s.lvl += (lv / N - s.lvl) * ease(.02); if (s.dying && s.fade <= 0) s.note = FREE;
        }
        p.x1 = x[N - 1]; p.x2 = x[N - 2];
        // make-up gain: match the body's loudness to what went in, but only while it is being played
        double eo = 0; for (int i = 0; i < N; i++) eo += (double)ol[i] * ol[i] + (double)oR[i] * oR[i];
        p.eIn += (ein - p.eIn) * ease(.01); p.eOut += (eo / N / 2 - p.eOut) * ease(.01); p.slowIn += (p.eIn - p.slowIn) * ease(.004);
        if (p.eIn > 1e-7 && p.eIn > p.slowIn * .5) { const double t = clampd(std::sqrt(p.eIn / (p.eOut + 1e-10)), .05, 14); p.agc += (t - p.agc) * ease(.012); }
        const double d0 = p.bodyDry, w0 = p.bodyWet; p.bodyDry = std::cos(p.amt * p.bg * PI / 2); p.bodyWet = std::sin(p.amt * p.bg * PI / 2) * p.agc;
        for (int i = 0; i < N; i++) { const double dg = d0 + (p.bodyDry - d0) * i / N, wg = w0 + (p.bodyWet - w0) * i / N; gl[i] = (float)(gl[i] * dg + ol[i] * wg); gr[i] = (float)(gr[i] * dg + oR[i] * wg); }
    }

    // Space guard. For every player and band: how much energy sits at the same
    // stereo position? If it is much more than the loudest single player there,
    // turn the pile-up down, quieter players first. Then hold each band to a ceiling.
    void guard(double amt) {
        for (int b = 0; b < NB; b++) {
            double tot = 0; for (auto& q : p) tot += q.E[b] * std::pow(10., q.db[b] / 10);
            const double ceil = -19 - std::max(0, b - 2) * 2.2, over = 10 * std::log10(tot + 1e-12) - ceil, bus = over > 0 ? -over * .65 : 0;
            for (auto& q : p) {
                double H = 0, mx = 0, db = 0;
                for (auto& o : p) { const double s = .22 + .3 * (q.w + o.w), d = (q.pan - o.pan) / s, e = o.E[b] * std::exp(-d * d); H += e; mx = std::max(mx, e); }
                if (H > 1e-8 && q.E[b] > 1e-9) { const double pile = 10 * std::log10(H / (mx * 1.35)); if (pile > 0) db = -pile * (1 + 1.2 * (1 - std::min(1., q.E[b] / mx))); }
                q.tdb[b] = clampd((db + bus) * amt, -18, 0);
            }
        }
    }
};

}  // namespace fo
