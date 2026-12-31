#!/bin/sh
# Does the window draw the LFO shapes the engine plays? Compares src/mod.h with ui/mod.js.
cd "$(dirname "$0")/.." && mkdir -p build/lfo && cat > build/lfo/a.cpp <<'C'
#include "../../src/mod.h"
int main() { for (int s = 0; s < 7; s++) for (int k = 0; k < 4; k++) for (int i = 0; i < 3000; i++) std::printf("%.12f\n", fo::lfoAt(s, (i - 700) * 1.737, k)); }
C
${CXX:-clang++} -std=c++17 -O1 build/lfo/a.cpp -o build/lfo/a && build/lfo/a > build/lfo/c.txt && node -e '
const f = require("fs"), at = new Function(f.readFileSync("ui/mod.js", "utf8").split("//@end of shapes")[0] + ";return [lfoAt, Object.keys(LSHAPE)]")(), c = f.readFileSync("build/lfo/c.txt", "utf8").trim().split("\n").map(Number);
let n = 0, worst = 0; for (const s of at[1]) for (let k = 0; k < 4; k++) for (let i = 0; i < 3000; i++) worst = Math.max(worst, Math.abs(c[n++] - at[0](s, (i - 700) * 1.737, k)));
const ok = n === c.length && worst < 1e-9; console.log(`${ok ? "ok  " : "FAIL"}  the window draws the LFO shapes the engine plays (${n} points, ${worst.toExponential(0)} apart)`); process.exit(ok ? 0 : 1);'
