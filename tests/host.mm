// A small VST3 host for testing. The tests without a window are plain C++ and run on Windows too, see host.cpp.
//   host render <plugin.vst3> <1..5>      checks: 1 state, 2 sample rates, 3 repeatability, 4 silence, 5 listening
//   host automation <plugin.vst3>         what the host sees and moves
//   host wander <plugin.vst3>             when wandering players change notes, against a pretend song position
//   host source <plugin.vst3>             its inputs, its synth and its sampler
//   host bend <plugin.vst3>               pitch wheel and glide, in the synth and in the players
//   host presets <plugin.vst3> <setups> [n]  every setup, or only number n: level, and what its macros do. setups: from tests/setups.js
//   host old <plugin.vst3> <older plugin.vst3>  do sets from an older version still open and sound the same
//   host sourcewindow <plugin.vst3> <out-prefix>  the Sound source tab
//   host pictures <plugin.vst3> <out-prefix>      pictures for the README
//   host resize <plugin.vst3> <out-prefix>  resizes the window and watches the real screen
//   host latch <plugin.vst3>              what the players follow after the keys are let go
//   host ui <plugin.vst3> <out-prefix>    opens the window off screen, drives it, saves pictures
//   host speed <plugin.vst3>              how much of a processor core the sound and the window need
#ifdef __OBJC__
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include <libproc.h>
#include <mach/mach_time.h>
#endif
#include "steps.h"
#include "../src/detect.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/utility/stringconvert.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstunits.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
using namespace Steinberg; using namespace Steinberg::Vst; using namespace fo;

static int fails = 0;
#define CHECK(ok, ...) do { const bool k_ = (ok); std::printf("%s  ", k_ ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!k_) fails++; } while (0)

constexpr size_t NONAMES = 16 * 4;      // the last bytes of a saved state while no macro has a name
constexpr size_t NFACTORY = sizeof FACTORY_MOVES / sizeof *FACTORY_MOVES;
// A new plugin starts with the first setup, its macros and what they move. Most tests want a plugin in which nothing moves: this takes them out of its state
static void calm(std::vector<char>& b) {
    size_t tail = 4 + 16 * NFACTORY + 4 + NONAMES; for (auto* n : FACTORY_NAMES) tail += std::strlen(n); b.resize(b.size() - tail); b.insert(b.end(), 8 + NONAMES, 0);
    for (size_t p = 12, n = NPAR; n--; p += 12) { int32 id; std::memcpy(&id, &b[p], 4); const int ix = ixOf((uint32_t)id); const double zero = 0; if (ix >= mUser && ix < mUserBoth + NUSER) std::memcpy(&b[p + 4], &zero, 8); }
}

