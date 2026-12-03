# Security study: what a file, a sound bank or a package can do to Ghostnote

Date: 2026-12-03. The owner asked what security problems Ghostnote could
have, since it runs offline. This file keeps the answer: what can reach
Ghostnote, what its readers, its packages and its build do when what reaches
them is made to harm, what is already done well, and the order to fix the
rest. It gives the roadmap its section "Security" (`docs/roadmap.md`), and
moves there the fuzzing The lab left for after 1.0 (LAB-14).

## 1. Method and limits

- The code was read at `main` `2c0d2bc`, by area: the Guitar Pro readers;
  the other song readers and the core arithmetic they feed; the sound banks
  and the audio decoders; the app's own surfaces, the network, the packages
  and CI. Each finding was then read again at its `file:line`. Every
  `file:line` is at `2c0d2bc`.
- Nothing was built, run or fuzzed. Sizes and times said "about" are worked
  out from the code, not measured; each task measures its own.
- GitHub's settings were read through its API on 2026-12-03, with one job log
  of the `package` workflow on `main`. FluidSynth 2.6.2 was read in vcpkg's
  build tree with the overlay's patches applied; it is not in the repository.
- What is said of Qt, Windows, GitHub and other projects comes from their own
  pages (section 8) and is to be checked again before Ghostnote depends on it.
- Each finding says where the fault is and what it allows, enough to fix it;
  none is written as a ready attack.

## 2. Conclusion

1. **No memory corruption found by reading.** Every byte, bit and index the
   readers take from a file, where it was followed, is checked before use
   (section 5). Reading is not proof: the bit-level decoders (GPX, FLAC) and
   the libraries underneath (FluidSynth, libsndfile and its codecs, miniz,
   pugixml) are what fuzzing settles (SEC-14).
2. **A small file can still take the machine.** No reader has a budget for
   what it builds. A MIDI file of a few dozen bytes, a Guitar Pro 7 file of a
   few hundred kilobytes, or a MusicXML or `.ghost` file of tens of kilobytes
   asks for gigabytes; several loops are quadratic in counts the file sets;
   one setting of an SFZ instrument hangs the audio thread, and the window
   with it, at every start, since the bank is opened again (SEC-3 to SEC-9).
3. **"Offline" has two holes.** A song's title and track names are shown as
   styled text, and an SFZ instrument names its samples by any path: both can
   make Ghostnote reach another host when a file is opened, and on Windows
   open a share that is offered the player's credentials (SEC-1, SEC-2). Each
   is a small change, and they come first.
4. **A package cannot be told from a copy.** The packages are unsigned and
   carry no provenance, and two inputs of their build are not pinned: the
   AppImage's runtime, and Qt, checked with a SHA-1 from the server it comes
   from (SEC-15 to SEC-17).
5. **Fuzzing moves before 1.0.** The lab left it for after 1.0, "when a need
   shows" (LAB-14). The need shows: every reader faces files anyone can make,
   and this study is a reading that fuzzing has to back.
6. **Each new surface starts bounded.** The play-along's decoders, the guitar
   rig's captures, plugins and the chat bring new readers and new ways in.
   Each comes with its limits and a fuzz target in its first pull request,
   and the chat takes a song's text as data (SEC-20, SEC-21).

## 3. What can reach Ghostnote

- **Files a person opens**: Guitar Pro 3 to 8, MusicXML and `.mxl`, MIDI,
  text tablature (also pasted), `.ghost`, and the copies kept for recovery.
