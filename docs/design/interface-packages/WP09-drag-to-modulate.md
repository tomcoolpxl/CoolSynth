# WP09, drag to modulate

Not built. It follows WP06 (the rack, the knob's box) and WP08 (the source strip, the modulator row), both built.
Decided in D375 and D389 (the drag, 25 %, amounts in the box and on the ring, two rings and a count) and D401 (the word is "modulation").
The measures are `docs/design/mockups/coolsynth-two-faces.html` for what happens, and `coolsynth-etched-window.html` for how it looks.
No engine change. The saved formats stay 19 and 18.
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (WP09 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

A modulation is made with the mouse where the setting is, not only in the Matrix.
- A source chip, or a macro's name, is dragged onto a knob or a bar; the knob then has a new modulation at 25 %.
- The knob shows its modulations as rings, and an amount is changed in the knob's box or by dragging that modulation's ring.

Judged by: a modulation made by one drag and found again from the knob.

## The measures

- `docs/design/mockups/coolsynth-two-faces.html`, lid open: what can be dragged, when a press becomes a drag, what a drop does, which targets light up, the box after a drop. Its clean dark look is not the look.
- `docs/design/mockups/coolsynth-etched-window.html`, "Lid open" and "A card unfolded, a knob's box": the rings, the knob's box, a compact bar's modulation strip, in graphite and silver.
- `docs/design/mockups/coolsynth-etched-chips.html`: the chips as they are; it draws no drag.
- Measure every page with one CSS pixel on one device pixel (the packages' README says how).

## Found out by the lead (2026-12-04, from the code at 4d2ea6d)

Already built.
- Rings: `kit::drawKnobMoving` draws any number of rings, each 2.6 wide, the first 7.5 outside the body, then 3 apart, each its own colour and its own from and to (`src/ui/kit/Draw.cpp` 336 to 345, `Ring` in `Draw.h` 20).
- The rack fills them in `Rack::ringKnob` (`src/plugin/panel/Rack.cpp` 2729): one ring per row of `ModRoutings::movers`, built-in rows included, from the knob's value to value plus amount, in `Rack::sourceColour`.
  - Card knobs, the unfolded card's further knobs and the modulator row's knobs have them; the Play strip's knobs never call `ringKnob`.
  - A knob under 30 (a very narrow card's small knob) draws no ring and no live dot (`Draw.cpp` 116, 303; `Rack.cpp` 866).
- The knob's box (`Rack.h` 178 to 214, `Rack::openBox`): opened by a click on a knob's or bar's name, 320 wide; a row per modulation with the source's dot, its name, an amount bar dragged left or right (Shift fine, double-click none, the wheel, one undo step a drag), remove; built-in rows lettered "fixed" with no amount or remove; "Show in the matrix ›" and "Reset" at its foot.
- `ModRoutings` (`src/interface/ModRoutings.*`): `rows`, `movers`, `canBeMoved`, `freeRows`, `add` (one `performUndoableEdit`, the first free row), `setAmount` (inside `beginDrag` one undo step a drag), `remove`.
- The Matrix's grid makes a modulation at 50 % on a double-click (D378, `Matrix::makeAt`, `Matrix.cpp` 1203) and writes the notices for a full layer.
- A compact bar shows its first modulation only, as a 3 px line along its foot (`Rack.cpp` 289 to 294, `Draw.cpp` 391 to 396).

Missing.
- No drag anywhere: no `DragAndDropContainer`, `DragAndDropTarget` or `startDragging` in `src`. A chip only clicks (`Sources.cpp` 540 to 548); a macro's name is painted into the Play strip's kept image and takes no mouse (`PlayStrip.cpp` 607); a "Free" macro knob has no parameter bound (`PlayStrip.cpp` 369).
- No count of further modulations by a knob's name (`paintKnobName`, `Rack.cpp` 1115 to 1121); the count shows only in the hint line's "mod:" list.
- Every ring is drawn: a knob with five modulations draws five.
- No ring can be dragged.
- `ModRoutings` cannot say which settings a source can reach. `add` checks neither the source nor an existing row: a voice's source (Env 1, LFO 1) put on an effect's setting makes an effect route the engine ignores (`EffectRoutes.h` 47 to 57, 77; `isPartWideSource` is used only by `BankFile.cpp` 561), and the same source on the same setting twice makes two rows.
- Words that promise a drag ship already: the chip's hint "drag onto a knob: modulate" (`Sources.cpp` 504), the strip's label "Drag onto a knob" (652), "Not used. Drag onto a knob." (1034), the Matrix's "New modulation: drag a source onto a knob" (1403), and its MCP text "(in a later version)" (1356).
- "routing" is still in the MCP's texts (`Matrix.cpp` 853 and 877, `Rack.cpp` 2269) and in the undo names (`ModRoutings.cpp` 402, 452 to 482).

## Found out first, by whoever builds it

Before building, read the code and write a short "Found out, by the builder" section into this file.
- How a drag can run on the board, which is one component scaled by one transform: JUCE's `DragAndDropContainer` with its drag image under that transform, or the board's own mouse handling. Say which, and why.
- Which knobs and bars `canBeMoved` passes, part by part: the cards' knobs and bars, the unfolded cards' further knobs, the effects row's whole, narrow and very narrow cards, the modulator row's knobs, the Play strip's Always knobs, the tab row's Balance, Detune and Spread.
- For each kind of source, which of those it can reach: a matrix row in its own layer, an effect route (part-wide sources only, `isPartWideSource`), the master effects through either layer's routes; and what a macro dragged while a layer's tab is in view reaches.
- Where a press on a ring can be told from a press on the knob's body: the ring's radius on a 44 and a 56 knob, the room left inside the knob's component, what the kit's knob does with a press there today.
- What the box's placement does for every knob on a card, unfolded card, effects card and the modulator row (the GAP at `Rack.cpp` 1949).
- What a frame costs while a drag is on with every slot filled: every target lit at once is a repaint of every knob.

## What to build

The model.
- `ModRoutings` says whether a source can reach a setting: the setting can be moved (`canBeMoved`), the source is allowed for that kind of destination (a voice's source never on an effect route), and the layer has a free row of that kind.
- `add` refuses a source the destination cannot take, and an existing row with the same source and setting, so a drop never makes a dead or doubled row.
- Both checks get tests; the Matrix's grid uses the same check before it makes a row.

What is dragged (D389, the two-faces mock-up).
- Any chip of the source strip, used or not, and a macro's name on the Play strip, a "Free" macro's too.
- A press becomes a drag after 5 px of movement; a press that does not move stays a click, so a chip is still chosen by a click (WP08).
- A "Free" macro dropped on a knob makes that macro read by the layer; the strip then binds its knob as WP07 built it.

While dragging (D375, the two-faces mock-up).
- The knobs and bars that can take the dragged source light up; the others do not.
- "Can take" is the model's check above, for that source, not the setting's own flag alone (the mock-up lights every setting that can be moved, whatever the source).
- The look: see "Not decided".

A drop (D389, the two-faces mock-up).
- On a knob or bar that can take the source: a new modulation at +25 %, one undo step, and the knob's box opens on that knob.
- On a knob the source already moves: no new row; the box opens.
- On a knob or bar that cannot take it, or on nothing: nothing is made, and the hint line says so.
- A full layer is refused with the Matrix's notice for it.
- Drops on compact bars work as on knobs.

Rings (D389).
- A knob draws two rings: the two modulations with the largest amounts.
- Further modulations show as a small count by the knob's name and are listed in the box, as every modulation is.
- Every knob that can be moved follows this, the Play strip's included if `canBeMoved` passes any of them.
- A ring is dragged to set its modulation's amount (D389, over the box alone and over Vital's small amount knob), one undo step a drag through `beginDrag` and `endDrag`, as the box's bar is.
- What counts as "largest", how a ring is dragged and how the count looks: see "Not decided".

The knob's box.
- As built (WP06), with the words of `WP11-hint-words.md`. Nothing new in it except that it opens after a drop.

The word (D401).
- "modulation" on the panel, "mod" where room is short, never "routing": the MCP's texts at `Matrix.cpp` 853 and 877 and `Rack.cpp` 2269, and the undo names in `ModRoutings.cpp`, if a host or the panel can show them.
- The Matrix's MCP text loses "(in a later version)" once the drag works.

## Lines that must coincide (D406)

Alignment to shared lines outranks a drawing's own pixels.
- A knob's count sits on its name's line, on the same baseline as the name, and on whole pixels.
- The box's rows keep the middles "Panel: alignment" holds today (`tests/PanelAlignmentTests.cpp` 403).
- The rings keep the kit's radii: a second ring 3 outside the first, on every knob size that draws rings.
- Add each new line to "Panel: alignment" as a measured check, from the laid-out parts, as D414's builder did.

## The words

From `WP11-hint-words.md`, as built.
- Chip: `LFO 1 · click: edit · drag onto a knob: modulate`; unused: `Key · not used · drag onto a knob: modulate`.
- Knob: `A · P2 Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %, Env 2 · drag · Shift: fine · double-click: reset`.
- Knob's name: `A · P2 Ladder · Cutoff · click: modulation`.
- The box: `Close · click`, `Show in Matrix · click`, `Reset Cutoff · click`, `Warmth → Cutoff: -35 % · drag · Shift: fine · double-click: 0`, `Remove modulation · click`, `No modulation. Drag an envelope, LFO or macro here.`, `Can't be modulated.`
- Refused, as the Matrix's notices: `Layer A: all 24 mod slots in use.`, `Layer A: all effect mod slots in use.`, `Warmth can't modulate A · P2 Ladder · Cutoff.`, `A · Amp · Pitch can't be a destination here.`

Places with no words yet: see "Not decided".

## Names for the MCP and the tests

- `macro.N.name` for a macro's name as something to drag.
- `<knob>.ring.1` and `<knob>.ring.2` for a knob's two rings, `<knob>.count` for its count.
- `read_screen` says, for a knob, each modulation with its amount, which two have rings and the count; while a drag is on, the source and the names of the lit targets.
- The MCP's `click` cannot drag: add a `drag` from one name onto another, so the lead can make a modulation in the running app as a player does.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin: a knob with one, two and five modulations; a drag in progress from Env 2 with the lid open (lit and unlit targets); the same from a macro's name; the box just after a drop; a compact bar with two modulations.
- Read each and compare it with the pages before reporting.
- Tests: a drag from a chip and from a macro's name onto a knob, a bar and nothing; the new row at +25 % and one undo step; a source already on the knob makes no row; a voice's source on an effect's knob makes no row; a full layer's notice; which targets light for an envelope, an LFO, a macro and Velocity; the two largest rings and the count; a ring dragged changes its amount as one undo step; a press that does not move still chooses the chip; every new name inside its section; "Panel: alignment" with the new lines.
- The frame time while a drag is on with every slot filled, and with one ring dragged, against WP08's numbers.

## Not decided

Each blocks the part named; the lead asks the user, one question at a time, each with a view that shows only its options (D414).
- The drag's look in the etched panel: what follows the pointer, how a target that can take the source lights, whether the others dim, whether a macro's name shows that it can be dragged. No etched drawing shows a drag (the two-faces mock-up has a pill under the pointer, a 2 px white outline, the rest at 30 %). Blocks the painting of the drag.
- How a ring is dragged: along its arc or up and down, how a press on it is told from a press on the knob, Shift for fine, a double-click to none or not. Nothing draws it. Blocks the ring's drag.
- Which two modulations get rings: the largest by size whatever their sign, and whether the engine's fixed connections take a ring and count (they have no amount the player set). Blocks the ring rule.
- A source that goes both ways (an LFO, Chaos): its ring from the value one way, as built and as the etched window draws Cutoff's, or both ways about the value, as the two-faces mock-up draws it. Blocks the ring rule and the ring's drag.
- The count by a knob's name: its form ("+2", "3", a dot) and colour. Nothing draws it. Blocks the count.
- A compact bar with more than one modulation: one strip as built, two strips by the same rule as rings, or more. Blocks the bars.
- A very narrow card's small knob, the tab row's three wells and the Play strip's Always knobs: whether they take a drop, and how a small knob shows a modulation it cannot draw a ring for. Blocks the drop on those.
- Where the box opens beside a knob other than the drawing's Cutoff (`Rack.cpp` 1949). Blocks the box after a drop.
- Hint words with none in the list: the line while dragging, a drop on nothing, a drop on a knob that cannot take the source, the line after a drop, a macro's name, a ring under the mouse, the count. The two-faces mock-up printed "Drop {source} on any ringed knob.", "Dropped on nothing. Drop it on a knob.", "{name} is set by hand only." and "{source} now moves {name}. Set how much in the box, or remove it."; they are not in the approved list. Blocks the hint line for the drag.

## Not in this package

- Dragging a source onto the Matrix, or from the Matrix onto a knob.
- A knob's right-click menu (TODO 29, D402), which stays as it is.
- The Matrix's grid making a first modulation to a setting no row uses yet (its grid shows only targets in use).
- Anything in the engine.

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per change, and only the tests the change touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at the end, both programs.
- Nothing may put a window on the user's screen: the test program calls `coolsynth::diag::keepFailuresOffTheScreen()` first; never a loop that waits and kills; no app, no host, no screen control.
- After a change to a processor header, rebuild every plugin target before believing a hosted test's crash: a stale object in the shared build folder is the first suspect; run "Hosted VST3" after.
- Sections are opaque with one kept image, controls paint only what moves; rows and cards are pooled and never deleted inside their own click (WP05's fault).
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- Commit on `main` by path with a message file after each checked chunk; no heredocs; no branches. `git pull --rebase` before each push: a Linux session pushes to the same `main`.
- `TODO.md` item 42 before and after; the README and docs in proportion.
- The report: what was built with paths and commits; the numbers measured; what could not be checked; the questions for the user, each with what it blocks.
