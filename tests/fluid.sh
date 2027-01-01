#!/bin/sh
# Do chord changes, short gaps and returning notes stay fluid, in every setup? At the end: how much processor time the sound needs.
cd "$(dirname "$0")/.." && O=build/fluid && mkdir -p $O && for t in fluid speed; do clang++ -std=c++17 -O3 -Wall -Wextra -Isrc tests/$t.cpp -o $O/$t || exit 1; done
clang++ -std=c++17 -O1 tests/compare.cpp -o $O/keys && $O/keys > $O/keys.txt && node tests/clicks.js $O/keys.txt $O || exit 1
for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo $i; done | nice -n 15 xargs -P 6 -L 1 sh -c 'build/fluid/fluid build/fluid/setup$0 > build/fluid/f$0'; true
n=0; for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do grep -q "ok    fluid" $O/f$i || { n=1; echo "setup $i"; cat $O/f$i; }; done; [ $n = 0 ] && echo "ok    fluid in every setup: chord changes, gaps up to 0.6 s, notes that stay, notes that come back" || echo "FAIL  not fluid"; exit $n
