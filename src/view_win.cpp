// The window on Windows. There is none yet: the host shows its own controls instead.
#include "view.h"

namespace fo { Steinberg::IPlugView* makeView(Plugin*) { return nullptr; } }
