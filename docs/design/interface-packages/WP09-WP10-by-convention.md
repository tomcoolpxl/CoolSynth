# WP09 and WP10: behaviours settled by convention

Research for the lead, 2026-12-04, read from the code at 704e3ed and the engine at 01d3d5f.
Each point below is a behaviour, not a look or a word: what synths and hosts do, what our own code and decisions already imply, the behaviour that follows, and the alternatives.
The lead logs these as settled by convention, open to be overruled. Where no common way exists or our decisions disagree, the point says so and stays a question for the user.
It builds on `docs/research/modulation-display.md` (what a modulated knob shows) and does not repeat it.
Everything below is from manuals, published source code and forums; nothing was tried in any of these programs.

## Package 9: which two modulations get rings

What others do.
- No synth found draws a ring for every modulation and none limits the count by size or by order: the common way is the value in use plus the range of the one modulation selected or pointed at.
  - Vital draws the amount of the one connection under the mouse or being edited ([modulation_manager.cpp](https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_sections/modulation_manager.cpp)).
  - Pigments draws a ring per source only while that source is pointed at, and small amount knobs per source group when the control is pointed at ([Pigments 7 manual, pp. 229 to 239](https://dl.arturia.net/products/pigments/manual/pigments_Manual_7_0_1_EN.pdf)).
  - Phase Plant: range arrows "can only be shown for one modulation each" ([Kilohearts, Modulation](https://kilohearts.com/docs/modulation)).
  - Surge XT shows the selected source's depth bar only ([Surge XT manual](https://surge-synthesizer.github.io/manual-xt/)); Minimal Audio's Current lets the player pick which modulation's slider shows ([Current manual](https://manual.minimal.audio/current-manual/modulation/modulation-system)).
- A negative amount: the same colour, running the other way from the set value.
  - Vital's arc simply runs downward (modulation_meter.cpp above); Surge XT inverts by dragging the bar below the base value; Massive X drags down for "inverted" ([Massive X manual, Modulation](https://docs.native-instruments.com/online-guides/massive-x-manual/en/modulation)).
  - Serum 1 changed the halo's hue for a negative amount (in the earlier research); no current manual read documents a hue change.
- Hard-wired connections: Vital's and Serum's amp envelope is fixed to the level and is drawn on no knob. No manual says how a fixed connection to a filter's cutoff is drawn.

What our code and decisions imply.
- D389 (the user's pick) already chose two rings for "the two routings with the largest amounts", over a ring for every modulation; so the rule is ours, and only its details are open.
- The rack builds a ring per row of `ModRoutings::movers`, from the set value to value plus amount (`Rack.cpp` 2743 to 2759): a negative amount's ring already runs down from the set value, in the source's colour.
  - The kit skips a ring shorter than 0.0001 but still gives it a place, so the next ring moves out (`Draw.cpp` 336 to 345).
- The fixed connections (`ModRoutings.cpp` 287 to 316) reach a knob in two cases only: Env 2 and Velocity to P1's first value (a filter's Cutoff), with their amounts `env2ToP1` (0.2 by default) and `velToP1` (0 by default, `PartParameters.cpp` 595 to 596).
  - Env 1 and Velocity to the layer's loudness, the Mod Wheel to LFO 1's depth and Pitch Bend to pitch have no knob: their target has no parameter (`wholeLayerTarget`, `lfoDepthTarget`, 109 to 117), so `movers` never returns them for a knob. WP09's "Not decided" line that Env 1 and Pitch Bend are "drawn as full rings today" does not match the code.
  - Velocity to Cutoff at 0 is a row on every layer that has a P1: today every Cutoff lists "mod: Env 2, Velocity" in its hint (`Rack.cpp` 2761 to 2771).
- The engine sums the fixed connections with the matrix rows into the value it uses (`LiveTap.h` 27 to 30: "after the matrix, the built-in connections and Brightness"), the Matrix lists them as "fixed" and the knob's box lists them as fixed rows (`Rack.cpp` 2274 to 2276). They are modulations of the knob in every other place the panel shows.
- The engine drops a matrix row whose amount is 0 (`MatrixSettings::add`, `ModMatrix.h` 115 to 121): such a row moves nothing.
- A compact bar shows its "first" modulation as one strip (`Rack.cpp` 285 to 294, D420).

The behaviour that follows.
- Rank every modulation of the knob by the size of its amount, whatever its sign; the two largest get rings, in that order from the knob outward.
- The engine's fixed connections take part like any other: Env 2 on Cutoff at 20 % ranks against a user's modulation at 35 %.
- A modulation at 0 % gets no ring and is not counted in "+N"; the box still lists it, so it can be raised again. This keeps Velocity to Cutoff at 0 off every Cutoff's count.
- Equal sizes keep the order the Matrix lists them in (`ModRoutings::rows`: layer A's rows by number, its fixed ones, then layer B, then the effect modulations), so two equal rings never swap places.
- While a ring is dragged the order stays as it was until the mouse is released, so the ring under the pointer does not jump to the other track.
- A negative amount's ring runs down from the set value in the source's colour, as built; no other colour or mark for the sign. On a modulation that swings both ways the ring is the same for plus and minus; the sign shows in the box's number and in the moving arc.
- The compact bar's one strip follows the same rule: the largest, not the first.

Alternatives, and why not.
- First added, or Matrix order: no synth uses it, and a later large modulation would hide behind a small early one.
- The fixed connections left out of the rings and the count: the knob would then disagree with its own box, hint and the Matrix, and Env 2's sweep of Cutoff, often the largest move on a sound, would show only as an arc with no range.
- A hue or mark for a negative amount: only Serum 1 did it; the direction already says it.

## Package 9: which sources swing both ways

What others do.
- LFOs, random sources and pitch bend are bipolar; velocity, aftertouch and the mod wheel are unipolar; key tracking is bipolar.
  - Surge XT lists pitch bend, keytrack and random as bipolar, velocity, aftertouch, mod wheel, breath, expression and sustain as unipolar ([Surge XT manual](https://surge-synthesizer.github.io/manual-xt/)).
  - Bitwig's Steps is bipolar, Random either way, LFOs with a polarity control ([Bitwig, Modulators](https://www.bitwig.com/userguide/latest/modulator)).
- Most let a modulation be made one-way: Vital per connection ("Make Bipolar", unipolar by default), Serum 2 by its matrix's POL column ([What's New in Serum 2, p. 15](https://static.xferrecords.com/Serum%202%20What's%20New.pdf)), Pigments per function, Current per modulation.
- Where the drawing is documented, a bipolar range runs both ways from the set value (Pigments 7 manual pp. 244, 259; Max for Live's bipolar setting puts the base value in the middle, [Ableton manual](https://www.ableton.com/en/live-manual/12/max-for-live-devices)).

What the engine does.
- A modulation adds the source's value, bent by its curve, times its amount, times its Via source when one is set (`ModMatrix.h` 216 to 229; the effect modulations the same, `EffectRoutes.h` 74 to 83).
- The curve "Unipolar" turns -1 to 1 into 0 to 1 (`ModMatrix.h` 37 to 50): it is the engine's per-modulation one-way switch, as Serum's POL column is. The other curves keep the sign.
- Our panel already marks each source by the engine's range: `bothWays` in `Sources.h` 47, set in `Sources.cpp` 123 to 141. Checked against the engine:
  - Env 1, Env 2, Env 3: one way, 0 to the peak (`Voice.cpp` 587 to 589).
  - Global Env: one way, an `Envelope` (`Part.cpp` 621).
  - LFO 1, LFO 2: both ways, -1 to 1 (`Lfo.h` 12, 209 to 230); LFO 1 times the wheel's depth, still both ways (`Voice.cpp` 558 to 560).
  - Global LFO 1, Global LFO 2: both ways, the same LFO (`Part.cpp` 619 to 620).
  - Step Seq: both ways, each step -1 to 1 (`GlobalModulators.h` 81).
  - Chaos: both ways, a walk between -1 and 1 (`GlobalModulators.h` 145 to 151).
  - Drift: both ways, the voice's random -1 to 1 (`Voice.cpp` 835, 844 to 850).
  - Velocity, Rel Velocity: one way, 0 to 1 (`Voice.cpp` 563 to 564).
  - Key: both ways, -1 to 1 around C4 (`Voice.cpp` 565).
  - Random: both ways, -1 to 1 at each note (`Voice.cpp` 323, 566).
  - Aftertouch, Mod Wheel, Expression: one way, 0 to 1 (`Voice.cpp` 571 to 586, `Part.cpp` 689).
  - Pitch Bend: both ways, -1 to 1 (`Part.cpp` 732).
- The macros (sources too, not on the strip) are one way, 0 to 1 (`Part.cpp` 625 to 630).

The behaviour that follows.
- A modulation's ring runs both ways when its value can go below zero: its source swings both ways and its curve is not Unipolar, or its Via source swings both ways (a one-way source times a both-ways Via swings both ways).
- Both ways: LFO 1, LFO 2, Global LFO 1, Global LFO 2, Step Seq, Chaos, Drift, Key, Random, Pitch Bend.
- One way: Env 1, Env 2, Env 3, Global Env, Velocity, Rel Velocity, Aftertouch, Mod Wheel, Expression, and the eight macros.
- The rule follows the source's range, not what it happens to play: a Step Seq whose steps are all above zero still gets a ring both ways, as Pigments and Vital decide by the polarity setting and not by the content.

Alternatives, and why not.
- The LFOs alone both ways, as drawn so far: the dot of a Chaos, Drift, Key or Pitch Bend modulation would leave its ring, the fault D420 fixed for the LFOs.
- Deciding by the curve alone or ignoring Via: wrong for the rows that use them; the rule above is the engine's own arithmetic.

## Package 9: what the moving arc shows with several modulations

What others do.
- Vital's meter reads the total of every modulation and fills from the set value to it; there is no arc per connection (modulation_meter.cpp, [source](https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_components/modulation_meter.cpp)).
- Bitwig's footer shows "the applied value of the parameter after all modulator signals are added" (in the earlier research).
- Pigments: its moving marker shows "how their combined influences affect a single parameter" (Pigments 7 manual p. 242); Phase Plant warns that the total of all modulations can pass a single arrow's range (Kilohearts, Modulation). Serum 2's knob is not documented; its Matrix shows each row's output live.
- None found draws a moving mark per modulation.

What our code implies.
- The engine adds every modulation of a setting into one offset and plays base plus offset, held in range (`Modulation.h` 79 to 96, 231 to 257).
- The record carries that one value, the newest voice's, after the matrix, the fixed connections and Brightness (`LiveTap.h` 27 to 35); for effects after the effect modulations and Space (70, 82). D382 and D387 already show it as the one live dot.

The behaviour that follows.
- One moving arc and one dot per knob, from the set value to the value in use: the sum of every modulation, fixed connections, Brightness and Space included, held in the knob's range, for the newest voice.
- Which ring's track that arc lies on, on a knob with two rings, is a look and stays the user's question in WP09.

Alternatives, and why not.
- An arc per modulation: no synth does it, it doubles the marks D422 just settled, and the record has no per-row values (only the sources', from which a sum would not match the clamped value in use).

## Package 9: a knob whose value in use the record does not give

What the live record holds, for each setting a drop can reach (`canBeMoved`, `ModRoutings.cpp` 350 to 362; the record in `LiveTap.h` after D423).
- A source's or filter's values (`pA.g1.p3`, `pA.p2.p1`): `LiveSlot.value`, read by `liveValueOf` (`Rack.cpp` 147 to 179), only while the layer sounds.
- A layer effect's values (`pA.i3.p2`) and a master effect's (`f2.p1`): `inserts` and `master`, read.
- A source's Level, Pan and Amount (`pA.g1.level`, `.pan`, `.amount`): `LiveSlot.level`, `.pan`, `.amount` since D423; not read.
- LFO 1 and LFO 2's Rate (`pA.lfo1.rate`): only the offset, `lfoRateOctaves`; the rate in use is the knob's rate times 2 to that power (`Voice.cpp` 592 to 593), so it can be worked out; not read. With Sync on, the knob's own rate is not in use at all.
- Settings the Matrix can move but no knob can take a drop for: a source's pitch, the Amp's Pitch, Level and Pan, the envelopes' Times. The record has their values or offsets (`LiveSlot.pitch`, `ampLevelDb`, `ampPan`, `envelopeTimeOctaves`).
- So after D423 nothing that takes a drop is missing from the record: three groups are in it and unread, and the slots' values are empty while their layer is silent.

What others do.
- Serum 1, Massive X, Zebra 3 and Surge XT draw the range with no moving value at all (in the earlier research): the range never depends on a live value.

What our decisions imply.
- D387: the dot shows while the value in use differs from the knob's own; D422 keeps that for the arc. The ring is drawn from the settings alone (`Rack.cpp` 2743 to 2759).

The behaviour that follows.
- Band and ring always; the arc and the dot only while the record gives a value in use that differs from the setting. A silent layer's knobs, and an LFO Rate with Sync on, show band and ring only.
- The builder reads the D423 fields and works out the LFO rate from its offset, so Level, Pan, Amount and Rate get their arc like the rest (this also closes WP10's gap "the knobs' live dots").

Alternatives, and why not.
- No ring either: the ring is the range set, needed most when nothing plays.
- The arc held at its last value when the layer falls silent: it would show a value no longer in use.

## Package 9: which controls take a drop

What others do.
- Almost every parameter is a destination, with the targets that can take the dragged source lit during the drag; a destination that cannot is "not eligible" (Pigments 7 manual pp. 226, 231). Pigments does no modulation from its Play view (p. 226).
- Vital: any slider with a modulation output; dropping the same source again reuses the existing connection (modulation_manager.cpp).
- Surge XT: a voice's source cannot reach a scene-wide control such as the effects (Surge XT manual), as our engine refuses a voice's source on an effect.
- Phase Plant: "almost all parameters" (Kilohearts, Modulation); Bitwig: device parameters, mixer and modulators' own ([Bitwig, The Unified Modulation System](https://bitwig.com/userguide/latest/the_unified_modulation_system)).

What our code implies.
- `canBeMoved` passes exactly the Matrix's destinations that have a knob: a source's values, Level, Pan and Amount; a filter's or shaper's values; LFO 1 and 2 Rate; a layer effect's and a master effect's values; each only while its type is not Off and lets that value move (`ModRoutings.cpp` 72 to 84, 208 to 262).
- The effect modulations take only the part-wide sources: the Global LFOs, Global Env, Step Seq, Chaos, the macros, Mod Wheel, Pitch Bend, Aftertouch, Expression (`EffectRoutes.h` 47 to 59). Env 1 to 3, LFO 1 and 2, Drift, Velocity, Rel Velocity, Key and Random cannot reach an effect.
- Not destinations: the Play strip's Always knobs (Glide, Brightness, Space, Layer A, Layer B, Effects, Volume, `PlayStrip.cpp` 255, 287), the tab row's Balance, Detune and Spread (`part.balance`, `part.detune`, `part.spread`, `PartParameters.h` 70 to 72), the macros' own knobs, the envelopes' and modulators' own settings; `destinationOf` refuses each.
- A very narrow card's small knob is an effect's value: the same destination as its full knob.
- The Matrix's own grid already refuses a destination with no knob ("A · Amp · Pitch can't be a destination here.", `Matrix.cpp` 1223 to 1225).

The behaviour that follows.
- A drop is taken by every knob and bar `canBeMoved` passes, and only for a source that can reach it (D415's check): the cards' knobs and bars, an unfolded card's further knobs, the modulator row's two LFO Rates, the effects row's whole, narrow and very narrow cards, the master effects.
- Not by the Always knobs, Balance, Detune and Spread, the macros or any other setting `canBeMoved` refuses; they do not light during a drag.
- A drop of a source already on that knob makes no second modulation and opens the box (as WP09 has it, and as Vital reuses the connection).

Stays a question for the user.
- The Amp card's Level and Pan. The Matrix calls its layer-loudness and layer-pan destinations "A · Amp · Level" and "A · Amp · Pan" (D401, `ModRoutings.cpp` 109 to 115), but the Amp card's Level and Pan knobs are other settings, the layer's mix level in dB and pan, which no modulation reaches. A player will drop on the knob the Matrix names. Either the drop on those two knobs makes a modulation of the layer's loudness or pan (the ring then draws on a knob whose own setting it does not move), or they refuse it like the Always knobs. No synth convention decides this; it is our own naming.

## Package 9: changing an amount after the drop

What others do.
- On the control itself, by a vertical drag: Pigments drags the mod ring upward to raise it, the pointer an up and down arrow (Pigments 7 manual pp. 25, 239); Massive X drags its slot up or down; Vital and Phase Plant drag a small amount knob beside the control. No manual describes a drag along the arc.
- Fine: Shift on Serum 2 ([Using knobs and sliders](https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders)) and Phase Plant ([Kilohearts, Basic usage](https://kilohearts.com/docs/basic_usage)); Ctrl or the right button on Pigments.
- Double-click: to 0 on Surge XT and on Pigments 1.1; removes on Vital and Phase Plant; toggles full and 0 on Massive X. Removal is otherwise on a right-click menu or a cross.

What our code and decisions imply.
- D389 (the user's pick) already settled where: in the box and by dragging that modulation's ring on the knob, over the box alone and over a small amount knob. Only the how is open.
- Our knobs turn by a vertical drag, Shift for fine, a double-click to reset (`Knob.cpp` 283 to 322); the box's amount bar and the Matrix take a drag, Shift for fine, a double-click to 0, one undo step a drag (WP11: `Warmth → Cutoff: -35 % · drag · Shift: fine · double-click: 0`).
- The box gives a fixed row no amount bar and no remove (`Rack.cpp` 2274 to 2276).

The behaviour that follows.
- A press on a drawn ring's track takes that modulation; a press on the knob's body turns the knob, as today. Where the two meet is the builder's measure on the 58, 44 and 18 knobs.
- The ring is dragged up and down, as every knob here: up raises the amount toward +100 %, down lowers it through 0 to -100 %; Shift for fine; a double-click sets it to 0, as the box and the Matrix do; one undo step a drag through `beginDrag` and `endDrag`.
- Only a ring that is drawn can be dragged; a modulation counted in "+N" is changed in the box or the Matrix.
- A fixed connection's ring is not dragged, as its row in the box has no amount; removing is in the box or the Matrix, never on the ring.

Alternatives, and why not.
- A drag along the arc: no synth found does it, and it means nothing on a ring 1.5 wide on the 18 knob.
- A double-click that removes (Vital, Phase Plant): our box and Matrix put 0 there and removal behind a named control; one gesture, one meaning.

## Package 10: what makes a sound "(edited)" and what clears it

What others do.
- An asterisk or a lit save button, set by any change of a parameter, cleared by a save or a load.
  - Surge XT: any parameter, a macro, a modulation's depth, adding or removing a modulation; a load clears it; the flag is saved in the project ([PatchSelector.cpp](https://raw.githubusercontent.com/surge-synthesizer/surge/main/src/surge-xt/gui/widgets/PatchSelector.cpp), [SurgeSynthesizer.cpp](https://raw.githubusercontent.com/surge-synthesizer/surge/main/src/common/SurgeSynthesizer.cpp)).
  - Vital: any parameter, MIDI controllers and its mod wheel included, the pitch wheel left out; a save, a load or a program change clears it ([synth_base.cpp](https://raw.githubusercontent.com/mtytel/vital/main/src/common/synth_base.cpp)).
  - Serum 2 marks even a macro's renaming ([2.0.20 notes, KVR](https://www.kvraudio.com/forum/viewtopic.php?p=9096286)); Arturia's older manuals mark any changed control ([Moog Modular V 2.6, p. 52](https://www.manualsdir.com/manuals/39764/arturia-moog-modular-26.html?page=52)); Kontakt lights its Save button ([Kontakt manual](https://docs.native-instruments.com/online-guides/kontakt-manual/en/browser-and-presets)).
- No source found counts a view change (a tab, a page) or clears the mark on an undo back to the saved state. VST3 and CLAP define no "modified" state ([CLAP preset-load](https://raw.githubusercontent.com/free-audio/clap/main/include/clap/ext/preset-load.h)).

What our code does today.
- Any parameter change not made by a load marks the sound, from any thread: panel, controller, host automation (`SynthAudioProcessor.cpp` 1940 to 1941).
- Load clears it (1026, 1724, and `updatePatchName` 1056 to 1068 on a load into a layer); a save clears it (1686); an undo or redo puts back the mark the step was taken with (`restoreSnapshot`, 2040), so an undo back to the loaded state clears it already. The project keeps it (1625, 1788).
- The faders are the player's, not the sound's: a load keeps Layer A, Layer B, Effects, Volume and the Boost where they are (1144 to 1145, 1696 to 1713). Yet moving one marks the sound today.
- A user's file in a Sample or Grain slot is not a parameter (`setUserFile`, 366 to 380): choosing one does not mark the sound today.

The behaviour that follows.
- "(edited)" shows after any change to what the saved sound stores: every knob, bar and switch of the sound, the Matrix, the macros' positions and names, the arp and chord, a slot's type, lamp or file; from the panel, a controller, MIDI learn or the host's automation.
- Not by the faders and the Boost, which a load keeps; not by the view (the lid, the tab in view, the keys, the browser, the theme); not by playing: notes, Mod Wheel, Pitch Bend, Aftertouch and Expression are not settings here.
- Cleared by loading a sound, saving it, Reset, and an undo back to the state it was loaded or saved in, as built. A preview gives back the sound in work with its mark as it was.
- To change in the code: the faders stop setting the flag; a user file's choice sets it.

Stays a question for the user.
- A sound loaded into one layer while the other layer was edited: the code clears the mark (`updatePatchName`), though the kept layer's edits are still there and the whole sound matches nothing saved. Single-sound synths have no such case, so there is no convention: clear it (as built: the new name is a fresh start) or keep it (the sound as a whole differs from anything stored).

Alternatives, and why not.
- Faders counting, as the code does now: a load treats them as the player's, so a fader move would mark a sound that the next load would not change.
- Undo not clearing: no source found either way; ours already clears, which reads truer.

## Package 10: Delete to the Recycle Bin, or for good

What others do.
- Synths split. Surge XT deletes for good after a box saying it "cannot be undone" (`fs::remove`, PatchSelector.cpp above); Vital deletes for good after "Are you sure" ([delete_section.cpp](https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_sections/delete_section.cpp)). Kontakt and Massive X have no delete inside and send the player to the folder, where Windows' Explorer moves a file to the Recycle Bin. Serum, Pigments, u-he, Phase Plant and Bitwig: not documented.
- No synth browser found offers an undo of a delete.
- Microsoft advises an undo over a confirmation for actions done often ([Dialogs and flyouts](https://learn.microsoft.com/en-us/windows/apps/design/controls/dialogs-and-flyouts/)); Apple skips the alert for a delete that can be undone ([HIG, Alerts](https://developer.apple.com/design/human-interface-guidelines/alerts)).
- JUCE's `File::moveToTrash()` sends a file to the Recycle Bin on Windows with no shell dialog (`SHFileOperation` with `FOF_ALLOWUNDO`, [juce_Files_windows.cpp](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_core/native/juce_Files_windows.cpp)) and to the Trash on the Mac; it returns false when it cannot ([File](https://docs.juce.com/master/classFile.html)).

What our decisions imply.
- D417: Delete asks in a small box with the sound's name, Delete and Cancel. Nothing says where the file goes.

The behaviour that follows.
- After the box, the sound's file goes to the Recycle Bin (the Trash on the Mac) through `File::moveToTrash()`; My sounds refreshes.
- If the move fails, the file stays and the hint line says it could not be deleted; it is never deleted for good as a fallback.
- No undo inside CoolSynth: the Recycle Bin is the way back, as for any file the player deletes in Explorer.

Alternatives, and why not.
- For good, as Surge XT and Vital: the platform's own way with a user's file is the Bin, JUCE gives it in one call, and a confirmed mistake would otherwise cost a sound the player made.
- No confirmation, only the Bin (Microsoft's and Apple's preference): D417 already chose the box.

## Package 10: how a dialog and a small box close

What others do.
- Esc closes and cancels: "Pressing the Esc key always closes an active dialog box" ([Win32 guidelines, Dialog boxes](https://learn.microsoft.com/en-us/windows/win32/uxguide/win-dialog-box)); the same in WinUI's ContentDialog ([Dialogs](https://learn.microsoft.com/en-us/windows/apps/design/controls/dialogs-and-flyouts/dialogs)) and Apple's alerts. Phase Plant's browser closes with Esc ([Kilohearts, Presets](https://kilohearts.com/docs/presets)); Vital's too (preset_browser.cpp).
- Enter takes the default button; the default is the safest, and a destructive one only where it is easy to undo (Win32 guidelines above).
- A click outside closes a flyout or popover, not a modal dialog (WinUI); Vital's delete box is the exception that closes on a click beside it.
- JUCE: a modal component ignores a click outside (`inputAttemptWhenModal`); `CallOutBox` closes on one; `AlertWindow` takes the keys given to its buttons ([juce_AlertWindow.h](https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_gui_basics/windows/juce_AlertWindow.h)).

What our code already does.
- Esc closes the topmost first: a MIDI learn, then the controller card (back from a step first), then Preferences (`PanelEditor.cpp` 246 to 263, D197, D211); a menu closes on Esc (`Menu.cpp` 393).
- A click beside the plate closes Preferences (`Prefs.cpp` 441 to 445) and the controller card, but not while a step listens, "a click is too easy then" (`Controller.cpp` 662 to 667).
- The Save sound box today is a JUCE `AlertWindow`: Enter saves, Esc cancels, a click beside it does nothing (`PanelEditor.cpp` 760 to 764).

The behaviour that follows.
- Esc closes the topmost dialog or box as Cancel or Close: a small box over the browser first, then the browser.
- The browser closes on a click on the dimmed panel, as Preferences does; closing gives the sound in work back from a preview (D390).
- The Delete box closes on a click beside it, as Cancel; that click does nothing else.
- Rename and Save sound do not close on a click beside them: they hold typed text, as the Save box does today and as the controller card ignores a click while it listens.
- Enter: in the browser it loads and closes (D415); in Rename it renames; in Save sound it saves; in the Delete box it deletes, because the file goes to the Recycle Bin (the point above). Were Delete for good, Enter would cancel.

Alternatives, and why not.
- No click-beside closing anywhere (WinUI): our Preferences and controller card already close that way; the browser would be the odd one.
- A click beside that also closes Rename and Save: a stray click would throw away a typed name.

## Package 10: "Sound name" or "Sound name:" on the Save box

What others do.
- Microsoft's older Win32 guide puts a colon after a label beside a control ([Text and UI](https://learn.microsoft.com/en-us/windows/win32/uxguide/text-ui)); its current WinUI guidance puts a header above the box with no colon in its examples ([Text box](https://learn.microsoft.com/en-us/windows/apps/design/controls/text-box)); Adobe's Spectrum says to add none ([Field label](https://spectrum.adobe.com/page/field-label)).

What our papers say.
- WP11 approved `Sound name:` (D401) as the prompt line of the old `AlertWindow` (`WP11-hint-words.md` 197; `PanelEditor.cpp` 760), which this box replaces.
- WP11's own rule keeps the words printed on approved drawings as approved (258); the approved Save sound view (D417, `questions-3.html?q=9` way B) prints "Sound name" as an etched label over its well (line 397), as Preferences labels its rows, with no colons anywhere.

The behaviour that follows.
- "Sound name", no colon: the approved drawing's label wins, by WP11's own rule, and matches Preferences and the current Windows and design-system guidance. `Sound name:` belonged to the prompt line that goes.

## Package 10: a user's sample and its levelling gain

What others do.
- Samplers do not level a sample by themselves: they offer it.
  - Ableton's Sampler has "Normalize Volume", which sets the Volume control from the sample's peak and leaves the audio as it is, on request ([Live instrument reference](https://www.ableton.com/en/live-manual/12/live-instrument-reference/)).
  - Logic's Quick Sampler sets loudness itself only in its Optimized mode, chosen at the drop ([Apple, Quick Sampler](https://support.apple.com/en-gb/102041)).
  - Phase Plant ([Kilohearts, Samples](https://www.kilohearts.com/docs/samples)), Kontakt and Battery ([Battery manual](https://docs.native-instruments.com/online-guides/battery-manual/en/editor-page)) normalise to peak as a tool; Decent Sampler has a volume only ([groups element](https://decentsampler-developers-guide.readthedocs.io/en/latest/the-groups-element.html)).
  - Vital normalises an imported wavetable, not a sample ([wavetable_creator.cpp](https://raw.githubusercontent.com/mtytel/vital/main/src/common/wavetable/wavetable_creator.cpp)).

What our decisions and code say.
- D235, the user's pick: "levelled by default by a stored gain, switchable" (over as recorded, and over peak); TODO 27: to the bank's loudness, by a gain stored in the sound. That is Logic's Optimized way and Ableton's gain-not-audio method, on by default.
- D415 put the gain in the saved format and D423 built it (`pA_g1_gainDb`, 0 dB when absent; `SynthAudioProcessor.cpp` 382 to 398); choosing another file clears it (379). Nothing measures it and nothing plays it.
- The engine does not read it: one loaded file is shared by every slot that names it (`UserLibrary.h` 18 to 19), so a gain per slot has to be applied in the slot, in the engine.
- The engine already scales a file's wavetable form to a peak of 1 (`UserLibrary.h` 27 to 29); its sample and grain forms play as recorded.

The behaviour that follows from D235.
- Chunk 11 measures the file's loudness when a slot takes it, stores the gain, and plays the slot with it, on by default; the audio file is never changed. The gain is measured on the form the slot plays, so a wavetable's own scaling is not counted twice.

Stays a question, our papers disagree.
- WP10 calls chunk 11 "no engine change", and D423 says nothing plays the gain; applying it needs the engine to read it (no format change), and an engine change means CoolSynth 303 and 808 build against it again. Either chunk 11 includes that small engine change, or the gain waits and chunk 11 plays users' files as recorded until it comes. The switch's place and words are a look, not this paper's.

## The points that stay questions

- Package 9: whether the Amp card's Level and Pan take a drop, as the layer's loudness and pan the Matrix names after them (D401), or refuse it.
- Package 10: "(edited)" after a sound is loaded into one layer while the other layer keeps its edits: cleared, as built, or kept.
- Package 10: whether chunk 11 brings the engine change that plays the levelling gain, or users' files play as recorded until a later engine change.
- Left as WP09 has them, being looks: which ring's track the moving arc follows on a knob with two rings; how the press area of a ring is drawn.
