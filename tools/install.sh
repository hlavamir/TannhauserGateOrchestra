#!/bin/sh
# Build, check, install for this user. Restart Live afterwards.
# The new version is moved into place in one step, so a running Live keeps the old one it has loaded.
cd "$(dirname "$0")/.." && tests/run.sh || exit 1
D="$HOME/Library/Audio/Plug-Ins/VST3"; N="Tannhauser Gate Orchestra.vst3"; OLD="build/installed-before/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$D" "$OLD" && ditto "build/mac/$N" "build/stage/$N" && codesign --verify --deep "build/stage/$N" || exit 1
# "Future Orchestra" was its name up to 0.4.0. Left in place it would show up as a second plugin.
for o in "$N" "Future Orchestra.vst3"; do [ ! -e "$D/$o" ] || mv "$D/$o" "$OLD/" || exit 1; done
mv "build/stage/$N" "$D/$N" && codesign --verify --deep "$D/$N" && echo "Installed in $D (the version before is in $OLD)"
