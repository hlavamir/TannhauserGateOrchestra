#!/bin/sh
# Builds the plugin and runs every check except the window test (tests/window.sh). About 40 seconds.
cd "$(dirname "$0")/.." && T=$(git branch --show-current 2>/dev/null); [ "$T" = main ] && T=; cmake -S . -B build/mac -G Ninja -DFO_TAG="$T" > /dev/null || exit 1
ninja -C build/mac plugin validator host || exit 1
B="build/mac/Tannhauser Gate Orchestra.vst3"; O=build/out; mkdir -p $O; rc=0
build/mac/validator "$B" > $O/0 2>&1 & a=$!; for i in 1 2 3 4 5; do build/mac/host render "$B" $i > $O/$i 2>&1 & eval "p$i=$!"; done; build/mac/host automation "$B" > $O/6 2>&1 & p6=$!; build/mac/host xl3 "$B" > $O/12 2>&1 & p12=$!; build/mac/host wander "$B" > $O/8 2>&1 & p8=$!; build/mac/host source "$B" > $O/9 2>&1 & p9=$!; build/mac/host bend "$B" > $O/11 2>&1 & p11=$!; build/mac/host mod "$B" > $O/13 2>&1 & p13=$!; tests/clicks.sh > $O/7 2>&1 & p7=$!; tests/fluid.sh > $O/10 2>&1 & p10=$!
wait $a || rc=1; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13; do eval "wait \$p$i" || rc=1; done
tests/lfo.sh || rc=1; clang++ -std=c++17 -Wall -Wextra tests/json.cpp -o build/json && build/json || rc=1;grep Result $O/0; cat $O/1 $O/2 $O/3 $O/4 $O/5 $O/6 $O/8 $O/9 $O/11 $O/12 $O/13 $O/7 $O/10; tests/lfo.sh || rc=1; node tests/chord.js || rc=1; node tests/tonnetz.js || rc=1; tests/speed.sh engine || rc=1; [ $rc = 0 ] && echo "ALL GOOD" || echo "SOMETHING FAILED"; exit $rc
