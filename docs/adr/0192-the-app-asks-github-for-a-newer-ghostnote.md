# 0192. The app asks GitHub for a newer Ghostnote

- Status: Accepted
- Date: 2026-11-28

## Context

People run Ghostnote from a package: the MSI installer or the ZIP archive on
Windows, the disk image on macOS, the AppImage or the tarball on Linux
(ADR-0048, ADR-0065). Nothing tells them that a newer one is out. Versions will
be published as GitHub releases, drafted from a tag and published by hand
(ADR-0138), but none is yet: while the project is an alpha, the newest Ghostnote is
whatever `main` holds, and CI builds packages of every push to it.

A package is not a git checkout and has no compiler, so asking git whether
there are new commits tells a person nothing they can install. The releases
and the commits are both on GitHub's API, which answers without an account
(60 requests an hour from one address).

The app had no network access at all: the Windows packages left out Qt's TLS
plugins on purpose (ADR-0145). Everything must stay verifiable without a
network (ADR-0003).

## Decision

**A check asks GitHub's API, and only tells.** It never downloads or installs
anything: packages are not signed yet (ADR-0065), and an app that replaces
itself with an unsigned file it fetched is the risk signing exists to remove.
Installing on its own can come once packages are signed.

1. It asks for the releases (`GET /repos/ghost-in-the-groove/ghostnote/releases`)
   and takes the highest version named by a tag `vX.Y.Z`, drafts left out
   (the API shows drafts only to their authors anyway; every 0.x release is a
   pre-release, so `/releases/latest`, which skips those, cannot be used).
   Newer than the running version: a new release, with its page.
2. **While nothing is released, it follows `main`**: it asks for the commits
   on `main` newer than the commit the app was built from
   (`GET .../commits?sha=main&per_page=1&since=<that commit's time + 1 s>`).
   With one commit a page, the `Link` header's last page counts them. Any:
   main has changes this build lacks, with the newest one's first line, the
   comparison of the two commits as the page to read, and the `package`
   workflow's runs on `main` as where to get a build. Once a version is
   released, main is no longer asked.

**The commit is read at every build.** A build step (`cmake -P
cmake/GhostnoteBuildCommit.cmake`) writes `build.cpp` of `ghostnote_update` with the
commit (`git log -1 --format=%H %ct`), only when it changed, so a build with
nothing new compiles nothing. Outside a git checkout (a source archive) the
commit is empty, and while nothing is released such a build says it cannot
compare itself with main. `ghostnote-cli --json version` shows the commit.

**A new module, `ghostnote_update`** (std, core, yyjson; no Qt), holds the check:
what to ask next and what GitHub's answers say (`Check`), one answer at a
time. The app fetches with Qt Network; `ghostnote-cli update-check` reads saved
answers from files, so tests and scripts see what the app would say to them
without going online.

**In the app** (`Updates`, its only code that goes online):

- Help ▸ *Check for updates…* checks and shows the result in a dialog: up to
  date, the new release with *Download* (its page), or main's changes with
  *What's new* (the comparison) and *Download* (the builds of main, which
  GitHub only lets signed-in people download).
- Three seconds after the window shows, unless Help ▸ *Check for updates at
  start* is turned off, it checks without a word unless there is news; news is
  told once, in a notice with a *Details* button, and again only when newer
  news comes (another release, or another newest commit on main). The choice
  and the news told are kept in the settings; checks and screenshots keep
  them in memory and never check at start.
- A request sends only what any browser sends, with `User-Agent:
  Ghostnote/<version>`, through the system's proxy, and gives up after 15 seconds.
  Failures at start say nothing; asked from the menu, the dialog says why: no
  connection, no answer in time, GitHub's limit reached, an error, or an
  answer it could not read.

**HTTPS in the packages.** The Windows packages now carry Qt's Schannel TLS
plugin (Windows' own TLS), not OpenSSL's, which would need OpenSSL's libraries
next to it, nor the certificate-only one; this changes what ADR-0145 left out.
macOS and Linux deploy the TLS plugins Qt's deployment picks (Secure Transport;
OpenSSL from the system). The smoke test fails when no TLS backend loads, so
every installed package proves it can reach GitHub.

## Consequences

- People with a package learn of a newer Ghostnote at the next start, from a
  single request (two while nothing is released), without an account.
- Tests never go online: the module is tested with GitHub's answers in
  strings, the CLI with answers in files (`tests/cli/update/`), the app's
  `Updates` against a web server on the machine, and the window
  (`app.smoke_updates`) against answers in a folder read as file URLs.
- Every commit relinks what uses `ghostnote_update` (the app, the CLI and their
  tests), as its `build.cpp` changes.
- Distributions that update Ghostnote themselves (a future Flatpak) will want the
  check off by default; a build option for that is left for then.
- Still to come: installing the update (after signing), and a choice of
  channel (releases or main) once releases exist.
