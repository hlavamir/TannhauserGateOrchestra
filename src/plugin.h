#pragma once
#include "detect.h"
#include "mod.h"
#include "platform.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace fo {

constexpr int TELE = 6 + NB * 2;      // per player: level, pan, lp, hp, width, distance, 8 energies, 8 guard dB

class Plugin : public Steinberg::Vst::SingleComponentEffect, public Steinberg::Vst::IMidiMapping {
  public:
    static Steinberg::FUnknown* create(void*) { return (Steinberg::Vst::IAudioProcessor*)new Plugin; }
    Plugin();
    ~Plugin() SMTG_OVERRIDE;

    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API terminate() SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setProcessing(Steinberg::TBool) SMTG_OVERRIDE { return Steinberg::kResultOk; }
    Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& s) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 s) SMTG_OVERRIDE { return s == Steinberg::Vst::kSample32 ? Steinberg::kResultTrue : Steinberg::kResultFalse; }
    Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* in, Steinberg::int32 nIn, Steinberg::Vst::SpeakerArrangement* out, Steinberg::int32 nOut) SMTG_OVERRIDE;
    Steinberg::uint32 PLUGIN_API getLatencySamples() SMTG_OVERRIDE { return (Steinberg::uint32)Orchestra::latencyFor(processSetup.sampleRate); }
    Steinberg::uint32 PLUGIN_API getTailSamples() SMTG_OVERRIDE { return Steinberg::Vst::kInfiniteTail; }
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& d) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* s) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* s) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream*) SMTG_OVERRIDE { return Steinberg::kResultOk; }   // one object: setState already did it
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getMidiControllerAssignment(Steinberg::int32 bus, Steinberg::int16 ch, Steinberg::Vst::CtrlNumber cc, Steinberg::Vst::ParamID& id) SMTG_OVERRIDE;

    // --- for the interface; call from the main thread only ---
    Steinberg::int32 PLUGIN_API getParameterCount() SMTG_OVERRIDE { return NLIST; }      // the others come after these in the list
    Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID id, Steinberg::Vst::ParamValue v) SMTG_OVERRIDE;
    double shown(int ix) { return toPlain(def(ix), getParamNormalized(idOf(ix))); }
    void edit(const std::vector<std::pair<int, double>>& changes, bool bulk, const std::string& name);
    void touch(bool down);
    bool isLed(int ix) const { const int k = placeInList(ix); return k >= 0 && led.load() >> k & 1; }      // the song's automation moves it
    struct Assigned { int ix, place; Link s; };          // one source on one knob
    void assign(const std::vector<Assigned>& changes, bool all);      // all: these and no others
    std::vector<Assigned> assigned(); uint32_t assignments() const { return mver.load(); }      // the second one changes whenever they do
    float sourceNow(int k) const { return srcNow[k].load(std::memory_order_relaxed); } double turns(int k) const { return lfoNow[k].load(std::memory_order_relaxed); }
    std::vector<std::string> macroNames(); uint32_t namings() const { return uver.load(); }      // "" where none was given
    void nameMacro(int k, const std::string& text); void nameMacros(const std::vector<std::string>& all);
    void hold(const std::vector<int>& notes);
    void turn(int ix, double norm);                     // a control on the Launch Control moved
    void settle(double now);                            // finish the gestures of controls that have come to rest
    void setPanel(int channel);                         // chosen in the window
    std::atomic<int> panel{0};                          // the channel of the Launch Control, 0 is off
    void store(); std::string restore(); std::string storedName();      // one remembered state to come back to. restore() returns what to tell the user
    std::string setupName(); std::vector<int> heldKeys(); std::vector<int> notesNow();
    float tele(int i) const { return telemetry[i].load(std::memory_order_relaxed); }
    float inputLevel() const { return level.load(std::memory_order_relaxed); }
    bool midiHere() const { return midiSeen.load(std::memory_order_relaxed); }
    bool lingering() const { return linger.load(std::memory_order_relaxed); }      // only the latch keeps the chord
    void letGoOfAll() { hold({}); let.store(true); }                               // let go of everything that is not pressed
    int uiW = UI_W, uiH = UI_H;
    // the sampler's recording
    struct Recording { std::string path, name; double seconds = 0; bool missing = false, cut = false; std::vector<float> peaks; };
    std::string loadSample(const std::string& path, bool byHand);      // returns what to tell the user. By hand: also finds the root note and switches to the sampler
    Recording recording(); int recordingVersion() const { return recVer.load(); }

    OBJ_METHODS(Plugin, SingleComponentEffect)
    DEFINE_INTERFACES
        DEF_INTERFACE(IMidiMapping)
    END_DEFINE_INTERFACES(SingleComponentEffect)
    REFCOUNT_METHODS(SingleComponentEffect)

  private:
    MainThread here;
    // shared between threads
    std::atomic<double> pv[NPAR]; std::atomic<uint32_t> pver{1}; std::atomic<Link> slots[NPAR][NSLOT]; std::atomic<uint32_t> mver{1}; std::atomic<float> srcNow[NSRC]; std::atomic<double> lfoNow[NLFO];
    std::atomic<float> telemetry[NP * TELE], level{0}; std::atomic<uint64_t> latch[2], current[2]; std::atomic<bool> midiSeen{false}, linger{false}, let{false};
    std::atomic<uint32_t> shaping{0};      // one bit per player whose filters the mouse is changing: what the host says about its place is old news then
    // What the song automates stays with the song when a whole setup arrives. The plugin can't ask the host, so it remembers what the song has moved. One bit per place in the host's list.
    // Live 12 tells more: automation comes at its exact sample, a hand on a knob always at the first one of a buffer. And when a song opens, it sends the automated ones and no others
    const bool live = inLive(); double stood = NAN;      // stood: where the song was in the last buffer, audio side
    // When Live is told that values have changed, it switches off all automation of the plugin, even where nothing is different. When told that titles have changed, it reads the values too, and the automation stays
    void readAgain() { if (componentHandler) componentHandler->restartComponent(live ? Steinberg::Vst::kParamTitlesChanged : Steinberg::Vst::kParamValuesChanged); }
    std::atomic<uint64_t> led{0}; std::atomic<double> ours[NHOST], oursAt[NHOST];      // the last value that came from here, and when. The host sends it back a little later
    static_assert(NHOST <= 64);
    void byHand(int ix, double norm) { if (const int k = placeInList(ix); k >= 0) { ours[k] = norm; oursAt[k] = uptime(); led &= ~(1ull << k); } }
    void allOurs() { for (int k = 0; k < NHOST; k++) { ours[k] = toNorm(def(hosted(k)), pv[hosted(k)]); oursAt[k] = -1e9; } }
    // interface side
    std::mutex nameLock; std::string name = "Full orchestra"; std::array<std::string, NUSER> names; std::atomic<uint32_t> uver{1};
    struct Stored { bool any = false; double v[NPAR]; std::string name, path; std::vector<Assigned> mod; std::array<std::string, NUSER> names; } kept;      // under nameLock
    Recording rec; std::atomic<int> recVer{1}; bool touching = false; std::vector<int> open; std::vector<std::pair<int, double>> turning;
    std::atomic<Sample*> incoming{nullptr}, outgoing{nullptr};      // a new recording for the audio thread, and the one it no longer needs
    // audio side
    Source src; SourceSet sst; Sample* playing = nullptr; Sample* next = nullptr; int done = 0; double outside = 1; bool rolling = false; uint64_t clicked[2] = {};
    double wheel = 0, range = 2, bent = 0, bend0 = 1, bend1 = 1;      // pitch bend: wheel from -1 to 1, range and bent in semitones, and the pitch factor at both ends of the block being filled
    std::unique_ptr<Orchestra> eng; Listener ear; Settings st; uint32_t seen = 0; int source = kAuto; bool sustain = false, ready = false, keep = true, hushed = false;
    Modulator mod; LfoSet lfo[NLFO]; double base[NPAR], norm[NPAR], cur[NPAR], beat = 0; int target[NPAR], targets = 0; Links plan[NPAR]; uint32_t mseen = 0; bool onBeat = false;      // base: as set, norm: the same from 0 to 1, cur: with modulation. plan: what moves target number i
    float inL[MAXBLOCK], inR[MAXBLOCK], outL[MAXBLOCK], outR[MAXBLOCK]; int fill = 0, N = 64;
    static constexpr int KEYS = 16; bool down[KEYS][128], pedal[128];      // per MIDI channel
    bool caught[128]; double gone[128];      // latch: notes that stay after the keys are let go, and how long each has been let go
    NoteList want, entered; double since = 0; double shrink = 0, midiAge = 0, silence = 0;

    void showNames(std::array<std::string, NUSER> to);      // takes them over and tells the host
    void fillSlots(const std::vector<Assigned>& changes, bool all);
    void put(int ix, double plain) { pv[ix].store(plain, std::memory_order_relaxed); pver.fetch_add(1, std::memory_order_release); }
    void note(int ch, int pitch, bool on, double vel);
    void event(const Steinberg::Vst::Event& e);
    void inside();                                      // let the synth or sampler play up to the current sample
    // Which keys the synth or sampler plays: pressed, clicked in the window, or kept by the latch
    bool sounding(int n) const { return held(n) || (clicked[n / 64] >> (n % 64) & 1) || (keep && caught[n]); }
    void unlatch() { for (int n = 0; n < 128; n++) if (!held(n)) caught[n] = false; }
    void refresh();                                     // pick up what changed in the window, the host or the sampler
    void apply();                                       // settings plus modulation, for the engine and the synth or sampler
    void block();
    void play(int n, double vel, int at);                // a note for the synth or sampler, at samples into the block
    void turnWheel(double to) { wheel = std::fabs(to) < 5e-4 ? 0 : to; }      // its middle is not exactly in the middle
    void nextBend();
    void refit(int player);                             // Up/Down after its filters changed
    void set(int ix, double norm) { SingleComponentEffect::setParamNormalized(idOf(ix), norm); }      // only this one, without moving others along
    bool held(int n) const { bool h = pedal[n]; for (int k = 0; k < KEYS && !h; k++) h = down[k][n]; return h; }
    void letGo() { if (!sustain) std::memset(pedal, 0, sizeof pedal); }
    void follow();
};

}  // namespace fo
