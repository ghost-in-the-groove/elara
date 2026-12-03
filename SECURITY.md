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

## Versions that get fixes

Ghostnote is alpha and no version has been released yet: fixes go to `main`
and the packages built from it. Once versions are released, and while the major
version is 0, only the latest one gets fixes.
