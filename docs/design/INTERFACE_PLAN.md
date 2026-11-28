# The new interface: implementation plan

Status: 2026-11-28, a plan for the user to read. Nothing is built.
It builds the design the user picked on 2026-11-28 (`docs/research/interface-directions.md`, "The user's picks").
The clickable mock-up of that design is `docs/design/mockups/coolsynth-two-faces.html`.
The look comes last (`docs/research/interface-styles.md`); until then the mock-up's clean dark look.
Line numbers are those of 2026-11-28.

## The design in short

- A Play strip that stays: the sound's name, a live picture of the sound, 8 macros, a second row with Glide, Brightness, Space and Volume.
- Lid closed: a short sound list, one Arp and Chord box for both layers, the keys.
- Lid open: the window grows and the editor appears under the strip.
  - Tabs Layer A, Layer B and Matrix; the other layer as a thin strip to click.
  - A rack of small cards: three sources, three filters or shapers, the amp, the notes. Each has a live drawing and 4 main knobs, and unfolds to the rest.
  - The layer's six effects and the six master effects in a row.
  - A strip of modulation sources with moving scopes, and under it a row with the selected source's own settings.
- Modulation: a source dragged onto a knob adds a ring; a knob's name opens a box with what moves it; the Matrix tab lists every routing, as rows or as a grid.
- The sound browser opens over the whole window from the sound's name.
- The effects row, the modulator row and the keys fold; a folded modulator row shows its editor where the effects are.
- No controller is drawn. Any controller's 8 knobs follow the open card; the MiniLab's own screen stays as an extra.

## What the code already gives

Checked in the code, not assumed.

Every routing is already a host parameter.
- 24 rows per layer of source, destination, amount, via and curve (`makeMatrixGroup`, `src/parameters/v3/PartParameters.cpp` 144), and 8 effect routes per layer (164).
- The engine uses a row once it has a source, a destination and an amount, so adding, changing and removing a routing is writing parameters.
- States, patches and bank files carry the rows today. The Matrix tab needs no format change.

The model already knows every slot and its settings.
- `InterfaceModel::slotsOf` (`src/interface/InterfaceModel.cpp` 511) gives each slot its type and its pages of four settings.
- `openSlot` (1611) and `clickPage` (1699) already make the MiniLab's screen and the CLAP pages follow a clicked slot.
- The browser's lists, the search, the layer actions and the keyboard line are in the model too.

The MiniLab driver needs only eleven calls of the model (`src/interface/MiniLab3Driver.cpp` 185 to 396).
- It keeps working as long as the model keeps those calls.

Undo exists (`src/plugin/ParameterUndoHistory.h`, `performUndoableEdit` in `SynthAudioProcessor.cpp` 1830).
- It restores parameters. Nothing in the panel calls it today.

## What has to be made

A new panel in the old one's place, in one step (the user's choice, over both side by side with a switch).
- `src/plugin/PanelEditor.cpp` is 3547 lines and holds the MiniLab drawing together with things the new panel keeps: the Prefs card, the controller setup card, the learn menu, the save dialog, the on-screen keys.
- The drawing (its knobs, pads, screen and strips) is removed at the start; the kept parts stay and are used by the new panel.
- What that costs: no release until the new panel can browse, edit and play (0.8.0 stays the current release), and the MCP's screen tools, the listening pass and the tests that drive the panel have to be moved over in the first phase instead of the ninth.
- The MiniLab itself keeps working through the model, which still feeds its screen and pads, until phase 8 reshapes that.

A skin layer.
- Every colour, font and knob drawing in one place, so the look can change at the end without touching layout or behaviour.
- The pad colours the MiniLab is sent stay in the model (`InterfaceModel.h` 23); they are the device's, not the panel's.

A knob for the mouse.
- Drag up and down, Shift for fine, double-click to reset, the wheel, a typed value, the value shown while it moves.
- One undo step per drag. Today each step of a knob is its own gesture (`InterfaceModel.cpp` 831), which would leave a hundred undo steps per drag.

