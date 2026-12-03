# 0285. macOS for Apple Silicon, tried every week until its runners take jobs

- Status: Accepted
- Date: 2026-12-03

## Context

CI and the packages build macOS on `macos-15-intel` with vcpkg's `x64-osx`
triplet, so on Apple Silicon Ghostnote runs through Rosetta 2 (LAB-10). Apple
has sold only Apple Silicon Macs since 2023, and has said that macOS 26 is the
last release for Intel Macs and macOS 27 the last with Rosetta 2 whole. GitHub
stops offering Intel macOS runners when its macOS 15 image retires, in fall
2027 (`docs/lab-study.md`). Translated, the audio thread, the one thread with
a hard budget (`docs/performance.md`), runs code that was not compiled for the
processor under it.

What a native build takes is in place or small:

- Qt's macOS kit is universal; CI keeps the runner's half (ADR-0134).
- JUCE and Ghostnote's own code build for either processor.
- vcpkg builds each package for the one processor its triplet names, and
  `arm64-osx` is one of its own triplets.
- CMake names the disk image after the processor it builds for
  (`cmake/GhostnotePackaging.cmake`): `macos-arm64` beside `macos-x86_64`.

What is missing is a runner. GitHub's free arm64 macOS runners took no job of
Ghostnote's:

- on 2026-11-23 and 2026-11-27, for the required `macos` check (ADR-0134);
- on 2026-12-03, for a `macos-arm64` job in `ci.yml` and `package.yml`, and
  for a probe of every arm64 label (`macos-15`, `macos-26`, `macos-latest`;
  `macos-14` is no longer offered).

Each job waited 15 minutes and was cancelled: "The job was not acquired by
Runner of type hosted even after multiple attempts", with GitHub's note that
"due to capacity constraints, jobs targeting macOS arm64 runners may
experience longer queue times". In CI such a job would be cancelled on every
pull request. In `package.yml` it would hold up every release, whose
attestations wait for every package (ADR-0281).

## Decision

- **A native build for Apple Silicon is wanted**: one disk image for each
  processor, each built, tested and smoke-tested on its own runner. Not one
  universal image: each vcpkg package would have to be built for both
  processors and joined, which vcpkg does not test for every port (LAME,
  under libsndfile, builds with make, not CMake), and both halves would still
  need their own runner to be tested.
- **Until arm64 runners take jobs, it is tried every week**:
  `.github/workflows/apple-silicon.yml` runs on Wednesdays and by hand on
  `macos-15`. It checks, builds and tests the release preset as CI does, then
  builds, smoke-tests and keeps the disk image as `package.yml` does. It holds
  up nothing: no pull request waits for it, and no release includes its
  image.
- **The toolchain** chooses `arm64-osx` on an arm64 runner
  (`.github/actions/toolchain`). vcpkg's and Qt's caches already name the
  runner's processor. The weekly run uses no ccache, so no object built for
  one processor serves the other.
- **The packages stay on Intel** meanwhile, and the README says that Apple
  Silicon runs them through Rosetta 2.
- **To decide again:**
  - when the weekly run passes several weeks in a row, its jobs move into
    `ci.yml` (not a required check at first) and `package.yml`, and a
    release carries both disk images;
  - if it still cannot run when GitHub announces the Intel image's last
    date, the choice is between GitHub's paid arm64 runners, a Mac of the
    owner's as a self-hosted runner for `main` and releases only (never for
    pull requests, which anyone can open), or building arm64 on the Intel
    runner, where it cannot run: a package never smoke-tested, which
    ADR-0048 rules out unless the owner says otherwise.

## Consequences

- Nothing changes for pull requests or releases while arm64 runners take no
  jobs.
- A fault that shows only on Apple Silicon is found by the weekly run, at the
  earliest, once a runner takes it. A run cancelled for want of a runner says
  nothing about Ghostnote.
- When a weekly run passes, its disk image can be tried by hand on an Apple
  Silicon Mac, from the run's artifacts.
- ADR-0134's "to decide again before the Intel image retires" is decided
  here; its packages stay on Intel for now.
