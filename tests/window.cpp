// The plugin's window on Windows, in a small host of its own. It looks into the page through the browser's debugging port.
//   windowtest <plugin.vst3> <folder> <what>      what: basics, sizes, closing, many, load, drag, corner, again, bighost, setups, octave, led, ledlive, picture, aware and unaware (both at once)
// Its windows lie on top, but never take the focus.
#include "../src/params.h"
#include "../src/json.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <windows.h>
#include <intrin.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <ole2.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <set>
#include <thread>
using namespace Steinberg; using namespace Steinberg::Vst; using namespace fo; using Microsoft::WRL::ComPtr;
#pragma comment(lib, "windowscodecs")

static int fails = 0;
#define CHECK(ok, ...) do { const bool k_ = (ok); std::printf("%s  ", k_ ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); std::fflush(stdout); if (!k_) fails++; } while (0)
static std::wstring wide(const std::string& s) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }
static std::string narrow(const std::wstring& w) { std::string s((size_t)WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), (int)s.size(), nullptr, nullptr); return s; }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string quoted(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n') o += "\\n"; else o += c; } return o + "\""; }

// ---------------------------------------------------------------- the host
struct Key { UINT m; UINT k; }; static std::vector<Key> keys; static std::vector<std::string> opened; static HWND lastTop = nullptr;
static void pump(double secs = 0) { const double end = now() + secs; do { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST && m.message != WM_CHAR && m.hwnd == lastTop) keys.push_back({m.message, (UINT)m.wParam}); DispatchMessageW(&m); } if (secs > 0) MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT); } while (now() < end); }
static bool until(const std::function<bool()>& f, double secs) { for (const double end = now() + secs; now() < end; pump(.01)) if (f()) return true; return f(); }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_COPYDATA) { const auto* d = (COPYDATASTRUCT*)b; opened.push_back(narrow(std::wstring((const wchar_t*)d->lpData, d->cbData / 2))); return 1; } return DefWindowProcW(w, m, a, b); }
static HostApplication app;
struct Host : IPlugFrame {
    IPtr<IComponent> c; FUnknownPtr<IAudioProcessor> p{nullptr}; IPtr<IPlugView> view; HWND top = nullptr, in = nullptr; std::atomic<bool> playing{false}; std::thread audio; std::atomic<int> late{0}; int asked = 0;
    explicit Host(VST3::Hosting::Module& m) { for (auto& i : m.getFactory().classInfos()) if (i.category() == kVstAudioEffectClass) { c = m.getFactory().createInstance<IComponent>(i.ID()); break; } p = FUnknownPtr<IAudioProcessor>(c.get()); c->initialize(&app); ProcessSetup s{kRealtime, kSample32, 512, 48000}; p->setupProcessing(s); c->activateBus(kAudio, kOutput, 0, true); c->activateBus(kEvent, kInput, 0, true); c->setActive(true); }
    ~Host() { play(false); close(); c->setActive(false); c->terminate(); }
    bool open(float scale = 1, int x = 20, int y = 20) {
        view = owned(FUnknownPtr<IEditController>(c.get())->createView(ViewType::kEditor)); if (!view) return false; view->setFrame(this); if (const FUnknownPtr<IPlugViewContentScaleSupport> s(view.get()); s && scale > 0) s->setContentScaleFactor(scale);
        WNDCLASSW k = {}; k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(nullptr); k.lpszClassName = L"windowtest"; k.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); RegisterClassW(&k);
        ViewRect r; view->getSize(&r); lastTop = top = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"windowtest", L"Window test", WS_POPUP | WS_CLIPCHILDREN, x, y, r.getWidth(), r.getHeight(), nullptr, nullptr, k.hInstance, nullptr);
        in = CreateWindowExW(0, L"windowtest", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, r.getWidth(), r.getHeight(), top, nullptr, k.hInstance, nullptr); ShowWindow(top, SW_SHOWNOACTIVATE); return view->attached(in, kPlatformTypeHWND) == kResultTrue;
    }
    void close() { if (view) { view->removed(); view->setFrame(nullptr); view = nullptr; } if (top) { DestroyWindow(top); top = in = nullptr; } }
    void size(int w, int h) { ViewRect r(0, 0, w, h); view->checkSizeConstraint(&r); SetWindowPos(top, nullptr, 0, 0, r.getWidth(), r.getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); SetWindowPos(in, nullptr, 0, 0, r.getWidth(), r.getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); view->onSize(&r); }
    ViewRect rect() { ViewRect r; view->getSize(&r); return r; }
    HWND root() { return GetWindow(in, GW_CHILD); }
    tresult PLUGIN_API resizeView(IPlugView* v, ViewRect* r) override { asked++; SetWindowPos(top, nullptr, 0, 0, r->getWidth(), r->getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); SetWindowPos(in, nullptr, 0, 0, r->getWidth(), r->getHeight(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); return v->onSize(r); }
    tresult PLUGIN_API queryInterface(const TUID, void** o) override { *o = nullptr; return kNoInterface; } uint32 PLUGIN_API addRef() override { return 2; } uint32 PLUGIN_API release() override { return 1; }
    void play(bool on) {      // chords, as fast as a sound card would ask for them
        if (on == playing) return; playing = on; if (!on) { audio.join(); return; }
        audio = std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); const int CH[4][3] = {{48, 55, 63}, {44, 51, 60}, {41, 53, 56}, {43, 50, 58}}; const double t0 = now(); for (int k = 0; playing; k++) {
            float l[512] = {}, r[512] = {}, *ch[2] = {l, r}; AudioBusBuffers out; out.numChannels = 2; out.silenceFlags = 0; out.channelBuffers32 = ch; EventList ev; ParameterChanges pc, po;
            if (k % 280 == 0) for (int on2 : {0, 1}) for (int n : CH[(k / 280 + 3 + on2) % 4]) { Event e = {}; e.type = on2 ? Event::kNoteOnEvent : Event::kNoteOffEvent; if (on2) { e.noteOn.pitch = (int16)n; e.noteOn.velocity = .8f; e.noteOn.noteId = -1; } else { e.noteOff.pitch = (int16)n; e.noteOff.noteId = -1; } if (on2 || k) ev.addEvent(e); }
            ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = 512; d.numOutputs = 1; d.outputs = &out; d.inputEvents = &ev; d.inputParameterChanges = &pc; d.outputParameterChanges = &po; const double t = now(); p->process(d); if (now() - t > 512 / 48000.) late++;
            const double wait = t0 + (k + 1) * 512 / 48000. - now(); if (wait > 0) std::this_thread::sleep_for(std::chrono::duration<double>(wait)); } });
    }
};

