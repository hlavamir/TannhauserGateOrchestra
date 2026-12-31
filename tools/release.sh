#!/bin/sh
# Publishes a new version. Commit your change first, then:
#   tools/release.sh fix "What is fixed"          1.0.0 becomes 1.0.1
#   tools/release.sh feature "What is new"        1.0.0 becomes 1.1.0
#   tools/release.sh breaking "What is different" 1.0.0 becomes 2.0.0 (sets saved with the version before no longer open the same)
#   tools/release.sh current                      publishes the version as it stands
# It raises the version, notes it in CHANGELOG.md, runs the checks, builds the zip, commits, tags, pushes and makes the GitHub release.
cd "$(dirname "$0")/.." || exit 1
die() { echo "$1" >&2; exit 1; }
KIND=$1; TEXT=$2; OLD=$(cat VERSION)
[ -z "$(git status --porcelain)" ] || die "There are changes that are not committed. Commit them first."
[ "$(git branch --show-current)" = main ] || die "Releases are made from main."
git fetch -q origin main && git merge-base --is-ancestor origin/main HEAD || die "GitHub has changes that are missing here, or cannot be reached. Pull first."
case $KIND in
  fix) NEW=$(echo "$OLD" | awk -F. '{print $1"."$2"."$3+1}');;
  feature) NEW=$(echo "$OLD" | awk -F. '{print $1"."$2+1".0"}');;
  breaking) NEW=$(echo "$OLD" | awk -F. '{print $1+1".0.0"}');;
  current) NEW=$OLD;;
  *) sed -n '2,7p' "$0"; exit 1;;
esac
git rev-parse -q --verify "refs/tags/v$NEW" >/dev/null && die "v$NEW exists already."
if [ "$KIND" != current ]; then
  [ -n "$TEXT" ] || die "Say in a few words what changed."
  echo "$NEW" > VERSION
  { sed -n '1,/^$/p' CHANGELOG.md; printf '## %s (%s)\n\n- %s\n\n' "$NEW" "$(date +%Y-%m-%d)" "$TEXT"; sed '1,/^$/d' CHANGELOG.md; } > build/changelog && cp build/changelog CHANGELOG.md
fi
undo() { git checkout -q -- VERSION CHANGELOG.md; die "$1 Nothing was published."; }
tests/run.sh > build/release.log 2>&1 || { grep -E "FAIL|error" build/release.log; undo "The checks failed (build/release.log)."; }
N="Tannhauser Gate Orchestra"; D="build/release/$N $NEW"; Z="build/release/Tannhauser-Gate-Orchestra-$NEW-macOS.zip"
rm -rf "$D" "$Z"; mkdir -p "$D" && cp -R "build/mac/$N.vst3" "$D/" && cp LICENSE THIRD-PARTY.md "$D/" && cp docs/INSTALL.txt "$D/Install.txt" && tools/rack.py check "racks/$N.adg" && cp "racks/$N.adg" "$D/" || undo "Could not collect the files."
[ "$(plutil -extract CFBundleShortVersionString raw "$D/$N.vst3/Contents/Info.plist")" = "$NEW" ] || undo "The plugin does not carry version $NEW."
ditto -c -k --norsrc --noextattr --keepParent "$D" "$Z" || undo "Could not make the zip."
# the zip as somebody else would open it
T=$(mktemp -d); ditto -x -k "$Z" "$T" && codesign --verify --deep --strict "$T/$N $NEW/$N.vst3" && build/mac/validator "$T/$N $NEW/$N.vst3" > build/release-zip.log 2>&1; ok=$?; rm -rf "$T"; [ $ok = 0 ] || undo "The plugin inside the zip does not work."
awk -v v="## $NEW " 'index($0, v) == 1 {p = 1; next} /^## / {p = 0} p' CHANGELOG.md > build/notes.md
printf '\nmacOS 11 or later, Apple silicon and Intel. Download the zip and follow Install.txt inside it.\n' >> build/notes.md
if [ "$KIND" != current ]; then git commit -q -m "Version $NEW: $TEXT" VERSION CHANGELOG.md || die "Could not commit."; fi
git tag -a "v$NEW" -m "Version $NEW" && git push -q --atomic origin main "v$NEW" && gh release create "v$NEW" "$Z" --title "$N $NEW" --notes-file build/notes.md --verify-tag
