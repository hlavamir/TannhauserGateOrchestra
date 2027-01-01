#!/bin/sh
# What needs the processor? The sound engine in every setup, then the plugin with its window open (test window for about 45 seconds).
cd "$(dirname "$0")/.." && [ -x build/fluid/speed ] || tests/fluid.sh || exit 1
rc=0; for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do r=$(build/fluid/speed build/fluid/setup$i 5); echo "setup $i  $r"; echo "$r" | awk '{exit !($2+0 < 8)}' || { rc=1; echo "FAIL  the engine needs too much"; }; done
[ "$1" = engine ] || { ninja -C build/mac plugin host > /dev/null && build/mac/host speed "build/mac/Tannhauser Gate Orchestra.vst3" || rc=1; }; exit $rc