Live values for the drawings and the moving dots.
- The engine computes them but nothing hands them to the screen safely.
- The pattern to copy is the engine's `CircuitWatch`: written by the audio side without waiting, free when nobody watches.
- A watch per layer publishes, for the newest sounding voice, the sources' values and each setting's value after modulation.
- Waveforms and filter curves are drawn from the settings on the screen's side; recorded instruments, grains, strings and the 808 need a tap on the layer's output, which does not exist yet.
- The determinism tests must still pass bit for bit with the watch on.

8 macros shared by both layers.
- Today: 4 per layer (`macroCount`, engine `src/synth/v3/Part.h` 56).
- Macros 5 to 8 go after `chaos` in the list of sources, so saved routings keep their meaning.
- Both layers read the same 8 values; the engine keeps them per layer, so its output does not change.
- The bank parser wants exactly four names today (`BankFile.cpp` 639 to 663).
- In the banks only six sounds name layer B's macros (Deep Field, Juno Pad, Supersaw, Tine Clav, Fizz Melody, Sea Pad), all with layer A's names, so they merge into macros 1 to 4. The only bank edit is removing six lines.
- CoolSynth 303 and 808 build against the same engine and need a rebuild.
- Projects and My Sounds saved by 0.8.0 and older are refused from then on (the user's choice, over a migration): they do not load, and the notice says which version saved them.
- Layer B's macros still have to join layer A's when a single sound is loaded into layer B, and on copy, swap and double: the same name shares a knob, another name takes a free one.

## Defaults taken here

Small things set by this plan, for the user to overrule.

- A card's 4 main knobs are the type's own first page of today, not the Mixer page that every generator has first (`InterfaceModel.cpp` 539). The mixer's levels are each card's Level knob.
- The window resizes by dragging its corner and keeps its shape, with one shape for lid closed and one for lid open.
- It opens at the largest size that fits the screen. At 150 % screen scaling a 1080-line screen cannot show the open window at full size.
- The first eight host parameters become the 8 macros; Glide, Brightness, Space and Volume follow as the next four. This follows the pick of 8 macros with the fixed four as a second page.
- Folded rows are remembered per computer, not per sound.

## Phases

Each phase is one or a few review cycles and ends in something to run and judge.
The new panel replaces the old one in phase 1, so CoolSynth is not releasable again until phase 7.

Phase 1: the shell, and the MiniLab drawing gone.
- The old screen, knobs, pads and strips removed from `PanelEditor.cpp`; Prefs, the controller setup, the learn menu, the save dialog and the keys kept.
- The skin layer, the mouse knob, undo and redo on Ctrl+Z and Ctrl+Y, the corner resize.
- A Play strip with the four macros of today, the fixed four and the keys, which fold.
- A plain sound list with the search, from the model, so a sound can be chosen from the first day.
- The MCP's `read_screen` and `click` on the new panel, with the names the listening pass uses kept (`tools/listening-pass/server.py` 71 to 76).
- The tests that drive the panel moved over or rewritten: the snapshot pictures, the mouse browsing, the row clicks, the MCP's text, `tools/uia-check.ps1`.
- To judge: the new panel opens in the app and a DAW, sounds load, its knobs feel right, undo works.
- Tests: one drag is one undo step; reset; a snapshot picture of the new panel.

Phase 2: the Matrix tab.
- The lid, with only the Matrix tab under it.
- Rows with source, amount, target, scaled-by, curve and remove; targets named by the slot's type ("G1 Detune", not "G1 Param 4").
- The connections the engine always makes (envelope 1 to loudness, envelope 2 to the first filter, velocity, the wheel to LFO 1, bend to pitch) shown as rows marked "built in", with their amount where there is one; they cannot be removed or pointed elsewhere (the user's choice, over leaving them out).
- A row that points at a setting its slot no longer has is marked, not hidden.
- The effect routes in the same list; the grid toggle.
- To judge: every routing of every sound is visible and editable for the first time.

Phase 3: the rack.
- Cards from the model's slots: drawing, 4 main knobs, the rest unfolding, the type menu.
- Compact cards: an arrow on each card and on the Sources and Filters rows; a compact card shows its 4 main settings as value bars with name and value inside.
- Layer tabs and the other layer's strip; the effects row with its fold arrow.
- Drawings from the settings only: waveforms of the computed types, filter curves, envelopes.
- A clicked card opens that slot in the model, so a controller's knobs and the MiniLab's screen follow.
- To judge: a whole layer is on one screen.

Phase 4: 8 shared macros.
- The engine, the parameters, the bank parser and the six bank lines, the tests, the first eight host parameters.
- It can split in two: the engine, then the names and loading a sound into layer B.
- The format versions rise here (`processorStateFormatVersion` 17 to 18, `patchFormatVersion` 16 to 17), with no migration: older saves are refused with a notice.
- "Own arp" and anything else that needs a new setting should land in this same change, so the format rises once.
- To judge: every factory sound plays as before (the determinism and level tests); the strip shows 8 macros.

Phase 5: live values.
- The watch in the engine; the moving dots on knobs; the source strip with its scopes; the modulator row with the sequencer's 16 steps; the row's fold and the swap with the effects.
- To judge: the screen moves with the sound, and the determinism tests still pass.

Phase 6: drag to modulate.
- Rings per routing, targets that light up while a source is dragged, the box behind a knob's name with amounts, remove and "show in the matrix".
- To judge: a routing is made by one drag and found again from the knob.

Phase 7: the Play face.
- The live picture of the sound, the short list, the browser over the window (TODO 24 and 27 land here), the Arp and Chord box with each layer's "own arp" switch.
- "Own arp" is a new setting, so it rides on phase 4's format change or needs its own.
- To judge: playing without ever opening the lid.

Phase 8: controllers.
- Pages of 8 for the CLAP remote controls and for learned controllers; the right-click menus of TODO 29; the guided setup of TODO C7 without the MiniLab's knob 5 and main knob.
- The MiniLab fed from the same model.
- To judge: the MiniLab, the Circuit and a plain keyboard each get the open card on their knobs.

Phase 9: everything reachable.
- The MCP's screen text and click names for every part of the new panel.
- Names for Narrator and UI Automation on every card, row and tab (TODO 31).

Phase 10: the papers.
- `docs/interface-v3.md` replaced by the new interface's specification, the README's panel chapter rewritten, the release that ends the gap since 0.8.0.

Phase 11: the look.
- Inside the skin layer only.
- The look is picked (`docs/research/interface-styles.md`, "The user's picks"): our own etched panel exactly as look 5 of `docs/design/mockups/coolsynth-styles.html` draws it, with colour only in the tags, the little screens and the rings, and a silver light theme; `docs/design/mockups/coolsynth-etched-colour.html` shows it.
- The knobs are the plain ones of that drawing, with tick marks and a pointer. A setting's value shows as a hairline along the tips of the tick marks, brighter up to the pointer, in the lettering's colour; a macro's own knob has it in the macro's colour (`docs/design/mockups/coolsynth-etched-arcs.html`).
- Prefs gets a switch to turn the value marks off.

## To ask the user, by the phase it blocks

Answered on 2026-11-28.
- The new panel replaces the old one in one step.
- The Matrix shows the engine's fixed connections, marked "built in".
- Saves from 0.8.0 and older are refused; no migration.

Before phase 4.
- A single sound loaded into layer B when its macros do not match layer A's and fewer than four knobs are free.

Before phase 7.
- Whether the Play face's arp writes into both layers' arps or is a set of its own, and what "own arp" is for sounds whose two arps already differ.

Before phase 8.
- What a plain controller's page knob and pads do once there are no MiniLab sections.

## Risks

- The lid changes the plugin window's size; each DAW has to accept that. To be tried in phase 2 in Live, Bitwig, FL and Reaper.
- Undo restores settings only: macro names and which sound a layer holds are not undone, and loading a sound clears the history.
- Effect routes belong to a layer but reach the master effects, with only 8 per layer.
- The old panel redraws everything 30 times a second; moving scopes need each part redrawn on its own.
- Some tests find parts of the panel by position (`tests/InterfaceModelTests.cpp` 1542, `tests/V3BankTests.cpp` 212) and break when the panel changes.
- Replacing in one step leaves `main` without a releasable CoolSynth from phase 1 to phase 7; a fix for 0.8.0 in that time would need its own way out.
- Refusing older saves ends every project and My Sound made so far, the user's and the two testers'; a sound worth keeping has to be rebuilt or added to a bank file before phase 4.