// ---------------------------------------------------------------- the page, through the debugging port
static int port = 0; static std::set<std::string> known;
struct Page {
    HINTERNET s = nullptr, c = nullptr, w = nullptr; int id = 0;
    static std::string list() {
        std::string o; const HINTERNET s = WinHttpOpen(L"t", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), c = WinHttpConnect(s, L"127.0.0.1", (INTERNET_PORT)port, 0), r = WinHttpOpenRequest(c, L"GET", L"/json/list", nullptr, nullptr, nullptr, 0); WinHttpSetTimeouts(r, 500, 500, 1000, 1000);
        if (WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) { char b[4096]; for (DWORD n = 0; WinHttpReadData(r, b, sizeof b, &n) && n;) o.append(b, n); } WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); return o;
    }
    bool open(double secs = 15) {      // the page that wasn't there before. The empty one that keeps the browser ready has no title
        std::string path; if (!until([&] { Json j; if (!Json::parse(list(), j)) return false; for (auto& x : j.a) if (x["type"].s == "page" && x["title"].s.find("Gate Orchestra") != std::string::npos && !known.count(x["id"].s)) { known.insert(x["id"].s); path = "/devtools/page/" + x["id"].s; return true; } return false; }, secs)) return false;
        s = WinHttpOpen(L"t", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0); c = WinHttpConnect(s, L"127.0.0.1", (INTERNET_PORT)port, 0); const HINTERNET r = WinHttpOpenRequest(c, L"GET", wide(path).c_str(), nullptr, nullptr, nullptr, 0); WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0);
        if (WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) w = WinHttpWebSocketCompleteUpgrade(r, 0); WinHttpCloseHandle(r); if (!w) return false;
        return until([&] { return yes("!!(window.FO&&FO.tick)"); }, secs);
    }
    ~Page() { if (w) WinHttpCloseHandle(w); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s); }
    Json call(const std::string& method, const std::string& params = "{}", double secs = 5) {      // the host's loop goes on meanwhile, or nothing would answer
        const int me = ++id; const std::string q = "{\"id\":" + std::to_string(me) + ",\"method\":\"" + method + "\",\"params\":" + params + "}"; Json out; if (!w || WinHttpWebSocketSend(w, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (void*)q.data(), (DWORD)q.size())) return out;
        std::atomic<bool> done{false}; std::string got; const HINTERNET sock = w; std::thread t([&] { for (;;) { std::string m; WINHTTP_WEB_SOCKET_BUFFER_TYPE k; DWORD n; char b[65536]; do { if (WinHttpWebSocketReceive(sock, b, sizeof b, &n, &k)) { done = true; return; } m.append(b, n); } while (k == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE); if (m.compare(0, 6 + std::to_string(me).size(), "{\"id\":" + std::to_string(me)) == 0) { got = m; done = true; return; } } });
        if (!until([&] { return done.load(); }, secs)) { WinHttpCloseHandle(w); w = nullptr; } t.join(); Json j; Json::parse(got, j); return j["result"];
    }
    Json eval(const std::string& js) { return call("Runtime.evaluate", "{\"expression\":" + quoted(js) + ",\"returnByValue\":true,\"awaitPromise\":true,\"userGesture\":true}")["result"]["value"]; }
    double num(const std::string& js) { const Json j = eval(js); return j.kind == Json::kNumber || j.kind == Json::kBool ? j.n : NAN; }
    bool yes(const std::string& js) { return num(js) == 1; }
    std::string str(const std::string& js) { return eval(js).s; }
    void key(const char* key, const char* code, int vk, const char* text = "") { for (const char* t : {"keyDown", "keyUp"}) call("Input.dispatchKeyEvent", std::string("{\"type\":\"") + t + "\",\"key\":\"" + key + "\",\"code\":\"" + code + "\",\"windowsVirtualKeyCode\":" + std::to_string(vk) + (*text && *t == 'k' && t[3] == 'D' ? ",\"text\":\"" + std::string(text) + "\"" : "") + "}"); }
    void mouse(const char* type, double x, double y, const char* button, int buttons) { char b[256]; std::snprintf(b, sizeof b, "{\"type\":\"%s\",\"x\":%.1f,\"y\":%.1f,\"button\":\"%s\",\"buttons\":%d,\"clickCount\":1}", type, x, y, button, buttons); call("Input.dispatchMouseEvent", b); }
    bool picture(const std::string& file) { const std::string b = call("Page.captureScreenshot", "{\"format\":\"png\"}", 10)["data"].s; std::vector<BYTE> d(b.size()); DWORD n = (DWORD)d.size(); if (b.empty() || !CryptStringToBinaryA(b.data(), (DWORD)b.size(), CRYPT_STRING_BASE64, d.data(), &n, nullptr, nullptr)) return false; FILE* f = _wfopen(wide(file).c_str(), L"wb"); if (!f) return false; std::fwrite(d.data(), 1, n, f); return std::fclose(f) == 0; }
};
static std::set<DWORD> family() {      // this program and every browser process it has started
    std::set<DWORD> v{GetCurrentProcessId()}; const HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); for (int turn = 0; turn < 4; turn++) { PROCESSENTRY32W e = {}; e.dwSize = sizeof e; for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) if (v.count(e.th32ParentProcessID) && !_wcsicmp(e.szExeFile, L"msedgewebview2.exe")) v.insert(e.th32ProcessID); } CloseHandle(h); return v;
}
static double used(DWORD id) {      // seconds on a processor core, counted in its ticks: the usual times miss short work like that of the engine
    static const double rate = [] { const double t = now(); const uint64_t a = __rdtsc(); Sleep(200); return (double)(__rdtsc() - a) / (now() - t); }();
    const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id); ULONG64 c = 0; if (h) { QueryProcessCycleTime(h, &c); CloseHandle(h); } return (double)c / rate;
}
static HWND child(HWND in, const wchar_t* name) { struct Q { const wchar_t* n; HWND w; } q{name, nullptr}; EnumChildWindows(in, [](HWND w, LPARAM l) -> BOOL { wchar_t b[128]; GetClassNameW(w, b, 128); auto& s = *(Q*)l; if (wcscmp(b, s.n)) return TRUE; s.w = w; return FALSE; }, (LPARAM)&q); return q.w; }
static bool got(UINT m, UINT k) { for (auto& x : keys) if (x.m == m && x.k == k) return true; return false; }
static const char* COUNT = "(()=>{if(!window.cnt){window.cnt=1;const f=FO.tick;FO.tick=d=>{cnt++;f(d)}}return cnt})()";

static std::string path, dir, error;
// A real drag, but without touching the mouse: the window has to lie under it. Lets go after a second.
struct Carry : IDropSource { double end = now() + 1; DWORD seen = 0; int asked = 0; STDMETHODIMP QueryInterface(REFIID i, void** o) override { if (i == IID_IUnknown || i == IID_IDropSource) { *o = this; return S_OK; } *o = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 2; } STDMETHODIMP_(ULONG) Release() override { return 1; } STDMETHODIMP QueryContinueDrag(BOOL, DWORD) override { asked++; return now() > end ? DRAGDROP_S_DROP : S_OK; } STDMETHODIMP GiveFeedback(DWORD e) override { seen |= e; return S_OK; } };
static IDataObject* fileData(const std::string& x) { IDataObject* o = nullptr; PIDLIST_ABSOLUTE p = nullptr; SHParseDisplayName(wide(x).c_str(), nullptr, &p, 0, nullptr); IShellFolder* sf = nullptr; PCUITEMID_CHILD c = nullptr; if (p && SUCCEEDED(SHBindToParent(p, IID_PPV_ARGS(&sf), &c))) { sf->GetUIObjectOf(nullptr, 1, &c, IID_IDataObject, nullptr, (void**)&o); sf->Release(); } CoTaskMemFree(p); return o; }
static DWORD carry(const std::string& file, DWORD* seen) {
    std::atomic<bool> on{true}; const DWORD me = GetCurrentThreadId(); std::thread nudge([&] { while (on) { GUITHREADINFO g = {}; g.cbSize = sizeof g; POINT q; if (GetGUIThreadInfo(me, &g) && g.hwndCapture && GetCursorPos(&q)) { ScreenToClient(g.hwndCapture, &q); PostMessageW(g.hwndCapture, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(q.x, q.y)); } Sleep(20); } });      // tells the drag that the mouse moves, or it would wait for it
    IDataObject* d = fileData(file); Carry c; DWORD e = 0; const HRESULT r = DoDragDrop(d, &c, DROPEFFECT_COPY | DROPEFFECT_LINK, &e); on = false; nudge.join(); d->Release(); *seen = c.seen; std::printf("      drag: %08lx, effect %lu, seen %lx, asked %d times\n", (unsigned long)r, e, c.seen, c.asked); return e;
}
static VST3::Hosting::Module::Ptr module() { auto m = VST3::Hosting::Module::create(path, error); if (!m) { std::printf("FAIL  %s\n", error.c_str()); std::exit(1); } return m; }
static bool loaded() { return GetModuleHandleW(L"Tannhauser Gate Orchestra.vst3") != nullptr; }

