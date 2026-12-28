#!/bin/sh
# Does the C++ engine give the same samples as the JavaScript one? Uses every setup plus random extreme settings.
cd "$(dirname "$0")/.." && mkdir -p build/compare && node tools/build_ui.js plugin build/compare/ui.html src/generated.h || exit 1
clang++ -std=c++17 -O3 -Wall -Wextra tests/compare.cpp -o build/compare/run && build/compare/run > build/compare/keys || exit 1
one() { node tests/compare.js build/compare/keys "build/compare/$1.bin" "$2" && r=$(build/compare/run "build/compare/$1.bin"); c=$?; printf '%-18s %s\n' "$2" "$r"; [ $c = 0 ] || echo "  NOT THE SAME"; }
one 1 "Full orchestra" & one 2 "Bowed metal" & one 3 "Glass choir" & one 4 "Slow brass" & wait
one 5 "Broken tape" & one 6 fuzz:1 & one 7 fuzz:2 & one 8 fuzz:3 & wait