struct Handler : IComponentHandler, IComponentHandler2 {      // counts what the plugin tells its host, and passes edits on like a host does
    std::map<ParamID, double> edits; std::vector<std::pair<ParamID, double>> queue; int begin = 0, end = 0, restarts = 0, titles = 0, dirty = 0;      // restarts: whatever is not only about the names of the macros
    int32 flags = 0, offset = 0;      // offset: the sample at which the queue reaches the plugin
    tresult PLUGIN_API beginEdit(ParamID) override { begin++; return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID i, ParamValue v) override { edits[i] = v; queue.push_back({i, v}); return kResultOk; }
    tresult PLUGIN_API endEdit(ParamID) override { end++; return kResultOk; }
    tresult PLUGIN_API restartComponent(int32 f) override { (f == kParamTitlesChanged ? titles : restarts)++; flags |= f; return kResultOk; }
    tresult PLUGIN_API setDirty(TBool) override { dirty++; return kResultOk; }
    tresult PLUGIN_API requestOpenEditor(FIDString) override { return kResultOk; }
    tresult PLUGIN_API startGroupEdit() override { return kResultOk; }
    tresult PLUGIN_API finishGroupEdit() override { return kResultOk; }
    tresult PLUGIN_API queryInterface(const TUID iid, void** o) override { QUERY_INTERFACE(iid, o, FUnknown::iid, IComponentHandler) QUERY_INTERFACE(iid, o, IComponentHandler::iid, IComponentHandler) QUERY_INTERFACE(iid, o, IComponentHandler2::iid, IComponentHandler2) *o = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
};

struct Synth {      // three detuned saws per note, like the prototype's test sound
    struct V { int n; bool on; double e, ph[3], l[4]; }; std::vector<V> v; double sr; Rng r;
    explicit Synth(double s) : sr(s) {}
    void chord(const std::vector<int>& c) { for (auto& x : v) if (std::find(c.begin(), c.end(), x.n) == c.end()) x.on = false; for (int n : c) { bool h = false; for (auto& x : v) h |= x.n == n && x.on; if (!h) v.push_back({n, true, 0, {r(), r(), r()}, {}}); } }
    void run(float* L, float* R, int n) {
        std::fill(L, L + n, 0.f); std::fill(R, R + n, 0.f);
        for (auto& x : v) { const double f = mtof(x.n) / sr, inc[3] = {f, f * 1.0045, f * .9957}, c = 1 - std::exp(-TAU * clampd(mtof(x.n) * 3.6, 200, 7000) / sr), a = 1 - std::exp(-1 / (.12 * sr)), d = 1 - std::exp(-1 / (.55 * sr));
            for (int i = 0; i < n; i++) { x.e += ((x.on ? 1 : 0) - x.e) * (x.on ? a : d); double s[3]; for (int k = 0; k < 3; k++) { double& p = x.ph[k]; p += inc[k]; if (p >= 1) p -= 1; s[k] = 2 * p - 1; if (p < inc[k]) { const double t = p / inc[k]; s[k] -= t + t - t * t - 1; } else if (p > 1 - inc[k]) { const double t = (p - 1) / inc[k]; s[k] -= t * t + t + t + 1; } }
                const double l = (s[0] * .7 + s[1]) * x.e * .055, q = (s[0] * .7 + s[2]) * x.e * .055; x.l[0] += c * (l - x.l[0]); x.l[1] += c * (x.l[0] - x.l[1]); x.l[2] += c * (q - x.l[2]); x.l[3] += c * (x.l[2] - x.l[3]); L[i] += x.l[1]; R[i] += x.l[3]; } }
        v.erase(std::remove_if(v.begin(), v.end(), [](const V& x) { return !x.on && x.e < 1e-4; }), v.end());
    }
};
static const std::vector<std::vector<int>> PROG = {{48, 55, 60, 63, 67}, {44, 51, 56, 60, 67}, {41, 53, 56, 60, 63}, {43, 50, 55, 58, 65}};

struct Inst {
    IPtr<PlugProvider> prov; IPtr<IComponent> comp; IPtr<IEditController> ctl; FUnknownPtr<IAudioProcessor> proc{nullptr}; Handler h; double sr = 0; int64 at = 0; ProcessContext* ctx = nullptr; std::vector<std::pair<int64, double>> wheel; std::vector<std::pair<int, bool>> later;      // notes for the next buffer; the pitch wheel: sample, -1 to 1
    explicit Inst(VST3::Hosting::Module::Ptr m, bool fresh = false, bool factory = false) {      // fresh: with the synth. factory: with the macros of the first setup
        for (auto& c : m->getFactory().classInfos()) if (c.category() == kVstAudioEffectClass && c.subCategoriesString().find("Instrument") != std::string::npos) { prov = owned(new PlugProvider(m->getFactory(), c, true)); break; }
        prov->initialize(); comp = prov->getComponentPtr(); ctl = prov->getControllerPtr(); proc = FUnknownPtr<IAudioProcessor>(comp.get()); if (!factory) { MemoryStream s; comp->getState(&s); std::vector<char> b(s.getData(), s.getData() + s.getSize()); calm(b); MemoryStream t; t.write(b.data(), (int32)b.size(), nullptr); t.seek(0, IBStream::kIBSeekSet, nullptr); comp->setState(&t); }
        ctl->setComponentHandler(&h); if (!fresh) outside();
    }
    void outside() {      // rewrites the state of a fresh plugin: sound source External
        MemoryStream s; comp->getState(&s); std::vector<char> b(s.getData(), s.getData() + s.getSize()); const auto num = [&](size_t at) { int32 v; memcpy(&v, &b[at], 4); return v; }; size_t p = 12; const double zero = 0;
        for (int n = num(8); n--; p += 12) if (num(p) == (int32)idOf(mSound)) memcpy(&b[p + 4], &zero, 8);
        MemoryStream t; t.write(b.data(), (int32)b.size(), nullptr); t.seek(0, IBStream::kIBSeekSet, nullptr); if (comp->setState(&t) != kResultOk) { std::printf("cannot prepare the plugin\n"); std::exit(1); }
    }
    ~Inst() { stop(); ctl->setComponentHandler(nullptr); }
    void go(double rate, int maxb = 2048, int mode = kRealtime) { sr = rate; SpeakerArrangement a = SpeakerArr::kStereo; proc->setBusArrangements(&a, 1, &a, 1); ProcessSetup s{mode, kSample32, maxb, rate}; proc->setupProcessing(s); comp->activateBus(kAudio, kInput, 0, true); comp->activateBus(kAudio, kOutput, 0, true); comp->activateBus(kEvent, kInput, 0, true); comp->setActive(true); proc->setProcessing(true); at = 0; }
    void stop() { if (!sr) return; proc->setProcessing(false); comp->setActive(false); sr = 0; }
    struct N { int at, pitch; bool on; };
    void keys(const std::vector<uint8_t>& b) {      // MIDI as a keyboard sends it: notes and pedal, on the host's track
        int st = 0; for (size_t i = 0; i < b.size();) { if (b[i] & 128) { st = b[i++]; continue; } const int a = b[i], v = b[i + 1]; i += 2; if (st == 0x90 || st == 0x80) later.push_back({a, st == 0x90 && v > 0}); else if (st == 0xb0 && a == 64) h.queue.push_back({idOf(mSustain), v / 127.}); }
    }
    void run(float* L, float* R, int n, const std::vector<N>& notes = {}, const std::vector<std::pair<ParamID, double>>& ps = {}) {      // in place, as hosts often do
        float* ch[2] = {L, R}; AudioBusBuffers in, out; in.numChannels = out.numChannels = 2; in.silenceFlags = out.silenceFlags = 0; in.channelBuffers32 = out.channelBuffers32 = ch;
        EventList ev; std::vector<N> all = notes; for (auto& [n, on] : later) all.push_back({0, n, on}); later.clear(); for (auto& x : all) { Event e = {}; e.sampleOffset = x.at; e.type = x.on ? Event::kNoteOnEvent : Event::kNoteOffEvent; if (x.on) { e.noteOn.pitch = (int16)x.pitch; e.noteOn.velocity = .8f; e.noteOn.noteId = -1; } else { e.noteOff.pitch = (int16)x.pitch; e.noteOff.noteId = -1; } ev.addEvent(e); }
        ParameterChanges pc, po; for (auto& [id, v] : ps) { int32 i; if (auto* q = pc.addParameterData(id, i)) q->addPoint(0, v, i); }
        for (auto& [id, v] : h.queue) { int32 i; if (auto* q = pc.addParameterData(id, i)) q->addPoint(h.offset, v, i); } h.queue.clear();
        { int32 i; IParamValueQueue* q = nullptr; for (auto& [s, v] : wheel) if (s >= at && s < at + n) { if (!q) q = pc.addParameterData(idOf(mBend), i); q->addPoint((int32)(s - at), std::round((v + 1) / 2 * 16383) / 16383, i); } }
        ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = n; d.numInputs = d.numOutputs = 1; d.inputs = &in; d.outputs = &out; d.inputEvents = &ev; d.inputParameterChanges = &pc; d.outputParameterChanges = &po; d.processContext = ctx; proc->process(d); at += n;
    }
};
struct Take { std::vector<float> l, r; double cpu = 0, worst = 0; };
static double db(double x) { return 20 * std::log10(x + 1e-12); }
static double rms(const std::vector<float>& a, size_t f, size_t t) { double e = 0; for (size_t i = f; i < t; i++) e += a[i] * a[i]; return std::sqrt(e / (t - f)); }
static double apart(const std::vector<float>& a, const std::vector<float>& b) { if (a.size() != b.size() || a.empty()) return 9; double e = 0; for (size_t i = 0; i < a.size(); i++) { const double d = std::fabs(a[i] - b[i]); if (!(d <= e)) e = std::isfinite(d) ? d : 9; } return e; }      // the largest difference
constexpr double SAME = 1e-6;      // 120 dB down. Whole vectors and single samples are rounded differently on some processors
static bool finite(const Take& t) { for (auto* v : {&t.l, &t.r}) for (float x : *v) if (!std::isfinite(x) || std::fabs(x) > 1.01f) return false; return true; }

// Plays the test chords, 5 s each, with MIDI if asked.
static Take play(Inst& p, double secs, const std::vector<int>& sizes, bool midi, std::function<void(double)> each = {}) {
    Synth syn(p.sr); Take t; const int64 total = (int64)(secs * p.sr); std::vector<float> L(4096), R(4096); int step = -1; size_t bs = 0; std::vector<int> cur; int64 pos = 0;
    while (pos < total) {
        const int n = (int)std::min<int64>(sizes[bs++ % sizes.size()], total - pos); std::vector<Inst::N> ev; const int s = (int)(pos / p.sr / 5);
        if (s != step) { step = s; const auto next = pos / p.sr < secs - 5 ? PROG[s % 4] : std::vector<int>{}; if (midi) { for (int k : cur) ev.push_back({0, k, false}); for (int k : next) ev.push_back({0, k, true}); } cur = next; syn.chord(cur); }
        syn.run(L.data(), R.data(), n); const auto a = std::chrono::steady_clock::now(); p.run(L.data(), R.data(), n, ev); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        t.cpu += ms; t.worst = std::max(t.worst, ms); t.l.insert(t.l.end(), L.begin(), L.begin() + n); t.r.insert(t.r.end(), R.begin(), R.begin() + n); pos += n; if (each) each(pos / p.sr);
    }
    t.cpu = t.cpu / (secs * 1000) * 100; return t;
}
static void setP(Inst& p, int ix, double plain) { const double v = toNorm(def(ix), plain); p.ctl->setParamNormalized(idOf(ix), v); p.h.queue.push_back({idOf(ix), v}); }
static bool own(int i) { return i != mSustain && i != mBend && !isPlace(i); }      // not played by the host, and not following from others
static int P(const char* k, int player) { for (int i = player < 0 ? 0 : NM + player * NQ;; i++) if (std::string(def(i).key) == k) return i; }

static int render(VST3::Hosting::Module::Ptr m, int part) {
    if (part == 1) { Inst p(m);
      CHECK(p.ctl->getParameterCount() == NLIST, "%d parameters for the host", p.ctl->getParameterCount());
      bool ok = true; std::string bad; for (int i = 0; i < NPAR; i++) for (double n = 0; n <= 1; n += .05) { String128 s = {}; p.ctl->getParamStringByValue(idOf(i), n, s); ParamValue b = -1; if (p.ctl->getParamValueByString(idOf(i), s, b) != kResultOk) { ok = false; bad = def(i).key; continue; } String128 s2 = {}; p.ctl->getParamStringByValue(idOf(i), b, s2); if (std::char_traits<char16>::compare(s, s2, 20) && std::fabs(b - n) > .03) { ok = false; bad = def(i).key; } }
      CHECK(ok, "typed values read back as shown %s", bad.c_str());
      FUnknownPtr<IMidiMapping> mm(p.ctl); ParamID id = 0; CHECK(mm && mm->getMidiControllerAssignment(0, 3, kCtrlSustainOnOff, id) == kResultOk && id == idOf(mSustain), "sustain pedal mapped"); CHECK(mm->getMidiControllerAssignment(0, 0, kPitchBend, id) == kResultOk && id == idOf(mBend), "pitch wheel mapped"); CHECK(mm->getMidiControllerAssignment(0, 0, kCtrlModWheel, id) == kResultOk && id == idOf(mWheel), "modulation wheel mapped"); }
    if (part == 2) {
    std::map<double, Take> rates;
    for (double sr : {44100., 48000., 96000., 192000.}) { Inst p(m); p.go(sr); Take t = play(p, 24, {512}, true); CHECK(finite(t) && t.cpu < 60, "%6.0f Hz: level %.1f dB, cpu %.1f%% of a core, slowest 512-sample call %.2f ms of %.2f", sr, db(rms(t.l, t.l.size() / 4, t.l.size() / 2)), t.cpu, t.worst, 512 / sr * 1000); rates[sr] = t; }
    { const auto lev = [&](double sr) { auto& l = rates[sr].l; return db(rms(l, l.size() / 4, l.size() * 3 / 4)); }; CHECK(std::fabs(lev(44100) - lev(48000)) < 1.5 && std::fabs(lev(96000) - lev(48000)) < 1.5 && std::fabs(lev(192000) - lev(48000)) < 1.5, "same loudness at every sample rate"); }
    }
    if (part == 3) {
    { Inst a(m), b(m); a.go(48000); b.go(48000); Take x = play(a, 12, {512}, false), y = play(b, 12, {512}, false); CHECK(x.l == y.l, "two renders are identical"); }
    { std::vector<float> in[2]; Synth s(48000); for (int c = 0; c < 3; c++) { std::vector<float> l(48000 * 4), r(48000 * 4); s.chord(PROG[c]); s.run(l.data(), r.data(), (int)l.size()); in[0].insert(in[0].end(), l.begin(), l.end()); in[1].insert(in[1].end(), r.begin(), r.end()); }
      std::vector<float> o[2]; int k = 0; for (std::vector<int> sizes : {std::vector<int>{512}, std::vector<int>{1, 37, 512, 64, 2000, 129}}) { Inst p(m); p.go(48000); auto L = in[0], R = in[1]; size_t at = 0; for (int i = 0; at < L.size(); i++) { const int n = (int)std::min<size_t>(sizes[i % sizes.size()], L.size() - at); p.run(&L[at], &R[at], n); at += n; } o[k++] = L; }
      CHECK(apart(o[0], o[1]) < SAME, "same sound whatever the buffer size (%.0e apart)", apart(o[0], o[1])); }
    }
    if (part == 1) {
    { Inst p(m); p.go(48000); setP(p, mBypass, 1); std::vector<float> L(48000 * 3), R, in; Synth s(48000); s.chord(PROG[0]); R = L; s.run(L.data(), R.data(), (int)L.size()); in = L; for (size_t i = 0; i < L.size(); i += 480) p.run(&L[i], &R[i], 480); const int lat = (int)p.proc->getLatencySamples(); double w = 0; for (size_t i = 96000; i < L.size(); i++) w = std::max(w, (double)std::fabs(L[i] - in[i - lat])); CHECK(w < 1e-4, "bypass returns the input, %d samples later as reported (largest error %.1e)", lat, w); }
    { Inst a(m); a.go(48000); for (int i = 0; i < NPAR; i++) if (own(i)) setP(a, i, toPlain(def(i), std::fmod(i * .371, 1.))); std::vector<float> z(512), z2(512); a.run(z.data(), z2.data(), 512); MemoryStream s; CHECK(a.comp->getState(&s) == kResultOk, "state saved, %d bytes", (int)s.getSize());
      Inst b(m); s.seek(0, IBStream::kIBSeekSet, nullptr); CHECK(b.comp->setState(&s) == kResultOk, "state loaded"); double w = 0; for (int i = 0; i < NPAR; i++) if (own(i)) w = std::max(w, std::fabs(a.ctl->getParamNormalized(idOf(i)) - b.ctl->getParamNormalized(idOf(i)))); CHECK(w < 1e-9, "every parameter restored (largest error %.1e)", w);
      MemoryStream s2; b.comp->getState(&s2); CHECK(s.getSize() == s2.getSize() && !memcmp(s.getData(), s2.getData(), s.getSize()), "saving again gives the same file");
      { MemoryStream v1; int64 at = 0; s.seek(0, IBStream::kIBSeekSet, nullptr); std::vector<char> raw(s.getData(), s.getData() + s.getSize()); const int32 one = 1; memcpy(&raw[4], &one, 4); double orig = 1; for (int i = 0; i < NPAR; i++) if (i == mMix) memcpy(&raw[12 + i * 12 + 4], &orig, 8); v1.write(raw.data(), (int32)raw.size(), nullptr); v1.seek(0, IBStream::kIBSeekSet, &at); Inst c(m); c.comp->setState(&v1); CHECK(std::fabs(c.ctl->getParamNormalized(idOf(mMix)) - .5) < 1e-9, "projects from version 0.1 keep their mix"); }
      char junk[64] = "not a state"; MemoryStream j(junk, 64), cut(s.getData(), 900); CHECK(b.comp->setState(&j) != kResultOk && b.comp->setState(&cut) != kResultOk && std::fabs(b.ctl->getParamNormalized(idOf(3)) - a.ctl->getParamNormalized(idOf(3))) < 1e-9, "damaged states are refused and change nothing"); }
    }
    if (part == 4) {
    { Inst p(m); p.go(48000); setP(p, mMix, 0); std::vector<float> L(48000 * 3), R, in; Synth s(48000); s.chord(PROG[0]); R = L; s.run(L.data(), R.data(), (int)L.size()); in = L; for (size_t i = 0; i < L.size(); i += 480) p.run(&L[i], &R[i], 480); const int lat = (int)p.proc->getLatencySamples(); double w = 0; for (size_t i = 96000; i < L.size(); i++) w = std::max(w, (double)std::fabs(L[i] - in[i - lat])); CHECK(w < 1e-4, "Dry/Wet at 0%% is exactly the input (largest error %.1e)", w); }
    { Inst p(m); p.go(48000); play(p, 10, {512}, true); std::vector<float> L(512), R(512); double lv = 0; for (int i = 0; i < 48000 * 60 / 512; i++) { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); p.run(L.data(), R.data(), 512); lv = *std::max_element(L.begin(), L.end()); } const auto a = std::chrono::steady_clock::now(); for (int i = 0; i < 900; i++) { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); p.run(L.data(), R.data(), 512); } CHECK(lv < 1e-5, "rings out to silence (%.0f dB after a minute), then uses %.2f%% cpu", db(lv), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 96); }
    }
    return fails;
}

