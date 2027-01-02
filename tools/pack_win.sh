#!/bin/sh
# Makes the zip for Windows, in Git Bash: tools/pack_win.sh. About twelve minutes. It publishes nothing.
# Check out the commit that tools/release.sh names on the Mac. Beside the zip lies a .txt with that commit and the checksum, which the Mac needs.
# It runs the checks, collects the files in build/release, zips them, unpacks the zip again and checks the plugin in there.
cd "$(dirname "$0")/.." || exit 1
die() { echo "$1 There is no zip." >&2; rm -f "$Z" "${Z%.zip}.txt"; exit 1; }
V=$(tr -d '\r\n' < VERSION); N="Tannhauser Gate Orchestra"; D="build/release/$N $V"; Z="build/release/Tannhauser-Gate-Orchestra-$V-Windows.zip"; TAR=$(cygpath "$SYSTEMROOT")/System32/tar.exe
[ -z "$(git status --porcelain)" ] || { echo "There are changes that are not committed. Commit them first." >&2; exit 1; }
B=$(git branch --show-current); [ -z "$B" ] || [ "$B" = main ] || echo "This is the branch \"$B\", so the window shows its name after the version. Fine for trying, not for a release."
mkdir -p build/release; rm -rf "$D" "$Z" "${Z%.zip}.txt"
sh tests/win.sh > build/release.log 2>&1 || { grep -aE "^FAIL|error:" build/release.log; die "The checks failed (build/release.log)."; }
mkdir "$D" && cp -R "build/win/$N.vst3" "$D/" && cp LICENSE THIRD-PARTY.md "$D/" || die "Could not collect the files."
{ printf '\357\273\277'; sed 's/\r*$/\r/' docs/INSTALL-Windows.txt; } > "$D/Install.txt"      # as every editor on Windows understands it, umlauts included
if grep -qaiE "$(whoami | sed 's/.*[\\+]//')|[a-z]:[\\/](users|repositories)" "$D/$N.vst3/Contents/x86_64-win/$N.vst3"; then die "The plugin holds a path of this computer."; fi
(cd build/release && "$TAR" -a -c -f "$(basename "$Z")" "$N $V") || die "Could not make the zip."
# the zip as somebody else would open it
T=$(mktemp -d); powershell.exe -NoProfile -Command "Expand-Archive -LiteralPath '$(cygpath -w "$PWD/$Z")' -DestinationPath '$(cygpath -w "$T")'; (Get-Item -LiteralPath '$(cygpath -w "$T/$N $V/$N.vst3/Contents/x86_64-win/$N.vst3")').VersionInfo.ProductVersion" | tr -d '\r' > build/release-version
build/win/validator "$T/$N $V/$N.vst3" > build/release-zip.log 2>&1; ok=$?; diff -r "$D" "$T/$N $V" > /dev/null || ok=1; rm -rf "$T"
[ $ok = 0 ] || die "The plugin inside the zip does not work (build/release-zip.log)."
[ "$(cat build/release-version)" = "$V" ] || die "The plugin does not carry version $V, but \"$(cat build/release-version)\"."
echo "$(git rev-parse HEAD) $(sha256sum "$Z" | cut -d' ' -f1)" > "${Z%.zip}.txt"
grep -a Result build/release-zip.log; echo "$Z"; "$TAR" -t -f "$Z"
