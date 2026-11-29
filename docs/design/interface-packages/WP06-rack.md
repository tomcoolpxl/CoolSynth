# WP06: the rack

WP05 is built and checked, so this can start.
Built by an agent on 2026-11-29 (commits af6e814 to e486745): the rows and cards (`src/plugin/panel/Rack.*`), the table of main knobs (`MainKnobs.*`), the tests "Panel: the rack", "Panel: the rack, worked" and "MCP server: the rack". Later commits: 74edc53 (the knob's box placed) and f4c2471 (a pan reads "0.00", a source's Fine "0.0 ct").
- Checked by the lead session from the pictures and the tests only (2026-11-29): the five pictures looked at beside the drawing, the touched tests rerun (a frame of a layer tab with one knob moving 4.3 ms of 5). Not tried in the running app or a host, and not with the mouse: a press on a card's knob putting the model on that slot runs only through a real mouse.
  - The lead asked for the compact bars' lettering to be changed and was wrong: the etched look letters them bold, in capitals, with an amber value, as built. In the drawing itself a long name and its value meet (Resonance and "10%"); with a sound's real values five of Supersaw's bars do. How a bar gives way is the user's.
  - Still raw: G2's and G3's Combine Amount reads "0.0000000".
- Beyond the wording: a section's kept image lands on whole screen pixels (a row at 46 below the editor fell between two at 175 % and was resampled, three times as slow), and the editor leaves out what the rows cover (a frame of a layer tab 13.8 ms, then 3.9).
- Beyond the wording: a card's knob is 56 wide about the drawing's middle, so a number like "12.00 kHz" is not cut off; a choice's knob steps (`Knob::steps`); a band starts from the middle only on a setting as far below 0 as above.
- A crowded effects row (21 of 139 factory sounds fill more than two effects in a layer's row): as built the cards share the room and drop their screen and the knobs that do not fit. The user's own design replaces that and is approved (D382, `docs/design/mockups/coolsynth-etched-effects-row.html`): a card in three sizes, the row stepping the card touched longest ago down, a pin. Not built yet.
- The user's picks after the build (2026-11-29): a compact bar's name is cut with an ellipsis where it would meet its value; the seven little screens are the etched drawing's shapes moved by the settings (`Screens.*`); a source's Pan and Fine, the layer's pan and the Combine Amount read as words, not raw numbers.
- The other 31 little screens (D381): each drawn from its slot's settings, at its starting settings the approved page's picture within a pixel; Sample and Grain show the factory recording's outline once the engine has made it. FM4, Wavetable, Folder and EQ keep the page's still picture (GAP D381), as do Sample and Grain on a library instrument or a file.
- A controller's knobs follow the clicked card: a slot's pages are the card's four main knobs, then the rest in fours as unfolded, each named after its first setting (`InterfaceModel::slotsOf` from `MainKnobs`). The Mixer page is gone. The Amp card opens Home's Amp page (its four: Level, Pan, Pitch, Velocity), the Notes card Home's Voice page (GAP (WP06 question)).
- D383: a card letters a long knob name short (Pick Pos, Op 2 Lvl, CP/MA Lvl, from `mainKnobs::shortNames`); the hint line and a controller keep the whole name. The names still too long are listed below.
The facts under "Found out" were gathered first; the build follows "What to build" below them.
Where the drawing does not show something, do not draw it yourself: build the plainest thing that works, mark it "GAP (WP06 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

The measure is `docs/design/mockups/coolsynth-etched-window.html`, its states "Lid open", "A card unfolded, a knob's box" and "Compact and folded".
`docs/design/mockups/coolsynth-two-faces.html` is the measure for behaviour, and for what the etched drawing leaves out.

## What it is for

The layer tabs get their cards: three sources and the amp, three filters or shapers and the notes, the effects row.
A card has a small drawing, 4 main knobs and the rest of its settings unfolding; cards can be compact; rows fold.
A clicked card opens that slot in the model, so a controller's knobs and the MiniLab's screen follow.

## Found out: today's pages, type by type

How pages are made today (`src/interface/InterfaceModel.cpp` 511 to 565).
- A type's settings, in its own order, are cut into pages of 4; a page is named after its first setting.
- A generator gets a Mixer page first (the other generators' levels and the layer's), a Mix page last (Level, Pan, Octave, Fine) and, on G2 and G3, a Link page (Combine, Amount).
- Every generator also has Semitone and Key Track, which no page shows today.
- Layer effects (I1 to I6) and master effects (F1 to F6) share one table of 14 types.

Generators, with the first page that is the type's own.
- VA, 8 settings: Shape, Pulse Width, Unison, Detune. The drawing shows Shape, Unison, Detune, Level.
- Noise, 6: Type, Tone, Resonance, Chip Mode. Two of the four are choices.
- FM2, 6: Ratio, Fine, Index, Feedback.
- FM4, 12: Algorithm, Op 2 Ratio, Op 3 Ratio, Op 4 Ratio. A choice; the operators' levels are on the second page.
- Wavetable, 6: Table, Position, Unison, Detune. A choice and a stepped count.
- String, 6: Decay, Damping, Pick, Pick Position.
- Modal, 6: Material, Decay, Hardness, Strike Pos.
- Sample, 12: Sample, Start, Loop, Loop Start. The first is a file chooser, the third a switch.
- Grain, 8: Sample, Position, Scan, Size. The first chooses a sample.
- Chip, 12: Chip, Wave, Duty, Table. Three choices.
- Kick, 12: Model, Decay, Punch, Punch Time. A choice.
- TB-303, 7: Waveform, Cutoff, Resonance, Env Mod. Decay and Accent are on the second page.
- 808 Drums, 12: BD Level, BD Tone, BD Decay, LT/LC Level. A kit: one instrument and a part of another.
- 808 Metal, 12: CB Level, CY Level, CY Tone, CY Decay. A kit: the hats are on the second page.
- 808 Snare & Clap, 11: SD Level, SD Tone, SD Snappy, CP/MA Level. A kit.

Processors.
- Ladder, 8: Cutoff, Resonance, Drive, Key Track. The drawing shows Cutoff, Resonance, Mode, Drive.
- SVF, 8: Cutoff, Resonance, Drive, Key Track. The drawing shows Cutoff, Resonance, Mode, Drive.
- Crusher, 3: Bits, Rate, Mix.
- Folder, 3: Drive, Symmetry, Mix.
- Drive, 4: Drive, Curve, Tone, Mix. Curve is a choice.
- Formant, 4: Vowel, Size, Resonance, Mix.
- Comb, 6: Tune, Feedback, Damping, Key Track. Mix is on the second page.

Effects, the same for a layer's and the master's.
- Drive, 2: Amount, Mix.
- LoFi, 8: Wow, Flutter, Hiss, Crackle. Bits, Rate and Mix are on the second page.
- Phaser, 2: Rate, Depth.
- Flanger, 4: Rate, Depth, Feedback, Mix.
- Chorus, 3: Rate, Depth, Mix.
- Delay, 6: Time, Feedback, Mix, Sync. Sync is a switch; the drawing shows Time, Feedback, Mix, Mode.
- Reverb, 7: Size, Damping, Mix, Pre-Delay. The drawing shows Shimmer in Pre-Delay's place.
- Compressor, 2: Amount, Mix.
- EQ, 3: Low, Tilt, High.
- Pump, 3: Depth, Division, Release. Division is a choice.
- Grain, 8: Size, Density, Position, Spray. Mix is on the second page.
- Room, 4: Size, Damping, Width, Mix.
- Pitch, 11: Pitch, Fine, Spread, Mix.
- Stutter, 12: Interval, Offset, Chance, Hold. Three are choices or a switch.

Where "the type's own first page" does not give four main knobs.
- Fewer than four settings in all: Crusher, Folder, the effects Drive, Phaser, Chorus, Compressor, EQ, Pump.
- A choice or a switch among the four: Noise, FM4, Wavetable, Chip, Kick, the processor Drive, Delay, Stutter; VA's Unison is a stepped count.
- A file or sample chooser among the four: Sample, Grain.
- Plainly not the main four: FM4 (no operator level), the three 808 kits.
- The drawing itself picks other knobs than the first page for all five types it draws (VA, Ladder, SVF, Delay, Reverb), and draws a choice (Mode, Unison) as a knob.

## Found out: what the drawing shows

An open card.
- 292 wide in a slot 114 high; a header 26 high (the compact arrow, the tag, the name, a lamp, "N more" at the right); under it the little screen, 68 by 70, and 4 knobs of 44.
- No type menu is drawn: the name is plain text. The two-faces mock-up shows the name with an arrow opening a type list (without 808 Metal and 808 Snare & Clap, Off last).
- The little screens are fixed paths, one each for VA (a saw), SVF (a high-pass), Ladder (a low-pass), Delay (taps), Reverb (a decay), the Amp (an envelope) and Notes (eight dashes). The two-faces mock-up draws the filter from its mode and VA from its shape.
- No drawing exists for any other type: 14 generators, 5 processors and 12 effects have no little screen in any mock-up, and the kit draws only a screen's glass.

An unfolded card.
- It lies over its slot with a crisp shadow, its header reads "Less", and under a line the rest of the settings stand in rows of 4 knobs, indented to sit under the main four.
- VA unfolded shows its 8 own settings and Pan, Octave, Fine: no Mixer page, no Semitone, Key Track or Link.
- A knob's box: 320 wide, the setting's name with its slot, the value, one row per routing (source, amount bar, remove; "built in" for an engine connection), "Show in the matrix" and "Reset".

A compact card.
- 54 high: the arrow, tag and name at the left, a grid of 2 by 2 bars at the right, each with its name, its value and a thin line for a routing. The bars fill from the left even for Pan and Pitch.

An empty slot.
- In the rack rows a dashed box with the tag and "+ Add a source" or "+ Add a filter or shaper"; in the effects row a tile 44 wide with the tag and "+".

The Amp and Notes cards.
- Amp: named "Env 1", knobs Level, Pan, Pitch, Velocity. The drawing does not say which settings these are; the layer's level, pan and transpose and the envelope's velocity are the candidates.
- Notes: named "Voices", knobs Mode, Voices, Glide, Bend (today's Voice page), "7 more" (the arp's Rate, Pattern, Octaves, Gate, Swing, and Chord, Strum), with "Own arp" in the header in the two-faces mock-up only.

## Found out: colours for sources

- The engine's sources in order: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1 to 3, LFO 1, LFO 2, GLFO 1, GLFO 2, Global Env, Step, Macro 1 to 4, Mod Wheel, Pitch Bend, Expression, Chaos.
- With a colour in the drawing and the kit: macros 1 to 3, macro 4 (a stand-in), the envelopes' one colour, the LFOs' one colour (Step and Chaos take it too).
- In the lettering's colour in the drawing: Velocity, Key, "Pressure", "Random", Mod Wheel. "Pressure" and "Random" do not say which engine source they are.
- Without a chip in the drawing at all: Release Velocity, MPE Slide, Drift, Pitch Bend, Expression. Macros 5 to 8 come with WP07.

## Found out: what a card calls

- `InterfaceModel::openSlot(layer, section, slot)` puts the model on a slot. A second call on the slot already open opens the type list on the MiniLab's screen.
- `InterfaceModel::setSlotType(layer, section, slot, typeIndex)` sets a type with its defaults as one undo step and resets the slot's page.
- A controller's knobs 1 to 4 show the slot's remembered page, which starts at the Mixer page for a generator, not at the card's four main knobs.
- The MCP's `set_slot_type` sets the parameters itself and does not go through the model; the structure epoch still moves.
- `ViewState::rowCards` counts empty slots as cards, so a row is compact only when its empty slots are marked too; the drawing lowers empty slots with the filled ones. This package tells `ViewState` which slots are filled.

## Picked by the user on 2026-11-29

- The 4 main knobs: the lead proposes a four for every type on one page and the user corrects it: `WP06-main-knobs.md`.
  - Approved whole on 2026-11-29. Still to build from it, after package 7: a click on a card puts a controller's knobs 1 to 4 on that card's four main knobs, in the card's order, and turning the page on the controller goes through the rest in rows of four as the unfolded card shows them (`InterfaceModel`'s pages for a slot, which this package left as they were).
