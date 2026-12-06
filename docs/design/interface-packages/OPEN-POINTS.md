# The builders' open points: every "GAP (" mark left in the code, sorted, read at 5407344

Read at commit 5407344, with the WP10 engine builder's uncommitted parameter changes in the working tree; line numbers are the working tree's.
58 marks: 30 answered by a decision or an approved drawing, 13 belong to package 9 or 10, 6 are technical, 9 need the user.
The questions for the user are views of `docs/design/mockups/coolsynth-etched-questions-4.html`, `?q=1` to `?q=9`.
The checks of those views are in `build/mockup-check/q4check.py` and its report `q4check-report.txt`.

## Answered

A decision or an approved drawing settles it.

The code already does what was decided; only the mark goes.
- `src/interface/InterfaceModel.cpp:1748`: whether ‹ and › go on into the next room at a room's end.
  - D377: they stop at the room's first and last sound, as Serum's arrows stay in a folder. As built.
- `src/plugin/panel/PlayStrip.cpp:193`: which sound ‹ and › step to.
  - D377: through the playing sound's room. `stepSound` walks the room only; the comment's "or kind, or what a search found" is wrong and goes with the mark.
- `src/interface/InterfaceModel.h:111`: where the page for macros 5 to 8 sits among a controller's pages.
  - D385: Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers, Amp. As built.
- `src/interface/ModRoutings.cpp:109`: how a row on a layer's whole pitch, level or pan, or on LFO 1's depth, names its target.
  - D393's place grammar and the approved words (D401): "A · Amp · Pitch can't be a destination here", "Amp · Level (fixed)". These targets are the Amp card's own Level, Pan and Pitch knobs. As built.
- `src/parameters/ParameterLayout.cpp:141`: the host's names for the sound's arp.
  - D380 made the arp the sound's, like the macros, which carry no layer letter; D391's rule gives a new parameter the names its neighbours have. "Arp Rate" for the sound's, "A Arp Rate" for a layer's own. As built.
- `src/parameters/ParameterLayout.cpp:157`: the host's name for the Own arp switch.
  - "Own arp" is the approved word (WP11, D401; D380). "A Own Arp" in a host. As built.
- `src/parameters/v3/PartParameters.cpp:560`: the host's name for a macro.
  - D390: "1 Warmth", as built.
- `src/parameters/v3/SlotParameters.cpp:329`: how Combine Amount reads on a card.
  - The user's pick after package 6 (`WP06-rack.md`, "read as words, not raw numbers") and the approved main knobs (D379: "Combine and Amount"): "Amount", "50 %". As built.
- `src/plugin/SynthAudioProcessor.cpp:1110`: whether a one-layer sound's arp becomes its layer's own when loaded beside a kept layer.
  - D390: yes, as built.
- `src/plugin/panel/Editor.cpp:381`: what the other layer's box prints for an empty layer.
  - The approved words: "Layer B: empty · click: edit" (WP11, D401). As built.
- `src/plugin/panel/KeysRow.cpp:111`: a hover look for "Hide the keys".
  - No approved drawing gives a lettered control a hover look ("N more", "Less", the fold lines, the box's Reset). The hint line and the hand cursor are the hover, as everywhere else.
- `src/plugin/panel/Menu.cpp:234`: the line under the rows above a menu's groups ("None" in Scaled by).
  - The approved menus page (D402) separates groups of rows with its 1 px rule (`.msep`). As built.
- `src/plugin/panel/PlayStrip.cpp:356`: the name of a macro that a modulation reads but the sound does not name.
  - "Macro 5" is the approved plain name (WP11: "Macro 6: not assigned"; the approved Source menu lists "Macro 5" to "Macro 8"). As built.
- `src/plugin/panel/Rack.cpp:2359`: the knob's box with no modulation.
  - The approved words: "No modulation. Drag an envelope, LFO or macro here." and "Can't be modulated." (WP11, D401). As built.
- `src/plugin/panel/Rack.cpp:2792`: what a click on the Notes card gives a controller's knobs.
  - D379: a card's four main knobs go on knobs 1 to 4. The Notes card's four (Mode, Voices, Glide, Bend) are the Voice page's. As built.
- `src/plugin/panel/Matrix.cpp:349` and `:1500`: a modulation whose target slot is empty, in the grid and in the list.
  - D404: what does nothing now is drawn pale and still works. Dimmed as the built-in rows, as built.
  - Not built: D404 also ends such a line's hint with its reason. The words are not on the list ("idle: slot empty" would follow WP11's "idle: layer empty"); parked for the next words round.

