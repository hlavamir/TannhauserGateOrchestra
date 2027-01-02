// The main thread is the one on which the host makes the first plugin. A hidden window on it receives the jobs from other
// threads: whatever loop the host runs for its own windows also serves this one. It is there as long as any plugin is.
#include "platform.h"
#include "public.sdk/source/main/moduleinit.h"
#include <windows.h>
#include <chrono>
#include <deque>
#include <mutex>

namespace fo {
namespace {
struct Job { void (*f)(void*); void* v; };
struct Main { std::mutex lock; std::deque<Job> jobs; HWND window = nullptr; DWORD thread = 0; int plugins = 0; };
Main& state() { static Main m; return m; }
constexpr const wchar_t* NAME = L"Tannhauser Gate Orchestra main thread"; constexpr UINT WAKE = WM_APP, LEAVE = WM_APP + 1;
HINSTANCE self() { HMODULE h = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&self, &h); return h; }

void work() { Main& m = state(); for (;;) { Job j; { std::lock_guard<std::mutex> l(m.lock); if (m.jobs.empty()) return; j = m.jobs.front(); m.jobs.pop_front(); } j.f(j.v); } }
void leave(HWND w) { DestroyWindow(w); UnregisterClassW(NAME, self()); }      // fails while another window of the kind is there, which then does it
LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WAKE) { work(); return 0; } if (m == LEAVE) { leave(w); return 0; } return DefWindowProcW(w, m, a, b); }

// Only the thread of a window can destroy it. From any other it is asked to, and since nobody knows when it will, our code has to stay in memory.
void close(HWND w, DWORD thread) {
    if (!w) return;
    if (thread == GetCurrentThreadId()) { leave(w); return; }
    HMODULE h; if (IsWindow(w) && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&proc, &h)) PostMessageW(w, LEAVE, 0, 0);
}
void shut(bool always) { Main& m = state(); HWND w; DWORD t; { std::lock_guard<std::mutex> l(m.lock); if (m.plugins && !always) return; w = m.window; t = m.thread; m.window = nullptr; } close(w, t); }

// The host is about to unload us. What still waits keeps a plugin alive, so finish it now.
Steinberg::ModuleTerminator atEnd([] { work(); shut(true); });
}  // namespace

MainThread::MainThread() {
    Main& m = state(); std::lock_guard<std::mutex> l(m.lock); if (m.plugins++) return;
    m.thread = GetCurrentThreadId(); WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = self(); c.lpszClassName = NAME; RegisterClassW(&c);
    m.window = CreateWindowExW(0, NAME, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
}
MainThread::~MainThread() { Main& m = state(); { std::lock_guard<std::mutex> l(m.lock); if (--m.plugins) return; } shut(false); }

bool onMainThread() { Main& m = state(); std::lock_guard<std::mutex> l(m.lock); return m.thread == GetCurrentThreadId(); }
void runOnMain(void (*f)(void*), void* v) { Main& m = state(); std::lock_guard<std::mutex> l(m.lock); m.jobs.push_back({f, v}); if (m.window) PostMessageW(m.window, WAKE, 0, 0); }
bool inLive() {      // by the name of its program: "Ableton Live 12 Suite.exe"
    static const bool is = [] { if (GetEnvironmentVariableW(L"FO_LIVE", nullptr, 0)) return true; wchar_t p[2048] = {}; GetModuleFileNameW(nullptr, p, 2047); const wchar_t* n = wcsrchr(p, L'\\'); return _wcsnicmp(n ? n + 1 : p, L"Ableton Live", 12) == 0; }();
    return is;
}
double uptime() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace fo
