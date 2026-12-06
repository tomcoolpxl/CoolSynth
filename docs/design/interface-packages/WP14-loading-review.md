# WP14, the loading review

A review of how a player loads sounds in 0.9.0, after the user's first try.
It changes nothing in the app.
The faults are reproduced in `tests/LoadingReviewTests.cpp`; it ran only with `COOLSYNTH_LOADING_REVIEW=1` until they were fixed, and runs in every run since bundle 3.
MIDI learn and the controller's knobs 5 to 8 are parked (TODO 59) and not part of it.

The user's report, in short:
- It is unclear how to load, and the double-click does not always do what it seems to.
- A load sometimes does not replace the sound.
- It is unclear which bank is which and what is being loaded.
- After Revert, a played note was another instrument.
- "I just want to test out what's there and then also suddenly change it."

## What a player meets, gesture by gesture

### The top bar

The sound's name opens the browser.
- `PlayStrip.cpp`, the name's click (551).
- It shows "A + B (edited)" for two layers (`nameShown`, 938).

‹ and › load the previous or next sound into the INTO layer.
- `InterfaceModel::stepSound` (2026).
- They step within the list's grouping, which is by room, by kind or the search, and stop at its ends.
- Into B, they step layer B, and the top bar's ‹ › change the second half of the name.

The room line under the name reads layer A's sound only.
- `PlayStrip::roomNow` (944).
- It is empty when only layer B plays.
- It names a room by layer A's program, which a preview or a reopened project can get wrong (F1).

Revert (591) puts back the sounds as last loaded, both layers (D430, D442).

### The closed window's list (the sound list under the top bar)

It shows five rows.
- A click on a room opens it.
- A click on a sound loads it into the INTO layer (`pressBrowserRow`, 1620).
- A click on the playing sound does nothing, so its edit stays.

The list has no double-click.
- `SoundList.cpp`, `Row::mouseUp` (121), clicks on every mouse-up.
- A double-click on a room opens it, and the second click loads whatever sound came under the pointer (F7).

The wheel and the up and down arrows load as they move.
- `mouseWheelMove` (672), `rowKey` (606), `cursorBrowser` (1671).
- Scrolling through a list to read it changes the sound at each notch.

The lit row is the cursor and the lens marks the playing sound (comment at 137); the two can differ.
- `panel-revert-two-layers.png`: the lit row is in Workshop while the sound plays from Main Stage.

### The browser (a dialog over the dimmed panel)

Tabs Sounds, Samples and My sounds, the room and kind columns, a search, a row list, Into A / B and a foot line.

A click on a row loads it into the INTO layer.
- `Browser::load` (1053), from `TableRow::mouseUp` (1984) when the click count is below 2.
- It always reloads: a click on the loaded row drops its edit (kept only for "Undo: back to X (edited)").
- The closed list does nothing on the same click, so the two disagree.

A fast double-click loads and closes the browser (`mouseDoubleClick`, 1991).
- A slow one is two clicks: two loads, the browser stays open.
- A double-click on the top bar's name opens the browser, and the second click lands on its plate, which is harmless.

The ▶ in a row previews the sound with a phrase of its kind (D390).
- `keepSoundForPreview`, then a real load, then `endPreview` (1703–1745).
- While it plays, the cursor, the foot and the top bar's name all move to it, as for a load.
- It ends when the pointer leaves the row (`Browser::pointTo`, 2459), on Escape, Close, a click on the dimmed panel, a tab, filter or search change, or Into.
- A player who moves the mouse to the keyboard after ▶ loses the sound they were hearing.

Enter and the arrows in the list load the cursor's row (`pressEnter` 1095, `moveCursor` 1102).

The foot names "loaded into layer A: X", the INTO layer's sound only (`loadedSound`, 937).
- Into B over an empty B, it says "loaded into layer B: nothing" while layer A plays.
- The browser covers the top bar, so the full "A + B" name is not in view.

Into A / B (`setInto`, 1247) picks the layer the next load goes to, and opening a layer's tab sets it (`lastLayerTab`).

The Samples tab looks like the Sounds tab.
- A click there puts an instrument into the INTO layer's Sample slot, or turns an empty slot into one (`SampleChoices.cpp`, `apply`).
- That is an edit of the sound, so the name reads "X (edited)", and Revert takes it away again.
- Its foot's Undo means "the sample before", not the sound.
- `panel-browser-card-samples-silver.png`.

