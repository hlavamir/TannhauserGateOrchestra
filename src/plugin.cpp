#include "plugin.h"
#include "xl3.h"
#include "view.h"
#include "platform.h"
#include "denormals.h"
#include "base/source/fstreamer.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/utility/stringconvert.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace fo {

namespace {
class Param : public Parameter {         // a row of the table in params.h
  public:
    Param(int ix, UnitID unit) : d(def(ix)) {
        const int p = playerOf(ix); const std::string t = p < 0 ? d.title : std::to_string(p + 1) + " " + d.title;
        UString(info.title, 128).fromAscii(t.c_str()); UString(info.shortTitle, 128).fromAscii(d.title); info.units[0] = 0;
        info.id = idOf(ix); info.unitId = unit; info.stepCount = d.kind == kLin || d.kind == kLog ? 0 : (int32)(d.hi - d.lo);
        info.flags = (isHosted(ix) ? ParameterInfo::kCanAutomate : 0) | (d.kind == kChoice ? ParameterInfo::kIsList : 0);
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
  protected:
    const Def& d;
};
class Macro : public Param {             // one of the eight with names of their own. Shown from -100 to 100% while it is bipolar
  public:
    Macro(int k, const std::atomic<double>& b) : Param(mUser + k, kRootUnitId), both(b) {}
    void call(const std::string& t) { Vst::StringConvert::convert(t.empty() ? std::string(d.title) : t, info.title); Vst::StringConvert::convert(t.empty() ? std::string(d.title) : t, info.shortTitle); }
    void toString(ParamValue n, String128 s) const SMTG_OVERRIDE { if (both.load() < .5) { Param::toString(n, s); return; } char b[16]; const int v = (int)std::lround(userOut(n, true) * 100); std::snprintf(b, sizeof b, v ? "%+d%%" : "0%%", v); UString(s, 128).fromAscii(b); }
    bool fromString(const TChar* s, ParamValue& n) const SMTG_OVERRIDE { if (!Param::fromString(s, n)) return false; if (both.load() < .5) return true; char a[128]; UString(const_cast<TChar*>(s), 128).toAscii(a, 128); n = clampd((std::strtod(a, nullptr) / 100 + 1) / 2, 0, 1); return true; }
  private:
    const std::atomic<double>& both;
};
// A name as the host may show it: one line, without spaces at the ends, and not endless. Cut between characters, never inside one
std::string tidy(const std::string& t) {
    std::string o; int n = 0; for (size_t i = 0; i < t.size() && n < 24;) { size_t e = i + 1; while (e < t.size() && ((unsigned char)t[e] & 0xc0) == 0x80) e++; if (e - i > 1 || ((unsigned char)t[i] >= 32 && (unsigned char)t[i] < 127)) { if (o.size() || t[i] != ' ') o += t.substr(i, e - i), n++; } i = e; }
    while (!o.empty() && o.back() == ' ') o.pop_back(); return o;
}
constexpr int32 MAGIC = 0x31524f46, VERSION = 3;      // "FOR1"
}  // namespace

Plugin::Plugin() {
    for (int i = 0; i < NPAR; i++) pv[i] = factory(i);
    allOurs();
    for (auto& t : telemetry) t = 0;
    for (auto& k : slots) for (auto& s : k) s = Link();
    for (auto& m : FACTORY_MOVES) slots[m.ix][m.place] = Link{m.src, m.amt};
    for (int k = 0; k < NUSER; k++) names[(size_t)k] = FACTORY_NAMES[k];
    for (auto& v : srcNow) v = 0;
    for (auto& v : lfoNow) v = 0;
    for (int i = 0; i < 2; i++) latch[i] = current[i] = 0;
    std::memset(down, 0, sizeof down); std::memset(pedal, 0, sizeof pedal); std::memset(caught, 0, sizeof caught); std::fill(gone, gone + 128, 0.);
}

Plugin::~Plugin() { delete incoming.exchange(nullptr); delete outgoing.exchange(nullptr); delete playing; delete next; }

tresult PLUGIN_API Plugin::initialize(FUnknown* context) {
    const tresult r = SingleComponentEffect::initialize(context); if (r != kResultOk) return r;
    addAudioInput(STR16("Sound"), SpeakerArr::kStereo, kAux, 0); addAudioOutput(STR16("Output"), SpeakerArr::kStereo); addEventInput(STR16("Notes"), 16);
    processContextRequirements.needTempo().needTransportState().needProjectTimeMusic().needTimeSignature();
    addUnit(new Vst::Unit(STR16("Orchestra"), kRootUnitId, kNoParentUnitId));
    for (int p = 1; p <= NP; p++) { String128 n; UString(n, 128).fromAscii(("Player " + std::to_string(p)).c_str()); addUnit(new Vst::Unit(n, p, kRootUnitId)); }
    std::vector<int> order; for (int k = 0; k < NLIST; k++) order.push_back(hosted(k));      // first what the host may see, see getParameterCount
    for (int i = 0; i < NPAR; i++) if (std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
    for (int i : order) if (isUser(i)) { auto* m = new Macro(i - mUser, pv[i + NUSER]); m->call(names[(size_t)(i - mUser)]); parameters.addParameter(m); } else parameters.addParameter(new Param(i, i < NM ? kRootUnitId : playerOf(i) + 1));
    return kResultOk;
}

tresult PLUGIN_API Plugin::setBusArrangements(SpeakerArrangement* in, int32 nIn, SpeakerArrangement* out, int32 nOut) {
    return nOut == 1 && nIn >= 0 && nIn <= 1 && (nIn == 0 || in[0] == SpeakerArr::kStereo) && out[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API Plugin::setupProcessing(ProcessSetup& s) { return SingleComponentEffect::setupProcessing(s); }

static void onMain(Plugin* p, void (*f)(Plugin*)) {
    if (onMainThread()) { f(p); return; }
    struct Job { Plugin* p; void (*f)(Plugin*); }; ((IAudioProcessor*)p)->addRef();
    runOnMain([](void* v) { Job* j = (Job*)v; j->f(j->p); ((IAudioProcessor*)j->p)->release(); delete j; }, new Job{p, f});
}
tresult PLUGIN_API Plugin::terminate() { xl3::remove(this); return SingleComponentEffect::terminate(); }

tresult PLUGIN_API Plugin::setActive(TBool state) {
    if (state) {
        if (!eng) eng = std::make_unique<Orchestra>();
        eng->prepare(processSetup.sampleRate, 7); ear.prepare(processSetup.sampleRate); N = eng->N;       // same start every time, so exports repeat
        for (auto* b : {inL, inR, outL, outR}) std::fill(b, b + MAXBLOCK, 0.f);
        src.prepare(processSetup.sampleRate, 11); done = 0; wheel = bent = 0; bend0 = bend1 = 1; outside = pv[mSound].load() < .5; clicked[0] = clicked[1] = 0;
        entered.n = 0; since = 9; fill = 0; seen = mseen = 0; mod.reset(); beat = 0; onBeat = false; shrink = silence = 0; want.n = 0; hushed = false; rolling = false; std::memset(down, 0, sizeof down); std::memset(pedal, 0, sizeof pedal); std::memset(caught, 0, sizeof caught);
    }
    if (state) { midiSeen = false; midiAge = 0; }
    onMain(this, state ? xl3::add : xl3::remove);
    ready = state; return SingleComponentEffect::setActive(state);
}

tresult PLUGIN_API Plugin::getMidiControllerAssignment(int32 bus, int16, CtrlNumber cc, ParamID& id) {
    if (bus != 0 || (cc != kCtrlSustainOnOff && cc != kPitchBend && cc != kCtrlModWheel)) return kResultFalse;
    id = idOf(cc == kPitchBend ? mBend : cc == kCtrlModWheel ? mWheel : mSustain); return kResultTrue;
}

// ---------------------------------------------------------------- audio
void Plugin::inside() { if (fill > done) src.render(inL + done, inR + done, fill - done, sst, done); done = fill; }
void Plugin::play(int n, double vel, int at) { eng->glide(n, src.on(n, vel, sst), sst.glide, at); eng->press(n); }
// The wheel arrives in steps. The pitch follows within a few milliseconds, block by block, whatever the host's buffers look like.
void Plugin::nextBend() {
    const double to = wheel * range; bent = std::fabs(to - bent) < 1e-4 ? to : bent + (to - bent) * ease(.35);
    bend0 = bend1; bend1 = bent == 0 ? 1 : std::pow(2., bent / 12); src.bend(bend0, bend1, N);
}

void Plugin::event(const Event& e) {
    if (e.type == Event::kNoteOnEvent) note(e.noteOn.channel & 15, e.noteOn.pitch, e.noteOn.velocity > 0, e.noteOn.velocity);
    else if (e.type == Event::kNoteOffEvent) note(e.noteOff.channel & 15, e.noteOff.pitch, false, 0);
}

void Plugin::note(int ch, int pitch, bool on, double vel) {
    if (pitch < 0 || pitch > 127) return;
    inside();
    if (on) { play(pitch, vel, fill); hushed = false; for (int n = 0; n < 128; n++) if (caught[n] && !held(n)) caught[n] = false; caught[pitch] = true; gone[pitch] = 0; if (keep) latch[0] = latch[1] = 0; }      // a new key replaces what was only latched
    bool& d = down[ch][pitch]; if (d && !on && sustain) pedal[pitch] = true;
    d = on; if (on) pedal[pitch] = false;
    if (!on) src.release([this](int n) { return sounding(n); });
    midiAge = 0; if (on) midiSeen.store(true, std::memory_order_relaxed);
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
    const uint32_t v = pver.load(std::memory_order_acquire), a = mver.load(std::memory_order_acquire);
    if (a != mseen) {
        mseen = a; if (v == seen) { inside(); for (int i = 0; i < targets; i++) cur[target[i]] = base[target[i]]; }
        targets = 0; for (int i = 0; i < NPAR; i++) { Links q; for (int k = 0; k < NSLOT; k++) q.s[k] = slots[i][k].load(std::memory_order_relaxed); if (q.any()) { plan[targets] = q; target[targets++] = i; } }
        if (v == seen) apply();
    }
    if (v != seen) {
        inside(); seen = v; for (int i = 0; i < NPAR; i++) base[i] = cur[i] = pv[i].load(std::memory_order_relaxed);
        for (int i = 0; i < NPAR; i++) norm[i] = canMod(i) ? toNorm(def(i), base[i]) : 0;
        apply();
        source = (int)pv[mSource].load(std::memory_order_relaxed); const bool s = pv[mSustain].load(std::memory_order_relaxed) > .5;
        if (sustain && !s) { sustain = false; letGo(); }
        sustain = s; keep = pv[mLatch].load(std::memory_order_relaxed) > .5;
        src.only(sst.sound); range = pv[mBendRange].load(std::memory_order_relaxed);
    }
    // recordings change hands
    if (!next) next = incoming.exchange(nullptr, std::memory_order_acquire);
    if (next && !outgoing.load(std::memory_order_acquire) && src.swap(next)) { outgoing.store(playing, std::memory_order_release); playing = next; next = nullptr; }
}

void Plugin::apply() {
    for (int i = 0; i < targets; i++) { const int k = target[i]; cur[k] = mod.moved(def(k), norm[k], plan[i]); }
    const auto v = [&](int i) { return cur[i]; }; toSettings(v, st); toSource(v, sst); toLfos(v, lfo); sst.start = base[mSampler + 2];      // only where notes begin moves, not the loop
}

void Plugin::block() {
    refresh();
    beat = onBeat ? eng->beat : beat + N / processSetup.sampleRate * eng->bpm / 60; double user[NUSER]; for (int k = 0; k < NUSER; k++) user[k] = userOut(pv[mUser + k].load(std::memory_order_relaxed), pv[mUserBoth + k].load(std::memory_order_relaxed) > .5);
    mod.advance(N / processSetup.sampleRate, beat, eng->bar, lfo, pv[mWheel].load(std::memory_order_relaxed), user);
    if (targets) apply();
    for (int k = 0; k < NSRC; k++) srcNow[k].store((float)mod.out[k], std::memory_order_relaxed);
    for (int k = 0; k < NLFO; k++) lfoNow[k].store(mod.x[k], std::memory_order_relaxed);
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
    const bool roll = d.processContext && d.processContext->state & ProcessContext::kPlaying;
    const double where = d.processContext ? d.processContext->projectTimeMusic : stood; const bool jump = !roll && (std::isnan(stood) ? live && !std::isnan(where) : std::fabs(where - stood) > 1e-9); stood = where;      // somebody put the song somewhere else, or Live has just opened it
    IParamValueQueue* wq = nullptr; int32 wn = 0, wk = 0;      // the pitch wheel's movements, on their exact samples
    if (auto* pc = d.inputParameterChanges) for (int32 i = 0, n = pc->getParameterCount(); i < n; i++) {
        auto* q = pc->getParameterData(i); if (!q) continue;
        const int ix = ixOf(q->getParameterId()); int32 at; ParamValue v; const int32 c = q->getPointCount();
        if (ix == mBend) { wq = q; wn = c; }
        if (ix < 0 || c <= 0 || q->getPoint(c - 1, at, v) != kResultTrue) continue;
        if (roll || jump) if (const int k = placeInList(ix); k >= 0 && uptime() - oursAt[k] > 1 && (jump ? live || std::fabs(v - ours[k]) > 1e-4 : std::fabs(v - ours[k]) > 1e-4 && (!live || at > 0))) led |= 1ull << k;
        if (!isPlace(ix)) { put(ix, toPlain(def(ix), v)); if (isFilter(ix)) { const int k = NM + playerOf(ix) * NQ; put(k + qPlace, placeOf(pv[k + qHp].load(), pv[k + qLp].load())); } continue; }
        const int hp = ix - qPlace + qHp, lp = ix - qPlace + qLp; double a = pv[hp].load(), b = pv[lp].load();      // what the window just sent comes back here too: nothing to do
        if (!(shaping.load() >> playerOf(ix) & 1) && std::fabs(v - pv[ix].load()) > 1e-6 && moveTo(a, b, v)) { put(hp, a); put(lp, b); put(ix, v); }
    }
    const auto turned = [&](int32 until) { for (; wk < wn; wk++) { int32 at; ParamValue v; if (wq->getPoint(wk, at, v) != kResultTrue) continue; if (at > until) return; turnWheel(clampd(v * 2 - 1, -1, 1)); } };
    if (d.numSamples <= 0) turned(INT32_MAX);
    if (d.numSamples <= 0 || d.numOutputs < 1 || !d.outputs[0].channelBuffers32) return kResultOk;
    float* oL = d.outputs[0].channelBuffers32[0]; float* oR = d.outputs[0].numChannels > 1 ? d.outputs[0].channelBuffers32[1] : nullptr; if (!oL) return kResultOk;
    d.outputs[0].silenceFlags = 0;
    if (!ready || !eng) { std::fill(oL, oL + d.numSamples, 0.f); if (oR) std::fill(oR, oR + d.numSamples, 0.f); return kResultOk; }
    FlushDenormals guard; refresh();
    // Song position of the first sample of this buffer. While the transport stands still the engine counts on by itself.
    double at = 0, per = 0; bool runs = false;
    if (rolling && !roll && sst.sound != kExternal) { inside(); unlatch(); }      // stopping the song must also stop a latched chord
    rolling = roll;
    if (const ProcessContext* c = d.processContext) {
        if (c->state & ProcessContext::kTempoValid && c->tempo >= 1 && c->tempo < 2000) eng->bpm = c->tempo;
        if (c->state & ProcessContext::kTimeSigValid && c->timeSigNumerator > 0 && c->timeSigDenominator > 0) eng->bar = 4. * c->timeSigNumerator / c->timeSigDenominator;
        runs = c->state & ProcessContext::kPlaying && c->state & ProcessContext::kProjectTimeMusicValid && std::isfinite(c->projectTimeMusic); at = c->projectTimeMusic; per = eng->bpm / 60 / processSetup.sampleRate;
    }
    onBeat = runs;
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
        if (++fill == N) { inside(); fill = done = 0; if (runs) eng->beat = at + i * per; block(); nextBend(); }      // the last sample: the first may still lie before a jump of the song
    }
    for (; e < ne; e++) if (got || d.inputEvents->getEvent(e, ev) == kResultOk) { got = false; event(ev); }
    turned(INT32_MAX);
    return kResultOk;
}

// ---------------------------------------------------------------- state: parameter id and plain value, so later versions can add or widen parameters
static void writeText(IBStreamer& w, const std::string& t) { w.writeInt32((int32)t.size()); for (char c : t) w.writeInt8(c); }
static bool readText(IBStreamer& r, std::string& t, int32 most) { int32 n = 0; t.clear(); if (!r.readInt32(n) || n < 0 || n >= most) return false; for (int32 i = 0; i < n; i++) { int8 b = 0; if (!r.readInt8(b)) return false; t += (char)b; } return true; }
// Since 1.9, after everything else: older versions stop reading before it
static void writeMod(IBStreamer& w, const std::vector<Plugin::Assigned>& a) { w.writeInt32((int32)a.size()); for (auto& x : a) { w.writeInt32((int32)idOf(x.ix)); w.writeInt32(x.place); w.writeInt32(x.s.src); w.writeFloat(x.s.amt); } }
static std::vector<Plugin::Assigned> readMod(IBStreamer& r) {
    std::vector<Plugin::Assigned> a; int32 n = 0; if (!r.readInt32(n) || n < 0 || n > 4096) return a;
    for (int32 i = 0; i < n; i++) { int32 id, place, from; float amt; if (!r.readInt32(id) || !r.readInt32(place) || !r.readInt32(from) || !r.readFloat(amt)) break; a.push_back({ixOf((uint32)id), place, {from, amt}}); }
    return a;
}
// Since 1.10, after that: the names of the macros
static void writeNames(IBStreamer& w, const std::array<std::string, NUSER>& a) { for (auto& t : a) writeText(w, t); }
static std::array<std::string, NUSER> readNames(IBStreamer& r) { std::array<std::string, NUSER> a; for (auto& t : a) { if (!readText(r, t, 200)) { t.clear(); break; } t = tidy(t); } return a; }
static double within(const Def& d, double v) { return d.kind == kLin || d.kind == kLog ? clampd(v, d.lo, d.hi) : std::round(clampd(v, d.lo, d.hi)); }

tresult PLUGIN_API Plugin::getState(IBStream* s) {
    if (!s) return kInvalidArgument;
    IBStreamer w(s, kLittleEndian); const std::string n = setupName(); const auto h = heldKeys();
    if (!w.writeInt32(MAGIC) || !w.writeInt32(VERSION) || !w.writeInt32(NPAR)) return kResultFalse;
    for (int i = 0; i < NPAR; i++) if (!w.writeInt32((int32)idOf(i)) || !w.writeDouble(i == mSustain || i == mBend || isPlace(i) ? 0 : pv[i].load())) return kResultFalse;
    w.writeInt32((int32)n.size()); for (char c : n) w.writeInt8(c);
    w.writeInt32((int32)h.size()); for (int k : h) w.writeInt32(k);
    w.writeInt32(uiW); w.writeInt32(uiH);
    writeText(w, "off"); w.writeInt32(panel ? 100 + panel : 0);      // up to 1.7: a keyboard connected directly, and 1 for the Launch Control, which was on for everyone
    const std::string f = recording().path; writeText(w, f);
    Stored q; std::array<std::string, NUSER> own; { std::lock_guard<std::mutex> l(nameLock); q = kept; own = names; }
    w.writeInt32(q.any ? NPAR : 0); if (q.any) { for (int i = 0; i < NPAR; i++) w.writeInt32((int32)idOf(i)), w.writeDouble(q.v[i]); writeText(w, q.name); writeText(w, q.path); }
    writeMod(w, assigned()); writeMod(w, q.mod); writeNames(w, own); writeNames(w, q.names);
    if (const uint64_t a = led) { int32 c = 0; for (int k = 0; k < NHOST; k++) c += a >> k & 1; w.writeInt32(c); for (int k = 0; k < NHOST; k++) if (a >> k & 1) w.writeInt32((int32)idOf(hosted(k))); }      // since 1.9.8, and only if there are any
    return kResultOk;
}

tresult PLUGIN_API Plugin::setState(IBStream* s) {
    if (!s) return kInvalidArgument;
    IBStreamer r(s, kLittleEndian); int32 magic = 0, ver = 0, n = 0;
    if (!r.readInt32(magic) || magic != MAGIC || !r.readInt32(ver) || !r.readInt32(n) || n < 0 || n > 4096) return kResultFalse;
    std::vector<std::pair<int, double>> in; for (int32 i = 0; i < n; i++) { int32 id; double v; if (!r.readInt32(id) || !r.readDouble(v)) return kResultFalse; const int ix = ixOf((uint32)id); if (ver < 2 && ix == mMix && v >= 0) v = std::atan2(1., v) * 2 / PI;      // version 1 had "Original", which added dry sound to a full wet one
        if (ix >= 0) in.push_back({ix, v}); }
    std::vector<double> val(NPAR); const auto base = [&](auto&& x) { for (int i = 0; i < NPAR; i++) { x[i] = i >= mUser && i < mUserBoth + NUSER ? 0 : factory(i);      // macros that a song doesn't know move nothing
        const int s = i < NM ? -1 : (i - NM) % NQ - qTime; if (ver < 3 && s >= 0 && s < 4) x[i] = OLD_STEPS[s]; if (i >= NM && (i - NM) % NQ == qFixed) x[i] = 0; if (i >= NM && (i - NM) % NQ == qFloor) x[i] = 48; } };      // nor is anything in an absolute octave there
    const auto isBass = [](int ix, double v) { return ix >= NM && (ix - NM) % NQ == qNotes && std::round(v) == OLD_BASS; }; std::array<bool, NP> bass = {}, bassQ = {};
    base(val); for (auto& [ix, v] : in) if (std::isfinite(v)) { val[ix] = within(def(ix), v); if (isBass(ix, v)) bass[playerOf(ix)] = true; }
    for (int p = 0; p < NP; p++) if (bass[p]) unbass(val, p);
    if (ver < 3) modernize(val);
    for (int i = 0; i < NPAR; i++) put(i, val[i]);
    for (int p = 0; p < NP; p++) { const int k = NM + p * NQ; put(k + qPlace, placeOf(pv[k + qHp].load(), pv[k + qLp].load())); }
    for (int i = 0; i < NPAR; i++) set(i, toNorm(def(i), pv[i].load()));
    int32 len = 0; if (r.readInt32(len) && len >= 0 && len < 200) { std::string t(len, ' '); for (char& c : t) { int8 b = 0; r.readInt8(b); c = b; } if (t == "Future orchestra") t = "Full orchestra"; std::lock_guard<std::mutex> l(nameLock); name = t; }
    std::vector<int> h; int32 c = 0; if (r.readInt32(c) && c >= 0 && c <= 128) for (int32 i = 0; i < c; i++) { int32 k; if (r.readInt32(k)) h.push_back(k); }
    uint64_t l[2] = {}; for (int k : h) if (k >= 0 && k < 128) l[k / 64] |= 1ull << (k % 64);
    latch[0] = l[0]; latch[1] = l[1];
    int32 w = 0, hh = 0; if (r.readInt32(w) && r.readInt32(hh) && w > 0 && w < 8000 && hh > 0 && hh < 8000) { 
        if (w < hh * 1.5) { w = std::min(w, (int32)(hh * 1.3 + 1)); w = std::min((int32)std::lround(w * UI_W / 1040.), std::max(w, (int32)UI_W)); }      // up to 1.7 the window was narrower: keep the size of its contents
        uiW = std::min(UI_MAX_W, std::max(UI_MIN_W, std::min(w, (int32)(hh * 1.8 + 1)))); uiH = heightFor(uiW); }
    { std::string keyboard; int32 c = 0; if (readText(r, keyboard, 200)) r.readInt32(c); panel = c > 100 && c <= 116 ? c - 100 : 0; onMain(this, xl3::update); }      // see getState
    len = 0; std::string f; if (r.readInt32(len) && len > 0 && len < 4096) for (int32 i = 0; i < len; i++) { int8 b = 0; if (!r.readInt8(b)) { f.clear(); break; } f += (char)b; }
    if (f != recording().path) loadSample(f, false);
    Stored q; int32 many = 0; if (r.readInt32(many) && many > 0 && many <= 4096) {      // sets from before 1.1 end here
        base(q.v);
        q.any = true; for (int32 i = 0; i < many && q.any; i++) { int32 id; double v; if (!r.readInt32(id) || !r.readDouble(v)) q.any = false; else if (const int ix = ixOf((uint32)id); ix >= 0 && std::isfinite(v)) { q.v[ix] = within(def(ix), v); if (isBass(ix, v)) bassQ[playerOf(ix)] = true; } }
        for (int p = 0; p < NP; p++) if (bassQ[p]) unbass(q.v, p);
        if (ver < 3) modernize(q.v);
        q.any = q.any && readText(r, q.name, 200) && readText(r, q.path, 4096);
    }
    fillSlots(readMod(r), true); q.mod = readMod(r); showNames(readNames(r)); q.names = readNames(r);
    allOurs();
    uint64_t a = 0; int32 m = 0; if (r.readInt32(m) && m > 0 && m <= NHOST) for (int32 i = 0, id; i < m && r.readInt32(id); i++) if (const int k = placeInList(ixOf((uint32)id)); k >= 0) a |= 1ull << k;
    led = a;
    { std::lock_guard<std::mutex> l(nameLock); kept = q; }
    return kResultOk;
}

// ---------------------------------------------------------------- interface
void Plugin::refit(int p) { const int k = NM + p * NQ; const double v = placeOf(shown(k + qHp), shown(k + qLp)); set(k + qPlace, v); put(k + qPlace, v); }

// From the host. Up/Down takes the two filters along, for the window to show.
tresult PLUGIN_API Plugin::setParamNormalized(ParamID id, ParamValue v) {
    const int ix = ixOf(id);
    if (ix < 0 || !isPlace(ix)) { const tresult r = SingleComponentEffect::setParamNormalized(id, v); if (ix >= 0 && isFilter(ix)) { const int k = NM + playerOf(ix) * NQ; set(k + qPlace, placeOf(shown(k + qHp), shown(k + qLp))); } return r; }
    if (shaping.load() >> playerOf(ix) & 1) return kResultOk;
    const int hp = ix - qPlace + qHp, lp = ix - qPlace + qLp; double a = shown(hp), b = shown(lp);
    if (std::fabs(v - getParamNormalized(id)) > 1e-6 && moveTo(a, b, v)) { set(hp, toNorm(def(hp), a)); set(lp, toNorm(def(lp), b)); }
    set(ix, v); return kResultOk;
}

IPlugView* PLUGIN_API Plugin::createView(FIDString n) { return n && FIDStringsEqual(n, ViewType::kEditor) ? makeView(this) : nullptr; }

void Plugin::edit(const std::vector<std::pair<int, double>>& changes, bool bulk, const std::string& n) {
    if (!n.empty()) { std::lock_guard<std::mutex> l(nameLock); name = n; }
    const auto tell = [&](int ix, double v) {
        const ParamID id = idOf(ix); const bool isOpen = std::find(open.begin(), open.end(), ix) != open.end() || std::any_of(turning.begin(), turning.end(), [&](auto& t) { return t.first == ix; }); if (!isOpen) beginEdit(id);
        performEdit(id, v); if (!touching && !isOpen) endEdit(id); else if (!isOpen) open.push_back(ix);
    };
    uint32_t moved = 0; bool inside = false; double stand[NP]; for (int p = 0; p < NP; p++) stand[p] = bulk && isLed(NM + p * NQ + qPlace) ? pv[NM + p * NQ + qPlace].load() : -1;
    for (auto& [ix, plain] : changes) {
        if (ix < 0 || ix >= NPAR) continue;
        if (isPlace(ix)) continue;      // follows from the filters
        if (bulk && isLed(ix)) continue;
        const double v = toNorm(def(ix), plain); byHand(ix, v); set(ix, v); put(ix, toPlain(def(ix), v)); if (isFilter(ix)) moved |= 1u << playerOf(ix);
        if (!bulk && isHosted(ix)) tell(ix, v); else inside = true;
    }
    for (int p = 0; p < NP; p++) if (moved >> p & 1) { const int ix = NM + p * NQ + qPlace; if (touching) shaping |= 1u << p; refit(p);
        if (stand[p] >= 0) { const int hp = ix - qPlace + qHp, lp = ix - qPlace + qLp; double a = shown(hp), b = shown(lp); if (moveTo(a, b, stand[p])) { for (auto [k, x] : {std::pair{hp, a}, {lp, b}}) set(k, toNorm(def(k), x)), put(k, x); set(ix, stand[p]); put(ix, stand[p]); } }      // the new shape, where the song has the player
        else byHand(ix, pv[ix]);
        if (!bulk) tell(ix, pv[ix].load()); }
    if (!bulk && std::any_of(changes.begin(), changes.end(), [](auto& c) { return c.first >= mUserBoth && c.first < mUserBoth + NUSER; })) readAgain();      // the same value reads differently now
    if (!bulk && inside) setDirty(true);      // the host cannot know: this parameter is not in its list
    if (bulk) { readAgain(); setDirty(true); }      // a whole setup: tell the host once
}

void Plugin::assign(const std::vector<Assigned>& changes, bool all) { fillSlots(changes, all); setDirty(true); }
void Plugin::fillSlots(const std::vector<Assigned>& changes, bool all) {
    if (all) for (auto& k : slots) for (auto& s : k) s = Link();
    for (auto& a : changes) if (a.ix >= 0 && a.ix < NPAR && canMod(a.ix) && a.place >= 0 && a.place < NSLOT && a.s.src >= -1 && a.s.src < NSRC && std::isfinite(a.s.amt)) slots[a.ix][a.place] = Link{a.s.src, (float)clampd(a.s.amt, -1, 1)};
    mver.fetch_add(1, std::memory_order_release);
}
std::vector<Plugin::Assigned> Plugin::assigned() { std::vector<Assigned> a; for (int i = 0; i < NPAR; i++) for (int k = 0; k < NSLOT; k++) if (const Link s = slots[i][k].load(); s.src >= 0) a.push_back({i, k, s}); return a; }

std::vector<std::string> Plugin::macroNames() { std::lock_guard<std::mutex> l(nameLock); return {names.begin(), names.end()}; }
void Plugin::nameMacro(int k, const std::string& text) { if (k < 0 || k >= NUSER) return; std::array<std::string, NUSER> a; { std::lock_guard<std::mutex> l(nameLock); a = names; } a[(size_t)k] = tidy(text); showNames(a); setDirty(true); }
void Plugin::nameMacros(const std::vector<std::string>& t) { std::array<std::string, NUSER> a; for (size_t k = 0; k < a.size() && k < t.size(); k++) a[k] = tidy(t[k]); showNames(a); setDirty(true); }
void Plugin::showNames(std::array<std::string, NUSER> to) {
    { std::lock_guard<std::mutex> l(nameLock); if (to == names) return; names = std::move(to); } uver++;
    onMain(this, [](Plugin* p) { const auto a = p->macroNames(); for (int k = 0; k < NUSER; k++) if (auto* m = p->parameters.getParameter(idOf(mUser + k))) static_cast<Macro*>(m)->call(a[(size_t)k]); if (p->componentHandler) p->componentHandler->restartComponent(kParamTitlesChanged); });
}

void Plugin::store() {
    Stored q; q.any = true; for (int i = 0; i < NPAR; i++) q.v[i] = pv[i].load();
    q.name = setupName(); q.path = recording().path; q.mod = assigned(); { std::lock_guard<std::mutex> l(nameLock); q.names = names; kept = q; } setDirty(true);
}
std::string Plugin::storedName() { std::lock_guard<std::mutex> l(nameLock); return kept.any ? kept.name.empty() ? "Setup" : kept.name : ""; }
std::string Plugin::restore() {
    Stored q; { std::lock_guard<std::mutex> l(nameLock); q = kept; } if (!q.any) return "Nothing stored yet.";
    if (q.path != recording().path) loadSample(q.path, false);
    std::vector<std::pair<int, double>> c; for (int i = 0; i < NPAR; i++) if (i != mBypass && i != mSource && i != mSustain && i != mLatch && i != mBend && i != mWheel) c.push_back({i, q.v[i]});      // how you play it is not part of the sound
    assign(q.mod, true); showNames(q.names); edit(c, true, q.name); return "Restored what you stored.";
}

void Plugin::touch(bool d) { touching = d; if (d) return; for (int ix : open) endEdit(idOf(ix)); open.clear(); shaping = 0; }

void Plugin::turn(int ix, double v) {
    const ParamID id = idOf(ix); const int hp = ix - qPlace + qHp, lp = ix - qPlace + qLp; if (isPlace(ix) && shaping.load() >> playerOf(ix) & 1) return;      // the mouse has it
    const double t = uptime(); const auto k = std::find_if(turning.begin(), turning.end(), [&](auto& x) { return x.first == ix; });
    if (k != turning.end()) k->second = t; else if (std::find(open.begin(), open.end(), ix) == open.end()) { beginEdit(id); turning.push_back({ix, t}); }
    setParamNormalized(id, v); if (isPlace(ix)) { put(hp, shown(hp)); put(lp, shown(lp)); } put(ix, toPlain(def(ix), v)); byHand(ix, v); performEdit(id, v);
}
void Plugin::settle(double now) { for (size_t i = turning.size(); i--;) if (now - turning[i].second > .5) { endEdit(idOf(turning[i].first)); turning.erase(turning.begin() + (long)i); } }
void Plugin::setPanel(int channel) { xl3::use(this, channel); setDirty(true); }

void Plugin::hold(const std::vector<int>& notes) {
    uint64_t l[2] = {}; for (int k : notes) if (k >= 0 && k < 128) l[k / 64] |= 1ull << (k % 64);
    latch[0] = l[0]; latch[1] = l[1]; setDirty(true);
}
Plugin::Recording Plugin::recording() { std::lock_guard<std::mutex> l(nameLock); return rec; }

std::string Plugin::loadSample(const std::string& path, bool byHand) {
    Recording q; q.path = path; q.name = path.substr(path.find_last_of("/\\") + 1); std::string say; auto s = std::make_unique<Sample>();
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