The decision is clear and the code must change.
- `src/plugin/panel/Matrix.cpp:548`: the box an amount is typed in, in the Matrix.
  - D394, look A: the drawing's well, the number selected, the caret after it. The Matrix uses the little screen's glass instead; it should use the knob's box (`src/ui/controls/Knob.cpp` 356 to 382).
- `src/plugin/panel/Matrix.cpp:686` and `src/plugin/panel/Rack.cpp:2763`: the colour of sources with no chip in the drawing.
  - D382: Drift takes the LFOs' colour; Rel Velocity, Aftertouch, Pitch Bend and Expression the lettering's, with Velocity, Key and Mod Wheel; MPE Pressure and Slide stand under Playing (D405), so the lettering's too.
  - Today Drift falls to the lettering's colour in both `sourceColour`s. Add Drift to the LFO case.
- `src/plugin/panel/Matrix.cpp:1453` and `:1652`: the mark that a list or the grid goes on past its window.
  - The approved browser drawing (D412) draws it: a thumb 4 wide, 3 in from the right edge, in `--dash`, round 2, at least 20 long, 4 clear of the top and bottom.
  - The Matrix draws it 3 wide, 3 in from the edge, round 1.5, at least 16, top to bottom. Make it the browser's.
- `src/plugin/panel/Screens.cpp:232`: the Notes card's screen past 12 voices.
  - D381: a screen is a true picture. The default sound plays 16 voices and the screen shows 12.
  - Plain fix: a fourth row of four, the rows 14 apart from 14 (14, 28, 42, 56) in the 70 high box, the columns as they are.
- `src/plugin/panel/Screens.cpp:80`: the filter screen for band-pass, notch, the morphs and a resonant high-pass.
  - D381: drawn from the settings. Band-pass as a peak, notch as a dip, each morph as its real blend, the high-pass with its resonance peak as the low-pass has.
- `src/plugin/panel/Screens.cpp:124`: the delay screen when the delay is synced.
  - D381: the taps' spacing from the Division at the current tempo, not the unused time in ms.
- `src/plugin/panel/Screens.cpp:650`, `:715` and `:840`: FM4, Wavetable, Folder and EQ show the page's fixed picture.
  - D381 rules a fixed picture out: a true picture, or no screen with the knobs taking the room.
  - All four can be drawn from their settings: one cycle of FM4's operators, the wavetable's frame at its position, the folder's transfer curve, the EQ's response from Low, Tilt and High.
- `src/plugin/panel/Rack.cpp:639`: a Sample or Grain card playing an instrument of the library or the user's own file shows the page's picture.
  - D381: the recording's real outline, or no screen. The outline can be read from the instrument's file on a worker thread, as the factory samples' is made, without touching what the audio reads.
  - With WP10 chunk 11, which brings the library's instruments and the user's files to these cards.
- `src/plugin/panel/Rack.cpp:2722`: a card knob's right click does nothing.
  - D402 drew and the user approved the knob's menu: Reset, Enter value…, MIDI learn, Remove MIDI mapping, MIDI controller setup…, Lock through sound changes, Host ›.
  - Neither WP09 nor WP10 builds it (both say so); it is TODO 29. MIDI learn on any setting needs a new kind of mapping: today a learn names a controller place, not a parameter.

## Belongs to a coming package

WP09, drag to modulate.
- `src/plugin/panel/Rack.cpp:1949`: where the knob's box opens beside a knob other than the drawing's Cutoff.
  - WP09's "Not decided"; asked on `coolsynth-etched-questions-2.html?q=7`.
- `src/interface/ModRoutings.cpp:309`: the engine's fixed connections from Env 1 and Pitch Bend have no amount; 1 stands for "fully", so they draw a full ring today.
  - WP09's ring rule: "whether the engine's fixed connections take a ring and count" is in its "Not decided".

WP10, the Play face.
- `src/plugin/panel/Rack.cpp:145`: no live dot for a slot's level, pan, pitch and amount, nor for the Amp and Notes cards' knobs.
  - D382 and D387 settle that they should have one: a dot is the value the engine really uses, shown when it differs. The live record does not carry these values.
  - Chunk 1 is the one engine change; WP10 does not list them yet. Add them to its record, or they wait for another engine change.