### Saved sounds (My sounds)

`loadMySoundIntoLayer` (1747) for one layer; a saved sound of both layers goes through `loadMySound` (2392), which clears the undo history (F3).
- A saved sound in a format the app refuses loads nothing, and its notice goes under the browser (F8).

### A host and the MCP

`setCurrentProgram` (1239) loads a whole sound with no undo step and no edit recall.
- The app does not read MIDI program changes.

### What a load does to the other layer (D373)

A one-layer sound never empties the other layer.
- After "Reese + Glass Bell", loading Moog Bass gives "Moog Bass + Glass Bell".
- Stepping a room with ‹ › keeps layer B under every sound, so each step plays two sounds where the list names one.
- Beside an empty layer, the sound comes with its global settings (`takeGlobals`).
- A combination (Supersaw, Reese + Choir, ...) replaces both, with the notice "Supersaw uses both layers: A and B replaced."

This is the user's "sometimes it's not replaced".

### Revert, end to end

`revertToLoaded` (1425) replays the record of loads `loadedSteps` inside one undo step "Revert".
- `noteLoad` keeps each layer's latest load.
- Copy, Swap, Double, Octave, Paste and some state restores rebuild the record from the layers' names (`stepsFromLayers`, 1369).
- Revert is replay, not a snapshot: whatever a replayed load does wrong, Revert does again.

A walk of 3 × 300 gestures a player makes, with a check after each Revert that both layers play the sounds their names say, found 1 wrong in 53 (F9).
- Edits, previews, ‹ ›, Into, Clear, Ctrl+Z and the Undo row came out right in every other Revert.

### While an instrument loads

`SampleLibrary::request` keeps a new note silent until the style is in memory; the processor ignores keys meanwhile (D154, `processBlock` 786–806).
- "Loading Glockenspiel…" goes to the panel's hint line, which the browser covers.
- Held notes keep the old sound (`NewSoundScope`).
- An instrument that is not installed is hidden on Samples (D446), but its sounds are listed on Sounds and play silently.

### Locks

A locked setting keeps its value through loads and Revert (WP11).
- The browser shows no lock, so a load that "does not change" a setting may be a lock.

## The faults, most serious first

### F9, bug: a Kick in one layer moves the other layer's instrument, and Revert keeps it

The Kick's first setting snaps to 0 or 1 while its slot is a Kick (`SlotParameters.cpp`, 209–216).
- `loadIntoLayer` writes the kept layer back in id order (a `std::map`, 1552–1627), so `pA.g1.p1` is written before `pA.g1.type`, while the type is still the incoming Kick.
- `copyLayerValues` (1779) has the same order, used by Copy, Swap, Double and Octave.

To see it:
- Load Glockenspiel into A, then Succession 808 into B: A plays Timpani.
- Steinway Grand in A plays Glass.
- Revert replays the same two loads and gives Timpani again.
- Succession 808 + Glockenspiel, then Swap: A plays Timpani.
- Copy of B's Glockenspiel onto the Kick: Timpani.

Only Succession 808 among the factory sounds has a Kick; a saved sound with one does the same.
- This is the user's "after Revert, another instrument" whenever an 808 was layered.
- Test `F9`; the walk's one wrong Revert (seed 1, step 222) is this.

### F1, bug: Kalimba and Marimba are two sounds each, and the app takes one for the other

Both names are in Greenhouse (Modal, made) and in Conservatory (Sample).
- A state restore finds a program by name and keeps the last match (`setStateInformation`, 2187); `restorePlayingSound` keeps the first.

To see it, load Greenhouse's Kalimba, ▶ another row and leave it:
- The room line and the browser's cursor say Conservatory while the Modal Kalimba plays.
- The next › loads Horn of Conservatory (Vibraphone, for Marimba): another instrument and another room.
- A reopened project names Conservatory too.

Test `F1`.

### F6, bug: Revert after Swap brings back another sound under the same name

The record is rebuilt from the layers' names after Swap.
- "Moog Bass + Arcade Choir", swapped twice, then Revert: "Arcade Choir", and A plays Chip, not VA.
- Swapped once, then Revert: the same name, and A's G1 goes from VA to Chip.

Test `F6`.

### F2, bug: a load into one layer drops the other layer's own file

