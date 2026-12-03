# 0280. Workflows pinned, scoped and audited

- Status: Accepted
- Date: 2026-12-03

## Context

The security study (`docs/security-study.md`, SEC-19) found the workflows
naming their actions by tag, which whoever controls an action's repository can
move to other code, and installing their Python tools at whatever version was
current. Every job's token had the repository's default permissions, and
`actions/checkout` left it in `.git/config` for every later step. Nothing
looked at a workflow for these mistakes when it changed.

The packages will be built by these workflows and attested by them (SEC-15),
so what runs in them must be what the repository says, at a fixed version.

## Decision

- Every action from another repository is named by its full commit SHA, with
  its release in a comment. Dependabot proposes new releases monthly, seven
  days after they are published. The repository requires SHA pinning in its
  Actions settings, so a workflow that names an action by tag does not start.
- The toolchain action and `package.yml` are referenced as `$/...`: the
  commit being run, not `./...`, which loads whatever the workspace holds.
- Each workflow's token reads the repository's contents and nothing more; a job
  that needs more says so (the draft release writes contents, zizmor's upload
  writes security events). `actions/checkout` keeps no credentials.
- CI's Python tools come from `requirements-<tool>.txt` in the toolchain
  action, compiled with their digests from `requirements-<tool>.in` by the
  command at each file's top, and installed with `--require-hashes`: `build`
  (Ninja), `format` (clang-format) and `qt` (py7zr, on a cache miss of Qt).
  Dependabot proposes new versions monthly.
- zizmor audits the workflows, the toolchain action and Dependabot's settings
  on each pull request, on `main` and weekly. Its findings go to code
  scanning; its job fails only when zizmor cannot run. A finding accepted on
  purpose carries a `zizmor: ignore` comment and the reason above it: the two
  writes to `GITHUB_ENV` and `GITHUB_PATH` in the toolchain action take
  values from this commit's own scripts, and no workflow runs on
  `pull_request_target` or `workflow_run`.
- In the repository's settings, not in files: CodeQL's default setup analyses
  the C++, the Python and the workflows on pull requests, on `main` and
  weekly; Dependabot alerts and security updates, private vulnerability
  reporting, and secret scanning with push protection are on.

## Consequences

- Updating an action is a Dependabot pull request with the new SHA, tested by
  CI like any other change.
- A new Python tool in CI needs its `.in` file and the compiled `.txt` beside
  it, or `pip` refuses to install it.
- zizmor and CodeQL report to the Security tab and do not block a merge: their
  findings are read and fixed like the sanitizers' (ADR-0105).
- A workflow that runs on `pull_request_target` or `workflow_run` would
  undo the reason given for the two ignored findings: it needs its own review.
