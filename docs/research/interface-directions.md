# Interface directions

Research for the real interface (TODO 42), 2026-11-28, for the user to read and discuss.
The question: the panel copies the Arturia MiniLab 3, and that works for one person; what do well-regarded software synths do instead, and which directions fit CoolSynth?
Nothing here is a logged decision yet. The user's picks are near the end, with the mock-up built from them.

Since then: the picks became D375 and the two faces were built in 0.9.0, eight macros per sound included; the MiniLab drawing below is gone. 0.10.0 to 0.10.3 rework that panel: the looks Fresh and Ice, a top strip with the chain, a scope and faders, the closed lid's Sounds, Arp and Chord lanes, and the eight knobs as the Pinned strip.

## What CoolSynth has today

The panel is a drawing of the MiniLab 3: a screen, a main knob, eight knobs, four faders, eight pads.
- Four knobs change their job per page; knob 5 turns the pages; pads open Home, Sound, Shape, Motion and Effects.
- The layer screen draws each layer's chain as blocks (three generators, three shapers, the amp, the inserts).
- Nothing shows every setting of a slot at once, and nothing draws a waveform, a filter curve or an envelope.

The engine has more than the panel shows.
- A modulation matrix of 24 routings per layer (`src/synth/v3/ModMatrix.h` in the engine): source, amount, target, a second source that scales it, one of 6 curves.
- About 17 sources: three envelopes, two LFOs, six per-note values, two global LFOs, a global envelope, the 16-step sequencer, four macros, chaos, the wheel, bend and the pedal.
- Targets are nearly everything: pitch, level, pan, every slot's values, LFO rates, envelope times.
- The panel has no screen for any of it; routings exist only in the bank files.

What the three users said.
- The user's brother, who works with Eurorack: the panel is confusing; look at mod matrices.
- A colleague with a Novation Circuit: fine with it, glad that every stage is there and in a logical place.
- The user: open to anything, and finds dense synth screens easier to read now that the stages are familiar.

## The families of synth interfaces

One window with live drawings: Serum and Serum 2, Vital, Hive 2, Sylenth1.
- Oscillators on top with moving waveforms, filters beside them, envelopes and LFOs in a strip below drawn as moving shapes; effects and the matrix on tabs.
- The most praised family. MusicRadar on Serum: "alive with animated visualisations"; 99sounds names Vital the best synth interface.
- Complaints: Serum 2 is "cramped"; Vital with many routings is "as bright as a big city Christmas tree".

Slots that take any engine, with a shared modulation strip: Pigments, MiniFreak V, Ableton Meld, Current.
- Pigments keeps a fixed row of modulators across the middle, each a small moving scope, dark when unused.
- Sound On Sound: "the clearest approach to modulation I've seen in a soft synth".
- Arturia said they wanted "something visual, and not end up with an old school modulation matrix".

An empty rack you fill: Phase Plant, Bitwig's Polymer and Grid, Zebra.
- Phase Plant: generators, modulators and three effect lanes, eight macros along the top.
- MusicRadar's 2025 comparison found it perhaps the easiest to understand once the idea lands; others call it intimidating at first and unwieldy when a sound grows.
- Polymer is a fixed frame whose modules swap, and it opens into a fully editable patch.

A drawing of the hardware: Diva, TAL-U-NO-LX, BA-1, Dexed.
- It works when the hardware was clear (a Juno) and fails when it was not: Dexed inherits the DX7's layout, and users say the eye has to "move back and forth" across six operators.
- CoolSynth's current panel is in this family, copying a controller instead of a synth.

A simple face over a deep one: Omnisphere, Analog Lab, Pigments Play, FM8's Easy page, Massive's macro row.
- Omnisphere: a Main page, with zoom pages for depth. Pigments 7 rebuilt its Play view to show a sound at a glance.
- Mostly liked. The friction: a simple face that can open the deep pages but not edit them, and macros with too small a range.

Patch cables: VCV Rack, Voltage Modular, Bazille.
- The most freedom and the worst overview; cable programs add tools to trace and hide cables.
- A KVR user: cables feel natural while patching, "but it makes a patch much more complex to understand".

What is called confusing, and why.
- Massive X at its release: no drawings of envelopes or LFOs; still 2 of 5 for ease of use in MusicRadar's 2025 comparison.
- Zebra 2: logic that is implied and never shown. Omnisphere: "stuck in 2005". Dexed: above.
- The common cause is missing visual feedback, more than too many controls.

How synths with many engines keep one face.
- A fixed number of knobs whose meaning changes with the engine: Plaits always has Harmonics, Timbre and Morph; Meld two macros per oscillator; MiniFreak V three knobs with changing labels.
- One slot frame with a swappable module inside: Polymer, Diva, Phase Plant.
- CoolSynth's slots are already built this way: a type and twelve values named by the type.

