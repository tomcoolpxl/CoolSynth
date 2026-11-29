# WP05: the lid and the Matrix tab

Built by an agent (commits 7d394d4, 56171f8, ef8ed9e, 9fcdb8b) and checked by the lead session in the app (b226ab3) and in two hosts.
- The hosts, tried by the lead session on 2026-11-29 with the VST3 of the build linked into the system's VST3 folder by the user:
  - Ableton Live 12 Intro: the window follows the lid opening, the Matrix tab, the keys folding and the lid closing.
  - FL Studio 2025: the same. FL had placed the window lower, so opened it ran past the screen's foot; a host's window is the host's to move.
  - Bitwig Studio, with the build's CLAP linked in by the user: the lid is not tried. The new panel loads, a sound loads from the list, the keys fold and the window shrinks.
    - The lead session first wrote this down as a fault ("the lid does not open"). That was wrong: its own clicks on the lid's button never arrived. The user said so, and the trace of the second run shows it: no mouse-down reached the panel at all.
    - What the trace does show: at the window's making Bitwig answers "no" to the size asked, then asks to adjust it and sets 2240 by 1075 itself (1280 by 614 at 175 %).
    - Postponed by the user on 2026-11-29: Bitwig is not tried further until the user brings it back. The temporary trace in the CLAP wrapper is taken out.
  - Reaper is not installed on this computer.
  - Seen there and fixed: an empty layer listed four connections "always made by the engine" (none are listed now), and an amount of 2.5 % read "3 %" (tenths under 5 %, as the drawing has them).