- **Sound banks**: SoundFonts (`.sf2`, `.sf3`, read by FluidSynth) and SFZ
  instruments with their WAV and FLAC samples (read by Ghostnote's own code).
  The last bank opened is remembered and opened again at start.
- **The network**: the update check, to `api.github.com` only (ADR-0192).
- **The packages and their build**: what CI downloads and runs, and what a
  person downloads.

Nothing else reaches it: no account, server, telemetry, plugin or script;
QML comes only from the app's own module; song files name no bank or sample;
nothing of the microphone is kept or sent.

The harms weighed: code run as the player (memory corruption); the app or the
machine held (memory, time); another host or the player's credentials reached
from a file; files read beside the ones chosen; a package not built by the
project. Left out: someone who can already write to the player's profile, and
other users of the same machine. Worth keeping in mind: `ghostnote-cli
import` run on a server over files others upload, where every "held" finding
becomes one others can cause.

## 4. Findings

**Medium** holds the app or the machine, or reaches another host from a file;
**low** is undefined behaviour with no memory effect found, or hardening. None
is high: none corrupts memory, as far as the code was read.

### Another host reached from a file

**SEC-1. Song text shown as styled text. Medium.** A song's title, its track
names and its other texts reach QML labels that set no `textFormat`, so Qt's
automatic format shows any markup in them as styled text
(`src/app/qml/SongTabs.qml:77`; alike in `RecoveryDialog.qml`, `Main.qml`,
`SongPane.qml`, `MixPopup.qml`, `WordsPopup.qml` and the commit summary of
`UpdatesDialog.qml`). The readers keep these texts as the file writes them
(`guitar_pro_binary.cpp:447`, `musicxml.cpp:3153`, `midi_import.cpp:2074`).
Styled text shows images by URL, and nothing limits what QML fetches (the app
sets no `QQmlNetworkAccessManagerFactory`): a file can make Ghostnote reach a
host each time it is opened, and on Windows open a share, which is offered the
player's NTLM credentials. That Qt fetches such an image is its documented
behaviour; the task's test confirms it in Ghostnote. Only the command palette
sets a format, and it escapes its text (`command_search.cpp:297`). Wanted:
plain text for every label of text from a file or the network, through one
component; QML's network limited to what the app needs; `app.smoke` opening
a song whose texts are markup and checking that nothing is fetched.

**SEC-2. SFZ paths reach any file, share or device. Medium.** A sample's
name, `default_path` and `#include` are joined to the bank's folder with
`operator/`, which drops the folder when the name is absolute
(`sfz_bank.cpp:886`, `sfz.cpp:383`, `sfz.cpp:670`), and `../` climbs out of
it. An SFZ instrument can so make Ghostnote open any file the player can
read, a share on another host (on Windows, offered the player's NTLM
credentials), or a device that never ends, which the include reader reads
whole into memory (`sfz.cpp:662`). The bank is remembered and opened again at
every start (`audio_controller.cpp:1058`, `restoreSound`). Nothing read is
sent anywhere. A SoundFont must be a regular file (`sound_font.cpp:390`); an
SFZ instrument's files need not be. Wanted: one resolver for includes and
samples that refuses absolute names and roots, keeps what it resolves under
the bank's folder or its parent (so that `../Samples/` still works), and
opens only regular files of a capped size.

### Held by a small file

**SEC-3. A MIDI file is as long as its latest end-of-track. Medium.** The
song gets measures up to the latest end-of-track event (`smf.cpp:211`,
`midi_import.cpp:931-947`), which a file of a few dozen bytes can put
hundreds of millions of measures away; a short time signature multiplies it.
Each measure costs memory several times over. Wanted: the song ends near its
last note, end-of-track ignored on tracks without notes, within the budget of
SEC-5.

**SEC-4. Guitar Pro 7's counts are unbounded, and its ids can be used again.
Medium.** The binary reader caps measures, tracks, beats a voice and bend
points (`guitar_pro_binary.cpp:68-71`, through `count()` at 212). The reader
of Guitar Pro 6 to 8 caps none of them, and builds a new beat or note for
every reference to an id (`guitar_pro.cpp:1445`, `1005-1038`, `1121`): a few
hundred kilobytes of XML, which compresses well, can stand for billions of
beats. Wanted: the binary reader's limits in this reader, notes a beat
capped, every beat counted against the budget of SEC-5.

**SEC-5. No budget for a song's size. Medium.** A staff holds a slot for each
measure (`song.cpp:290`), so a song costs tracks × staves × measures, and no
reader caps that product: MusicXML gives every part the first part's
measures (`musicxml.cpp:3306`), `.ghost` takes arrays of any length
(`native_format.cpp:840`, `1193`), text tablature starts a track at each new
set of string names, and MIDI makes up to 16 instruments a track. A file of
tens of kilobytes asks for tens of gigabytes. A song file is read whole with
no cap on its size (`archive.cpp:295`), and a zip entry gets a buffer of its
declared size, up to 512 MiB, before its data is inflated
(`archive.cpp:139-143`). Wanted: one import budget in `ghostnote_io`, shared
by every reader: the file's size and each entry's, tracks, staves a track,
measures, their product, beats and notes; a file past it refused with a
`FormatError` that names the limit, as the binary reader's `count()` does.

**SEC-6. Loops quadratic in counts the file sets. Medium.** Each Guitar Pro
mix table searches every earlier one of its track
(`guitar_pro_binary.cpp:1030`); a chord is shared by comparing it with every
chord before it (`chord_pool.hpp:18`); Guitar Pro 7's automations, fermatas
and lyric lines do alike (`guitar_pro.cpp:1809`, `1646`, `1531`). A warning
is compared with every earlier one (`warnings.hpp:29`), and text tablature
and MIDI can make one a line or a track (`text_tab.cpp:644`, `smf.cpp:221`).
Text tablature scans a staff's rhythm letters, repeat counts, chord names and
spans again for each measure (`text_tab.cpp:1528`). A few megabytes, opened
or pasted, take from minutes to hours (about). Wanted: lookups by key, or a
cursor that only moves forward; warnings kept by key with their line in their
location and their number capped; each held by a test with a time limit.

**SEC-7. SFZ preprocessing has no budget. Medium.** Each `#define` is applied
once, in a fixed order, so one whose value names a define applied after it
grows at every step (`sfz.cpp:224-228`); the defines are sorted again after
each one (`sfz.cpp:214`); includes are limited in depth (`sfz.cpp:18`), not
in number. A few hundred bytes expand without end. Wanted: a budget of files,
bytes and line length; the defines sorted once.

**SEC-8. Samples have no memory budget. Medium.** A FLAC stream that does not
say its length keeps every frame it holds (`flac_reader.cpp:577`, `432`), and
a frame of a few dozen bytes can stand for a mebibyte of samples. A bank's
samples have no budget of number or bytes (`sfz_bank.cpp:769-779`), and they
are told apart by how their names are spelled, so one file named three ways
is read three times (`sfz_bank.cpp:874-880`). Wanted: a limit of samples in
each decoder, a byte budget for a bank, names compared after
`lexically_normal`.

**SEC-9. One SFZ region can hang the audio thread. Medium.** A looping voice
steps back by the loop's length until it is inside the loop
(`sfz_bank.cpp:725-728`). A step large enough, from `transpose` (clamped to
±100000, `sfz.cpp:411`), `tune` or `pitch_keytrack` (unbounded, `sfz.cpp:448`
to `453`), or a sample rate up to 2^32 − 1 (`wav_reader.cpp:126`), never
gets inside it. The first note hangs the device's callback, the window waits
for that callback (`system_audio.cpp:290`), and since the bank is opened again
at start, the next session hangs at its first note too. Wanted: the position
wrapped with `fmod`; the step, the pitch opcodes and sample rates clamped;
numbers that are not finite refused; a test that renders one block of each
such region in time.

### Undefined behaviour, no memory effect found

**SEC-10. `Fraction` can overflow. Low.** Addition multiplies 64-bit terms
unchecked (`fraction.hpp:45-47`). Tuplets of many primes in one voice (both
Guitar Pro readers take any tuplet up to 64, `guitar_pro_binary.cpp:821`),
`<divisions>` changed inside a MusicXML measure (`musicxml.cpp:1570`), or a
`.ghost` offset of 63-bit terms overflow it. Signed overflow is undefined:
the `sanitize` job stops on it, a release build computes wrong, possibly
negative, times. Wanted: checked arithmetic that throws, which every reader
already turns into an error; `<divisions>` bounded as the exporter bounds
them (2^20, `musicxml_export.cpp:359`); `.ghost` denominators bounded.

**SEC-11. Other overflows, and numbers that are not numbers. Low.** `std::abs`
of a raw 32-bit key (`guitar_pro_binary.cpp:507`), sums of values Guitar Pro 7
gives, a FLAC residual that reaches 2^40 (`flac_reader.cpp:281` and the LPC
after it), an SFZ key's octave (`sfz.cpp:639`), and a tempo position that is
not a number, which `std::clamp` lets through (`guitar_pro.cpp:1737`). Each
is range-checked afterwards or becomes a float, so no memory effect was
found; each stops UndefinedBehaviorSanitizer, under which the fuzzers run.
Wanted: values bounded before arithmetic, residuals past 32 bits refused,
numbers that are not finite refused.

**SEC-12. Imports that Ghostnote's own reader refuses. Low.** A negative
MusicXML `<duration>` (only `<backup>` is clamped, `musicxml.cpp:1235`) puts
a tempo change before its measure starts; a MIDI tuning text can change the
number of strings (`midi_import.cpp:1985`) without the check `.ghost` makes.
Such a song saves as a `.ghost` that does not open again
(`native_format.cpp:1083`). Wanted: durations clamped, the number of strings
checked, and every import checked against the model's rules at its end.

### The libraries underneath

**SEC-13. FluidSynth is held back by its overlay, and SF3 samples reach every
reader of libsndfile. Low.** The overlay port fixes FluidSynth at 2.6.2
(`cmake/vcpkg-ports/fluidsynth/portfile.cmake:10-11`); vcpkg's own port is at
2.6.3 since 2026-11-23, and the monthly move of the baseline (Dependabot)
does not move an overlay. GitHub has no security advisories for vcpkg's
packages, so no alert says when FluidSynth or libsndfile needs a fix.
FluidSynth opens an SF3 sample through libsndfile, which guesses its format,
and only warns when it is not Ogg: a SoundFont's samples so reach every
reader of libsndfile and, with the `mpeg` feature, mpg123. The overlay's two
patches touch the build and fonts shared between synths, not reading.
Wanted: the overlay on 2.6.3, a check that says when it falls behind vcpkg's
port, a patch that refuses SF3 samples that are not Ogg; FluidSynth,
libsndfile and its codecs read about at every move of the baseline.

### The check that backs this study

**SEC-14. Damaged files tried at random, not guided.** The MusicXML and text
tablature tests cut and damage each file of their corpus with fixed seeds
(`tests/io/test_musicxml.cpp:1694`, `tests/io/test_text_tab.cpp:613`), and
Guitar Pro and GPX have tests of damaged files. Nothing damages `.mxl`, MIDI
(one case), `.ghost`, SFZ, WAV or FLAC; no such test sets a limit of time or
memory; no fuzzer guided by coverage reads any format (LAB-14). Wanted, before
1.0 and after the budget of SEC-5, so that the fuzzers find what the budget
does not already refuse: a libFuzzer target for each reader, built with the
sanitizers of the `sanitize` preset, each with its corpus; a few minutes on
each pull request and longer on a schedule; each crash kept as a case of the
corpus.

### The packages and CI

**SEC-15. Packages unsigned and without provenance. Medium.** Nothing signs a
package (no `codesign` or `signtool` anywhere), and `SHA256SUMS` sits on the
release beside the files it checks (`release.yml:80-92`). SmartScreen and
Gatekeeper warn about every Ghostnote package alike, so a changed copy offered
elsewhere cannot be told from the project's. ADR-0065 and ADR-0138 accept
unsigned packages, and `docs/SCOPE.md` notes that macOS signing needs a paid
account. Wanted now: each package's build provenance attested by the
workflows that build it (`actions/attest-build-provenance`), verified by the
release rehearsal, and how to verify it in `SECURITY.md`. Before 1.0, a
decision of the owner's: signing on Windows and macOS (section 6).

**SEC-16. The AppImage's runtime is not pinned. Medium.** appimagetool is
fetched at a fixed release and checked against its digest
(`package.yml:72-81`), but `ghostnote.py` calls it without `--runtime-file`
(`scripts/ghostnote.py:736`), so at each build it downloads the runtime from
the `continuous` release of AppImage's type2-runtime, as the job log says.
That runtime is the first code that runs at every start of the AppImage.
Wanted: the runtime at a fixed tag, checked by SHA-256, passed with
`--runtime-file`.

**SEC-17. Qt is checked by a SHA-1 from its own server, or not at all.
Medium.** `scripts/install_qt.py:102-110` fetches each archive's `.sha1` from
the server the archive comes from, and skips the check when there is none; Qt
goes into every package. The sounds, the fonts, ccache and appimagetool are
pinned by SHA-256. Wanted: a SHA-256 for each archive of the Qt version used,
kept in the script, failing when one is missing or differs.

**SEC-18. The update dialog opens links it does not check. Low.** The release
page it opens is the API's `html_url`, taken as given (`check.cpp:254-260`,
`UpdatesDialog.qml:83`); the builds of `main` it links are listed by branch
(`check.cpp:303`), and a pull request from a fork's branch named `main` would
be built there too (not seen: no fork has opened one). TLS is checked and no
certificate check is turned off anywhere, so only GitHub or the project could
change the answer. Wanted: the release page built from the repository and the
version, the commit checked as 40 hexadecimal digits, the builds' link limited
to pushes.

