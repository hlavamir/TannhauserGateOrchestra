#include "platform.h"
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <time.h>

namespace fo {
MainThread::MainThread() {}      // the system knows which one it is
MainThread::~MainThread() {}
bool onMainThread() { return pthread_main_np() != 0; }
void runOnMain(void (*f)(void*), void* v) { dispatch_async_f(dispatch_get_main_queue(), v, f); }
double uptime() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e9; }
}  // namespace fo