- `src/plugin/panel/PlayStrip.cpp:33`: the top bar's Arp button.
  - Chunk 7.
- `src/plugin/panel/PlayStrip.cpp:473`: a layer's own effects not on the glass.
  - Chunk 2: they join the line as blocks after the Amp (D412).
- `src/plugin/panel/PlayStrip.cpp:715`: a layer of more than four blocks, or more than two master effects.
  - Chunk 2: every filled block in order, narrower as their number grows (D390, D412); a switched-off slot left out (D417).
- `src/plugin/panel/PlayStrip.cpp:654`: the glass's traces.
  - Chunk 3 (D389). The meter's cells have been live since WP08; the unlit cells are its ground.
- `src/plugin/panel/Rack.cpp:1134` and `:1185`: what a card's lamp shows.
  - Chunk 4: on and off (D390), off as look B of the states page (D394).
- `src/plugin/panel/Rack.cpp:673` and `:2991`: a Sample or Grain card's choice of file.
  - Chunk 11: the one browser on its Samples tab (D235, D390), all three tabs in its head (D417).
- `src/plugin/panel/SoundList.cpp:68`: the list's cursor and the playing sound are two rows.
  - Chunk 6: moving the cursor loads the sound, one row (D389).
- `src/plugin/SynthAudioProcessor.cpp:1117`: layer A's sound reads macros 5 to 8 and a sound is loaded into layer B.
  - Chunk 6: knobs 5 to 8 stay layer A's, B's sound plays its macros at their starting values, with a line on the hint line (D390). Its words are in WP10's "Not decided".

## Technical

Nothing a player would see; the plain answer.
- `src/interface/ViewState.h:87`: the Amp and Notes cards have no slot code.
  - "AMP" and "NOTES" are the view state's keys and the drawing's printed tags. Keep them; the mark goes.
- `src/plugin/panel/PlayStrip.cpp:90`: the Out meter's fall, 20 dB in 1.7 s.
  - The figure is the IEC 60268-10 Type I peak meter's return time, 20 dB in 1.7 ± 0.3 s (DIN and Nordic meters; the British and EBU Type II falls 24 dB in 2.8 s). Source: Wikipedia, "Peak programme meter". The mark becomes that citation.
- `src/plugin/panel/Matrix.cpp:785`: the rows of an open fold start 4 under its line.
  - A group's head has the same 4 under it (`headGap`) and rows touch each other, so the fold line acts as a head. The mark goes.
- `src/plugin/panel/Matrix.cpp:1555`: a row with no destination prints no target.
  - Only a host or a file can make one; the panel never does. It is a modulation that moves nothing, dimmed as such; the empty place is right.
- `src/plugin/panel/Rack.cpp:1661`: a compact effects row is shorter than its upright label.
  - The effects row is never compact (`ViewState::rowCompact` returns false for it). A case that cannot happen; the mark goes.
- `src/parameters/v3/SlotParameters.cpp:348`: the host's name for a slot's on switch, "A G1 On", "F3 On".
  - Added by the WP10 engine builder during this sweep. It follows "A Glide" and D391's rule, and "On" is the standard word. The mark goes with chunk 1.

## Needs the user

A real choice of look, name or behaviour that nothing settles. Ordered by how much of the panel each touches; 7, 8 and 9 touch rare states and could wait, 5 could too.
All nine are answered (D431, 2026-12-04): 1 B, 2 B, 3 A, 4 an orange line (the built line in the orange of a held key), 5 A, 6 B, 7 B, 8 B, 9 A.
To build: 2, 4, 6, 7 and 8; the marks of 1, 3, 5 and 9 go.
Built: 2, 4, 6, 7 and 8; the marks of 3, 5 and 9 are lines naming D431, 1 had none left. What the build left open is under "Left open by D431's build".
- `src/plugin/panel/PlayStrip.cpp:433`: whether the top bar shows that the sound was edited. `?q=1`
  - A, nothing, as built. B, "Supersaw (edited)" in the name's well, the words of the list's Undo row. C, "Supersaw*", as Guitar Rig and Kurzweil mark an edit (NI's and Kurzweil's forums; the mark clears on saving).
  - Recommended: B.
  - The saved sound's half of the mark waits for WP10: its kind comes from the Kind menu of Save sound (D417).
  - Seen while reading: a sound with both layers empty ends its line with "0 layers", words that are not on the list.
