# 0281. Packages attested by the release workflow

- Status: Accepted
- Date: 2026-12-03

## Context

A release's packages are built by `release.yml` and `package.yml`
(ADR-0138) and attached to a draft with one `SHA256SUMS`. That file says what
the packages were when they were uploaded, but anyone who can replace a
package can replace the file beside it: nothing ties a download to the
workflow, the commit and the tag that made it (`docs/security-study.md`,
SEC-15). Signing with Windows and Apple certificates is the owner's decision
and costs money; provenance does not wait on it.

## Decision

- An `attest` job in `release.yml`, after the packages are built, takes the
  digests of every package into `SHA256SUMS` and attests them with
  `actions/attest`: a SLSA provenance statement for each package, signed
  through Sigstore's public instance with the workflow's identity and kept by
  GitHub. Only that job gets `id-token: write` and `attestations: write`.
- The same job then verifies each package with `gh attestation verify`
  against the repository, `release.yml` as the signer and the run's ref, as a
  user would. The draft waits for it.
- A rehearsal attests and verifies its packages too, from its branch: it
  proves the step a release depends on. Its attestations name the branch, not
  a tag, so the check in `SECURITY.md`, which asks for the tag, refuses them.
- `SECURITY.md` says how to check a download.

## Consequences

- A package changed after it was built, or built anywhere else, fails the
  check.
- Each run that attests writes an entry to Sigstore's public transparency
  log with the repository, the workflow, the commit and the packages'
  digests. The repository is public, so nothing is said there that is not
  already said.
- The packages of `main` (`package.yml` alone) are not attested: they are kept
  two weeks as workflow artifacts and not distributed.
- Signing on Windows and macOS remains the owner's decision
  (`docs/security-study.md`, section 6).