- The little screens: this package builds the seven the mock-ups draw and leaves the others as plain dark glass; the lead draws a proposal for each of the 31 on a mock-up page, and they are built after the user has approved them.
  - Approved, all 31, on 2026-11-29: `docs/design/mockups/coolsynth-etched-screens.html` is the look.
  - Then decided (D381): a screen is a true picture or it is not there. To build after package 7: each type's screen is drawn from its slot's settings, as the seven are, and is the page's picture at the type's starting settings; a turned knob moves it. Sample and Grain show the recording they play, with its start, loop and position marks. A type for which no true picture can be made gets no screen, and its knobs take the room: say which, and why, before building those cards differently.

## Names too long for their knob (GAP D383)

Measured by the test "Every knob's name in a card's lettering" over all 393 knob names of every type, the Amp and Notes: a name's room is the way to the name, little screen or card edge beside it, both sides, less 1.95.
No main knob's name meets anything now that String, FM4 and 808 Snare & Clap have their short names; FM4's "Algorithm" (52.0 wide) clears the little screen by about 2.
The unfolded card's further knobs whose names meet a neighbour, for the lead to propose short names to the user (width, then room, in design pixels):
- String: Release Damp, 67.0 in 47.3; Excitation, 51.5 in 31.8 (beside Release Damp).
- Modal: Release Damp, 67.0 in 57.8; Damping, 41.0 in 31.8 (beside Release Damp).
- 808 Drums: LT/LC Level, 51.9 in 40.4; LT/LC Tuning, 58.3 in 40.8; MT/MC Level, 57.9 in 40.4; MT/MC Tuning, 64.3 in 43.2; HT/HC Level, 55.6 in 34.4; HT/HC Tuning, 62.0 in 43.2; RS/CL Level, 54.8 in 36.8.
- 808 Snare & Clap: Snappy Decay, 65.9 in 56.2; CP Decay, 42.5 in 32.9 (beside Snappy Decay).

