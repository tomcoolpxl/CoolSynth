# The new interface: the plan

This describes the C++ panel, removed in 0.36.0, and is kept as history; the screen is now a web page (`docs/design/screen.md`).

Done and replaced: WP01 to WP13 were released in 0.9.0, and the panel of 0.10.0 to 0.10.3 (lid, top strip, Fresh and Ice, Pinned) follows WP28 to WP32 in `docs/design/interface-packages/`; since 0.36.0 the screen is a web page, its player's guide `docs/guide.md`.

Status: 2026-11-28. Decided in D375. WP01 (the kit), WP02 (the live tap), WP03 (the models) and WP04 (the shell) are built and checked. The new panel stands in the MiniLab drawing's place; WP05 (the lid and the Matrix tab) is built and checked in the app, in Live and in FL: the lid opens on the tabs, the Matrix lists every routing. WP06 (the rack) is built by an agent and waits for the lead's check: the layer tabs show their cards. WP07 (8 macros for the sound, the sound's own arp and chord, the saved format 18 and 17 with no migration) is built by an agent and waits for the lead's check. CoolSynth is not releasable until WP10.
How the parts fit and what keeps it cheap: `docs/design/INTERFACE_ARCHITECTURE.md`.
The packages, written so one agent can build and check each: `docs/design/interface-packages/`.
The research behind every pick: `docs/research/interface-directions.md` and `docs/research/interface-styles.md`.
Line numbers are those of 2026-11-28.

## What is fixed now

Everything below was picked by the user from a pick list. A package does not reopen it.

What is where.
- A Play strip that stays: the sound's name, a live picture of the sound, 8 macro knobs, a smaller row with Glide, Brightness, Space and Volume.
- Lid closed: a short sound list with search, one Arp and Chord box for both layers, the keys.
- Lid open: the window grows downward and the editor appears under the strip.
  - Tabs Layer A, Layer B and Matrix; the other layer as a thin strip to click.
  - Two rows of cards: three sources and the amp; three filters or shapers and the notes (play mode, voices, glide, bend, that layer's arp and chord with an "own arp" switch).
  - A row with the layer's six effects and the six master effects.
  - A strip of modulation sources, each a small scope, dark when unused.
  - A row that always shows the selected source's own settings.
- The sound browser opens over the whole window from the sound's name; picking a sound closes it.

How it behaves.
- A card shows a drawing and 4 main knobs; "N more" unfolds the rest.
- A card goes compact from its own arrow, and all cards of the Sources or Filters row from the row's arrow; compact, it shows its 4 main settings as bars with name and value, dragged sideways.
- The effects row, the modulator row and the keys each fold to a thin line from an arrow; with the modulator row folded, a clicked source shows its settings where the effects are.
- Folded rows and compact cards are remembered.
- A source dragged onto a knob makes a routing; valid targets light up while dragging; the knob gets a ring per routing and a dot at its live value.
- A click on a knob's name opens a box listing what moves it, with amounts, remove and "show in the matrix".
- The Matrix tab lists every routing as rows (source, amount, target, scaled by, curve), with the engine's fixed connections marked "built in"; a toggle shows the same as a grid of only the sources and targets in use.
- Knobs: drag up and down, Shift for fine, double-click to reset, the wheel, a typed value, the value shown while moving. One undo step per drag.
- The window resizes from its corner and keeps its shape.
- No controller is drawn. Any controller's 8 knobs follow the open card. The MiniLab's own screen and pads stay as an extra.

The look.
- Our own etched panel, exactly as look 5 of `docs/design/mockups/coolsynth-styles.html`.
- Colour only in a slot's tag, the line on its little screen, and the modulation rings. Sources orange, filters ochre, effects brick red; everything that moves cool.
- Two themes: graphite and silver.
- The whole window as `docs/design/mockups/coolsynth-etched-window.html` draws it, 1280 wide, with a card's little screen 68 wide so four cards fit.
- The live picture: a dark glass with the letters, tags, names, scale and amber arrows printed on it, and under each trace a slightly lighter patch of screen.
- The Matrix: in the list each routing is a line from its source to its target with the amount on a slot; the grid is a pin board with a lit lens per routing.
- The sound list and the browser: rows printed on a plate, a lens lit for what is chosen.
- An unfolded card is the same plate grown downward over what is below it.
- Shadows are crisp: hard-edged, no blur. Plates sit on the board, the glass and little displays are set in, an unfolded card and a knob's box float.
- A knob's value: a pale line between the knob and its tick marks with a thick bright band up to the pointer, orange on a card and in the macro's colour on a macro's knob; a switch in Prefs turns it off.

How it is built.
- The new panel replaces the MiniLab drawing in one step.
- 8 macros per sound, shared by both layers; saves from 0.8.0 and older are refused.
- Interface code proven in CoolSynth 303 and 808 is copied in under a neutral name.
- Live parts run 30 times a second, the knob under the mouse at the screen's rate.
- Live values come from the engine itself, through one small record per block.

## What a package settles when it is reached

Not everything is drawn or decided, and it does not have to be. Each of these is asked of the user, from a pick list, when its package starts.

- What the Play face's live picture shows while sound plays, block by block. WP10.
  - Settled ahead (D389): a trace is the real sound of its block, from a short snapshot the engine publishes.
  - From WP04, which prints the glass without traces: a layer with more than four blocks, more than two effects at the end, a layer's own effects, and the small words after a block's name ("7 saws") are not printed yet.
- The list's two marks. As WP04 built it the lit row is the list's cursor and the lamp is the sound playing; the drawing shows both on one row. WP10.
  - Settled ahead (D389): moving the cursor plays the sound, so both are one row.
- The words a player reads on the hint line and under the sound's name (a saved or edited sound reads "1 layer" with no room), and a notice's colour. WP04 wrote them in the old panel's style. WP11.
- Preferences in the new look. Built ahead of WP11: two columns with the D421 edge (`plugin/panel/Prefs.cpp`; D399, D403).
- The line over the player's keyboard and a held or pointed-at key: no drawing shows them; WP04 kept the old teal. WP13.
- The box for a typed knob value and the colour of typed search text: no drawing shows them. WP13.
- The browser's columns, ratings and preview, and how your own sounds and samples appear (TODO 24, 26, 27). WP10.
- Settled for WP05, the first three by the approved drawing itself: an amount reads as a percentage; a whole layer's pitch, loudness or pan reads "Amp" with "Pitch", "Level" or "Pan"; a connection the engine always makes reads "Always made by the engine", with no amount.
  - The Matrix tab's height, the user's pick (D377): the same as the layer tab at that moment, so switching tabs never resizes the window; the list scrolls when a sound has more rows than fit. The drawing's 1028 and 974 are its example's 13 routings.
- Each slot type's 4 main knobs where its first page of today does not fit. WP06.
- Colours for macros 3 to 8 and the remaining sources. WP06 and WP08.
- A single sound loaded into layer B when its macros do not match layer A's. WP07.
- Whether the Play face's arp writes into both layers' arps or is a set of its own. WP07.
- What the modulator row shows for each kind of source, and the step sequencer's editing. WP08.
- What the meters show. As WP02 built the tap, a layer's peak is taken after its effects and before its level and pan, and the sound's peak before the engine's soft clip and without earlier sounds still ringing. A meter of what really leaves CoolSynth needs the record published from the engine after its sum instead of from the sound's unit. WP08.
- Whether an effect's live dot follows Space, as a filter's follows Brightness. As built, an effect's live values are taken before Space. WP08.
- Whether the scopes of recorded, granular and physical sources get their sound through the tap or a ring of their own. WP08.
- What a plain controller's page knob and pads do, and what the MiniLab's do. WP11.
- The right-click menus, already chosen in outline (TODO 29). WP11.
- ~~The lettering's weight on silver. WP13.~~ Done after package 12: silver's dark lettering a grade heavier (`kit::silverLetteringGrade`).

## Defaults taken by this plan

Small things set here, for the user to overrule.

- A card's 4 main knobs are the type's own first page of today, not the Mixer page every generator has first (`src/interface/InterfaceModel.cpp` 539). Each card's Level knob does the mixer's job.
- The window opens at the largest size that fits the screen. Open, it is 1075 high in the drawing, so on a 1080-line screen it opens a little under full size.
- A setting with a middle (Pan, Pitch, Fine, Brightness, Space) starts its value band at the middle.
- The first eight host parameters become the 8 macros; Glide, Brightness, Space and Volume follow.
- Folded rows, compact cards and the theme are remembered per computer; the lid and the tab are not.
  - As built in WP03: the lid and the tab last as long as the plugin is loaded, so closing and reopening its window keeps them; they are not saved.
- Wheel or key steps on one setting within 300 ms are one undo step; a step on another setting starts a new one.
- With the value marks switched off, the pale line goes too.

## The packages

Each ends in something to run and judge. The first three change nothing a player sees and can start now.

WP01: the kit and the skin. Can start now.
- Fonts, shaped text, kept images, the skin with graphite and silver, and the drawing of every primitive.
- Judged by: two pictures laid beside the approved mock-ups; drawing costs measured.

WP02: the live tap. Can start now.
- The engine's record per block and the processor's live state.
- Judged by: the sound bit for bit unchanged with the tap on; a stress test of reader against writer.

WP03: the models. Can start now.
- The two epochs, bindings, drags as one undo step, a slot's type set from outside, the routings as a model, the view's state.
- Judged by: tests only.

Done by the lead session with the user: the whole window in the etched look.
- `docs/design/mockups/coolsynth-etched-window.html`: both faces, the rack, the Matrix and the browser, in graphite and silver.
- It loads the approved drawing's own code, so nothing approved is redrawn.
- The user approved the live picture, the Matrix, the sound list, the browser and the unfolded card on it, and picked its crisp shadows.
- In it the window is 1280 by 614 with the lid closed and 1280 by 1075 open; with both rows compact and three rows folded, 1280 by 717.
  - Measured with one CSS pixel on one device pixel. A first measure on a scaled screen gave 610, 1068 and 715, because a browser draws 1 pixel lines thinner there; WP04 found it.

WP04: the shell. After WP01 and WP03.
- The MiniLab drawing removed; the board, the frame clock, the knob, the Play strip, the plain sound list, the keys, the map of names, the MCP and the tests moved over.
- Judged by: the panel opens in the app and two hosts, sounds load, a knob is heard, undo works, nothing repaints when nothing changes.
- From here to WP10 CoolSynth is not releasable.
- Built: the Arp button and the Arp and Chord box are not in it (WP10); the buttons before and after the sound's name step through the playing sound's room and stop at its ends.

WP05: the lid and the Matrix tab. After WP04.
- The lid opens and the window grows; the Matrix as a list and as a grid, on WP03's model.
- Tried in Live, Bitwig, FL and Reaper: does each host accept the window changing height.
- Judged by: every routing of every sound visible and editable for the first time.
- Built: the Matrix is as tall as the layer tab (D377) and scrolls; adding a routing waits for the source strip (WP08); the gaps it left are marked "GAP (WP05 question)" in the code.

WP06: the rack. After WP05.
- Cards with drawings from their settings, 4 main knobs, the rest unfolding, compact cards and bars, the type menu, the layer tabs, the effects row, the folds.
- A clicked card opens that slot in the model, so a controller's knobs and the MiniLab's screen follow.
- `ViewState` as WP03 built it calls a row compact only when every slot of it is, empty ones too. The drawing counts only the filled cards and lowers the empty slots with them: this package tells `ViewState` which slots are filled.
- Judged by: a whole layer on one screen, in both themes.
- Built (2026-11-29, commits af6e814 to e486745, to be checked by the lead): every card, its type list, unfolding, the knob's box, compact cards and folds, the names and the MCP; the 4 main knobs wait for the user's corrections (`WP06-main-knobs.md`) and the 31 little screens without a drawing for the user's word; the gaps it left are marked "GAP (WP06 question)" in the code.

WP07: 8 shared macros. Any time after WP03; best before WP08.
- The engine (macros 5 to 8 after `chaos` in the source list), the parameters, the bank parser and six bank lines, the tests, the first eight host parameters.
- "Own arp" and any other new setting land here, so the format rises once (`processorStateFormatVersion` 17 to 18, `patchFormatVersion` 16 to 17), with no migration.
- CoolSynth 303 and 808 need a rebuild against the engine.
- Judged by: every factory sound plays as before; the strip shows 8 macros.

WP08: the live parts. After WP02 and WP06.
- The panel reads the tap: dots on knobs, the source strip's scopes, the modulator row with the sequencer's steps, the meters, drawings that follow the sound.
- First thing measured, on Windows: a large repaint with moving parts far apart.
  - The same on the Mac, where dirty areas join into one rectangle, waits until the Mac comes back after this version (D376).
- Judged by: the screen moves with the sound, the budget holds, the determinism tests pass.

WP09: drag to modulate. After WP06.
- Settled ahead (D389): an amount is set in the knob's box and by dragging its ring; a knob draws two rings and counts the rest.
- Sources dragged onto knobs and bars, rings, targets that light up, the box behind a knob's name.
- Judged by: a routing made by one drag and found again from the knob.

WP10: the Play face. After WP06 and WP08.
- The live picture, the browser over the window, the Arp and Chord box.
- Judged by: playing without ever opening the lid. CoolSynth is releasable again.

WP11: controllers. After WP06.
- Pages of 8 for the CLAP remote controls and learned controllers, the right-click menus, the guided setup, the MiniLab fed from the same model.
- Judged by: a MiniLab, a Circuit and a plain keyboard each get the open card on their knobs.

WP12: everything reachable. After WP10.
- The MCP's screen text and click names for every part; names, roles and values for Narrator and VoiceOver on every control (TODO 31).

WP13: the papers and the release.
- `docs/interface-v3.md` replaced, the README's panel chapter rewritten, the lettering's weight on silver, the release that ends the gap since 0.8.0.

## Handing a package to an agent

- Give it the package's file and nothing else to interpret: "Build `docs/design/interface-packages/WP01-kit-and-skin.md`. Read its 'Read first' list before writing code. Report as its README asks."
- One package at a time per checkout: they share `CMakeLists.txt`, the test program and the build folder.
- Read the agent's report against the package's "Done when", and look at the pictures yourself or have the lead session do it.
- Its questions come back to the lead session, which researches them and asks the user.

## Risks

- The lid changes the plugin window's size; a host may refuse. WP05 tries the four hosts before more is built on it.
  - Tried on 2026-11-29: Live 12 and FL Studio 2025 accept it (VST3). Bitwig is postponed by the user; Reaper is not installed here.
  - Left as the hosts have it: a window the host placed low runs past the screen's foot when the lid opens (seen in FL).
- Replacing in one step leaves `main` without a releasable CoolSynth from WP04 to WP10; a fix for 0.8.0 in that time needs its own way out.
- Refusing older saves ends every project and My Sound made so far; a sound worth keeping has to be rebuilt or put in a bank file before WP07.
- On the Mac, scattered moving parts repaint everything between them. The design expects that to be cheap, but it is not measured until the Mac comes back after this version (D376).
- The Mac is postponed until this version is finished (D376): no package builds or checks on it, so Mac faults gather unseen until then. The code stays portable.
- Undo restores settings only: macro names and which sound a layer holds are not undone, and loading a sound clears the history.
- Effect routes belong to a layer but reach the master effects, with only 8 per layer.
- Three copies of the kit exist until the 303 and 808 are moved onto a shared one.
- Tests that find parts of the panel by position break in WP04 (`tests/InterfaceModelTests.cpp` 1542, `tests/V3BankTests.cpp` 212); they are moved onto the map of names there.
