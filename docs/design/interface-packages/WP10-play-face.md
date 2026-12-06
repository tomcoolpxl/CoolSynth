# WP10, the Play face, with its engine change

Chunk 1, the engine change, is built (D423); the rest is not. It follows WP06 (the rack), WP07 (the sound's arp, 8 macros) and WP08 (the live record, the source strip), all built; WP09 may come before or after it.
Decided in D375, D389, D390, D392, D394, D395, D397, D402, D404, D412, D413, D415 (the points the lead settled), D417 (the user's picks of the Play face's ten views), D421 (the dialog edge, "(edited)", the room Atelier), D423 (chunk 1 built and measured), D425 (the behaviours settled by convention, from `WP09-WP10-by-convention.md`), D427 (the seven views of `coolsynth-etched-questions-7.html`), D429 (the hint lines, `WP11-hint-words-packages-9-10.md` with the first candidate of each pair, and the lead's calls on the behaviours they rest on) D430 (the two views of `coolsynth-etched-questions-8.html`: hints in the browser's foot, a Revert button) and D442 (the user's picks in `coolsynth-etched-questions-10.html`: a filter's mode on the glass, the browser's cross-tab picks, Revert over both layers, Save sound's Kind menu; Revert's hint line); the phrases and the Arp box's ten are in `WP10-proposals.md` (D392).
The measures are listed below; each point under "What to build" names its decision and its drawing.
Chunk 1 changed the shared engine and the saved formats once: the state is 20 and a saved sound 19 (D423). Chunk 11 brings one more, small engine change with no format change: the engine plays a user file's levelling gain (D425).
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (WP10 question)" and list it in the report.

CoolSynth is releasable again when this package is done (D375).

## What it is for

A player plays, chooses and auditions sounds without ever opening the lid.
- The glass shows every block of the sound that plays, with its real waveform as it plays.
- The browser, a dialog over the dimmed panel, finds a sound by room, kind and what it is made with, previews it with a phrase of its kind, and rates it.
- The Arp and Chord box sets the arp and chord on the Play face.
- A card's lamp switches its slot off and on, saved with the sound.

Judged by: playing without ever opening the lid; every factory sound renders bit for bit as before; the frame budget holds.
- "As before" is the reference renders in the repository when a chunk starts: D426's five fixes change every factory sound's render by a hair, and its references are made anew when they go in.

## The measures

- `coolsynth-etched-live-picture.html`, "All" and the views `?q=5` and `?q=6`: the glass. The picked ways are the page's `BASE` (effects as blocks with arrows, one block width, sources side by side with a +, full name or short name or tag), with the shared ground of `?q=5` way C (D413); `?q=6` holds the short names.
- `coolsynth-etched-browser.html`, "All" and `?q=1` to `?q=5`: the browser's contents. The picks are D412's: columns way B, preview way A in the rows, stars way A in the row, Into A / B way A, the foot as D412 words it. Overruled since: the browser over the whole window (D417), the row menu's "Back" (D415) and "Show folder" (D427).
- `coolsynth-etched-questions-3.html`, the views of D417, with the way the user picked:
  - `?q=1` way B: the browser a dialog over the dimmed panel.
  - `?q=2` way B: an empty layer B on the glass.
  - `?q=3` way C: a switched-off slot left out of the glass.
  - `?q=4` way A: My sounds as drawn, with its filter columns.
  - `?q=5` way B: Samples opened from a card, all three tabs in the head.
  - `?q=6` way A: the foot, the loaded sound at the left.
  - `?q=7` way B: Rename in a small box.
  - `?q=8` way C: Delete asks in a small box.
  - `?q=9` way B: Save sound's Kind menu.
  - `?q=10` way A: the head "Arp · layer A", the switch reading "On".
- `coolsynth-etched-questions-7.html`, the views of D427, with the way the user picked:
  - `?q=1` way A: every trace fills its patch.
  - `?q=2` way B: Rename and Delete from the closed lid's list, the box centred over the list.
  - `?q=3`: way A's line "Name already in use" with way B's second step, the user's own combination.
  - `?q=4` way A: Save sound's Kind menu reads "No kind".
  - `?q=5` way A: the browser opened from a Sample card keeps the card's head and foot.
  - `?q=6` way A: "Show in folder".
  - `?q=7` way B: "(edited)" kept after a load into one layer.
- `coolsynth-etched-questions-8.html`, the views of D430, with the way the user picked:
  - `?q=1` way B: hints on a line of their own in the browser's foot, 13 sound rows in view.
  - `?q=2` way B: a Revert button after the name's arrow in the top bar, shown only while the sound is edited.
- `coolsynth-etched-questions-4.html?q=1`, way B: "Supersaw (edited)" in the top bar (D421).
- `coolsynth-etched-questions-5.html`, way C: the edge of the browser, the menus and the small boxes (D421).
- `coolsynth-etched-arp-box.html`, Way A: the Arp and Chord box, "10 more" open and folded, Learn's four states.
- `coolsynth-etched-additions.html`, section 7: the box's head "Arp · layer A"; section 6: "Into A / B".
- `coolsynth-etched-states.html`, look B: a card whose lamp is off.
- `coolsynth-etched-menus.html`, look B: the right-click menu on a row of the sound list.
- `coolsynth-etched-window.html`, "Lid closed" and "Browser": where the box, the list and the top bar's Arp cap sit, and the browser's tabs and filter columns (its size over the whole window is overruled by D417).
- `coolsynth-two-faces.html`: what a click on the top bar's Arp does, and a click on a block of the glass (D415).
- Measure every page with one CSS pixel on one device pixel (the packages' README says how), in graphite and in silver.

## Found out by the lead (2026-12-04, from the code at 4d2ea6d)

Written before chunk 1; where chunk 1 changed a line, the line says so.

The live record (`external/coolsynth-engine/src/synth/v3/LiveTap.h`).
- 2076 bytes by the sum of its fields (6356 since chunk 1). Filled only while wanted (`SoundUnit.cpp` 344 to 348), the newest voice's by `Part::fillLive` (`Part.cpp` 214 to 268), published once a block by `EngineV3.cpp` 560 to 573.
- Each envelope has a stage (`envelopeStage`) and a level; nothing says how far through its stage it is (chunk 1 added the progress). The global envelope has its level only, no stage (chunk 1 added both). With no voice sounding both stay 0.
- No audio is carried (chunk 1 added the traces).

Slots.
- No on and off setting exists for a slot, in the engine (`PartSettings`, `Part.h` 86 to 111) or the parameters; a type of 0 is "Off" (chunk 1 added the switches).
- A card's lamp is always drawn lit and takes no click (`Rack.cpp` 1134, 1185).
- `processorStateFormatVersion` was 19 (`SynthAudioProcessor.cpp` 83), `patchFormatVersion` 18 (`src/presets/PatchState.h` 13); chunk 1 made them 20 and 19. Only the exact numbers load.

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
- A factory sound's kind is the bank's `kind =` (ten kinds, `BankFile.cpp` 250 to 255). A saved sound (`Documents\CoolSynth\My Sounds\*.cspatch`, `MySounds.h`) stores its name and its engine pills only: no kind and no maker (chunk 1 added the kind).
- The Sample and Grain cards choose from the etched menu, every stop of the setting by its own names; the user's own files are not offered (`Rack.cpp` 639, 674 to 735), though the processor has `setUserFile`.
- The Save sound box is a JUCE `AlertWindow` today: Enter saves, Esc cancels, a click beside it does nothing (`PanelEditor.cpp` 760 to 764).

"(edited)" (read for D425, `WP09-WP10-by-convention.md`).
- The list's Undo row reads "(edited)" for the sound the panel replaced (`InterfaceModel.cpp` 1886, `editRecall`); the top bar's name has no mark.
- Any parameter change not made by a load sets `patchDirty`, from any thread (`SynthAudioProcessor.cpp` 1940 to 1941); a load clears it (1026, 1724, and `updatePatchName` 1056 to 1068 on a load into a layer), a save clears it (1686), an undo puts back the mark its step was taken with (`restoreSnapshot`, 2040); the project keeps it (1625, 1788).
- Two faults against D425: moving a fader (Layer A, Layer B, Effects, Volume) or the Boost marks the sound; choosing a user file (`setUserFile`, 366 to 380) does not.

The arp and the macros.
- The top bar's Arp place is empty (`PlayStrip.cpp` 33); there is no box.
- The sound's 17 arp settings, each layer's 17 and Own arp exist (`ParameterIDs.h` 28 to 108); the chord's type, Strum, five notes and Learn (114 to 115). Learn writes into the layer's own chord while its Own arp is on, else the sound's (`SynthAudioProcessor.cpp` 792 to 798, 2160 to 2178).
- A sound loaded into layer B still follows D380 only: its macros 1 to 4 go onto knobs 5 to 8 with its names and its routings moved there (`SynthAudioProcessor.cpp` 1091 to 1175), even when layer A's sound reads 5 to 8; D390's rule is not built.

A user's sample (read for D425).
- The levelling gain is saved (`pA_g1_gainDb`, 0 dB when absent; `SynthAudioProcessor.cpp` 382 to 398) and choosing another file clears it (379); nothing measures it and the engine does not read it. One loaded file is shared by every slot that names it (`UserLibrary.h` 18 to 19), so the gain has to be applied in the slot, in the engine; a file's wavetable form is already scaled to a peak of 1 (27 to 29).

CoolSynth 303 and 808.
- 808 holds a `LiveFrame` inside `SoundUnit` (`SoundUnit.h` 221, included by `CoolSynth808/src/Processor.h` 19 and `Kit.h` 9), so a larger record changes its build; 303 uses the TB-303 and shaper headers only.

## Found out first, by whoever builds it

Before building a chunk, read the code and add what it found to "Found out, by the builder".
- How layer B's sound can play with its own macros at their starting values while knobs 5 to 8 stay layer A's (D390): whether the engine can give a layer fixed macro values, or whether that needs an engine change. Chunk 1 did not make one (D423); if it is needed, it is one more engine change (see "Not decided").
- How a phrase can be played into the engine for a preview: on the audio thread from a list of timed notes, in the app and in a host, with the host's transport running or stopped; and how the sound in work is kept and given back (the list's "Undo: back to … (edited)" already keeps one).
- What the library knows of each instrument for the Samples view (family, style), and what `setUserFile` needs to load a file of the user's own.
- How a file's loudness is measured on the form the slot plays (sample, grain or wavetable), so a wavetable's own scaling is not counted twice, and where in the slot the engine applies the gain.
- What "Made with" can be filled from, for factory sounds and saved ones (the engine pills).
- Which cards draw a lamp today: sources, filters, effects, and whether the Amp and Notes cards do.
- How the browser dialog, 16 in from the window's edges, fits the window's heights: 614 with the lid closed (13 sound rows with the hint line in its foot, D430), 546 with the keys hidden, and the open lid's heights.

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

Each chunk is built, checked, committed and pushed before the next. Chunks 3, 4 and 5 use what chunk 1 built; the others need nothing of it and may go in any order.

Every dialog, menu and small box this package builds gets the dialogs' edge (D421, `questions-5.html` way C, drawn on every box of `questions-7.html`): the browser, the row menus, the Rename and Delete boxes and their second steps, the Save sound box.
- A 1 px edge in #6e675a on graphite and #0e0f11 on silver.
- A hairline of light just inside the top edge, the caps' own (`--caplit`: white at 14 % on graphite, white on silver).
- The dialogs' shadow on that page: 0 4 0 black at 34 %, then 0 9 0 black at 15 %.

How they close (D425).
- Esc closes the topmost dialog or box as Cancel or Close: a small box over the browser first, then the browser.
- A click on the dimmed panel closes the browser, as Preferences does, and closing gives the sound in work back from a preview (D390).
- A click beside the Delete box cancels it and does nothing else; the Rename and Save sound boxes ignore a click beside them, as they hold typed text.
- Enter takes the main action: in the browser it loads and closes (D415), in Rename it renames, in Save sound it saves, in the Delete box it deletes (the file goes to the Recycle Bin).

Chunk 1: the engine change. Built (D423): the engine at 01d3d5f, the app at 68e64d7; `LatencyTests` at c1c0e71 and the first start's audio device at 760afa3 came with it (D416).
- The slot switches: `pA.g1.on` to `pB.i6.on` and `f1.on` to `f6.on`, on by default, in one group at the end of the host's list so nothing moved; a bank line takes `on=off`; a sound that does not name it is on.
  - A host shows them as "A G1 On", "F3 On", after the names a slot's other settings have, as D391 did for the global envelope; they stay as built (D423).
- Off, a source falls silent and a filter, shaper or effect is passed by, the sound going through unchanged (D415, over D390's "silences the slot"), through the slot's type crossfade, with no click; the settings stay.
  - Kept as built (D423): a generator switched off also cuts its FM link; an effect switched off also cuts its tail.
- The formats rose once (D415, D423): the state to 20, a saved sound to 19, with every slot's switch, the sound's kind ("kind", a factory sound's or a saved sound's, empty when unknown) and a user file's levelling gain (0 dB when absent; played from chunk 11). Older saves are refused, with no migration (D375).
- The live record, 6356 bytes (was 2076), filled only while wanted (D423):
  - A trace of 128 points and a peak for each of the 32 blocks a sound can have, G1 to G3, P1 to P3, the Amp and I1 to I6 of each layer and F1 to F6: about two cycles of the lowest note sounding from a rising zero crossing, so a steady note stands still (D415); every voice of the slot summed as heard, its slot's level included.
  - Each envelope's progress through its stage; the global envelope's stage and progress (D397).
  - Each slot's level, pan and pitch in use; each Amp's level and pan in use (the level including the Layers page and solo, kept as built). WP09 draws their live dots, not this package.
  - The switches are host parameters, not in the record.
- Every factory sound rendered bit for bit as before, with the tap on and off, but Night Bus's Sea Pad, the one sound with an arp on layer B: its arp steps now start at the key's own sample (D416), 62 samples later than the reference; the new render is the right one (D423).
- Measured: the record costs 20.4 µs a block with every slot filled, 0.76 % of a core at 48 kHz and 128, under the 1 % limit and over the 2 µs of `INTERFACE_ARCHITECTURE.md`; a block with the tap off unchanged.

Left from chunk 1 (D423), done in this package.
- Bring the record's cost down: copy a trace only when it is taken, 60 a second; measure again and write the number into `INTERFACE_ARCHITECTURE.md`, "The budget".
- CoolSynth 303 and 808 are rebuilt against the new engine by their own sessions in their own checkouts, the 808's pointer moving to 01d3d5f there; this package does not move them (D423). `TODO.md` says they need it.

Chunk 2: the glass laid out as decided (no engine change).
- Its contents span the glass, the same margin left and right (16 on the page), the Out meter at the right end (D412).
- Every block that sounds, in order, a layer's own effects (I1 to I6) after the Amp as blocks with arrows, like every other block (D412).
- A switched-off slot is left out (D417, `questions-3.html?q=3` way C): the glass shows what sounds, and the other blocks take the width again; its card stays under the lid with its lamp unlit.
- One block width for both layers and the master effects; a short line ends early (D412). The page's rule: the width shared out over the longer layer's blocks and the master's, every gap 28.
- A layer's sources side by side with a + between them, no arrow; on a shared ground, a faint plate in the sources' orange behind the group (from the first source 9 before to the last 9 after, at 14 %); with one source, nothing (D413).
- A filter's block shows its mode after its name, "SVF · HP", "Ladder · LP24", in the engine's own mode words; every other block its name alone (D442, `questions-10.html?q=2` way A, over the first drawing's "VA · 7 saws").
- A block shows its full name with its mode if it fits, else its full name, else its short name, else its tag alone (D412, D413, D442), from the approved list: Wavetable WT, String Str, Sample Smp, TB-303 303, 808 Drums, 808 Metal and 808 Snare & Clap 808, Ladder Ldr, Formant Form, Crusher Crush, Folder Fold, Phaser Pha, Flanger Flng, Chorus Cho, Delay Dly, Reverb Rev, Compressor Comp, Stutter Stut; every other type whole. The list lives in one place in the code.
- The master effects on their own line between the layers after the joint, as the page lays them.
- An empty layer B keeps its line, empty, with its letter (D417, `questions-3.html?q=2` way B).
- A click on a block opens the lid on that block's card (D415, as the two-faces mock-up has it).
- The Out reading's hint line follows the meter while the pointer rests on it, as the CPU reading's follows its own (D429, the lead's call).

Chunk 3: the traces (reads chunk 1's record).
- Each block's trace is its waveform as it plays, from its snapshot (D389, D415), on the patch the glass's reading A has under each trace, with the page's middle line, glow and stroke, in the block's family colour.
- Every trace fills its patch whatever its level: its own peak drawn at 0.85 of the patch's half height, as the drawing's traces are (D427, `questions-7.html?q=1` way A, over a height that follows loudness).
- Read on the live pass with the rest of the record; a trace that did not move by half a pixel is not repainted.

Chunk 4: the lamp (uses chunk 1's switches).
- A card's lamp is the slot's switch: lit, the slot plays; a click switches it off, a source silent, a filter, shaper or effect passed by, its settings kept (D390, D415). One undo step.
- Off, look B of the states page: the lamp is the drawing's unlit lens, the card's name goes pale, everything else stays (D394). On every card that has a lamp, whole, narrow, very narrow, compact and unfolded.
- The glass leaves the slot out (chunk 2, D417).

Chunk 5: the envelope marks (reads chunk 1's record).
- The chips, the modulator row's picture and the Amp card's screen move their mark through delay, hold and sustain from the record's progress, and the global envelope's chip and row get their mark (D397). Today the mark stands at the stage's start and the global envelope has none (`Sources.cpp` 280 to 290).
- While a note is held the mark stands at the middle of the sustain, which has no length of its own (D415; the record's progress is 0 in sustain).

Chunk 6: the sound list and the top bar's name (no engine change).
- Moving the cursor loads the sound: the arrow keys or a click load it at once, so the lit row and the lamp are one row (D389, over look then load). It plays nothing by itself; the kind's phrase is the browser's play button (D415).
- Layer A's sound reads macros 5 to 8 and another sound is loaded into layer B: knobs 5 to 8 stay layer A's, and B's sound plays with its own macros at their starting values, with a line on the hint line (D390). Whether this needs the engine: see "Not decided".
- The right-click menu on a row (D402, look B): the sound's name as its head, "Load into layer A", "Load into layer B", a rule, "Rename…", "Delete…", "Show in folder" (the last three on the user's own sounds only; "Show in folder", D427, `questions-7.html?q=6` way A), a rule, "Back", which goes up one level as the right click does today. Rows 22 high; a row that does not apply is dim.
  - For a sound of both layers "Load into layer A" and "Load into layer B" are dim: it loads whole (D415).
  - Opened at the click, just after the row's name; where the window has no room below, it opens upward from the click (`questions-7.html?q=6`).
  - A right-click on a room's or kind's row in the closed lid's list still goes back one level, as built (D429, the lead's call).
  - The menu puts nothing on the hint line, as menus do today (D429, the lead's call).
- "Rename…" opens a small box (D417, `questions-3.html?q=7` way B): a well 26 high with the name in the screen's lettering (ArchivoSC, bold, 12), selected (the panel's orange at 50 %, the letters #f1ebde) and the caret after it, then the caps "Rename" and "Cancel"; padding 10 and 12, gaps 8.
  - In the browser it sits under its row, its left 13 before the name, 4 below the row (`questions-3.html?q=7`).
  - From the closed lid's list it sits centred over the list, the box's middle on the list's middle (D427, `questions-7.html?q=2` way B, over beside the row).
- Rename to a name My Sounds already has (D427, `questions-7.html?q=3`, the user's own combination):
  - The line "Name already in use" shows under the field, in the box's second row across its width, 7 under the first (way A's place).
  - Rename then asks a second step in the same place: `Replace "Reese Wide"?` in the Delete box's lettering, with "Replace" and "Cancel" (way B). Way A's dimmed Rename is not taken: it would leave no way to the second step.
  - Replace moves the sound it replaces to the Recycle Bin, as Delete does (D429: the Replace cap's approved line `Replace: old "Reese Wide" to Recycle Bin · click · Enter`, and Save sound's Replace "the replaced sound to the Recycle Bin").
- "Delete…" asks in a small box (D417, `questions-3.html?q=8` way C): the sound's name as on that approved box (ArchivoSC, bold, 13, letter spacing 0.06 em, in the lettering's ink, 8 before the caps), then "Delete" and "Cancel" (D427).
  - In the browser it sits in the browser's middle; from the closed lid's list it sits centred over the list, as Rename's (D427, `questions-7.html?q=2` way B).
  - Delete moves the sound's file to the Recycle Bin (the Trash on the Mac) with `File::moveToTrash()`, and the list and My sounds refresh. If the move fails the file stays and the hint line says so; nothing is ever deleted for good, and there is no undo inside CoolSynth (D425).
- An edited sound reads "(edited)" after its name in the top bar, "Supersaw (edited)" (D421, `questions-4.html?q=1` way B, the words of the list's Undo row).
  - It shows after any change to what the saved sound stores: every knob, bar and switch of the sound, the Matrix, the macros' positions and names, the arp and chord, a slot's type, lamp or file; from the panel, a controller, MIDI learn or the host's automation (D425).
  - Not after the faders (Layer A, Layer B, Effects, Volume) and the Boost, which a load keeps; not after the view (the lid, the tab in view, the keys, the browser, the theme); not after playing (notes, Mod Wheel, Pitch Bend, Aftertouch, Expression) (D425).
  - Cleared by a load, a save, Reset, and an undo back to the state the sound was loaded or saved in, as built; a preview gives the sound in work back with its mark as it was (D425).
  - Kept after a sound is loaded into one layer while the other keeps its edits: "Reese + Glass Bell (edited)" (D427, `questions-7.html?q=7` way B, over cleared, as built in `updatePatchName`).
  - To change in the code: the faders and the Boost stop setting the mark; a user file's choice sets it; a load into one layer keeps it while the other layer is edited.
- Revert, back to the sound as loaded in one click (D430, `questions-8.html?q=2` way B, over a click on "(edited)" that asks first and over an entry in a right-click menu of the name):
  - A cap "Revert" right after the name's "›" cap, 8 after it as the bar's gaps are; the bar's own cap: 26 high, padding 11 at each side, ArchivoSC bold 10, letter spacing 0.1 em, in capitals, the low bevel of D407.
  - Shown only while the sound reads "(edited)"; otherwise the bar is as built, nothing moving into its place but the bar's flexible space.
  - A click loads the sound again as it was loaded, as a load from the list does; it is taken back as a load is, by the list's "Undo: back to … (edited)" (D430, the lead's call). It asks nothing first.
  - Check on the longest name, "Minimoog Trilogy Lead (edited)": the page prints the room the bar has left after it; measure it again on the built bar.
  - After a load into one layer while the other kept its edits ("Reese + Glass Bell (edited)"), Revert gives back both layers as they were loaded; "(edited)" and Revert go; one step, taken back by the list's Undo (D442, `questions-10.html?q=5` way A).
  - Its hint line: `Revert: back to Supersaw as loaded · click` (D442, the lead's call, in WP11's list).

Chunk 7: the Arp and Chord box (no engine change).
- In the closed lid's body, between the sound list and the Chord plate, as the window drawing places it; the top bar's Arp cap in the place `PlayStrip.cpp` 33 leaves, switching the sound's arp on and off (the two-faces mock-up).
- The Arp: the on switch, Latch, then Rate, Pattern, Octaves, Gate, Swing; the Chord: Chord, Strum (D390, D392).
- The on switch reads "On" with its lens lit when the arp is on, "Off" with its lens unlit when off (D415, `questions-3.html?q=10`).
- "10 more" at the right of the Arp's head; it unfolds the box one line downward, floating with the unfolded card's shadow, 551 by 197 open and 119 folded: Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation in one line under the first five, in the engine's order; New Patterns, a switch, joins the head's switches; "Less" folds it. Never over the keys (D395).
- Ratch Prob, Acc Every and Accent are lettered short; the hint line and the host keep Ratchet Chance, Accent Every and Accent Amount (D395).
- Learn in the Chord's head at its right, lit only while it listens; after a chord is played it goes dark and Chord reads "Learned" (D392, D395). The box is 119 high with it.
- A knob that does nothing now is drawn pale, still turnable, its hint ending with the reason (D404): Pulses, Steps and Rotation while Rhythm is Straight, the arp's knobs while the arp is off.
- While the layer's Own arp is on, the box edits that layer's arp and chord, its head reading "Arp · layer A" in place of "Arp" and "sets both layers" (D404, D417, the additions page and `questions-3.html?q=10` way A).
  - With the lid closed no tab is in view: "the layer's tab in view" is the tab last in view, as Into A / B reads it (D415).
  - The top bar's Arp cap switches the arp the box edits, that layer's own while the head reads "Arp · layer A" (D415).
  - The Chord plate is then headed "Chord · layer A" in the same way (D429, the lead's call; no drawing shows it).
- The box's knobs take a right-click MIDI learn, as the same settings do on the Arp card (D429, the lead's call).

Chunk 8: the browser (no engine change).
- A dialog floating over the dimmed panel, as Preferences is (D417, `questions-3.html?q=1` way B, over the whole window and over a dialog under the lit top bar and glass).
  - The panel behind dimmed with black at 50 %; the browser 16 in from the window's edges, at whatever height the window has; corners of 6; the edge above.
  - It closes as "How they close" above says (D425).
- The hint line moves into the browser while it is open (D430, `questions-8.html?q=1` way B, over the browser ending above the panel's hint line with 11 rows, and over no hints with 14 rows as D417 had it):
  - A line of its own in the browser's foot, between the list and the foot's buttons, with the panel's hint line's look and height: 26 high, 16 in at the left, the hint lettering in the dim ink, a 1 px rule in the line colour above it; the foot under it keeps its 50 and loses its own top rule.
  - It shows the hint of whatever the pointer is over in the browser, the lines of the new list's section "The browser".
  - 13 sound rows of 28 in view in the closed window (614 high).
- Ctrl+F while the browser is open goes to the browser's search (D429, the lead's call).
- It opens from the sound's name.
- A click or the arrow keys load a sound at once, as in the list (D389, D415); Enter or a double-click loads it and closes the browser (D415).
- The head: the tabs Sounds, My sounds, Samples, the search, then "Into" with A and B, then Close (the window drawing; D412 puts Into A / B after the search).
- Filter columns as the window drawing has them: Room, Kind, Made with, each with its "All" row first.
- The rows' columns: Name, Kind, Room, Made with, Rating (D412), with the lens and a play button before the name; rows 28 high, as the sound list's.
- The Room column and filter list the bank's rooms as they are when built: 15 since the room "Atelier" came into the factory bank (D428); the browser page draws 14, so it needs a fifteenth row.
- My sounds: the user's saved sounds as the browser page draws them, with the filter columns Kind and Made with, without the Room column and filter (D417, `questions-3.html?q=4` way A).
  - Empty: "No saved sounds yet", "Save sounds with Prefs › Save sound…" and a cap "Show folder", as the browser page's My sounds empty view prints it; D427 changed the row menu's entry only, and D429's line for the cap is `Show folder · click`.
- The browser's row menu: the list's (chunk 6), with no "Back": the browser has no levels (D415; the browser page's "Back" goes).
- Rename and Delete as in chunk 6, placed as `questions-3.html?q=7` and `?q=8` draw them.
- Save sound gets a Kind menu (D417, `questions-3.html?q=9` way B, over a list of the ten kinds), so a saved sound has a kind for My sounds' Kind column and its preview phrase.
  - The Save sound box over the dimmed window, 400 wide, in its middle, as Preferences is drawn: its head "Save sound" and its ×; "Sound name" and its well; "Kind" and a menu 180 wide of the ten kinds; a rule, then "Save" and "Cancel" at the right.
  - The label is "Sound name", without a colon, as printed on the approved drawing (D425).
  - The menu starts on the kind of the sound it was made from; for a sound with no kind it reads "No kind" until one is picked (D427, `questions-7.html?q=4` way A, over starting on the first kind). The kind is stored in the saved sound's "kind" (chunk 1).
  - "No kind" is only what the well reads before a pick; the menu holds the ten kinds (D442, `questions-10.html?q=6` way A).
- The browser opened from a Sample card, a click on Sounds or My sounds: it loads into the card's layer as from the sound's name, and the browser stays open and becomes the sound's (Into, Undo, Clear layer) (D442, `questions-10.html?q=3` way A).
- A row keeps its own tab's hint line in either browser: a sound's row `… · click: load · double-click: load and close · right-click: menu`, a sample's `… · click: choose · double-click: choose and close` (D442, the lead's call).
  - Saving over a name My Sounds already has goes as Rename does (D429, the lead's call): "Name already in use" under the field, then the `Replace "…"?` step, the replaced sound to the Recycle Bin. This replaces the built `"<name>" already exists. Replace?`.

Chunk 9: ratings (no engine change).
- Stars set by a click on a star in the row and in the foot (D412).
- A click on the star a sound already has clears its rating (D415).
- Stored in `Documents\CoolSynth\ratings.json`, beside My Sounds, for factory sounds and the user's own, shared by the app and the plugins (D390, D415); a rating follows a renamed sound.

Chunk 10: the preview (no engine change).
- A play button in each row; it loads the sound and plays the phrase of its kind, and becomes a lit stop while that sound plays (D390, D412).
- The ten phrases as `WP10-proposals.md` writes them, two bars each (D392); at the host's tempo when a host plays, 120 otherwise; a sound with no kind gets the Keys phrase (D415).
- The sound in work comes back when the row is left or the browser closes (D390). The preview loads as a pick would, by the rules of D380 and D404 into the Into layer.
- The foot holds the loaded sound in full (D412): at the left its name, its stop button and its stars; at the right Undo and Clear (D417, `questions-3.html?q=6` way A).

Chunk 11: Samples, with the levelling gain's engine change.
- The Sample and Grain cards choose through the same browser, on its Samples tab (D235, D390), for that slot; the instruments of the library and the user's own files.
- Opened from a card, all three tabs stay in the head (D417, `questions-3.html?q=5` way B, over Samples alone; "let's try it like that first", to revisit once tried).
- Opened from a card it keeps the card's head and foot on every tab: "For A · G1 Sample" after the tabs, no Into, and the foot's Undo back to the sample, "Undo: back to Steinway Grand, Grand" (D427, `questions-7.html?q=5` way A, over the head and foot of the browser opened from the sound's name).
- As the browser page draws Samples: "Search samples" after the head's words, then Close; the filter columns Source (Instruments, Your files, Recent) and Family ("All families", then the families); the table Name, Style, Family, Rating.
- The play button plays the sample once at C3 (D415).
- The browser opened from the sound's name, a click on Samples: the sample goes into the layer's first Sample or Grain card and the browser becomes that card's ("For A · G1 Sample"); a layer with neither gets a Sample source in its first empty slot (D442, `questions-10.html?q=4` way A). What is clicked decides what it replaces.
- A user's file is levelled when a slot takes it (D235, D425): its loudness measured on the form the slot plays, the gain stored in the slot's `gainDb` and played with, on by default; the audio file is never changed.
  - Playing it needs the engine to read the gain: a small engine change, no format change, committed in the submodule first; CoolSynth 303 and 808 then build against it in their own sessions.

## Lines that must coincide (D406)

Alignment to shared lines outranks a drawing's own pixels. Each line below gets a measured check in "Panel: alignment" (`tests/PanelAlignmentTests.cpp`), from the laid-out parts.
- The glass: its contents' left and right margins equal; the layer letters on their row's trace middle; on a row, every tag on one line, every name on one baseline, every + and arrow on the trace's middle line; "Out" on the tags' line; the shared ground the same distance before its first source and after its last; the meter's scale ending as far from the right edge as the letters start from the left; an empty layer B's letter on the same line as A's.
- The Play face's body: the sound list, the Arp box and the Chord plate share their top and their bottom line folded; the Arp's and the Chord's heads share one middle; their knob names on one line and their values on one line; the second line's names and values on one line; the last plate ends on the panel's right line 1263. The page's widths (470, 551, 210) are measured, not copied; if they do not end on 1263, the line wins and the report says the widths used.
- The top bar's Arp cap on the bar's middle and on whole pixels, 8 from its neighbours as the bar's gaps are; "(edited)" on the name's baseline in its well; Revert on the bar's middle, 8 after "›", its top and bottom on the other caps' lines.
- The browser: the head's caps, well and words on one middle; the filter columns' heads on one line and their rows on the table's row lines; in a row the lens, play button, name, kind, room, made with and stars on one middle; the column heads on their columns' left lines; the foot's parts on one middle; the foot's hint line's words on the foot's left line, on its own middle; everything on whole pixels.
  - The dialog's left and right: the page sets them 16 in from the window's edges; the glass runs from 17 to 1263 (D414). Measure; where they miss the panel's lines, the line wins and the report says so.
- The small boxes: the Rename box's well and caps on one middle, "Name already in use" on the well's left line; the Delete box's name and caps on one middle, and the Replace step's the same; the Save sound box's labels on their controls' left line.
- The menu on a row: its rows as `Menu.cpp` lays them.

## The words

The builders' word list for this package's new parts is `docs/design/interface-packages/WP11-hint-words-packages-9-10.md`, approved with the first candidate of each pair (D429): the top bar, the glass, a card's lamp, the Arp and Chord box, the browser, the small boxes and Save sound, the notices. A single line that reads wrong in the app is corrected on its own.
- Its grammar, terms and the lines already built stay those of `WP11-hint-words.md` (D393, D400, D401, D403): the list's `Search sounds · Ctrl+F`, `Show by room · click`, a room's row `Main Stage · click: open`, `Back · click`, `Clear layer A · click`, `Undo: back to Supersaw (edited) · click`, the notices `Loading Grand Piano…`, `Supersaw uses both layers: A and B replaced.`, `Could not save "<name>" to <folder>.`
- With D429: a lamp reads on and off, `A · G1 VA: on · click: off`, never "bypass"; the sound's name `Sound: Supersaw (edited) · click: browser`; the closed lid's sound row `Supersaw · click: load · right-click: menu`, replacing the built `Supersaw · click: load`; the D390 notice `Glass Bell's macros stay at default: Reese uses macros 5 to 8.`; Delete's failure `Could not move "<name>" to the Recycle Bin.` (the Trash on the Mac).
- The browser's lines show in its foot (chunk 8, D430); the row menu's lines in the new list do not apply, since menus keep the hint line empty (D429).
- Save sound's built `"<name>" already exists. Replace?` goes; the Rename box's words take its place (chunk 8, D429). The label is "Sound name" (D425); the hint line for the well is `Sound name: Big Room Stab`.

Printed on the approved drawings, kept as printed.
- The top bar: `Supersaw (edited)`, `Reese + Glass Bell (edited)`, Revert (D430).
- The box: Arp, On, Off, Latch, sets both layers, Arp · layer A, Chord · layer A (D429), 10 more, Less, New Patterns, Rate, Pattern, Octaves, Gate, Swing, Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation, Chord, Strum, Learn, Learned.
- The browser: Sounds, My sounds, Samples, Search by name, Into, A, B, Close, Room, Kind, Made with, Name, Rating, All rooms, All kinds, Anything, the rooms and kinds by their names.
  - My sounds empty: No saved sounds yet, Save sounds with Prefs › Save sound…, Show folder.
  - Samples and the browser from a card: For A · G1 Sample, Search samples, Source, Instruments, Your files, Recent, Family, All families, Style, Undo: back to Steinway Grand, Grand.
- The row menu: Load into layer A, Load into layer B, Rename…, Delete…, Show in folder, Back (not in the browser's).
- The small boxes: Rename, Cancel, Delete, Name already in use, `Replace "<name>"?`, Replace (D427).
- Save sound: Save sound, Sound name, Kind, No kind (D427), Save, Cancel.
- The glass: A, B, Out, the blocks' names and short names.

Added to the list since.
- Revert's hint line, `Revert: back to Supersaw as loaded · click` (D442, the lead's call).

## Names for the MCP and the tests

- The glass: `glass.A.G1`, `glass.A.amp`, `glass.A.I1`, `glass.master.F1` and so on for each block shown; `read_screen` says each block's name as shown (full, short or tag), and which slots are off and left out.
- A lamp: `card.<layer>.<slot>.lamp`.
- The top bar's Revert: `play.revert`.
- The box: `play.arp` for the top bar's cap, `arp.on`, `arp.latch`, `arp.more`, `arp.newPatterns`, `arp.<setting>` for each knob, `chord.type`, `chord.strum`, `chord.learn`.
- The browser: `browser`, `browser.close`, `browser.tab.sounds`, `browser.tab.mine`, `browser.tab.samples`, `browser.search`, `browser.intoA`, `browser.intoB`, `browser.room.<name>`, `browser.kind.<name>`, `browser.madeWith.<name>`, `browser.row.N` with `.play` and `.star.K`, `browser.foot.stop`, `browser.foot.star.K`, `browser.undo`, `browser.clear`, `browser.hint` for the foot's hint line.
- The row menu: `list.row.N.menu` and its rows by their words, as the other menus are named; the small boxes, the Replace step and Save sound's Kind menu by their words the same way.
- `read_screen` says the browser's tab, filters, rows shown, the row playing and the loaded sound, and the top bar's name with "(edited)" and Revert when it is, and the browser's hint line.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin, each read and compared with its page before reporting:
  - The glass for the live picture page's drawing's sound, its middle case and its fullest case, with traces from a made-up record; with an empty layer B and with a slot off, against `questions-3.html?q=2` and `?q=3`; quiet and loud blocks each filling its patch, against `questions-7.html?q=1` way A.
  - A card with its lamp off, whole, narrow and very narrow.
  - The Arp box folded, open, on a layer's own arp with "On" lit, and Learn listening.
  - The browser over the dimmed closed window on Sounds with a preview playing and the pointer on a row, its line in the foot and 13 rows in view, against `questions-3.html?q=1` way B, `questions-5.html` way C and `questions-8.html?q=1` way B; on My sounds with the row menu open; on My sounds empty; opened from a Sample card on Sounds and on Samples, against `questions-7.html?q=5` way A.
  - The Rename box, with "Name already in use" and its Replace step, against `questions-3.html?q=7` and `questions-7.html?q=3`; the Delete box, against `questions-3.html?q=8`; both from the closed lid's list, against `questions-7.html?q=2` way B; Save sound with its Kind menu and with "No kind", against `questions-3.html?q=9` and `questions-7.html?q=4` way A.
  - The sound list's row menu, against `questions-7.html?q=6` way A; the top bar with "Supersaw (edited)" and "Reese + Glass Bell (edited)", against `questions-4.html?q=1` way B and `questions-7.html?q=7` way B; with Revert after "Supersaw (edited)" and "Minimoog Trilogy Lead (edited)", against `questions-8.html?q=2` way B.
- Tests: the glass's block width, names, short names and tags for every type at the fullest case; no name outside its block; the shared ground only with two sources or more; an off slot left out; an empty layer B's line; a click on a block opens its card; every trace at its own peak; the cursor loads and plays nothing; D390's macros on a load into B, with layer A reading 5 to 8 and not; the row menu's rows and which are dim, a two-layer sound's two loads dim; Rename, a name in use and its Replace step; Delete to the Recycle Bin, and the file kept when the move fails; Esc, Enter and a click beside each box and the browser; the box's knobs bound to the sound's arp and, with Own arp on, the layer's, and the top bar's cap switching the same arp; "On" and "Off"; Learn's states; the envelope's mark at the middle of the sustain; a click and the arrow keys load in the browser, Enter and a double-click also close it; the ratings file written to and read back from `Documents\CoolSynth\ratings.json`, a renamed sound keeping its stars, a click on a sound's own star clearing it; a preview giving the sound in work back on leaving the row and on closing; a phrase's notes and times for each kind, the host's tempo and 120, Keys for a sound with no kind; a sample's play at C3; a Sample card's choice landing in its slot; a user file levelled and the file untouched; Save sound storing the kind it starts on, and "No kind"; "(edited)" set by a knob and a macro and not by a fader, the Boost or a note, set by a file's choice, cleared by a load, a save, Reset and an undo to the loaded state, kept after a load into one layer; Revert shown only while edited, a click loading the sound as loaded and the list's Undo taking it back; the browser's foot line following the pointer, 13 rows in view; Ctrl+F reaching the browser's search; Save sound over a name in use going through the Replace step, the old file in the Recycle Bin; the Arp box's knobs taking MIDI learn; every new name inside its section; "Panel: alignment" with the new lines.
- The frame times: the glass with the fullest sound playing, every trace moving, against the 3 ms a live pass; the browser opening; a preview started while a sound plays.
- The whole suite once at the end, both programs; then the click detector on every preset (`COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"`), since this is a big feature.

## Not decided

Only gaps the decisions and drawings leave; the lead settles each or asks the user, one question at a time with a view of its options (D414).

- Answered in D442 and moved into their chunks: the glass's words after a filter's name (chunk 2), Revert after a load into one layer and its hint line (chunk 6), Save sound's Kind menu and a pick on Sounds or My sounds from a Sample card (chunk 8), a choice on Samples from the sound's name (chunk 11), and the rows' hint lines of those two paths (chunk 8).
- D390's macros on a load into B: found by the builder (2026-12-05) to need no engine change: `PartSettings` holds each part's eight macros, and the app fills both parts alike today.
- The room "Atelier" and its 62 sounds are in the factory bank since 2026-12-04, second after Workshop (D428). Blocks no chunk: the browser lists the rooms the bank has.
- D421's edge on Preferences, the controller card and the menus already built: built with them (`kit::drawFloatingBox` in `Prefs.cpp`, `Controller.cpp`, `Menu.cpp`), as WP11's paper found. Blocks nothing here.

## Not in this package

- Dragging a source onto a knob (WP09), and the live dots for a slot's level, pan and pitch and the Amp's level and pan (WP09 draws them with its moving arc and dot).
- Sorting by a column's head, favourites, recents beyond what the Samples view draws, CLAP preset discovery, My Sounds in the DAW's program list (TODO 24).
- Copy, Paste, Swap with and the knob's menu of TODO 29 beyond the list row's.
- Managing the kinds (TODO 44, D427); the way back to the sound as loaded is Revert, in chunk 6 (D430).
- D426's five fixes in factory sounds and its new references; CoolSynth 303 and 808's rebuilds (their own sessions, D423).
- D423's leftovers with no owner named: the delay the plugin reports to a host, one sample off at 44.1 kHz and at 96 kHz; `LatencyTests`' own rule for Grain; the kit's frame timing test failing in full runs (`REVISIT.md`).
- The controllers' pages for the new box (WP11), screen readers (WP12), the papers and the release (WP13).

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per change, and only the tests the change touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at the end, both programs.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()` first (the engine's has its own); never a loop that waits and kills; no app, no host, no screen control.
- `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- After a change to a processor header, rebuild every plugin target before believing a hosted test's crash: a stale object in the shared build folder is the first suspect; run "Hosted VST3" after.
- An engine change is committed and pushed in the submodule first (its `main`), then the pointer here.
- Sections are opaque with one kept image, controls paint only what moves; rows and cards are pooled and never deleted inside their own click.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- Commit on `main` by path with a message file after each checked chunk; no heredocs; no branches. `git pull --rebase` before each push: a Linux session pushes to the same `main`.
- `TODO.md` item 42 before and after each chunk; `docs/architecture.md` and the engine map with any engine change; the README in proportion.
- The report: what was built with paths and commits; the numbers measured; what could not be checked; the questions for the user, each with what it blocks.