static void basics() {
    auto m = module(); { Host h(*m); const double t0 = now(); CHECK(h.open(), "the window opens"); int white = 0; HDC screen = GetDC(nullptr); RECT q; GetWindowRect(h.top, &q);
      Page g; std::atomic<bool> look{true}; std::thread eye([&] { while (look) { int n = 0; for (int i = 1; i < 4; i++) for (int j = 1; j < 4; j++) { const COLORREF c = GetPixel(screen, q.left + (q.right - q.left) * i / 4, q.top + (q.bottom - q.top) * j / 4); n += c != CLR_INVALID && GetRValue(c) > 180 && GetGValue(c) > 180 && GetBValue(c) > 180; } white += n > 6; Sleep(3); } });
      const bool ok = g.open(); const double t1 = now() - t0; pump(.6); look = false; eye.join(); ReleaseDC(nullptr, screen); CHECK(ok, "the page is there after %.1f s", t1); CHECK(!white, "no white flash"); if (!ok) return;
      CHECK(g.yes("FO.params.length>200&&!!FO.enums&&!document.querySelector('#version').hidden"), "the page knows the parameters, version \"%s\"", g.str("document.querySelector('#version').textContent").c_str());
      h.play(true); pump(1); const double a = g.num(COUNT), t = now(); pump(4); const double rate = (g.num(COUNT) - a) / (now() - t); CHECK(rate > 24 && rate < 36, "%.1f messages a second", rate); CHECK(until([&] { return g.yes("rep&&rep.players.some(p=>p.lev>.001)&&chordNow.length>=3"); }, 3), "the page shows levels and the chord");
      // changes in both directions
      const double was = g.num("S.macros.size??S.macros.level??0"); (void)was; const int ix = 3; const FUnknownPtr<IEditController> e(h.c.get()); ParamID which = 0; ParameterInfo pi; e->getParameterInfo(ix + 16, pi);      // the macros and the levels come before the main knobs
       e->setParamNormalized(pi.id, .25); CHECK(until([&] { return g.yes("Math.abs(sent[" + std::to_string(ix) + "]-readP(PAR[" + std::to_string(ix) + "]))<1e-6"); }, 2), "a change from the host arrives");
      g.eval("post({store:1})"); CHECK(until([&] { return g.yes("keptNow!==''"); }, 2), "Store works, and comes back as \"%s\"", g.str("keptNow").c_str());
      // keys. First as the browser passes them to the page, then through its windows
      g.eval("window.ks=[];addEventListener('keydown',e=>ks.push(e.key),true)"); keys.clear();
      g.key(" ", "Space", 32, " "); g.key("a", "KeyA", 65, "a"); g.key("Delete", "Delete", 46); g.key("Backspace", "Backspace", 8); g.key("ArrowUp", "ArrowUp", 38); g.key("PageDown", "PageDown", 34); g.key("Tab", "Tab", 9); g.key("Escape", "Escape", 27); g.key("Enter", "Enter", 13, "\\r"); pump(.2);
      CHECK(got(WM_KEYDOWN, VK_SPACE) && got(WM_KEYUP, VK_SPACE) && got(WM_KEYDOWN, 'A') && got(WM_KEYUP, 'A') && keys.size() == 4, "space and letters reach the host, nothing else does (%d)", (int)keys.size()); const std::string k = g.str("ks.join(' ')"); CHECK(k == "Delete Backspace ArrowUp PageDown Tab Escape Enter", "the others stay in the page: %s", k.c_str());
      const HWND web = child(h.root(), L"Chrome_WidgetWin_1"); CHECK(web != nullptr, "the browser's window was found"); keys.clear(); g.eval("ks=[];window.stay=1"); BYTE st[256] = {}, old[256]; const auto press = [&](UINT v, bool ctrl) { GetKeyboardState(old); std::memcpy(st, old, 256); if (ctrl) { st[VK_CONTROL] = 0x80; SetKeyboardState(st); } const LPARAM l = 1 | MapVirtualKeyW(v, MAPVK_VK_TO_VSC) << 16; PostMessageW(web, WM_KEYDOWN, v, l); pump(.15); PostMessageW(web, WM_KEYUP, v, l | (LPARAM)(3u << 30)); pump(.15); if (ctrl) SetKeyboardState(old); };
      const HWND front = GetForegroundWindow(); SetFocus(h.root()); pump(.3);
      press(VK_F5, false); press(VK_DELETE, false); press('Z', true); press('S', true); press('F', true); press('P', true); press(VK_DELETE, true); pump(.3);
      std::string list; for (auto& x : keys) list += (x.m == WM_KEYDOWN ? "+" : x.m == WM_KEYUP ? "-" : "?") + std::to_string(x.k) + " "; CHECK(got(WM_KEYDOWN, VK_F5) && got(WM_KEYDOWN, 'Z') && got(WM_KEYDOWN, 'S') && got(WM_KEYDOWN, 'F') && got(WM_KEYDOWN, 'P'), "F5, Ctrl+Z, S, F and P reach the host: %s", list.c_str());
      CHECK(!got(WM_KEYDOWN, VK_DELETE) && !got(WM_KEYUP, VK_DELETE) && g.yes("window.stay===1"), "delete never does, and F5 doesn't reload"); CHECK(GetForegroundWindow() == front, "the test didn't take the focus from anyone");
      // the name of a macro: letters, space and Ctrl+A stay in the window while it is typed, and go to the host again afterwards
      { const auto title = [&] { ParameterInfo q; for (int i = 0; i < e->getParameterCount(); i++) if (e->getParameterInfo(i, q) == kResultOk && q.id == which) return narrow((const wchar_t*)q.title); return std::string("?"); };
        const std::string second = g.str("CALLED[1]"); ParameterInfo q; for (int i = 0; i < e->getParameterCount(); i++) if (e->getParameterInfo(i, q) == kResultOk && narrow((const wchar_t*)q.title) == second) which = q.id;
        const auto type = [&](const char* t) { for (; *t; t++) { const UINT v = *t == '\r' ? VK_RETURN : *t == ' ' ? VK_SPACE : (UINT)std::toupper(*t); GetKeyboardState(old); std::memcpy(st, old, 256); if (std::isupper((unsigned char)*t)) { st[VK_SHIFT] = st[VK_LSHIFT] = 0x80; SetKeyboardState(st); } const LPARAM l = 1 | MapVirtualKeyW(v, MAPVK_VK_TO_VSC) << 16; PostMessageW(web, WM_KEYDOWN, v, l); pump(.1); PostMessageW(web, WM_KEYUP, v, l | (LPARAM)(3u << 30)); pump(.1); SetKeyboardState(old); } };
        g.eval("tab='Macros';buildAll();document.querySelectorAll('.user input')[1].focus();0"); pump(.3); keys.clear(); type("wrong"); press('A', true); type("My pad"); const std::string in = g.str("document.activeElement.value"); type("\r"); pump(.3); const int inside = (int)keys.size(); const std::string t = title(), shown = g.str("document.querySelectorAll('.user input')[1].value+', '+document.activeElement.tagName"); keys.clear(); type("a "); pump(.2);
        CHECK(in == "My pad" && shown == "My pad, BODY" && t == "My pad" && inside == 0, "a macro's name can be typed: \"%s\" in the page, \"%s\" in the plugin, %d keys for the host", shown.c_str(), t.c_str(), inside); CHECK(got(WM_KEYDOWN, 'A') && got(WM_KEYUP, 'A') && got(WM_KEYDOWN, VK_SPACE) && got(WM_KEYUP, VK_SPACE) && keys.size() == 4, "after Return, letters and space reach the host again (%d)", (int)keys.size()); }
      // the right button
      g.eval("window.rb=0;addEventListener('pointerdown',e=>{if(e.button===2)rb++},true)"); g.mouse("mousePressed", 300, 300, "right", 2); g.mouse("mouseReleased", 300, 300, "right", 0); pump(.3); CHECK(g.yes("rb===1") && !child(h.root(), L"#32768"), "the right button reaches the page");
      // links
      opened.clear(); g.eval("document.querySelector('a[href*=ko-fi]').click()"); pump(.3); g.eval("document.querySelector('a[href*=\"github.com\"]').click()"); pump(.3); CHECK(opened.size() == 2 && opened[0].find("https://ko-fi.com/") == 0 && opened[1].find("https://github.com/") == 0, "both links open outside (%d)", (int)opened.size());
      opened.clear(); for (const char* u : {"http://example.com/", "file:///C:/Windows/win.ini", "mailto:a@example.com", "ms-settings:", "javascript:void(window.stay=1)", "data:text/html,x", "about:blank"}) { g.eval(std::string("(()=>{const a=document.createElement('a');a.href=") + "'" + u + "';document.body.append(a);a.click();a.target='_blank';a.click();a.remove()})()"); pump(.12); }
      g.eval("location.reload()"); pump(.4); g.eval("history.back()"); g.eval("void setTimeout(()=>{location='https://example.com/'},10)"); pump(.4); CHECK(opened.size() <= 1 && g.yes("window.stay===1"), "everything else is refused, and the page stays (%d)", (int)opened.size());
      // a file, dropped
      // the page's process dies, then the whole browser
      const double n0 = (double)known.size(); (void)n0; g.eval("window.old=1"); g.call("Page.crash", "{}", 1); { Page g2; known.clear(); CHECK(until([&] { Page x; known.clear(); return x.open(3) && !x.yes("window.old===1"); }, 10), "the page comes back after its process has died"); }
      { DWORD id = 0; GetWindowThreadProcessId(child(h.root(), L"Chrome_WidgetWin_1"), &id); if (family().count(id) && id != GetCurrentProcessId()) { const HANDLE k2 = OpenProcess(PROCESS_TERMINATE, FALSE, id); TerminateProcess(k2, 1); CloseHandle(k2); pump(1); known.clear(); Page x; CHECK(x.open(15) && until([&] { return x.yes("rep&&rep.players.some(p=>p.lev>.001)"); }, 5), "and after the browser itself has died"); } else CHECK(false, "the browser's process was not found"); }
      h.play(false); CHECK(h.late < 4, "the sound was late %d times", h.late.load()); }
    m.reset(); pump(.1); CHECK(!loaded(), "unloaded");
}

