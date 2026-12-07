# WP15, the editing review

A review of how a player edits a sound in 0.9.0: the lid, the rack, the knobs, modulation, the menus and undo.
It changes nothing in the app and runs no test; each fault names the headless test that would prove it, in the way of `tests/LoadingReviewTests.cpp`.
Loading is WP14's and is not repeated here; where an editing fault shares a cause with a loading one, it says so.
Read from the code at 433c86b, with the builder's WP14 work in the tree as it stood on 2026-12-06.

Grades:
- Grade 1: loses or corrupts the player's work, or shows something untrue.
- Grade 2: confuses, but the player can get back.
- Grade 3: polish.

## The faults that lose work or show something untrue

### E1, bug, grade 1: Reset puts most card knobs at the bottom of their range

What the player meets:
- A double-click on Cutoff of a Ladder in B·P1 sends it to the lowest cutoff, not to Ladder's start.
- The same on a delay's Mix, a reverb's Size, a VA's Level in B·G1 or any effect: the value drops to 0.
- On A·G1 or A·P1 holding another type than VA or Ladder, it lands on VA's or Ladder's start, read in the new type's units.
- The menu's Reset, the knob's box RESET, the Delete key on a focused knob and a compact bar's double-click do the same.

Why: the paper says a double-click "puts it back to its start", and it is the gesture a player uses to repair a mistake.
- The slot's settings are generic parameters whose start depends on the slot's type.
- `InterfaceModel::resetToDefault` (`InterfaceModel.cpp` 1553) takes `getDefaultValue()`, which is the start for the type the slot had when the plugin was built: Off for every slot but A·G1 (VA) and A·P1 (Ladder) (`PartParameters.cpp` 576–583, `SlotParameters.cpp` 196–204).
- `currentTypeDefault()` exists and is used by Change type and the slot menu's Reset, not by the knob.
- Callers: `Knob::reset` (`Knob.cpp` 430), `Rack.cpp` 603, 702, 2947, `PanelEditor.cpp` 540.
- A host that resets a parameter to its default gets the same wrong value.

Why the tests missed it: `PanelModelTests.cpp` 496 checks the reset against `getDefaultValue()`, the code against itself, on A·P1, the one slot where it is right.

Test: `setSlotType` B·P1 to Ladder, move Cutoff, `resetToDefault`, expect `currentTypeDefault()`; the same for an insert's Mix and for A·P1 set to SVF.

Fix: reset a generic setting to `currentTypeDefault()`, and let `GenericSlotParameter` answer `getDefaultValue()` with it for hosts.
- Not taken: leaving the host's default as built; a DAW's reset would still silence a filter.

### E2, bug, grade 1: a Kick plays another model than its knob says

What the player meets:
- Succession 808 loads, its Model knob reads 808, and the code says the 909 circuit plays.
- A Kick pasted over a VA or a Sample, swapped with one, or brought back by Ctrl+Z can do the same.

Why:
- The Kick's first setting snaps to 808 or Modern while the type is Kick (`SlotParameters.cpp` 209–216), and JUCE snaps on reading as well as on writing (`RangedAudioParameter::convertTo0to1`, `AudioParameterFloat::getValue`).
- The engine reads the raw value (`bindSlotPointers`, `readSlotTargets`, `SlotParameters.cpp` 372–401) and picks the model by rounding it over 0 to 2 (`KickGenerator.h` 143).
- So when a slot turns Kick and its first setting is not written again, the panel reads 0 (808) while the engine keeps the old raw value: 0.25 to 0.75 is the 909.
- Every writer that skips "when the value is already there" hides the old raw value:
  - `FactoryPresets.cpp` `set()` 106–113: the reset loop leaves A·G1's first setting at VA's Shape default, 2/3; the Kick's start, 0, then reads as "already there" and is skipped. That is Succession 808 on every load.
  - `SlotClipboard.cpp` `setPlain` 41–45, used by Paste, Swap with and Paste into layer.
  - `restoreSnapshot` (`SynthAudioProcessor.cpp`), and the snapshot itself stores the snapped value, so undo cannot repair it.
  - The F9 fix in the working tree: `copyLayerValues` and the keep-A loop of `swapLayers` now write in parameter order (type first), and still skip on `getValue() !=`, so after the type turns Kick the old raw value stays hidden. The F9 tests compare text, which reads the snapped value, and will pass.
- The same snap also bites state restores that write a slot's first setting while its type is still the Kick (`replaceState` walks the state's children in id order): ending a preview, the Undo row, a saved sound, a host reloading a project. That is WP14's F9 by another path; the F9 fix must cover it too.

Test: `setCurrentProgram(Succession 808)`, then expect `getRawParameterValue("pA.g1.p1")` equal to the parameter's `getValue()`, both 0. Then the same after `clip::paste` of a Kick over a VA with Shape at Saw, after `clip::swap`, after `undo()`, and after `copyLayer` and `swapLayers` with the F9 fix.

Fix: when a type parameter becomes Kick, write its first setting once, unconditionally; and compare raw values, not snapped ones, wherever a writer skips.
- Not taken: compare by text in the tests only; the bug is in what the engine hears.

### E3, bug, grade 1: a modulation stays on the slot's place, not on the setting

What the player meets:
- LFO 1 moves A·P1 Ladder's Cutoff. The player picks Comb for P1, or pastes a Comb copied without modulation. LFO 1 now moves the Comb's first setting, with no word.
- After Clear the rows stay asleep; whatever type is picked next wakes them on its own settings of the same number.
- The engine's fixed connections do the same: Env 2 and Velocity always move "P1's first value" (`ModRoutings.cpp` 296–324); change P1 to Drive and the filter envelope sweeps the drive.