The user's short names for them (D385), to build: Rel Damp; Snap Decay; LT/LC Lvl and LT/LC Tune, the same for MT/MC and HT/HC; RS/CL Lvl. Excitation, Damping and CP Decay keep their names. A pair that still meets when measured goes back to the user.

## Read first

- `docs/design/interface-packages/README.md`: the rules, and how a drawing is measured (one CSS pixel on one device pixel).
- `docs/design/INTERFACE_ARCHITECTURE.md`, all of it.
- The two mock-ups named at the top, and `docs/design/mockups/coolsynth-styles.html`, whose `knob`, `disp`, `bar`, `chip` and `arc` functions draw the cards' parts.
- WP04 and WP05 as built: `src/plugin/panel/` (`Board`, `Parts.h`, `Editor`, `Matrix` and its amount bar, `PlayStrip`, `UiMap`), `src/ui/controls/Knob.*`, `src/ui/kit/`, and what their checks found in `WP04-shell.md` and `WP05-lid-and-matrix.md`.
- `src/interface/InterfaceModel.h` (`slotsOf`, `openSlot`, `openSlotOf`, `setSlotType`), `src/interface/ModRoutings.h` (`movers`), `src/interface/ViewState.h`.
- `docs/design/interface-packages/WP06-main-knobs.md`: the four main knobs of every type, a proposal the user is correcting. Build it as a table of data in one place, so a corrected line is one changed line.