User files live in one list for both layers, which `applyFactoryPreset` empties.
- A load into A empties B's file.
- A saved sound with a file, loaded into B, puts the file in A's slot: "Loops/my-piano.wav" on A, nothing on B.

Test `F2`.

### F3, bug: some loads make no undo step

- A combination: after Moog Bass, then Supersaw, Ctrl+Z gives Reese, the sound before Moog Bass.
- A saved sound of both layers clears the undo history.

Test `F3`.

### F4, bug: Clear layer makes no undo step

`emptyLayer` (1994): after Clear B on "Reese + Glass Bell", Ctrl+Z gives Reese, not the layer back.
- Test `F4`.

### F5, bug: the Undo row ("Undo: back to X (edited)") cannot be taken back

`restoreEditRecall` goes through `setStateInformation`, which clears Ctrl+Z's history.
- Test `F5`.

### F7, bug: a double-click on a room in the closed list loads a sound

The first click opens the room and the list redraws; the second lands on the row now under the pointer.
- "Clock Tower" double-clicked: "Random Walk" loads.
- Test `F7`.

### F8, bug: notices go under the open browser

"Supersaw uses both layers: A and B replaced." and "Loading …" go to the panel's hint line (`Board.cpp`, 356–367), which the browser covers; the browser's own line shows hover hints only.
- The player never learns that both layers went, or that keys wait for an instrument.
- Test `F8`.

### Designs that confuse

A one-layer load keeps the other layer (D373): "sometimes it's not replaced".
- Stepping a room keeps a layer B the list does not name.

Into is a hidden mode.
- It persists, it is set by opening a layer's tab, and ‹ › and the closed list follow it too.
- Into B over an empty B, the foot says "nothing" while A plays (test, design).

▶ preview looks like a load and undoes itself when the pointer leaves.

A click on the loaded row: the browser reloads and drops the edit, the closed list keeps it (test, design).

The browser and the closed list differ in clicks: the browser double-clicks, the list does not; the wheel loads in the list.

The room line names layer A's room only, and the list's lit row can be in another room than the sound.

The Samples tab looks like Sounds, but a click there edits the sound.
- Revert then takes the chosen instrument away: another instrument after Revert, as designed.

Conservatory instruments are both Sounds and Samples, and sounds of missing instruments are listed and silent.

Locks are invisible in the browser.

A host's program change makes no undo step.

## What other synths do

Most load the whole sound on one click and step with arrows inside the current folder or filter.
- Serum 2: a click loads, the arrows step the folder, a play button plays a stored clip, a progress bar for large samples.
- Phase Plant: a click loads, a double-click loads and closes, the arrows step the folder; the top bar shows the name and author.
- Massive X: a click loads, a double-click loads and goes back; the arrows step the category and load at once.
- Hive 2: a click loads, the cursor keys step; RESTORE goes back to the patch from before browsing; undo covers a patch change; Preset Info names the bank.
- Surge XT: an asterisk marks a changed patch; the arrows can be kept in the category; undo and redo, no revert.
- Vital: arrow browsing; its forum asks for the loaded state not to be lost.

Layered instruments make the target visible.
- Omnisphere and Keyscape: a Part selector in the browser's header, a separate Multi browser, Sound Lock; Progressive Loading with a red, yellow and green light while samples come in.

Hosts audition first and load on purpose.
- Ableton Live 12: a selection previews; Enter or a double-click loads; Hot-Swap.
- Bitwig: a preview switch; a pop-up browser with Confirm and a close without loading.

Sources:
- xferrecords.com/web-manual/serum-2/loading-a-serum-preset; support.xferrecords.com/article/52-serum-2-preset-previews.
- kilohearts.com/docs/presets.
- docs.native-instruments.com/online-guides/massive-x-manual/en/browser-and-presets.
- u-he.com/downloads/manuals/plugins/hive/Hive-user-guide.pdf.
- surge-synthesizer.github.io/manual-xt.
- forum.vital.audio.
- support.spectrasonics.net, the Omnisphere and Keyscape pages.
- ableton.com/en/live-manual/12/working-with-the-browser.
- bitwig.com/userguide/latest/common_browser_elements and /browsers.
- Pigments' manual could not be reached; forum.arturia.com says up and down step the filtered results.

## The recommended design

### One click rule