// How well does the live listener hear the test chords?
static void listen() {
    for (double sr : {44100., 48000., 96000.}) {
        Listener ear; ear.prepare(sr); Synth s(sr); int right = 0, extra = 0, truth = 0, changes = 0; double ms = 0, slow = 0; std::string log; std::vector<float> L(256), R(256);
        for (int c = 0; c < 8; c++) { s.chord(PROG[c % 4]); double first = -1; for (int i = 0; i < 5 * sr / 256; i++) { s.run(L.data(), R.data(), 256); const auto a = std::chrono::steady_clock::now(); if (ear.push(L.data(), R.data(), 256)) { changes++; first = first < 0 ? i * 256 / sr : first; } const double t = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); ms = std::max(ms, t); }
            slow = std::max(slow, first); for (int n : PROG[c % 4]) { truth++; right += ear.chord.has(n); } for (int i = 0; i < ear.chord.n; i++) extra += std::find(PROG[c % 4].begin(), PROG[c % 4].end(), ear.chord.v[i]) == PROG[c % 4].end(); }
        CHECK(right >= truth * .8 && extra <= truth * .15, "listening at %.0f Hz: %d of %d notes right, %d wrong, first change after at most %.2f s, %d changes for 8 chords, slowest call %.2f ms", sr, right, truth, extra, slow, changes, ms);
    }
}

