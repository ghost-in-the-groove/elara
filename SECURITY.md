# Security

Ghostnote opens files that come from anywhere (Guitar Pro, MusicXML, MIDI,
text tablature, sound banks) and asks GitHub whether a newer version is out.
A file that makes it crash, hang, run out of memory or touch files it was not
asked to, and anything in how it checks for updates, can be a security
problem.

## Reporting one

Report it privately, never in a public issue: use
[Report a vulnerability](https://github.com/ghost-in-the-groove/ghostnote/security/advisories/new)
in the repository's Security tab. Say:

- what happens, and what someone could do with it;
- how to make it happen: the steps, and the file that does it attached to the
  report (zip it first if GitHub refuses its extension);
- the version (Help ▸ About Ghostnote, or `ghostnote-cli --json version`) and
  the system.

The report stays private until a fix is out; the advisory is published then.

## Checking a download

A release's packages come with a `SHA256SUMS` file and an attestation of
their provenance: signed through [Sigstore](https://www.sigstore.dev/) as
built by this repository's `release` workflow from the version's tag, and
kept by GitHub. With the [GitHub CLI](https://cli.github.com/), check a
package before installing it:

```sh
gh attestation verify Ghostnote-X.Y.Z-<platform>.<ext>   --repo ghost-in-the-groove/ghostnote   --signer-workflow ghost-in-the-groove/ghostnote/.github/workflows/release.yml   --source-ref refs/tags/vX.Y.Z
```

It fails for a file changed after it was built, or built anywhere else. The
packages are not yet signed with a Windows or Apple certificate, so both
systems warn the first time one is opened.

## Versions that get fixes

Ghostnote is alpha and no version has been released yet: fixes go to `main`
and the packages built from it. Once versions are released, and while the major
version is 0, only the latest one gets fixes.