## What to build

`ViewState`.
- It is told which slots of each layer are filled (the board tells it on "look again"). A row is compact when every filled card of it is compact, and the empty slots lower with them, as the drawing has it.
- The heights test in `tests/PanelModelTests.cpp` follows; the compact and folded state of the drawing stays 717.

The layer tabs.
- Layer A and Layer B show that layer's rack in the place WP05 left bare: the row of sources (G1 to G3 and the Amp card), the row of filters and shapers (P1 to P3 and the Notes card), the effects row (the layer's I1 to I6 and the master's F1 to F6), each with what the drawing prints beside it.
- The source strip and the modulator row under them are WP08: their places stay bare ground at the heights the drawing gives them, so the window's height does not change.
- The effects row folds to its line and back (`ViewState::effectsFolded`), as the "Compact and folded" state draws it; the window's height follows through the path the lid uses.

A card, open.
- As drawn: the header (the compact arrow, the tag in its kind's colour, the name, the lamp, "N more"), the little screen, 4 knobs.
- The knobs are WP04's `Knob` at 44, bound to the settings the table names; a choice is a knob that steps through its choices and shows the choice's name; a place the table leaves empty shows nothing.
  - A file chooser among the four (Sample, Grain) is not drawn anywhere: the plainest thing that works, as a gap.
- The little screen: the seven the mock-ups draw (VA, SVF, Ladder, Delay, Reverb, the Amp, Notes), as the two-faces mock-up draws them from their settings where it does, else as the etched drawing's fixed path. Every other type: the screen's plain dark glass, nothing on it. Do not draw the others.
- A knob wears a ring for each routing that moves its setting (`ModRoutings::movers`), in the source's colour, as the kit's `Ring` draws it.
- A click on a card puts the model on that slot (`openSlot`), so the MiniLab's screen and a controller follow. Call it only when that slot is not the open one already (`openSlotOf`): a second call opens the type list on the MiniLab.
- The Amp and Notes cards as drawn, with the settings `WP06-main-knobs.md` names for them.

A card's type.
- The name opens the list of types for that kind of slot, in the engine's order, Off last, in the look the Matrix's menus have now (a gap for the menus' look). Choosing one goes through `InterfaceModel::setSlotType`, one undo step; the card is made again for the new type.
- An empty slot as drawn: the dashed box with its tag and "+ Add a source" or "+ Add a filter or shaper", or the effects row's narrow tile with "+". A click opens the same list.

A card, unfolded.
- "N more" unfolds it as the "A card unfolded" state draws it: it lies over the rows below with the crisp shadow, its header reads "Less", and the rest of its settings stand in rows of 4 knobs under the main four. Which settings and in what order: the type's other settings in the type's own order, then for a source Pan, Octave, Fine. `WP06-main-knobs.md` proposes Semitone, Key Track and the Link settings after those: build that too, it is one list.
- How many cards can be unfolded at once, and what folds one again, follow the two-faces mock-up.

A knob's box.
- As drawn: the setting's name with its slot, its value, one row per routing that moves it (the source, an amount bar as the Matrix's, remove; "built in" for an engine connection), "Show in the matrix" (the Matrix tab with that routing selected) and "Reset".
- What opens it follows the two-faces mock-up.

A card, compact.
- The card's arrow makes it compact and open again (`ViewState::compactCards`, kept per computer). Compact as drawn: 54 high, the tag and name at the left, the four main settings as bars at the right, each with its name, its value and the thin line for a routing. A drag on a bar changes its setting as one undo step.
- A row whose filled cards are all compact is as low as the drawing's compact row, and the window's height follows.

Not in this package.
- The little screens of the 31 types without a drawing; the source strip and the modulator row (WP08); dragging a source onto a knob; macros 5 to 8 (WP07); the browser (WP10).
- The pages a controller's knobs show. `InterfaceModel`'s pages stay as they are; the proposal to put a controller on a card's four waits for the user's word.

The map of names and the MCP.
- Every card, its type name, its "more", its compact arrow, each of its knobs or bars, every empty slot and every fold gets a name, in one pattern that says the layer and the slot (`card.A.G1`, `card.A.G1.type`, `card.A.G1.knob.2` and so on; say the pattern in the report).
- `read_screen` prints each layer's cards with their type and their four values when a layer tab shows; `click` works every name (a knob with a value, a type with a choice, as the Matrix's names do); `screenshot` takes them.
- The tools' descriptions say the new names in a few words. `src/mcp/McpServer.*` stays.

