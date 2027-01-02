// The tests that need no window, as plain C++: render, automation, wander, source, mod, bend and old.
#ifdef _WIN32
#include <cstdlib>
static int setenv(const char* k, const char* v, int) { return _putenv_s(k, v); }      // Windows has no such function
#endif
#include "host.mm"
