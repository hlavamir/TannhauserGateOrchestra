#pragma once
#include "detect.h"
#include "params.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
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
    double shown(int ix) { return toPlain(def(ix), getParamNormalized(idOf(ix))); }
    void edit(const std::vector<std::pair<int, double>>& changes, bool bulk, const std::string& name);
    void touch(bool down);
    void hold(const std::vector<int>& notes);
    void turn(int ix, double plain);                    // a hardware control moved
    void settle(double now);                            // finish hardware gestures that have come to rest
    std::string keyboard(); void setKeyboard(const std::string& k);      // "auto", "off" or a MIDI input
    void store(); std::string restore(); std::string storedName();      // one remembered state to come back to. restore() returns what to tell the user
    bool wantPanel = true;
    bool handled = false;                               // something on the Launch Control was moved; the window sets this back
    int picked = -1;                                    // player last touched on the Launch Control; the window selects it and sets this back
    void keyIn(uint8_t status, uint8_t a, uint8_t b);   // from the MIDI thread
    std::string setupName(); std::vector<int> heldKeys(); std::vector<int> notesNow();
    float tele(int i) const { return telemetry[i].load(std::memory_order_relaxed); }
    float inputLevel() const { return level.load(std::memory_order_relaxed); }
    bool midiHere() const { return midiSeen.load(std::memory_order_relaxed); }
    bool lingering() const { return linger.load(std::memory_order_relaxed); }      // only the latch keeps the chord
    void letGoOfAll() { hold({}); let.store(true); }                               // let go of everything that is not pressed
    bool direct() const { return viaKeys.load(std::memory_order_relaxed); }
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
    // shared between threads
    std::atomic<double> pv[NPAR]; std::atomic<uint32_t> pver{1};
    std::atomic<float> telemetry[NP * TELE], level{0}; std::atomic<uint64_t> latch[2], current[2]; std::atomic<bool> midiSeen{false}, viaKeys{false}, linger{false}, let{false};
    std::atomic<uint32_t> keyBuf[256], keyW{0}, keyR{0};      // keyboard to audio thread
    // interface side
    std::mutex nameLock; std::string name = "Full orchestra"; std::string kb = "off";      // the notes come from the track; a direct line to the keyboard as well would double them
    struct Stored { bool any = false; double v[NPAR]; std::string name, path; } kept;      // under nameLock
    Recording rec; std::atomic<int> recVer{1}; bool touching = false; std::vector<int> open; std::vector<std::pair<int, double>> turning;
    std::atomic<Sample*> incoming{nullptr}, outgoing{nullptr};      // a new recording for the audio thread, and the one it no longer needs
    // audio side
    Source src; SourceSet sst; Sample* playing = nullptr; Sample* next = nullptr; int done = 0; double outside = 1; bool rolling = false; uint64_t clicked[2] = {}; int64_t clock = 0, struck[128]; int8_t striker[128];
    double wheel = 0, range = 2, bent = 0, bend0 = 1, bend1 = 1;      // pitch bend: wheel from -1 to 1, range and bent in semitones, and the pitch factor at both ends of the block being filled
    std::unique_ptr<Orchestra> eng; Listener ear; Settings st; uint32_t seen = 0; int source = kAuto; bool sustain = false, foot = false, ready = false, keep = true, hushed = false;
    float inL[MAXBLOCK], inR[MAXBLOCK], outL[MAXBLOCK], outR[MAXBLOCK]; int fill = 0, N = 128;
    static constexpr int KEYS = 16; bool down[17][128], pedal[128];      // 16 channels from the host, then the keyboard
    bool caught[128]; double gone[128];      // latch: notes that stay after the keys are let go, and how long each has been let go
    NoteList want, entered; double since = 0; double shrink = 0, midiAge = 0, silence = 0;

    void put(int ix, double plain) { pv[ix].store(plain, std::memory_order_relaxed); pver.fetch_add(1, std::memory_order_release); }
    void note(int ch, int pitch, bool on, double vel);
    void event(const Steinberg::Vst::Event& e);
    void inside();                                      // let the synth or sampler play up to the current sample
    // Which keys the synth or sampler plays: pressed, clicked in the window, or kept by the latch
    bool sounding(int n) const { return held(n) || (clicked[n / 64] >> (n % 64) & 1) || (keep && caught[n]); }
    void unlatch() { for (int n = 0; n < 128; n++) if (!held(n)) caught[n] = false; }
    void refresh();                                     // pick up what changed in the window, the host or the sampler
    void block();
    void play(int n, double vel, int at);                // a note for the synth or sampler, at samples into the block
    void turnWheel(double to) { wheel = std::fabs(to) < 5e-4 ? 0 : to; }      // its middle is not exactly in the middle
    void nextBend();
    void keys();
    bool held(int n) const { bool h = pedal[n]; for (int k = 0; k <= KEYS && !h; k++) h = down[k][n]; return h; }
    void letGo() { if (!sustain && !foot) std::memset(pedal, 0, sizeof pedal); }
    void follow();
};

}  // namespace fo
