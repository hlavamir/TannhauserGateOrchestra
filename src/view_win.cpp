// The plugin window on Windows: Microsoft's web view (WebView2) showing ui.html. What the page and the plugin tell each other is in bridge.h.
// Two kinds of size: the page and the song count in points, the host in pixels. scale says how many pixels a point has.
#include "bridge.h"
#include "view.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "public.sdk/source/main/moduleinit.h"
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wrl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <atomic>
#include <memory>
#include <thread>

namespace fo {
using namespace Steinberg; using namespace Microsoft::WRL;
class View;

namespace {
constexpr const wchar_t* NAME = L"Tannhauser Gate Orchestra window"; constexpr COLORREF DARK = RGB(12, 12, 13);
constexpr const wchar_t* RUNTIME = L"https://developer.microsoft.com/microsoft-edge/webview2/";
constexpr UINT CHOSEN = WM_APP, OPEN = WM_APP + 1, RESCALE = WM_APP + 2; constexpr UINT_PTR TICK = 1, AGAIN = 2;
HINSTANCE self() { HMODULE h = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&self, &h); return h; }
std::wstring wide(const std::string& s) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), (int)w.size()); return w; }
std::string narrow(const wchar_t* w) { const int n = (int)wcslen(w); std::string s((size_t)WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w, n, s.data(), (int)s.size(), nullptr, nullptr); return s; }
std::wstring text(HRESULT (STDMETHODCALLTYPE ICoreWebView2WebMessageReceivedEventArgs::*f)(LPWSTR*), ICoreWebView2WebMessageReceivedEventArgs* a) { LPWSTR t = nullptr; std::wstring s; if (SUCCEEDED((a->*f)(&t)) && t) s = t; CoTaskMemFree(t); return s; }

constexpr const wchar_t* AUDIO = L"*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.mp3;*.m4a;*.mp4;*.aac;*.wma";
bool isAudio(const std::wstring& f) { const size_t d = f.rfind(L'.'); if (d == std::wstring::npos || f.find(L'\\', d) != std::wstring::npos) return false; std::wstring e = L"*" + f.substr(d) + L";", all = std::wstring(AUDIO) + L";"; CharLowerW(e.data()); return all.find(e) != std::wstring::npos; }

// Arrows, page up and down, tab, return, escape, and delete stay in the page. Delete always: it frees modulation here, and in Live it would delete the device
bool ours(UINT k) { switch (k) { case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT: case VK_TAB: case VK_RETURN: case VK_ESCAPE: case VK_BACK: case VK_DELETE: return true; } return false; }
// Runs before the page. The browser reports shortcuts and the like by itself (AcceleratorKeyPressed), but not letters and space, which must still start Live
constexpr const char* FIRST = R"((()=>{const ours=/^(Arrow|Page|Tab$|Enter$|Escape$|Backspace$|Delete$)/;for(const t of['keydown','keyup'])addEventListener(t,e=>{if(ours.test(e.key)||e.target.tagName==='INPUT')return;e.preventDefault();e.stopImmediatePropagation();)"
    R"(chrome.webview.postMessage({key:[+(t==='keydown'),e.keyCode,e.key.length===1?e.key.charCodeAt(0):0,+(e.location===3),+e.repeat]})},true)})();)"
    // Audio files dropped on the window, from Explorer or from Live's browser. Only the browser's own window is asked about them, and only the page can pass them on. What has no type here is looked at by its name later
    R"((()=>{const lit=on=>document.body.classList.toggle('drop',on),ok=e=>e.dataTransfer.effectAllowed!=='move'&&[...e.dataTransfer.items].some(i=>i.kind==='file'&&(!i.type||/^audio|mp4$/.test(i.type)));)"
    R"(for(const t of['dragenter','dragover'])addEventListener(t,e=>{const o=ok(e);e.preventDefault();e.dataTransfer.dropEffect=!o?'none':/^link/.test(e.dataTransfer.effectAllowed)?'link':'copy';lit(o)});)"
    R"(addEventListener('dragleave',e=>{if(!e.relatedTarget)lit(false)});addEventListener('drop',e=>{e.preventDefault();lit(false);if(e.dataTransfer.files.length)chrome.webview.postMessageWithAdditionalObjects({files:1},e.dataTransfer.files)})})();)"
    // While the size changes, the finished pictures are only stretched. Drawn anew for every size, the page can't keep up with the mouse. Once the size rests, or the corner is let go, everything becomes sharp again.
    // For the page this looks as if the screen changed its resolution the other way round. If it really has changed, nothing is held, and neither for a single new size
    R"((()=>{const real=Object.getOwnPropertyDescriptor(window,'devicePixelRatio'),now=()=>real.get.call(window);let at=now(),on=false,held=false,timer=0,last=-1e9;const app=()=>document.querySelector('#app'),)"
    R"(rest=ms=>{clearTimeout(timer);timer=setTimeout(()=>{if(!on||held)return;on=false;Object.defineProperty(window,'devicePixelRatio',real);app().style.willChange='';fit()},ms)};)"
    R"(addEventListener('resize',()=>{const d=now();if(d!==at){at=d;held=false;rest(0);return}const t=performance.now(),more=held||t-last<250;last=t;if(!on&&!more||!app()||typeof SCALE!=='number')return;)"
    R"(if(!on){on=true;const k=d*SCALE;Object.defineProperty(window,'devicePixelRatio',{configurable:true,enumerable:true,get:()=>k/SCALE});app().style.willChange='transform'}rest(250)});)"
    R"(addEventListener('pointerdown',e=>{held=e.target.id==='grip'},true);for(const t of['pointerup','pointercancel'])addEventListener(t,()=>{if(held){held=false;rest(60)}},true)})();)"
    // The browser doesn't notice when the window is covered, and would go on drawing. So we tell the page when its pictures have to wait
    R"((()=>{const next=requestAnimationFrame.bind(window);let wait=null;window.requestAnimationFrame=f=>wait?wait.push(f):next(f);window.FO.rest=on=>{const w=wait;wait=on?wait||[]:null;if(!on&&w)w.forEach(next)}})();)";

