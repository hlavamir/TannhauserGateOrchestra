# Opened tasks

Decided, not started. In the order they will be built. Highest number used: 4. See also: [ideas](ideas.md), [in progress](tasks-in-progress.md), [closed](tasks-closed.md).

### 3. [Chore] Build releases on GitHub

**Status:** opened 2026-12-31 (hlavamir).
**Problem:** releases are built on one Mac with `tools/release.sh`.
**Fix:** a workflow that builds, runs the checks that need no window, and attaches the zip to the release.
**Done when:** a version tag leads to a finished release without a local build.

### 4. [Feature] Windows version

**Status:** opened 2026-12-31 (hlavamir). After #1 to #3.
**Problem:** the plugin only runs on macOS.
**Fix:** write the window (WebView2) and the reading of audio files for Windows, and add it to the build of #3. The rest should carry over.
**Done when:** it passes the validator, and has been tried in Ableton Live on a Windows computer.