static POINT mouse; static BOOL WINAPI fakeMouse(POINT* p) { *p = mouse; return TRUE; }
static bool patch(const char* name, void* f) {      // so that the test doesn't move the real mouse
    BYTE* b = (BYTE*)GetModuleHandleW(L"Tannhauser Gate Orchestra.vst3"); const auto* n = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); const auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(b + n->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; d++) for (auto *o = (IMAGE_THUNK_DATA*)(b + d->OriginalFirstThunk), *t = (IMAGE_THUNK_DATA*)(b + d->FirstThunk); o->u1.AddressOfData; o++, t++) if (!(o->u1.Ordinal & IMAGE_ORDINAL_FLAG) && !strcmp(((IMAGE_IMPORT_BY_NAME*)(b + o->u1.AddressOfData))->Name, name)) { DWORD old; VirtualProtect(&t->u1.Function, 8, PAGE_READWRITE, &old); t->u1.Function = (ULONGLONG)f; VirtualProtect(&t->u1.Function, 8, old, &old); return true; }
    return false;
}
static void sizes() {
    auto m = module(); for (const float s : {1.f, 1.25f, 1.5f, 2.f}) {
        Host h(*m); if (!h.open(s)) { CHECK(false, "no window"); continue; } int bad = 0, moving = 0; for (int w = 300; w < 5000; w += 7) for (int k = 0; k < 3; k++) { const ViewRect o = h.rect(); ViewRect r(0, 0, k == 1 ? o.getWidth() : w, k == 0 ? o.getHeight() : w * (k == 1 ? 1 : 5) / 8); h.view->checkSizeConstraint(&r); ViewRect q = r; h.view->checkSizeConstraint(&q); moving += q.getWidth() != r.getWidth() || q.getHeight() != r.getHeight(); const int p = (int)std::lround(r.getWidth() / s); bad += p < UI_MIN_W || p > UI_MAX_W || r.getHeight() != (int)std::lround(heightFor(p) * s); }
        Page g; const bool ok = g.open(); const ViewRect r = h.rect(); const std::string at = g.str("innerWidth*devicePixelRatio+'x'+innerHeight*devicePixelRatio+' '+devicePixelRatio"); const double iw = g.num("innerWidth"); CHECK(ok && !bad && !moving && std::fabs(iw - r.getWidth() / s) <= 1 && std::fabs(g.num("devicePixelRatio") - s) < .01, "%3.0f%%: %d x %d pixels, the page says %s. %d of 2016 sizes wrong, %d not stable", s * 100, r.getWidth(), r.getHeight(), at.c_str(), bad, moving);
        h.size((int)(1100 * s), 5000); h.size((int)(1000 * s), h.rect().getHeight()); CHECK(until([&] { return std::fabs(g.num("innerWidth") - h.rect().getWidth() / s) <= 1; }, 2) && h.rect().getWidth() == (int)std::lround(1000 * s), "      the host makes it %d wide, the page follows", h.rect().getWidth());
        g.eval("post({size:[1040]})"); CHECK(until([&] { return h.rect().getWidth() == (int)std::lround(1040 * s) && std::fabs(g.num("innerWidth") - 1040) <= 1; }, 2), "      the page asks for 1040");
        if (patch("GetCursorPos", (void*)fakeMouse)) { mouse = {500, 500}; g.eval("post({grip:1})"); const int w0 = h.rect().getWidth(), n0 = h.asked; double t = now(); for (int i = 1; i <= 40; i++) { mouse = {500 + (LONG)(i * 2 * s), 500 + (LONG)(i * 1.25 * s)}; g.eval("post({grip:2})"); } t = now() - t; g.eval("post({grip:0})"); mouse = {0, 0}; g.eval("post({grip:2})"); pump(.1); CHECK(std::abs(h.rect().getWidth() - w0 - (int)(80 * s)) <= 2 * s && h.rect().getHeight() == (int)std::lround(heightFor((int)std::lround(h.rect().getWidth() / s)) * s) && h.asked > n0 + 20, "      the corner: from %d to %d in %d steps, %.0f ms each", w0, h.rect().getWidth(), h.asked - n0, t * 25); } else CHECK(false, "no mouse");
    }
    { Host h(*m); h.open(1); Page g; g.open(); const int w = (int)g.num("innerWidth"); FUnknownPtr<IPlugViewContentScaleSupport> s(h.view.get()); for (const float f : {1.25f, 1.f, 1.5f, 1.f}) { s->setContentScaleFactor(f); CHECK(until([&] { return std::fabs(g.num("devicePixelRatio") - f) < .01 && std::fabs(g.num("innerWidth") - h.rect().getWidth() / f) <= 1; }, 3), "changed to %.0f%% while open: %d pixels, %d points (first %d)", f * 100, h.rect().getWidth(), (int)g.num("innerWidth"), w); } }
    { Host h(*m); h.open(0); Page g; const bool ok = g.open(); CHECK(ok && std::fabs(g.num("devicePixelRatio") - GetDpiForWindow(h.top) / 96.) < .01, "a host that says nothing about it: %.2f, as Windows says", g.num("devicePixelRatio")); }
}

// How smoothly the page follows while the corner is dragged. It is drawn in the page's own rhythm, as with a real mouse
static void corner() {
    auto m = module(); Host h(*m); if (!h.open(0, 0, 0)) return; Page g; if (!g.open() || !patch("GetCursorPos", (void*)fakeMouse)) { CHECK(false, "no page"); return; } h.play(true); pump(2);
    for (int round = 0; round < 2; round++) {
        mouse = {900, 600}; g.eval("window.gaps=[];window.sizes=0;window.going=true;if(!window.cnt2){cnt2=1;addEventListener('resize',()=>sizes++)};post({grip:1});(()=>{let l=performance.now();const f=()=>{const n=performance.now();gaps.push(n-l);l=n;if(going){post({grip:2});requestAnimationFrame(f)}else post({grip:0})};requestAnimationFrame(f)})()");
        const double t = now(); const int n0 = h.asked; double worst = 0; while (now() - t < 4) { const double x = now() - t; mouse = {900 - (LONG)(200 * (1 - std::cos(x * 3))), 600 - (LONG)(125 * (1 - std::cos(x * 3)))}; const double a = now(); pump(.004); const double d = now() - a - .004; worst = std::max(worst, d); }
        g.eval("going=false"); pump(.3); g.eval("gaps.sort((a,b)=>a-b)"); CHECK(g.num("sizes") / 4 > 30, "dragged 4 s: %.0f pictures a second, %.0f sizes a second seen by the page, %.0f asked. Between two pictures: median %.0f ms, 95%% %.0f, longest %.0f. Host busy at most %.0f ms", g.num("gaps.length") / 4, g.num("sizes") / 4, (h.asked - n0) / 4., g.num("gaps[gaps.length>>1]"), g.num("gaps[gaps.length*.95|0]"), g.num("gaps[gaps.length-1]"), worst * 1000);
    }
    pump(.5); CHECK(std::fabs(g.num("innerWidth") - h.rect().getWidth()) <= 1 && g.yes("devicePixelRatio===1&&!document.querySelector('#app').style.willChange&&Math.abs(cv.width-cv.clientWidth*SCALE)<2"), "then everything is sharp again"); h.play(false);
}

