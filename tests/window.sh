#!/bin/sh
# Opens test windows for about a minute and a half, the two big ones after each other so that neither covers the other: drives the interface, resizes it while watching the real screen, plays through the latch.
cd "$(dirname "$0")/.." && ninja -C build/mac plugin host || exit 1
B="build/mac/Tannhauser Gate Orchestra.vst3"; O=build/out; mkdir -p $O; rc=0
build/mac/host resize "$B" build/resize > $O/w1 2>&1 & a=$!; build/mac/host latch "$B" > $O/w2 2>&1 & b=$!
build/mac/host ui "$B" build/window || rc=1; wait $a || rc=1; wait $b || rc=1
build/mac/host sourcewindow "$B" build/src > $O/w3 2>&1 || rc=1; cat $O/w1 $O/w2 $O/w3; [ $rc = 0 ] && echo "WINDOWS GOOD" || echo "SOMETHING FAILED"; exit $rc