#include "host_auto.inc"
#include "host_wander.inc"
#include "host_source.inc"
#include "../src/mod.h"
#include "host_bend.inc"
#include "host_mod.inc"
#include "host_presets.inc"
#ifdef __OBJC__      // everything with a window
int ui(VST3::Hosting::Module::Ptr m, NSString* prefix);
static int panelOf(Inst& p);
#include "host_ui.inc"
static bool seen(NSWindow* w) {      // the plugin tells its page nothing while nobody can see it
    const auto now = [&] { return (w.occlusionState & NSWindowOcclusionStateVisible) != 0; }; for (int i = 0; i < 100 && !now(); i++) spin(.05);
    if (!now()) std::printf("The window is covered or the display is off. Run this again with the test window visible.\n"); return now();
}
#include "host_speed.inc"
#include "host_live.inc"
#include "host_xl3.inc"
#include "host_sourcewindow.inc"
#include "host_modwindow.inc"
#include "host_led.inc"
static int withWindow(const std::string& what, VST3::Hosting::Module::Ptr m, const char* out) {      // -1: it is not one of these
    @autoreleasepool {
        if (what == "ui") return ui(m, @(out));
        if (what == "xl3") return xl3Test(m);
        if (what == "unit") return unitTest(m);
        if (what == "pictures") return pictures(m, @(out));
        if (what == "sourcewindow") return sourceWindow(m, @(out));
        if (what == "ledwindow") return ledWindow(m, !std::strcmp(out, "live"));
        if (what == "modwindow") return modWindow(m, @(out));
        if (what == "resize") return resize(m, @(out));
        if (what == "latch") return latchTest(m);
        if (what == "speed") return speedTest(m);
        return -1;
    }
}
#endif

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    if (argc > 3 && !std::strcmp(argv[3], "live")) setenv("FO_LIVE", "1", 1);
    const std::string what = argv[1]; const char* more = argc > 3 ? argv[3] : "";
#ifdef __OBJC__
    if (what != "unit") setenv("FO_TEST", what == "pictures" ? "1" : "xl3", 1);      // links do not open the browser, and a pretend Launch Control instead of real MIDI ports. Not in the pictures
#endif
    std::string err; auto m = VST3::Hosting::Module::create(argv[2], err); if (!m) { std::printf("cannot load: %s\n", err.c_str()); return 1; }
    PluginContextFactory::instance().setPluginContext(owned(new HostApplication()));
#ifdef __OBJC__
    if (const int r = withWindow(what, m, more); r >= 0) return r;
#endif
    if (what == "automation") return automationTest(m);
    if (what == "wander") return wanderTest(m);
    if (what == "old") return oldTest(m, more);
    if (what == "source") return sourceTest(m);
    if (what == "mod") return modTest(m);
    if (what == "bend") return bendTest(m);
    if (what == "presets") return presetTest(m, more, argc > 4 ? std::atoi(argv[4]) : -1);
    if (what != "render") { std::printf("no such test here: %s\n", what.c_str()); return 2; }
    const int part = std::atoi(more); if (part == 5) listen(); else render(m, part); std::printf("%d failed\n", fails); return fails;
}
