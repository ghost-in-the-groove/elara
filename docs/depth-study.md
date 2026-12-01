# Depth study: simple first, deep on demand

Date: 2026-12-01. While the piano roll, the mixing effects and the guitar rig
were planned, the owner asked that every feature be simple for a player who
only wants to pick something and play, and powerful, with full control, for one
who wants to go further: presets made to be picked, which can also be opened
and changed in depth, as MOD Desktop's pedalboards are. The owner said this
applies to every function of Ghostnote and asked for it to be studied rather than
assumed. This study looked at what the research on progressive disclosure
says, at how music programs and guitar rigs serve both kinds of player, and at
what goes wrong. It gives the interface its sixth principle
(`docs/interface.md`), the tasks that apply it across the app
(`docs/roadmap.md`, "The interface"), and the depth of the piano roll,
Milestone 8 and Milestone 9.

## 1. Method and limits

Web only: the usability literature (Nielsen Norman Group, the ACM and Springer
papers of Findlater and McGrenere and of Leung and others), the vendors'
manuals (MOD, Line 6, Neural DSP, Fractal, Arobas, IK Multimedia, Native
Instruments, Positive Grid, Ableton, Apple, Arturia, FabFilter, Bitwig,
Reason Studios), reviews (Sound On Sound, MusicRadar, Guitar World) and
players' forums (MOD, Fractal, MuseScore, Apple's). Reddit and Gearspace could
not be read. Three facts come from secondary sources and are marked so below.
Nothing was tried by hand.

## 2. Conclusion