- `src/plugin/panel/Rack.cpp:1039`: how the Notes card's Own arp shows "on". `?q=2`
  - A, the words "Own arp: on" in the head's lettering, as built. B, a lit lens before "Own arp", as Latch and Learn are switches with a lens (D392, D395) and the list marks a choice.
  - Recommended: B. The place and words are settled: in the card's head before "7 more" (the two-faces mock-up), "Own arp" (WP11).
- `src/parameters/v3/SlotParameters.cpp:319`: whether Fine and the layers' Detune read in tenths or whole cents. `?q=3`
  - A, "8.4 ct", as built: each step of a fine drag shows. B, "8 ct", as the approved window and additions drawings print it.
  - Recommended: A.
- `src/plugin/panel/KeysRow.cpp:502`: how the range of the player's keyboard is marked on the screen's keys. No drawing shows it. `?q=4`
  - A, the old panel's teal line in the keys' ground, as built. B, the same line in the white keys' own colour. C, the keys outside the range dimmed, still playable.
  - Recommended: B. D375 keeps colour to tags, screens and rings, and the keys already use orange for a held key and the key under the mouse. Kontakt marks a range by colouring the keys inside it (its manual), but a dimmed key reads as one that does not play.
- `src/plugin/panel/KeysRow.cpp:140`: whether a notice is lettered brighter than a hint. `?q=5`
  - A, in the lettering's ink, as built. B, in the hints' dim ink.
  - Recommended: A. A notice reports something that just happened and is shown once (D390).
- `src/plugin/panel/Matrix.cpp:1571`: what a row's curve mark draws. The drawing has only Linear rows. `?q=6`
  - A, Linear's line on every row, as built. B, each curve's own shape. C, the curve's name alone.
  - Recommended: B, in the spirit of D381 (a picture is true or it is not there).
  - Seen while measuring: "Exponential" and "Logarithmic" are about 70 wide in the row's lettering, and the built row leaves 60 between the curve's name and the remove button (`curveWordX` 1146, `removeX` 1206). Not seen in a picture; worth a test.
- `src/plugin/panel/Rack.cpp:1253`: whether compact bars and a very narrow card's small knobs show the value in use. `?q=7`
  - A, nothing, as built: only the knob's box tells. B, the knob's live dot, on the bar at the value in use and on the small knob's ring.
  - Recommended: B. D382 and D387 give every knob a dot when the value in use differs, and D397 listed bars and small knobs as not built.
  - It meets WP09's questions on the same parts (`coolsynth-etched-questions-2.html?q=5` and `?q=6`): a dot by the bar's name there would sit beside this one.
- `src/plugin/panel/Rack.cpp:823`: whether a compact card with the controller's knobs numbers its bars. `?q=8`
  - A, the outline only, as built. B, a number on each bar, as a knob carries its number (D404, D406); the names lose room and Detune is cut.
  - Recommended: B. D404 says the four settings carry 1 to 4; the bars are those four. A very narrow card would follow the same answer.
- `src/plugin/panel/Matrix.cpp:739`: whether a row in the Master effects group names the layer of its source. `?q=9`
  - Each layer has its own Global LFO, Global Env, Step Seq and Chaos, and either layer's can move a master effect (`EffectRoutes.h`, `isPartWideSource`); "Global LFO 1" alone does not say whose.
  - A, the source's name alone, as built. B, the layer before it, "A · Global LFO 1", in D393's place grammar.
  - Recommended: B, on those sources only; a macro, the wheel or bend is the sound's and needs no letter.

## Left open by D431's build

Built nearest the drawing where it and the code disagree, or where it says nothing.
- Your keyboard's line: the orange of a held key at 85 %, the built line's strength; D431 named the colour only.
- The live dot on a compact bar: in the knob's live ink, "as on a knob".
  - The view draws it in `--ptr`: the same in graphite; in silver the view's is white, the built one near black as a knob's.
