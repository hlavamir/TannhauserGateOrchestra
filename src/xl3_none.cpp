// For systems without the direct connection to a Launch Control XL 3: there never is one, so the window doesn't offer it.
#include "plugin.h"
#include "xl3.h"

namespace fo::xl3 {
void add(Plugin*) {}
void remove(Plugin*) {}
void update(Plugin*) {}
void use(Plugin* p, int channel) { p->panel = channel; }      // a song from a Mac keeps its channel
bool here() { return false; }
}  // namespace fo::xl3
