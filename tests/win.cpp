// What only exists on Windows, apart from the window (window.cpp): reading recordings, and living in a host.
//   wintest recordings <folder>      makes recordings of every kind there and loads them
//   wintest plugin <plugin.vst3> <folder>      sound, sampler, several plugins from several threads, unloading
#include "../src/params.h"
#include "../src/aiff.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <windows.h>
#include <shellapi.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <chrono>
#include <cstdio>
#include <functional>
#include <sstream>
#include <thread>
using namespace Steinberg; using namespace Steinberg::Vst; using namespace fo; using Microsoft::WRL::ComPtr;

static int fails = 0;
#define CHECK(ok, ...) do { const bool k_ = (ok); std::printf("%s  ", k_ ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!k_) fails++; } while (0)
static double db(double x) { return 20 * std::log10(x + 1e-12); }
static std::wstring wide(const std::string& s) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }

// ---------------------------------------------------------------- recordings
static double tone(int c, double t) { return std::min(1., t / .05) * (c == 0 ? .8 * std::sin(TAU * (300 + 200 * t) * t) : c == 1 ? .4 * std::sin(TAU * (500 + 150 * t) * t) : .9); }      // fades in: compressed files overshoot where a sound starts suddenly, and are then turned down. Two rising tones, and something loud where a third channel would be
static std::vector<float> made(int rate, int ch, double secs) { std::vector<float> v; for (int i = 0; i < (int)(rate * secs); i++) for (int c = 0; c < ch; c++) v.push_back((float)tone(c, (double)i / rate)); return v; }
static bool save(const std::string& path, const std::string& b) { FILE* f = _wfopen(wide(path).c_str(), L"wb"); if (!f) return false; const bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size(); return std::fclose(f) == 0 && ok; }
static std::string slurp(const std::string& path) { std::string s; if (FILE* f = _wfopen(wide(path).c_str(), L"rb")) { char b[4096]; for (size_t n; (n = std::fread(b, 1, sizeof b, f)) > 0;) s.append(b, n); std::fclose(f); } return s; }
static void num(std::string& s, uint32_t v, int bytes, bool big = false) { for (int i = 0; i < bytes; i++) s += (char)(v >> 8 * (big ? bytes - 1 - i : i)); }
static std::string wav(const std::vector<float>& v, int rate, int ch, int bits) {      // 32: floating point
    std::string d, s = "RIFF"; for (float x : v) { if (bits == 32) { uint32_t u; std::memcpy(&u, &x, 4); num(d, u, 4); } else num(d, (uint32_t)(int32_t)std::lround(x * ((1 << (bits - 1)) - 1)), bits / 8); }
    const bool ext = ch > 2; num(s, (uint32_t)(20 + (ext ? 40 : 16) + 8 + d.size()), 4); s += "WAVEfmt "; num(s, ext ? 40 : 16, 4); num(s, ext ? 0xfffe : bits == 32 ? 3 : 1, 2); num(s, ch, 2); num(s, rate, 4); num(s, rate * ch * bits / 8, 4); num(s, ch * bits / 8, 2); num(s, bits, 2);
    if (ext) { num(s, 22, 2); num(s, bits, 2); num(s, 0x3f, 4); num(s, bits == 32 ? 3 : 1, 4); num(s, 0x00100000, 4); num(s, 0xaa000080, 4); num(s, 0x719b3800, 4); }
    s += "data"; num(s, (uint32_t)d.size(), 4); return s + d;
}
static std::string aiff(const std::vector<float>& v, int rate, int ch, int bits, const std::string& kind = "", bool backwards = false) {      // kind: AIFF-C. backwards: the sound comes before its description
    const bool real = kind[0] == 'f' || kind[0] == 'F'; std::string d, c, p, s; const int w = bits / 8;
    for (float x : v) { if (real && w == 8) { const double y = x; uint64_t u; std::memcpy(&u, &y, 8); num(d, (uint32_t)(u >> 32), 4, true); num(d, (uint32_t)u, 4, true); } else if (real) { uint32_t u; std::memcpy(&u, &x, 4); num(d, u, 4, true); } else num(d, (uint32_t)(int32_t)std::llround((double)x * (double)((1ll << (bits - 1)) - 1)), w, kind != "sowt"); }
    num(c, ch, 2, true); num(c, (uint32_t)(v.size() / ch), 4, true); num(c, bits, 2, true); int e = 0; const uint64_t m = (uint64_t)std::ldexp(std::frexp((double)rate, &e), 64); num(c, 16382 + e, 2, true); num(c, (uint32_t)(m >> 32), 4, true); num(c, (uint32_t)m, 4, true); if (!kind.empty()) { c += kind; num(c, 0, 2); }
    const auto part = [](const char* n, const std::string& x) { std::string o = n; num(o, (uint32_t)x.size(), 4, true); o += x; if (x.size() & 1) o += '\0'; return o; };
    const std::string comm = part("COMM", c), ssnd = part("SSND", std::string(8, '\0') + d); p = kind.empty() ? "AIFF" : "AIFC"; p += part("NAME", "odd"); p += backwards ? ssnd + comm : comm + ssnd; s = part("FORM", p); return s;
}
static bool encode(const std::string& path, const GUID& sub, const GUID& box, const std::vector<float>& v, int rate, int ch) {      // with the encoders of Windows
    ComPtr<IMFCollection> all; if (FAILED(MFTranscodeGetAudioOutputAvailableTypes(sub, MFT_ENUM_FLAG_ALL, nullptr, &all))) return false;
    ComPtr<IMFMediaType> best; UINT32 most = 0; DWORD n = 0; all->GetElementCount(&n);
    for (DWORD i = 0; i < n; i++) { ComPtr<IUnknown> u; ComPtr<IMFMediaType> t; all->GetElement(i, &u); u.As(&t); UINT32 r = 0, c = 0, b = 0, w = 16, kind = 0; t->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &r); t->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &c); t->GetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, &b); t->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &w); t->GetUINT32(MF_MT_AAC_PAYLOAD_TYPE, &kind); if ((int)r == rate && (int)c == ch && b >= most && w <= 16 && !kind) { most = b; best = t; } }
    ComPtr<IMFAttributes> a; ComPtr<IMFSinkWriter> w; ComPtr<IMFMediaType> in; DWORD s; if (!best || FAILED(MFCreateAttributes(&a, 1)) || FAILED(a->SetGUID(MF_TRANSCODE_CONTAINERTYPE, box)) || FAILED(MFCreateSinkWriterFromURL(wide(path).c_str(), nullptr, a.Get(), &w)) || FAILED(w->AddStream(best.Get(), &s))) return false;
    MFCreateMediaType(&in); in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); in->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate); in->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, ch); in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, ch * 2); in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * ch * 2);
    if (FAILED(w->SetInputMediaType(s, in.Get(), nullptr)) || FAILED(w->BeginWriting())) return false;
    for (size_t at = 0; at < v.size();) {
        const size_t k = std::min<size_t>(v.size() - at, 4096 * (size_t)ch); ComPtr<IMFMediaBuffer> b; ComPtr<IMFSample> q; BYTE* d; MFCreateMemoryBuffer((DWORD)k * 2, &b); b->Lock(&d, nullptr, nullptr); for (size_t i = 0; i < k; i++) ((int16_t*)d)[i] = (int16_t)std::lround(v[at + i] * 32767); b->Unlock(); b->SetCurrentLength((DWORD)k * 2);
        MFCreateSample(&q); q->AddBuffer(b.Get()); q->SetSampleTime((LONGLONG)(at / ch * 1e7 / rate)); q->SetSampleDuration((LONGLONG)(k / ch * 1e7 / rate)); if (FAILED(w->WriteSample(s, q.Get()))) return false; at += k;
    }
    return SUCCEEDED(w->Finalize());
}
// Is this the recording made above? late: samples in front of it. off: what differs, in dB against the sound itself
static bool same(const Sample& s, int rate, int ch, double secs, double limit, int& late, double& off, double& g) {
    const auto want = [&](int c, int i) { return i < 0 || i >= (int)(rate * secs) ? 0. : .5 * tone(ch > 1 ? c : 0, (double)i / rate); }; const int a = rate / 2, n = 4000; late = 0; off = 99; if (s.sr != rate || (int)s.l.size() < rate * secs * .95) return false;
    double least = 1e9; for (int d = -3000; d <= 3000; d++) { double e = 0; for (int i = a; i < a + n; i += 3) { const double q = s.l[(size_t)(i + d)] - want(0, i); e += q * q; } if (e < least) { least = e; late = d; } }
    double e = 0, p = 0, x = 0, y = 0; for (int i = a; i < (int)(rate * (secs - .5)); i++) { x += s.l[(size_t)(i + late)] * want(0, i); y += want(0, i) * want(0, i); } g = x / y;      // peaks move a little when a sound is compressed, and with them the loudness
    for (int i = a; i < (int)(rate * (secs - .5)); i++) for (int c = 0; c < 2; c++) { const double w = g * want(c, i), q = (c ? s.r : s.l)[(size_t)(i + late)] - w; e += q * q; p += w * w; }
    off = 10 * std::log10(e / p + 1e-20); return off < limit && std::fabs(g - 1) < .05;
}
static int recordings(const std::string& dir) {
    CreateDirectoryW(wide(dir).c_str(), nullptr); const auto at = [&](const std::string& n) { return dir + "\\" + n; };
    const auto loads = [&](const std::string& name, int rate, int ch, double secs, double limit) {
        Sample s; bool cut = true; const auto t = std::chrono::steady_clock::now(); const bool ok = loadAudio(at(name), s, cut); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); int late = 0; double off = 0, top = 0, g = 0; const bool eq = ok && same(s, rate, ch, secs, limit, late, off, g);
        for (float x : s.l) top = std::max(top, (double)std::fabs(x)); for (float x : s.r) top = std::max(top, (double)std::fabs(x));
        CHECK(ok && eq && !cut && std::fabs(top - .4) < 1e-6, "%-34s %6.0f Hz, %d samples (%+d), starts %d late, differs by %.0f dB, peak %.3f, loudness %.3f, %.0f ms", name.c_str(), s.sr, (int)s.l.size(), (int)s.l.size() - (int)(rate * secs), late, off, top, g, ms);
    };
    const double S = 3;
    for (int bits : {16, 24, 32}) { const std::string n = "stereo " + std::to_string(bits) + ".wav"; save(at(n), wav(made(48000, 2, S), 48000, 2, bits)); loads(n, 48000, 2, S, bits == 16 ? -80 : -110); }
    for (int rate : {8000, 44100, 96000, 192000}) { const std::string n = "mono " + std::to_string(rate) + ".wav"; save(at(n), wav(made(rate, 1, S), rate, 1, 24)); loads(n, rate, 1, S, -110); }
    save(at("six channels.wav"), wav(made(48000, 6, S), 48000, 6, 16)); loads("six channels.wav", 48000, 6, S, -80);
    const std::string umlaut = "Tannh\xc3\xa4user Gr\xc3\xb6\xc3\x9f" "e \xe2\x99\xab 100% #1.wav"; save(at(umlaut), wav(made(44100, 2, S), 44100, 2, 16)); loads(umlaut, 44100, 2, S, -80);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); MFStartup(MF_VERSION);
    const struct { const char* name; GUID sub, box; double limit; } kinds[] = {{"flac", MFAudioFormat_FLAC, MFTranscodeContainerType_FLAC, -80}, {"mp3", MFAudioFormat_MP3, MFTranscodeContainerType_MP3, -25}, {"m4a", MFAudioFormat_AAC, MFTranscodeContainerType_MPEG4, -25}};
    for (auto& k : kinds) for (int rate : {44100, 48000}) { const std::string n = std::to_string(rate) + "." + k.name; const bool ok = encode(at(n), k.sub, k.box, made(rate, 2, S), rate, 2); if (!ok) CHECK(false, "Windows could not make %s", n.c_str()); else loads(n, rate, 2, S, k.limit); }
    { std::string deep = dir; while (deep.size() < 300) { deep += "\\a folder with quite a long name"; CreateDirectoryW((L"\\\\?\\" + wide(deep)).c_str(), nullptr); } deep += "\\deep.wav"; const std::string b = wav(made(48000, 1, 1), 48000, 1, 16); HANDLE f = CreateFileW((L"\\\\?\\" + wide(deep)).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(f, b.data(), (DWORD)b.size(), &n, nullptr); CloseHandle(f); Sample s; bool cut; CHECK(loadAudio(deep, s, cut), "a path of %d letters", (int)deep.size()); }
    { save(at("long.wav"), wav(made(8000, 1, 125), 8000, 1, 16)); Sample s; bool cut = false; const bool ok = loadAudio(at("long.wav"), s, cut); CHECK(ok && cut && s.l.size() == 960000, "of 125 seconds the first %.3f are used", s.l.size() / s.sr); }
    { const std::string b = slurp(at("48000.mp3")); save(at("half.mp3"), b.substr(0, b.size() / 2)); Sample s; bool cut; const bool ok = loadAudio(at("half.mp3"), s, cut); CHECK(ok && s.l.size() > 48000, "half a file gives its beginning, %.2f s", s.l.size() / s.sr); }
    const struct { const char* name; int rate, ch, bits; const char* kind; bool backwards; double limit; } apple[] = {{"8.aiff", 44100, 2, 8, "", false, -35}, {"16.aif", 44100, 2, 16, "", false, -80}, {"24.aiff", 48000, 2, 24, "", true, -110}, {"32.aiff", 96000, 1, 32, "", false, -110}, {"six.aiff", 48000, 6, 16, "", false, -80}, {"none.aifc", 44100, 2, 16, "NONE", false, -80}, {"sowt.aiff", 44100, 2, 16, "sowt", false, -80}, {"sowt 24.aiff", 192000, 2, 24, "sowt", false, -110}, {"fl32.aifc", 48000, 2, 32, "fl32", false, -110}, {"fl64.aifc", 48000, 1, 64, "fl64", true, -110}, {"Gr\xc3\xb6\xc3\x9f" "e.aif", 44100, 2, 24, "", false, -110}};
    for (auto& k : apple) { save(at(k.name), aiff(made(k.rate, k.ch, S), k.rate, k.ch, k.bits, k.kind, k.backwards)); loads(k.name, k.rate, k.ch, S, k.limit); }
    { save(at("long.aiff"), aiff(made(8000, 1, 125), 8000, 1, 16)); Sample s; bool cut = false; const bool ok = loadAudio(at("long.aiff"), s, cut); CHECK(ok && cut && s.l.size() == 960000, "of 125 seconds of AIFF the first %.3f are used", s.l.size() / s.sr); }
    { const std::string b = aiff(made(44100, 2, S), 44100, 2, 16); save(at("half.aiff"), b.substr(0, b.size() / 2)); Sample s; bool cut; CHECK(loadAudio(at("half.aiff"), s, cut) && s.l.size() > 60000 && !cut, "half an AIFF gives its beginning, %.2f s", s.l.size() / s.sr); save(at("packed.aifc"), aiff(made(44100, 2, 1), 44100, 2, 16, "ima4")); }
    {   // damaged in every way: what comes out must never be more than what is there
        const std::string kinds2[] = {aiff(made(8000, 2, .1), 8000, 2, 16), aiff(made(8000, 1, .1), 8000, 1, 64, "fl64", true)}; Rng r; int bad = 0, read = 0;
        for (int i = 0; i < 40000; i++) { std::string b = kinds2[i & 1]; const size_t head = i & 2 ? 90 : b.size(); for (int k = 1 + (int)(r() * 4); k--;) b[(size_t)(r() * (double)head)] = (char)(r() < .4 ? 255 : r() * 256); if (r() < .3) b.resize((size_t)(r() * (double)b.size())); std::istringstream in(b); Sample s; bool cut = false; if (readAiff(in, s, cut)) { read++; bad += s.l.size() > b.size() || s.l.size() != s.r.size(); for (float x : s.l) bad += !std::isfinite(x); } }
        CHECK(!bad, "40000 damaged AIFF files, %d of them still readable", read); }
    save(at("noise.wav"), std::string(5000, 'x')); save(at("empty.wav"), ""); { const std::string b = slurp(at("48000.m4a")); save(at("half.m4a"), b.substr(0, b.size() / 2)); } save(at("header only.wav"), wav({}, 48000, 2, 16)); save(at("silent.wav"), wav(std::vector<float>(96000), 48000, 2, 16));
    for (const char* n : {"packed.aifc", "noise.wav", "empty.wav", "header only.wav", "silent.wav", "not there.wav", "", "not text \xff.wav"}) { Sample s; bool cut = true; CHECK(!loadAudio(at(n), s, cut) && !cut, "refused: %s", *n ? n : "a folder"); }
    { Sample s; bool cut; std::printf("      half an M4A: %s\n", loadAudio(at("half.m4a"), s, cut) ? "gives its beginning" : "refused"); CHECK(!loadAudio("", s, cut), "refused: no path"); }
    { int bad = 0; std::thread t([&] { Sample s; bool cut; for (int i = 0; i < 20; i++) bad += !loadAudio(at("44100.mp3"), s, cut); }); t.join(); CHECK(!bad, "on a thread that knows nothing of COM, twenty times"); }
    MFShutdown(); CoUninitialize(); return fails;
}