**SEC-19. Actions by tag, and CI's Python tools unpinned. Low.** Every
`uses:` names a tag, and the repository allows any action without SHA
pinning (`allowed_actions: all`, `sha_pinning_required: false`); CI installs
its Python tools, `py7zr` among them, at whatever version is current
(`.github/actions/toolchain/action.yml:26-31`, `74`). Wanted: actions pinned
by SHA, which Dependabot moves, with SHA pinning required; the Python tools
from a requirements file with hashes.

### New surfaces

**SEC-20. Each new reader starts bounded. Requirement.** The play-along's
decoders (Milestone 6), Neural Amp Modeler captures (Milestone 9) and, after
1.0, the presets of VST3 and LV2 plugins bring new readers of files from
anywhere. Each comes with its limits in the budget of SEC-5 and a fuzz target
in its first pull request. A plugin is code the player chooses to run, and is
scanned in a process of its own, so that one that crashes takes only the scan.

**SEC-21. The chat takes a song's text as data. Requirement.** The chat's
plan already asks before saving, exporting or opening files, refuses by
default what is asked outside Ghostnote's tools, keeps API keys in the
system's keychain, and lets other programs reach its tools only when the
player turns that on, on the loopback or a local socket with a token
(`docs/roadmap.md`, "The chat"). One case is left: a song's titles, lyrics
and texts are written by whoever made the file, and they reach the model with
the context. Wanted: the song's text sent marked as the file's content, never
as instructions; no permission widened by what a tool returns; an API key
sent only over HTTPS or to the loopback.