// Everything the browser may still call after the window has gone holds one of these. It knows whether there is still a view.
std::atomic<int> links{0};
struct Tie { View* view; bool ole; explicit Tie(View* v) : view(v), ole(SUCCEEDED(OleInitialize(nullptr))) { links++; } ~Tie() { if (ole) OleUninitialize(); links--; } };

struct Dpi { DPI_AWARENESS_CONTEXT old; explicit Dpi(HWND w) : old(SetThreadDpiAwarenessContext(GetWindowDpiAwarenessContext(w))) {} ~Dpi() { if (old) SetThreadDpiAwarenessContext(old); } };      // so that all coordinates are counted like those of this window

// The browser asks Windows to favour its processes while the host is in front. The first Windows 11 refuses that to everybody but itself, and reads the host's whole program file each time to find out:
// a third of a second and more for a big host like Live, several times in a row, while nothing else gets through to the page. It can be told by the function that is there, but not yet public. So the browser is asked to do without
ComPtr<ICoreWebView2EnvironmentOptions> options() {
    constexpr const char* F = "SetAdditionalForegroundBoostProcesses"; const HMODULE u = GetModuleHandleW(L"user32"), k = GetModuleHandleW(L"win32u"); if (!u || !k || GetProcAddress(u, F) || !GetProcAddress(k, ("NtUser" + std::string(F)).c_str())) return nullptr;
    const auto o = Make<CoreWebView2EnvironmentOptions>(); if (o) o->put_AdditionalBrowserArguments(L"--disable-features=msForegroundBoost"); return o;
}

// Most of the time a window takes to open goes into starting the browser. An empty page that nobody sees keeps it running once a window was open, and for ten minutes after the last one was closed.
struct Warm { std::shared_ptr<Tie> tie = std::make_shared<Tie>(nullptr); std::wstring dir; HWND in = nullptr; ComPtr<ICoreWebView2Controller> ctl; DWORD thread = GetCurrentThreadId(); };
std::shared_ptr<Warm> warm; int views = 0;      // both only used by the thread of the windows
void cool() { if (!warm || warm->thread != GetCurrentThreadId()) return; const auto w = std::move(warm); warm.reset(); if (w->ctl) w->ctl->Close(); w->ctl.Reset(); if (w->in) DestroyWindow(w->in); }
void keepWarm(ICoreWebView2Environment* e, const std::wstring& dir, HWND like) {
    if (!e || (warm && (warm->dir == dir || warm->thread != GetCurrentThreadId()))) return;
    cool(); const Dpi same(like); const auto w = std::make_shared<Warm>(); w->dir = dir; w->in = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, self(), nullptr); if (!w->in) return;
    warm = w; const auto ready = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([k = std::weak_ptr<Warm>(w), t = w->tie](HRESULT, ICoreWebView2Controller* c) -> HRESULT { if (!c) return S_OK; if (const auto q = k.lock(); q && q == warm) { q->ctl = c; c->put_IsVisible(FALSE); } else c->Close(); return S_OK; });
    ComPtr<ICoreWebView2Environment10> e10; ComPtr<ICoreWebView2ControllerOptions> o; if (SUCCEEDED(e->QueryInterface(IID_PPV_ARGS(&e10))) && SUCCEEDED(e10->CreateCoreWebView2ControllerOptions(&o))) { o->put_IsInPrivateModeEnabled(TRUE); e10->CreateCoreWebView2ControllerWithOptions(w->in, o.Get(), ready.Get()); }
}
void viewOpens() { if (!views++ && warm) KillTimer(warm->in, 1); }
void viewCloses() { if (!--views && warm) SetTimer(warm->in, 1, 600000, [](HWND w, UINT, UINT_PTR i, DWORD) { KillTimer(w, i); cool(); }); }