- The curve marks of Unipolar, Exponential, Logarithmic and Quantized: not in the drawing, which has Linear and S-Curve.
  - Built as a line from the middle up, a curve bending up, a curve bending over, and four steps.
  - Like the drawing's S-Curve they show the bend from bottom left to top right, not the engine's two-sided form.
- The number on a compact bar: under the bar's fill, as the drawing lays it; the fill's tint lies over the badge where it reaches.
- A very narrow card with the controller's knobs: outlined only; no drawing numbers its small knobs.
- The curve's name past its room ("Exponential", "Logarithmic"): answered in D442, "Exp" and "Log" where the whole word does not fit; built with WP10 chunks 2 to 5.

## Left open by WP10's build, chunks 2 to 5 (the glass, its traces, the lamp, the envelope marks)

Built nearest the drawing where it and the code disagree, or where it says nothing.
- A trace's height: 0.85 of the block's, scaled by 27/35 from the drawing's taller block.
- The traces move over the glass's kept image, its print and sheen included, so those stay one still picture; the drawing (`coolsynth-etched-glass.html`) lays the print and the sheen over the traces.
- Silence on the meter's hint (`PlayStrip.cpp:280`): "Out: -100.0 dB peak", the meter's floor, not a word for silence.
- The hint and click areas: a block's whole rectangle; the drawing gives no size.
- A master effect's block opens the lid on tab A; the drawing does not say which tab.
- The Amp's block unfolds the Amp's card; the drawing shows only the slots' cards opening.
- A card with no "N more" line shows only its tab when the block opens it.
- An empty layer A reads "Layer A: empty" on the hint line; WP11 words only layer B's.
- The layouts the drawing does not show, by the drawn ones' rule: `PlayStrip.cpp:899`, no layer sounds and the master effects share the room alone; `PlayStrip.cpp:1403`, a lone layer B laid out as a lone A, up to the effects' line.
- The + after the last block sits 15 past its end.
- The Amp screen's envelope mark in the ink of the other screens' marks; the drawing marks only the envelope screens.
- The lamp's spot sizes: the drawing gives one; the lit and unlit spots are sized from it.
- The undo step of a lamp click reads "A G1 On" and "A G1 Off".
- The MCP server's texts for the lamp and the glass: not in WP11; built from the hint line's words.
- A compact card has no lamp, only its name drawn pale when the slot is off.
- The Amp and Notes cards draw a lamp with no switch behind it, so they stay lit. Needs a pick: no lamp on them, or a lamp that does something.

## Left open by WP10's build, chunks 6 and 7

Built nearest the drawing where it and the code disagree, or where it says nothing.
- Chunk 7, the bottom line (D406): the list, the Arp box and the Chord plate should share their bottom folded, but the list's plate ends at 508 and the two plates at 454.
  - Built: all three share the top, 334, and the two plates share their bottom; the list keeps its own.
  - Ending the plates on 508 makes them 174 high, against the paper's 119 folded and 197 open, and the open box would reach the keys.
- Chunk 7, whole pixels: the plates 120 high folded and the Arp plate 198 open, the nine knobs from 121, for the page's 119.84, 197.69 and 120.85.
- Chunk 7, the open plate's shadow: the kit's floating shadow, 5 and 11 down, as the built unfolded card has it; the page draws 4 and 9.
- Chunk 7, the heads' words: their capitals on the head's middle (D406); the page centres each word's line box.
- Chunk 7, MIDI learn (D429): the Arp card's knobs have none to copy (`Rack.cpp`, `bindKnob`), so the box's knobs open the setting's learn menu, as macros 5 to 8 do.
  - Its head reads the knob's place and whole name: "Arp · Rate: not mapped", "Chord: not mapped".
