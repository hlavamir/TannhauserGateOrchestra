// The few things the plugin needs from the system, apart from its window (view.h), audio files (loadAudio in source.h)
// and the Launch Control (xl3.h). Each system has a file of its own for each of them: *_mac and *_win.
#pragma once

namespace fo {
struct MainThread { MainThread(); ~MainThread(); };      // every plugin holds one for as long as it lives. On Windows the main thread is the one that made the first of them
bool onMainThread();
void runOnMain(void (*f)(void*), void* v);      // some time later, on the thread that also runs the window. Callable from any thread
bool inLive();                                  // is the host Ableton Live? Or does the variable FO_LIVE say so, for tests
double uptime();                                // seconds, from any fixed moment. Never jumps
}  // namespace fo
