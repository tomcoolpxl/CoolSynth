# WP10, the Play face, with its engine change

Not built. It follows WP06 (the rack), WP07 (the sound's arp, 8 macros) and WP08 (the live record, the source strip), all built; WP09 may come before or after it.
Decided in D375, D389, D390, D392, D394, D395, D397, D402, D404, D412 and D413; the phrases and the Arp box's ten are in `WP10-proposals.md` (D392).
The measures are `coolsynth-etched-live-picture.html`, `coolsynth-etched-browser.html`, `coolsynth-etched-arp-box.html`, `coolsynth-etched-states.html`, `coolsynth-etched-menus.html`, `coolsynth-etched-additions.html` and `coolsynth-etched-window.html`, all in `docs/design/mockups/`.
It changes the shared engine once and the saved formats once: the engine part goes first, alone in the build folder.
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (WP10 question)" and list it in the report.

CoolSynth is releasable again when this package is done (D375).

## What it is for

A player plays, chooses and auditions sounds without ever opening the lid.
- The glass shows every block of the sound with its real waveform as it plays.
- The browser over the window finds a sound by room, kind and what it is made with, previews it with a phrase of its kind, and rates it.
- The Arp and Chord box sets the arp and chord on the Play face.
- A card's lamp switches its slot off and on, saved with the sound.

Judged by: playing without ever opening the lid; every factory sound renders bit for bit as before; the frame budget holds.

## The measures

- `coolsynth-etched-live-picture.html`, "All" and the views `?q=5` and `?q=6`: the glass. The picked ways are the page's `BASE` (effects as blocks with arrows, one block width, sources side by side with a +, full name or short name or tag), with the shared ground of `?q=5` way C (D413); `?q=6` holds the short names.
- `coolsynth-etched-browser.html`, "All" and `?q=1` to `?q=5`: the browser. The picks are D412's: columns way B, preview way A in the rows, stars way A in the row, Into A / B way A, the foot as D412 words it.
- `coolsynth-etched-arp-box.html`, Way A: the Arp and Chord box, "10 more" open and folded, Learn's four states.
- `coolsynth-etched-additions.html`, section 7: the box's head "Arp · layer A"; section 6: "Into A / B".
- `coolsynth-etched-states.html`, look B: a card whose lamp is off.
- `coolsynth-etched-menus.html`, look B: the right-click menu on a row of the sound list.
- `coolsynth-etched-window.html`, "Lid closed" and "Browser": where the box, the list and the top bar's Arp cap sit, and the browser's tabs and filter columns.
- `coolsynth-two-faces.html`: what a click on the top bar's Arp does.
- Measure every page with one CSS pixel on one device pixel (the packages' README says how), in graphite and in silver.

## Found out by the lead (2026-12-04, from the code at 4d2ea6d)

The live record (`external/coolsynth-engine/src/synth/v3/LiveTap.h`).
- 2076 bytes by the sum of its fields (no line states it; only "whole words" is asserted). Filled only while wanted (`SoundUnit.cpp` 344 to 348), the newest voice's by `Part::fillLive` (`Part.cpp` 214 to 268), published once a block by `EngineV3.cpp` 560 to 573.
- Each envelope has a stage (`envelopeStage`) and a level; nothing says how far through its stage it is. The global envelope has its level only, no stage. With no voice sounding both stay 0.
- No audio is carried.

Slots.
- No on and off setting exists for a slot, in the engine (`PartSettings`, `Part.h` 86 to 111) or the parameters; a type of 0 is "Off".
- A card's lamp is always drawn lit and takes no click (`Rack.cpp` 1134, 1185).
- `processorStateFormatVersion` is 19 (`SynthAudioProcessor.cpp` 83), `patchFormatVersion` 18 (`src/presets/PatchState.h` 13); only those exact numbers load.

The glass (`src/plugin/panel/PlayStrip.cpp`).
- 1246 wide from 17, ending on 1263 (D414). Still the old `picture()`: four columns at 44, 204, 364, 524, two master effects at 728 and 888, the meter at 1062, packed left.
- `pictureNow` (461 to 480) lists each layer's filled G and P slots, then Amp, then F1 to F6; a layer's inserts are not printed (473); more than four blocks or two effects are dropped (715).
- Amber arrows run between every pair of blocks, the sources included, as if in series (D412: to fix). The patches are unlit; no trace is drawn. The meter is live (WP08).
- A click on the glass does nothing.

The sound list and the browser.
- The cursor and the loaded sound's lamp are two rows (`SoundList.cpp` 68): up, down and the wheel move the cursor only; a click or Enter loads (`InterfaceModel.cpp` 1502 to 1553, 1641).
- "Into A / B" is built (`SoundList.cpp` 188 to 205, `lastLayerTab`), and the A+B notice.
- A right click on the list goes back one level (`SoundList.cpp` 47 to 55); there is no row menu.
- No browser, no ratings, no preview, no phrase player exists.
- A factory sound's kind is the bank's `kind =` (ten kinds, `BankFile.cpp` 250 to 255). A saved sound (`Documents\CoolSynth\My Sounds\*.cspatch`, `MySounds.h`) stores its name and its engine pills only: no kind and no maker.
- The Sample and Grain cards choose from the etched menu, every stop of the setting by its own names; the user's own files are not offered (`Rack.cpp` 639, 674 to 735), though the processor has `setUserFile`.

The arp and the macros.
- The top bar's Arp place is empty (`PlayStrip.cpp` 33); there is no box.
- The sound's 17 arp settings, each layer's 17 and Own arp exist (`ParameterIDs.h` 28 to 108); the chord's type, Strum, five notes and Learn (114 to 115). Learn writes into the layer's own chord while its Own arp is on, else the sound's (`SynthAudioProcessor.cpp` 792 to 798, 2160 to 2178).
- A sound loaded into layer B still follows D380 only: its macros 1 to 4 go onto knobs 5 to 8 with its names and its routings moved there (`SynthAudioProcessor.cpp` 1091 to 1175), even when layer A's sound reads 5 to 8; D390's rule is not built.

CoolSynth 303 and 808.
- 808 holds a `LiveFrame` inside `SoundUnit` (`SoundUnit.h` 221, included by `CoolSynth808/src/Processor.h` 19 and `Kit.h` 9), so a larger record changes its build; 303 uses the TB-303 and shaper headers only.

## Found out first, by whoever builds it

Before building, read the code and write a short "Found out, by the builder" section into this file.
- Where each block's output exists as a buffer in a block: a source's and a filter's in the voice (`Voice.cpp`), the Amp's, a layer's inserts and the master effects (`SoundUnit.cpp`, `EngineV3.cpp`); on which thread; at which sub-block.
- What a publish costs today, and how many samples a snapshot of each of the 32 blocks a sound can have (13 a layer, 6 master) would add to the record and to a publish.
- How a slot that is off can be skipped or passed through without a click and without changing any factory sound: where a source, a filter, an insert and a master effect would test it.
- How the global envelope is advanced, and where its stage and a stage's elapsed time live.
- How layer B's sound can play with its own macros at their starting values while knobs 5 to 8 stay layer A's (D390): whether the engine can give a layer fixed macro values, or whether that needs the engine change. If it does, it goes into the engine part.
- How a phrase can be played into the engine for a preview: on the audio thread from a list of timed notes, in the app and in a host, with the host's transport running or stopped; and how the sound in work is kept and given back (the list's "Undo: back to … (edited)" already keeps one).
- What the library knows of each instrument for the Samples view (family, style), and what `setUserFile` needs to load a file of the user's own.
- What "Made with" can be filled from, for factory sounds and saved ones (the engine pills).
- Which cards draw a lamp today: sources, filters, effects, and whether the Amp and Notes cards do.
- The smallest window the browser must fit: 614 with the lid closed, 546 with the keys hidden, and the open lid's heights.

## Found out, by the builder (chunk 1, 2026-12-04)

Where each block's output is, and on which thread.
- All on the thread that renders the unit: the audio thread, or a helper when an earlier sound rings (`AudioWorkers`).
- A source's: `g.left`, `g.right` in `Voice::renderSubBlock`, per voice, before its level, sub-blocks of at most 32 voice samples at twice the host's rate.
- A filter's or shaper's: the voice's mix, in place, after each `p.slot.process`.
- The Amp's: the part's output after the voices' sum and the decimator (`Part::renderChunk`), at the host's rate.
- A layer's inserts: `partBuffers` in `SoundUnit::render`, in effect-route steps of `effectRouteStep`; the master's: `work`, the same way.

The snapshot, as built.
- Two cycles of the lowest note sounding, from the latest rising zero crossing that leaves the span written, 128 points (a block is at most about 150 design pixels wide), each a signed byte of the trace's own peak (26 pixels high).
  - Every voice of a slot summed as heard: after the slot's level and the voice's amplifier, the two sides' mean.
  - The voices add into a bus per slot at the host's rate (only the voice samples that fall on one); a ring of 0.1 s per block, 8192 samples at 48 kHz, notes its rising zero crossings as it is written (`LiveTrace.h`).
  - Taken 60 times a second, not every block; each record carries the latest. An empty slot's, and a layer's that did not play, are zero.
- The record: 2076 bytes before, 6356 after (traces 32 x 132; envelopes' progress, the global envelope's stage and progress, the Amp's level and pan in use).
- The time on the audio thread, every slot of both layers and the master filled, 8 voices, 48 kHz, 128 samples ("V3 live tap cost"): the record cost 0.97 us a block before, 20.4 us after (0.76 % of a core); a block with the tap off unchanged (618 and 617 us).
  - Over the tap's 2 us of `INTERFACE_ARCHITECTURE.md`: the traces' rings and the voices' sums are most of it. Snapshots every block cost 50 us; at 60 a second, about 2 us a block.

A slot's switch.
- Off, a slot plays as the Off type through its own type crossfade: 5 ms in a voice (`Slot`), the raised-cosine 10 ms fade in an effect slot (`InsertSlot`). So a source is silent, a filter, shaper or effect passed by, with no click, and on again it starts fresh.
- An effect's tail goes with it, as at a type change. With every slot on, nothing in the sound changes.

The envelopes.
- `Envelope::progress()`: delay and hold by their samples left, attack, decay and release by their segment, 0 in sustain.
- The global envelope is a part's own `Envelope`, advanced once per voice sub-block in `Part::renderSpan`; its stage and progress go into the record whether or not a voice sounds.

The rest of the list above belongs to the later chunks; their builders find it out.

## What to build, in chunks

Each chunk is built, checked, committed and pushed before the next. Chunks 1, 3, 4 and 5 need the engine change; the others do not and may go in any order after chunk 2.

Chunk 1: the engine change, done once.
- The engine (in `external/coolsynth-engine`, committed and pushed there first, then the pointer here).
- Each block's short audio snapshot in the live record, for the glass's traces (D389): every filled source, filter and shaper, the Amp, each layer's inserts and each master effect. Filled only while wanted, one writer, never waits, never allocates.
- A slot's on and off setting (D390): every source, filter, shaper, insert and master effect slot. Off, the slot is silent and keeps its settings; on and off switch without a click.
- How far each envelope is through its stage, and the global envelope's stage and how far through it, so a mark moves through delay, hold and sustain and the global envelope gets one (D397).
- The app: a parameter for each slot's on and off, at the end of the host's list so no parameter moves; the bank parser and writer take it like any slot setting, a sound that does not name it is on; `processorStateFormatVersion` 20 and `patchFormatVersion` 19, with no migration (D375); `LiveState` hands the new fields on.
- With every slot on, every factory sound renders bit for bit as before.
- What must be measured, and written into this file: the record's size before and after; the time of one publish on the audio thread with every slot of both layers and the master filled, against the tap's budget of 2 µs a block (`INTERFACE_ARCHITECTURE.md`, "The budget"); a block's cost with the tap off, unchanged.
- The tests: the determinism tests (all factory sounds bit for bit, with the tap on and off); a slot switched off is silent and back on sounds again, without a click (the click detector on it); a snapshot equals what the block wrote, for a source, a filter, the Amp, an insert and a master effect; an envelope's progress runs 0 to 1 through its delay, hold, attack, decay and release; the global envelope's stage; the format numbers; a sound saved and loaded keeps a slot off; a bank line with a slot off parses and writes back.
- CoolSynth 303 and 808 build against the new engine and their tests pass, each in a clone of its own (never their working checkouts, which their own sessions use); their pointers are not moved by this package, and a line in `TODO.md` says they need it.
- `CoolSynthRender` and `CoolSynthPresetNormalizer` rebuilt by target; `docs/architecture.md`, the engine map's facts (`tools/site/build_engine_map.py`, `--png`) and `TODO.md` follow.

Chunk 2: the glass laid out as decided (no engine change).
- Its contents span the glass, the same margin left and right (16 on the page), the Out meter at the right end (D412).
- Every filled block in order, a layer's own effects (I1 to I6) after the Amp as blocks with arrows, like every other block (D412).
- One block width for both layers and the master effects; a short line ends early (D412). The page's rule: the width shared out over the longer layer's blocks and the master's, every gap 28.
- A layer's sources side by side with a + between them, no arrow; on a shared ground, a faint plate in the sources' orange behind the group (from the first source 9 before to the last 9 after, at 14 %); with one source, nothing (D413).
- A block shows its full name if it fits, else its short name, else its tag alone (D412, D413), from the approved list: Wavetable WT, String Str, Sample Smp, TB-303 303, 808 Drums, 808 Metal and 808 Snare & Clap 808, Ladder Ldr, Formant Form, Crusher Crush, Folder Fold, Phaser Pha, Flanger Flng, Chorus Cho, Delay Dly, Reverb Rev, Compressor Comp, Stutter Stut; every other type whole. The list lives in one place in the code.
- The master effects on their own line between the layers after the joint, as the page lays them.

Chunk 3: the traces (needs chunk 1).
- Each block's trace is its waveform as it plays, from its snapshot (D389), on the patch the glass's reading A has under each trace, with the page's middle line, glow and stroke, in the block's family colour.
- Read on the live pass with the rest of the record; a trace that did not move by half a pixel is not repainted.

Chunk 4: the lamp (needs chunk 1).
- A card's lamp is the slot's on and off: lit, the slot plays; a click silences it without losing its settings (D390). One undo step.
- Off, look B of the states page: the lamp is the drawing's unlit lens, the card's name goes pale, everything else stays (D394). On every card that has a lamp, whole, narrow, very narrow, compact and unfolded.
- The glass shows an off block: see "Not decided".

Chunk 5: the envelope marks (needs chunk 1).
- The chips, the modulator row's picture and the Amp card's screen move their mark through delay, hold and sustain from the record's progress, and the global envelope's chip and row get their mark (D397). Today the mark stands at the stage's start and the global envelope has none (`Sources.cpp` 280 to 290).

Chunk 6: the sound list (no engine change).
- Moving the cursor plays the sound: the arrow keys or a click load it at once, so the lit row and the lamp are one row (D389, over look then load).
- Layer A's sound reads macros 5 to 8 and another sound is loaded into layer B: knobs 5 to 8 stay layer A's, and B's sound plays with its own macros at their starting values, with a line on the hint line (D390). If this needs the engine, it is done in chunk 1.
- The right-click menu on a row (D402, look B): the sound's name as its head, "Load into layer A", "Load into layer B", a rule, "Rename…", "Delete…", "Show in folder" (the last three on the user's own sounds only), a rule, "Back", which goes up one level as the right click does today. Rows 22 high; a row that does not apply is dim.

Chunk 7: the Arp and Chord box (no engine change).
- In the closed lid's body, between the sound list and the Chord plate, as the window drawing places it; the top bar's Arp cap in the place `PlayStrip.cpp` 33 leaves, switching the sound's arp on and off (the two-faces mock-up).
- The Arp: the on switch, Latch, then Rate, Pattern, Octaves, Gate, Swing; the Chord: Chord, Strum (D390, D392).
- "10 more" at the right of the Arp's head; it unfolds the box one line downward, floating with the unfolded card's shadow, 551 by 197 open and 119 folded: Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation in one line under the first five, in the engine's order; New Patterns, a switch, joins the head's switches; "Less" folds it. Never over the keys (D395).
- Ratch Prob, Acc Every and Accent are lettered short; the hint line and the host keep Ratchet Chance, Accent Every and Accent Amount (D395).
- Learn in the Chord's head at its right, lit only while it listens; after a chord is played it goes dark and Chord reads "Learned" (D392, D395). The box is 119 high with it.
- A knob that does nothing now is drawn pale, still turnable, its hint ending with the reason (D404): Pulses, Steps and Rotation while Rhythm is Straight, the arp's knobs while the arp is off.
- While the layer's Own arp is on, the box edits that layer's arp and chord, its head reading "Arp · layer A" in place of "sets both layers" (D404, the additions page).

Chunk 8: the browser (no engine change).
- It opens over the whole window from the sound's name; picking a sound closes it (D375). It covers the window at whatever height it has.
- The head: the tabs Sounds, My sounds, Samples, the search, then "Into" with A and B, then Close (the window drawing; D412 puts Into A / B after the search).
- Filter columns as the window drawing has them: Room, Kind, Made with, each with its "All" row first.
- The rows' columns: Name, Kind, Room, Made with, Rating (D412), with the lens and a play button before the name; rows 28 high, as the sound list's.
- My sounds: the user's saved sounds, without the Room column and filter, as the browser page draws it.

Chunk 9: ratings (no engine change).
- Stars set by a click on a star in the row and in the foot (D412).
- Stored in one small file in the user's CoolSynth folder, for factory sounds and the user's own, shared by the app and the plugins (D390); a rating follows a renamed sound.

Chunk 10: the preview (no engine change).
- A play button in each row; it loads the sound and plays the phrase of its kind, and becomes a lit stop while that sound plays (D390, D412).
- The ten phrases as `WP10-proposals.md` writes them, two bars each (D392); the tempo 120 when no host plays.
- The sound in work comes back when the row is left or the browser closes (D390). The preview loads as a pick would, by the rules of D380 and D404 into the Into layer.
- The foot holds the loaded sound in full: its name, its stop button and its stars, with Undo and Clear (D412).

Chunk 11: Samples (no engine change).
- The Sample and Grain cards choose through the same browser, on its Samples tab (D235, D390), for that slot; the instruments of the library and the user's own files.

## Lines that must coincide (D406)

Alignment to shared lines outranks a drawing's own pixels. Each line below gets a measured check in "Panel: alignment" (`tests/PanelAlignmentTests.cpp`), from the laid-out parts.
- The glass: its contents' left and right margins equal; the layer letters on their row's trace middle; on a row, every tag on one line, every name on one baseline, every + and arrow on the trace's middle line; "Out" on the tags' line; the shared ground the same distance before its first source and after its last; the meter's scale ending as far from the right edge as the letters start from the left.
- The Play face's body: the sound list, the Arp box and the Chord plate share their top and their bottom line folded; the Arp's and the Chord's heads share one middle; their knob names on one line and their values on one line; the second line's names and values on one line; the last plate ends on the panel's right line 1263. The page's widths (470, 551, 210) are measured, not copied; if they do not end on 1263, the line wins and the report says the widths used.
- The top bar's Arp cap on the bar's middle and on whole pixels, 8 from its neighbours as the bar's gaps are.
- The browser: the head's caps, well and words on one middle; the filter columns' heads on one line and their rows on the table's row lines; in a row the lens, play button, name, kind, room, made with and stars on one middle; the column heads on their columns' left lines; the foot's parts on one middle; the browser's left and right on the panel's lines; everything on whole pixels.
- The menu on a row: its rows as `Menu.cpp` lays them.

## The words

From `WP11-hint-words.md`, as built.
- The sound's name: `Sound: Supersaw`.
- The list: `Search sounds · Ctrl+F`, `Show by room · click`, `Show by kind · click`, a sound's row `Supersaw · click: load`, a room's row `Main Stage · click: open`, `Back · click`, `Clear layer A · click`, `Undo: back to Supersaw (edited) · click`.
- A knob's tail: `drag · Shift: fine · double-click: reset`; idle: ` · idle: arp off`.
- Notices: `Loading Grand Piano…`, `Supersaw uses both layers: A and B replaced.`

Printed on the approved drawings, kept as approved (WP11, "Still open").
- The box: Arp, Off, Latch, sets both layers, Arp · layer A, 10 more, Less, New Patterns, Rate, Pattern, Octaves, Gate, Swing, Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation, Chord, Strum, Learn, Learned.
- The browser: Sounds, My sounds, Samples, Search by name, Into, A, B, Close, Room, Kind, Made with, Name, Rating, All rooms, All kinds, Anything, the rooms and kinds by their names.
- The row menu: Load into layer A, Load into layer B, Rename…, Delete…, Show in folder, Back.
- The glass: A, B, Out, the blocks' names and short names.

Places with no words yet: see "Not decided".

## Names for the MCP and the tests

- The glass: `glass.A.G1`, `glass.A.amp`, `glass.A.I1`, `glass.master.F1` and so on for each block shown; `read_screen` says each block's name as shown (full, short or tag) and whether it is off.
- A lamp: `card.<layer>.<slot>.lamp`.
- The box: `play.arp` for the top bar's cap, `arp.on`, `arp.latch`, `arp.more`, `arp.newPatterns`, `arp.<setting>` for each knob, `chord.type`, `chord.strum`, `chord.learn`.
- The browser: `browser`, `browser.close`, `browser.tab.sounds`, `browser.tab.mine`, `browser.tab.samples`, `browser.search`, `browser.intoA`, `browser.intoB`, `browser.room.<name>`, `browser.kind.<name>`, `browser.madeWith.<name>`, `browser.row.N` with `.play` and `.star.K`, `browser.foot.stop`, `browser.foot.star.K`, `browser.undo`, `browser.clear`.
- The row menu: `list.row.N.menu` and its rows by their words, as the other menus are named.
- `read_screen` says the browser's tab, filters, rows shown, the row playing and the loaded sound.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin: the glass for the live picture page's drawing's sound, its middle case and its fullest case, with traces from a made-up record; a card with its lamp off, whole, narrow and very narrow; the Arp box folded, open, on a layer's own arp, and Learn listening; the browser on Sounds with a preview playing, on My sounds with the row menu open, on My sounds empty, on Samples from a card; the sound list's row menu.
- Read each and compare it with its page before reporting.
- Tests: the glass's block width, names, short names and tags for every type at the fullest case; no name outside its block; the shared ground only with two sources or more; the cursor loads; D390's macros on a load into B, with layer A reading 5 to 8 and not; the row menu's rows and which are dim; the box's knobs bound to the sound's arp and, with Own arp on, the layer's; Learn's states; the ratings file written and read back, a renamed sound keeping its stars; a preview giving the sound in work back on leaving the row and on closing; a phrase's notes and times for each kind; a Sample card's choice landing in its slot; every new name inside its section; "Panel: alignment" with the new lines.
- The frame times: the glass with the fullest sound playing, every trace moving, against the 3 ms a live pass; the browser opening; a preview started while a sound plays.
- The whole suite once at the end, both programs; then the click detector on every preset (`COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"`), since this is a big feature.

## Not decided

Each blocks the part named; the lead asks the user, one question at a time, each with a view that shows only its options (D414).

The engine part (chunk 1, so these come first).
- A source's or filter's trace: the newest voice's sound, as the rest of the record, or every voice of that slot summed? Blocks the snapshot.
- How much time a trace shows and whether it stands still: a fixed span of the newest samples, or one held at a rising zero crossing so a steady note's wave stands still. Blocks the snapshot's length and the record's size.
- A filter's or shaper's lamp off: the sound passes through it (bypassed, as an effect's), or the slot is silent? D390 says "silences the slot". Blocks the engine's on and off.
- The levelling of the user's own files to the bank's loudness by a gain stored in the sound (D235, TODO 27): in this package or not? If it is, it joins chunk 1's format rise. Blocks chunk 1 and chunk 11.
- A saved sound's kind, for My sounds' Kind column and its preview phrase: chosen when saving and stored in the file, or none? If stored, it joins the format rise. Blocks chunk 1, chunk 8 and chunk 10.

The glass.
- The small words after a block's name on the drawings ("VA · 7 saws", "SVF · high-pass"): printed, and what they say for each type, or the name alone? Blocks chunk 2's names.
- An empty layer B, and a layer with a slot whose lamp is off: what the glass prints for each. Neither is drawn. Blocks chunk 2 and chunk 4.
- A click on a block of the glass: opens the lid at that block, as the two-faces mock-up does, in this package or not? Blocks nothing else.

The envelope marks.
- How the mark moves along the sustain, which has no length of its own: it stands at a place on it, or crosses it at some rate? The chips page draws it standing halfway. Blocks chunk 5.

The sound list.
- Moving the cursor: it loads the sound (D389); does it also play the kind's phrase, as the browser's play button does? Blocks chunk 6.
- D390's line on the hint line when B's sound keeps its own macros: its words. Blocks chunk 6.
- Rename… and Delete… in the row menu: how the name is typed, and the confirmation Delete asks for (TODO 29). Neither is drawn. Blocks those two rows.
- "Load into layer A" and "B" for a sound of both layers: dim, or load its layer A? Blocks the row menu.

The Arp and Chord box.
- The on switch's word when on: the drawings show only "Off", unlit. Blocks chunk 7.
- With the lid closed no tab is in view; D404's "its tab is in view" read as the tab last in view, as Into A / B reads it? Blocks the head "Arp · layer A".
- The top bar's Arp cap while the box edits a layer's own arp: still the sound's arp, or that layer's? Blocks the cap.
- Hint lines for the box: the place word before a setting ("Arp", "Arp · layer A", "Chord"), and the lines for the on switch, Latch, New Patterns, "10 more", "Less" and Learn. The page's "Arp · Chance: 100 % · drag, Shift for fine · double-click: back to its start" is in the old grammar. Blocks the box's hint lines.

The browser.
- The browser page's My sounds and Samples views (Samples with the columns Source and Family, the table Name, Style, Family, Rating; My sounds empty with "No saved sounds yet", "Save sounds with Prefs › Save sound…" and "Show folder") were drawn with the picks but not asked: build them as drawn? Blocks chunk 8's My sounds and chunk 11.
- The Samples tab opened from the Sounds browser, not from a card: what a choice there does. Not drawn. Blocks chunk 11.
- The foot as D412 picked it (the loaded sound's name, a stop button, its stars, Undo, Clear) is not drawn as one state: the lead has it drawn first. Blocks the foot.
- How a sound is picked in the browser (a click, a double-click, Enter) and what the arrow keys do there. Blocks chunk 8.
- A click on the star a sound already has: clears it, or nothing? Blocks chunk 9.
- The ratings file's folder: the app's settings folder, where `controller.json` is, or `Documents\CoolSynth` with My Sounds? Blocks chunk 9.
- The preview's tempo when a host plays (the host's, as proposed), and the phrase for a sound with no kind (Keys, as proposed): still proposals (D392). Blocks chunk 10.
- What the play button plays on the Samples tab. Blocks chunk 11.
- "Back" in a row menu inside the browser, which has no levels. Blocks the browser's row menu.
- Hint lines with none in the list: the sound's name now that it opens the browser, the tabs, the filter rows, a row's play and stop, a star, the foot's stop and stars, Close, Into A / B in the browser, the lamp on and off, a glass block. Blocks the hint line for each.

## Not in this package

- Dragging a source onto a knob (WP09).
- Sorting by a column's head, favourites, recents beyond what the Samples view draws, CLAP preset discovery, My Sounds in the DAW's program list (TODO 24).
- Copy, Paste, Swap with and the knob's menu of TODO 29 beyond the list row's.
- The controllers' pages for the new box (WP11), screen readers (WP12), the papers and the release (WP13).

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per change, and only the tests the change touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at the end, both programs.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()` first (the engine's has its own); never a loop that waits and kills; no app, no host, no screen control.
- `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- After a change to a processor header (the slot parameters, the record), rebuild every plugin target before believing a hosted test's crash: a stale object in the shared build folder is the first suspect; run "Hosted VST3" after.
- The engine is committed and pushed in the submodule first (its `main`), then the pointer here.
- Sections are opaque with one kept image, controls paint only what moves; rows and cards are pooled and never deleted inside their own click.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- Commit on `main` by path with a message file after each checked chunk; no heredocs; no branches. `git pull --rebase` before each push: a Linux session pushes to the same `main`.
- `TODO.md` item 42 before and after each chunk; `docs/architecture.md` and the engine map with chunk 1; the README in proportion.
- The report: what was built with paths and commits; the numbers measured; what could not be checked; the questions for the user, each with what it blocks.