- Chunk 7, "10 more": only "Less" folds the box; a click beside it does not, and it stays open while the lid is opened and closed. The paper says nothing of either.
- Chunk 7, Chord and Strum stay bright while the arp is off; the paper makes only the arp's knobs pale.
- Chunk 7, Strum reads "0.0 ms", its setting's own text; WP11's line has "0 ms".
- Chunk 7, the MCP server's texts for the box and the Arp cap: not in WP11; built from the hint line's words.
- Chunk 6, the Delete box's gap between the sound's name and its caps: 16, as the drawing draws it (`coolsynth-etched-questions-3.html?q=8`, the name's 8 of margin and the caps' 8); the Rename box's parts stand 8 apart.
- Chunk 6, the Rename box's well grows with the name typed; the drawing shows one name. "Name already in use" is a 9.5 high line, so the box is 65 high with it, rounded up from 64.5.
- Chunk 6, the row menu opens 16 after the name's end with its top on the row's middle, upward where the board has no room under it (8 kept free), kept 4 inside the board as the other menus.
- Chunk 6, a rename that fails for another reason than a name in use (a locked file): nothing is shown; WP11 has no words for it.
- Chunk 6, Revert when a file the sound came from is gone: it does nothing, the sound stays edited; the paper does not say.
- Chunk 6, D390 applies to a load into layer B only; the Matrix and the rings show B's held macros as its macros 1 to 4.
- Chunk 6, the MCP server's texts for the row menu, the boxes and Revert: not in WP11; built from the hint line's words.
- Chunk 6, the list's rows keep their built names, `row.N`; the paper's `list.row.N` is used for the row menu, `list.row.N.menu`.
- Chunk 6, Copy, Swap, Double and Octave still clear "(edited)" as before, and Revert's record of loads is made again from the layers they leave.

## Left open by WP10's build, chunks 8 to 10

The lead's answers, built as given.
- Made with lists the code's engines, 12 rows with Filter (for Siren), after "Anything".
- The MCP names are WP10's list; Save sound's are saveSound, saveSound.name, .kind, .save, .cancel, .close and .replace.
- The preview ends when the pointer leaves its row.
- With no host playing, a phrase plays at 120.
- The Sounds tab's search covers the factory bank only; My sounds searches its own. The pictures of the browser opened from a Sample card are chunk 11's.

Built nearest the drawing where it and the code disagree, or where it says nothing.
- Room lists the bank's 15 rooms; the drawing has 14. At 614 its 16 rows (448) do not fit the list's 386 and it scrolls; at 546 Room and Made with scroll in 318.
- The filter lists' rows start on the table's first row line (104 in the plate), so they lie on the table's row lines (D406); the page starts them 24 higher, at the table's head. Their labels stay at 63.
- The filter columns scroll by whole rows with the table's thumb; the page only says they scroll.
- Whole pixels: the head's caps at 13 (the page's 12.5), a row's play button at 4 (3.5).
- ▶, ■ and ★ are drawn as shapes, sized from the drawing's fallback face as measured.
- The browser's ground is --bg, through a ground argument to `drawFloatingBox`.
- The foot always names the loaded sound; the drawing of an empty view shows none.
- One search text serves both tabs, each searching its own list. The tab, the filters and the search are kept between openings.
- A saved sound of both layers gets an "A+B" pill, as a factory combination does.
- Escape in the search closes the browser.
- Save sound's Replace step stands in the foot's place; its Cancel goes back to the name, and typing a new name leaves it too. The Kind menu opens where Menu places it; the drawing has it above.
- Save sound opens over the panel: Preferences' Save sound button closes Preferences first, as it did for the old window.
- The map's names keep their spaces (`browser.room.Main Stage`). `browser.showFolder` and `prefs.saveSound` are not in the paper's list; `browser.hint` and the dialog `browser` are read and pictured, not clicked.
- Ratings: a write that fails is silent; a deleted sound's stars stay in the file; a sound saved over a name keeps that name's stars.
- The phrases: the Strings' top line at velocity 100; note lengths where the page's notes overlap or are short were picked by the builder.
- Rename from the browser opens under its row but is kept inside the board, so near the bottom it can cover its row.
- A phrase's velocities go through the player's velocity curve, as the screen keys' do.
- After a preview the undo steps come back as they were; the next nudge starts a step of its own.

## Left open by WP10's build, chunk 11

The Samples tab and a player's file levelled (D390, D441, D442). Needs a pick where marked; the rest was built nearest the drawing.
- A levelled file plays about 6 to 12 dB below a library instrument in the same slot. Needs a pick: keep -20 LUFS, or a higher target for files.
  - One loud note leaves the slot at about -12 LUFS (Steinway), -14 (Trumpet) and -8 (Cellos); a file is brought to -20.
  - The library's raw files would get -8.08 dB (Steinway 059), -2.32 (Trumpet 005) and -8.13 (Cellos 008) if measured the same way.
  - Bank sounds are levelled to -20 on a whole chord, not one note, so the two are not the same measure.
