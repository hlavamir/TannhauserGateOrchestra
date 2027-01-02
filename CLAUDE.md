# Working on this project

- Read `docs/DEVELOPMENT.md` first.
- Project knowledge lives in the wiki at `docs/` — read `docs/AGENTS.md` before working with it. Update the pages a change touches in the same commit.
- Every finished fix or feature gets its own version. Commit the change, then run `tools/release.sh fix "..."` or `tools/release.sh feature "..."`. The version lives in `VERSION` and nowhere else. This prepares the release on the Mac; it is published with `tools/release.sh publish` once the zip from Windows is there, never with one system alone.
- Run `tests/window.sh` as well when the window changed. It needs the display on and the test windows uncovered.
- This repository is public. Nothing private goes in: no home folder paths, names, email addresses or files from other projects. Do not copy code or data whose licence does not fit MIT.
- Sets that people saved must keep opening. Only add parameters at the end of the lists in `src/params.h`, and check with `build/mac/host old <plugin> <older plugin>`.
