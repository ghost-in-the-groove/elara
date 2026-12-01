# ghostnote_update

Whether a newer Ghostnote is out (ADR-0192): what to ask GitHub's API and what its
answers say about this build. Nothing here goes online: the app fetches what a
check asks for with Qt Network, and `ghostnote-cli update-check` reads the answers
from files.

May use: the standard library, `ghostnote_core` (the version) and yyjson. Must not
use: Qt, JUCE, FluidSynth or the other modules.

| Header | What it gives you |
|---|---|
| `check.hpp` | `Check`: one GitHub answer at a time, `next()` says what to fetch and `answer()` takes the body (and the `Link` header); first the releases, then, while none is published, the commits on `main` newer than the build. `result()` is a `Finding` (up to date, a new release, new changes on main, or a build that cannot tell) or why the answers could not be read. `parseVersion()` reads `X.Y.Z` and `vX.Y.Z`. `thisBuild()`: the running program's version and the commit it was built from. |

`thisBuild()` is defined in `build.cpp`, which `cmake/GhostnoteBuildCommit.cmake`
writes into the build tree from `src/build.cpp.in` at every build, only when
the commit changed.