## 5. What is done well

- **Every read checked.** The Guitar Pro binary reader checks each read and
  caps every count (`guitar_pro_binary.cpp:212-228`, `68-71`); GPX caps what
  it unpacks at 64 MiB and checks back references and sectors
  (`gpx_container.cpp:104-124`); the WAV reader checks every chunk's size,
  and the FLAC reader never reads past the end and checks both CRCs; SMF
  stops a variable-length number at 4 bytes (`smf.cpp:116`); text tablature
  is limited to 64 MiB
  (`text_tab.cpp:2051`); MusicXML clamps numbers where it reads them
  (`musicxml.cpp:71`).
- **No path from a file.** Only fixed entry names are read from an archive,
  into memory, so a zip writes nowhere; pugixml expands no external entity;
  song files name no bank or sample.
- **Errors, not crashes.** Every reader's failure reaches the app and the
  CLI as a message, from worker threads too (core `parallel.hpp`); there is
  no `assert` in the readers.
- **The sampler.** End, offset and loop points clamped to the sample
  (`sfz_bank.cpp:462`); nothing allocated on the audio thread; a SoundFont
  must be a regular file with the right signature; FluidSynth built without
  its network, LADSPA or audio drivers of its own
  (`cmake/vcpkg-ports/fluidsynth/portfile.cmake:29-35`).