Why: a matrix row's destination is a number, "P1 Param 1" (`PartParameters.cpp` 421–450), and its name is read again from the type now (`ModRoutings::genericTarget` 72–84).
- `InterfaceModel::applyType` (1507–1524) and `clip::apply` (`SlotClipboard.cpp` 234–258) set the type and the settings, and leave the rows.
- A row is marked stale only when the new type has no such setting, or it cannot be moved.
- No paper asked for re-aiming; WP14's F1 was "a thing known by name alone", this is a thing known by number alone.

Test: `ModRoutings::add(0, LFO1, "pA.p1.p1", 0.5)`, `setSlotType` P1 to Comb, expect the row gone or kept on Ladder's Cutoff only (stale), not on the Comb's setting; the same after `clip::paste` of a Comb without modulation.

Fix: on Change type, Paste without modulation and Clear, remove the rows that end in the slot, in the same undo step, and say how many in the notice ("2 modulations removed"); the fixed Env 2 and Velocity follow the first filter only while it is a filter (Ladder, SVF, Formant, Comb).
- Not taken: keep rows where the new type has a setting of the same name (Bitwig's "Replace with" keeps compatible parameters); fairer, but a name match across types is the F1 hazard again, and it can follow later.

### E4, bug, grade 1: Change type keeps the slot's own file out of sight

What the player meets:
- A Sample card plays the player's file. They change the type to Wavetable: the card names a factory table, and the engine plays the file as a wavetable, or nothing for a file longer than 256 frames.
- Changed to VA, the file stays attached unseen; changed back to Sample or Grain, it comes back.

Why: `applyType` never calls `setUserFile`; `refreshUserSounds` hands the file to the slot whatever its type (`SynthAudioProcessor.cpp` 3394), and the Wavetable plays a user table when the slot has a file (`WavetableGenerator.h` 108–118, `UserLibrary.h` 24–29).
- The card shows the file's name only on a Sample or Grain card (`Rack.cpp` 1086–1092).
- Paste, Reset and Clear do set or clear the file; Change type alone does not.

Test: A·G1 Sample with a user file, `setSlotType` to Wavetable; expect `getUserFile(0, 1)` empty, or the card's first knob naming the file. Render a note: today a long file is silent.

Fix: Change type clears the slot's own file, except between Sample and Grain, which both play files; undo brings it back.
- Not taken: show the file on the Wavetable card and keep it; a file chosen for a sampler is rarely a wavetable.

### E5, bug, grade 1: Swap with and Copy with modulation move modulation by number, and lose some

What the player meets:
- A·G1 swapped with B·G1: "LFO 1 → G1 Pitch" lands in B's matrix and is now driven by B's LFO 1, with B's rate and shape.
- A row on a macro lands in a layer that holds its own macros (D390) and stays frozen at the held value; the macro knob no longer moves it.
- A master effect swapped with an insert puts both layers' routes into one layer; a B route equal to an A one is taken as "already there" and dropped, and the notice's "N modulations left out" does not count it.
- Swap A·P1 Ladder with A·P2 Comb: the fixed filter envelope stays on P1 (see E3), the Ladder in P2 loses its sweep.
- G2's Combine and Amount ("FM from G1") travel with the slot; in G1 they mean nothing and G2 gets G1's Off.

Why: `clip::place` (`SlotClipboard.cpp` 154–179) writes a row's source and "scaled by" as indexes into the target layer; `layersReaching` (112–117) and the match in `place` (162–166).
- Combine and Amount belong to the link between slots, but `apply` copies every parameter under the slot's prefix.

Test: put matching "LFO 1 → F2 Param 3" routes in both layers, `clip::swap(F2, A·I3)`, count the rows and check `said`. Swap A·G1 and B·G1 with an LFO 1 row and expect a notice or B's row on A's LFO 1 values. Set G2's Combine to FM, swap G1 and G2, expect G2 still FM.

Fix: a row that crosses layers keeps its source only for the sound-wide sources (macros, global LFOs, playing sources); a voice LFO or envelope row is left out and counted in the notice; master swaps keep each layer's rows in their layer; Combine and Amount stay with the place.
- Not taken: copy the source LFO's settings across with the row; a hidden edit of the other layer's LFO.

### E6, bug, grade 1: Copy to layer, Double, Octave and Paste into layer leave macro names that move nothing

What the player meets:
- Moog Bass in A and Glass Bell in B, so knobs 5 to 8 carry Glass Bell's names. Copy A to B: knobs 5 to 8 keep those names and move nothing; knobs 1 to 4 now move both layers.
- Paste into a layer that held its own macros: the pasted rows read the held values and the knobs do not move them.

Why: `copyLayer`, `doubleLayer`, `octaveLayer` (`SynthAudioProcessor.cpp` 2056–2242) copy the rows and the held macros but never touch `soundMacroNames`; `clip::pasteLayer` carries no names and leaves `heldMacros` of the target (`SlotClipboard.cpp` 395–420, 470–512).
- `emptyLayer` does give names back (2278–2280), so the two disagree.

Test: Moog Bass into A, Glass Bell into B, `copyLayer(0, 1)`; expect `macroNames()[4..7]` empty or the copied rows on 5 to 8.

Fix: after any layer copy, a name is kept only while some row reads its knob, the same rule `emptyLayer` uses.
- Not taken: move the copy's rows to knobs 5 to 8 as a load into B does; it changes which knob a player turns for a sound they just copied.

### E7, bug, grade 1: the padlock shows on a setting the lock did not hold

What the player meets:
- Lock Cutoff on P1 Ladder, load a sound with a Comb in P1. The Comb's first knob shows the padlock, and it took the new sound's value.
- The lock is still there for the next Ladder.

Why: the lock is kept by id and by type (`keepLocked`, `SynthAudioProcessor.cpp` 2143–2151, right), but `isLocked` asks by id alone (2100–2103), and the knob draws the padlock from it (`Knob::readLocked`, `Knob.cpp` 240).

Test: lock `pA.p1.p1` on Ladder, load a sound whose P1 is another type; expect `isLocked` false for the knob in view, or the knob naming "locked on Ladder".

Fix: the padlock shows only while the slot holds the type it was locked on; the hint says "locked on Ladder" otherwise.
- Not taken: unlock on the type change; a player browsing sounds expects the lock back when a Ladder returns.

### E8, bug, grade 1: a controller's knob fills the undo history

What the player meets:
- One sweep of a MiniLab knob is dozens of undo steps, a full sweep of an absolute knob up to 127; the Master fader above its top makes two per message.
- Ctrl+Z walks the knob back a detent at a time, and a few sweeps push every earlier panel edit out of the 200 steps. Each message also clears Redo.
- On the panel, Volume's wheel and arrow keys make a step per notch, where every other knob joins them.

Why: the controller paths end in `InterfaceModel::setNormalised` (975), a gesture per call on the message thread, so `parameterGestureChanged` keeps a step each time; none uses the 300 ms join the wheel uses (`setAsJoinedStep`).
- Callers: `stepParameter` (982), `scaleNumber` through `moveKnobFromController`, `moveSettingFromController`, `turnSettingFromController`, `moveFader`, `moveMasterAlongTravel`.
- Volume: `Knob::mouseWheelMove` and `stepByKey` call `setFromOutside` for a knob with a travel (`Knob.cpp` 558, 590).

Test: `turnKnobFromDevice(1, 1, false)` 30 times, then expect one `undo()` back to the start; ten `stepByKey` on Volume, one undo.

Fix: a controller's moves of one setting join into one step while they come within 300 ms, as the wheel's do; Volume's travel joins the same way.
- Not taken: no undo for controller moves (Ableton's way for hardware); a player who sweeps a knob too far expects Ctrl+Z.

## The faults that confuse

### E9, design, grade 2: undo is blind

What the player meets:
- Ctrl+Z changes the sound and the panel says nothing; "Nothing to undo" is not shown either.
- With layer A in view, undoing a layer B edit, a routing or a master effect changes nothing in sight.
- The step names are terse even for the screen reader: "Cutoff", "Type P1", with no layer or slot.
- A change made without a step is thrown back by the next undo: Learn, a knob turned while it waits, the chord played, then Ctrl+Z on the knob: the learned chord is gone and Learn is on again (`applyPendingLearnedChord` runs without a step, `SynthAudioProcessor.cpp` 3213–3243).

Why: `PanelEditor::keyPressed` (363–381) only tells the announcer, which goes to UI Automation (`Announcer.cpp`), never the hint line. With no Undo and Redo buttons (TODO 53) this leaves a sighted player guessing; this review makes TODO 53 more urgent, not new.

Test: after a B edit with tab A in view, press Ctrl+Z through `PanelEditor::keyPressed`; expect the hint line's notice "Undo: B · P1 Ladder · Cutoff".

Fix: the hint line's notice names each undo and redo, its layer and slot ("Undo: B · P1 Ladder · Cutoff"); with the step in another layer, the notice says so ("in layer B"). Learned chords become their own step.
- Not taken: switch the tab to where the undo landed; it moves the panel under the player's eyes.

### E10, design, grade 2: four hidden "current layers" that can disagree

The notions:
- The tab in view (`ViewState::tab`): which cards the rack shows.
- The layer tab last in view (`lastLayerTab`, `InterfaceModel::loadLayer`): INTO, the Clear layer row, the Arp box's choice of arp (`ArpBox.cpp` 119), the Samples tab opened from the list, the mouse keys' bend range (`Board.cpp` 92), Modulate with and the rack under the Matrix tab (`Rack::layer`, 3298).
- The card pressed last (`InterfaceModel::currentPart`): the Always GLIDE (`PlayStrip.cpp` 843), a controller's eight knobs and the MiniLab's screen (`knobsCard`, 1682), the CLAP's suggested page.
- The control with the focus, else the one under the pointer: Ctrl+C and Ctrl+V (`PanelEditor.cpp` 352–362).

Where they disagree:
- Press a card on B, then open tab A: a controller's knobs still turn B's card, whose numbered outline is out of sight; GLIDE is B's (known).
- The Notes card's "7 more" on layer B, with Own arp off, edits the sound's arp, which plays both layers.
- The Matrix tab edits every layer while Modulate with and the modulator row still mean the layer tab last in view.

Fix: one layer in view: opening a tab moves the card pressed last and a controller's knobs to that layer's first filled card (or keeps the same slot code there); GLIDE follows the tab; the Notes card's arp knobs say "Sound's arp, both layers" in their hint and dim lettering while Own arp is off.
- Not taken: keep the card pressed last as the anchor and show it with an outline on the other tab; a second outline to learn.

### E11, design, grade 2: a switched-off slot looks as if it plays

What the player meets: the lamp is a 7 px dot; off, the card keeps its bright knobs, its values and its screen (`panel-lamp-off.png`, `panel-lamp-off-silver.png`). Turning those knobs changes nothing heard.
- On Graphite the unlit lamp is `#5a2a20` on a `#1b1c1f` plate, hard to tell from no lamp.
- `idleReason` (`InterfaceModel.cpp` 937) knows "layer empty", "solo", "arp off", not "slot off"; only a compact or very narrow card pales its name.

Fix: an off slot's knobs go idle (pale) with "slot off" in the hint, and its screen dims, as the glass already leaves it out.
- Not taken: hide the knobs of an off slot; the player wants to set them before switching on.

### E12, design, grade 2: a press near a modulated knob's rim moves the modulation, not the value

What the player meets: on a knob with a ring, a press anywhere in the ring's track, all round the knob and not only on the drawn arc, takes the ring: the drag changes the modulation amount.

Why: `Knob::ringAt` (`Knob.cpp` 93–127) tests the distance and the whole 270° track; `mouseDown` asks it first (468). On a card knob the body is 11 px in radius and the ring zone starts 16.3 px out, so the outer third of the knob's square belongs to the rings.

Test: a modulated knob, a press at 18 px from the middle on the side the ring does not cover, a drag up; expect the value to move.

Fix: a press takes a ring only on its drawn arc (from the value to its end, a few degrees of slack); elsewhere it turns the knob. Massive X keeps its modulation handles beside the knob for this reason.
- Not taken: Alt or Shift to grab a ring; one more chord to learn, and Shift is already "fine".

### E13, design, grade 2: removing a modulation is three levels down

What the player meets:
- The knob's right-click has no list of what moves it and no Remove (`PanelEditor::showKnobMenu`, 419–520): Modulate with › ticks a source, and picking it opens the box.
- The × is in the knob's box, opened by a click on the knob's name, or in the Matrix.
- A ring's double-click sets the amount to 0 and keeps the row: it holds one of the 24, stays in the Matrix at 0 %, and a new drop of that source opens the box at 0 % instead of adding +25 % (`ModRoutings::reach`, "already").

Every synth checked lists a knob's modulations on its right-click with a remove: Vital ("Disconnect from …"), Surge XT (a red X per routing), Phase Plant (an x per row), Bitwig (Modulation Routings with an x), Massive X (Delete), Serum 2 (remove one or all).

Fix: the knob's menu lists its modulations, each with its amount and Remove, and "Remove all modulation"; a ring's double-click removes the row (Surge and Phase Plant's double-click), Shift with a double-click sets it to 0.
- Not taken: keep the double-click at 0 and add only the menu; the 0 % rows still pile up.

### E14, design, grade 2: "what moves what" needs the Matrix

What the player meets:
- A click on a source chip shows its settings and "3 destinations in layer A" (`ModulatorRow::refresh`, `Sources.cpp` 1235–1259); the knobs it moves do not light.
- A knob shows two rings, and "+N" for more.
- The ring colours sit close: macro 1 `#6db7ff`, macro 3 `#7fd3e8`, macro 8 `#7ef0b4`, macro 2 `#9fd06a` and the LFOs' `#5cc4b8` on Graphite; in `panel-matrix-list.png` Warmth and Tail read as one blue.
- "Find out why a knob has a ring": the ring's hint names it on hover; the knob's box lists it, but the box opens only from the knob's name.

Surge XT lights the sliders the selected source moves and the sources of a hovered slider; Bitwig colours every destination in routing mode; Vital shows the selected source's amount knob on each target; Pigments lights a hovered source's targets.

Fix: hovering or choosing a chip, or hovering a macro's name, outlines every knob it moves in its colour, as the drag already lights the knobs that could take it; the modulator row names the targets, as its text already holds them.
- Not taken: more ring colours; eight macros and the sources will not all be told apart by colour on a 2.6 px ring.

### E15, design, grade 2: folds hide state and swap rows

What the player meets:
- "N more" settings have no sign on the folded card when one is modulated or moved from the type's start; to find a setting seen a minute ago the player must remember which card held it.
- With the modulator row folded, a click on a chip replaces the effects row with the source's settings (`Rack::chooseSource`, 3482–3499; D397); the effects are gone until the same chip is clicked again.
- The upright row labels (SOURCES, FILTERS) fold their rows on a click; nothing says they are buttons.

Fix: a folded card's "N more" carries a dot in a ring colour when a hidden setting is modulated, and the hint lists the hidden settings that differ from the start; a chip click with the modulator row folded unfolds the row instead of taking the effects' place.
- Not taken: settings search; worth it later, more work than the fault.

### E16, design, grade 2: macros cannot be named, and a Free one cannot be turned

What the player meets: a macro is named only by a loaded sound; dragging Macro 5 onto a knob leaves it "Macro 5", with no way to rename it. A Free macro's knob is bound to nothing (`PlayStrip.cpp` 832–840) and turns only after it is assigned.
- Massive X renames on a double-click on the label, Surge XT and Phase Plant from the label's menu or a click.

Fix: Rename… in the macro's menu, kept with the sound; a Free knob turns like any other.
- Not taken: name by the first target ("Cutoff"); wrong as soon as a second target joins.

## Polish

Fourteen, one line each:
- A double-click on a knob's number types, a double-click 11 px higher resets: two meanings in one control.
- A typed value that does not parse does nothing and says nothing (`GenericSlotParameter::getValueForText`, 268–277).
- A locked knob shows its padlock in place of its value; the value is read only on hover.
- Normalize stays lit and not idle on a built-in instrument, where it does nothing; the levelling gain is never shown (D446, the user's pick).
- The knob box's RESET resets the setting, not the modulations listed above it.
- The tab menu's Copy to, Swap, Double and Octave give no notice, so with the other layer out of sight nothing seems to happen; "Double" also sets Detune 14 ct, Spread 50 % and both levels -3 dB, which its name does not say.
- BALANCE, DETUNE and SPREAD look like amber readouts, have no right-click menu (no Lock, no learn) and take a fixed step per wheel event.
- A drop adds +25 % of the whole range, which clips near the top (Vital starts from the room left to the top).
- Effect cards shrink by themselves as the row fills, so a card moves under the pointer.
- Knob names are 9 px, values 10 px at the design size; lid open is about 1080 high, so on a 1080p screen the window scales them down.
- Ctrl+Z, Ctrl+V or a load during a held drag split it into a step per move, or into none; Ctrl+Tab mid-drag onto an empty place can leave a gesture open (suspected, `Knob::mouseUp` 524).
- Amount drags open a host gesture inside another on the same parameter (`Matrix`, `Rack.cpp` 2736, 2831, 3622).
- A second file chosen while the first is measured, then Ctrl+Z: the first file returns without its levelling (`levelUserFile` 498, `restoreUserFiles`).
- The Sample's instrument is kept as a fraction of a list that can grow (`SampleGenerator.h` 117); a new instrument shifts every saved project's choice.

## What works and should stay

- Snapshot undo covers type changes, routings, a slot's own file, macro names and held macros in one step; almost every panel gesture is exactly one step.
- One grammar for every knob: drag, Shift, wheel, typing, the same menu.
- Change type writes the type first and its own starts, unconditionally (`applyType`).
- Locks are kept by setting and type, so a lock never writes a Ladder's cutoff into a Comb (`keepLocked`).
- Paste refuses the wrong kind with words; Swap carries held macros; the modulator rows copy field by field.
- A drag lights only the knobs that can take the source, and the hint says why not (slots full, a voice source on an effect).
- Modulate with › ticks what is there and dims with the reason when the 24 are full.
- The knob's box with SHOW IN THE MATRIX, and the Matrix naming each target by tag, type and setting.
- Idle knobs pale with their reason; the glass leaves out what does not play.

## How other synths do it

Knobs: double-click resets in Vital, Surge XT, Phase Plant, Massive X and Bitwig; Serum 2 types on a double-click and resets with Ctrl-click; all reset to the module's own default.
Removing modulation: from the knob's right-click in Vital, Surge XT, Phase Plant, Bitwig, Massive X and Serum 2.
What moves what: Surge XT, Bitwig, Vital and Pigments light a source's targets; Pigments' users still ask to see a knob's sources without the matrix.
Type change: Surge clears a module's modulation when its oscillator or effect type changes, and undo brings it back; Bitwig's "Replace with" keeps compatible parameters and their cords; Serum 2's Init Module removes the module's modulators.
Copy and swap: Serum 2 has Copy and Copy (w/mods), and a drag swaps two modules with their modulation; Surge XT has Copy with modulation and Paste with Modulation as an undo step; Pigments copies an engine with or without modulation.
Macros: Massive X, Surge XT and Phase Plant rename on the label.
Undo: Serum 2, Phase Plant, Vital and Surge XT have buttons; Pigments has a History list naming each step.
Lock: Serum 2 locks a parameter or a module from the right-click; Omnisphere locks whole sections; Init clears Serum 2's locks.
A player's sample: Phase Plant normalises by hand in its sample editor; none checked tells the player a level was changed.

Sources:
- xferrecords.com/web-manual/serum-2/using-knobs-and-sliders, /copying-a-module, /locking-a-module, /undo-and-redo, /initializing-a-module.
- github.com/mtytel/vital, `src/interface/editor_components/synth_slider.cpp` and `editor_sections/modulation_manager.cpp`; forum.vital.audio.
- surge-synthesizer.github.io/manual-xt, /changelog, /old-changelogs.
- kilohearts.com/docs/basic_usage, /modulation, /host_plugins, /samples.
- docs.native-instruments.com/online-guides/massive-x-manual/en/control-elements, /modulation, /macros.
- bitwig.com/userguide/latest/user_interfacing, /the_unified_modulation_system, /welcome_to_the_grid.
- support.spectrasonics.net, Omnisphere's Sound Lock and Utility Menu pages.
- splice.com/blog/arturia-pigments-feature-guide; soundonsound.com's Pigments 6 review; musicradar.com's Pigments 4 guide; forum.arturia.com.
- kvraudio.com forum threads for Hive, Diva and Serum 2's rings, which are users' reports, not makers' words.
- Not read: the Pigments 6 and u-he PDF manuals, Serum 2's What's New PDF.

## Bundles, worst first

Bundle 1, the sound and the panel agree: E1, E2, E4, E7.
- E1 and E2 share the generic parameter: reset to `currentTypeDefault`, write a Kick's first setting on the type change, compare raw values. E2 goes with WP14's F9 fix now in the tree.

Bundle 2, modulation follows the setting: E3, E5, E6, and E13's 0 % rows.

Bundle 3, undo: E8, E9, the learned chord, Volume's join.

Bundle 4, seeing it: E10, E11, E12, E14, E15, E16.

## What could not be judged without a person or the running app

- How Succession 808 sounds today against an 808 render: the code says 909; a render of both would settle it.
- Whether the user's Wavetable with their file is silent or plays it: it depends on the file's length.
- Whether the ring colours are told apart on the user's screen, and how the 9 px lettering reads at the scale the window gets there.
- Whether a host records the nested gestures or the undo write-backs as automation.
- Whether Ctrl+Tab reaches the panel during a drag in the hosts the user plays.
- Whether the user expects Reset to the type's start or to the sound's own value (Serum 2 and Vital: the default; some hosts: the preset's value).
- Narrator, not tried (known).

## Found out, by the builder

Bundle 1 (E1, E4, E7, E8; E2 went with 0.9.1):
- E1: `GenericSlotParameter::getDefaultValue` is now the current type's start, so the panel's Reset and a host's reset agree. JUCE's VST3 wrapper reads the default again with the name (`updateParameterInfo`, `juce_audio_plugin_client_VST3.cpp` 957), and a type change already renames the setting, so a host that reads titles again on `kParamTitlesChanged` gets the new start too.
  - The type parameter comes before p1 to p12 in `getParameters()`, so a reset of every setting in that order puts the type first and each setting at its new type's start.
- E4: Change type lets a source's file go except between Sample and Grain; the notice says "A · G1 Wavetable: your file let go", the MCP's `set_slot_type` answers the same words, and Undo brings the file back.
- E7: `isLocked` asks by setting and type, as `keepLocked` did; `lockedOnType` names the type it waits for. The knob's hint says "locked on Ladder" and read_screen and the browser name it "Cutoff (Ladder)".
  - My call: a lock made on the Comb replaces the one waiting for the Ladder, one lock a setting. Not taken: a lock per type of the same setting; two padlocks to explain for one knob, and Serum 2's lock (xferrecords.com/web-manual/serum-2/locking-a-module) is one per parameter.
- E8: every controller path (`stepParameter`, `scaleNumber`, the faders and the Master's boost) and Volume's wheel and keys join into one step while the moves come within 300 ms, through `runAsJoinedStep`, the wheel's own join.

Bundle 2 (E3, E5, E6):
- E3: Change type, Paste of another type and Clear take away the routings that end in the slot in the same undo step, and the notice counts them ("1 modulation removed"); P1 changed to a type that is no filter sets the fixed Env 2 and Velocity to P1 to 0 and says so. My call: zero the two amounts rather than gate them in the engine, so no factory sound renders differently.
- E5: a routing crosses layers only with a source that means the same there (the playing sources, and a macro the other layer follows); an LFO, envelope, step sequencer or chaos row is left out and counted. A master effect's routes stay in their own layer, and a route equal to one there but for its amount is counted, not dropped unsaid. G2's and G3's Combine and Amount stay with the place in a swap.
  - My call: a layer's Global LFOs and Global Env count as the layer's own, though the paper's fix names global LFOs sound-wide; each layer has its own (`pA.glfo1`, `pB.glfo1`), with its own rate and shape.
- E6: after Copy to, Double, Octave and Paste into layer, a macro name stays only while a routing reads its knob, as emptyLayer gives names back; a pasted layer holds no macros.

Bundle 3 (E9, TODO 53 and three polish points):
- E9: a gesture's step is named by `stepNameOf`, "B · P1 Ladder · Cutoff", "Master · F1 Delay · Time", "A · Env 1 Attack"; Ctrl+Z, Ctrl+Y and the buttons put "Undo: <step>" on the hint line, which the announcer says, with "(in layer B)" when the step's layer is not the tab in view (`Board::undoStep`). A learned chord is a step of its own, "Chord · Learned".
  - My call: the layer read from the step's name, not kept beside the snapshot; the layer-wide edits already name it ("Paste into layer B", "Clear B · G1 VA").
- TODO 53: Undo and Redo are two square caps with curved arrows before Panic, 22 wide on the bar's line and height, the bar's 8 between each two; dim at 40 % with nothing to do, each naming its step on hover; map names `undo` and `redo`.
  - My call: arrows at the right, as Serum 2 has its pair "in the Serum header, near the top right" (xferrecords.com/web-manual/serum-2/undo-and-redo) and Surge XT draws curved arrows (surge-synthesizer.github.io/manual-xt). Not taken: the words UNDO and REDO (126 px off the room line), or beside the sound's name (Revert comes and goes there).
- Held drag: while a gesture is open, `undo` and `redo` refuse and the panel refuses Ctrl+Z, Ctrl+Y, Ctrl+V and the list's loading keys with "Let go of the mouse first"; a load the host makes mid-drag closes the step so far and the drag's rest is a step of its own (`closeOpenStep`, `reopenHeldStep`). A knob ends the gestures it opened, not its binding's: Ctrl+Tab mid-drag had left one open, which then held every later undo step open (seen in the test). A knob rebound mid-press lets go and ignores the rest of the press.
  - My call: refuse rather than close and undo: the drag stays one step. Not taken: Ctrl+Z ends the drag and undoes it; the knob under the mouse would then move from a value no longer there. No synth manual found says what Ctrl+Z does mid-drag.
- Amount drags: `ModRoutings::setAmount` opens no gesture inside one already open on the amount (`gestureOpenOn`), so a ring, a box bar or the Matrix's bar is one host gesture; the Matrix's grid knobs were one already. The ring and the Matrix bar end the amount they opened.
- Levelling: an undo or redo that gives back a file without a gain measures it again (`levelFilesWithoutGain`); a measure already kept answers at once.

Bundle 4 (E12, E13, E14 and two polish points):
- E12: `Knob::ringAt` takes a press only where its ring is drawn, from the value to the amount's end with 6 degrees of slack (`ringSlackDegrees`); elsewhere on the rim the press turns the knob and the hint is the knob's.
- E13: the knob menu lists each modulation as "Remove LFO 1" with its amount at the right, then "Remove all modulation" with two or more; a ring's double-click removes its modulation, Shift with it sets 0. Each is one undo step, "Remove LFO 1 · A · G1 VA · Detune", with "Modulation removed: …" or "2 modulations removed from …" on the hint line (`Rack::removeModulations`). The box's × goes the same way.
  - My call: fixed connections are not listed; the same source from both layers on a master effect reads "LFO 1 (A)" and "LFO 1 (B)". Surge XT's slider menu (surge-synthesizer.github.io/manual-xt) and Serum 2's knob menu (xferrecords.com/web-manual/serum-2/using-knobs-and-sliders) list one Remove a routing and one for all, as here.
- E14: a chip, a macro's name or the modulator row, under the pointer or the keys' focus, outlines every knob, bar and very narrow card the source moves in the layer in view, in its colour, as a drag lights what could take it (`Rack::outlineSource`, the drag layer's `outline`). The modulator row's hint says "LFO 1 moves: G1 VA · Detune, …"; read_screen's OUTLINE line and the MCP's new `hover` tool name what is outlined.
  - My call: a chosen source outlines only while hovered, not all the time; the targets go on the hint line, not lettered in the row (its name column is 118 wide).
- Polish, the drop: +25 %, or -25 % when a one-way source has less than 25 % room above the value; a both-ways source stays +25 %, as its sign moves nothing. Vital starts a drop from the room left above, at least 25 % (`kDefaultModulationRatio` in its `modulation_manager.cpp`), which still runs past the top; not taken.
- Polish, Reset: the box's link reads RESET VALUE and resets the setting only, its modulation stays; REMOVE ALL beside it takes every routing off, one undo step. Serum 2's Reset Control sets the default value and removes modulation apart; Surge XT's double-click resets the value and its menu clears modulation apart. Not taken: a reset that clears modulation too, which none of them does.

Bundle 5 (E10, E11, E15, E16):
- E10: opening a layer's tab moves the model there (`InterfaceModel::followTab`): the card pressed last becomes the same slot on that layer, or its first filled card when the slot is empty there; GLIDE and a controller's knobs follow, as they read `currentPart`. A master effect stays chosen. The controllers' own code needed no change.
  - With Own arp off, the Notes card's arp and chord knobs say "Sound's arp, both layers" or "Sound's chord, both layers" on the hint line and in read_screen, their names lettered dim (5.5 to 1 dark, 7.5 to 1 Silver). An idle arp knob keeps the idle look alone: dim inside the pale layer fell to 2 to 1.
- E11: an off slot's knobs are idle, "slot off" in the hint (`idleReason`), drawn at the idle 40 % as a Free macro, and its screen dims the same; the knobs still turn. The unfolded card does the same.
- E15: a folded card's N MORE carries a 5 px dot in the ring colour of the first modulated hidden setting, at the top right of the words; its hint and the `.more` line name the modulated and the changed hidden settings (`card.A.G1.more.dot` in read_screen). A chip clicked with the modulator row folded unfolds the row; D397's swap into the effects' place is gone.
  - My call: fixed connections and bypassed rows give no dot; the sweep of Env 2 on P1 is the engine's, not the player's. "Changed" is against the setting's start for the type.
  - My call: the upright row labels light in the lettering colour while the pointer or the keys are on them, beside their triangle; Ableton marks unfoldable views by a triangle in the title bar (ableton.com/en/manual/working-with-instruments-and-effects). Not taken: an underline or a box round the label, which no synth panel looked at draws.
- E16: Rename… in a macro's menu, on its knob and its name (`macro.N.menu`, `macro.N.name.menu`), opens the Rename box titled "Rename macro"; one undo step, "Rename Macro 1", kept with the sound; an empty name or the plain one gives the default back; a comma becomes a space, as the names are saved as one list. A Free macro's knob is bound to its macro and turns, pale with "not assigned".
  - My call: at most 12 characters, about what the knob's name line holds at the macro's width. Vital renames macros in the plugin while the host keeps "Macro N" (forum.vital.audio/t/renamed-macros-dont-show-with-their-edited-names-in-bitwig/16184); here the host names follow, as the sound's own names already did.

Bundle 6 (four polish points: double-click, a refused value, the padlock, BALANCE, DETUNE and SPREAD):
- Double-click: anywhere on a knob it resets; typing is Ctrl-click (Cmd-click on a Mac), Enter, or `Enter value…`, which now shows `Ctrl-click` at its right as Reset shows `Double-click`. The hint keeps "double-click: reset" all over the knob.
  - My call: double-click resets, as in Vital (`synth_slider.cpp`, github.com/mtytel/vital), Phase Plant (kilohearts.com/docs/basic_usage), Bitwig (bitwig.com/userguide/latest/user_interfacing, where Ctrl-click types) and Surge XT. Not taken: Serum 2's double-click to type and Ctrl-click to reset (xferrecords.com/web-manual/serum-2/using-knobs-and-sliders), against every other synth looked at and our own Reset row; keeping two zones on one knob; Vital's Alt-click, where Bitwig's Ctrl-click matches the Cmd-click Mac players know.
- A refused value: text that is neither a number nor a value the setting shows somewhere on its travel is refused (`Knob::valueOfTyped`, `saysAValue` in `TextToValue.h`); the hint line says `Cutoff: "abc" is not a value` as an important notice the announcer reads, and the box stays open with the text selected. Escape or a click away keeps the old value; an empty box closes quietly. The same goes for the cards, macros, Always knobs, the Arp box, the Matrix's grid knobs and list bars, and BALANCE, DETUNE and SPREAD.
  - My call: keep the box open with the words, as Surge XT's type-in does ("Invalid value!" in its error colour, `TypeinParamEditor.cpp`, github.com/surge-synthesizer/surge). Not taken: giving the old value back with the box closed, which loses the typing; no synth looked at clamps a word to a value.
- Padlock: on the knob's cap, every size, as the small knob had it; the value lettered under it as unlocked. BALANCE, DETUNE and SPREAD draw it inside their bar left of the value, which their width (the widest value and 7 each side) always holds.
  - My call: the cap. Built first beside the value on its line (7 wide, 3 apart): of 10,127 slot values measured on the card's 56 px line, 2,246 left no room for both and 351 of those fit whole unlocked, Cutoff's "12.00 kHz" among them, which read "12.00 …". Not taken: beside the value, cut; the name line (D447 measured it overlapping the neighbours); a smaller value font. On the cap the pointer keeps its outer two thirds. Serum 2's locking page (xferrecords.com/web-manual/serum-2/locking-a-module) does not say how a lock is drawn.
- BALANCE, DETUNE and SPREAD: drawn as a compact card's bar (its well, an orange fill from the start, from the middle on Balance, the value in the number colour), same size and place; they take the knob's menu (`SettingControl`, shared with `Knob`), the knob's wheel (`Knob::wheelNotches`), Shift, typing and a padlock inside the bar. Balance reads "A 20", "B 35", "A = B" and a signed number (`BalanceParameter`).
  - My call: the bar look rather than a knob; a knob would redraw the tab row. The number over the fill reads about 5.6 to 1 dark and 5.7 to 1 Silver.
- MCP (D443): a knob or tab.balance, .detune, .spread clicked with a choice types it as Enter value… then Return (`SettingControl::typeValue`), answering "Refused: Cutoff: "abc" is not a value" with the box left open; the keys tool's Escape from the knob closes it (the test's window has no keyboard focus, so typed letters never reach the box there). read_screen's knob lines say "locked (a padlock on its cap)"; the three list their `.menu` rows.
- Outside the bundle: the Matrix list's amount bar still types on a double-click of its number and sets 0 elsewhere.

Bundle 7 (the five polish points):
- Normalize: on a built-in instrument its knob is idle, "built-in instrument" (`idleReason`); with a player's file its hint and the file chooser's say the gain it was levelled by, "gain +3.3 dB", "gain +3.3 dB when on" with Normalize off, "gain: measuring" while the file is read (`Rack::gainWords`, `userFileMeasuring`). Setting a gain now counts as a change, so an open card redraws.
  - My call: the knob's own hint and the chooser, where the player already looks; no new lettering on the card. Phase Plant normalizes in its sample editor to a 0 dB peak (kilohearts.com/docs/samples) and shows no gain; not taken: a lettered gain on the card.
- Copy to, Swap, Double and Octave say on the hint line what they did and to which layer (`InterfaceModel::layerActionNotice`): "Copied layer A to layer B", "Swapped layers A and B", "Doubled A onto B: Detune 14.0 ct, Spread 50 %, both levels 3 dB down", "Copied A to B an octave down, its level 6 dB down". Serum 2's module Copy and Paste say nothing (xferrecords.com/web-manual/serum-2/copying-a-module); a whole layer copied out of sight needs the words.
- Effects row: while the pointer rests on the row, a touch from outside (automation, a controller, a type changed by Undo) waits and the row keeps the order it was placed with (`Rack::pointerOn`, `holdsEffects`, `laidOutOrder`); it fits itself when the pointer leaves. The player's own press or click is laid out at its let-go, D391 as picked. The sources and filters rows keep their columns and never resize by themselves, so the rule is the effects row's alone.
  - My call: wait for the pointer to leave. Not taken: fixed widths and a scrolling row (Bitwig's device panel scrolls, bitwig.com/userguide/latest/introduction_to_devices), which would undo D382's sizes.
- Lettering: at 1080p the window is at 0.954 of its design (100 %, taskbar 48), so the 9 px names drew 8.58 device pixels and the 10 px values 9.54. The names are now 9.25 px at 0 em spacing, 8.82 on that screen: every card's names hold (the 4 unfolded that met at 9 px, Sample and Grain's Key Track and Normalize, meet no more). 9.5 px meets FM4's Algorithm against the screen. A modulated knob's count now starts on the next whole pixel 3 or more after the name (it was rounded, 2.58 at the new size).
  - My call: the values stay 10 px. 10.25 px passes no more values past their 56 line, but "12.00 kHz" under Cutoff then sits a third of a pixel from the screen's edge. Not taken: "Algo" as FM4's short name (D383: a short name waits for the user), smaller values elsewhere.
- Sample by name: a saved sound and a project keep each Sample slot's instrument by name, a SAMPLES child of the parameter state ("pA_g1" = "Kalimba") and REVERT's "sample"; a load finds the name in the list of now, a fraction saved without one is read in 0.9.0's list, frozen in `presets/SampleKeys.h`. Formats 22 for a sound, 23 for a project; 0.9.0's still load.
  - My call: the parameter stays a fraction of the list and the catalogue grows at its end, so automation keeps working as before. Not taken: a reserved range in the engine's descriptor, which would move every 0.9.x lane once. Surge XT keeps an imported wavetable with the patch (kvraudio.com/forum/viewtopic.php?p=8419553), not its place in a list.
- MCP (D443): read_screen's Normalize line says "idle: built-in instrument" or the gain, the chooser's line the gain, the HINT LINE the tab menu's notice (`lastPolishByMcp`).
- Outside the bundle: a slot copied with Copy and pasted keeps the instrument's fraction only, as the clipboard has no name; fine until the list grows in the middle.

Bundle 8 (Atelier first, D469):
- The panel lists the Atelier first, the Workshop second, the rest as before: the sound list's rooms, its search and its kinds, the browser's Room column and All rooms, and the MCP's list_presets (`presets::factoryShownOrder`). The arrow keys over both lists follow it. The bank's own order, the host's program numbers, Revert's indices and the start sound (Reese) are 0.9.0's (K17).
  - My call: the host's program list keeps the Workshop first. A list a host has numbered must not move: plugin developers on VST3 program lists warn that a reordered list breaks saved program changes (forums.steinberg.net/t/program-change-functionality-for-vst3/646841, kvraudio.com/forum/viewtopic.php?p=7923054). Not taken: renaming the bank files, which moves every number.
  - My call: a search and the kinds list the Atelier's sounds first too, as the rooms. Not taken: the bank's order there.
- A processor with no factory sound playing (a cleared layer, a sound the bank lacks) now opens Home's list on the Atelier, the first room, where it opened on the Workshop.