- The check: the pictures laid beside the drawing (they match closely; the differences are the agent's list), the tests rerun, and the lid, the tabs and the Matrix tried through the MCP and with the mouse at 175 % (an amount dragged and undone, the list scrolled, the grid, the lid closed again).
  - Found and fixed: a layer whose P1 is Off listed "Env 2 to Off · P1" as always made by the engine (`ModRoutings` no longer lists a built-in connection to a slot that is Off); the app's window grew under the taskbar when the lid opened (the app moves its window up); the MCP's `click` answered with every name, some 4000 tokens with the Matrix open (it answers with what the panel says, and `read_screen` marks a name whose part is not on the panel now).
  - Seen and left for the user: the engine's own connections are six rows a layer, more than half of a list like Supersaw's, where the drawing shows two.
- The hosts: they load CoolSynth from `C:\Program Files\Common Files\VST3`, where the 0.8.0 release sits, and that folder takes an administrator. The user's word: the unfinished build may stand there, nobody else gets it before a release. The link to the build is the user's one step.
- The lid, the tabs (`src/plugin/panel/Editor.*`), the Matrix as a list and a grid (`src/plugin/panel/Matrix.*`), the names and the MCP, the tests ("Panel: the lid and the Matrix", "MCP server: the lid and the Matrix"), the pictures.
- Beyond the wording: a section clear of the frame's round corners keeps its image without alpha (`KeptImages`), which halved a frame of the Matrix list (6.5 to 8.9 ms blended, 3.2 kept opaque).
- Every place the drawing does not show is marked "GAP (WP05 question)" in the code.
- After the check, the user's picks of D378, built: the fixed rows fold to one line a layer (`matrix.fixed.A`, `.B`); the grid's lens dragged for its amount and an empty square double-clicked for a routing at 50 %; a routing's source from a menu (`matrix.row.N.source`); amounts read "-35 %" in the setting itself.

WP04 is built and checked, so this can start.
The measure for everything it draws is `docs/design/mockups/coolsynth-etched-window.html`, its states "Lid open", "Matrix, list" and "Matrix, grid", in graphite and silver, shadows "Crisp".
Where the drawing does not show something, do not draw it yourself: build the plainest thing that works, mark it "GAP (WP05 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

The lid opens and the window grows. Under it stand the three tabs, and the Matrix tab shows every routing of the sound for the first time, as a list and as a grid, and lets a player change and remove them.
The layer tabs get their rack in WP06; here they are empty.
It is also the package that finds out whether hosts accept a plugin window that changes its height, the plan's largest risk; the lead session tries the hosts.

## Read first

- `docs/design/interface-packages/README.md`: the rules, and how a drawing is measured (one CSS pixel on one device pixel; WP03's first heights were wrong because they were not).
- `docs/design/INTERFACE_ARCHITECTURE.md`, all of it.
- `docs/design/mockups/coolsynth-etched-window.html` for the look and the sizes (serve it with the `mockups` entry of `.claude/launch.json`, root `E:/github`, so the page is at `/CoolSynth/docs/design/mockups/coolsynth-etched-window.html`; or a headless Edge at scale 1 as WP04 did in `build/wp04-measure/`), and `docs/design/mockups/coolsynth-two-faces.html` for behaviour.
- WP04 as built: `src/plugin/panel/` (`Board`, `Parts.h`, `PlayStrip`, `SoundList`, `KeysRow`, `UiMap`, `FrameClock`), `src/ui/controls/Knob.*`, `src/plugin/PanelEditor.cpp` from `fitToDesign` to `pictureForMcp`, and `docs/design/interface-packages/WP04-shell.md` for what its check found.
- WP03's models: `src/interface/ModRoutings.h` and `.cpp`, `src/interface/ViewState.h`, `InterfaceModel`'s `beginDrag`, `dragTo`, `endDrag`.
- `tests/PanelTests.cpp`, the panel part of `tests/McpServerTests.cpp`, and the PanelSnapshot test in `tests/InterfaceModelTests.cpp`.

## What the user picked for this package

- The Matrix tab is as tall as the layer tab is at that moment, so switching between Layer A, Layer B and Matrix never resizes the window; only the lid and a fold do (D377).
  - The drawing's 1028 and 974 are its example sound's 13 routings, not a rule.
  - The list shows the rows that fit and scrolls when a sound has more; fewer rows leave the panel's ground under them.
- An amount reads as a percentage, a whole-layer target reads "Amp" with "Pitch", "Level" or "Pan", and a connection the engine always makes reads "Always made by the engine" with no amount, no curve and no remove: all three as the approved drawing shows them.
- Brightness and Space read "0 %" at their middle (D377); nothing here should bring "as the sound" back.

## What to build

`ViewState` (`src/interface/ViewState.h`).
- The height on the Matrix tab is the height of the layer tab last in view; keep which layer that was (a field beside `tab`, kept as long as the plugin is loaded, not saved).
- `matrixList` and `matrixGrid` go, or stay only as a note of what the drawing measures; nothing computes with them.
- The heights test in `tests/PanelModelTests.cpp` follows: the Matrix is 1075 with nothing folded, and equals the layer tab's height in the compact and folded state.

The lid.
- The Play strip's button: "Open the lid" with its lens unlit, "Close the lid" with its lens lit, as the two states of the drawing show it.
- A click sets `ViewState::lidOpen`, the board lays itself out and the window takes the new height through the path the keys' fold already uses (`Board::toggleKeys`, `PanelEditor::fitToDesign`): the scale is kept, and lowered first when the new height would not fit the screen.
- Lid closed: the sound list, as WP04 built it. Lid open: the editor's section in its place; the sound list is not shown (the browser over the window is WP10).
- The lid opens on the tab it had last; the first time, Layer A.

The editor's section, `src/plugin/panel/Editor.h` and `.cpp` (or a name that fits the code better).
- The tab row as drawn: Layer A, Layer B, Matrix, and whatever the drawing prints at the row's right end.
- Layer A and Layer B: the panel's ground at the tab's height and nothing on it. WP06 fills them. Do not draw placeholders.
- The Matrix tab, below.

The Matrix as a list.
- The List and Grid switch, the words "New routings: drag a source onto a knob", and the column heads, as drawn.
  - Dragging a source comes with the source strip in WP08. This package adds no routing; it shows, changes and removes what a sound has.
- Three groups as drawn: Layer A and Layer B with "n of 24 routings", then the master effects with their count. Rows come from `ModRoutings::rows()`: a layer's matrix rows in use, then its built-in rows; the effect routes of both layers form the third group.
- A row as drawn: the source with its colour, the amount as a bar from the middle with its number, the arrow, the target as a tag and a name, what scales it, the curve, the remove button.
  - The model gives a target as one string ("A · G1 VA · Detune"). Give `RoutingRow` what the drawing needs apart (the tag, the type, the setting) in `ModRoutings`, with tests, without changing what the existing fields hold.
  - The amount's number is the row's amount parameter's own text where the row has one.
  - A stale row (`RoutingRow::stale`) is not in the drawing: show it dimmed, mark it as a gap.
- The amount bar: a drag left and right changes it, one undo step a drag (`beginDrag` on the row's amount parameter, `ModRoutings::setAmount` inside it), Shift for fine, a double-click sets it to zero, the wheel nudges, a typed value as on a knob. Paint only what moves; the row's still part is in the section's kept image, as WP04's sections do it.
- The remove button removes the row, one undo step. "Scaled by" and the curve open a menu of the choices (`setVia`, `setCurve`), in the look today's learn menu has; the source's name does the same with `setSource` if the two-faces mock-up lets a source be changed there, and is only shown if it does not.
- Rows that do not fit: the wheel scrolls the list, and the row under a keyboard or MCP action is brought into view. How a scroll shows (a bar, a fade) is not drawn: the plainest mark that there is more, as a gap.

The Matrix as a grid.
- As drawn: only the sources and targets in use, a lit lens per routing, larger for a larger amount, with its amount beside it; a ring for a connection the engine always makes; the legend under it.
- A click on a lens selects its routing; what more a cell does (changing an amount there) follows the two-faces mock-up, or is a gap.
- `ViewState::matrixAsGrid` holds the choice.

The frame.
- The Matrix follows the two epochs like every section: "look again" compares what it would show with what it shows; a value changing repaints only that row's moving part.
- With the lid open on the Matrix and nothing changing, no frame asks for a repaint.

The map of names and the MCP.
- New names: `lid` (now a real button, its state in its value), `tab.layerA`, `tab.layerB`, `tab.matrix`, `matrix` (the section), `matrix.list`, `matrix.grid`, `matrix.row.N` (the whole row as text: source, amount, target, scaled by, curve, built-in or stale), `matrix.row.N.amount` (takes a value with `click`, as a knob does, one undo step), `matrix.row.N.remove`, `matrix.row.N.via`, `matrix.row.N.curve`, and the grid's cells by a name that says source and target.
- `read_screen` says in its first line whether the lid is open and which tab shows, and prints the routings as text under their groups.
- `click` works every one of these; `via` and `curve` take the choice's name as text in place of a menu, if that fits `click`'s arguments without changing `src/mcp/McpServer.*`; otherwise say what is needed.
- `screenshot` takes the new names; a picture of `matrix` has that section's size.
- The tools' descriptions in `src/mcp/CoolSynthTools.cpp` say the new names in a few words.

## What must stay untouched

- The sound, the parameters, the saved format, the engine.
- The Play strip, the sound list, the keys and the hint line as WP04 built them, apart from the lid's button.
- `src/mcp/McpServer.*`.

## Checks

Pictures, in both themes, written by the PanelSnapshot test: `panel-open-a.png` (the lid open on the empty Layer A tab), `panel-matrix-list.png`, `panel-matrix-grid.png`, each with its `-silver` twin, on the Supersaw sound.
- Lay them beside the drawing at true size, crop by crop, and list every difference.
- The drawing's routings are its own example; the picture shows the real Supersaw's. Compare the look and the measures, not the rows' words.

Tests, group "Panel".
- The lid: a click opens it, the board is 1075 high and the window keeps its scale; a second click closes it to 614; with the keys folded 1007 and 546.
- The window asked to open taller than the screen lowers its scale and is no taller than the screen.
- Layer A, Layer B and Matrix have the same height; switching between them asks for no new window size.
- The Matrix's rows are `ModRoutings::rows()`: the same count per group, the same sources, targets and amounts, for Supersaw and for two other factory sounds, one of them with effect routes.
- One drag of an amount is one undo step and Ctrl+Z puts it back; a double-click sets zero; a typed value sets it; remove takes the row away in one undo step and undo brings it back.
- A built-in row has no amount to drag, no curve and no remove.
- A sound with more routings than fit: the wheel scrolls, and every row can be reached.
- With the lid open on the Matrix and nothing changing, twenty frames cause no paint call; an amount set from outside repaints only its row's moving part.
- Every name in the map lies inside its section's bounds and has a size (this would have caught a knob that was never placed, which passed every test in WP04).
- The cost, software renderer at 175 %: a frame of the Matrix list's kept still parts with one amount moving under 5 ms, failing at half as much again; the whole open window made anew printed against the budget of 150 ms.

Tests, group "MCP server".
- `click lid` opens it and `read_screen`'s first line says so; `tab.matrix` shows the routings as text; `matrix.row.N.amount` with a value sets it and one undo puts it back; `matrix.row.N.remove` removes; `matrix.grid` and `matrix.list` switch; a picture of `matrix` has the section's size; a picture taken at once after a value set from outside shows it.

Not for the agent: the hosts.
- The lead session tries Live, Bitwig, FL and Reaper: the lid opened and closed, the keys folded, the window as each host leaves it. Do not start the app or any host.
- What the agent does for it: read how the VST3 and the CLAP wrappers of JUCE 9.0.5 pass a size change of the editor to the host and what happens when the host refuses, say it in the report with the file and line, and make sure a refused size leaves the board whole and scaled to fit, as `PanelEditor::resized` does now.

## Done when

- The build (the test program, the standalone app, the VST3, the CLAP) and the touched tests pass; the whole suite is run once at the end.
- The pictures match the drawing to the eye, and every difference is listed.
- `TODO.md` item 42 says what works and what waits; `docs/design/INTERFACE_PLAN.md`'s status line and this file's first lines say what was built.
- Commits on `main`, small and checked, each pushed; only your own files, by path. `docs/design/mockups/lid/` is another session's.

## Questions this package hands back, not answers

- How a list that does not fit shows there is more.
- How a stale routing looks.
- Which layer an effect route in the master effects' group belongs to, if the drawing does not say.
- What a grid cell does beyond showing and selecting.
- Whether a routing's source can be changed in the list.
- What the menus for "scaled by" and the curve look like in the etched look.
- Anything in the three states of the drawing that the kit cannot draw as it is.