## Modulation on screen

A list of rows (source, amount, target): the Oberheim Matrix-12's idea, in Serum's Matrix tab, Hive 2, Surge XT, Dune 3.
- The best overview of a sound: "the quickest way of figuring out what's going on, modulation-wise, is looking at a matrix view" (KVR).
- Editing it by menus is "really cerebral, not tactile or intuitive" (Elektronauts, on the Novation Peak); fans call it fast once learned.
- Sizes found: 12 slots (Hive 2), 32 (Hydrasynth, Dune 3), 40 (Matrix-12 V). CoolSynth's 24 per layer is ordinary.

A grid, sources down and targets across: the EMS VCS3's pin board, the MiniFreak, the MatrixBrute.
- Lit crossings make it "easy to see at a glance where modulations exist" (Sound On Sound, on the MiniFreak).
- It only works for small counts: the MiniFreak has 7 sources and about 13 targets, some of them assignable.

Drag a source onto a knob, which shows a ring: Vital, Serum, Pigments, Phase Plant.
- Called "about as intuitive, simple, and efficient as it gets" (KVR). Vital's rings take the source's colour, so a sound can be traced.
- Its weakness is the overview, which is why each of these synths also has a matrix page of the same routings.

Assign mode: click a source, then every knob shows and sets that source's depth: Surge XT, Bitwig, the Hydrasynth.
- No dragging, so it works from the keyboard and with a screen reader.

Both together is the nearest thing to a consensus.
- A KVR user: "a fork and spoon situation, where ideally you have both": drag to assign, the matrix to review and adjust.
- Zebra 3's testers asked for a small window per knob listing what moves it, with a jump to the matrix.
- FabFilter Twin 3 and Phase Plant light up the valid targets while a source is being assigned.

So a matrix as a second view is the usual answer, not an odd one.
- The engine already stores exactly those rows, so a list page is the cheapest part of any direction and can be built first.
- A grid could be a second drawing of the same 24 routings, for the handful of targets a sound uses.

## Any controller, or none

Eight is the size everyone uses for a page of knobs.
- CLAP's remote control pages are eight; so are Bitwig's, NKS's, Ableton's default macros and Cubase's Quick Controls.
- The MiniLab 3 has eight knobs; the Novation Circuits have eight macro knobs that send CCs (Circuit Rhythm: CC 21 to 28; original Circuit and Tracks: around CC 80 to 87, only partly verified).
- CoolSynth already lists its eight Home knobs first and publishes CLAP pages that follow the panel.

Macros are the playing surface.
- Serum 2 went from 4 to 8; Phase Plant and Surge XT have 8; Vital and Pigments 4, and Pigments users ask for 8.
- Pigments Play and Analog Lab fix four roles: Brightness, Timbre, Time, Movement. CoolSynth's four roles (tone, character, time, movement) match.

Learning a controller inside a plugin is fragile in VST3.
- VST3 does not hand CC messages to the plugin; the host maps them, and results differ per host.
- The host's own mapping first, as CoolSynth already advises, is the safe order.

What a mouse user expects from every knob.
- Drag up and down, Shift for fine, a reset gesture (double-click or Ctrl-click), the wheel, a typed value, a value shown while it moves.
- A window that resizes, a sound browser with search and kinds, an empty starting sound, undo and redo.
- Right click: learn, reset, enter a value. This is TODO 29.

## Ideas worth taking

- Moving scopes on the modulators, dark when unused (Pigments).
- Rings on knobs in the source's colour (Vital).
- Live drawings of waveform, filter curve and envelope (Serum); leaving them out was Massive X's main fault.
- Valid targets light up while assigning (Phase Plant, Twin 3).
- A few knobs per engine with the same roles whatever the engine (Plaits, Meld), with the full twelve one step away.
- A Play face over the full editor (Omnisphere, Pigments 7), which CoolSynth 303 and 808 already do with Under the Lid.
- A matrix page of the same routings the rings show.

## Four directions for CoolSynth

One window rack.
- Every source, filter, effect and modulator visible at once, with live drawings.
- Two layers of six slots with twelve values each do not fit; it needs layer tabs, compact cards and a large window.

Map on top, one block open.
- The chain map stays in view; a clicked block opens its whole panel below: a live drawing, all its knobs, what moves it.
- Closest to today's panel and the smallest window; each block's knobs fall into pages of eight for any controller.
- Nothing shows the whole sound's settings at once.

Two faces.
- A Play face (sound list, eight named macros, arp, keys) and a full editor under a lid.
- It needs one of the other three as its editor, and the two must stay in step.

Patch grid in the middle.
- The routings as a grid of lit squares, the modules around it.
- With about 17 sources and hundreds of targets, the columns must be chosen per sound.

## The user's picks, 2026-11-28