- **Saving.** Saves, exports and recovery copies are written under a
  temporary name and renamed; export names are cleaned.
- **The network.** The update check only tells (ADR-0192), asks one host,
  gives up after 15 seconds and parses the answers strictly; no certificate
  check is turned off; the smoke test fails without a TLS backend. QML comes
  only from the app's module, and nothing builds QML from data.
- **The microphone** is open only while the tuner is, and nothing of it is
  kept or sent.
- **The build.** The sounds, fonts, ccache and appimagetool pinned by
  SHA-256, vcpkg at a pinned commit; no `pull_request_target`; the default
  token reads only, and `contents: write` goes only to the job that drafts a
  release, which is published by hand; caches written only from `main`; every
  test but the app's under AddressSanitizer and UndefinedBehaviorSanitizer
  (ADR-0105).
- **The repository.** Required checks on `main`, administrators included, no
  force pushes; secret scanning with push protection; private vulnerability
  reports (`SECURITY.md`); Dependabot for the actions and the vcpkg baseline.

## 6. Decisions for the owner

1. **Signing.** Windows (Authenticode: a certificate, or a signing service
   for open-source projects) and macOS (Developer ID and notarisation, with
   Apple's paid account, `docs/SCOPE.md`). Until then, provenance (SEC-15) is
   what a player can check, and `SECURITY.md` says how.
2. **The update check at start.** It is on by default (`updates.hpp:109`), so
   every start tells GitHub the player's address and version. It is also how
   a player hears of a fix. Kept on, the README's words "sends nothing about
   you" are worth making exact.
3. **The readers in a process of their own.** Decided on 2026-12-03: no.
   The readers are Ghostnote's own code and check every read (section 5);
   the budget, the sanitizers and fuzzing (SEC-5, SEC-14) remove what a
   process of their own would contain, while that process would carry each
   song back to the app and add a program to every package. Taken up if
   fuzzing finds a crash in a library underneath (FluidSynth, libsndfile and
   its codecs, miniz, pugixml) that cannot be fixed or bounded in Ghostnote.
   Plugins are another matter: code the player chooses to run, scanned in a
   process of their own (SEC-20).

## 7. Order

1. SEC-1 and SEC-2: another host reached from a file; small, and on Windows
   the player's credentials are offered.
2. SEC-9, SEC-7 and SEC-8: a bank that hangs or fills the machine, opened
   again at every start.
3. SEC-5 with SEC-3 and SEC-4: the import budget, in one place, then the
   readers that need it most.
4. SEC-6: the quadratic loops.
5. SEC-10 to SEC-12: the arithmetic, so that the fuzzers stop only on what is
   new.
6. SEC-14: fuzzing, once the budget refuses what is already known.
7. SEC-16, SEC-17, SEC-19 and SEC-15's provenance: the build, before the
   first release.
8. SEC-13: FluidSynth's overlay, at the next move of the baseline.
9. SEC-18, and the owner's decisions of section 6, before 1.0.
10. SEC-20 and SEC-21, with each new surface.

## 8. Sources

Qt:

- QML Text, `textFormat` and styled text:
  https://doc.qt.io/qt-6/qml-qtquick-text.html

Checks:

- libFuzzer: https://llvm.org/docs/LibFuzzer.html
- ClusterFuzzLite, fuzzing in CI: https://google.github.io/clusterfuzzlite/

The build and the packages:

- GitHub, security of GitHub Actions:
  https://docs.github.com/en/actions/reference/security/secure-use
- GitHub's action that attests build provenance:
  https://github.com/actions/attest-build-provenance
- AppImage's type2-runtime: https://github.com/AppImage/type2-runtime
- Dependabot and vcpkg, version updates only:
  https://github.blog/changelog/2025-08-12-dependabot-version-updates-now-support-vcpkg/
- FluidSynth's releases: https://github.com/FluidSynth/fluidsynth/releases