## What must stay untouched

- The sound, the parameters, the saved format, the engine.
- `InterfaceModel`'s pages and navigation; the MiniLab's driver.
- The Play strip, the sound list, the Matrix, the keys and the hint line, apart from what a card must call.
- `external/clap-juce-extensions` has an uncommitted, temporary trace of the lead's in it (for Bitwig's lid fault): leave it as it is and never commit it.

## Checks

Pictures written by the PanelSnapshot test, each with its `-silver` twin, on Supersaw: `panel-layer-a.png`, `panel-layer-b.png`, `panel-card-unfolded.png`, `panel-knob-box.png`, `panel-compact.png` (both rows compact, the effects row folded).
- Lay them beside the drawing's states at true size, crop by crop, and list every difference.

Tests, a group of their own beside WP05's.
- A layer's cards are `InterfaceModel::slotsOf` for three factory sounds: the same types in the same slots, the empty slots empty.
- Every type in the table of main knobs names settings that exist for that type, and every type the engine has is in the table.
- One drag of a card's knob is one undo step; a choice steps and shows its name; a type chosen from the list is one undo step and the card shows the new type's four.
- A click on a card opens that slot in the model; a second click on it does not open the MiniLab's type list.
- A knob's rings are `ModRoutings::movers` of its setting; a routing removed in the knob's box is gone from the Matrix, in one undo step.
- Unfold and "Less"; compact and open; a row compact when its filled cards are; the effects row folded: each with the board's height as `ViewState` gives it.
- With the lid open on a layer tab and nothing changing, twenty frames cause no paint call; a setting changed from outside repaints only its knob.
- Every name in the map lies inside its section and has a size, in each state.
- The cost, software renderer at 175 %: a frame of a layer tab's kept still parts with one knob moving under 5 ms, failing at half as much again; the whole open window made anew printed against 150 ms.