From three pick lists; to be judged on the mock-up before any becomes a logged decision.
- Direction: two faces.
- How they connect: the lid opens below. The Play strip stays on top and the editor unfolds under it, so the window grows.
  - Passed over: one button that flips the window (as CoolSynth 303 and 808 do); no lid, blocks opening in place.
- The editor: a rack of small cards. Each card has a live drawing and 4 main knobs, and unfolds to the rest.
  - Passed over: the map with one block open; a row of full panels that scrolls sideways.
- The Play face: a live picture of the sound with the knobs on it; the sound list and the arp below.
  - Passed over: a plain list and knobs.
- The Play knobs: 8 macros per sound. This was not the recommended option.
  - It changes the engine and the file format (4 macros per layer today), and the 138 sounds have four empty macros until reworked.
  - Passed over: keeping 4 macros with the fixed four; layer A's four beside layer B's four.
- Glide, Brightness, Space and Volume: a second, smaller row always in view.
- Two layers in the editor: tabs A | B, the other layer as a thin strip to click.
- Modulation: drag onto a knob, plus a matrix page; the page is a list with a grid toggle that shows only the sources and targets in use.
- Controllers: mouse first, no controller drawn, any eight knobs follow the open block; the MiniLab's own screen stays as an extra.
- The arp: one Arp and Chord box on the Play face sets both layers; a layer whose "own arp" switch is on keeps its own.
  - Passed over: the Play face showing the selected layer's arp; the arp only under the lid.
- The sound browser: it opens over the whole window from the sound's name, and picking a sound closes it.
  - Passed over: a sidebar that slides out; only the Play face's list, grown.
- A modulator's own settings: a row under the strip that is always there. This was not the recommended option.
  - It adds about 110 of height: the open mock-up is 1280 by 956.
  - Passed over: the effects row swapping to the editor; a pop-up; a Motion tab.
- Folding: a small arrow on the effects row, the modulator row and the keys folds each to a thin line, remembered for every sound and session.
  - With the modulator row folded, clicking a source shows its editor where the effects row is.
  - In the mock-up the open window is 956 high in full, 868 with the modulator row folded, 714 with all three folded.
  - Others fold on the thing itself too: Ableton's devices fold and Wavetable and Meld have an expanded-view button, Bitwig's device headers show and hide panes, Phase Plant hides its keys behind an icon; Serum 2 has no folding and only resizes.
  - Passed over: two named views; checkboxes in Prefs; no folding at first.