static bool drawn(HWND w) {      // is the name at the top left to be seen on the screen? "Opening" stands in the middle. Right after opening, the window before can still be there
    RECT r; GetWindowRect(w, &r); const int n = 200, m = 50; const HDC d = GetDC(nullptr), c = CreateCompatibleDC(d); BITMAPINFO b = {}; b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); b.bmiHeader.biWidth = n; b.bmiHeader.biHeight = -m; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; void* p = nullptr; const HBITMAP i = CreateDIBSection(c, &b, DIB_RGB_COLORS, &p, nullptr, 0); const HGDIOBJ o = SelectObject(c, i); BitBlt(c, 0, 0, n, m, d, r.left + 20, r.top + 15, SRCCOPY); GdiFlush();
    int light = 0; for (int k = 0; k < n * m; k++) light += (((const uint32_t*)p)[k] >> 8 & 255) > 150; SelectObject(c, o); DeleteObject(i); DeleteDC(c); ReleaseDC(nullptr, d); return light > 60 && light < n * m / 2;
}
static void again(bool big) {      // the browser stays ready after the first window, and leaves with the plugin. Big: this program has been made as big as Live, which costs the first Windows 11 a lot of time, see options() in view_win.cpp
    auto m = module(); { Host a(*m); const auto open = [&] { const double t = now(); a.open(); until([&] { return !drawn(a.root()); }, .5); until([&] { return drawn(a.root()); }, 10); const double d = now() - t; pump(1.5); a.close(); return d; };
        const double first = open(); pump(3); double mb = 0; const int n = (int)family().size() - 1; for (DWORD i : family()) if (i != GetCurrentProcessId()) { const HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, i); PROCESS_MEMORY_COUNTERS_EX c = {}; c.cb = sizeof c; if (q && GetProcessMemoryInfo(q, (PROCESS_MEMORY_COUNTERS*)&c, sizeof c)) mb += c.PrivateUsage / 1e6; if (q) CloseHandle(q); }
        const double second = open(); CHECK(n > 0 && second < first && (!big || second < 1.4), "the page is there after %.0f ms, the next time after %.0f. Meanwhile %d browser processes wait, %.0f MB", first * 1000, second * 1000, n, mb); }
    m.reset(); pump(.1); const bool gone = !loaded(); CHECK(gone && until([&] { return family().size() == 1; }, 8), "unloaded, and the browser has left");
}

static void files() {      // a recording, and a text that isn't one
    const std::string f = dir + "\\Gr\xc3\xb6\xc3\x9f" "e.wav", no = dir + "\\text.txt"; std::string d = "RIFF"; const auto num = [&](uint32_t v, int n) { for (int i = 0; i < n; i++) d += (char)(v >> 8 * i); }; num(36 + 96000, 4); d += "WAVEfmt "; num(16, 4); num(1, 2); num(1, 2); num(48000, 4); num(96000, 4); num(2, 2); num(16, 2); d += "data"; num(96000, 4); for (int i = 0; i < 48000; i++) num((uint32_t)(int)(9000 * std::sin(i * .05)), 2);
    for (auto& x : {f, no}) { FILE* q2 = _wfopen(wide(x).c_str(), L"wb"); std::fwrite(d.data(), 1, d.size(), q2); std::fclose(q2); }
}

static void closing() {
    files();
    int still = 0, n = 0; for (const double t : {0., 0., .001, .005, .01, .02, .04, .06, .08, .1, .13, .16, .2, .25, .3, .4, .6, 1.}) { { auto m = module(); { Host h(*m); h.open(); if (t > 0) pump(t); } } n++; const bool in = loaded(); still += in; std::printf("      closed after %4.0f ms and unloaded at once%s\n", t * 1000, in ? ": the code stays in memory" : ""); std::fflush(stdout); pump(.15); }
    { SetEnvironmentVariableW(L"WEBVIEW2_BROWSER_EXECUTABLE_FOLDER", wide(dir + "\\nothing here").c_str()); auto m = module(); { Host h(*m); opened.clear(); const bool ok = h.open(); pump(1.5); const HWND r = h.root(); PostMessageW(r, WM_LBUTTONUP, 0, 0); pump(.2); CHECK(ok && !child(r, L"Chrome_WidgetWin_1") && opened.size() == 1 && opened[0].find("webview2") != std::string::npos, "without WebView2 there is a note, and a click on it leads to %s", opened.empty() ? "nothing" : opened[0].c_str()); } SetEnvironmentVariableW(L"WEBVIEW2_BROWSER_EXECUTABLE_FOLDER", nullptr); }
    CHECK(true, "closed and unloaded %d times without a crash, %d times the code stayed", n, still);
    { auto m = module(); Host h(*m); h.open(); pump(.05); DestroyWindow(h.top); h.top = nullptr; pump(.5); h.close(); CHECK(true, "the host destroys its window first"); }
    { auto m = module(); Host a(*m), b(*m); a.open(1, 0, 0); Page p; const bool ok1 = p.open(); b.open(1, 960, 380); Page q; const bool ok2 = q.open(); a.play(true); pump(1.5); p.num(COUNT); q.num(COUNT); pump(1); CHECK(ok1 && ok2 && p.num("cnt") > 15 && q.num("cnt") > 15 && p.yes("chordNow.length>0") && q.yes("chordNow.length===0"), "two windows at once, each shows its own plugin (%.0f, %.0f)", p.num("cnt"), q.num("cnt")); a.close(); const double c = q.num("cnt"); pump(.6); CHECK(q.num("cnt") > c + 8, "one closes, the other goes on"); a.play(false); }
    {   // the file dialog
        const auto find = [] { HWND r = nullptr; EnumWindows([](HWND w, LPARAM l) -> BOOL { DWORD id; GetWindowThreadProcessId(w, &id); wchar_t b[64]; GetClassNameW(w, b, 64); if (id == GetCurrentProcessId() && IsWindowVisible(w) && !wcscmp(b, L"#32770")) { *(HWND*)l = w; return FALSE; } return TRUE; }, (LPARAM)&r); return r; };
        { auto m = module(); { Host h(*m); h.open(); Page g; g.open(); h.play(true); g.eval("post({load:1})"); HWND d = nullptr; CHECK(until([&] { return (d = find()) != nullptr; }, 8), "the file dialog opens"); CHECK(d && GetWindow(d, GW_OWNER) == h.top, "it belongs to the plugin's window"); g.num(COUNT); const double c = g.num("cnt"); h.late = 0; pump(1); CHECK(g.num("cnt") > c + 15 && h.late < 3, "sound and page go on meanwhile (%d late)", h.late.load()); h.play(false); const double t = now(); h.close(); CHECK(now() - t < 1, "the window closes under it, %.0f ms", (now() - t) * 1000); CHECK(until([&] { return !find(); }, 3), "and the dialog goes, too"); } } { const double t = now(); CHECK(until([&] { return !loaded(); }, 20), "unloaded after %.1f s", now() - t); }      /* as below, Windows takes its time to put the dialog away */
        { { auto m = module(); { Host h(*m); h.open(); Page g; g.open(); g.eval("post({load:1})"); until([&] { return find() != nullptr; }, 8); } } const double t = now(); CHECK(until([&] { return !find() && !loaded(); }, 20), "unloaded while the dialog was open, after %.1f s", now() - t);      /* Windows needs up to 6 s for its dialog when the computer is busy */ }
        { auto m = module(); Host h(*m); h.open(); Page g; g.open(); g.eval("post({load:1})"); HWND d = nullptr; until([&] { return (d = find()) != nullptr; }, 8); pump(.8); const HWND e = d ? child(d, L"Edit") : nullptr; if (e) { SendMessageW(e, WM_SETTEXT, 0, (LPARAM)wide(dir + "\\Gr\xc3\xb6\xc3\x9f" "e.wav").c_str()); pump(.2); PostMessageW(d, WM_COMMAND, IDOK, 0); } CHECK(e && until([&] { return g.num("recording.peaks.length") > 0; }, 6), "a chosen file is loaded: \"%s\"", g.str("recording.name").c_str()); }
    }
    pump(.3); CHECK(!loaded(), "unloaded");
}

