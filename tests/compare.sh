#!/bin/sh
# Does the C++ engine give the same samples as the JavaScript one? Uses every setup plus random extreme settings.
cd "$(dirname "$0")/.." && mkdir -p build/compare || exit 1
if [ -n "$1" ]; then node tests/compare.js build/compare/keys "build/compare/$1.bin" "$2" && r=$(build/compare/run "build/compare/$1.bin"); c=$?; printf '%-9s %s\n' "$2" "$r"; [ $c = 0 ] || { echo "  NOT THE SAME"; exit 1; }; exit 0; fi      # one of them, called from below
node tools/build_ui.js plugin build/compare/ui.html src/generated.h && clang++ -std=c++17 -O3 -Wall -Wextra tests/compare.cpp -o build/compare/run && build/compare/run > build/compare/keys || exit 1
{ for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo "$i setup:$i"; done; for i in 1 2 3; do echo "f$i fuzz:$i"; done; } | nice -n 15 xargs -P 6 -L 1 sh tests/compare.sh