One click on a sound loads it, in the browser and the closed list alike.
- A double-click loads and closes the browser; the closed list's double-click on a room only opens it (clicks within the double-click time after a room opens are ignored).
- A click on the loaded row does nothing in both, so an edit is never dropped by a click.
- The wheel scrolls without loading; ‹ › and the up and down arrows step and load, as now.

▶ auditions only.
- The name, the foot and the loaded mark stay on the loaded sound; the row's ▶ lights while it plays.
- It stops on a second ▶, Escape or another ▶, not when the pointer leaves.
- A click on the row then loads it.

### The loaded sound always named and marked

The browser's header names both layers: "A Reese · Main Stage   B Glass Bell · Conservatory", with "(edited)".
- Each loaded row carries an A or B mark, in the browser and the closed list, both layers.
- The cursor is only the cursor.

### Where the room is read

Each layer names its own room, from its own sound, on the room line and in the header.
- A sound is known by its room and name (or index), never by name alone: F1 goes.

### What Revert means

"Revert" puts back each layer's sound as it was right after its last load, edits gone.
- It restores a snapshot taken at the load, not a replay: F6 and F9's repeat go, and Swap or Copy take their layers' snapshots along.
- The button names what it brings back, in its hint: "Revert to Reese + Glass Bell".
- It is one undo step, as now.

### What a layer load looks like

A load replaces the whole sound, both layers, by default.
- To layer, the player picks A or B in the browser's header ("Load into: Whole | A | B"); the pick shows there and on the layer it targets, and goes back to Whole when the browser closes.
- Into B over an empty B says "B: empty" beside A's name.
- A combination always says on the browser's own line that both layers were replaced.

### While an instrument loads

The browser's line and the top bar's name say "Loading Glockenspiel…" until it is in.
- Keys pressed meanwhile are ignored, as now (D154), and the line says so.
- Sounds whose instrument is not installed are greyed in the list and say so on hover.

### Undo

Every load, combination, saved sound, Clear and the Undo row is one Ctrl+Z step; nothing clears the history but a host's restore.

### Options not taken