// If one is left when the host unloads us, our code has to stay in memory.
ModuleTerminator atEnd([] { cool(); HMODULE h; if (links) GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&self, &h); });

// Choosing a file happens on a thread of its own: the host goes on as usual and may even close the window meanwhile. The thread keeps our code in memory.
struct Asking { std::atomic<bool> closed{false}, done{false}; std::wstring folder, path; HWND owner = nullptr, tell = nullptr; };
thread_local IFileOpenDialog* dialog = nullptr; thread_local Asking* asked = nullptr;
void choosing(std::shared_ptr<Asking> a) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    { ComPtr<IFileOpenDialog> d; ComPtr<IShellItem> i; LPWSTR p = nullptr; const COMDLG_FILTERSPEC kinds[] = {{L"Audio", AUDIO}, {L"All files", L"*.*"}};
      if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) {
          FILEOPENDIALOGOPTIONS o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR); d->SetFileTypes(2, kinds); d->SetTitle(L"Choose a recording for the sampler"); d->SetOkButtonLabel(L"Load");
          if (!a->folder.empty() && SUCCEEDED(SHCreateItemFromParsingName(a->folder.c_str(), nullptr, IID_PPV_ARGS(&i)))) d->SetFolder(i.Get());
          dialog = d.Get(); asked = a.get(); const UINT_PTR t = SetTimer(nullptr, 0, 100, [](HWND, UINT, UINT_PTR, DWORD) { ComPtr<IOleWindow> o; HWND w = nullptr; if (asked && asked->closed && dialog && SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&o))) && SUCCEEDED(o->GetWindow(&w))) PostMessageW(w, WM_COMMAND, IDCANCEL, 0); });
          if (!a->closed && SUCCEEDED(d->Show(a->owner)) && SUCCEEDED(d->GetResult(i.ReleaseAndGetAddressOf())) && SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) a->path = p;
          KillTimer(nullptr, t); dialog = nullptr; asked = nullptr; CoTaskMemFree(p);
      } }
    if (SUCCEEDED(com)) CoUninitialize();
    a->done = true; PostMessageW(a->tell, CHOSEN, 0, 0);
}
}  // namespace

class View : public Vst::EditorView, public IPlugViewContentScaleSupport, public Bridge {
  public:
    explicit View(Plugin* p) : EditorView(p), Bridge(p) { scale = GetDpiForSystem() / 96.; pts = fitting(nullptr); rect = pixels(pts); }
    ~View() override { close(); }

    tresult PLUGIN_API isPlatformTypeSupported(FIDString t) SMTG_OVERRIDE { return FIDStringsEqual(t, kPlatformTypeHWND) ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API canResize() SMTG_OVERRIDE { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r) SMTG_OVERRIDE {      // always the same shape: follow the side that was dragged, or the corner
        const int w = r->getWidth(), h = r->getHeight(), n = widthFor(w / scale); ViewRect to = pixels(n);
        if (to.getWidth() != w || to.getHeight() != h) to = pixels(h == rect.getHeight() ? n : widthFor(w == rect.getWidth() ? h / scale * UI_W / UI_H : along(w / scale, h / scale)));
        r->right = r->left + to.getWidth(); r->bottom = r->top + to.getHeight(); return kResultTrue;
    }
    tresult PLUGIN_API onSize(ViewRect* r) SMTG_OVERRIDE {
        if (!r) return kInvalidArgument;
        const ViewRect now = pixels(pts); if (r->getWidth() != now.getWidth() || r->getHeight() != now.getHeight()) { plug->uiW = pts = (int)std::lround(r->getWidth() / scale); plug->uiH = (int)std::lround(r->getHeight() / scale); }
        rect = *r; place(); return kResultTrue;
    }
    tresult PLUGIN_API setContentScaleFactor(ScaleFactor f) SMTG_OVERRIDE { if (!(f > .2f && f < 10)) return kInvalidArgument; told = true; rescale(f); return kResultTrue; }
    tresult PLUGIN_API attached(void* parent, FIDString type) SMTG_OVERRIDE {
        if (isPlatformTypeSupported(type) != kResultTrue || !parent || root) return kResultFalse;
        const HWND in = (HWND)parent; const Dpi same(in); link = std::make_shared<Tie>(this); tries = 0; note.clear();
        WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = self(); c.lpszClassName = NAME; c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); RegisterClassW(&c);
        root = CreateWindowExW(0, NAME, L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, rect.getWidth(), rect.getHeight(), in, nullptr, c.hInstance, this);
        if (!root) { link.reset(); return kResultFalse; }
        viewOpens(); since = GetTickCount64(); hint = false; SetTimer(root, TICK, 30, nullptr);
        PostMessageW(root, RESCALE, 0, 0); start(); return EditorView::attached(parent, type);
    }
    tresult PLUGIN_API removed() SMTG_OVERRIDE { close(); return EditorView::removed(); }
    DELEGATE_REFCOUNT(EditorView)
    tresult PLUGIN_API queryInterface(const TUID iid, void** o) SMTG_OVERRIDE { QUERY_INTERFACE(iid, o, IPlugViewContentScaleSupport::iid, IPlugViewContentScaleSupport) return EditorView::queryInterface(iid, o); }

