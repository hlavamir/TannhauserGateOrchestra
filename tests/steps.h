// The tests count time in steps of 128 samples. This plays one step, in as many blocks as the engine needs for it.
#pragma once
#include "../src/params.h"
inline void step(fo::Orchestra& o, const float* l, const float* r, float* a, float* b, const fo::Settings& s) { for (int i = 0; i < 128; i += o.N) o.process(l + i, r + i, a + i, b + i, s); }