- Levelling is always on; no switch. Needs a pick if the player should be able to turn it off.
- A saved sound or a state loaded keeps the gains it came with; a file with no stored gain is not measured when it loads, only when a slot takes it.
- A Wavetable slot's file is not levelled; only Sample and Grain are.
- A Grain card lists no kits; a Sample card does. Kits have no Style or Family, and their cells stay empty.
- A preview can start before its file is loaded or measured, so the first preview of a new file may be quiet or silent; keys are ignored while a file loads.
- The list shows every instrument of the catalogue, installed or not. Needs a pick: hide those not installed, or mark them.
- Knob 1 of a Sample or Grain card (its Sample list) clicked with no choice opens the browser on Samples for the card, by mouse and through the MCP server. Its other lists still answer with their choices; Style does not open the browser.
- The unfolded card stays open under the browser; the drawing does not say.
- During a preview, the foot and the card's Undo name the previewed sample, as the Sounds tab's foot names the previewed sound.
- Opened from a card, a click on Sounds or My sounds loads into the card's layer, makes it the Into layer, and the browser becomes the sound's again (Into, Undo, Clear).
- Opened from the sound's name, a click on Samples goes into the layer's first Sample or Grain card, or its first empty slot made a Sample card, and the browser becomes that card's.
- The MCP server's texts for the Samples tab, `browser.for`, `browser.source.<name>` and `browser.family.<name>`: not in WP11; built from the hint line's words.

## Left open by WP09's build, bundle 1 (what a modulated knob shows)

Built nearest the drawings and D444; none blocks the drag.
- The count's room: "+2" is left out where it would come within 3 of the next knob's name or 4 of the card's edge.
  - The drawing put it 0.5 from RESONANCE and called that no room; the 3 is the builder's.
  - Measured in the PanelSnapshot log ("room for +2"): Ladder's Cutoff 8.93 short, Resonance 4.63 short, Drive 0.34 to spare at the card's edge; VA's Level 0.66 short, Detune 3.76 to spare.