static void many() {
    auto m = module(); { Host h(*m); PROCESS_MEMORY_COUNTERS_EX p[3]; DWORD hd[3], gdi[3], usr[3]; const auto note = [&](int i) { pump(1.5); p[i].cb = sizeof p[i]; GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&p[i], sizeof p[i]); GetProcessHandleCount(GetCurrentProcess(), &hd[i]); gdi[i] = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS); usr[i] = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS); }; int bad = 0;
        const auto go = [&](int n) { for (int i = 0; i < n; i++) { h.open(); bad += !until([&] { return child(h.root(), L"Chrome_RenderWidgetHostHWND") != nullptr; }, 10); pump(.4); h.close(); pump(.02); } }; go(10); note(0); go(25); note(1); go(25); note(2); h.open(); { Page g; bad += !g.open(); } h.close();      // looking into the page costs handles, too, so only at the end
        CHECK(!bad, "opened and closed 60 times, and the page still comes"); CHECK(hd[2] <= hd[0] + 5 && gdi[2] <= gdi[0] + 3 && usr[2] <= usr[0] + 3, "handles %lu, %lu, %lu. GDI %lu, %lu, %lu. USER %lu, %lu, %lu (after 10, 35, 60)", hd[0], hd[1], hd[2], gdi[0], gdi[1], gdi[2], usr[0], usr[1], usr[2]); CHECK(p[2].PrivateUsage < p[1].PrivateUsage + 1500000, "memory %.1f, %.1f, %.1f MB", p[0].PrivateUsage / 1e6, p[1].PrivateUsage / 1e6, p[2].PrivateUsage / 1e6); std::printf("      %d browser processes at the end\n", (int)family().size() - 1); }
    m.reset(); pump(.1); CHECK(!loaded(), "unloaded");
}

static void load() {
    auto m = module(); Host h(*m); h.open(1, 20, 20); Page g; if (!g.open()) { CHECK(false, "no page"); return; } h.play(true); pump(3); g.num(COUNT);
    const auto measure = [&](const char* what, double secs) { pump(1.5); const auto f = family(); std::map<DWORD, double> a; for (DWORD i : f) a[i] = used(i); const double c = g.num("cnt"), fr = g.num("(()=>{if(!window.fr){window.fr=1;const q=requestAnimationFrame;window.requestAnimationFrame=f=>q(t=>{fr++;f(t)})}return fr})()"); const double t = now(); pump(secs); double own = 0, web = 0; const double d = now() - t; for (auto& x : a) (x.first == GetCurrentProcessId() ? own : web) += used(x.first) - x.second; const double n = (g.num("cnt") - c) / d; std::printf("      %-34s browser %5.1f%% of a core, host with engine %5.1f%%, %.0f messages and %.0f pictures a second\n", what, web / d * 100, own / d * 100, n, (g.num("fr") - fr) / d); std::fflush(stdout); return n; };
    CHECK(measure("playing, seen", 8) > 24, "seen: it moves"); const HWND over = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"windowtest", L"over", WS_POPUP, 0, 0, 1500, 900, nullptr, nullptr, nullptr, nullptr); ShowWindow(over, SW_SHOWNOACTIVATE); SetWindowPos(over, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    CHECK(measure("covered by another window", 8) < 1, "covered: nothing is sent"); DestroyWindow(over); pump(.6); CHECK(measure("uncovered again", 3) > 24, "uncovered: it moves again");
    ShowWindow(h.top, SW_SHOWMINNOACTIVE); CHECK(measure("minimised", 8) < 1, "minimised: nothing is sent"); ShowWindow(h.top, SW_SHOWNOACTIVATE); CHECK(measure("back", 3) > 24, "back: it moves again"); h.close(); std::printf("      without a window: "); const double a = used(GetCurrentProcessId()), t = now(); pump(6); std::printf("host with engine %.1f%%, %d browser processes\n", (used(GetCurrentProcessId()) - a) / (now() - t) * 100, (int)family().size() - 1); CHECK(h.late < 4, "the sound was late %d times", h.late.load());
}

static void shared(bool unaware) {      // two hosts at once with the folders the plugin really uses. One of them knows nothing of high resolutions
    auto m = module(); { Host h(*m); h.open(0, unaware ? 0 : 200, unaware ? 0 : 200); const bool ok = until([&] { return child(h.root(), L"Chrome_RenderWidgetHostHWND") != nullptr; }, 15); pump(4); PWSTR p = nullptr; SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p); const std::wstring d = std::wstring(p) + L"\\Tannhauser Gate Orchestra\\Window\\" + (unaware ? L"0" : L"2"); CoTaskMemFree(p);
      CHECK(ok && GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW((d + L"-2").c_str()) == INVALID_FILE_ATTRIBUTES, "%s: the page is there, at the first try", unaware ? "a host without high resolution" : "a host with it"); } m.reset(); pump(.1); CHECK(!loaded(), "unloaded");
}

static void drag() {
    files();
    auto m = module(); Host h(*m); POINT q; GetCursorPos(&q); const int w = GetSystemMetrics(SM_CXSCREEN), t = GetSystemMetrics(SM_CYSCREEN); h.open(0, std::max(0, std::min((int)q.x - 400, w - 1360)), std::max(0, std::min((int)q.y - 300, t - 850))); Page g; if (!g.open()) { CHECK(false, "no page"); return; } pump(1);
    const HWND under = WindowFromPoint(q); wchar_t c[99] = L""; GetClassNameW(under, c, 99); std::printf("      under the mouse: %ls\n", c); g.eval("window.lit=0;new MutationObserver(()=>{if(document.body.classList.contains('drop'))lit++}).observe(document.body,{attributes:true})");
    DWORD seen = 0; const DWORD no = carry(dir + "\\text.txt", &seen); pump(.3); CHECK(no == 0 && g.yes("lit===0"), "a text file is refused"); const DWORD e = carry(dir + "\\Gr\xc3\xb6\xc3\x9f" "e.wav", &seen); CHECK(until([&] { return g.num("recording.peaks.length") > 0; }, 4) && e && g.yes("lit>0&&!document.body.classList.contains('drop')"), "really dragged from another window: \"%s\"", g.str("recording.name").c_str());
}

// Chooses a setup as the menu does
static std::string choose(const std::string& n) { return "{$('#preset').value='" + n + "';$('#preset').onchange({target:$('#preset')})}"; }

static void setups() {      // is there room for every name and line under the macros, in every setup? With 5% to spare, as on the Mac
    auto m = module(); for (const float s : {1.f, 1.25f, 1.5f, 2.f}) { Host h(*m); h.open(s, 0, 0); Page g; if (!g.open()) { CHECK(false, "no page"); continue; } pump(1);
        const std::string o = g.str("(()=>{const bad=[];let n=0,lines=0,most=0;tab='Macros';for(const k in PRESETS){n++;$('#preset').value=k;$('#preset').onchange({target:$('#preset')});buildAll();for(const r of document.querySelectorAll('.goes div:not(.none)')){lines++;const s=r.children[0],room=r.clientWidth-r.children[1].getBoundingClientRect().width/SCALE-4;most=Math.max(most,s.scrollWidth/room);if(s.scrollWidth*1.05>room)bad.push(k+': '+s.textContent+' '+s.scrollWidth+'/'+room.toFixed(0))}for(const q of document.querySelectorAll('.user input'))if(q.scrollWidth>q.clientWidth)bad.push(k+': '+q.value)}return (bad.length?'FAIL ':'')+n+' setups, '+lines+' lines, the longest fills '+(most*100).toFixed(0)+'%. '+bad.length+' too long '+bad.slice(0,6).join('; ')})()");
        CHECK(o.find("16 setups") == 0, "%3.0f%%: %s", s * 100, o.c_str()); }
}

