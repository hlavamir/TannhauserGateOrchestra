#!/bin/sh
# Publishes a new version for macOS and Windows, both at once. Commit your change first, then on the Mac:
#   tools/release.sh fix "What is fixed"          1.0.0 becomes 1.0.1
#   tools/release.sh feature "What is new"        1.0.0 becomes 1.1.0
#   tools/release.sh breaking "What is different" 1.0.0 becomes 2.0.0 (sets saved with the version before no longer open the same)
#   tools/release.sh current                      the version as it stands, after a correction
# It raises the version, notes it in CHANGELOG.md, runs the checks, builds the zip for macOS, commits and pushes. Nothing is published yet.
# Then, on Windows, check out that commit and run tools/pack_win.sh. Bring the two files it makes, .zip and .txt, into build/release on the Mac and run
#   tools/release.sh publish                      looks into both zips, tags the commit and makes the GitHub release
cd "$(dirname "$0")/.." || exit 1
die() { echo "$1" >&2; exit 1; }
KIND=$1; TEXT=$2; OLD=$(cat VERSION); N="Tannhauser Gate Orchestra"
if [ "$KIND" = publish ]; then
  R=build/release; M="$R/Tannhauser-Gate-Orchestra-$OLD-macOS"; W="$R/Tannhauser-Gate-Orchestra-$OLD-Windows"; rev() { awk '{print $1}' "$1" | tr -d '\r'; }; sum() { awk '{print $2}' "$1" | tr -d '\r'; }
  git rev-parse -q --verify "refs/tags/v$OLD" > /dev/null && die "v$OLD exists already."
  for f in "$M" "$W"; do [ -f "$f.zip" ] && [ -f "$f.txt" ] || die "$f.zip or its .txt is missing."; [ "$(sum "$f.txt")" = "$(shasum -a 256 "$f.zip" | cut -d' ' -f1)" ] || die "$f.zip is not the file that was checked."; done
  C=$(rev "$M.txt"); [ "$C" = "$(rev "$W.txt")" ] || die "The two zips were built from different commits."
  git fetch -q origin main && git merge-base --is-ancestor "$C" origin/main || die "That commit is not in main on GitHub."
  [ "$(git show "$C:VERSION")" = "$OLD" ] || die "That commit is not version $OLD."
  T=$(mktemp -d); ok=0; ditto -x -k "$W.zip" "$T" && D="$T/$N $OLD" && B="$D/$N.vst3/Contents/x86_64-win/$N.vst3" && file "$B" | grep -q "PE32+.*x86-64" && [ -f "$D/Install.txt" ] && [ -f "$D/LICENSE" ] && [ -f "$D/THIRD-PARTY.md" ] \
    && [ "$(find "$D" -type f | wc -l)" -le 8 ] && iconv -f UTF-16LE -t UTF-8 -c "$B" 2> /dev/null | LC_ALL=C grep -aqF "$OLD" && ! LC_ALL=C grep -aqiE '[a-z]:[\\/](users|repositories)[\\/]' "$B" && ok=1; rm -rf "$T"; [ $ok = 1 ] || die "Something is wrong in the zip for Windows."
  git show "$C:CHANGELOG.md" | awk -v v="## $OLD " 'index($0, v) == 1 {p = 1; next} /^## / {p = 0} p' > build/notes.md
  printf '\n**macOS** 11 or later, Apple silicon and Intel. **Windows** 10 or 11, 64 bit, Intel or AMD. Download the zip for your system and follow Install.txt inside it.\n' >> build/notes.md
  git tag -a "v$OLD" -m "Version $OLD" "$C" && git push -q origin "v$OLD" && gh release create "v$OLD" "$M.zip" "$W.zip" --title "$N $OLD" --notes-file build/notes.md --verify-tag; exit
fi
[ -z "$(git status --porcelain)" ] || die "There are changes that are not committed. Commit them first."
[ "$(git branch --show-current)" = main ] || die "Releases are made from main."
git fetch -q origin main && git merge-base --is-ancestor origin/main HEAD || die "GitHub has changes that are missing here, or cannot be reached. Pull first."
case $KIND in
  fix) NEW=$(echo "$OLD" | awk -F. '{print $1"."$2"."$3+1}');;
  feature) NEW=$(echo "$OLD" | awk -F. '{print $1"."$2+1".0"}');;
  breaking) NEW=$(echo "$OLD" | awk -F. '{print $1+1".0.0"}');;
  current) NEW=$OLD;;
  *) sed -n '2,10p' "$0"; exit 1;;
esac
git rev-parse -q --verify "refs/tags/v$NEW" >/dev/null && die "v$NEW exists already."
if [ "$KIND" != current ]; then
  [ -n "$TEXT" ] || die "Say in a few words what changed."
  echo "$NEW" > VERSION
  { sed -n '1,/^$/p' CHANGELOG.md; printf '## %s (%s)\n\n- %s\n\n' "$NEW" "$(date +%Y-%m-%d)" "$TEXT"; sed '1,/^$/d' CHANGELOG.md; } > build/changelog && cp build/changelog CHANGELOG.md
fi
undo() { git checkout -q -- VERSION CHANGELOG.md; die "$1 Nothing was published."; }
tests/run.sh > build/release.log 2>&1 || { grep -E "FAIL|error" build/release.log; undo "The checks failed (build/release.log)."; }
D="build/release/$N $NEW"; Z="build/release/Tannhauser-Gate-Orchestra-$NEW-macOS.zip"
rm -rf "$D" "$Z"; mkdir -p "$D" && cp -R "build/mac/$N.vst3" "$D/" && cp LICENSE THIRD-PARTY.md "$D/" && cp docs/INSTALL.txt "$D/Install.txt" && tools/rack.py check "racks/$N.adg" && cp "racks/$N.adg" "$D/" || undo "Could not collect the files."
[ "$(plutil -extract CFBundleShortVersionString raw "$D/$N.vst3/Contents/Info.plist")" = "$NEW" ] || undo "The plugin does not carry version $NEW."
ditto -c -k --norsrc --noextattr --keepParent "$D" "$Z" || undo "Could not make the zip."
# the zip as somebody else would open it
T=$(mktemp -d); ditto -x -k "$Z" "$T" && codesign --verify --deep --strict "$T/$N $NEW/$N.vst3" && build/mac/validator "$T/$N $NEW/$N.vst3" > build/release-zip.log 2>&1; ok=$?; rm -rf "$T"; [ $ok = 0 ] || undo "The plugin inside the zip does not work."
if [ "$KIND" != current ]; then git commit -q -m "Version $NEW: $TEXT" VERSION CHANGELOG.md || die "Could not commit."; fi
echo "$(git rev-parse HEAD) $(shasum -a 256 "$Z" | cut -d' ' -f1)" > "${Z%.zip}.txt"
git push -q origin main || die "Could not push."
echo "Version $NEW is ready for macOS. Nothing is published yet. On Windows: git fetch && git checkout $(git rev-parse --short HEAD) && sh tools/pack_win.sh"
