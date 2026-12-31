// Direct connection to a Novation Launch Control XL 3, off unless a channel is chosen in the window. One orchestra per channel,
// so several can be played with a custom mode each. All functions: main thread only.
#pragma once

namespace fo {
class Plugin;
namespace xl3 {
void add(Plugin* p);                       // while the plugin is switched on
void remove(Plugin* p);
void update(Plugin* p);                    // after a saved state brought another channel. An orchestra that already has it keeps it
void use(Plugin* p, int channel);          // chosen by hand: 1 to 16, or 0 for off. Takes the channel from whoever has it
bool here();                               // a unit is connected to the computer
}  // namespace xl3
}  // namespace fo