  private:
    // ---- the browser. It starts bit by bit, and at each step the window may already be gone ----
    template <class I, class F> ComPtr<I> then(F f) { return Callback<I>([l = link, f](auto*... a) -> HRESULT { if (IPtr<View> v = l->view) f(v.get(), a...); return S_OK; }); }
    template <class I, class F> ComPtr<I> done(F f) { return Callback<I>([l = link, f](HRESULT r, auto a) -> HRESULT { if (IPtr<View> v = l->view) f(v.get(), r, a); return S_OK; }); }

    void start() {
        PWSTR p = nullptr; std::wstring dir; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) dir = p; CoTaskMemFree(p);
        dir += L"\\Tannhauser Gate Orchestra"; CreateDirectoryW(dir.c_str(), nullptr); dir += L"\\Window"; CreateDirectoryW(dir.c_str(), nullptr);
        // Hosts can only share a browser if they treat high resolutions alike, so each kind of host has a folder of its own: 0, 1 or 2. The second number is for when something is wrong with a folder
        dir += L"\\" + std::to_wstring((int)GetAwarenessFromDpiAwarenessContext(GetWindowDpiAwarenessContext(root))); if (tries) dir += L"-" + std::to_wstring(tries + 1);
        folder = dir; const HRESULT r = link->ole ? CreateCoreWebView2EnvironmentWithOptions(nullptr, dir.c_str(), options().Get(), done<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([](View* v, HRESULT q, ICoreWebView2Environment* e) { if (FAILED(q) || !e) v->failed(q); else v->control(e); }).Get()) : E_FAIL;
        if (FAILED(r)) failed(r);
    }
    void control(ICoreWebView2Environment* e) {
        env = e; const Dpi same(root); const auto ready = done<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([](View* v, HRESULT q, ICoreWebView2Controller* c) { if (FAILED(q) || !c) v->failed(q); else v->begin(c); });
        HRESULT r = E_NOINTERFACE; ComPtr<ICoreWebView2Environment10> e10; ComPtr<ICoreWebView2ControllerOptions> o; ComPtr<ICoreWebView2ControllerOptions3> o3;
        if (SUCCEEDED(ComPtr<ICoreWebView2Environment>(e).As(&e10)) && SUCCEEDED(e10->CreateCoreWebView2ControllerOptions(&o))) { o->put_IsInPrivateModeEnabled(TRUE); if (SUCCEEDED(o.As(&o3))) o3->put_DefaultBackgroundColor({255, 12, 12, 13}); r = e10->CreateCoreWebView2ControllerWithOptions(root, o.Get(), ready.Get()); }
        if (r == E_NOINTERFACE) r = e->CreateCoreWebView2Controller(root, ready.Get());
        if (FAILED(r)) failed(r);
    }
    void failed(HRESULT r) {
        drop(); if (r == E_ABORT) return;
        if (r != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && ++tries < 3) { SetTimer(root, AGAIN, 300, nullptr); return; }
        wchar_t n[12]; swprintf_s(n, L"%08lX", (unsigned long)r); note = r == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ? L"This window needs the Microsoft Edge WebView2 Runtime.\nThe sound works without it.\n\nClick here to get it from Microsoft, then open the window again." : L"The window could not be opened (error " + std::wstring(n) + L").\nThe sound works without it. Close the window and open it again."; click = r == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND); InvalidateRect(root, nullptr, TRUE);
    }
    void begin(ICoreWebView2Controller* c) {
        ctl = c; if (FAILED(ctl->get_CoreWebView2(&web)) || !web) { failed(E_FAIL); return; }
        awake = true; ComPtr<ICoreWebView2Controller2> c2; if (SUCCEEDED(ctl.As(&c2))) c2->put_DefaultBackgroundColor({255, 12, 12, 13});      // no white flash while it loads. Until then it lies beside the window, see place(): hiding and showing it would ask Windows again, see options()
        ComPtr<ICoreWebView2Controller3> c3; if (SUCCEEDED(ctl.As(&c3))) { c3->put_BoundsMode(COREWEBVIEW2_BOUNDS_MODE_USE_RAW_PIXELS); c3->put_ShouldDetectMonitorScaleChanges(FALSE); }
        place(); tame(); EventRegistrationToken t;
        ctl->add_AcceleratorKeyPressed(then<ICoreWebView2AcceleratorKeyPressedEventHandler>([](View* v, ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* a) {
            UINT k = 0; INT l = 0; COREWEBVIEW2_KEY_EVENT_KIND e; if (FAILED(a->get_VirtualKey(&k)) || ours(k) || FAILED(a->get_KeyEventKind(&e))) return;
            if (v->typing && e < 2) return;      // in the name of a macro: copy, paste and the like are for the text
            a->put_Handled(TRUE); a->get_KeyEventLParam(&l); static const UINT KIND[] = {WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN, WM_SYSKEYUP}; v->toHost(KIND[e & 3], k, l); }).Get(), &t);
        ctl->add_MoveFocusRequested(then<ICoreWebView2MoveFocusRequestedEventHandler>([](View* v, ICoreWebView2Controller* q, ICoreWebView2MoveFocusRequestedEventArgs* a) { COREWEBVIEW2_MOVE_FOCUS_REASON r; if (SUCCEEDED(a->get_Reason(&r))) { a->put_Handled(TRUE); q->MoveFocus(r); } }).Get(), &t);      // tab goes round in the page
        web->add_WebMessageReceived(then<ICoreWebView2WebMessageReceivedEventHandler>([](View* v, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) { const std::string m = narrow(text(&ICoreWebView2WebMessageReceivedEventArgs::get_WebMessageAsJson, a).c_str()); if (m == "{\"files\":1}") v->dropped(a); else v->posted(m); }).Get(), &t);
        // The page never leaves. A clicked link opens in the user's browser
        web->add_NavigationStarting(then<ICoreWebView2NavigationStartingEventHandler>([](View* v, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) {
            if (v->mine) { v->mine = false; return; } a->put_Cancel(TRUE); BOOL by = FALSE; LPWSTR u = nullptr; a->get_IsUserInitiated(&by); if (by && SUCCEEDED(a->get_Uri(&u))) v->outside(u); CoTaskMemFree(u); }).Get(), &t);
        web->add_FrameNavigationStarting(then<ICoreWebView2NavigationStartingEventHandler>([](View*, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) { a->put_Cancel(TRUE); }).Get(), &t);
        web->add_NewWindowRequested(then<ICoreWebView2NewWindowRequestedEventHandler>([](View* v, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) { a->put_Handled(TRUE); BOOL by = FALSE; LPWSTR u = nullptr; a->get_IsUserInitiated(&by); if (by && SUCCEEDED(a->get_Uri(&u))) v->outside(u); CoTaskMemFree(u); }).Get(), &t);
        web->add_NavigationCompleted(then<ICoreWebView2NavigationCompletedEventHandler>([](View* v, ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) { BOOL ok = FALSE; if (SUCCEEDED(a->get_IsSuccess(&ok)) && ok) v->loaded(); }).Get(), &t);
        web->add_ProcessFailed(then<ICoreWebView2ProcessFailedEventHandler>([](View* v, ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* a) {      // the page's process has died: show it again
            COREWEBVIEW2_PROCESS_FAILED_KIND k; if (FAILED(a->get_ProcessFailedKind(&k)) || (k != COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED && k != COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED)) return;
            v->alive = false; v->dead = k == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED; if (v->deaths++ < 10) SetTimer(v->root, AGAIN, 300, nullptr); }).Get(), &t);
        web->add_PermissionRequested(then<ICoreWebView2PermissionRequestedEventHandler>([](View*, ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* a) { a->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY); }).Get(), &t);
        ComPtr<ICoreWebView2_4> w4; if (SUCCEEDED(web.As(&w4))) w4->add_DownloadStarting(then<ICoreWebView2DownloadStartingEventHandler>([](View*, ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* a) { a->put_Cancel(TRUE); }).Get(), &t);
        ComPtr<ICoreWebView2_18> w18; if (SUCCEEDED(web.As(&w18))) w18->add_LaunchingExternalUriScheme(then<ICoreWebView2LaunchingExternalUriSchemeEventHandler>([](View*, ICoreWebView2*, ICoreWebView2LaunchingExternalUriSchemeEventArgs* a) { a->put_Cancel(TRUE); }).Get(), &t);
        web->AddScriptToExecuteOnDocumentCreated(wide(intro() + FIRST).c_str(), done<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([](View* v, HRESULT, LPCWSTR) { v->load(); }).Get());
    }
    void tame() {      // it is a plugin, not a browser
        ComPtr<ICoreWebView2Settings> s; if (FAILED(web->get_Settings(&s))) return;
        s->put_AreDefaultContextMenusEnabled(FALSE); s->put_AreDevToolsEnabled(FALSE); s->put_IsStatusBarEnabled(FALSE); s->put_IsZoomControlEnabled(FALSE); s->put_IsBuiltInErrorPageEnabled(FALSE); s->put_AreDefaultScriptDialogsEnabled(FALSE); s->put_AreHostObjectsAllowed(FALSE);
        ComPtr<ICoreWebView2Settings3> s3; if (SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
        ComPtr<ICoreWebView2Settings4> s4; if (SUCCEEDED(s.As(&s4))) { s4->put_IsGeneralAutofillEnabled(FALSE); s4->put_IsPasswordAutosaveEnabled(FALSE); }
        ComPtr<ICoreWebView2Settings5> s5; if (SUCCEEDED(s.As(&s5))) s5->put_IsPinchZoomEnabled(FALSE);
        ComPtr<ICoreWebView2Settings6> s6; if (SUCCEEDED(s.As(&s6))) s6->put_IsSwipeNavigationEnabled(FALSE);
        ComPtr<ICoreWebView2Settings8> s8; if (SUCCEEDED(s.As(&s8))) s8->put_IsReputationCheckingRequired(FALSE);      // the page comes from the plugin, nobody has to look it up
    }
    void load() {
        std::wstring f(32768, 0); f.resize(GetModuleFileNameW(self(), f.data(), (DWORD)f.size())); for (int i = 0; i < 2; i++) f.resize(std::min(f.size(), f.find_last_of(L'\\'))); f += L"\\Resources\\ui.html"; if (f.size() > 247 && f.compare(0, 2, L"\\\\")) f = L"\\\\?\\" + f;
        std::string h; const HANDLE q = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (q != INVALID_HANDLE_VALUE) { char b[16384]; for (DWORD n = 0; ReadFile(q, b, sizeof b, &n, nullptr) && n;) h.append(b, n); CloseHandle(q); }
        if (h.empty()) h = "<body style='background:#0c0c0d;color:#ddd;font:14px sans-serif;padding:40px'>The interface file is missing. Install Tannh&auml;user Gate Orchestra again.</body>";
        mine = true; if (FAILED(web->NavigateToString(wide(h).c_str()))) mine = false;
    }
    void loaded() { fresh(); alive = seen = true; busy = 0; looks = 0; place(); show(); keepWarm(env.Get(), folder, root); }
    void again() { if (!root) return; if (dead || !web) { if (dead) cool(); drop(); dead = false; start(); } else load(); }
    void drop() { alive = false; if (ctl) ctl->Close(); web.Reset(); ctl.Reset(); env.Reset(); }
    void run(const std::string& script) { busy++; if (FAILED(web->ExecuteScript(wide(script).c_str(), done<ICoreWebView2ExecuteScriptCompletedHandler>([](View* v, HRESULT, LPCWSTR) { if (v->busy) v->busy--; }).Get()))) busy = 0; }

    // ---- about 30 times a second ----
    void show() {
        if (!alive && !hint && note.empty() && GetTickCount64() - since > 400) { hint = true; InvalidateRect(root, nullptr, TRUE); }
        if (!web || !alive) return;
        const HWND top = GetAncestor(root, GA_ROOT); DWORD away = 0; DwmGetWindowAttribute(top, DWMWA_CLOAKED, &away, sizeof away); const bool on = IsWindowVisible(root) && !IsIconic(top) && !away;
        if (on != awake) { ctl->put_IsVisible(on); awake = on; looks = 0; }      // sends the page to sleep
        if (!on) return;
        RECT r; GetWindowRect(root, &r); if (r.left != at.x || r.top != at.y) { at = {r.left, r.top}; ctl->NotifyParentWindowPositionChanged(); looks = 0; }      // for lists that open over the page
        if (!seen || looks++ % 8 == 0) { const bool s = !covered(top, r); if (s != seen) run(s ? "FO.rest(0);0" : "FO.rest(1);0"); seen = s; }
        if (seen && busy < 3) run(tick());      // if the page can't keep up, it gets the next one
    }
    static bool covered(HWND top, const RECT& r) {      // is there anything left of the window under all the others?
        const int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN); HRGN left = CreateRectRgnIndirect(&r), other = CreateRectRgn(x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN), y + GetSystemMetrics(SM_CYVIRTUALSCREEN)); int is = CombineRgn(left, left, other, RGN_AND), n = 0;
        for (HWND w = GetWindow(top, GW_HWNDPREV); w && is != NULLREGION && n < 1000; w = GetWindow(w, GW_HWNDPREV), n++) {
            RECT q, both; DWORD away = 0; if (!IsWindowVisible(w) || IsIconic(w) || (GetWindowLongW(w, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) || !GetWindowRect(w, &q)) continue;
            if (!IsZoomed(w)) InflateRect(&q, -8, -8);      // the frame of a window is wider than it looks
            if (!IntersectRect(&both, &q, &r) || GetWindowRgnBox(w, &both) != ERROR || (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &away, sizeof away)) && away)) continue;
            SetRectRgn(other, q.left, q.top, q.right, q.bottom); is = CombineRgn(left, left, other, RGN_DIFF);
        }
        DeleteObject(left); DeleteObject(other); return is == NULLREGION;
    }

    // ---- keys, links, recordings ----
    void posted(const std::string& json) {
        if (json.compare(0, 7, "{\"key\":")) { message(json); return; }
        Json m; Json::parse(json, m); const auto k = m["key"].numbers(); if (k.size() != 5) return;
        const bool down = k[0] > 0, sys = GetKeyState(VK_MENU) < 0 && GetKeyState(VK_CONTROL) >= 0; UINT v = (UINT)k[1]; if (k[2] > 0 && !(k[3] > 0)) { const SHORT s = VkKeyScanW((WCHAR)k[2]); if (s != -1) v = LOBYTE(s); }      // the key that makes this letter on this keyboard
        if (v < 8 || v > 254 || v == VK_PROCESSKEY) return;
        toHost(sys ? down ? WM_SYSKEYDOWN : WM_SYSKEYUP : down ? WM_KEYDOWN : WM_KEYUP, v, (LPARAM)(1 | MapVirtualKeyW(v, MAPVK_VK_TO_VSC) << 16 | (down ? k[4] > 0 ? 1u << 30 : 0 : 3u << 30) | (sys ? 1u << 29 : 0)));
    }
    void toHost(UINT m, UINT k, LPARAM l) { if (!ours(k)) PostMessageW(GetAncestor(root, GA_ROOT), m, k, l); }      // as if the host's own window had the focus
    void outside(const wchar_t* u) { if (_wcsnicmp(u, L"https://", 8)) return; url = u; PostMessageW(root, OPEN, 0, 0); }
    void open() {      // tests only get to know about it
        const std::wstring u = std::move(url); url.clear(); if (u.empty()) return;
        if (GetEnvironmentVariableW(L"FO_TEST", nullptr, 0)) { COPYDATASTRUCT d = {1, (DWORD)(u.size() * 2), (void*)u.data()}; SendMessageW(GetParent(root), WM_COPYDATA, (WPARAM)root, (LPARAM)&d); } else ShellExecuteW(root, L"open", u.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    void choose() override {
        if (asking && !asking->done) return;
        asking = std::make_shared<Asking>(); asking->folder = wide(plug->recording().path); asking->folder.resize(std::min(asking->folder.size(), asking->folder.find_last_of(L'\\'))); if (asking->folder.find(L'\\') == std::wstring::npos) asking->folder.clear();
        asking->owner = GetAncestor(root, GA_ROOT); asking->tell = root; std::thread(choosing, asking).detach();
    }
    void dropped(ICoreWebView2WebMessageReceivedEventArgs* a) {      // takes the first audio file
        ComPtr<ICoreWebView2WebMessageReceivedEventArgs2> a2; ComPtr<ICoreWebView2ObjectCollectionView> all; UINT32 n = 0; if (FAILED(a->QueryInterface(IID_PPV_ARGS(&a2))) || FAILED(a2->get_AdditionalObjects(&all)) || !all) return;
        all->get_Count(&n); for (UINT32 i = 0; i < n; i++) { ComPtr<IUnknown> u; ComPtr<ICoreWebView2File> f; LPWSTR p = nullptr; if (FAILED(all->GetValueAtIndex(i, &u)) || !u || FAILED(u.As(&f)) || FAILED(f->get_Path(&p)) || !p) continue; const std::wstring w = p; CoTaskMemFree(p); if (isAudio(w)) { take(narrow(w.c_str())); return; } }
    }
    void chosen() { if (asking && asking->done) { const std::string p = narrow(asking->path.c_str()); asking.reset(); if (!p.empty()) take(p); } }

    // ---- size ----
    ViewRect pixels(int w) const { return ViewRect(0, 0, (int32)std::lround(w * scale), (int32)std::lround(heightFor(w) * scale)); }
    int fitting(HWND in) const {      // the width from the song, unless the screen is too small for it: then its edges could not be reached
        MONITORINFO m = {}; m.cbSize = sizeof m; const POINT zero = {}; if (!GetMonitorInfoW(in ? MonitorFromWindow(in, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(zero, MONITOR_DEFAULTTOPRIMARY), &m)) return plug->uiW;
        const double w = (m.rcWork.right - m.rcWork.left) / scale - 16, h = (m.rcWork.bottom - m.rcWork.top) / scale - 48; return std::min(plug->uiW, widthFor(std::floor(std::min(w, h * UI_W / UI_H))));
    }
    void rescale(double s) {
        const bool other = std::fabs(s - scale) > 1e-6; scale = s; if (!root) { pts = fitting(nullptr); rect = pixels(pts); return; }
        const Dpi same(root); if (other) pts = fitting(root);
        const ViewRect r = pixels(pts); if (r.getWidth() != rect.getWidth() || r.getHeight() != rect.getHeight()) resize(r); place();
    }
    void resize(ViewRect r) { if (plugFrame) plugFrame->resizeView(this, &r); }
    void ask(double width) override { const ViewRect r = pixels(widthFor(width)); if (r.getWidth() != rect.getWidth() || r.getHeight() != rect.getHeight()) resize(r); }
    void grip(int k) override {
        const Dpi same(root); POINT m; if (!GetCursorPos(&m)) return;
        if (k == 1) { from = m; fromW = rect.getWidth() / scale; gripping = true; }
        else if (gripping) { gripping = k != 0; ask(fromW + along((m.x - from.x) / scale, (m.y - from.y) / scale)); }
    }
    void place() {
        if (!root) return;
        const Dpi same(root); const RECT r = {0, 0, rect.getWidth(), rect.getHeight()}; SetWindowPos(root, nullptr, 0, 0, r.right, r.bottom, SWP_NOZORDER | SWP_NOACTIVATE); if (!ctl) return;
        ComPtr<ICoreWebView2Controller3> c3; if (SUCCEEDED(ctl.As(&c3))) c3->put_RasterizationScale(scale); ctl->put_Bounds(alive ? r : RECT{r.right, 0, 2 * r.right, r.bottom});
    }

    // ---- our own window: a dark area with the browser in it ----
    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
        if (m == WM_NCCREATE) SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)b)->lpCreateParams);
        const IPtr<View> v = m == WM_NCCREATE ? nullptr : (View*)GetWindowLongPtrW(w, GWLP_USERDATA); return v ? v->handle(w, m, a, b) : DefWindowProcW(w, m, a, b);
    }
    LRESULT handle(HWND w, UINT m, WPARAM a, LPARAM b) {
        switch (m) {
            case WM_TIMER: if (a == TICK) show(); else { KillTimer(w, AGAIN); again(); } return 0;
            case CHOSEN: chosen(); return 0;
            case OPEN: open(); return 0;
            case RESCALE: case WM_DPICHANGED_AFTERPARENT: rescale(told ? scale : GetDpiForWindow(w) / 96.); return 0;
            case WM_SETFOCUS: if (ctl && awake) ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
            case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP: toHost(m, (UINT)a, b); return 0;
            case WM_LBUTTONUP: if (click) { url = RUNTIME; open(); } return 0;
            case WM_ERASEBKGND: { RECT r; GetClientRect(w, &r); const HBRUSH h = CreateSolidBrush(DARK); FillRect((HDC)a, &r, h); DeleteObject(h); return 1; }
            case WM_PAINT: {
                PAINTSTRUCT p; const HDC d = BeginPaint(w, &p); if (const std::wstring say = !note.empty() ? note : hint && !alive ? L"Opening \x2026" : L""; !say.empty()) { RECT r, n; GetClientRect(w, &r); n = r; const HFONT f = CreateFontW(-(int)std::lround(15 * scale), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); const HGDIOBJ o = SelectObject(d, f); SetBkMode(d, TRANSPARENT); SetTextColor(d, note.empty() ? RGB(110, 110, 112) : RGB(221, 221, 221));
                    DrawTextW(d, say.c_str(), -1, &n, DT_CENTER | DT_WORDBREAK | DT_CALCRECT); const int h = n.bottom; n = r; n.top = (r.bottom - h) / 2; DrawTextW(d, say.c_str(), -1, &n, DT_CENTER | DT_WORDBREAK); SelectObject(d, o); DeleteObject(f); }
                EndPaint(w, &p); return 0; }
            case WM_DESTROY: close(false); break;      // the host has destroyed its window without telling us first
        }
        return DefWindowProcW(w, m, a, b);
    }
    void close(bool destroy = true) {
        if (!root) return;
        viewCloses(); plug->touch(false); const HWND w = root; root = nullptr; link->view = nullptr; SetWindowLongPtrW(w, GWLP_USERDATA, 0); KillTimer(w, TICK); KillTimer(w, AGAIN);
        if (asking) asking->closed = true;
        asking.reset(); drop(); gripping = mine = awake = dead = click = false; busy = 0; if (destroy) DestroyWindow(w);
        UnregisterClassW(NAME, self()); link.reset();      // the class: fails while another window of the kind is there, which then does it
    }

    HWND root = nullptr; std::shared_ptr<Tie> link; ComPtr<ICoreWebView2Controller> ctl; ComPtr<ICoreWebView2> web; ComPtr<ICoreWebView2Environment> env; std::shared_ptr<Asking> asking; std::wstring note, url, folder; ULONGLONG since = 0;
    double scale = 1, fromW = 0; int pts = UI_W, busy = 0, tries = 0, deaths = 0; unsigned looks = 0; POINT from = {}, at = {};      // pts: the width now, in points
    bool told = false, mine = false, alive = false, awake = false, seen = false, dead = false, click = false, gripping = false, hint = false;      // told: the host has said the scale. mine: this navigation is ours. alive: the page is there. awake: it can draw
};

IPlugView* makeView(Plugin* p) { return new View(p); }
}  // namespace fo