- Compact cards (the user's own idea): a card folds to a short one with its 4 main settings, and opens to the drawing and the knobs.
  - What folds: both, an arrow on each card and an arrow on the Sources and Filters rows that folds or opens all of that row's cards. This was not the recommended option (whole rows only).
  - A compact card shows 4 value bars with the name and the value inside, dragged sideways. This was not the recommended option (4 small knobs).
  - In the mock-up a compact card is 52 high against 112, and both rows compact bring the open window from 956 to 836.
  - Others: Studio One's Micro Views show an effect's key controls in a small strip that expands; Guitar Rig folds each component and has a collapse-all.
  - Left open: the effects row's arrow still folds the whole row to a thin line, while the Sources and Filters arrows make cards compact.
- The build: the new panel replaces the MiniLab drawing in one step; the Matrix shows the engine's fixed connections as "built in"; saves from 0.8.0 and older are refused.
- Next step: one clickable mock-up, then the implementation plan (`docs/design/INTERFACE_PLAN.md`), then samples of the looks (`docs/design/mockups/coolsynth-styles.html`).
- The look was picked the same day and is built from the first package on: `docs/research/interface-styles.md`.
- All of it is logged as D375. The plan and the architecture: `docs/design/INTERFACE_PLAN.md`, `docs/design/INTERFACE_ARCHITECTURE.md`.

The mock-up: `docs/design/mockups/coolsynth-two-faces.html`.
- Supersaw from Main Stage with its real settings, macros, routings and master effects. No sound.
- It works: knobs turn, the lid opens, cards unfold, a source dragged onto a knob adds a ring and a row, the matrix shows as list or grid.
- Its own proposals, not picked by anyone yet: which 4 knobs are a card's main ones, an Arp button in the top bar, the colours per source.

Still open.
- The 4 main knobs for each slot type; the proposal is the first page each type has today.
- The smallest screen it must fit: open, the mock-up is 1280 by 956, so the window has to scale down.
- The migration of saved projects to 8 shared macros; the user is asked before the format changes.
- The look.

## Not verified

- No source calls Dexed's interface "a monster"; the complaints are scattered KVR posts.
- Reddit and ModWiggler could not be read; forum opinion here is KVR, Elektronauts and the Vital and Arturia forums.
- The Circuit Tracks' full CC table, and whether CC 80 to 87 covers all eight macros on the original Circuit.
- Which hosts besides Bitwig read CLAP's remote control pages.
- No design writing by Steve Duda or Matt Tytel was found beyond a press kit and a podcast.

## Sources

Reviews and comparisons.
- https://www.musicradar.com/music-tech/the-ultimate-soft-synth-showdown-serum-2-pigments-6-phase-plant-vital-and-massive-x-but-which-is-best
- https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review
- https://www.musicradar.com/reviews/tech/xfer-records-serum-613138
- https://www.soundonsound.com/reviews/arturia-pigments
- https://www.soundonsound.com/reviews/arturia-pigments-6
- https://www.soundonsound.com/reviews/native-instruments-massive-x?page=2
- https://www.soundonsound.com/reviews/arturia-minifreak
- https://www.soundonsound.com/reviews/arturia-minilab-3
- https://www.attackmagazine.com/reviews/gear-software/kilohearts-phase-plant/
- https://routenote.com/blog/vital-matt-tytel-review/
- https://99sounds.org/best-synth-vst/
- https://www.musicradar.com/how-to/how-to-make-macro-assignments-that-matter

Makers' pages and manuals.
- https://www.musicradar.com/music-tech/soft-synths/we-put-a-lot-of-effort-into-making-sound-design-easy-and-visual-and-year-after-year-we-try-to-emphasise-this-even-more-the-story-of-arturias-pigments-synth-from-early-challenges-to-the-huge-milestone-of-version-6
- https://mixdownmag.com.au/news/arturia-launches-pigments-7-redesigned-interface-and-powerful-new-sound-shaping-tools/
- https://fenderstudiopromanual.fender.com/en/Content/Built-In_Effects_Topics/Effect_Micro.htm (Studio One's Micro Views)
- https://native-instruments.com/ni-tech-manuals/guitar-rig-manual/en/overview-of-the-rack (Guitar Rig: collapse a component, collapse all)
- https://www.ableton.com/en/live-manual/12/live-instrument-reference/ (devices that fold; the expanded-view button)
- https://www.bitwig.com/userguide/latest/introduction_to_devices (the Expanded Device View; header buttons that show panes)
- https://kilohearts.com/docs/phase_plant (the keyboard behind an icon)
- https://xferrecords.com/web-manual/serum-2/resizing-the-ui (resizing by the corner)
- https://support.arturia.com/hc/en-us/articles/23729034214940-Pigments-New-in-Pigments-7 (the Play page: macros over a live picture)
- https://www.gearjunkies.com/2026/02/gearjunkies-review-arturia-pigments-7 (good for playing, slower for quick edits)
- https://www.soundonsound.com/reviews/arturia-v-collection-8 (the Advanced panel that opens under the simple one)
- https://splice.com/blog/difference-between-v-collection-analog-lab/ (Analog Lab opening the full instrument)
- https://kilohearts.com/docs/modulation
- https://surge-synthesizer.github.io/manual-xt
- https://bitwig.com/userguide/latest/the_unified_modulation_system
- https://www.bitwig.com/polymer/
- https://fabfilter.com/help/twin/using/modulationslots
- https://www.fabfilter.com/help/pro-q/using/knobs
- https://static.xferrecords.com/Serum%202%20What's%20New.pdf
- https://support.spectrasonics.net/manual/Omnisphere/edit_page/index.html
- https://www.ableton.com/en/packs/meld/
- https://github.com/free-audio/clap/blob/main/include/clap/ext/remote-controls.h
- https://www.bitwig.com/userguide/latest/midi_controllers
- https://www.ableton.com/en/live-manual/12/instrument-drum-and-effect-racks/
- https://fael-downloads-prod.focusrite.com/customer/prod/downloads/circuit_rhythm_programmer_s_reference_guide_v5_2.pdf
- https://fael-downloads-prod.focusrite.com/customer/prod/downloads/Circuit%20Programmer%27s%20Reference%20Guide%201.3_1.pdf
- https://forums.steinberg.net/t/vst3-and-midi-cc-pitfall/201879

Forum threads.
- https://www.kvraudio.com/forum/viewtopic.php?p=7954509 (drag and drop against a matrix)
- https://www.kvraudio.com/forum/viewtopic.php?p=9276056 (which interfaces made sense quickly)
- https://www.kvraudio.com/forum/viewtopic.php?p=9174303 (Zebra 3: a window per knob and the matrix)
- https://www.kvraudio.com/forum/viewtopic.php?p=7847156 (Dexed's layout)
- https://www.kvraudio.com/forum/viewtopic.php?p=5966344 (what a plugin's interface should do)
- https://www.kvraudio.com/forum/viewtopic.php?p=9159189 (macros in presets)
- https://www.elektronauts.com/t/peak-summit-mod-matrix-why-the-hate-and-how-would-you-improve-it/160886
- https://forum.arturia.com/t/feature-request-at-least-8-macros-please/7930
