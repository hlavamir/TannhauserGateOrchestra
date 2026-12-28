#include "plugin.h"
#include "midi.h"
#include "view.h"
#include <dispatch/dispatch.h>
#include <pthread.h>
#include "base/source/fstreamer.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "public.sdk/source/main/pluginfactory.h"
#if defined(__SSE__)
#include <immintrin.h>
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace fo {

namespace {
struct FlushDenormals {                  // tiny numbers in the ringing tails would otherwise cost a lot of CPU
#if defined(__aarch64__)
    uint64_t old; FlushDenormals() { __asm__ volatile("mrs %0, fpcr" : "=r"(old)); uint64_t n = old | (1ull << 24); __asm__ volatile("msr fpcr, %0" : : "r"(n)); } ~FlushDenormals() { __asm__ volatile("msr fpcr, %0" : : "r"(old)); }
#elif defined(__SSE__)
    unsigned old; FlushDenormals() : old(_mm_getcsr()) { _mm_setcsr(old | 0x8040); } ~FlushDenormals() { _mm_setcsr(old); }
#endif
};

class Param : public Parameter {         // a row of the table in params.h
  public:
    Param(int ix, UnitID unit) : d(def(ix)) {
        const int p = playerOf(ix); const std::string t = p < 0 ? d.title : std::to_string(p + 1) + " " + d.title;
        UString(info.title, 128).fromAscii(t.c_str()); UString(info.shortTitle, 128).fromAscii(d.title); info.units[0] = 0;
        info.id = idOf(ix); info.unitId = unit; info.stepCount = d.kind == kLin || d.kind == kLog ? 0 : (int32)(d.hi - d.lo);
        info.flags = (ix == mFilm ? ParameterInfo::kIsHidden : ParameterInfo::kCanAutomate) | (ix == mBypass      // the film look became fixed; its place in saved projects stays
             ? ParameterInfo::kIsBypass : 0) | (d.kind == kChoice ? ParameterInfo::kIsList : 0);
        info.defaultNormalizedValue = valueNormalized = toNorm(d, factory(ix));
    }
    void toString(ParamValue n, String128 s) const SMTG_OVERRIDE { UString(s, 128).fromAscii(text(d, fo::toPlain(d, n)).c_str()); }
    bool fromString(const TChar* s, ParamValue& n) const SMTG_OVERRIDE {
        char a[128]; UString(const_cast<TChar*>(s), 128).toAscii(a, 128); const std::string in = a;
        if (d.kind == kChoice || d.kind == kSwitch || d.unit == uNote) {
            for (double v = d.lo; v <= d.hi; v++) if (text(d, v) == in) { n = toNorm(d, v); return true; }
            return false;
        }
        if (in == "Off") { n = 0; return true; }
        if (in == "Centre" || in == "As set" || in == "Original") { n = toNorm(d, 0); return true; }
        const char* c = a; const bool left = *c == 'L', side = left || *c == 'R'; if (side) c++;
        char* e; double v = std::strtod(c, &e); if (e == c) return false; while (*e == ' ') e++;
        if (d.unit == uPct || d.unit == uBi || d.unit == uPan) v /= 100;
        if (left) v = -v;
        if (d.unit == uHz && *e == 'k') v *= 1000;
        if ((d.unit == uSec || d.unit == uGlide) && *e == 'm') v /= 1000;
        if (d.unit == uRate && *e == 's' && v > 0) v = 1 / v;
        n = toNorm(d, v); return true;
    }
    ParamValue toPlain(ParamValue n) const SMTG_OVERRIDE { return fo::toPlain(d, n); }
    ParamValue toNormalized(ParamValue v) const SMTG_OVERRIDE { return toNorm(d, v); }
  private:
    const Def& d;
};
constexpr int32 MAGIC = 0x31524f46, VERSION = 2;      // "FOR1"
}  // namespace

Plugin::Plugin() {
    for (int i = 0; i < NPAR; i++) pv[i] = factory(i);
    for (auto& t : telemetry) t = 0;
    for (int i = 0; i < 2; i++) latch[i] = current[i] = 0;
    for (auto& k : keyBuf) k = 0;
    std::memset(down, 0, sizeof down); std::memset(pedal, 0, sizeof pedal); std::memset(caught, 0, sizeof caught); std::fill(gone, gone + 128, 0.);
}

Plugin::~Plugin() { delete incoming.exchange(nullptr); delete outgoing.exchange(nullptr); delete playing; delete next; }

tresult PLUGIN_API Plugin::initialize(FUnknown* context) {
    const tresult r = SingleComponentEffect::initialize(context); if (r != kResultOk) return r;
    addAudioInput(STR16("Sound"), SpeakerArr::kStereo, kAux, 0); addAudioOutput(STR16("Output"), SpeakerArr::kStereo); addEventInput(STR16("Notes"), 16);
    processContextRequirements.needTempo().needTransportState().needProjectTimeMusic().needTimeSignature();
    addUnit(new Vst::Unit(STR16("Orchestra"), kRootUnitId, kNoParentUnitId));
    for (int p = 1; p <= NP; p++) { String128 n; UString(n, 128).fromAscii(("Player " + std::to_string(p)).c_str()); addUnit(new Vst::Unit(n, p, kRootUnitId)); }
    for (int i = 0; i < NPAR; i++) parameters.addParameter(new Param(i, i < NM ? kRootUnitId : playerOf(i) + 1));
    return kResultOk;
}

tresult PLUGIN_API Plugin::setBusArrangements(SpeakerArrangement* in, int32 nIn, SpeakerArrangement* out, int32 nOut) {
    return nOut == 1 && nIn >= 0 && nIn <= 1 && (nIn == 0 || in[0] == SpeakerArr::kStereo) && out[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API Plugin::setupProcessing(ProcessSetup& s) { return SingleComponentEffect::setupProcessing(s); }

static void onMain(Plugin* p, void (*f)(Plugin*)) {
    if (pthread_main_np()) { f(p); return; }
    struct Job { Plugin* p; void (*f)(Plugin*); }; ((IAudioProcessor*)p)->addRef();
    dispatch_async_f(dispatch_get_main_queue(), new Job{p, f}, [](void* v) { Job* j = (Job*)v; j->f(j->p); ((IAudioProcessor*)j->p)->release(); delete j; });
}
tresult PLUGIN_API Plugin::terminate() { midi::remove(this); return SingleComponentEffect::terminate(); }

tresult PLUGIN_API Plugin::setActive(TBool state) {
    if (state) {
        if (!eng) eng = std::make_unique<Orchestra>();
        eng->prepare(processSetup.sampleRate, 7); ear.prepare(processSetup.sampleRate); N = eng->N;       // same start every time, so exports repeat
        for (auto* b : {inL, inR, outL, outR}) std::fill(b, b + MAXBLOCK, 0.f);
        src.prepare(processSetup.sampleRate, 11); done = 0; wheel = bent = 0; bend0 = bend1 = 1; outside = pv[mSound].load() < .5; clicked[0] = clicked[1] = 0; clock = 0; std::fill(struck, struck + 128, INT64_MIN / 2); std::memset(striker, 0, sizeof striker);
        entered.n = 0; since = 9; fill = 0; seen = 0; shrink = silence = 0; want.n = 0; hushed = false; rolling = false; std::memset(down, 0, sizeof down); std::memset(pedal, 0, sizeof pedal); std::memset(caught, 0, sizeof caught);
    }
    if (state) { midiSeen = viaKeys = false; foot = false; midiAge = 0; keyR.store(keyW.load()); onMain(this, midi::add); } else onMain(this, midi::remove);
    ready = state; return SingleComponentEffect::setActive(state);
}

tresult PLUGIN_API Plugin::getMidiControllerAssignment(int32 bus, int16, CtrlNumber cc, ParamID& id) {
    if (bus != 0 || (cc != kCtrlSustainOnOff && cc != kPitchBend)) return kResultFalse;
    id = idOf(cc == kPitchBend ? mBend : mSustain); return kResultTrue;
}

// ---------------------------------------------------------------- audio
void Plugin::inside() { if (fill > done) src.render(inL + done, inR + done, fill - done, sst, done); done = fill; }
void Plugin::play(int n, double vel, int at) { eng->glide(n, src.on(n, vel, sst), sst.glide, at); eng->press(n); }
// The wheel arrives in steps. The pitch follows within a few milliseconds, block by block, whatever the host's buffers look like.
void Plugin::nextBend() {
    const double to = wheel * range; bent = std::fabs(to - bent) < 1e-4 ? to : bent + (to - bent) * .35;
    bend0 = bend1; bend1 = bent == 0 ? 1 : std::pow(2., bent / 12); src.bend(bend0, bend1, N);
}

void Plugin::event(const Event& e) {
    if (e.type == Event::kNoteOnEvent) note(e.noteOn.channel & 15, e.noteOn.pitch, e.noteOn.velocity > 0, e.noteOn.velocity);
    else if (e.type == Event::kNoteOffEvent) note(e.noteOff.channel & 15, e.noteOff.pitch, false, 0);
}

void Plugin::note(int ch, int pitch, bool on, double vel) {
    if (pitch < 0 || pitch > 127) return;
    inside();
    if (on) {      // the same key may arrive twice, through the host and directly: play it once
        const int8_t way = ch == KEYS; const int64_t now = clock + fill; const bool twin = striker[pitch] != way && now - struck[pitch] < .06 * processSetup.sampleRate;
        if (!twin) { play(pitch, vel, fill); struck[pitch] = now; striker[pitch] = way; }
    }
    if (on) { hushed = false; for (int n = 0; n < 128; n++) if (caught[n] && !held(n)) caught[n] = false; caught[pitch] = true; gone[pitch] = 0; if (keep) latch[0] = latch[1] = 0; }      // a new key replaces what was only latched
    bool& d = down[ch][pitch]; if (d && !on && (sustain || foot)) pedal[pitch] = true;
    d = on; if (on) pedal[pitch] = false;
    if (!on) src.release([this](int n) { return sounding(n); });
    midiAge = 0; if (on) { midiSeen.store(true, std::memory_order_relaxed); viaKeys.store(ch == KEYS, std::memory_order_relaxed); }
}

// Notes and pedal from the keyboard that is connected directly.
void Plugin::keys() {
    uint32_t r = keyR.load(std::memory_order_relaxed); const uint32_t w = keyW.load(std::memory_order_acquire);
    for (; r != w; r++) {
        const uint32_t m = keyBuf[r & 255].load(std::memory_order_relaxed); const int st = m >> 16 & 0xf0, a = m >> 8 & 127, b = m & 127;
        if (st == 0x90 || st == 0x80) note(KEYS, a, st == 0x90 && b > 0, b / 127.);
        else if (st == 0xe0) turnWheel(((b << 7 | a) - 8192) / 8192.);
        else if (a == 64) { foot = b >= 64; letGo(); }
        else if (a == 120 || a == 123) { std::memset(down[KEYS], 0, sizeof down[KEYS]); foot = false; letGo(); std::memset(caught, 0, sizeof caught); }
    }
    keyR.store(r, std::memory_order_release);
}
void Plugin::keyIn(uint8_t s, uint8_t a, uint8_t b) {
    const int k = s & 0xf0; if ((s & 15) == 9 || (k != 0x80 && k != 0x90 && k != 0xb0 && k != 0xe0) || (k == 0xb0 && a != 64 && a != 120 && a != 123)) return;      // channel 10 is drum pads
    const uint32_t w = keyW.load(std::memory_order_relaxed); if (w - keyR.load(std::memory_order_acquire) >= 256) return;
    keyBuf[w & 255].store((uint32_t)s << 16 | (uint32_t)a << 8 | b, std::memory_order_relaxed); keyW.store(w + 1, std::memory_order_release);
}

// Work out which chord the players should follow right now.
void Plugin::follow() {
    NoteList c; const uint64_t l0 = latch[0].load(std::memory_order_relaxed), l1 = latch[1].load(std::memory_order_relaxed);
    const bool midi = sst.sound != kExternal || source == kMidi || (source == kAuto && midiSeen.load(std::memory_order_relaxed));
    eng->bend(midi || (l0 | l1) ? bend0 : 1, midi || (l0 | l1) ? bend1 : 1);      // listening hears the bent notes already
    // Latch. Letting go of everything keeps the chord. A key let go while others stay down is a change
    // of chord, so that note leaves after a moment; fingers lifted together never take that long.
    bool any = false; for (int n = 0; n < 128 && !any; n++) any = held(n);
    for (int n = 0; n < 128; n++) { if (held(n)) { caught[n] = true; gone[n] = 0; } else if (caught[n] && (!keep || (any && (gone[n] += N / processSetup.sampleRate) > .2))) caught[n] = false; }
    bool only = !any; if (only) { only = false; for (int n = 0; n < 128 && !only; n++) only = caught[n]; } linger.store(only && midi && !(l0 | l1), std::memory_order_relaxed);
    if (l0 | l1) { for (int n = 0; n < 128; n++) if ((n < 64 ? l0 >> n : l1 >> (n - 64)) & 1) c.v[c.n++] = n; }
    else if (midi) { for (int n = 0; n < 128; n++) if (caught[n]) c.v[c.n++] = n; }
    else c = ear.chord;
    if (keep && eng->inEnv < 3e-4) hushed = true;
    if (midi && !any && source == kAuto && sst.sound == kExternal) {                          // MIDI has gone away but sound still comes in: listen again. A latched chord first waits for its own sound to end
        if (eng->inEnv > (keep ? 1e-3 : 1e-6) && (!keep || hushed) && (midiAge += N / processSetup.sampleRate) > 8) midiSeen.store(false, std::memory_order_relaxed);
    }
    // Fingers never leave the keys at the same instant. Wait a moment before following
    // a chord that only got smaller, or the players would jump to the last finger.
    bool smaller = c.n && c.n < eng->notes.n; for (int i = 0; i < c.n && smaller; i++) smaller = eng->notes.has(c.v[i]);
    if (smaller && !(midi && keep)) {
        if (!(c == want)) { want = c; shrink = 0; }
        if ((shrink += N / processSetup.sampleRate) < .09) return;
    }
    // Listening corrects itself note by note. Only a really different chord is a new entrance.
    bool restart = !smaller; since += N / processSetup.sampleRate;
    if (!midi && !(l0 | l1) && restart && eng->notes.n) {
        int both = 0; for (int i = 0; i < c.n; i++) both += entered.has(c.v[i]);
        restart = since > .8 && both * 2 < c.n + entered.n - both;
    }
    if (c.n && restart && !(c == eng->notes)) { entered = c; since = 0; }
    eng->chord(c, st, restart, midi || (l0 | l1) ? 0 : .25);      // listening hears a change about a quarter of a second late
}

void Plugin::refresh() {
    const uint32_t v = pver.load(std::memory_order_acquire);
    if (v != seen) {
        inside(); seen = v; toSettings([&](int i) { return pv[i].load(std::memory_order_relaxed); }, st);
        source = (int)pv[mSource].load(std::memory_order_relaxed); const bool s = pv[mSustain].load(std::memory_order_relaxed) > .5;
        if (sustain && !s) { sustain = false; letGo(); }
        sustain = s; keep = pv[mLatch].load(std::memory_order_relaxed) > .5;
        toSource([&](int i) { return pv[i].load(std::memory_order_relaxed); }, sst); src.only(sst.sound); range = pv[mBendRange].load(std::memory_order_relaxed);
    }
    // recordings change hands
    if (!next) next = incoming.exchange(nullptr, std::memory_order_acquire);
    if (next && !outgoing.load(std::memory_order_acquire) && src.swap(next)) { outgoing.store(playing, std::memory_order_release); playing = next; next = nullptr; }
}

void Plugin::block() {
    refresh();
    if (let.exchange(false)) unlatch();
    // keys clicked in the window play too, and replace a chord that is only latched
    if (sst.sound != kExternal && ((latch[0].load(std::memory_order_relaxed) & ~clicked[0]) || (latch[1].load(std::memory_order_relaxed) & ~clicked[1]))) unlatch();
    for (int k = 0; k < 2; k++) { const uint64_t c = latch[k].load(std::memory_order_relaxed), fresh = c & ~clicked[k]; clicked[k] = c; if (fresh) for (int n = 0; n < 64; n++) if (fresh >> n & 1) play(k * 64 + n, .75, N); }
    src.release([this](int n) { return sounding(n); });
    if (sst.sound != kExternal) ; else if (source == kListen || (source == kAuto && !midiSeen.load(std::memory_order_relaxed))) ear.push(inL, inR, N);
    follow();
    float in = 0; for (int i = 0; i < N; i++) in = std::max({in, std::fabs(inL[i]), std::fabs(inR[i])});
    silence = in > 1e-6f || eng->peak > 1e-6 ? 0 : silence + N / processSetup.sampleRate;
    if (silence > 8) { std::fill(outL, outL + N, 0.f); std::fill(outR, outR + N, 0.f); }                  // tapes and room have run empty: rest
    else eng->process(inL, inR, outL, outR, st);
    const auto put = [&](int i, double x) { telemetry[i].store((float)x, std::memory_order_relaxed); };
    for (int i = 0; i < NP; i++) {
        const Player& p = eng->p[i]; int k = i * TELE; put(k++, p.level); put(k++, p.pan); put(k++, p.lp); put(k++, p.hp); put(k++, p.w); put(k++, p.dist);
        for (int b = 0; b < NB; b++) put(k + b, p.E[b] * std::pow(10., p.db[b] / 10)), put(k + NB + b, p.db[b]);
    }
    level.store((float)eng->inEnv, std::memory_order_relaxed);
    uint64_t c[2] = {}; for (int i = 0; i < eng->notes.n; i++) c[eng->notes.v[i] / 64] |= 1ull << (eng->notes.v[i] % 64);
    current[0].store(c[0], std::memory_order_relaxed); current[1].store(c[1], std::memory_order_relaxed);
}

tresult PLUGIN_API Plugin::process(ProcessData& d) {
    IParamValueQueue* wq = nullptr; int32 wn = 0, wk = 0;      // the pitch wheel's movements, on their exact samples
    if (auto* pc = d.inputParameterChanges) for (int32 i = 0, n = pc->getParameterCount(); i < n; i++) {
        auto* q = pc->getParameterData(i); if (!q) continue;
        const int ix = ixOf(q->getParameterId()); int32 at; ParamValue v; const int32 c = q->getPointCount();
        if (ix == mBend) { wq = q; wn = c; }
        if (ix >= 0 && c > 0 && q->getPoint(c - 1, at, v) == kResultTrue) put(ix, toPlain(def(ix), v));
    }
    const auto turned = [&](int32 until) { for (; wk < wn; wk++) { int32 at; ParamValue v; if (wq->getPoint(wk, at, v) != kResultTrue) continue; if (at > until) return; turnWheel(clampd(v * 2 - 1, -1, 1)); } };
    if (d.numSamples <= 0) turned(INT32_MAX);
    if (d.numSamples <= 0 || d.numOutputs < 1 || !d.outputs[0].channelBuffers32) return kResultOk;
    float* oL = d.outputs[0].channelBuffers32[0]; float* oR = d.outputs[0].numChannels > 1 ? d.outputs[0].channelBuffers32[1] : nullptr; if (!oL) return kResultOk;
    d.outputs[0].silenceFlags = 0;
    if (!ready || !eng) { std::fill(oL, oL + d.numSamples, 0.f); if (oR) std::fill(oR, oR + d.numSamples, 0.f); return kResultOk; }
    FlushDenormals guard; refresh(); keys();
    // Song position of the first sample of this buffer. While the transport stands still the engine counts on by itself.
    double at = 0, per = 0; bool runs = false; const bool roll = d.processContext && d.processContext->state & ProcessContext::kPlaying;
    if (rolling && !roll && sst.sound != kExternal) { inside(); unlatch(); }      // stopping the song must also stop a latched chord
    rolling = roll;
    if (const ProcessContext* c = d.processContext) {
        if (c->state & ProcessContext::kTempoValid && c->tempo >= 1 && c->tempo < 2000) eng->bpm = c->tempo;
        if (c->state & ProcessContext::kTimeSigValid && c->timeSigNumerator > 0 && c->timeSigDenominator > 0) eng->bar = 4. * c->timeSigNumerator / c->timeSigDenominator;
        runs = c->state & ProcessContext::kPlaying && c->state & ProcessContext::kProjectTimeMusicValid && std::isfinite(c->projectTimeMusic); at = c->projectTimeMusic; per = eng->bpm / 60 / processSetup.sampleRate;
    }
    const bool has = d.numInputs > 0 && d.inputs[0].numChannels > 0 && d.inputs[0].channelBuffers32 && d.inputs[0].channelBuffers32[0];
    const uint64 quiet = has ? d.inputs[0].silenceFlags : 3; const int ch = has ? d.inputs[0].numChannels : 0;
    const float* iL = has && !(quiet & 1) ? d.inputs[0].channelBuffers32[0] : nullptr;
    const float* iR = ch > 1 && !(quiet & 2) ? d.inputs[0].channelBuffers32[1] : ch == 1 ? iL : nullptr;
    int32 ne = d.inputEvents ? d.inputEvents->getEventCount() : 0, e = 0; Event ev; bool got = false;
    for (int32 i = 0; i < d.numSamples; i++) {
        while (e < ne) {                                            // notes take effect in the block they fall into
            if (!got && d.inputEvents->getEvent(e, ev) != kResultOk) { e++; continue; }
            got = true; if (ev.sampleOffset > i) break;
            event(ev); e++; got = false;
        }
        if (wk < wn) turned(i);
        float l = iL ? iL[i] : 0, r = iR ? iR[i] : 0; if (!std::isfinite(l)) l = 0; if (!std::isfinite(r)) r = 0;      // the buffers may be shared: read before writing
        outside += ((sst.sound == kExternal ? 1 : 0) - outside) * .003; const float x = (float)(outside > .9999 ? 1 : outside < 1e-4 ? 0 : outside);
        inL[fill] = l * x; inR[fill] = r * x; oL[i] = outL[fill]; if (oR) oR[i] = outR[fill];
        if (++fill == N) { inside(); fill = done = 0; clock += N; if (runs) eng->beat = at + i * per; block(); nextBend(); }      // the last sample: the first may still lie before a jump of the song
    }
    for (; e < ne; e++) if (got || d.inputEvents->getEvent(e, ev) == kResultOk) { got = false; event(ev); }
    turned(INT32_MAX);
    return kResultOk;
}

// ---------------------------------------------------------------- state: parameter id and plain value, so later versions can add or widen parameters
static void writeText(IBStreamer& w, const std::string& t) { w.writeInt32((int32)t.size()); for (char c : t) w.writeInt8(c); }
static bool readText(IBStreamer& r, std::string& t, int32 most) { int32 n = 0; t.clear(); if (!r.readInt32(n) || n < 0 || n >= most) return false; for (int32 i = 0; i < n; i++) { int8 b = 0; if (!r.readInt8(b)) return false; t += (char)b; } return true; }
static double within(const Def& d, double v) { return d.kind == kLin || d.kind == kLog ? clampd(v, d.lo, d.hi) : std::round(clampd(v, d.lo, d.hi)); }

tresult PLUGIN_API Plugin::getState(IBStream* s) {
    if (!s) return kInvalidArgument;
    IBStreamer w(s, kLittleEndian); const std::string n = setupName(); const auto h = heldKeys();
    if (!w.writeInt32(MAGIC) || !w.writeInt32(VERSION) || !w.writeInt32(NPAR)) return kResultFalse;
    for (int i = 0; i < NPAR; i++) if (!w.writeInt32((int32)idOf(i)) || !w.writeDouble(i == mSustain || i == mBend ? 0 : pv[i].load())) return kResultFalse;
    w.writeInt32((int32)n.size()); for (char c : n) w.writeInt8(c);
    w.writeInt32((int32)h.size()); for (int k : h) w.writeInt32(k);
    w.writeInt32(uiW); w.writeInt32(uiH);
    const std::string k = keyboard(); w.writeInt32((int32)k.size()); for (char c : k) w.writeInt8(c);
    w.writeInt32(wantPanel); const std::string f = recording().path; writeText(w, f);
    Stored q; { std::lock_guard<std::mutex> l(nameLock); q = kept; }
    w.writeInt32(q.any ? NPAR : 0); if (q.any) { for (int i = 0; i < NPAR; i++) w.writeInt32((int32)idOf(i)), w.writeDouble(q.v[i]); writeText(w, q.name); writeText(w, q.path); }
    return kResultOk;
}

tresult PLUGIN_API Plugin::setState(IBStream* s) {
    if (!s) return kInvalidArgument;
    IBStreamer r(s, kLittleEndian); int32 magic = 0, ver = 0, n = 0;
    if (!r.readInt32(magic) || magic != MAGIC || !r.readInt32(ver) || !r.readInt32(n) || n < 0 || n > 4096) return kResultFalse;
    std::vector<std::pair<int, double>> in; for (int32 i = 0; i < n; i++) { int32 id; double v; if (!r.readInt32(id) || !r.readDouble(v)) return kResultFalse; const int ix = ixOf((uint32)id); if (ver < 2 && ix == mMix && v >= 0) v = std::atan2(1., v) * 2 / PI;      // version 1 had "Original", which added dry sound to a full wet one
        if (ix >= 0) in.push_back({ix, v}); }
    for (int i = 0; i < NPAR; i++) put(i, factory(i));
    for (auto& [ix, v] : in) if (std::isfinite(v)) put(ix, within(def(ix), v));
    for (int i = 0; i < NPAR; i++) setParamNormalized(idOf(i), toNorm(def(i), pv[i].load()));
    int32 len = 0; if (r.readInt32(len) && len >= 0 && len < 200) { std::string t(len, ' '); for (char& c : t) { int8 b = 0; r.readInt8(b); c = b; } if (t == "Future orchestra") t = "Full orchestra"; std::lock_guard<std::mutex> l(nameLock); name = t; }
    std::vector<int> h; int32 c = 0; if (r.readInt32(c) && c >= 0 && c <= 128) for (int32 i = 0; i < c; i++) { int32 k; if (r.readInt32(k)) h.push_back(k); }
    uint64_t l[2] = {}; for (int k : h) if (k >= 0 && k < 128) l[k / 64] |= 1ull << (k % 64);
    latch[0] = l[0]; latch[1] = l[1];
    int32 w = 0, hh = 0; if (r.readInt32(w) && r.readInt32(hh) && w > 0 && w < 8000 && hh > 0 && hh < 8000) { uiW = std::min(UI_MAX_W, std::max(UI_MIN_W, std::min(w, (int32)(hh * 1.3 + 1)))); uiH = heightFor(uiW); }
    len = 0; if (r.readInt32(len) && len > 0 && len < 200) { std::string t(len, ' '); for (char& ch : t) { int8 b = 0; r.readInt8(b); ch = b; } int32 p = 1; const bool got = r.readInt32(p); { std::lock_guard<std::mutex> g(nameLock); kb = t; } if (got) wantPanel = p != 0; onMain(this, [](Plugin*) { midi::refresh(); }); }
    len = 0; std::string f; if (r.readInt32(len) && len > 0 && len < 4096) for (int32 i = 0; i < len; i++) { int8 b = 0; if (!r.readInt8(b)) { f.clear(); break; } f += (char)b; }
    if (f != recording().path) loadSample(f, false);
    Stored q; int32 many = 0; if (r.readInt32(many) && many > 0 && many <= 4096) {      // sets from before 1.1 end here
        for (int i = 0; i < NPAR; i++) q.v[i] = factory(i);
        q.any = true; for (int32 i = 0; i < many && q.any; i++) { int32 id; double v; if (!r.readInt32(id) || !r.readDouble(v)) q.any = false; else if (const int ix = ixOf((uint32)id); ix >= 0 && std::isfinite(v)) q.v[ix] = within(def(ix), v); }
        q.any = q.any && readText(r, q.name, 200) && readText(r, q.path, 4096);
    }
    { std::lock_guard<std::mutex> l(nameLock); kept = q; }
    return kResultOk;
}

// ---------------------------------------------------------------- interface
IPlugView* PLUGIN_API Plugin::createView(FIDString n) { return n && FIDStringsEqual(n, ViewType::kEditor) ? makeView(this) : nullptr; }

void Plugin::edit(const std::vector<std::pair<int, double>>& changes, bool bulk, const std::string& n) {
    if (!n.empty()) { std::lock_guard<std::mutex> l(nameLock); name = n; }
    for (auto& [ix, plain] : changes) {
        if (ix < 0 || ix >= NPAR) continue;
        const ParamID id = idOf(ix); const double v = toNorm(def(ix), plain);
        if (bulk) { setParamNormalized(id, v); put(ix, toPlain(def(ix), v)); continue; }      // a whole setup: tell the host once, below
        const bool isOpen = std::find(open.begin(), open.end(), ix) != open.end() || std::any_of(turning.begin(), turning.end(), [i = ix](auto& t) { return t.first == i; }); if (!isOpen) beginEdit(id);
        setParamNormalized(id, v); put(ix, toPlain(def(ix), v)); performEdit(id, v);
        if (!touching && !isOpen) endEdit(id); else if (!isOpen) open.push_back(ix);
    }
    if (bulk) { if (componentHandler) componentHandler->restartComponent(kParamValuesChanged); setDirty(true); }
}

void Plugin::store() {
    Stored q; q.any = true; for (int i = 0; i < NPAR; i++) q.v[i] = pv[i].load();
    q.name = setupName(); q.path = recording().path; { std::lock_guard<std::mutex> l(nameLock); kept = q; } setDirty(true);
}
std::string Plugin::storedName() { std::lock_guard<std::mutex> l(nameLock); return kept.any ? kept.name.empty() ? "Setup" : kept.name : ""; }
std::string Plugin::restore() {
    Stored q; { std::lock_guard<std::mutex> l(nameLock); q = kept; } if (!q.any) return "Nothing stored yet.";
    if (q.path != recording().path) loadSample(q.path, false);
    std::vector<std::pair<int, double>> c; for (int i = 0; i < NPAR; i++) if (i != mBypass && i != mSource && i != mSustain && i != mLatch && i != mBend) c.push_back({i, q.v[i]});      // how you play it is not part of the sound
    edit(c, true, q.name); return "Restored what you stored.";
}

void Plugin::touch(bool d) { touching = d; if (d) return; for (int ix : open) endEdit(idOf(ix)); open.clear(); }

void Plugin::turn(int ix, double plain) {
    const ParamID id = idOf(ix); const double v = toNorm(def(ix), plain), t = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e9; auto k = std::find_if(turning.begin(), turning.end(), [&](auto& x) { return x.first == ix; });
    if (k != turning.end()) k->second = t; else { if (std::find(open.begin(), open.end(), ix) == open.end()) { beginEdit(id); turning.push_back({ix, t}); } }
    setParamNormalized(id, v); put(ix, toPlain(def(ix), v)); performEdit(id, v);
}
void Plugin::settle(double now) { for (size_t i = turning.size(); i--;) if (now - turning[i].second > .5) { endEdit(idOf(turning[i].first)); turning.erase(turning.begin() + (long)i); } }
std::string Plugin::keyboard() { std::lock_guard<std::mutex> l(nameLock); return kb; }
void Plugin::setKeyboard(const std::string& k) { { std::lock_guard<std::mutex> l(nameLock); kb = k; } midi::refresh(); setDirty(true); }

void Plugin::hold(const std::vector<int>& notes) {
    uint64_t l[2] = {}; for (int k : notes) if (k >= 0 && k < 128) l[k / 64] |= 1ull << (k % 64);
    latch[0] = l[0]; latch[1] = l[1]; setDirty(true);
}
Plugin::Recording Plugin::recording() { std::lock_guard<std::mutex> l(nameLock); return rec; }

std::string Plugin::loadSample(const std::string& path, bool byHand) {
    Recording q; q.path = path; q.name = path.substr(path.find_last_of('/') + 1); std::string say; auto s = std::make_unique<Sample>();
    if (path.empty()) *s = Sample();
    else if (!loadAudio(path, *s, q.cut)) { if (byHand) return q.name + " could not be read as audio."; q.missing = true; *s = Sample(); }      // by hand: keep the one that works
    if (const size_t n = s->l.size()) {
        q.seconds = n / s->sr; q.peaks.assign(400, 0); for (size_t i = 0; i < n; i++) { float& p = q.peaks[i * 400 / n]; p = std::max({p, std::fabs(s->l[i]), std::fabs(s->r[i])}); } for (float& p : q.peaks) p /= .4f;
        if (byHand) {
            int note = 60; double cents = 0; const bool found = findPitch(*s, note, cents); say = "Loaded " + q.name + ". " + (found ? "Its pitch is " + text(def(mSampler), note) + "." : "I found no clear pitch, so set the root note by ear.") + (q.cut ? " Only the first two minutes are used." : "");
            edit({{mSound, (double)kSampler}, {mSampler, (double)note}, {mSampler + 1, cents}, {mSampler + 2, 0.}, {mSampler + 3, 1.}}, false, "");
        }
    }
    { std::lock_guard<std::mutex> l(nameLock); rec = q; } recVer++; if (byHand) setDirty(true);
    delete incoming.exchange(s.release(), std::memory_order_acq_rel); delete outgoing.exchange(nullptr, std::memory_order_acq_rel); return say;
}

static std::vector<int> bits(const std::atomic<uint64_t>* b) { std::vector<int> o; for (int k = 0; k < 128; k++) if (b[k / 64].load() >> (k % 64) & 1) o.push_back(k); return o; }
std::vector<int> Plugin::heldKeys() { return bits(latch); }
std::vector<int> Plugin::notesNow() { return bits(current); }
std::string Plugin::setupName() { std::lock_guard<std::mutex> l(nameLock); return name; }

}  // namespace fo

BEGIN_FACTORY_DEF("Zeys", "", "")
DEF_CLASS2(INLINE_UID(0x2C90D7B4, 0x5E1846FA, 0xB37A64C1, 0x08E5F19D), PClassInfo::kManyInstances, kVstAudioEffectClass, "Tannhauser Gate Orchestra", 0, "Instrument|Synth", FO_VERSION, kVstVersionString, fo::Plugin::create)
END_FACTORY
