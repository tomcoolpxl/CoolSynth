# The old panel against the new one: what was carried over, read at commit 75cddb7

Everything a player could do or see with the 0.8.0 panel, or with a controller through `InterfaceModel`, and where it stands on the new panel of D375.
Read from the code at 75cddb7 and from the tag `v0.8.0` (`git show v0.8.0:src/plugin/PanelEditor.cpp`, 3547 lines). Nothing was built or run.
Preferences is left out: the lead answered it (D399).
Line numbers are those of 75cddb7 unless a line says `v0.8.0`.

## Lost, no plan found

The Pitch and Mod strips.
- What it did: a bend wheel that springs back and a mod wheel, dragged with the mouse, for a keyboard without wheels. Built in D373 for the colleague who plays from a Novation Circuit; in the 0.8.0 release notes.
- Where it was: `v0.8.0:src/plugin/PanelEditor.cpp` 2854 (drawn), 3013 (`setStrip`), 2581 (the MCP's `strip.pitch`, `strip.mod`); `docs/interface-v3.md` section 2.
- Absent now: no pitch bend or mod wheel is sent from anywhere in `src/plugin/panel/`; WP04-shell.md 17 dropped its test "because what they tested is gone" and 147 lists `strip.pitch` and `strip.mod` with nothing to point at.
- README 93 still tells players to drag them.

The layer actions: copy A to B, copy B to A, swap A and B, double, an octave lower or higher on the other layer, solo.
- What it did: a right click on a layer's panel opened them; Home's Layers page offered them on the main knob (D196).
- Where it was: `src/interface/InterfaceModel.cpp` 628-653 (still there); the menu in `v0.8.0:src/plugin/PanelEditor.cpp` 3088-3115.
- Absent now: no file in `src/plugin/panel/` calls `doLayerAction`, `copyLayer`, `swapLayers`, `doubleLayer`, `octaveLayer` or `setSoloLayer`.
- Left: a controller can still reach them (knob 5 to the Layers page, then the main knob); the sound list then shows the actions as rows (`SoundList.cpp` 238).
- TODO 29 plans slot Copy, Paste and Swap with, and copying a layer between two CoolSynths, not these.
- README 38 still says "Right-click a layer on the screen to copy, swap or double it".

Layer Balance, Detune and Spread.
- What it did: knobs 1, 2 and 4 of Home's Layers page (D196), the mix between the layers, cents between them, A left and B right.
- Where it was: `InterfaceModel.cpp` 705-711; the parameters `part.balance`, `part.detune`, `part.spread` (`PartParameters.cpp` 346-358).
- Absent now: no file in `src/plugin/panel/` names them; `MainKnobs.cpp` gives the Amp card Level, Pan, Pitch, Velocity only.
- Left: a controller's Layers page and the host's automation.

The Layer A, Layer B and Effects volume faders.
- What it did: faders 1 to 3 (D184), volumes over the sound as designed, kept across sounds.
- Where it was: `InterfaceModel.cpp` 1099-1115; drawn at `v0.8.0:src/plugin/PanelEditor.cpp` 2060-2090.
- Absent now: `volumeA`, `volumeB` and `volumeFx` appear in no panel file; the Play strip's Volume knob binds `volumeMaster` alone (`PlayStrip.cpp` 319).
- Left: a controller's faders 1 to 3, the MiniLab's, the host. Their level is shown nowhere, so a fader left low on a controller silences a layer with no sign on screen.

The Master boost above 0 dB.
- What it did: the Master fader's last quarter was up to +12 dB more (D225, D228).
- Where it was: `InterfaceModel.cpp` 1124-1172; `v0.8.0:src/plugin/PanelEditor.cpp` 2070.
- Absent now: the Volume knob is `volumeMaster` only, whose top is 0 dB; `masterBoost` is in no panel file and its value is not shown.
- Left: a controller's fader 4, whose throw still carries the boost (`moveFaderFromController`, 1160).
- README 83 still says "push the Master fader past its 0 dB mark, on the screen".

Stop: every sound off, tails too.
- What it did: pad 5 (D212).
- Where it was: `InterfaceModel.cpp` 1597 (`requestPanic`).
- Absent now: no panel file calls `requestPanic`.
- Left: a controller's pad 5.

Hold, Oct - and Oct +.
- What it did: for whoever has no MiniLab (D184, D192): Hold held notes like a sustain pedal or latched a running arp; Oct -/+ moved the screen's keys by octaves.
- Where it was: `InterfaceModel.cpp` 371-382; `v0.8.0:src/plugin/PanelEditor.cpp` 2167-2169.
- Absent now: nothing calls `toggleHold` or `shiftOctave`; `KeysRow.cpp` 288 still reads `octaveShift()`, which stays 0. The screen's keys cover C2 to B6.

The layer screen's info row and the CPU's colours.
- What it did: the layer mode ("STACK", "VELOCITY 64"), the tempo, "N of M voices", SOLO or MUTED beside a layer, the CPU amber from 60 % and red from 90 % (D191, D195).
- Where it was: `v0.8.0:src/plugin/PanelEditor.cpp` 3244, 3283-3290; `InterfaceModel.cpp` 476 (`layerModeText`).
- Absent now: the Play strip has the tempo and the CPU (`PlayStrip.cpp` 134-143), the CPU always in the dim lettering; `layerModeText`, `voicesPlaying` and `soloLayer` are in no panel file. The room line reads "2 layers" (`PlayStrip.cpp` 343).
- The layer mode, the velocity split and fade, the layer's key and velocity ranges, its Fine and its effects send never had a control on either panel; only the mode was shown.

The instrument-loading glow.
- What it did: while a sampled instrument was read in, Home glowed and the screen said so (D154, D156).
- Where it was: `InterfaceModel.cpp` 1915-1922; `v0.8.0:src/plugin/PanelEditor.cpp` 2792.
- Absent now: `loadingInstrument` and `loadingGlow` are in no panel file. The keys still wait in the engine; the player sees nothing.

Dimmed knobs that do nothing now.
- What it did: a faint ring and the reason ("arp off", "B empty", "solo", "layer empty"), still turnable (D201).
- Where it was: `InterfaceModel.cpp` 778-809; `v0.8.0:src/plugin/PanelEditor.cpp` 2764.
- Absent now: the cards and the Play strip do not read `KnobView::idle`. WP10-proposals.md 84 proposes paling the Euclidean numbers only, not picked.

A layer's own arp: its on switch, Latch, Chance and the chord's Learn.
- What it did: Home's Arp, Groove and Chord pages edited the arp the layer in view plays (D380).
- Where it was: `InterfaceModel.cpp` 682-689.
- Absent now: the Notes card's "7 more" is Rate, Pattern, Octaves, Gate, Swing, Chord, Strum (`MainKnobs.cpp` 226-228), with no on switch, Latch, Chance or Learn. The planned Arp and Chord box is the sound's arp (WP10-proposals.md, D380); nothing names the layer's own.
- Left: a controller's Arp, Groove and Chord pages.

MIDI learn from the panel for the main knob, knob 5, faders 1 to 3 and the pads.
- What it did: a right click on each of them on the old panel learned a control for that place.
- Where it was: `v0.8.0:src/plugin/PanelEditor.cpp` 2022, 2050, 2087, 2117.
- Absent now: the new panel's learn menus are on the 8 macros, Glide, Brightness, Space and Volume only (`PlayStrip.cpp` 186-207, `PanelEditor.cpp` 835-931). The other places are learned only through the setup card's step by step.
- The setup card still says "Right-click a knob, fader or pad on the panel to learn just that one" (`PanelEditor.cpp` 236).

A mark of where a controller's knobs are.
- What it did: the trail (`Neon Brass › Shape › ◎ P1 Ladder › 5 Filter`), the page tabs and the outlined slot showed what knobs 1 to 4 and knob 5 were on.
- Where it was: `InterfaceModel.cpp` 1848 (`trail`), `docs/interface-v3.md` section 3.
- Absent now: a clicked card puts a controller's knobs on it (`Rack.cpp` 2647-2669), but no card, tab or line shows that, nor which page of it knob 5 has reached; `trail`, `pageIndexOf` and `currentPage` are in no panel file.
- WP11 plans that the knobs follow the open card; how the panel shows it is not named.

## Not in the panel yet, planned

The sound's arp switch, Latch, Chance, the chord's Learn and the arp's other ten settings.
- WP10, the Arp and Chord box: D390, D392, D395, `WP10-proposals.md` 56-81. The Play strip's place for its button is empty (`PlayStrip.cpp` 32).

Your own samples and kits in a Sample slot from the mouse.
- Old: the slot's first knob turned past the instruments into the User folder's files and folders, a press loaded one (D207, `InterfaceModel.cpp` 883-901).
- Now the card's Sample chooser lists the parameter's instruments only (`Rack.cpp` 2814-2824); the user's files are reached only by a controller's knob.
- Planned: the one browser for sounds and samples, D390 ("the Sample and Grain cards' chooser, which is the one browser"), TODO 26 and 27, WP10 in INTERFACE_PLAN.md 68.
- README 87 still says to turn the first knob.

Choosing which layer a sound loads into.
- Old: Pad 1 pressed again, "Part A" in the screen's header, or a layer's sound name clicked (D185, D189, D226).
- Now the list loads into the model's layer, which only a click on a card of that layer changes (`InterfaceModel.cpp` 1669).
- Planned: "Load into A or B" on a list row, TODO 29 (D235), in WP11's right-click menus; D402 drew it, not built.

MIDI learn on a card's knobs.
- Old: knobs 1 to 4 could tie a control to the setting they showed on any section page.
- Now `Rack.cpp` 2580: "a card's knob's right click; the Play strip's learns, here nothing".
- Planned: TODO 29's knob menu (Reset, Enter value, Learn), WP11.

What a controller's page knob, main knob and pads do now.
- WP11: INTERFACE_PLAN.md 79, D375, D390 ("Waiting for package 11"). The MiniLab fed from the same model and pages of 8 for learned controllers, INTERFACE_PLAN.md 159-161.

The controller setup card in the new look and words.
- D403: "It gets its own drawing, from an inventory of its code, before it is reworded."

Screen readers on every part.
- WP12, TODO 31. The new knobs, tabs and buttons have accessibility handlers; the rows and cards were not checked.

The papers.
- WP13: `docs/interface-v3.md` replaced and the README's panel chapter rewritten. Stale now: README 38, 83, 87, 93 and 111 ("the pads open the sections").

## Changed on purpose

- The drawn controller: main knob, pads, knobs 1 to 8, four faders, Shift, Hold and Oct, the two screens. Removed by D375, in WP04.
- The sections Sound, Shape, Motion and Effects, their map, the type list and the trail. Replaced by the layer tabs' cards, the effects row and the modulator row (D375; WP06, WP08), the type menu on a card (WP06, D402).
- Home's live pages. The macros moved to the Play strip, 8 shared by both layers (D375, D380); the Amp page to the Amp card (D379); the Voice page and part of the arp to the Notes card (WP06); the rest of the arp to WP10's box.
- The Mixer page of D373. Gone with WP06; each card's Level knob does its job (INTERFACE_PLAN.md 87).
- The layer screen's clickable chain. Replaced by the live picture's glass, the tabs and the other layer's box (D375; WP04, WP05).
- The number keys 1 to 8 as pads: WP04-shell.md 85 ("the pad numbers go away"). Left and right as the main knob went with them, unstated (`v0.8.0:src/plugin/PanelEditor.cpp` 3420-3421).
- The recorder's pads 5 to 7 (Play, Record): placeholders that said "comes later"; the recorder is not chosen (TODO 12, D215).
- The old MCP names `screen.N`, `card.N`, `pad.N`, `knob.N`, `fader.N`, `hold`, `octave.*`, `strip.*`: WP04-shell.md 147.
- The old Options menu, `PanelEditor::showOptions`: replaced by Preferences (D174, D185, D197, D399); it had no caller left (TODO 42) and is removed (TODO 55).
- Saves from 0.8.0 and older are refused, with no migration: D375.

## Carried over

- The sound list: rooms, Show by kind and by room, the search (Ctrl+F), the Back row, a right click back (`SoundList.cpp` 49), the wheel, up, down, Page Up and Down, Home, End, Enter, Escape, Backspace (`PanelEditor.cpp` 809-816), the engine pills, the A+B notice.
  - The rows above the rooms with new words: "Undo: back to … (edited)" for the edit recall (D225), "Clear layer A" for the empty layer (D194), `InterfaceModel.cpp` 1821-1823.
- The macros, now 8, with the sound's own names; Glide, Brightness and Space; the Master volume as the Volume knob.
- The tempo, the CPU reading and its click to Preferences (D399).
- The Amp page's four on the Amp card; the Voice page on the Notes card; Rate, Pattern, Octaves, Gate, Swing, Chord and Strum under the Notes card's "7 more".
- Every slot's settings on its card, its type from the card's menu, the envelopes and LFOs in the modulator row.
- The screen's keys, five octaves, the line over the player's keyboard, its fold.
- The hint line under the mouse, the hand cursor, a lit hover.
- A knob: drag, Shift for fine, the wheel, a typed value, a double-click to reset, its value while it moves.
- MIDI learn and Remove mapping on the macros, Glide, Brightness, Space and Volume; the controller setup card (known controllers, step by step, Forget all, the MiniLab driver on or off).
- Preferences, every row, and Save sound in it (D399).
- The app alone: Audio and MIDI settings, the MCP server, the multi-core and velocity choices, the fader volumes saved once a fader moves (`CoolSynthStandaloneApp.cpp` 93-111).
- The MiniLab's own screen, pads, lights and pop-ups (`MiniLab3Driver.cpp`), the CLAP's remote pages following the model (`RemoteControlPages.cpp`).
- Host parameters: the macros first, then Glide, Brightness, Space and Volume.

## A controller's places today

The places and their names are in `src/midi/ControllerMap.cpp` 15-42; `src/interface/ControllerInput.cpp` 69-135 passes them to `InterfaceModel`. The guided setup asks for all of them (`PanelEditor.cpp` 327-330).

Main knob, its one-step buttons ("Main knob, one step left", "right").
- In the model: `turnMain`, the cursor of the list, of a slot's type list, of the section's slots, or of the Layers page's actions.
- On the new panel: in the rooms and sounds the closed lid's list follows it. In a section it moves the controller's knobs to another slot and nothing on the panel shows which.

Main knob press.
- In the model: `pressMain`, opens a room, loads a sound, opens a slot's type list, does a layer action.
- On the new panel: a load and a room show in the list; a type list shows in the list's place with the lid closed only.

Back.
- In the model: `back`, one level up.
- On the new panel: the list follows; it also takes a section back to Home, which brings the list back.

Shift.
- In the model: held, a controller's knobs move in fine steps.
- On the new panel: still that; the panel's own fine is the computer's Shift on a drag.

Knobs 1 to 4.
- In the model: the four of the page in view, Home's live page (Macros 1 to 4 at first) or the clicked card's page.
- On the new panel: on Home's Macros page they match the Play strip's macros 1 to 4; elsewhere they move a card's settings with no mark of which.

Knob 5 (pages).
- In the model: `turnPageKnob`, Home's eight live pages (Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers, Amp) or the card's pages, its four main knobs then the rest in fours.
- On the new panel: no page is shown. The Layers, Arp, Groove and Chord pages reach settings the mouse cannot (see "Lost").

Knob 6 (Glide), knob 7 (Brightness), knob 8 (Space).
- In the model: the layer in view's Glide, the sound's Brightness and Space.
- On the new panel: the same as the Play strip's Glide, Brightness and Space knobs. Glide follows the model's layer, which a card click sets.

Fader 1 (layer A), fader 2 (layer B), fader 3 (effects).
- In the model: `volumeA`, `volumeB`, `volumeFx`.
- On the new panel: no control and no display.

Fader 4 (master).
- In the model: `volumeMaster`, then up to +12 dB of boost in the top fifth of its throw (D228).
- On the new panel: the Volume knob follows up to 0 dB; the boost is not shown.

Pad 1 (Home).
- In the model: Home; pressed again in Home, the other layer.
- On the new panel: the list comes back after a section; the layer switch changes where sounds load and which layer's Glide shows, with no sign on screen.

Pad 2 (Sound), pad 3 (Shape), pad 4 (Motion), pad 8 (Effects).
- In the model: the old sections, the lit pad pressed again moving to the next slot.
- On the new panel: the names are the old sections'. The controller's knobs go to that section's slot, the rack does not follow, and the closed lid's sound list goes empty (`InterfaceModel.cpp` 1805, `SoundList.cpp` 354).

Pad 5 (Stop).
- In the model: every sound off (`requestPanic`).
- On the new panel: still works; nothing on screen does it.

Pad 6 (Play), pad 7 (Record).
- In the model: nothing but a "comes later" pop-up on the MiniLab (`InterfaceModel.cpp` 1605).
- On the new panel: nothing.

## Could not settle by reading

- After a click on a source, filter or effect card the model is in a section, so with the lid closed again the sound list reads empty until By room or By kind is clicked (`Rack.cpp` 2668, `InterfaceModel.cpp` 1805, `Board.cpp` 278-289 does not go Home). Read, not seen in the app.
- A click on a card of layer B makes the list load into layer B from then on and binds Glide to B (`InterfaceModel.cpp` 1669, `PlayStrip.cpp` 315); whether anything on screen says so was not found.
- What a card's Sample knob reads when the slot plays a file of the user's own: the old knob named the file (`InterfaceModel.cpp` 824-831); the card prints the parameter's text. Not run.
- Whether WP10's Arp and Chord box will edit a layer's own arp while its Own arp is on: no package says.
- Whether the knob's value while moving looks as the old disc did (D183): the kit draws a number (`Knob.cpp` 183-186); not seen.
- Screen readers on the rows, cards and Matrix: `tools/uia-check.ps1` was not run.