1. **One model, two faces.** Everywhere it works, the simple face is a view of
   the same thing the full editor shows: a macro is a mapping onto real
   parameters, a preset opens into its full chain, a snapshot is a set of
   changes on the same rig (Ableton's racks, Guitar Rig's macros, Helix's Focus
   View, Reason's Combinator). Where the simple face kept a state of its own it
   drifted away from the real thing, and MOD's forum turned a proposed simple
   view down for that reason: it must be "a projection of the same pedalboard".
2. **No global beginner switch.** Logic's "Show Advanced Tools", off on a fresh
   install, left menus that did not match the tutorials until, by Apple's own
   account as quoted on its forum, Logic 12 made every feature always
   available. Disclosure works when it is local to a panel and the panel
   remembers it.
3. **Two levels at most**, a face and the full editor, behind a door named for
   what it opens ("Side chain", "Edit rig"), not "More". Designs with more
   levels "typically have low usability" (NN/g); MuseScore 4's "Show more",
   which folds again on the next note, costs "one extra click for every note".
4. **Simplifying by removing is punished.** MuseScore 4 kept what about 95 % of
   users use and lost its power users; Neural DSP's fixed chains are its most
   repeated complaint. The full editor must be complete, not a stripped
   version.
5. **Hidden must not mean silent.** A folded section whose settings still change
   the sound is a trap; FabFilter disables Pro-C's expert settings while their
   panel is hidden, and a badge on a changed section does the same job.
6. **The bridge is made of a few known parts**: up to 8 named macros with
   ranges onto real parameters, presets that open and save back with tags,
   undo and A/B everywhere, snapshots, a command palette that reaches the
   advanced actions too, stable identifiers so automation survives a preset
   change, and assigning a control by touching it.

## 3. What the research says

- Progressive disclosure shows the few things most people use first and the
  rest on request; it works when the split comes from how often things are
  used and the way in is visible and honestly labelled. More than two levels
  "typically have low usability". A wizard works only when its steps are
  independent. https://www.nngroup.com/articles/progressive-disclosure/
- Beginners on a reduced word processor learnt faster, and the full
  interface's users spent about a quarter of their time recovering from errors
  (Carroll's "training wheels", 1984; from a secondary summary).
  https://jakobnielsenphd.substack.com/p/progressive-disclosure
- The cost: with a minimal layer, features were found more easily but users
  learnt less about the advanced ones than those who started with the full
  interface, and marking the layers strongly added little (Findlater and
  McGrenere, 2007); moving up to the full layer hurt the tasks already learnt
  (Leung and others, 2010).
  https://link.springer.com/doi/10.1007/978-3-540-74796-3_59
- A layer users build themselves, with a switch to the full interface, was
  preferred by 65 % against 15 % for Word 2000's self-rearranging menus, which
  were not faster either (a figure from a secondary source).
  https://www.cs.ubc.ca/labs/edapt/papers/findlater2004.pdf
- Modes cause slips, and a feature that exists only in one mode is hard to
  find. https://www.nngroup.com/articles/modes/ Accelerators should be
  optional and invisible to novices.
  https://www.nngroup.com/articles/ui-accelerators/
- Most users stay "perpetual intermediates" and few ever switch modes (a
  commentary, not a measurement).
  https://blog.codinghorror.com/defending-perpetual-intermediacy/

## 4. Music programs

- **Logic Pro.** The advanced switch above. Smart Controls drive several of a
  channel strip's parameters from one knob, but editing their mappings needed
  the switch. GarageBand projects open in Logic with their tracks, mix and
  effects, one way only.
- **Ableton Live.** Racks with up to 16 macros, 8 shown by default and the count
  saved with the set; each mapping with a minimum and a maximum, inverted if
  wanted; Macro Variations as snapshots; randomise with macros left out; racks
  and devices fold, and a triangle marks what unfolds.
- **Guitar Rig 7.** 16 macros with fixed automation identifiers, so automation
  survives a preset change; a browser with tags (all must match), search,
  coloured favourites, user tags, Save, Save new and Save As; a preset recalls
  the whole rack.
- **Komplete Kontrol.** Sound types match any chosen tag, characters match all,
  across every product.
- **Arturia.** Analog Lab puts four macros up front (brightness, timbre, time,
  movement) and opens the full instrument for its owners; the instruments
  themselves have an "Advanced" panel.
- **FabFilter.** Pro-C's side-chain expert panel; Pro-Q's band controls float
  under the selected band, and users ask to pin them because they cover the
  display; undo, redo, A/B and copy in every plugin.
- **Bitwig.** An expanded view on some devices; pages of 8 remote controls per
  device or per preset.
- **Reason's Combinator.** A face of 4 knobs and 4 buttons over any chain, with
  the programmer now a fold-out editor and a panel that can be resized.
- **MuseScore 4.** Built around what about 95 % of users use; power users
  report a lower ceiling and long lists of regressions; "Show more" in the
  properties does not stay open.
- **Guitar Pro 8.** A command palette that finds any command by a few letters;
  a pedalboard per sound with presets per pedal; reviews call the interface
  confusing at first.

## 5. Guitar rigs

- **MOD Desktop and Dwarf.** For experts, a canvas: plugins dragged in from a
  bar with a tab per category, cables coloured by kind (audio, MIDI, CV), one
  output to many inputs and many cables into one input mixed. Any control
  assigned from its cogwheel (device, MIDI, control chain, CV, with a range and
  MIDI learn). Snapshots kept inside the pedalboard, which must then be saved;
  banks of pedalboards; CPU and memory in the status bar. For beginners there is
  nothing: "doing simple things on MOD is incredibly complex", a line-level
  input into a board made for a guitar fails without a word, and creating and
  managing boards, snapshots and assignments is the common complaint. The
  desktop version is a beta without the plugin shop or sharing.
  https://wiki.mod.audio/wiki/MOD_Web_GUI_User_Guide,
  https://forum.mod.audio/t/simplified-web-gui-for-mainstream-audience/13441
- **Line 6 Helix and Stadium.** A grid with two paths per processor and splits
  and merges; 8 snapshots per preset, switched without a gap and keeping the
  tails; a parameter put under a snapshot by a right click or by pressing and
  turning its knob; per-block user defaults and favourites. Stadium's Focus
  View shows the chosen block large, in five named zones a drag moves together:
  a macro built in. Called "the easiest modeler to use live". Disliked: the
  setting that keeps or discards changes made on the fly, parameters enabled
  for snapshots one at a time, models greyed out when the processor is short
  (honest but frustrating), text too small on dense Windows screens.
  https://www.soundonsound.com/reviews/line-6-helix-stadium-xl,
  https://www.guitarworld.com/gear/plugins-apps/line-6-helix-stadium-native-review
- **Neural DSP.** The plugins have a fixed chain (pedals, amp, cabinet, EQ,
  pedals) with each block switched on or off and a cabinet linked to its amp;
  loved for being immediate, disliked because "you can't adjust the overall
  signal chain". The Quad Cortex has a grid of 4 rows of 8 blocks, any parameter
  held to put it in a scene, a processor meter in the grid's corner, and blocks
  that use the processor even when bypassed; its footswitches and MIDI are
  called its two biggest weaknesses, and a scene overrides an expression pedal.
  https://www.musicradar.com/guitars/guitar-plugins/neural-dsp-archetype-john-mayer-x-review,
  https://neuraldsp.com/manual/quad-cortex
- **Fractal Axe-Fx III and FM9.** A 14 by 6 grid, 8 scenes a preset, 4 channels
  a block, a scene change without reloading; the editors are praised, while
  players coming from Helix find channels and scene controllers confusing.
  https://forum.fractalaudio.com/threads/assign-settings-to-scenes-instead-of-scene-controllers.206143/page-2
- **Guitar Pro 8.** A sound is a bank and up to 6 pedals and amps (3 on the
  master), dragged in, reordered and dragged out, each with presets; sounds
  browsed by category and heard during playback when hovered; a change of sound
  added at the cursor and named in the score ("w/disto"); no parallel paths, no
  macros. https://www.guitar-pro.com/docs/gp8/audio/soundsetup/sound-settings,
  https://www.guitar-pro.com/docs/gp8/audio/automations/sound-automation
- **AmpliTube 5, Guitar Rig 7 and BIAS FX 2.** AmpliTube shows the chosen gear
  large over the chain and builds parallel routings from four buttons (one
  chain, a split in two or three, two in parallel); called dense, its presets
  "a mixed bag". Guitar Rig shows the signal flow in a sidebar reordered by
  dragging and a processor meter in its header; called busy and hungry. BIAS FX
  builds a parallel path from a splitter and a mixer, has 4 scenes a preset and
  quick snapshots to compare edits; its cloud of 50,000 presets needed a
  curated tab.
  https://www.soundonsound.com/reviews/ik-multimedia-amplitube-5,
  https://docs.native-instruments.com/online-guides/guitar-rig-manual/en/overview-of-guitar-rig,
  https://www.soundonsound.com/reviews/positive-grid-bias-fx-2-elite

## 6. What works

- **One model behind both faces**: switching never changes or drops anything.
- **Presets as open objects**: picked, tweaked, saved over a user preset or as a
  new one with tags; the factory ones read-only but copied with a click.
- **Up to 8 named macros**, each a list of real parameters with a range,
  inverted if wanted; the full view shows and edits their targets.
- **A sensible fixed order with switches** (Neural DSP), routing kept out of
  sight until asked for with one gesture (AmpliTube's chain types, a splitter).
- **Snapshots as changes on the same rig**, switched without a gap and keeping
  tails; loading another rig is the heavier case and looks like it.
- **Assigning by touching the control**: a right click or a hold on the knob
  itself, one dialog for every kind of assignment.
- **A browser** with categories, tags, favourites, recent items and search, and
  each preset heard during playback before it is chosen; a small curated set
  rather than a flood.
- **Honest costs**: a processor meter, each block's share on it, and what will
  not fit greyed out with the reason.
- **Undo, A/B and snapshots everywhere**, and a command palette that reaches the
  advanced actions as well as the simple ones.
- **Stable identifiers** for parameters and macros, so automation, the score's
  sound changes and imports survive a preset or a version change.
- **Changes of sound named in the score** (Guitar Pro).

## 7. What goes wrong

- A global beginner or pro switch, off by default (Logic).
- A simple mode with a state of its own that drifts from the real thing (MOD's
  forum).
- Simplifying by removing (MuseScore 4) or by fixing the structure (Neural
  DSP).
- Hidden settings that still change the sound, with nothing to show it.
- Sections that fold again by themselves, or more than two levels.
- Floating panels that cover the work (Pro-Q).
- Menus that rearrange themselves (Word 2000).
- Unclear rules for changes: keep or discard on-the-fly edits (Helix), a scene
  overriding an expression pedal (Quad Cortex), parameters added to snapshots
  one by one.
- Silent failures: an input level the rig was not made for (MOD), bypassed
  blocks that still cost (Quad Cortex), dropouts at a low average load.
- Floods of presets of uneven quality, dependence on a cloud, upsells.
- Dense screens with small text (Guitar Rig, AmpliTube, Helix Native on dense
  screens).
- Actions only in a context menu, with no visible way or name to find them by
  (no study found; inferred from NN/g's guidance on discoverability).

## 8. What Ghostnote takes from it

The interface's sixth principle (`docs/interface.md`) and these rules, for
every feature:

1. **One model, two faces.** A feature's simple face and its full editor are
   views of the same data in the song or the settings; switching never changes
   or drops anything, and the simple face keeps no state of its own.
2. **No global switch.** Each panel opens on its face and remembers, from one
   run to the next, whether its full view was open. No player is labelled a
   beginner.
3. **Two levels at most**, behind a visible door named for what it opens
   ("Edit rig", "Side chain", "Played length"), never only in a context menu.
4. **Presets are open objects**: picked from a short list, heard before they are
   chosen, opened into their full structure, saved back or saved as the
   player's own with tags; Ghostnote's are read-only and copied with a click.
5. **Macros**: up to 8 named controls on a preset's face, each driving real
   parameters within ranges, shown and edited in the full view; hovering over
   one lights what it moves.
6. **Hidden is never silent**: a folded section that changes the result shows a
   mark and a reset.
7. **Undo for every gesture, A/B on every effect and rig, snapshots where a
   sound changes during the song.**
8. **Every action, the advanced ones too, in the command palette** (ADR-0135)
   with keys the player can change (ADR-0202).
9. **Defaults that work on first opening**, taken from the song where they can
   be.
10. **Stable identifiers** for parameters, macros and snapshots, so the score,
    the lanes and imported files keep pointing at the right thing.
11. **The cost in view**: what a heavy choice costs is shown before it is made,
    and what will not fit says why.
12. **Efficiency is not traded for depth**: the full view is drawn only while
    open, a face is as cheap as the feature without it, and bypassed or folded
    parts that do not change the sound cost nothing.

## 9. How it applies

**Across the app.** The note effects' groups that fold (ADR-0109), the command
palette (ADR-0135) and keys of the player's own (ADR-0202) already follow these
rules. Each panel is checked against them as it is touched: the song panel's
track cards and the track's full settings, the mixer, the practice tools, the
tuner, the dialogs. A setting that changes the result and lives only in a
dialog gets a mark where its effect shows.

**The piano roll.** The face: the notes drawn, moved and lengthened with no
tool to choose, the grid and velocities from the score, the lanes that have
something to show. The full view, on demand: a note's own velocity and its
played start and length; a lane for any parameter of the track's chain; a
command to make the selection's timing and velocities more human, with an
amount; a quantize that works on the played start only, with strength and
swing behind an arrow that remembers them. A lane folded with points in it
shows a mark.

**Mixing effects.** The face: a preset and up to four macros (for the EQ: low,
middle, high, air; for the compressor: amount, speed, output, mix), each moving
real bands and parameters. The full view: the display where everything is
edited, Pro-Q's and Pro-C's way of working, band controls that can be pinned so
they do not cover the curve; an expert section (the side chain, the knee, the
lookahead, mid and side) that shows a mark when it is not at its defaults.

**The guitar rig.** Two faces of one rig document per track:

- *The quick view* (the default): a strip in a fixed order (input, pedals, amp,
  cabinet, after the amp), each block a card with its switch and two or three
  main knobs, the rig's macros at the right (gain, tone, ambience, level), a
  browser of rigs by tags (style, gain, processor cost), favourites, recent
  ones and search, each heard on the track's own notes before it is chosen.
- *The board* ("Edit rig"), as MOD's constructor: the same rig as blocks on a
  canvas joined by visible cables; blocks dragged in from a bar at the bottom
  with a tab per category, search and favourites; a block dropped on a cable
  goes into it; parallel paths by a split and a mix, any output feeding several
  inputs and several cables into one input mixed, without loops; laid out left
  to right by itself, moved by hand if wanted; each block opened into all its
  parameters, with its own presets and the player's defaults. Audio cables only:
  what MOD does with MIDI and control cables, Ghostnote does with the score's
  marks, the lanes and the macros.
- *Snapshots*: up to 8 a rig, each the switches and values that differ, switched
  without a gap and keeping tails; a changed knob marked, saved into the
  snapshot or reverted by command; the score's sound changes (ADR-0208) name a
  rig and a snapshot. Changing rig is the heavier case, and the score shows it
  as such.
- *Assigning*: a right click on any knob assigns it to a macro, a snapshot, a
  lane or a MIDI pedal (ADR-0199), with a range, in one dialog.
- *Costs in view*: each block's share of the processor on it, the rig's on the
  track, the whole song's and the dropouts counted in the status bar; a
  bypassed block costs nothing; a block that will not fit is greyed with the
  reason.
- *Level*: the input level checked against what the rig expects, a clip or a
  mismatch said.
- *Files*: a rig is a plain file, its captures and impulse responses referred
  to by their hash and carried with it; nothing needs a cloud. Guitar Pro's
  pedalboards open into the same model.

What Ghostnote does not take: MOD's control voltage and MIDI cables, sequencer
plugins and banks of boards for a hardware unit, a cloud of presets, a fixed
chain.

## 10. Sources

- Progressive disclosure: https://www.nngroup.com/articles/progressive-disclosure/,
  https://jakobnielsenphd.substack.com/p/progressive-disclosure,
  https://link.springer.com/doi/10.1007/978-3-540-74796-3_59,
  https://www.cs.ubc.ca/labs/edapt/papers/findlater2004.pdf,
  https://www.nngroup.com/articles/modes/,
  https://www.nngroup.com/articles/ui-accelerators/,
  https://blog.codinghorror.com/defending-perpetual-intermediacy/
- Logic Pro: https://online.berklee.edu/help/en_US/logic/1617594-how-to-turn-on-complete-features-in-logic-pro,
  https://discussions.apple.com/thread/256265271,
  https://help.apple.com/logicpro/mac/10.1/en.lproj/lgcpa8854ca7.html,
  https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcp7e59f24b.html
- Ableton: https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
- Native Instruments: https://docs.native-instruments.com/online-guides/guitar-rig-manual/en/browser,
  https://www.native-instruments.com/ni-tech-manuals/komplete-kontrol-manual/en/browser,
  https://docs.native-instruments.com/online-guides/guitar-rig-manual/en/overview-of-guitar-rig
- Arturia: https://www.soundonsound.com/reviews/arturia-v-collection-8
- FabFilter: https://fabfilter.com/help/pro-c/using/sidechainsection,
  https://fabfilter.com/help/pro-q/using/bandcontrols
- Bitwig: https://www.bitwig.com/userguide/bws44-504/the_device_panel
- Reason: https://www.soundonsound.com/techniques/reason-exploring-new-combinator
- MuseScore 4: https://musescore.org/en/node/341651,
  https://musescore.org/en/node/357001
- Guitar Pro 8: https://guitarworld.com/news/guitar-pro-8,
  https://www.guitar-pro.com/docs/gp8/audio/soundsetup/sound-settings,
  https://www.guitar-pro.com/docs/gp8/audio/automations/sound-automation
- MOD: https://wiki.mod.audio/wiki/MOD_Web_GUI_User_Guide,
  https://forum.mod.audio/t/simplified-web-gui-for-mainstream-audience/13441
- Line 6: https://blog.line6.com/?p=2631,
  https://www.soundonsound.com/reviews/line-6-helix-stadium-xl,
  https://www.guitarworld.com/gear/plugins-apps/line-6-helix-stadium-native-review
- Neural DSP: https://www.musicradar.com/guitars/guitar-plugins/neural-dsp-archetype-john-mayer-x-review,
  https://neuraldsp.com/manual/quad-cortex
- Fractal: https://forum.fractalaudio.com/threads/assign-settings-to-scenes-instead-of-scene-controllers.206143/page-2
- AmpliTube and BIAS FX: https://www.soundonsound.com/reviews/ik-multimedia-amplitube-5,
  https://www.soundonsound.com/reviews/positive-grid-bias-fx-2-elite
- Neural Amp Modeler sizes: https://tone3000.com/guides/nam-a2-the-complete-guide