- A small knob has no name line, so no count: it shows its largest modulation's ring, and its box lists the rest.
- A source already on a setting through one of the engine's fixed connections counts as "already there", even at 0 %: Velocity dropped on Cutoff will open the box on the fixed row, not make a new one.
- The engine's fixed connections to a layer's loudness (Env 1 and Velocity) ring no knob: they move the voice's level, not the Amp's Level (D425). Their Matrix grid line still reads "can't be a destination here" on a double-click, where the Amp's Level knob itself takes a modulation.
- A setting that does not move under modulation (Unison's voice count, a choice) takes none: no ring, no row, and it will not light during a drag.
- The value in use of the Amp's Level and Pan shows only while the layer has a voice; an LFO's Rate in use shows only with Sync off (a synced rate follows the tempo, not drawn).

## Left open by WP09's build, bundle 2 (the drag)

Built nearest the drawings, D420, D427 and D444.
- A knob the source already moves does not light: its own ring shows it. A drop on it still opens its box (D425). No drawing has the case.
- A very narrow card where some small knob cannot take the source lights nothing (D444: not drawn). Seen in the drag-step-seq picture: Step Seq and the master's Delay very narrow, whose Mode takes nothing.
- The copy's name has 4 of room each side inside its 1 px edge, the builder's measure; "Global LFO 1" makes it 83 wide, "Env 2" keeps the 74.
- questions-6.html?q=4 draws a macro's name dragged with no dotted line; built with q1's line, from the top middle of the name and its grip.
- After a drop the box comes 8 beside the knob's 48 column, its top on the card's, kept inside the window, not under the tabs (D420). The box's own rows still read "25 %" where questions-2.html?q=7 writes "+25 %" in the bar: the box's words are WP06's (D401).
- The hint line's "+25 %" in "Modulation added: ..." and "...: +40 % · drop: modulation" is signed as WP11 writes it; the Matrix's own amounts stay unsigned.
- A press that moves under 5 px is a click; 5 is the two-faces mock-up's, as the drawings give no number.
- Escape during a drag puts the source back; the press still ends with nothing added.

## Left open by WP09's build, bundle 3 (a ring dragged, D445's level)

Built nearest D425 and the paper, by the builder's measure (D449: built, not waiting).
- Where a ring press starts: the 44 knob's body and band to r + 5.3, the first ring to r + 9, the second to r + 12, within 143 degrees of the top. Not taken: the ring's drawn width alone (2.6, too thin to catch), or the whole box outside the body (no room left for the second ring).
- The small knob's ring from 8.9 to 12 from its middle, unless a neighbour's middle is nearer (the small knobs are 20 apart).
- A ring drag moves 180 px for 100 %, 800 with Shift: the kit's own knob rates. A drag that does not move makes no undo step.
- A double-click on a fixed connection's ring does nothing, as a drag does not (D425: its row has no amount).
- D445's target is -11.5 LUFS, the median of 76 styles rounded to 0.1 dB (-11.52). Measured on middle C at full velocity held three seconds, a looped recording going round its loop without its crossfade. The mean is -11.49, so the two agree. Not taken: a note at each instrument's own middle.

## For the builder

A brief for one agent, after the WP10 engine builder has committed chunk 1: it holds the build folder and edits the parameter files now.

Remove the mark only; the code is right. Replace each with one line naming the decision, as the rest of the code does.
- `InterfaceModel.cpp:1748` (D377), `InterfaceModel.h:111` (D385), `ModRoutings.cpp:109` (D393, D401), `ViewState.h:87` (technical).
- `ParameterLayout.cpp:141` (D380, D391), `ParameterLayout.cpp:157` (D401), `PartParameters.cpp:560` (D390), `SlotParameters.cpp:329` (WP06's pick, D379), `SlotParameters.cpp:348` (D391, with chunk 1).
- `SynthAudioProcessor.cpp:1110` (D390).
- `Editor.cpp:381` (D401), `KeysRow.cpp:111` (no hover on lettered controls), `Menu.cpp:234` (D402's rule).
- `PlayStrip.cpp:90`: cite IEC 60268-10 Type I, 20 dB in 1.7 ± 0.3 s.
- `PlayStrip.cpp:193`: D377; the comment's "or kind, or what a search found" goes too.
- `PlayStrip.cpp:356` (D401), `Rack.cpp:2359` (D401), `Rack.cpp:2792` (D379), `Rack.cpp:1661` (the effects row is never compact).
- `Matrix.cpp:349` and `:1500` (D404), `Matrix.cpp:785` (a fold is a head: 4 under it), `Matrix.cpp:1555` (only a host makes such a row).

Fix now, each its own build, check and commit.
- The Matrix's typing box: the knob's box of D394 (`Knob.cpp` 356 to 382: the well, the selection in the panel's orange at 50 %, the lettering's ink, the caret). Check: the panel-typing picture beside a Matrix amount being typed.
- Drift in the LFOs' colour in `Matrix::sourceColour` and `Rack::sourceColour` (D382).
- The Matrix's list and grid scroll thumb as the browser drawing's: 4 wide, 3 in from the right, `--dash`, round 2, at least 20, 4 clear of the top and bottom.
- The Notes screen: 16 voices in four rows of four, rows 14 apart from 14, the columns 22 apart from 14 as now (`Screens.cpp` `dashes`, `mostDashes` 16). Check: the panel-open-a picture shows 16 dashes for Supersaw.
- The filter screen: band-pass, notch, the morphs and the high-pass's resonance peak from the settings (`Screens.cpp` `filter`).
- The delay screen: a synced delay's taps from its Division at the tempo (`Screens.cpp` `taps`; the tempo the Play strip shows).
- FM4, Wavetable, Folder and EQ: their screens from their settings; a type that cannot be drawn truly gets no screen, its knobs taking the room (D381). Check: the panel-screens pictures in both themes.
- Words, tests and pictures: each change keeps "Panel: alignment" and the screens' tests passing; read each new picture in graphite and silver before committing.

Later, not now.
- `Rack.cpp:639`: the outline of a library instrument or the user's file, with WP10 chunk 11.
- `Rack.cpp:2722`: the knob's menu of D402, with TODO 29.
- `Rack.cpp:145`: the values the live record lacks, into WP10 chunk 1 if its builder can still take them.
- The nine questions above, once the user has picked.

The house rules hold: one optimised Debug build per change and only the tests it touches; test programs keep failures off the screen; read each file's whole diff and stage only your own lines; commit on `main` by path with a message file, `git pull --rebase` before each push; `TODO.md` item 42 before and after.
