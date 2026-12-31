#!/bin/sh
# Every check there is for Windows, in Git Bash, about two minutes. "tests/win.sh build" only builds.
cd "$(dirname "$0")/.." || exit 1; O=build/out; B="build/win/Tannhauser Gate Orchestra.vst3"; W() { cygpath -w "$PWD/$1"; }
same() { node tests/compare.js build/compare/keys "build/compare/$1.bin" "$2" || return 1; r=$(build/compare/run "build/compare/$1.bin"); c=$?; printf '%-18s %s\n' "$2" "$r"; return $c; }
case "$1" in      # one check, called from below
  validator) exec build/win/validator "$B" ;;
  recordings) exec build/win/wintest recordings "$(W build/recordings)" ;;
  plugin) exec build/win/wintest plugin "$(W "$B")" "$(W build/sampler)" ;;
  json) exec build/json ;;
  fluid?) build/fluid/fluid "build/fluid/setup${1#fluid}" > "$O/f${1#fluid}"; grep "ok    fluid" "$O/f${1#fluid}" || { cat "$O/f${1#fluid}"; exit 1; }; exit 0 ;;
  same1) same 1 "Full orchestra"; exit ;; same2) same 2 "Bowed metal"; exit ;; same3) same 3 "Glass choir"; exit ;; same4) same 4 "Slow brass"; exit ;; same5) same 5 "Broken tape"; exit ;; same[678]) same "${1#same}" "fuzz:$((${1#same} - 5))"; exit ;;
esac
. tools/win_env.sh; T=$(git branch --show-current 2> /dev/null); [ "$T" = main ] && T=
cmake -S . -B build/win -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DFO_TAG="$T" > /dev/null && ninja -C build/win plugin validator wintest || exit 1
[ "$1" = build ] && exit 0
mkdir -p $O build/compare build/fluid; rm -f $O/*.log $O/*.bad; rc=0
cl() { clang-cl -nologo -std:c++17 -EHsc -O2 -MT -W4 -Wno-unused-parameter -D_USE_MATH_DEFINES -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -Isrc "tests/$1.cpp" "-Fo$O/$1.obj" "-Fe$2.exe"; }
cl json build/json & p=$!; cl compare build/compare/run & q=$!; cl fluid build/fluid/fluid & r=$!; cl speed build/fluid/speed & s=$!; for i in $p $q $r $s; do wait $i || exit 1; done
build/compare/run | tr -d '\r' > build/compare/keys; node tests/clicks.js build/compare/keys build/fluid || exit 1
# Alone and before the rest, while nothing disturbs it and the processor is still cool
for i in 0 1 2 3 4; do echo "setup $i  $(build/fluid/speed build/fluid/setup$i 10)"; done
ALL="json validator recordings plugin fluid0 fluid1 fluid2 fluid3 fluid4 same1 same2 same3 same4 same5 same6 same7 same8"
echo $ALL | tr ' ' '\n' | xargs -P 6 -I{} sh -c 'sh tests/win.sh {} > build/out/{}.log 2>&1 || touch build/out/{}.bad'
for i in $ALL; do [ $i = validator ] && grep -a Result $O/$i.log || cat $O/$i.log; [ -e $O/$i.bad ] && { rc=1; echo "FAIL  $i"; }; done
[ $rc = 0 ] && echo "ALL GOOD" || echo "SOMETHING FAILED"; exit $rc
