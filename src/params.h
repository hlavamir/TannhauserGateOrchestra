// Every parameter, once. The plugin, its saved state and the interface all read this table.
#pragma once
#include "source.h"
#include "generated.h"     // FACTORY_MACROS / FACTORY_PLAYERS, made from ui/presets.js by tools/build_ui.js
#include <cstdio>
#include <string>

namespace fo {

enum Kind { kLin, kLog, kSwitch, kChoice, kStep };
enum Unit { uPct, uHz, uSec, uMs, uOct, uRate, uPan, uBi, uTimes, uNone, uSemi, uNote, uCents, uGlide, uRange };
struct Def { const char* key; const char* title; double lo, hi; Kind kind; Unit unit; };

// Order and position are part of saved projects: only ever append.
inline constexpr Def MACRO[] = {
    {"alien", "Alien", -1, 1, kLin, uBi}, {"motion", "Motion", -1, 1, kLin, uBi}, {"swell", "Attack", -1, 1, kLin, uBi}, {"distance", "Distance", -1, 1, kLin, uBi},
    {"room", "Room length", 1, 15, kLog, uSec}, {"guard", "Space guard", 0, 1, kLin, uPct}, {"mix", "Dry/Wet", 0, 1, kLin, uPct},
    {"volume", "Volume", 0, 1, kLin, uPct}, {"film", "Film look", 0, 1, kLin, uPct}, {"bypass", "Hear original only", 0, 1, kSwitch, uNone},
    {"source", "Notes from", 0, 2, kChoice, uNone}, {"sustain", "Sustain pedal", 0, 1, kSwitch, uNone},
    {"latch", "Latch", 0, 1, kSwitch, uNone},
    // the instrument inside
    {"sound", "Sound source", 0, 2, kChoice, uNone}, {"wave", "Synth wave 1", 0, 3, kChoice, uNone}, {"wave2", "Synth wave 2", 0, 3, kChoice, uNone}, {"pitch2", "Synth pitch 2", -24, 24, kStep, uSemi},
    {"detune", "Synth detune", 0, 50, kLin, uCents}, {"blend", "Synth blend", 0, 1, kLin, uPct}, {"sub", "Synth sub", 0, 1, kLin, uPct}, {"noise", "Synth noise", 0, 1, kLin, uPct},
    {"synCut", "Synth cutoff", 40, 18000, kLog, uHz}, {"synRes", "Synth resonance", 0, 1, kLin, uPct}, {"synEnv", "Synth filter envelope", 0, 6, kLin, uOct}, {"synA", "Synth attack", .001, 10, kLog, uSec}, {"synD", "Synth decay", .01, 15, kLog, uSec},
    {"synS", "Synth sustain", 0, 1, kLin, uPct}, {"synR", "Synth release", .01, 15, kLog, uSec}, {"synVel", "Synth velocity", 0, 1, kLin, uPct}, {"synLevel", "Synth level", 0, 1, kLin, uPct},
    {"root", "Sampler root note", 0, 127, kStep, uNote}, {"tune", "Sampler fine tune", -50, 50, kLin, uCents}, {"start", "Sampler start", 0, 1, kLin, uPct}, {"end", "Sampler end", 0, 1, kLin, uPct},
    {"loop", "Sampler loop", 0, 1, kSwitch, uNone}, {"loopAt", "Sampler loop from", 0, 1, kLin, uPct},
    {"smpCut", "Sampler cutoff", 40, 18000, kLog, uHz}, {"smpRes", "Sampler resonance", 0, 1, kLin, uPct}, {"smpEnv", "Sampler filter envelope", 0, 6, kLin, uOct}, {"smpA", "Sampler attack", .001, 10, kLog, uSec}, {"smpD", "Sampler decay", .01, 15, kLog, uSec},
    {"smpS", "Sampler sustain", 0, 1, kLin, uPct}, {"smpR", "Sampler release", .01, 15, kLog, uSec}, {"smpVel", "Sampler velocity", 0, 1, kLin, uPct}, {"smpLevel", "Sampler level", 0, 1, kLin, uPct},
    {"glide", "Synth glide", .01, 5, kLog, uGlide}, {"bend", "Pitch bend", -1, 1, kLin, uPct}, {"bendRange", "Pitch bend range", 0, 24, kStep, uRange},
    // modulation, see mod.h
    {"l1Shape", "LFO 1 shape", 0, 6, kChoice, uNone}, {"l1Rate", "LFO 1 speed", .01, 20, kLog, uRate}, {"l1Sync", "LFO 1 sync", 0, 1, kSwitch, uNone}, {"l1Beat", "LFO 1 speed synced", 0, NBEAT - 1, kChoice, uNone}, {"l1Both", "LFO 1 bipolar", 0, 1, kSwitch, uNone},
    {"l2Shape", "LFO 2 shape", 0, 6, kChoice, uNone}, {"l2Rate", "LFO 2 speed", .01, 20, kLog, uRate}, {"l2Sync", "LFO 2 sync", 0, 1, kSwitch, uNone}, {"l2Beat", "LFO 2 speed synced", 0, NBEAT - 1, kChoice, uNone}, {"l2Both", "LFO 2 bipolar", 0, 1, kSwitch, uNone},
    {"l3Shape", "LFO 3 shape", 0, 6, kChoice, uNone}, {"l3Rate", "LFO 3 speed", .01, 20, kLog, uRate}, {"l3Sync", "LFO 3 sync", 0, 1, kSwitch, uNone}, {"l3Beat", "LFO 3 speed synced", 0, NBEAT - 1, kChoice, uNone}, {"l3Both", "LFO 3 bipolar", 0, 1, kSwitch, uNone},
    {"l4Shape", "LFO 4 shape", 0, 6, kChoice, uNone}, {"l4Rate", "LFO 4 speed", .01, 20, kLog, uRate}, {"l4Sync", "LFO 4 sync", 0, 1, kSwitch, uNone}, {"l4Beat", "LFO 4 speed synced", 0, NBEAT - 1, kChoice, uNone}, {"l4Both", "LFO 4 bipolar", 0, 1, kSwitch, uNone},
    {"wheel", "Modulation wheel", 0, 1, kLin, uPct},
    // the eight macros: sources for modulation that the host can move, with names of the user's own. Bipolar ones are at rest in the middle
    {"u1", "Macro 1", 0, 1, kLin, uPct}, {"u2", "Macro 2", 0, 1, kLin, uPct}, {"u3", "Macro 3", 0, 1, kLin, uPct}, {"u4", "Macro 4", 0, 1, kLin, uPct}, {"u5", "Macro 5", 0, 1, kLin, uPct}, {"u6", "Macro 6", 0, 1, kLin, uPct}, {"u7", "Macro 7", 0, 1, kLin, uPct}, {"u8", "Macro 8", 0, 1, kLin, uPct},
    {"u1Both", "Macro 1 bipolar", 0, 1, kSwitch, uNone}, {"u2Both", "Macro 2 bipolar", 0, 1, kSwitch, uNone}, {"u3Both", "Macro 3 bipolar", 0, 1, kSwitch, uNone}, {"u4Both", "Macro 4 bipolar", 0, 1, kSwitch, uNone}, {"u5Both", "Macro 5 bipolar", 0, 1, kSwitch, uNone}, {"u6Both", "Macro 6 bipolar", 0, 1, kSwitch, uNone}, {"u7Both", "Macro 7 bipolar", 0, 1, kSwitch, uNone}, {"u8Both", "Macro 8 bipolar", 0, 1, kSwitch, uNone}};
static_assert(sizeof MACRO / sizeof(Def) < 100);      // player ids start at 100
inline constexpr Def PLAYER[] = {
    {"on", "On", 0, 1, kSwitch, uNone}, {"solo", "Solo", 0, 1, kSwitch, uNone}, {"level", "Level", 0, 1, kLin, uPct},
    {"notes", "Follows", 0, 4, kChoice, uNone}, {"octave", "Octave", -2, 2, kStep, uOct}, {"body", "Resonant body", 0, 5, kChoice, uNone},
    {"amount", "Body amount", 0, 1, kLin, uPct}, {"ring", "Ring", .1, 10, kLog, uSec}, {"tone", "Brightness", 0, 1, kLin, uPct},
    {"size", "Grain size", 20, 1000, kLog, uMs}, {"density", "Grain overlap", 1, 8, kLin, uTimes}, {"delay", "Delay", 0, 3, kLin, uSec}, {"spray", "Scatter", 0, 2, kLin, uSec},
    {"reverse", "Reverse", 0, 1, kLin, uPct}, {"feedback", "Feedback", 0, .85, kLin, uPct},
    {"hp", "High-pass", 20, 8000, kLog, uHz}, {"lp", "Low-pass", 60, 18000, kLog, uHz}, {"res", "Resonance", 0, 1, kLin, uPct}, {"lfoRate", "LFO speed", .01, 8, kLog, uRate}, {"lfoDepth", "LFO depth", 0, 3, kLin, uOct},
    {"pan", "Position", -1, 1, kLin, uPan}, {"width", "Width", 0, 1, kLin, uPct}, {"distance", "Distance", 0, 1, kLin, uPct}, {"panRate", "Pan LFO speed", .01, 4, kLog, uRate}, {"panDepth", "Pan LFO depth", 0, 1, kLin, uPct},
    {"swell", "Attack", .01, 8, kLog, uSec}, {"entry", "Late entry", 0, 4, kLin, uSec}, {"drift", "Amp LFO depth", 0, 1, kLin, uPct},      // Late entry is gone since 1.8, see Plugin::setState
    {"wanderTime", "Wander time", .1, 30, kLog, uSec}, {"wanderSync", "Wander sync", 0, 1, kSwitch, uNone}, {"wanderBeat", "Wander time synced", 0, NBEAT - 1, kChoice, uNone}, {"wanderChance", "Wander chance", 0, 1, kLin, uPct},
    {"release", "Release", .1, 10, kLog, uSec},
    {"wanderOrder", "Wander pattern", 0, NORDER - 1, kChoice, uNone},
    {"place", "Up/Down", 0, 1, kLin, uPct},      // follows from High-pass and Low-pass, and moves both
    {"arp", "Arp", 0, 1, kSwitch, uNone},
    {"decay", "Decay", .01, 15, kLog, uSec}, {"sus", "Sustain", 0, 1, kLin, uPct}, {"ampRate", "Amp LFO speed", .01, 8, kLog, uRate},
    {"fixed", "Octave absolute", 0, 1, kSwitch, uNone}, {"floor", "Octave from", 16, 96, kStep, uNote}};      // absolute: always in the octave that begins at this note
constexpr int NM = sizeof(MACRO) / sizeof(Def), NQ = sizeof(PLAYER) / sizeof(Def), NPAR = NM + NP * NQ;
enum MacroIx { mAlien, mMotion, mSwell, mDistance, mRoom, mGuard, mMix, mVolume, mFilm, mBypass, mSource, mSustain, mLatch, mSound, mSynth, mSampler = mSound + 17, mGlide = mSampler + 15, mBend, mBendRange, mLfo, mWheel = mLfo + 20, mUser, mUserBoth = mUser + 8 };      // first of each group
enum PlayerIx { qOn, qSolo, qLevel, qNotes, qOctave, qHp = 15, qLp = 16, qWidth = 21, qSwell = 25, qEntry, qDrift, qTime, qSync, qBeat, qChance, qPlace = 34, qFixed = 39, qFloor };
constexpr int NLFO = 4, NUSER = 8;
static_assert(mUserBoth + NUSER == NM);
enum LfoShape { kSine4, kTri4, kSquare4, kDown4, kUp4, kNoise4, kRandom4 };
enum NotesFrom { kAuto, kMidi, kListen };
constexpr int UI_W = 1360, UI_H = 850, UI_MIN_W = 952, UI_MAX_W = 3400;      // the window keeps this shape
inline int heightFor(int w) { return (int)std::lround((double)w * UI_H / UI_W); }

inline const char* const CH_SOURCE[] = {"Auto", "MIDI", "Listening"};
inline const char* const CH_SOUND[] = {"External", "Synth", "Sampler"};
inline const char* const CH_WAVE[] = {"Saw", "Square", "Triangle", "Sine"};
inline const char* const CH_LFO[] = {"Sine", "Triangle", "Square", "Saw down", "Saw up", "Noise", "Random"};
inline const char* const CH_NOTES[] = {"All notes", "Highest", "Lowest", "Middle", "Wandering"};
inline const char* const CH_BODY[] = {"None", "Giant string", "Bowed metal", "Glass", "Choir", "Breath"};

inline const char* const CH_BEAT[] = {"1/16", "1/8T", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1 bar", "2 bars", "4 bars", "8 bars"};      // T: triplet, D: dotted
inline const char* const CH_ORDER[] = {"Random", "Up", "Down", "Up Down", "Down Up", "Converge", "Diverge", "Played"};
static_assert(sizeof CH_ORDER / sizeof *CH_ORDER == NORDER);
static_assert(sizeof CH_BEAT / sizeof *CH_BEAT == NBEAT);

constexpr double NOGLIDE = .0105;      // the lowest position of the glide knob is off
inline const Def& def(int ix) { return ix < NM ? MACRO[ix] : PLAYER[(ix - NM) % NQ]; }
inline int playerOf(int ix) { return ix < NM ? -1 : (ix - NM) / NQ; }
inline uint32_t idOf(int ix) { return ix < NM ? 1 + ix : 100 * (1 + (ix - NM) / NQ) + (ix - NM) % NQ; }
inline int ixOf(uint32_t id) {
    if (id >= 1 && id <= (uint32_t)NM) return (int)id - 1;
    const int p = (int)(id / 100) - 1, q = id % 100; return p >= 0 && p < NP && q < NQ ? NM + p * NQ + q : -1;
}
inline const char* const* choices(const Def& d, int& n) {
    const std::string k = d.key; n = (int)(d.hi - d.lo) + 1; return k == "source" ? CH_SOURCE : k == "sound" ? CH_SOUND : k == "wave" || k == "wave2" ? CH_WAVE : k == "notes" ? CH_NOTES : k.size() == 7 && k.substr(2) == "Shape" ? CH_LFO : k == "wanderBeat" || (k.size() == 6 && k.substr(2) == "Beat") ? CH_BEAT : k == "wanderOrder" ? CH_ORDER : CH_BODY;
}
inline double toPlain(const Def& d, double n) {
    n = clampd(n, 0, 1);
    if (d.kind == kLog) return d.lo * std::pow(d.hi / d.lo, n);
    const double v = d.lo + n * (d.hi - d.lo); return d.kind == kLin ? v : std::round(v);
}
inline double toNorm(const Def& d, double v) {
    if (!std::isfinite(v)) v = d.lo;
    v = clampd(v, d.lo, d.hi); return clampd(d.kind == kLog ? std::log(v / d.lo) / std::log(d.hi / d.lo) : (v - d.lo) / (d.hi - d.lo), 0, 1);
}

// What the host sees, in the order of its list. Live fills a plugin's panel by itself only up to 64 parameters, and controllers
// go through the list in banks of 8, so it is short and sorted by what belongs together. Everything else stays inside the plugin.
constexpr int HOST_MACROS[] = {mAlien, mMotion, mSwell, mDistance, mRoom, mGuard, mMix, mVolume}, HOST_PLAYER[] = {qPlace, qWidth, qSolo, qOn};
constexpr int NHL = NUSER + NP, NHM = NHL + (int)(sizeof HOST_MACROS / sizeof(int)), NHOST = NHM + NP * (int)(sizeof HOST_PLAYER / sizeof(int));      // the first 16 are all that some controllers reach: the user's macros and the levels. After these there are three more that only carry the pedal and the two wheels
constexpr int NLIST = NHOST + 3;
inline int hosted(int k) { return k < NUSER ? mUser + k : k < NHL ? NM + (k - NUSER) * NQ + qLevel : k < NHM ? HOST_MACROS[k - NHL] : k < NHOST ? NM + (k - NHM) % NP * NQ + HOST_PLAYER[(k - NHM) / NP] : k == NHOST ? mSustain : k == NHOST + 1 ? mBend : mWheel; }
inline int placeInList(int ix) { for (int k = 0; k < NHOST; k++) if (hosted(k) == ix) return k; return -1; }
inline bool isHosted(int ix) { return placeInList(ix) >= 0; }
inline bool isUser(int ix) { return ix >= mUser && ix < mUser + NUSER; }
inline double userOut(double v, bool both) { return both ? 2 * v - 1 : v; }      // what a macro gives, from its value
inline bool isPlace(int ix) { return ix >= NM && (ix - NM) % NQ == qPlace; }
inline bool isFilter(int ix) { return ix >= NM && ((ix - NM) % NQ == qHp || (ix - NM) % NQ == qLp); }

// Up/Down: where a player stands between the lowest and the highest place it can reach without changing its shape.
struct Reach { double lo, hi; Reach(double hp, double lp) : lo(std::max(20 / hp, 60 / lp)), hi(std::min(8000 / hp, 18000 / lp)) {} bool any() const { return hi > lo * 1.0001; } };
inline double placeOf(double hp, double lp) { const Reach r(hp, lp); return r.any() ? clampd(-std::log(r.lo) / std::log(r.hi / r.lo), 0, 1) : .5; }
inline bool moveTo(double& hp, double& lp, double place) { const Reach r(hp, lp); if (!r.any()) return false; const double k = r.lo * std::pow(r.hi / r.lo, clampd(place, 0, 1)); hp *= k; lp *= k; return true; }

// Settings saved before 1.8: Late entry became a longer attack, and steps were in seconds. A wandering player keeps that, for the others they start with what an arp needs.
constexpr double OLD_STEPS[] = {4, 0, 8, .75};      // time, sync, beat, chance
template <class V> void modernize(V&& v) {
    for (int p = 0; p < NP; p++) {
        const int k = NM + p * NQ; v[k + qSwell] = std::min(8., v[k + qSwell] + v[k + qEntry]); v[k + qEntry] = 0;
        bool same = v[k + 3] != kWander; for (int i = 0; i < 4; i++) same &= std::fabs(v[k + qTime + i] - OLD_STEPS[i]) < 1e-6; if (same) { v[k + qSync] = 1; v[k + qBeat] = 5; v[k + qChance] = 1; }
    }
}

// 1.9.6 had a choice Bass under Follows: the lowest note, always between 41 and 78 Hz. Now it is Lowest with an absolute octave.
constexpr int OLD_BASS = 5, BASS_FLOOR = 28;
template <class V> void unbass(V&& v, int p) { const int k = NM + p * NQ; v[k + qNotes] = kLow; v[k + qFixed] = 1; v[k + qFloor] = clampd(BASS_FLOOR + 12 * v[k + qOctave], 16, 96); v[k + qOctave] = 0; }

inline double factory(int ix) { if (ix < NM) return FACTORY_MACROS[ix]; const double* f = FACTORY_PLAYERS[playerOf(ix)]; return isPlace(ix) ? placeOf(f[qHp], f[qLp]) : f[(ix - NM) % NQ]; }

inline std::string text(const Def& d, double v) {
    char b[48]; const auto f = [&](const char* s, double x) { std::snprintf(b, sizeof b, s, x); return std::string(b); };
    if (d.kind == kSwitch) return v > .5 ? "On" : "Off";
    if (d.kind == kChoice) { int n; auto c = choices(d, n); return c[(int)clampd(std::round(v), 0, n - 1)]; }
    switch (d.unit) {
        case uPct: return f("%.0f%%", v * 100);
        case uHz: return v >= 1000 ? f(v < 9950 ? "%.1f kHz" : "%.0f kHz", v / 1000) : f("%.0f Hz", v);
        case uSec: return v < 1 ? f("%.0f ms", v * 1000) : f("%.1f s", v);
        case uMs: return f("%.0f ms", v);
        case uOct: return d.kind == kStep ? (v == 0 ? "Original" : f("%+.0f oct", v)) : f("%.1f oct", v);
        case uRate: return v < 1 ? f(v > .1 ? "%.1f s" : "%.0f s", 1 / v) : f("%.1f Hz", v);
        case uPan: return std::fabs(v) < .02 ? "Centre" : f(v < 0 ? "L %.0f" : "R %.0f", std::fabs(v) * 100);
        case uBi: return std::fabs(v) < .01 ? "As set" : f("%+.0f%%", v * 100);
        case uTimes: return f("%.1fx", v);
        case uGlide: return v < NOGLIDE ? "Off" : v < 1 ? f("%.0f ms", v * 1000) : f("%.1f s", v);
        case uRange: return v == 0 ? "Off" : f("%.0f st", v);
        case uSemi: return v == 0 ? "Original" : f("%+.0f st", v);
        case uCents: return f("%.0f ct", std::fabs(v) < .5 ? 0 : v);
        case uNote: { static const char* const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; const int n = (int)std::lround(v); return N[n % 12] + std::to_string(n / 12 - 2); }      // named like Live does: middle C is C3
        default: return f("%.2f", v);
    }
}

// v[] holds plain values in table order.
template <class F> void toSettings(F&& v, Settings& s) {
    s.alien = v(mAlien); s.motion = v(mMotion); s.swell = v(mSwell); s.distance = v(mDistance); s.room = v(mRoom); s.guard = v(mGuard);
    s.mix = v(mMix); s.volume = v(mVolume); s.bypass = v(mBypass) > .5;
    for (int i = 0; i < NP; i++) {
        PlayerSet& p = s.players[i]; int k = NM + i * NQ; const auto n = [&] { return (double)v(k++); };
        p.on = n() > .5; p.solo = n() > .5; p.level = n(); p.notes = (int)n(); p.octave = (int)n(); p.body = (int)n(); p.amount = n(); p.ring = n(); p.tone = n();
        p.size = n(); p.density = n(); p.delay = n(); p.spray = n(); p.reverse = n(); p.feedback = n(); p.hp = n(); p.lp = n(); p.res = n(); p.lfoRate = n(); p.lfoDepth = n();
        p.pan = n(); p.width = n(); p.distance = n(); p.panRate = n(); p.panDepth = n(); p.swell = n(); n(); p.drift = n();
        p.wanderTime = n(); p.wanderSync = n() > .5; p.wanderBeat = (int)clampd(n(), 0, NBEAT - 1); p.wanderChance = n(); p.release = n(); p.wanderOrder = (int)clampd(n(), 0, NORDER - 1); n(); p.arp = n() > .5; p.decay = n(); p.sustain = n(); p.ampRate = n(); p.fixed = n() > .5; p.floor = (int)n();
    }
}

template <class F> void toSource(F&& v, SourceSet& s) {
    int k = mSound; const auto n = [&] { return (double)v(k++); }; const auto shape = [&](Shape& q) { q.cut = n(); q.res = n(); q.env = n(); q.a = n(); q.d = n(); q.s = n(); q.r = n(); q.vel = n(); q.level = n(); };
    s.sound = (int)n(); s.wave = (int)n(); s.wave2 = (int)n(); s.pitch2 = (int)n(); s.detune = n(); s.mix = n(); s.sub = n(); s.noise = n(); shape(s.syn);
    s.root = (int)n(); s.tune = n(); s.from = s.start = n(); s.end = n(); s.loop = n() > .5; s.loopAt = n(); shape(s.smp); s.glide = v(mGlide); if (s.glide < NOGLIDE) s.glide = 0;
}

}  // namespace fo