// The button between - and + in the Octave column of the Notes tab: is there room for each of its texts, and does the mouse do the right thing? The mouse is moved the way Windows gets it from a real one
static void octave() {
    auto m = module(); for (const float s : {1.f, 1.25f, 1.5f, 2.f}) { Host h(*m); h.open(s, 0, 0); SetWindowPos(h.top, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); Page g; if (!g.open()) { CHECK(false, "no page"); continue; } pump(1); g.eval("tab='Notes';buildAll();0");
        const std::string o = g.str("(()=>{const bad=[],p=S.players[1],was=[p.fixed,p.floor,p.octave,p.notes];let n=0,most=0;const look=()=>{buildAll();const r=document.querySelectorAll('.row:not(.head)')[1],t=r.querySelector('.oct'),nm=r.querySelector('.nm'),q=document.createRange();q.selectNodeContents(t);const b=q.getBoundingClientRect(),a=t.getBoundingClientRect();n++;most=Math.max(most,b.width/a.width);if(b.width>a.width||b.top<a.top-1||b.bottom>a.bottom+1)bad.push(t.textContent);if(nm.scrollWidth>nm.clientWidth)bad.push(nm.textContent)};p.notes='wander';p.fixed=1;for(let f=FLOOR[0];f<=FLOOR[1];f++){p.floor=f;look()}p.fixed=0;for(let k=-2;k<3;k++){p.octave=k;look()}[p.fixed,p.floor,p.octave,p.notes]=was;buildAll();return (bad.length?'FAIL ':'')+n+' texts, the longest fills '+(most*100).toFixed(0)+'%. '+bad.length+' without room '+bad.slice(0,6).join('; ')})()");
        CHECK(o.find("86 texts") == 0, "%3.0f%%: %s", s * 100, o.c_str());
        g.eval("S.players[1].fixed=0;S.players[1].octave=0;changed();buildAll();0"); pump(.5); POINT before; GetCursorPos(&before);
        const auto at = [&](const char* k) { return g.num(std::string("(()=>{const r=document.querySelectorAll('.oct')[1].getBoundingClientRect();return r.") + k + "*devicePixelRatio})()"); }; POINT c = {(LONG)(at("left") + at("width") / 2), (LONG)(at("top") + at("height") / 2)}; ClientToScreen(h.root(), &c);
        const auto send = [&](double x, double y, DWORD f) { INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = (LONG)std::ceil(x * 65536 / GetSystemMetrics(SM_CXSCREEN)); i.mi.dy = (LONG)std::ceil(y * 65536 / GetSystemMetrics(SM_CYSCREEN)); i.mi.dwFlags = MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_MOVE | f; SendInput(1, &i, sizeof i); pump(.03); };
        const auto ours = [&] { const HWND w = WindowFromPoint(c); return w && GetAncestor(w, GA_ROOT) == h.top; };      // never click into somebody else's window
        const auto pull = [&](double by) { if (!ours()) return false; send(c.x, c.y, 0); pump(.1); send(c.x, c.y, MOUSEEVENTF_LEFTDOWN); const double d = by * g.num("devicePixelRatio"); for (int k = 1; k <= 12 && by != 0; k++) send(c.x, c.y - d * k / 12, 0); send(c.x, c.y - d, MOUSEEVENTF_LEFTUP); pump(.3); return true; };
        const auto fixed = [&] { return g.num("S.players[1].fixed") == 1; }; const auto floor = [&] { return (int)g.num("S.players[1].floor"); };
        bool ok = pull(0); const bool on = fixed(); g.eval("S.players[1].floor=48;changed();buildAll();0"); pump(.3); ok = pull(10) && ok; const int a = floor(); const bool a1 = fixed(); ok = pull(60) && ok; const int b = floor(); const bool b1 = fixed(); ok = pull(-40) && ok; const int d = floor(); const bool d1 = fixed(); const std::string t = g.str("document.querySelectorAll('.oct')[1].textContent"); ok = pull(0) && ok; const bool off = !fixed(); SetCursorPos(before.x, before.y);
        CHECK(ok && on && off, "%3.0f%%: a click on it changes over, another one goes back", s * 100); CHECK(a == 49 && b == 56 && d == 51 && a1 && b1 && d1, "%3.0f%%: dragged from 48 to %d, %d, %d (\"%s\") and it %s", s * 100, a, b, d, t.c_str(), a1 && b1 && d1 ? "stays absolute" : "CHANGES OVER"); }
}

// A setup must leave the host's automation alone: tests/host_led.inc for this window, see there. live12: act like Live 12, and the plugin is told that this is Live
struct Ear : IComponentHandler {      // what the plugin tells its host. Edits come back to it with the next buffer
    std::vector<std::pair<ParamID, double>> queue; int restarts = 0, titles = 0; int32 flags = 0;
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; } tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; } tresult PLUGIN_API performEdit(ParamID i, ParamValue v) override { queue.push_back({i, v}); return kResultOk; }
    tresult PLUGIN_API restartComponent(int32 f) override { (f == kParamTitlesChanged ? titles : restarts)++; flags |= f; return kResultOk; }
    tresult PLUGIN_API queryInterface(const TUID i, void** o) override { if (FUnknownPrivate::iidEqual(i, IComponentHandler::iid) || FUnknownPrivate::iidEqual(i, FUnknown::iid)) { *o = static_cast<IComponentHandler*>(this); return kResultOk; } *o = nullptr; return kNoInterface; } uint32 PLUGIN_API addRef() override { return 2; } uint32 PLUGIN_API release() override { return 1; }
};
struct Song {      // a plugin in a song, one buffer after the other
    Ear k; Host h; FUnknownPtr<IEditController> e; ProcessContext c = {}; int offset = 0;      // offset: the sample at which the queue reaches the plugin
    explicit Song(VST3::Hosting::Module& m) : h(m), e(h.c.get()) { e->setComponentHandler(&k); } ~Song() { h.close(); e->setComponentHandler(nullptr); }
    void run() { float l[512] = {}, q[512] = {}, *ch[2] = {l, q}; AudioBusBuffers out; out.numChannels = 2; out.silenceFlags = 0; out.channelBuffers32 = ch; EventList ev; ParameterChanges pc, po; for (auto& [id, v] : k.queue) { int32 i; if (auto* a = pc.addParameterData(id, i)) a->addPoint(offset, v, i); } k.queue.clear(); ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = 512; d.numOutputs = 1; d.outputs = &out; d.inputEvents = &ev; d.inputParameterChanges = &pc; d.outputParameterChanges = &po; d.processContext = &c; h.p->process(d); }
    double at(int ix) { return e->getParamNormalized(idOf(ix)); } void host(int ix, double n) { e->setParamNormalized(idOf(ix), n); k.queue.push_back({idOf(ix), n}); }
    std::vector<char> save() { MemoryStream t; h.c->getState(&t); return {t.getData(), t.getData() + t.getSize()}; } bool load(const std::vector<char>& b) { MemoryStream t; t.write((void*)b.data(), (int32)b.size(), nullptr); t.seek(0, IBStream::kIBSeekSet, nullptr); return h.c->setState(&t) == kResultOk; }
};
static int P(const char* k, int player) { for (int i = player < 0 ? 0 : NM + player * NQ;; i++) if (std::string(def(i).key) == k) return i; }
static void led(bool live12) {
    if (live12) SetEnvironmentVariableW(L"FO_LIVE", L"1"); auto m = module(); { Song p(*m); p.h.open(1, 0, 0); Page g; if (!g.open()) { CHECK(false, "no page"); return; }
    const auto live = [&](double s, std::function<void(double)> each = {}) { for (double t = 0; t < s; t += 512. / 48000) { if (each) each(t / s); p.run(); pump(512. / 48000 * .8); } }; const auto js = [&](const std::string& t) { g.eval(t + ";0"); };
    const auto pick = [&](const char* n) { js(std::string("$('#preset').value='") + n + "';$('#preset').onchange({target:$('#preset')})"); live(.7); }; const auto page = [&](const char* k, int who) { return g.num("readP([" + std::to_string(who) + ",'" + k + "'])"); };
    const int A = mUser + 2, B = mUser + 5, lev = P("level", 3), pl = P("place", 4), hp = P("hp", 4), lp = P("lp", 4); live(1.5);
    p.host(A, .6); live(.3); pick("Glass choir"); CHECK(p.at(A) != .6, "a macro turned while the song stands still goes back to rest with a new setup (%.2f)", p.at(A));
    // the song plays, and moves a macro, a level and a player
    p.offset = live12 ? 37 : 0; p.c.state = ProcessContext::kPlaying; live(1.5, [&](double t) { p.host(A, .2 + .5 * t); p.host(lev, .9 - .3 * t); p.host(pl, .3 + .3 * t); }); live(.3); const double a = p.at(A), l = p.at(lev), u = p.at(pl); p.k.restarts = p.k.titles = p.k.flags = 0; p.offset = 0;
    for (const char* n : {"Event horizon", "Slow brass", "Solar wind"}) { pick(n); CHECK(p.at(A) == a && p.at(lev) == l && std::fabs(p.at(pl) - u) < 1e-9, "%s leaves what the song automates: macro 3 at %.2f, level of 4 at %.2f, place of 5 at %.2f", n, p.at(A), p.at(lev), p.at(pl)); }
    if (live12) CHECK(p.k.restarts == 0 && p.k.titles == 6 && p.k.flags == kParamTitlesChanged, "Live hears of names only, after the names and again after the values (%d, %d)", p.k.titles, p.k.restarts); else CHECK(p.k.restarts == 3, "the host hears once of each setup (%d)", p.k.restarts);
    { const double x = page("u3", -1), y = page("level", 3); CHECK(std::fabs(x - toPlain(def(A), a)) < 1e-6 && std::fabs(y - toPlain(def(lev), l)) < 1e-6, "the window shows the same (%.2f, %.2f)", x, y); }
    { const double f = toPlain(def(hp), p.at(hp)), q = toPlain(def(lp), p.at(lp)); CHECK(std::fabs(placeOf(f, q) - u) < 1e-6 && std::fabs(page("lp", 4) / q - 1) < 1e-6, "player 5 has the shape of the new setup where the song wants it (%.0f to %.0f Hz)", f, q); }
    CHECK(std::fabs(toPlain(def(mRoom), p.at(mRoom)) - 8) < 1e-3, "everything else is the setup's (room %.1f s)", toPlain(def(mRoom), p.at(mRoom)));
    // saved, opened again, and a setup chosen before the song plays
    const auto s = p.save(); p.c.state = 0; CHECK(p.load(s), "a song with automation opens"); live(.5); pick("Tears in rain"); CHECK(p.at(A) == a && p.at(lev) == l, "and still keeps it with a new setup, before it has played (%.2f, %.2f)", p.at(A), p.at(lev));
    // the hand in the window wins: then the host has switched its automation off already
    js("S.macros.u3=.9;changed()"); live(1.3); pick("Pulsar"); CHECK(std::fabs(p.at(A) - toNorm(def(A), g.num("S.macros.u3"))) < 1e-9 && std::fabs(p.at(A) - .9) > .01 && std::fabs(p.at(A) - a) > .01, "a macro turned in the window goes back to rest again (%.2f)", p.at(A)); CHECK(p.at(lev) == l, "the others stay with the song");
    // what the window sends comes back a little later, and that is no automation
    p.c.state = ProcessContext::kPlaying; js("S.macros.u6=.3;changed()"); live(.03); js("S.macros.u6=.8;changed()"); live(.05); p.k.queue.push_back({idOf(B), .3}); live(.03); p.k.queue.push_back({idOf(B), .8}); live(.5); pick("Lost satellite"); CHECK(std::fabs(p.at(B) - .8) > .01, "late echoes of a hand in the window don't count as automation (%.2f)", p.at(B));
    if (live12) { const int C = mUser + 1, D = mUser + 7; p.host(C, .7); live(.3); pick("Woodwinds"); CHECK(std::fabs(p.at(C) - .7) > .01, "a macro turned in Live while the song plays goes back to rest (%.2f)", p.at(C)); p.c.state = 0; live(.2); p.host(C, .7); live(.2); p.c.projectTimeMusic = 8; p.host(D, .35); live(.3); pick("Pizzicato"); CHECK(std::fabs(p.at(C) - .7) > .01 && p.at(D) == .35, "what moves when the song is put somewhere else is automated (%.2f), a knob turned before is not (%.2f)", p.at(D), p.at(C)); }
    p.k.flags = 0; js("S.macros.u2Both=S.macros.u2Both?0:1;changed()"); const bool early = p.k.flags != 0; live(.4); CHECK((p.k.flags & kParamValuesChanged) == (live12 ? 0 : kParamValuesChanged) && p.k.flags, "the same when a macro becomes bipolar or unipolar (%d%s)", p.k.flags, early ? ", before the page had answered" : "");
    if (live12) { Song q(*m), z(*m); q.c.projectTimeMusic = z.c.projectTimeMusic = 20; q.k.queue.push_back({idOf(mVolume), q.at(mVolume)}); q.run(); z.run(); const int n = (int)q.save().size() - (int)z.save().size(); CHECK(n == 8, "what Live sends when a song opens is automated, before it has played (%d bytes more)", n); } }
    m.reset(); pump(.3); CHECK(!loaded(), "unloaded");
}

