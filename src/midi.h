// Direct connection to MIDI hardware: a keyboard that tells the players which notes to follow,
// and a Launch Control XL 3 in custom mode 4 as a control panel. All functions: main thread only.
#pragma once
#include <string>
#include <vector>

namespace fo {
class Plugin;
namespace midi {
void add(Plugin* p);                       // while the plugin is switched on
void remove(Plugin* p);
void refresh();                            // after a plugin chose another keyboard
std::vector<std::string> inputs();         // what can be chosen as keyboard
std::string keyboardOf(Plugin* p);         // the connected one, or empty
int panel(Plugin* p);                      // 0 no Launch Control, 1 used by another instance or off, 2 connected, 3 connected but in another mode
void usePanel(Plugin* p, bool on);
}  // namespace midi
}  // namespace fo