// ---------------------------------------------------------------- the plugin
static HostApplication app;
struct Inst {
    IPtr<IComponent> c; FUnknownPtr<IAudioProcessor> p{nullptr};
    explicit Inst(VST3::Hosting::Module& m) { for (auto& i : m.getFactory().classInfos()) if (i.category() == kVstAudioEffectClass) { c = m.getFactory().createInstance<IComponent>(i.ID()); break; } p = FUnknownPtr<IAudioProcessor>(c.get()); c->initialize(&app); ProcessSetup s{kRealtime, kSample32, 512, 48000}; p->setupProcessing(s); c->activateBus(kAudio, kOutput, 0, true); c->activateBus(kEvent, kInput, 0, true); }
    ~Inst() { c->terminate(); }
    uint32 users() { const uint32 n = c->addRef(); c->release(); return n; }
    double level(double secs, int note) {      // plays one note and measures it, in dB. Not a number: something is broken
        double e = 0; int n = 0; for (int k = 0; k < (int)(secs * 48000 / 512); k++) {
            float l[512] = {}, r[512] = {}, *ch[2] = {l, r}; AudioBusBuffers out; out.numChannels = 2; out.silenceFlags = 0; out.channelBuffers32 = ch; EventList ev; ParameterChanges pc, po;
            if (!k) for (int i : {0, 7, 12}) { Event x = {}; x.type = Event::kNoteOnEvent; x.noteOn.pitch = (int16)(note + i); x.noteOn.velocity = .8f; x.noteOn.noteId = -1; ev.addEvent(x); }
            ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = 512; d.numOutputs = 1; d.outputs = &out; d.inputEvents = &ev; d.inputParameterChanges = &pc; d.outputParameterChanges = &po; p->process(d);
            for (int i = 0; i < 512; i++, n++) { if (!std::isfinite(l[i]) || !std::isfinite(r[i]) || std::fabs(l[i]) > 1.01f || std::fabs(r[i]) > 1.01f) return NAN; e += l[i] * l[i] + r[i] * r[i]; }
        }
        return db(std::sqrt(e / n / 2));
    }
};
static void pump() { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
static bool window() { DWORD id = 0; for (HWND w = nullptr; (w = FindWindowExW(HWND_MESSAGE, w, L"Tannhauser Gate Orchestra main thread", nullptr)) != nullptr;) { GetWindowThreadProcessId(w, &id); if (id == GetCurrentProcessId()) return true; } return false; }      // only ours: other programs may have the plugin open, too
static void elsewhere(const std::function<void()>& f) { std::thread(f).join(); }
static int plugin(const std::string& path, const std::string& dir) {
    std::string error; const auto open = [&] { auto m = VST3::Hosting::Module::create(path, error); if (!m) { std::printf("FAIL  %s\n", error.c_str()); std::exit(1); } return m; };
    const auto loaded = [] { return GetModuleHandleW(L"Tannhauser Gate Orchestra.vst3") != nullptr; };
    { auto m = open(); Inst a(*m); a.c->setActive(true); const double v = a.level(4, 48); CHECK(v > -50 && v < -3, "a chord sounds, %.1f dB", v);
      const FUnknownPtr<IEditController> e(a.c); const IPtr<IPlugView> w = owned(e->createView(ViewType::kEditor)); CHECK(w && w->isPlatformTypeSupported(kPlatformTypeHWND) == kResultTrue && w->isPlatformTypeSupported(kPlatformTypeNSView) != kResultTrue, "it has a window for Windows, made and never opened. More about it in window.cpp"); }
    { auto m = open(); Inst a(*m); MemoryStream s; a.c->getState(&s); std::string b(s.getData(), (size_t)s.getSize()); const auto at = [&](size_t i) { int32 v; std::memcpy(&v, &b[i], 4); return v; };      // the same state, but with the sampler and a recording
      const std::string rec = dir + "\\Tannh\xc3\xa4user.wav"; CreateDirectoryW(wide(dir).c_str(), nullptr); save(rec, wav(made(48000, 2, 3), 48000, 2, 16)); const double smp = kSampler; size_t i = 12; for (int n = at(8); n--; i += 12) if (at(i) == (int32)idOf(mSound)) std::memcpy(&b[i + 4], &smp, 8);
      i += 4 + at(i); i += 4 + 4 * at(i); i += 8; i += 4 + at(i); i += 4; std::string len; num(len, (uint32_t)rec.size(), 4); b.replace(i, 4 + at(i), len + rec);
      MemoryStream t(b.data(), (TSize)b.size()); CHECK(a.c->setState(&t) == kResultOk, "a song with a recording opens"); a.c->setActive(true); const double v = a.level(3, 55); CHECK(v > -50 && v < -3, "the recording sounds, %.1f dB", v);
      MemoryStream u; a.c->getState(&u); CHECK(std::string(u.getData(), (size_t)u.getSize()).find(rec) != std::string::npos, "and its path is saved, umlaut included"); a.c->setActive(false); }
    CHECK(!loaded() && !window(), "unloaded, nothing left");
    { auto m = open(); { std::vector<std::unique_ptr<Inst>> v; for (int i = 0; i < 4; i++) v.push_back(std::make_unique<Inst>(*m)); const uint32 n = v[2]->users(); CHECK(window(), "four plugins share one hidden window");
        elsewhere([&] { for (auto& x : v) x->c->setActive(true); }); const uint32 waiting = v[2]->users(); pump(); CHECK(waiting == n + 1 && v[2]->users() == n, "what another thread hands over is done by the main thread");
        v.erase(v.begin()); elsewhere([&] { v[1]->c->setActive(false); }); pump(); CHECK(v[1]->users() == n, "still, after the first one has gone"); v.erase(v.begin() + 1); v.push_back(std::make_unique<Inst>(*m)); elsewhere([&] { v.back()->c->setActive(true); }); pump(); CHECK(v.back()->users() == n, "still, with a new one"); while (!v.empty()) v.erase(v.begin()); }
      CHECK(!window(), "the last one takes the window along"); { Inst a(*m); a.c->setActive(true); CHECK(window(), "the next one makes a new one"); } }
    CHECK(!loaded() && !window(), "unloaded, nothing left");
    int bad = 0; for (int i = 0; i < 30; i++) { { auto m = open(); Inst a(*m), b(*m); elsewhere([&] { a.c->setActive(true); b.c->setActive(true); a.c->setActive(false); }); } bad += loaded() || window(); pump(); } CHECK(!bad, "unloaded thirty times with jobs still waiting");
    { auto m = open(); elsewhere([&] { Inst a(*m); a.c->setActive(true); }); Inst b(*m); const uint32 n = b.users(); elsewhere([&] { b.c->setActive(true); }); pump(); CHECK(b.users() == n, "tried on one thread first, then used on another"); }
    CHECK(!loaded() && !window(), "unloaded, nothing left");
    { auto m = open(); auto a = std::make_unique<Inst>(*m); a->c->setActive(true); elsewhere([&] { a.reset(); }); pump(); CHECK(!window(), "the last one goes on another thread"); { Inst b(*m); CHECK(window(), "and a new one still works"); } } pump(); CHECK(!window(), "no window left");
    return fails;
}

int main() {
    int n = 0; wchar_t** w = CommandLineToArgvW(GetCommandLineW(), &n); std::vector<std::string> a; for (int i = 1; i < n; i++) { std::string s((size_t)WideCharToMultiByte(CP_UTF8, 0, w[i], -1, nullptr, 0, nullptr, nullptr) - 1, 0); WideCharToMultiByte(CP_UTF8, 0, w[i], -1, s.data(), (int)s.size() + 1, nullptr, nullptr); a.push_back(s); }
    SetConsoleOutputCP(CP_UTF8); const int r = a.size() == 2 && a[0] == "recordings" ? recordings(a[1]) : a.size() == 3 && a[0] == "plugin" ? plugin(a[1], a[2]) : 2; std::printf("%d failed\n", r); return r;
}