Tests, group "MCP server": the names above read, clicked and pictured, as WP05's test does for the Matrix.

Not for the agent: the running app and the hosts. Do not start them.
- A host may be open for the lead's trial while you build. If linking the VST3 or the CLAP fails because the file is in use, build the test program and the app, go on, and link the two again later. Never close a program you did not start.

## Done when

- The build (the test program, the app, the VST3, the CLAP) and the touched tests pass; the whole suite is run once at the end.
- The pictures match the drawing to the eye, and every difference is listed.
- `TODO.md` item 42, `docs/design/INTERFACE_PLAN.md`'s status line and this file's first lines say what was built.
- Commits on `main`, small and checked, each pushed; only your own files, by path. `docs/design/mockups/lid/` is another session's.
- The work is large: commit after each part that stands (the rows and open cards; the type list and empty slots; unfolding and the knob's box; compact cards and folds; names, MCP and pictures), so a run that ends early leaves whole parts.

## Questions this package hands back, not answers

- The Sample's and the Grain's file chooser on a card.
- What a card's lamp shows, which the drawing always lights.
- How a choice's knob shows its choices, if the drawing's Mode knob leaves it open.
- The type list's look.
- Anything in the three states of the drawing that the kit cannot draw as it is.

## Open, for the user

- The 4 main knobs of each type, where the first page does not give them (the list above), and whether a choice may be one of the four, as the drawing has Mode.
- The little screen of the 31 types no mock-up draws.
- Whether a card's name opens the type list, as in the two-faces mock-up, and where Off and the two missing 808 types stand in it.
- Which settings the Amp card's Level, Pan, Pitch and Velocity are.
- Whether Semitone, Key Track and the Link settings appear on an unfolded source card.
- What a controller's knobs 1 to 4 show when a card is clicked: the card's four, or today's pages.
- Which engine sources "Pressure" and "Random" are, and the colours of the sources without one (with WP08).
