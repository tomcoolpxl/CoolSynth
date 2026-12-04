# WP09, drag to modulate

Not built. It follows WP06 (the rack, the knob's box) and WP08 (the source strip, the modulator row), both built.
Decided in D375 and D389 (the drag, 25 %, amounts in the box and on the ring, two rings and a count), D401 (the word is "modulation"), D415 (what the lead's agent found to fix), D420 (the drag's look, the macro's grip, the LFO's ring, the count, the compact bar, the box after a drop), D421 (the edge of dialogs and boxes) and D422 (band, ring, moving arc and dot).
The measures are listed below; each point under "What to build" names its decision and its drawing.
No engine change. The saved formats stay 20 and 19 (D423).
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (WP09 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

A modulation is made with the mouse where the setting is, not only in the Matrix.
- A source chip, or a macro's name, is dragged onto a knob or a bar; the knob then has a new modulation at 25 %.
- The knob shows its modulations as rings, with the value in use moving along them, and an amount is changed in the knob's box or by dragging that modulation's ring.

Judged by: a modulation made by one drag and found again from the knob.

## The measures

- `docs/design/mockups/coolsynth-two-faces.html`, lid open: what can be dragged, when a press becomes a drag, what a drop does. Its clean dark look is not the look, and where it differs from the etched pages below they win (it dims the other knobs; D420 does not).
- `docs/design/mockups/coolsynth-etched-window.html`, "Lid open" and "A card unfolded, a knob's box": the rings, the knob's box, a compact bar's modulation strip, in graphite and silver.
- `docs/design/mockups/coolsynth-etched-chips.html`: the chips as they are.
- `docs/design/mockups/coolsynth-etched-questions-2.html`, the views of D420, with the way the user picked:
  - `?q=1` way A: the drag (a copy of the chip, lit rings).
  - `?q=2` way B: the macro's grip.
  - `?q=3` way B: an LFO's ring both ways.
  - `?q=4` way A: the count "+2".
  - `?q=5` way A: a compact bar, one strip as built.
  - `?q=7` way A: the box beside the knob.
  - `?q=6` (the small knob) is overtaken by D422.
- `docs/design/mockups/coolsynth-etched-modulation-explained.html?q=5` and `?q=6`: what a modulated knob shows, the builder's reference (D422). `?q=5` the large knob labelled and the 58, 44 and 18 knobs; `?q=6` the P2 Ladder card beside a very narrow Reverb card, at real size and twice.
- `docs/design/mockups/coolsynth-etched-questions-5.html`, way C: the edge of the knob's box (D421).
- Measure every page with one CSS pixel on one device pixel (the packages' README says how).

## Found out by the lead (2026-12-04, from the code at 4d2ea6d)

Already built.
- Rings: `kit::drawKnobMoving` draws any number of rings, each 2.6 wide, the first 7.5 outside the body, then 3 apart, each its own colour and its own from and to (`src/ui/kit/Draw.cpp` 336 to 345, `Ring` in `Draw.h` 20).
  - The live dot sits on the first ring's radius, r + 7.5, radius 2.2, in the skin's `live` colour (`Draw.cpp` 351 to 355).
- The rack fills them in `Rack::ringKnob` (`src/plugin/panel/Rack.cpp` 2729): one ring per row of `ModRoutings::movers`, built-in rows included, from the knob's value to value plus amount, in `Rack::sourceColour`.
  - Card knobs, the unfolded card's further knobs and the modulator row's knobs have them; the Play strip's knobs never call `ringKnob`.
  - A knob under 30 (a very narrow card's small knob) draws no ring and no live dot (`Draw.cpp` 116, 303; `Rack.cpp` 866). D422 changes this: see "What a modulated knob shows".
- The knob's box (`Rack.h` 178 to 214, `Rack::openBox`): opened by a click on a knob's or bar's name, 320 wide; a row per modulation with the source's dot, its name, an amount bar dragged left or right (Shift fine, double-click none, the wheel, one undo step a drag), remove; built-in rows lettered "fixed" with no amount or remove; "Show in the matrix ›" and "Reset" at its foot.
- `ModRoutings` (`src/interface/ModRoutings.*`): `rows`, `movers`, `canBeMoved`, `freeRows`, `add` (one `performUndoableEdit`, the first free row), `setAmount` (inside `beginDrag` one undo step a drag), `remove`.
- The Matrix's grid makes a modulation at 50 % on a double-click (D378, `Matrix::makeAt`, `Matrix.cpp` 1203) and writes the notices for a full layer.
- A compact bar shows its first modulation only, as a 3 px line along its foot (`Rack.cpp` 289 to 294, `Draw.cpp` 391 to 396).
- The value in use (the live dot) comes from `Rack::liveValueOf` (`Rack.cpp` 142 to 145): a source's, a filter's or an effect's setting; none for a slot's level, pan, pitch and amount or the Amp and Notes cards.
  - Since D423 the live record (engine 01d3d5f, 6356 bytes) also carries a generator's level, pan and pitch in use and each Amp's level and pan in use (`LiveSlot`, `ampLevelDb`, `ampPan` in `LiveTap.h`); `liveValueOf` reads none of them yet.

Missing.
- No drag anywhere: no `DragAndDropContainer`, `DragAndDropTarget` or `startDragging` in `src`. A chip only clicks (`Sources.cpp` 540 to 548); a macro's name is painted into the Play strip's kept image and takes no mouse (`PlayStrip.cpp` 607); a "Free" macro knob has no parameter bound (`PlayStrip.cpp` 369).
- No count of further modulations by a knob's name (`paintKnobName`, `Rack.cpp` 1115 to 1121); the count shows only in the hint line's "mod:" list.
- Every ring is drawn: a knob with five modulations draws five.
- No ring can be dragged.
- `ModRoutings` cannot say which settings a source can reach. `add` checks neither the source nor an existing row: a voice's source (Env 1, LFO 1) put on an effect's setting makes an effect route the engine ignores (`EffectRoutes.h` 47 to 57, 77; `isPartWideSource` is used only by `BankFile.cpp` 561), and the same source on the same setting twice makes two rows. D415 records it, also from the Matrix's grid.
- Words that promise a drag ship already: the chip's hint "drag onto a knob: modulate" (`Sources.cpp` 504), the strip's label "Drag onto a knob" (652), "Not used. Drag onto a knob." (1034), the Matrix's "New modulation: drag a source onto a knob" (1403), and its MCP text "(in a later version)" (1356).
- "routing" is still in the MCP's texts (`Matrix.cpp` 853 and 877, `Rack.cpp` 2269) and in the undo names (`ModRoutings.cpp` 402, 452 to 482).

## Found out first, by whoever builds it

Before building, read the code and write a short "Found out, by the builder" section into this file.
- How a drag can run on the board, which is one component scaled by one transform: JUCE's `DragAndDropContainer` with its drag image under that transform, or the board's own mouse handling. Say which, and why.
- Which knobs and bars `canBeMoved` passes, part by part: the cards' knobs and bars, the unfolded cards' further knobs, the effects row's whole, narrow and very narrow cards, the modulator row's knobs, the Play strip's Always knobs, the tab row's Balance, Detune and Spread.
- For each kind of source, which of those it can reach: a matrix row in its own layer, an effect route (part-wide sources only, `isPartWideSource`), the master effects through either layer's routes; and what a macro dragged while a layer's tab is in view reaches.
- Which sources swing below zero in the engine (the LFOs, and whether the Global LFOs, Chaos, Drift, Step Seq, Key and Pitch Bend do), for the ring's rule below.
- For each knob that can be moved, whether the record gives a value in use for the moving arc and dot: as `liveValueOf` reads today, the D423 fields it does not read yet, and those with none.
- Where a press on a ring can be told from a press on the knob's body: the ring's radius on a 44 and a 58 knob and on the 18 knob, the room left inside the knob's component, what the kit's knob does with a press there today.
- Where D420's placement (right of the knob, else left, inside the window) puts the box for every knob on a card, unfolded card, effects card and the modulator row, today a GAP at `Rack.cpp` 1949.
- What a frame costs while a drag is on with every slot filled: every target lit at once is a repaint of every knob; and with the moving arc on every modulated knob in view.

## What to build

The model (D389, D415).
- `ModRoutings` says whether a source can reach a setting: the setting can be moved (`canBeMoved`), the source is allowed for that kind of destination (a voice's source never on an effect route), and the layer has a free row of that kind.
- `add` refuses a source the destination cannot take, and an existing row with the same source and setting, so a drop never makes a dead or doubled row.
- Both checks get tests; the Matrix's grid uses the same check before it makes a row (D415).

What is dragged (D389, D420, the two-faces mock-up).
- Any chip of the source strip, used or not, and a macro's name on the Play strip, a "Free" macro's too.
- A press becomes a drag after 5 px of movement; a press that does not move stays a click, so a chip is still chosen by a click (WP08).
- A "Free" macro dropped on a knob makes that macro read by the layer; the strip then binds its knob as WP07 built it.
- A macro's name shows that it can be dragged by a grip, six small dots before the name (D420, `questions-2.html?q=2` way B).
  - The grip is 5 wide and 7 high, its right edge 4 before the name, on the name's middle; dots of radius 0.8 at x 1 and 4, y 1, 3.5 and 6, in the dim lettering (`--dim`).
  - The view draws it on every macro, the four "Free" ones too (drawn at 40 %, as the Free knob is).

While dragging (D420, `questions-2.html?q=1` way A).
- A small copy of the chip follows the pointer: 74 by 22, its edge in the source's colour, its name, the floating shadow (`--f`), 12 right of and 14 under the pointer's tip.
- A dotted line runs from the chip's place on the strip to the pointer, the user's own addition. No view draws it dotted: see "Not decided".
- Every knob that can take the dragged source gets a full ring, 0 to 1, in the source's colour, as the next ring outside those it has (the kit's ring, 2.6 wide, r + 7.5 + 3 for each ring it already draws).
- Nothing is dimmed (over way B's dot with the rest dimmed, and way C's line with rings and dimming).
- "Can take" is the model's check above, for that source, not the setting's own flag alone (the two-faces mock-up lights every setting that can be moved, whatever the source; the view lights only what Env 2 can reach).
- How a compact bar, a very narrow card's small knob and a knob that already draws two rings light: see "Not decided".

A drop (D389, D420, the two-faces mock-up).
- On a knob or bar that can take the source: a new modulation at +25 %, one undo step, and the knob's box opens on that knob.
- On a knob the source already moves: no new row; the box opens.
- On a knob or bar that cannot take it, or on nothing: nothing is made, and the hint line says so.
- A full layer is refused with the Matrix's notice for it.
- Drops on compact bars work as on knobs.
- The box opens beside its knob, so the knob and its new ring stay in view and the box stays inside the window (D420, `questions-2.html?q=7` way A).
  - Right of the knob: its left 8 after the knob's right edge, its top on the card's top.
  - Left of the knob where the window has no room on the right; moved in to stay inside the window.

What a modulated knob shows (D420, D422, `coolsynth-etched-modulation-explained.html?q=5` and `?q=6`, approved: "That's all good").
- The band: where the knob is set, as built (3.4 wide at r + 2.7 on the 58 and 44 knobs).
- The ring: the range a modulation sweeps, as built (2.6 wide at r + 7.5).
  - An LFO's ring runs both ways, from the value less the amount to the value plus the amount (D420, `questions-2.html?q=3` way B); every other source's runs one way, as built. Which other sources count as swinging both ways: see "Not decided".
- The moving arc: on the ring's track, from the set value to the value in use, round ends, in the live dot's colour (the page's `--ptr`: #f4f1ea on graphite, #16181b on silver; the kit's `live`).
  - On the 58 and 44 knobs the arc is 0.6 of the ring's width (1.56), so the ring's two edges stay visible along it.
- The dot at the arc's tip, in the same colour, radius 2.2 on the 58 and 44 knobs, as built.
- The band then always means where the knob is set, also when the value swings below it (D422).
- On the 18 knob of a very narrow card, all four marks (D422): the ring at the body's radius plus 5.5 (10.5 from the middle), 1.5 wide; the arc the ring's full width, 1.5; the dot radius 1.3; the band as built (2.2 wide at r + 2). This replaces "no ring and no dot under 30".
- The arc and the dot show while the value in use differs from the knob's own, as the live dot does (D387); the page's arc shrinks to its round end where they meet.
- Contrast, measured on the page: every mark at least 3 against its ground but the orange band on silver, 2.37, the approved band colour, kept (D422).
- Where the arc sits so the four marks stay apart, and what gives way on the 18 knob, was left to the builder's measure (D422); the two approved views are that measure. Check the built marks against them at real size, both looks.

Rings (D389, D420).
- A knob draws two rings: the two modulations with the largest amounts. What "largest" means with signs and with the engine's fixed connections: see "Not decided".
- Further modulations show as a count by the knob's name: "+2", the number of those without a ring (D420, `questions-2.html?q=4` way A).
  - In the name's own lettering, in the dim lettering (`--dim`), 3 after the name, on the name's baseline.
  - Where a card has no room beside the name the count is left out; the box lists every modulation, as it does.
- Every knob that can be moved follows this, the Play strip's included if `canBeMoved` passes any of them.
- A ring is dragged to set its modulation's amount (D389, over the box alone and over Vital's small amount knob), one undo step a drag through `beginDrag` and `endDrag`, as the box's bar is. How it is dragged: see "Not decided".

Compact bars (D420, `questions-2.html?q=5` way A).
- One strip, as built: the first modulation as a 3 px line along the bar's foot; a second modulation shows only in the box (over two strips, which crowd the value, and over a dot, which costs the name).

The knob's box.
- As built (WP06), with the words of `WP11-hint-words.md`. New in it: it opens after a drop, placed as above (D420).
- It gets the dialogs' edge (D420: "it is a little dialog"; D421, `questions-5.html` way C), as Preferences, the browser, the menus and the small boxes get it:
  - A 1 px edge in #6e675a on graphite and #0e0f11 on silver.
  - A hairline of light just inside its top edge, the caps' own (`--caplit`: white at 14 % on graphite, white on silver).
  - The dialogs' shadow on that page: 0 4 0 black at 34 %, then 0 9 0 black at 15 %.

The word (D401).
- "modulation" on the panel, "mod" where room is short, never "routing": the MCP's texts at `Matrix.cpp` 853 and 877 and `Rack.cpp` 2269, and the undo names in `ModRoutings.cpp`, if a host or the panel can show them.
- The Matrix's MCP text loses "(in a later version)" once the drag works.

## Lines that must coincide (D406)

Alignment to shared lines outranks a drawing's own pixels.
- A knob's count sits on its name's line, on the same baseline as the name, and on whole pixels.
- A macro's grip on its name's middle; the grip's right edge the same 4 before every macro's name.
- The box after a drop: its top on the card's top line.
- The box's rows keep the middles "Panel: alignment" holds today (`tests/PanelAlignmentTests.cpp` 403).
- The rings keep the kit's radii: a second ring 3 outside the first on the 58 and 44 knobs; the moving arc centred on its ring's track.
- Add each new line to "Panel: alignment" as a measured check, from the laid-out parts, as D414's builder did.

## The words

From `WP11-hint-words.md`, as built.
- Chip: `LFO 1 · click: edit · drag onto a knob: modulate`; unused: `Key · not used · drag onto a knob: modulate`.
- Knob: `A · P2 Ladder · Cutoff: 12.0 kHz · mod: Warmth -35 %, Env 2 · drag · Shift: fine · double-click: reset`.
- Knob's name: `A · P2 Ladder · Cutoff · click: modulation`.
- Unused macro: `Macro 6: not assigned`.
- The box: `Close · click`, `Show in Matrix · click`, `Reset Cutoff · click`, `Warmth → Cutoff: -35 % · drag · Shift: fine · double-click: 0`, `Remove modulation · click`, `No modulation. Drag an envelope, LFO or macro here.`, `Can't be modulated.`
- Refused, as the Matrix's notices: `Layer A: all 24 mod slots in use.`, `Layer A: all effect mod slots in use.`, `Warmth can't modulate A · P2 Ladder · Cutoff.`, `A · Amp · Pitch can't be a destination here.`

Printed on the approved drawings, kept as approved (WP11, "Still open").
- `Drag onto a knob` (the strip's label), `Free`, `fixed`, `+2` (the count, D420), `Show in the matrix ›` and `Reset` (the box's foot).

Not in the list, flagged.
- The box's printed `Show in the matrix ›` and its hint `Show in Matrix · click` differ, against D403's rule that printed words and their hint match. As built in WP06; not this package's to change unless the lead says so.
- The two-faces mock-up's lines are not approved (see "Not decided").

## Names for the MCP and the tests

- `macro.N.name` for a macro's name as something to drag.
- `<knob>.ring.1` and `<knob>.ring.2` for a knob's two rings, `<knob>.count` for its count.
- `read_screen` says, for a knob, each modulation with its amount, which two have rings, the count, and the value in use the arc ends on; while a drag is on, the source and the names of the lit targets.
- The MCP's `click` cannot drag: add a `drag` from one name onto another, so the lead can make a modulation in the running app as a player does.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin, each read and compared with its page before reporting:
  - A modulated knob at 58, 44 and 18, an LFO moving it both ways, against `modulation-explained.html?q=5`.
  - The P2 Ladder card with an LFO on Cutoff and a macro on Resonance beside a very narrow Reverb card with Global LFO 1 on Damping, against `?q=6`.
  - A knob with one, two and four modulations, the last with "+2", against `questions-2.html?q=4` way A.
  - A drag in progress from Env 2 with the lid open (the chip's copy, the line, the lit rings), against `questions-2.html?q=1` way A; the same from a macro's name.
  - The Play strip's macro names with their grips, against `questions-2.html?q=2` way B.
  - The box just after a drop, beside its knob, with its edge, against `questions-2.html?q=7` way A and `questions-5.html` way C; and one where the box goes left of its knob.
  - A compact bar with two modulations.
- Tests: a drag from a chip and from a macro's name onto a knob, a bar and nothing; the new row at +25 % and one undo step; a source already on the knob makes no row; a voice's source on an effect's knob makes no row; a full layer's notice; which targets light for an envelope, an LFO, a macro and Velocity; the two largest rings and the count; an LFO's ring both ways; the arc from the set value to the value in use; the 18 knob draws ring, arc and dot; the box beside the knob, inside the window; a ring dragged changes its amount as one undo step; a press that does not move still chooses the chip; every new name inside its section; "Panel: alignment" with the new lines.
- The frame time while a drag is on with every slot filled, with one ring dragged, and with every knob in view modulated and moving, against WP08's numbers.

## Not decided

Each blocks the part named; the lead asks the user, one question at a time, each with a view that shows only its options (D414).

Questions for the user.
- The dotted line while dragging (D420, the user's own addition): its dots, width and colour. Nothing drawn yet; the nearest is way C's solid 2 px line in the source's colour on `questions-2.html?q=1`. Blocks the line.
- What follows the pointer when a macro's name is dragged: a macro has no chip to copy. Nothing drawn yet. Blocks the drag from the Play strip.
- How a target lights when it is a compact bar, a very narrow card's small knob, or a knob that already draws two rings (a third ring runs over the neighbouring knobs, D389). Nothing drawn yet. Blocks those targets' light.
- How a ring is dragged: along its arc or up and down, how a press on it is told from a press on the knob, Shift for fine, a double-click to none or not. Nothing drawn yet. Blocks the ring's drag.
- Which two modulations get rings: the largest by size whatever their sign, and whether the engine's fixed connections (Env 1 to level, Pitch Bend, drawn as full rings today, `ModRoutings.cpp` 309) take a ring and count. Drawn: `questions-2.html?q=4`, with four positive amounts only. Blocks the ring rule.
- Which sources besides the LFOs swing both ways on the ring (the Global LFOs, Chaos, Drift, Step Seq, Key, Pitch Bend). Drawn: an LFO only (`questions-2.html?q=3`, `modulation-explained.html?q=5`). Blocks the ring rule.
- A knob with two rings: which ring's track the moving arc and its dot follow (the built dot sits on the first ring). Nothing drawn yet: the approved views draw one modulation a knob. Blocks the arc on such knobs.
- A modulated knob whose value in use the record does not carry (see "Found out first"): band and ring only, or no ring either. Nothing drawn yet. Blocks the marks on those knobs.
- Whether a very narrow card's small knob, the tab row's three wells and the Play strip's Always knobs take a drop. The small knob's marks are drawn (`modulation-explained.html?q=6`); the wells and the Always knobs, nothing drawn yet. Blocks the drop on those.
- Hint words with none in the list: the line while dragging, a drop on nothing, a drop on a knob that cannot take the source, the line after a drop, a macro's name (and its grip), a ring under the mouse, the count. Nothing approved; the two-faces mock-up printed "Drop {source} on any ringed knob.", "Dropped on nothing. Drop it on a knob.", "{name} is set by hand only." and "{source} now moves {name}. Set how much in the box, or remove it." Blocks the hint line for the drag.

Gaps for the lead, no look of their own.
- The box opened by a click on a knob's name, not after a drop: D420 places the box after a drop; whether the click opens it the same way is not said. Blocks the box's placement on a click.
- D420 asks for "the stronger edge and shadow that dialogs and boxes get"; D421's way C, picked over way D's deeper shade, keeps the dialogs' shadow and strengthens the edge only. This paper follows D421.
- Which 58 knobs can be modulated: D422 draws the 58 knob with a ring, and the Play strip's 58 knobs are the macros, which are sources; the Always knobs are 44. Blocks nothing until the drop on the Play strip is settled.
- D421's edge on Preferences, the controller card and the menus already built: neither this package nor WP10 owns them.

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
