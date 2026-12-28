#pragma once
namespace Steinberg { class IPlugView; }
namespace fo { class Plugin; Steinberg::IPlugView* makeView(Plugin* p); }