// What is on the screen where the window lies: the menu is a window of its own, which the page knows nothing about
static bool screen(const RECT& r, const std::string& file) {
    const int w = r.right - r.left, h = r.bottom - r.top; const HDC d = GetDC(nullptr), c = CreateCompatibleDC(d); const HBITMAP b = CreateCompatibleBitmap(d, w, h); const HGDIOBJ o = SelectObject(c, b); BitBlt(c, 0, 0, w, h, d, r.left, r.top, SRCCOPY | CAPTUREBLT); SelectObject(c, o); bool ok = false;
    { ComPtr<IWICImagingFactory> f; ComPtr<IWICBitmap> i; ComPtr<IWICStream> t; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> q; ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateBitmapFromHBITMAP(b, nullptr, WICBitmapIgnoreAlpha, &i)) && SUCCEEDED(f->CreateStream(&t)) && SUCCEEDED(t->InitializeFromFilename(wide(file).c_str(), GENERIC_WRITE)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) && SUCCEEDED(e->Initialize(t.Get(), WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&q, nullptr)) && SUCCEEDED(q->Initialize(nullptr)) && SUCCEEDED(q->WriteSource(i.Get(), nullptr)) && SUCCEEDED(q->Commit()) && SUCCEEDED(e->Commit()); }
    DeleteObject(b); DeleteDC(c); ReleaseDC(nullptr, d); return ok;
}

static void picture() {
    { auto m = module(); Host h(*m); h.open(1.5f, 0, 0); Page g; if (g.open()) { h.play(true); pump(1.5); g.eval(choose("Tears in rain") + "tab='Macros';buildAll();0"); pump(5); const std::string f = dir + "\\macros-150.png"; CHECK(g.picture(f), "%s, %s", f.c_str(), g.str("presetName").c_str()); } }
    { auto m = module(); Host h(*m); h.open(1, 0, 0); Page g; if (g.open()) { pump(1.5); const auto at = [&](const char* k) { return g.num(std::string("(()=>{const r=$('#preset').getBoundingClientRect();return r.") + k + "})()"); }; const double cx = at("left") + at("width") / 2, cy = at("top") + at("height") / 2; g.mouse("mousePressed", cx, cy, "left", 1); g.mouse("mouseReleased", cx, cy, "left", 0); pump(1.5);
        RECT r; GetWindowRect(h.top, &r); const std::string f = dir + "\\menu.png"; CHECK(screen(r, f), "%s", f.c_str()); } }
    auto m = module(); for (const float s : {1.f, 1.5f}) { Host h(*m); h.open(s, 0, 0); Page g; if (!g.open()) { CHECK(false, "no page"); continue; } h.play(true); g.eval("[...document.querySelectorAll('button')].find(b=>b.textContent.trim()==='Notes').click();S.players[1].fixed=1;S.players[1].floor=27;S.players[4].fixed=1;S.players[4].floor=54;changed();buildAll();0"); pump(5); const std::string f = dir + (s > 1 ? "\\03-window-150.png" : "\\03-window.png"); CHECK(g.picture(f), "%s, %d x %d", f.c_str(), h.rect().getWidth(), h.rect().getHeight()); }
}

int main() {
    int n = 0; wchar_t** w = CommandLineToArgvW(GetCommandLineW(), &n); std::vector<std::string> a; for (int i = 1; i < n; i++) a.push_back(narrow(w[i])); if (a.size() != 3) return 2;
    path = a[0]; dir = a[1]; const std::string what = a[2]; SetConsoleOutputCP(CP_UTF8); if (what != "unaware") SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); OleInitialize(nullptr); CreateDirectoryW(wide(dir).c_str(), nullptr);
    port = 20000 + (int)(GetCurrentProcessId() % 20000); SetEnvironmentVariableW(L"FO_TEST", L"1"); if (what == "aware" || what == "unaware") { shared(what == "unaware"); std::printf("%d failed\n", fails); return fails; }
    SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", (L"--remote-debugging-port=" + std::to_wstring(port)).c_str()); SetEnvironmentVariableW(L"WEBVIEW2_USER_DATA_FOLDER", wide(dir + "\\data " + what).c_str());
    if (what == "basics") basics(); else if (what == "sizes") sizes(); else if (what == "closing") closing(); else if (what == "many") many(); else if (what == "load") load(); else if (what == "picture") picture(); else if (what == "drag") drag(); else if (what == "corner") corner(); else if (what == "again" || what == "bighost") again(what == "bighost"); else if (what == "setups") setups(); else if (what == "octave") octave(); else if (what == "led" || what == "ledlive") led(what == "ledlive"); else return 2;
    std::printf("%d failed\n", fails); return fails;
}
