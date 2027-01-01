#!/bin/sh
# Searches every setup for clicks, with still and with moving knobs.
cd "$(dirname "$0")/.." && mkdir -p build/clicks && ${CXX:-clang++} -std=c++17 -O3 -Wall -Isrc tests/clicks.cpp -o build/clicks/run && ${CXX:-clang++} -std=c++17 -O1 tests/compare.cpp -o build/clicks/keys && build/clicks/keys > build/clicks/keys.txt && node tests/clicks.js build/clicks/keys.txt build/clicks || exit 1
# Eight at a time and at low priority, so that music software on this computer keeps playing.
rm -f build/clicks/[smwal]_*; for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo "$i s"; echo "$i m move"; echo "$i w wander"; echo "$i a arp"; echo "$i l lfo"; done | nice -n 15 xargs -P 8 -L 1 sh -c 'build/clicks/run build/clicks/setup$0 $2 > build/clicks/$1_$0'; true
n=0; for f in build/clicks/[smwal]_*; do c=$(tail -1 $f | cut -d' ' -f1); [ "$c" = 0 ] || { n=1; echo "$f"; cat $f; }; done; [ $n = 0 ] && echo "ok    no clicks in any setup, with still knobs, moving knobs, fast wandering, a fast arp or hard-edged LFOs" || echo "FAIL  clicks"; exit $n
