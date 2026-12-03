# 0282. Documentation-only pull requests build nothing

- Status: Accepted
- Date: 2026-12-03

## Context

Every pull request builds and tests Ghostnote on Windows, macOS and Linux
(ADR-0134), the three checks `main` requires: about ten minutes, longer when
the branch must be brought up to date first. One pull request in ten changes
only documentation (15 of the 150 merged before 2026-12-03), which no build
or test reads, and still waited the same ten minutes to merge.

A required check that does not run leaves the pull request waiting for it, so
the checks cannot simply be left out for such a pull request: they must run
and pass.

## Decision

- `ci.yml`'s first step compares the pull request's merge commit with its
  base. When every file it changes is documentation, the job skips the
  toolchain, the build and the tests, and passes in seconds; its summary says
  why.
- Documentation, for this rule: `docs/`, `README.md`, `CONTRIBUTING.md`,
  `SECURITY.md`, `.github/ISSUE_TEMPLATE/` and
  `.github/pull_request_template.md`. Not `CHANGELOG.md` or the READMEs under
  `src/`, which tests read, nor `LICENSE` or `THIRD_PARTY_NOTICES.md`, which
  the packages carry.
- A push to `main` always builds: it checks what was merged and saves the
  cache pull requests start from.

## Consequences

- A documentation-only pull request merges as soon as CodeQL and zizmor have
  run, about a minute.
- A test or a build step that starts reading a file of the list must take that
  file out of it, in the same pull request.
- `sanitize.yml` and `package.yml` keep their own lists of the paths that run
  them on a pull request.

A throwaway line to check that this change builds nothing.
