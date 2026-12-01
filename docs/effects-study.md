# Effects study: the best interfaces, the best sound, and why

Date: 2026-12-01. The owner asked for track effects, first after 1.0 and then,
the same day, before it: equalisation,
compression, reverb and whatever else matters most, taking the basic functions
and the way of working of FabFilter Pro-Q 4 and Pro-C 3 and of the best
reverbs, with interfaces of Ghostnote's own, integrated with the app and with each
other, and as efficient as they can be. This study looked at what players
praise and dislike in the effects they know, at why some sound better, and at
what each costs. The tasks are in `docs/roadmap.md`: "Milestone 8 - Mixing
effects" and "Milestone 9 - The guitar rig", before 1.0, and "Milestone 10 -
VST3 and LV2", after it. How the effects and the rig serve both a player who
only picks a preset and one who opens it in depth is in `docs/depth-study.md`.

## 1. Method and limits

Web only: the vendors' manuals, reviews (Sound On Sound, MusicRadar, MusicTech,
Tape Op), players' posts (KVR, the FabFilter, JUCE and Steinberg forums) and the
DSP literature (AES, DAFx, CCRMA, the authors' papers). Reddit and Gearspace
could not be read. Measured processor figures are scarce and mostly from single
tests; the ones below say where they come from. Nothing was tried by hand.

## 2. Conclusion

1. **The display is the interface.** What makes Pro-Q, Pro-C and Pro-R admired
   is editing on a large display with the controls floating over it: click to
   add a band, drag a node, the wheel for its width; the compressor's levels
   scrolling under its threshold; the reverb's decay drawn per frequency. Every
   control named for what is heard.
2. **Sound comes from a few known choices**, all in the public literature:
   - EQ: filters matched to the analog response so they do not cramp near the
     top of the spectrum (Vicanek), retuned without zipper noise (per-sample
     smoothing, Simper's state-variable filter), minimum phase by default.
   - Compressor: a feedforward gain computer in decibels with a smooth
     detector (Giannoulis, Massberg and Reiss), a soft knee, a release that
     follows the programme.
   - Reverb: a feedback delay network of 8 to 16 lines with a lossless matrix,
     diffusion before it, slow random modulation against metallic ringing,
     and a decay set per frequency (Jot; Dattorro's plate).
3. **Efficiency is mostly not doing work**: one reverb on a send bus instead of
   one per track; bands at 0 dB, bypassed effects and silent tracks skipped;
   analysers and meters only while shown, computed away from the audio thread;
   denormals flushed; zero latency by default, linear phase and oversampling
   only when asked. Done that way an EQ band costs about five multiplications a
   sample per channel, and a compressor, by estimate, well under a tenth of a
   percent of a core.
4. **Integration is loved where effects share one look and live where the
   track does**: Ableton's chain in the bottom panel, Studio One's small EQ
   curves and gain-reduction meters on each channel. Undo of a knob is wanted
   (one step per gesture, not twenty), A/B comparison too.
5. **What is disliked everywhere**: hidden latency, styles that sound alike,
   automatic modes the display does not explain, displays that keep running
   while hidden, a fixed reverb that cannot be adjusted (MuseScore 4's), small
   windows that do not scale.

## 3. Equaliser

**Pro-Q 4 (and Pro-Q 3 before it).** Loved: a faint preview of the band a click
would add, its shape chosen by where the click falls (a cut at either end, a
shelf when an end is dragged); drag for frequency and gain, wheel for Q, Shift
for fine, double click to type a value or a note ("A4"); a small panel beside
the selected node instead of a strip of controls; a range of ±3 to ±30 dB that
grows while dragging; the spectrum before and after; band solo; per-band
stereo, mid or side; dynamic bands; up to 24 bands, cuts up to 96 dB/oct; a
piano along the frequency axis. Disliked: spectral bands that are always linear
phase and add latency even in zero-latency mode; a gain-to-Q link that only
reacts to drags; auto gain that is an estimate presented as a measurement;
linear phase's pre-ringing on transients; darker colours in version 4. FabFilter
itself calls linear phase "a problem-solving tool", not a better mode.

**Others.** TDR Nova (a free dynamic EQ, puzzling to beginners); Kirchhoff-EQ
(analog-matched curves, praised for its sound, looks like Pro-Q); Ableton EQ
Eight (adaptive Q, hold a node to hear its band, "turn off unused bands to save
CPU"); Logic's Channel EQ (its analyser costs processor at high resolution);
Waves F6 (dynamic bands, light on the processor); analog models (Pultec, API,
SSL, Neve: few musical controls, proportional Q, but fixed frequencies and no
display).

**Why some sound better.** The bilinear transform behind the usual cookbook
filters narrows peaks and steepens cuts near the Nyquist frequency; at 44.1 and
48 kHz that is audible in the top octave. Vicanek's matched second-order filters
fix it in closed form at the cost of one biquad, cheap enough to retune often.
Retuning a direct-form biquad in steps clicks and interpolating its coefficients
can make it unstable; a trapezoidal state-variable filter keeps its state
meaningful while it is retuned. Proportional Q (narrower as the gain grows) is
what gives console EQs their feel.

## 4. Compressor, limiter and gate

**Pro-C 3 (and Pro-C 2).** Loved: the scrolling display of input, output and
gain reduction with the controls over it, which teaches what attack and release
do; the transfer curve with the live level on it; one decibel scale shared by
display, curve and meters; range, hold, side-chain EQ and listening to the
side chain; presets described by how much gain reduction they aim at; a layout
that never overwhelms. Disliked: styles that sound nearly alike; nothing on
screen showing how a style changes the knee; automatic threshold hard to relate
to what is shown; high oversampling heavy on the processor.

**Others.** TDR Kotelnikov (transparent, separate peak and RMS release, heavy on
the processor by design); Klanghelm DC1A (two knobs, "just works"); the Glue
(a bus compressor's feel, range, a release made of a slow and a fast time);
Logic's Compressor (seven circuit types, never said which); 1176 and LA-2A
models (few controls, timing that follows the programme, aliasing at fast
settings). Pro-L 2 as a limiter (metering, loudness, true peak at 5 ms of
latency). Gates: Pro-G's guitar style, Ableton Gate's draggable threshold and
return lines; for high-gain guitars, a trigger filtered to the pick's attack,
hold and hysteresis against chatter.

**Why some sound better.** A feedforward design computes the gain in decibels
from a smooth, decoupled detector: no lag, a knee that keeps its shape, and
lookahead and an infinite ratio possible (feedback designs, smoother, cannot
do either). Peak detection is precise, RMS closer to loudness; separate release
for each is part of what makes Kotelnikov liked. A release that is fast after
transients and slow after sustained compression (1176, LA-2A, Glue) sounds
natural. Fast gain changes are amplitude modulation and alias; a smoother gain
signal avoids most of it without oversampling. A limiter with a lookahead
moving minimum and a box filter cannot overshoot sample peaks; true peak needs
the side chain oversampled four times.

## 5. Reverb and delay

**Reverbs.** Pro-R 2: every control named for what is heard (space, decay,
brightness, character, distance, width), a decay-rate EQ that sets the decay
time per frequency and a display drawing it; its processor use varies a lot by
preset. Valhalla (VintageVerb, Room, Supermassive): loved for sound, low
processor use, plain panels; early and late sections with a depth between them;
randomised modulation against ringing. Seventh Heaven: a hardware reverb's
captures played in sequence so the modulation survives. Convolution: real, but
static, heavier, few controls.

**Delays.** EchoBoy (styles, saturation, ping-pong, rhythmic feel; a small window
that scales badly), Timeless 3 (filters and effects in the feedback loop; "a lot
to take in"), ValhallaDelay (tape, chip and digital modes). Guitarists use a
dotted-eighth time, a high-pass at 200-400 Hz and a low-pass at 4-6 kHz in the
repeats, and ducking while they play.

**Why some sound better.** Schroeder's combs and allpasses are cheap and
metallic; Moorer added damping in the loops and early reflections. A feedback
delay network passes several delay lines through a lossless matrix, with an
absorption filter per line scaled to its length so the decay per frequency is
set apart from the density (Jot). Slowly varying or randomised modulation
spreads the resonances (Dattorro: "delay modulation is a key"; Schlecht and
Habets). A diffuser before the loop, eight channels or more, a Householder or
Hadamard matrix and a shelf in the loop are a well-documented recipe.

**Cost.** In one Sound On Sound test, ten algorithmic reverbs added about 2 % of
a processor and ten convolution reverbs 3-4 %: the implementation matters more
than the kind. A Hadamard matrix costs N·log₂N additions, a Householder N; eight
or sixteen lines fill SIMD lanes. A 4 s stereo delay at 48 kHz holds about
1.5 MB; an eight-line reverb about 300 KB. Feedback loops decaying into
denormals cost about a hundred cycles each on x86 unless flushed to zero.

## 6. Saturation

**The admired ones.** Saturn 2: 28 styles, up to six bands added with a "+" and
crossovers dragged on the spectrum, drive, feedback, dynamics, tone and mix per
band; loved for its range and display, found complex, heavy at its highest
quality. Decapitator: five styles that really differ, few controls, a tilt, low
and high cuts and a low "thump"; aliasing reported at 44.1 kHz. Klanghelm SDRR
and the free IVGI: a response control for which part of the spectrum saturates,
asymmetry, dynamics; light (about 0.4 % of a core in one test). Tape models
(Softube Tape, UAD Studer and ATR-102): a machine and one amount; the head bump
and high loss move with tape speed; the best are heavy and add latency. Ableton
Saturator and Roar: the curve drawn with the live input on it, an emphasis
filter before the shaper and its inverse after, a curve dragged to change the
amount. Softube Saturation Knob: one knob and "keep high, neutral, keep low",
loved, but without level matching until late. Inside other effects: Pro-C 3's
character (tube, diode, bright) with a drive linked in reverse to the threshold,
so one move trades compression for saturation; Pro-Q 4's subtle and warm
characters, which split opinion, not least for having no control.

**Why some sound better.** The curve decides the harmonics: a symmetric curve
gives odd ones, a bias adds even ones; a hard knee spreads energy into high
orders, a soft one keeps it low. Emphasis (an EQ before the shaper and its exact
inverse after) chooses which band distorts without changing the tone. Tubes
shift their bias with recent level; a cheap version blends the shaper in with
the level. Tape adds hysteresis (Chowdhury's open model), speed-dependent losses
and a head bump. Above all, **aliasing is what gives digital saturation away**:
a driven shaper's spectrum falls slowly, so 2x oversampling buys only about
6 dB. Antiderivative antialiasing (Parker, Zavalishin and Le Bivic) removes most
of what folds back at little cost; with 2x it is enough, with 4x aliasing stops
mattering even for a hard clipper. Vicanek's x/√(1+x²) sounds like tanh, has a
simple antiderivative and a stable antialiased form, at two square roots and a
division a sample.

**Interaction.** Level matching by default, said to be an estimate (louder
sounds better and misleads); the curve with the live input; styles that differ;
nothing hidden in context menus. Dry and wet mixed inside the oversampled stage,
or the oversampling filters comb the blend.

## 7. The rest a band's mix needs

- **Transient shaper.** Two envelope followers, fast and slow, their difference
  setting the gain: attack and sustain with no threshold (SPL Transient
  Designer's two knobs; Kilohearts adds speed, pump and a clip). Saves dull
  SoundFont drums and picked guitars, for almost no processor. Disliked: it
  boosts the top without low punch; followers that track the waveform distort.
- **Multiband dynamics.** Pro-MB filters dynamically instead of splitting, at
  zero latency; Linkwitz-Riley splits need allpass compensation beyond two bands
  or neighbouring bands make peaks and notches. OTT's single depth control is
  loved, its flattening hated. In a guitar band's mix it is a last resort: a
  dynamic EQ band fixes narrow problems better.
- **Width and utility.** Mid/side width stays mono-compatible, a Haas delay does
  not. Width cannot widen a mono source, and many SoundFont patches are mono.
  Keeping the lows mono is a high-pass on the side. Gain, phase, mono and swap
  cost nothing and belong together, with meters: loudness (ITU BS.1770, two
  filters and gated blocks), stereo correlation, the spectrum.
- **Guitar pedals.** Guitar Pro 8 has seven wahs, an octaver, a pitch "whammy",
  four fuzzes, two compressor pedals, a volume pedal, a vibe and a rotary
  speaker. A wah is one filter swept by the pedal's position (the Cry Baby
  measured at CCRMA); an auto-wah sweeps it with an envelope. Audio pitch
  shifters lag and wobble on chords; Ghostnote knows every note, so an octave below
  or a whammy pedal can be made note by note, without latency or artefacts, and
  the score's whammy bar can drive it. Fuzz belongs in the saturation, a
  compressor pedal in the compressor's presets, a vibe in the phaser.
- **Rotary speaker** for organ parts: Doppler from modulated delay lines and
  amplitude modulation, horn and drum apart; light.
- **Not needed**: a de-esser (no vocals; a dynamic EQ band tames cymbals), a
  separate exciter or bit crusher (modes of the saturation), a tuner.

## 8. Guitar programs and integration

**Guitar Pro 8.** A track's sound is a sound bank and up to six pedals or amps;
the master has a compressor/limiter, a reverb and an EQ. Opinion on its sampled
engine is mixed ("sounds worse than MIDI"), and players ask for plugins.
MuseScore 4 has two aux sends with its own reverb, which players call terrible
and cannot adjust. Amp and cabinet simulation matters when a library plays clean
direct samples, as the one Ghostnote includes does; Ghostnote's drive (ADR-0203) already
simulates a cabinet with two low-passes.

**Integration.** Loved: Ableton's chain of a track's effects in the bottom panel;
Studio One's channel strip (gate, compressor, EQ, limiter, the order swappable)
and its small EQ curves and gain-reduction meters on each mixer channel; send
buses; A/B and A/B/C/D snapshots. Disliked: plugin parameters that must be
enabled before they can be automated (Pro Tools); knob moves left out of undo
(Cubase) or flooding it (Renoise: twenty steps a knob).

## 9. What Ghostnote takes from it

- **One chain per track, two send buses, one master.** Effects go after a
  track's sound, before its fader and pan, where the drive already sits; a reverb
  bus and a delay bus shared by every track; a master chain before the output.
  MIDI's reverb and chorus sends (controllers 91 and 93) and Guitar Pro's track
  and master effects, where a file holds them, fill them in on import.
- **Interfaces of Ghostnote's own** that work the way Pro-Q, Pro-C and Pro-R do (the
  display is the interface, controls float over it, every control named for what
  is heard), drawn in the app's theme and the track's hue, with one header
  (bypass, preset, A/B, reset), one decibel scale and one set of knobs and meters
  across every effect. FabFilter's names, style names and look are not used.
- **Where they live**: the caret's track's chain in the lower panel, beside the
  piano roll, left to right; a small EQ curve, a gain-reduction meter and the
  send levels on each track's card in the song panel.
- **The song keeps them.** Effect settings are part of the song and the native
  format, each gesture one undo step, every parameter changeable during the song
  as volume and pan are (ADR-0191), with no step to enable it.
- **Sound**: matched EQ filters on state-variable filters with per-sample
  smoothing, a feedforward compressor in decibels with a smooth detector, a
  feedback delay network reverb with diffusion, modulation and decay per
  frequency, a delay on the song's tempo map.
- **One saturation core** (emphasis, gain, bias, an antialiased shaper, a DC
  blocker, inside 2x or 4x oversampling) shared by the saturation, the
  compressor's and the EQ's characters, the drive and the amp; the drive
  (ADR-0203) becomes two settings of it, and gains the antialiasing it lacks.
- **What only a score editor can do**: a wah moved by the score's marks, an
  auto-wah opened by each note, an octave or a whammy pedal made note by note,
  a gate opened by the notes themselves.
- **Efficiency**: zero latency by default, nothing that does not change the
  sound computed, effects asleep in silence with tails computed from their decay,
  displays only while shown, nothing allocated or locked on the audio thread,
  measured in `docs/performance.md`.

## 10. Order of the effects

From most to least value for songs built around guitars, in three milestones:

1. **Mixing effects**: the chain and the buses; the EQ; the compressor; the
   saturation; the reverb; the delay; a limiter on the master; a transient
   shaper; utility and meters; multiband dynamics last.
2. **The guitar rig** (the instrument's own sound, as Guitar Pro's pedals and
   amps): rigs saved and changed during the song; a gate; drives and fuzz on the
   saturation core; wahs, with the wah marks Guitar Pro files hold and Ghostnote
   drops today; an octaver and a whammy pedal made note by note; a volume pedal;
   modulation (chorus, tremolo, phaser with a vibe, flanger) and a rotary
   speaker; an amp; cabinets from impulse responses; a spring reverb
   (dispersive allpass chains; a patent, US8391504, to be checked first).
   Captures of real amplifiers (Neural Amp Modeler) are planned beside an amp
   of Ghostnote's own: a capture is a small network (about 20 KB for a Nano, 300 KB
   for a Standard) copying an amp at fixed settings, played by an MIT-licensed
   C++ core. Reports, not measurements of ours: a Standard takes about 8 % of a
   desktop core, a Feather about 4 %, a Nano about 3 %; the newer A2 models are
   said to match a Standard for a fraction. On a small device (MOD Dwarf) a Nano
   takes over a third of the processor. Sources:
   https://docs.rs/crate/NeuralAmpModeler-rs/0.1.0/source/docs/benchmarks.md,
   https://forum.mod.audio/t/neural-amp-modeler/10112,
   https://www.tone3000.com/blog/understanding-nam-types,
   https://tone3000.com/guides/nam-a2-the-complete-guide,
   https://neural-amp-modeler.readthedocs.io/en/latest/model-file.html.
   Measured since on this project's machine (`docs/performance.md`, "Amp
   captures", ADR-0212): a Standard about 8 % of a core as reported, a
   Feather 3 % and a Nano 2 %, an A2-Full as much as a Standard and an
   A2-Lite about 2 %; the trainer now writes both A2 sizes in one file.
3. **VST3 and LV2**, after 1.0: other makers' effects and instruments, for what
   the built-in ones do not cover; LV2 opens the free plugins MOD's pedalboards
   use.

## 11. Sources

- Pro-Q: https://www.fabfilter.com/help/pro-q/using/eqdisplay,
  https://www.fabfilter.com/help/pro-q/using/processingmode,
  https://www.soundonsound.com/reviews/fabfilter-pro-q-4,
  https://prod.fabfilter.com/forum/add-comment/7873,
  https://www.musicradar.com/reviews/fabfilter-pro-q-3
- Other EQs: https://bedroomproducersblog.com/2023/06/20/tdr-nova-equalizer-review/,
  https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/,
  https://support.apple.com/en-al/guide/logicpro/lgcef1edc1d7/mac
- EQ design: https://www.vicanek.de/articles/BiquadFits.pdf,
  https://www.vicanek.de/articles/2poleShelvingFits.pdf,
  https://www.w3.org/TR/audio-eq-cookbook,
  https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf,
  https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.0.pdf
- Pro-C: https://www.fabfilter.com/help/pro-c/using/displays,
  https://www.fabfilter.com/help/pro-c/using/sidechainsection,
  https://www.fabfilter.com/help/pro-c/using/oversampling,
  https://www.soundonsound.com/reviews/fabfilter-pro-c-3
- Other dynamics: https://www.tokyodawn.net/tdr-kotelnikov/, https://klanghelm.com/DC1A,
  https://www.soundonsound.com/reviews/cytomic-glue,
  https://www.fabfilter.com/help/pro-l/using/truepeaklimiting,
  https://www.fabfilter.com/help/pro-g/using/timecontrols
- Dynamics design: https://www.aes.org/e-lib/browse.cfm?elib=16354,
  https://www.soundonsound.com/sound-advice/compressor-topology,
  https://signalsmith-audio.co.uk/writing/2022/limiter/
- Reverbs: https://www.fabfilter.com/products/pro-r-2-reverb,
  https://valhalladsp.com/2011/04/26/valhallaroom-an-overview/,
  https://www.liquidsonics.com/why-fusion-ir-is-different-from-other-convolution-reverbs/
- Delays: https://www.soundonsound.com/reviews/sound-toys-echoboy,
  https://musictech.com/reviews/plug-ins/fabfilter-timeless-3-review/,
  https://valhalladsp.com/2019/04/16/valhalladelay-the-mode-control,
  https://www.nailthemix.com/delay-faqs
- Reverb design: https://ccrma.stanford.edu/~jos/pasp/History_FDNs_Artificial_Reverberation.html,
  https://ccrma.stanford.edu/~dattorro/EffectDesignPart1.pdf,
  https://signalsmith-audio.co.uk/writing/2021/lets-write-a-reverb/,
  https://www.dafx.de/paper-archive/2011/Papers/74_e.pdf
- Cost: https://www.soundonsound.com/node/4911907,
  https://juce.com/tutorials/tutorial_spectrum_analyser/,
  https://steinbergmedia.github.io/vst3_dev_portal/pages/Tutorials/How+to+use+the+silence+flags.html
- Saturation: https://www.fabfilter.com/help/saturn/using/display,
  https://www.soundtoys.com/wp-content/uploads/Decapitator-Manual.pdf,
  https://kvraudio.com/product/ivgi-by-klanghelm,
  https://www.ableton.com/en/manual/live-audio-effect-reference/,
  https://www.fabfilter.com/help/pro-c/using/styleandcharacter,
  https://www.fabfilter.com/help/pro-q/using/character-mode
- Saturation design: https://www.vicanek.de/articles/AADistortion.pdf,
  https://dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA,
  https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html,
  https://ccrma.stanford.edu/~jatin/chowdsp/Products/ChowTapeManual.pdf,
  https://www.soundonsound.com/techniques/when-should-you-use-oversampling
- Other effects: https://www.soundonsound.com/reviews/spl-transient-designer,
  https://kilohearts.com/products/transient_shaper,
  https://www.fabfilter.com/help/pro-mb/using/processingmode,
  https://www.soundonsound.com/sound-advice/q-can-haas-delays-be-mono-compatible,
  https://www.guitar-pro.com/docs/gp8/appendix/effects,
  https://ccrma.stanford.edu/realsimple/faust_strings/Digitizing_CryBaby.html,
  https://ccrma.stanford.edu/~jos/doppler/dafx02.pdf,
  https://en.wikipedia.org/wiki/LUFS
- Guitar Pro and integration: https://www.guitar-pro.com/docs/gp8/audio/soundsetup/sound-settings,
  https://www.guitar-pro.com/docs/gp8/audio/score-mastering,
  https://handbook.musescore.org/sound-and-playback/mixer,
  https://www.soundonsound.com/techniques/studio-one-compressor-options,
  https://midi.org/renaming-of-cc91-and-cc93
