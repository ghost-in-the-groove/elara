# 0251. Audio files encoded and decoded through libsndfile

- Status: Accepted
- Date: 2026-12-02

## Context

The export as audio writes WAV files of its own making (ADR-0210, ADR-0250).
The roadmap asks for FLAC, MP3 and Ogg Vorbis too, through encoders whose
licences fit AGPL-3.0, and Milestone 6 will need to read the same formats: a
recording played under the score (WAV, FLAC, MP3, Ogg). One decision should
cover both, so that the program does not carry two ways into each format.

What is already there:

- libsndfile 1.2.2 comes from vcpkg for FluidSynth, which reads SF3
  SoundFonts through it, built with libFLAC, libogg, libvorbis and Opus (its
  `external-libs` feature) and without its `mpeg` feature. Windows packages
  ship its DLLs; macOS and Linux link it statically.
- `ghostnote_audio` holds no third-party code (ADR-0067): it reads WAV and
  FLAC samples for SFZ instruments with decoders of its own
  (`readAudioFile()`), and writes WAV.
- libsndfile's `mpeg` feature adds LAME (mp3lame 3.100, LGPL-2.0-or-later) to
  encode MP3 and mpg123 (1.33.7, LGPL-2.1-or-later) to decode it. Both are
  vcpkg ports for Windows, macOS and Linux; on macOS and Linux LAME builds
  with its own configure script, needing no tool vcpkg does not bring.

The alternatives each bring more: libFLAC, libvorbisenc and LAME called one
by one is three APIs to wrap for what libsndfile already wraps; FFmpeg is far
larger and its build far longer; dr_libs and stb_vorbis decode only.

## Decision

- A backend of its own, `ghostnote_audio_sndfile` (`src/audio/backend_sndfile`),
  is the only target that sees libsndfile, as `ghostnote_audio_fluid` is for
  FluidSynth; its public header is plain C++ and the architecture check keeps
  libsndfile out of `ghostnote_audio` and of that header.
- Encoding: `createAudioFile()` opens a file of the format its extension names
  (`.wav`, `.flac`, `.mp3`, `.ogg`) or the one asked for, and returns an
  `AudioSink` that `renderInto()` writes a block at a time, as it writes a
  `WavFileWriter`, so memory stays flat however long the song:
  - WAV stays `ghostnote_audio`'s own writer, byte for byte as before.
  - FLAC in 16 or 24 bits: the samples are rounded, and dithered, by the same
    code as WAV's (`PcmQuantizer`) before libsndfile encodes them, so a FLAC
    file decodes to the WAV file's samples exactly. Compression level 5,
    FLAC's default.
  - MP3 through LAME and Ogg Vorbis through libvorbis: variable bit rate at a
    quality from 0 to 1, by default 0.8 for MP3 and 0.6 for Vorbis, the floats
    handed over as they are, clipped. MP3 takes 8 to 48 kHz in one or two
    channels; anything else is refused before a file is made.
  - A file that cannot be made leaves nothing behind.
  - An encoder costs as much as the render of every track on every core, or
    more: `renderInto()` hands each block to a thread of its own that writes
    it while the next block renders. Two blocks are held instead of one, and
    the sink is used by one thread at a time.
- The CLI (`render-audio`) takes the format from `--out`'s extension unless
  `--format` names it (`flac16`, `flac24`, `mp3`, `ogg` beside `wav16`,
  `wav24`, `float32`), refuses the two disagreeing, and sets the lossy
  quality with `--quality`. The app's File > Export as audio… writes the
  format of the name chosen, its dialog offering the four.
- Decoding (Milestone 6): `readRecording()` reads WAV, FLAC, MP3 (mpg123) and
  Ogg Vorbis through libsndfile into floats. `ghostnote_audio`'s own decoders
  stay for SFZ samples, which they read without libsndfile's codecs, and the
  tests check the two read a WAV file the same.
- vcpkg builds libsndfile with `mpeg` too; `THIRD_PARTY_NOTICES.md` lists
  LAME and mpg123. They are LGPL like libsndfile: DLLs on Windows, linked
  statically elsewhere, Ghostnote's source letting anyone relink. The
  Windows packages leave out what vcpkg builds besides them and nothing
  loads: mpg123's player and synthesizer libraries (`out123`, `syn123`) and
  the tools LAME and mpg123 were built with (`yasm`, `pkgconf`).

## Consequences

- One library, already shipped, encodes and decodes every format the roadmap
  names. The Windows package grows by 683 KiB: LAME's DLL (364 KiB), mpg123's
  (301 KiB) and libsndfile's own 18 KiB more. macOS and Linux link them into
  the programs; their growth is not measured here.
- MP3 and Vorbis are lossy: a file never matches the render sample by sample.
  The tests decode them back and hold them to a difference at least 20 dB
  below the music (about 40 dB measured) and to a fifth of the WAV file's
  bytes at most; FLAC is held to the WAV file's samples. LAME writes its
  encoder delay and padding in the file's first frame and mpg123 reads them,
  so a decoded MP3 has exactly the render's frames.
- What each format costs to write, on the large song, is in
  `docs/performance.md`: 5.0 s for the 1000 s as FLAC, 6.5 s as MP3 and 7.7 s
  as Ogg Vorbis against 3.4 s as WAV, the writer thread having taken 25 to
  34 % off each.
- MP3's patents ran out in 2017; LAME may be shipped.
