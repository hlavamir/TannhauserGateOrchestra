#!/bin/sh
# Every check there is for Windows, in Git Bash, about eleven minutes. "tests/win.sh build" only builds.
# Its last part opens test windows for three minutes. They lie on top but don't take the focus, apart from a file dialog. Leave the mouse alone meanwhile: one of them opens under it. "tests/win.sh window" runs that part alone.
cd "$(dirname "$0")/.." || exit 1; O=build/out; B="build/win/Tannhauser Gate Orchestra.vst3"; W() { cygpath -w "$PWD/$1"; }
same() { node tests/compare.js build/compare/keys "build/compare/$1.bin" "$2" || return 1; r=$(build/compare/run "build/compare/$1.bin"); c=$?; printf '%-18s %s\n' "$2" "$r"; return $c; }
case "$1" in      # one check, called from below
  validator) exec build/win/validator "$B" ;;
  recordings) exec build/win/wintest recordings "$(W build/recordings)" ;;
  plugin) exec build/win/wintest plugin "$(W "$B")" "$(W build/sampler)" ;;
  json) exec build/json ;;
  chord|tonnetz) exec node "tests/$1.js" ;;
  lfo|clicks) CXX="clang-cl --driver-mode=g++ -D_USE_MATH_DEFINES -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS" exec sh "tests/$1.sh" ;;
  render?) exec build/win/plainhost render "$(cygpath -m "$PWD/$B")" "${1#render}" ;;      # with "/", or Steinberg's loader finds no name in the path
  preset*) exec build/win/plainhost presets "$(cygpath -m "$PWD/$B")" build/setups.txt "${1#preset}" ;;
  automation|wander|source|mod|bend) exec build/win/plainhost "$1" "$(cygpath -m "$PWD/$B")" ;;
  bighost) { cat build/win/windowtest.exe; head -c 120000000 /dev/zero; } > build/win/bighost.exe; build/win/bighost "$(W "$B")" "$(W build/window)" bighost; r=$?; rm -f build/win/bighost.exe; exit $r ;;
  basics|sizes|closing|many|load|picture|aware|unaware|drag|corner|again|setups|octave|led|ledlive) exec build/win/windowtest "$(W "$B")" "$(W build/window)" "$1" ;;
  fluid[0-9]*) build/fluid/fluid "build/fluid/setup${1#fluid}" > "$O/f${1#fluid}"; grep "ok    fluid" "$O/f${1#fluid}" || { cat "$O/f${1#fluid}"; exit 1; }; exit 0 ;;
  samef?) same "${1#same}" "fuzz:${1#samef}"; exit ;; same*) same "${1#same}" "setup:${1#same}"; exit ;;
esac
. tools/win_env.sh; T=$(git branch --show-current 2> /dev/null); [ "$T" = main ] && T=
cmake -S . -B build/win -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DFO_TAG="$T" > /dev/null && ninja -C build/win plugin validator wintest windowtest plainhost || exit 1
[ "$1" = build ] && exit 0
mkdir -p $O build/compare build/fluid build/window; rm -f $O/*.log $O/*.bad; rc=0
if [ "$1" != window ]; then
cl() { clang-cl -nologo -std:c++17 -EHsc -O2 -MT -W4 -Wno-unused-parameter -D_USE_MATH_DEFINES -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -Isrc "tests/$1.cpp" "-Fo$O/$1.obj" "-Fe$2.exe"; }
cl json build/json & p=$!; cl compare build/compare/run & q=$!; cl fluid build/fluid/fluid & r=$!; cl speed build/fluid/speed & s=$!; for i in $p $q $r $s; do wait $i || exit 1; done
build/compare/run | tr -d '\r' > build/compare/keys; node tests/clicks.js build/compare/keys build/fluid || exit 1
# Alone and before the rest, while nothing disturbs it and the processor is still cool
for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do echo "setup $i  $(build/fluid/speed build/fluid/setup$i 5)"; done
node tests/setups.js build/setups.txt || exit 1
sh tests/win.sh render2 > $O/render2.log 2>&1 || touch $O/render2.bad      # measures the processor, too
sh tests/win.sh tonnetz > $O/tonnetz.log 2>&1 || touch $O/tonnetz.bad      # measures time, too
ALL="lfo chord bend mod wander source render1 render3 render4 render5 automation json validator recordings plugin fluid0 fluid1 fluid2 fluid3 fluid4 fluid5 fluid6 fluid7 fluid8 fluid9 fluid10 fluid11 fluid12 fluid13 fluid14 fluid15 same0 same1 same2 same3 same4 same5 same6 same7 same8 same9 same10 same11 same12 same13 same14 same15 samef1 samef2 samef3 preset0 preset1 preset2 preset3 preset4 preset5 preset6 preset7 preset8 preset9 preset10 preset11 preset12 preset13 preset14 preset15"
echo $ALL | tr ' ' '\n' | xargs -P 6 -I{} sh -c 'sh tests/win.sh {} > build/out/{}.log 2>&1 || touch build/out/{}.bad'
sh tests/win.sh clicks > $O/clicks.log 2>&1 || touch $O/clicks.bad      # uses the whole processor by itself
for i in render2 tonnetz $ALL clicks; do [ $i = validator ] && grep -a Result $O/$i.log || cat $O/$i.log; [ -e $O/$i.bad ] && { rc=1; echo "FAIL  $i"; }; done
fi
# The windows one after another, so that none covers the other. The first three pairs don't mind
sh tests/win.sh many > $O/many.log 2>&1 & p=$!; sh tests/win.sh sizes > $O/sizes.log 2>&1 & q=$!; wait $p || touch $O/many.bad; wait $q || touch $O/sizes.bad
sh tests/win.sh aware > $O/aware.log 2>&1 & p=$!; sh tests/win.sh unaware > $O/unaware.log 2>&1 & q=$!; wait $p || touch $O/aware.bad; wait $q || touch $O/unaware.bad
sh tests/win.sh led > $O/led.log 2>&1 & p=$!; sh tests/win.sh ledlive > $O/ledlive.log 2>&1 & q=$!; wait $p || touch $O/led.bad; wait $q || touch $O/ledlive.bad
for i in basics setups octave drag corner again bighost closing load; do sh tests/win.sh $i > $O/$i.log 2>&1 || touch $O/$i.bad; done
for i in many sizes aware unaware basics setups octave led ledlive drag corner again bighost closing load; do cat $O/$i.log; [ -e $O/$i.bad ] && { rc=1; echo "FAIL  $i"; }; done
[ $rc = 0 ] && echo "ALL GOOD" || echo "SOMETHING FAILED"; exit $rc
