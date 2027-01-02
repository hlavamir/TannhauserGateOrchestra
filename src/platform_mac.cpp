#include "platform.h"
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <time.h>
#include <cstdlib>

namespace fo {
MainThread::MainThread() {}      // the system knows which one it is
MainThread::~MainThread() {}
bool onMainThread() { return pthread_main_np() != 0; }
void runOnMain(void (*f)(void*), void* v) { dispatch_async_f(dispatch_get_main_queue(), v, f); }
double uptime() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e9; }
bool inLive() {
    static const bool is = [] { if (std::getenv("FO_LIVE")) return true; const CFBundleRef b = CFBundleGetMainBundle(); const CFStringRef id = b ? CFBundleGetIdentifier(b) : nullptr; return id && CFStringHasPrefix(id, CFSTR("com.ableton.live")); }();
    return is;
}
}  // namespace fo