- Keep D373's "a one-layer load keeps the other layer" as the default: it is the "not replaced" the user met.
- Load on selection only with Enter or a double-click (Live): slower to try many sounds, and the user wants to test and change quickly.
- A confirm before replacing an edited sound (Surge's option): one more click per try; Undo and the Undo row cover it.
- Hive's RESTORE beside Revert: Revert and Ctrl+Z already cover it once every load is a step.
- Keep the replay Revert and patch each case: the next replayed fault would come back the same way.

## Bundles, bugs first

Bundle 1, the wrong instrument plays: F9, F1, F6, F2.
- F9: write a layer's values in the parameter order, type before its settings, as `restoreSnapshot` does, in `loadIntoLayer` and `copyLayerValues`.
- F1: keep the program's room with its name in the state and match both.
- F6: Revert from per-layer snapshots.
- F2: keep each layer's user files across loads into the other layer, in the layer's own slot.

Bundle 2, Undo: F3, F4, F5 (combinations and saved sounds as steps, Clear as a step, the Undo row as a step).

Bundle 3, clicks and words: F7, F8, the one click rule, ▶ as audition only, the header naming both layers with their rooms and marks.

Bundle 4, the layer target: the whole-sound default, "Load into" in the header, the room per layer, Revert's hint, the Samples tab's own look and title, missing instruments greyed, locks shown in the browser.

## What could not be found without a person

Which gestures the user made before "another instrument".
- The tests show four ways: F9 with an 808, F1 with Kalimba or Marimba, F6 after a swap, and Revert taking away an instrument picked on the Samples tab.

Which double-click was unclear: the room in the closed list (F7), or the browser's slow double-click that loads twice and stays open.

How fast a real double-click is on the user's mouse and setting, against the browser's own double-click time.

Whether the whole-sound default suits how the user layers.

Whether all instruments are installed on the user's machine; missing ones play silently.

How it all sounds: the tests compare settings, not audio.

## Found out, by the builder

### Bundle 1, the wrong instrument plays

F9 had a third path: every whole state load.
- JUCE writes a state's values in the order of its children, which the parameter tree keeps in id order, so p1 came before its type there too.
- A project, the list's Undo row and the end of a preview all go that way: a preview of an 808 into B gave back Deep Field's B with Sine for Triangle (the Revert walk found it).
- Each slot's type is now written first, then the state.

Revert keeps a snapshot, not a list of loads.
- A whole load takes all of it; a load into a layer, or its Clear, takes that layer and what the load moved beside it (the macros, a kept layer's routings moved to 5 to 8).
- Copy, Swap, Double and Octave move the layers' parts of it with the layers, so each layer reverts to what its name says.
- In a project it is a REVERT child holding only the settings that differ from the sound now, each layer's room and file, the macro names, the held macros, the files and the kind.
- A saved sound's file deleted since no longer stops Revert.

0.9.0's projects still load, at format 21.
- The rooms (layerARoom, layerBRoom) and REVERT are optional; 0.9.0 reads its one parameter child and passes over REVERT.
- A 0.9.0 project names no room: of the sounds with that name, the one whose slots match the layer is taken, so Kalimba of Conservatory stays Conservatory's.
- An edited 0.9.0 project's record of loads is played once on opening to make the snapshot, then the sound in work is put back.
- Four files 0.9.0 wrote are in tests/data/loading-0.9.0, loaded by the test "Loading (WP14): rooms, Revert's snapshot and 0.9.0's files".

F2 reached Copy and Swap too: a copied layer played its sample slot without the file. Copy now takes the source layer's files, Swap swaps them.

### Bundle 2, undo

A load of both layers, a saved sound, Clear layer and the list's Undo row are each one step now; a saved sound no longer clears the steps.
- The host's own program change stayed without a step then; the K bundle below made it one.
- The Undo row keeps the steps around the state it reloads and puts its own on top, so Ctrl+Z takes it back.
- A step is also kept when only the names change, as a load does when two sounds share their settings.

### E2 from the editing review, a list setting plays what it shows

Bundle 1's types-first order did not reach every path, and it was not enough.
- A Kick's Model snaps to 808 or Modern through its range, but the engine reads the stored number.
- When a slot's type changed, its settings kept the number they had under the old type: a VA's default shape, 2/3, read as 808 on the Kick's knob and rounded to the 909 in the engine (KickGenerator.h, the lround of the model).
- The bank's preset writer skips a value that already reads right, so Succession 808, written as `g1 = Kick model=808` in 10-engine-room.csbank, played the 909 on every load, 0.9.0 included.

Two rules now, each in one place.
- writeValues in SynthAudioProcessor writes each slot's type before the rest; every load, Swap, Copy, Revert, the Undo row and a state go through it.
- A type change, from anywhere, writes the slot's settings again as the new type reads them (followSlotType), so the knob and the engine agree.
- The test "Loading (WP14): rooms, Revert's snapshot and 0.9.0's files" checks every list setting of a Kick, a Sample, a Grain and a Wavetable sound after each kind of load and edit; with followSlotType off it failed seven times on Succession 808.

### Bundle 3, clicks and words

F7: the closed list does nothing on a double-click's second click (JUCE counts it as the same click's second, wherever it lands), so a room double-clicked only opens.

▶ is an audition now, still a real load underneath: the processor keeps the sound in work as before.
- The top bar, the browser's head and foot and the rows' marks read the kept sound (soundInWork, nameInWork), so they stay on what is loaded.
- An audition of a sound of both layers gave the notice "A and B replaced"; the board now drops the model's notice for an audition.

F8: the board hands its notice and "Loading …" to the browser every frame; the browser's line shows it over the hover's words.

The marks are the layers' letters where the lens was, in the panel's amber for readings, which each look keeps readable.
- A room's row keeps its lens.

The head's two lines sit between the search and Into, half the caps' height each.

Revert's hint keeps WP11's words and names what Revert brings back (loadedName), not the top bar's name.

"Loading …" on the top bar is on the room line under the name, so the name stays in view.

The review's checks run in every run now, the design checks rewritten to the new rules; the new rules have their own test, "Loading (WP14): the click rule, the audition and the browser's head".

### Bundle 4, the layer target

Load into is a field of its own in the model, not the layer tab last in view.
- A click in the browser, Up and Down, the closed list, the top bar's ‹ › and a host's program load the whole sound.
- A row's menu still loads into one layer, and so does a click while the browser is a card's (Load into follows the card's layer).
- Closing the browser sets Whole again, whichever way it closes.
- The layer tab in view still picks where the Arp box and the keys look; that is all it does now.

The closed list lost INTO A and B; its search field takes their room.

Clear layer on Whole clears B while B has a sound, else A: the layer put over the first goes first. The list's "Clear layer" row follows the same rule.

The notice "uses both layers: A and B replaced" comes only on a load into one layer; a whole load replaces both by its nature.

On Samples there is no Whole: A is lit for it, as a sample goes into one slot.
- Opened from the sound's name, the head names the slot a click fills ("For A · G2 (empty)"), and its words say the sample is an edit of the sound and Revert takes it out.
- A layer with no Sample or Grain card and no empty slot says a click changes nothing.

The room line names each layer's room when the layers play two sounds: "A Main Stage · B Conservatory · Stack".
- One sound: its room and kind; only B playing: B's.
- The worst case, both rooms Conservatory and "Velocity split 127", is 299.4 wide in a room of 387.

A factory sound whose library instrument is not installed is greyed, says which instrument on hover and to a screen reader, and still loads.
- The check reads each Sample slot's instrument and style from the bank and asks the library whether that style is installed.
- It is made when the rows are listed: an instrument installed while the app runs shows on the next listing.
- Saved sounds are not checked.

Locked settings show at the foot as "LOCKED: Layer Level", left of Undo or Clear by three gaps; one lock fits, more are cut at the room's end.

The head's layer lines are narrower by WHOLE: a usual line ("A  SUPERSAW (EDITED) · MAIN STAGE", 186.4) fits in its 245, the longest name edited with the longest room (279.4) is cut with an ellipsis.

The Load into pick shows in the head only: the open browser covers the layer tabs, and the pick ends when it closes, so a mark on the tab would never be seen.

Not done here: saved sounds whose instrument is missing are not greyed.

### The K bundle, keeping a project (WP15's K1, K2, K4, K6, K7, K17) and the host's program change

A host's program change is one undo step, as every other load.
- JUCE's VST3 wrapper calls setCurrentProgram from its edit controller (ProgramChangeParameter::setNormalized), and a VST3 host calls the edit controller on its UI thread, the message thread here.
- Called from any other thread it loads with no step, as the history is the message thread's.
- The processor's own loads (the start, Reset, a replay, a state's old default) go through applyProgram and make no step of their own.

K1: a refused project is kept as it came.
- getStateInformation hands its bytes back until the player loads or edits on purpose, so the host's next save, or its autosave, no longer writes Reese over it.
- The notice says "Project made with an older CoolSynth version: not loaded, kept untouched."; a state of another kind or one that cannot be applied says it could not be read, and is kept too.
- The cause of "the next version refuses every 0.9.0 project": setStateInformation took only its own format version (21), and buildSanitizedParameterStateTree refused a state that did not name every known setting.
- Now a state of an older version from 21 on loads, a setting it does not name at its default; the same for saved sounds from 20 on. A state of this version must still name every setting.
- So a version that adds a setting raises the number and still opens 0.9.0's projects and sounds; the test does it with the version raised to 22 and 0.9.0's own files.

K2: a ▶ audition is never saved.
- The editor's destructor ends it, and so does a state save on the message thread; a save from another thread writes the sound in work the audition keeps.
- The processor's own keeping (the Undo row, the audition) writes the state through writeOwnState, which ends nothing.

K4: only a state with no layerA attribute and no saved-sound path is the old "Init" default (isOldDefaultState).

K6: a host's restore drops the Undo row's kept edit and an audition's kept sound; the Undo row and the end of an audition restore their own state and keep them.

K7: a saved sound whose file is gone is named as saved with "(file missing)", in the project and in each layer, and never matched to a factory sound by name, Revert's record included.
- Save sound proposes "Supersaw 2" when the name is a factory sound's, the first number no factory sound and no saved sound has.

K17: the factory list keeps 0.9.0's 209 sounds in their places, in its order (src/presets/ProgramOrder090.inc, made from the v0.9.0 tag's bank), and a sound added since goes after them.
- The host's program numbers, and any index kept elsewhere, keep naming the same sound when sounds are added.
- A 0.9.0 sound taken out of the bank would move the later ones; the test fails then, naming it.
- Within a room, a sound added later is listed after that room's 0.9.0 sounds.

The tests: "Loading (WP15 K): keeping a project, a host's program change".
