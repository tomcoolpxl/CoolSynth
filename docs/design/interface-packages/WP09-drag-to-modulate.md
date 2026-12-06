# WP09, drag to modulate

Not built. It follows WP06 (the rack, the knob's box) and WP08 (the source strip, the modulator row), both built.
Decided in D375 and D389 (the drag, 25 %, amounts in the box and on the ring, two rings and a count), D401 (the word is "modulation"), D415 (what the lead's agent found to fix), D420 (the drag's look, the macro's grip, the LFO's ring, the count, the compact bar, the box after a drop), D421 (the edge of dialogs and boxes), D422 (band, ring, moving arc and dot), D425 (the behaviours settled by convention, from `WP09-WP10-by-convention.md`), D427 (the five views of `coolsynth-etched-questions-6.html`) and D429 (the hint lines, `WP11-hint-words-packages-9-10.md` with the first candidate of each pair, and the lead's calls on the behaviours they rest on).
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
- `docs/design/mockups/coolsynth-etched-questions-6.html`, the views of D427, each way A:
  - `?q=1`: the dotted line.
  - `?q=2`: what lights on a compact bar, a small knob and a knob with two rings.
  - `?q=3`: the moving arc and dot on a knob with two rings.
  - `?q=4`: a macro's name dragged.
  - `?q=5`: a drop on the Amp card's Level, and the box at the knob's left.
- `docs/design/mockups/coolsynth-etched-questions-5.html`, way C: the edge of the knob's box (D421).
- Measure every page with one CSS pixel on one device pixel (the packages' README says how).

## Found out by the lead (2026-12-04, from the code at 4d2ea6d)

Already built.
- Rings: `kit::drawKnobMoving` draws any number of rings, each 2.6 wide, the first 7.5 outside the body, then 3 apart, each its own colour and its own from and to (`src/ui/kit/Draw.cpp` 336 to 345, `Ring` in `Draw.h` 20). A ring shorter than 0.0001 is skipped but keeps its place, so the next ring moves out.
  - The live dot sits on the first ring's radius, r + 7.5, radius 2.2, in the skin's `live` colour (`Draw.cpp` 351 to 355).
- The rack fills them in `Rack::ringKnob` (`src/plugin/panel/Rack.cpp` 2729): one ring per row of `ModRoutings::movers`, built-in rows included, from the knob's value to value plus amount, in `Rack::sourceColour`; a negative amount's ring already runs down from the value.
  - Card knobs, the unfolded card's further knobs and the modulator row's knobs have them; the Play strip's knobs never call `ringKnob`.
  - A knob under 30 (a very narrow card's small knob) draws no ring and no live dot (`Draw.cpp` 116, 303; `Rack.cpp` 866). D422 changes this: see "What a modulated knob shows".
- The engine's fixed connections reach a knob in two cases only: Env 2 and Velocity to P1's first value, a filter's Cutoff (`ModRoutings.cpp` 287 to 316; amounts `env2ToP1`, 0.2 by default, and `velToP1`, 0 by default). Env 1 and Velocity to the layer's loudness, the Mod Wheel to LFO 1's depth and Pitch Bend to pitch have no knob to ring (D425's correction).
- The knob's box (`Rack.h` 178 to 214, `Rack::openBox`): opened by a click on a knob's or bar's name, 320 wide; a row per modulation with the source's dot, its name, an amount bar dragged left or right (Shift fine, double-click none, the wheel, one undo step a drag), remove; built-in rows lettered "fixed" with no amount or remove; "Show in the matrix ›" and "Reset" at its foot. Its place beside a knob other than the drawing's Cutoff is a GAP (`Rack.cpp` 1949).
- `ModRoutings` (`src/interface/ModRoutings.*`): `rows`, `movers`, `canBeMoved`, `freeRows`, `add` (one `performUndoableEdit`, the first free row), `setAmount` (inside `beginDrag` one undo step a drag), `remove`.
- `canBeMoved` passes exactly the Matrix's destinations that have a knob: a source's values, Level, Pan and Amount; a filter's or shaper's values; LFO 1 and 2 Rate; a layer effect's and a master effect's values (`ModRoutings.cpp` 72 to 84, 208 to 262).
- The panel already marks each source's range: `bothWays` (`Sources.h` 47, `Sources.cpp` 123 to 141), checked against the engine in `WP09-WP10-by-convention.md`.
- The Matrix's grid makes a modulation at 50 % on a double-click (D378, `Matrix::makeAt`, `Matrix.cpp` 1203) and writes the notices for a full layer.
- A compact bar shows its first modulation only, as a 3 px line along its foot (`Rack.cpp` 289 to 294, `Draw.cpp` 391 to 396).
- The value in use (the live dot) comes from `Rack::liveValueOf` (`Rack.cpp` 142 to 145): a source's, a filter's or an effect's setting; none for a slot's level, pan, pitch and amount or the Amp and Notes cards.
  - Since D423 the live record (engine 01d3d5f, 6356 bytes) also carries a generator's level, pan, pitch and amount in use (`LiveSlot`), each Amp's level and pan in use (`ampLevelDb`, `ampPan`) and the LFOs' rate offsets (`lfoRateOctaves`); `liveValueOf` reads none of them yet.

Missing.
- No drag anywhere: no `DragAndDropContainer`, `DragAndDropTarget` or `startDragging` in `src`. A chip only clicks (`Sources.cpp` 540 to 548); a macro's name is painted into the Play strip's kept image and takes no mouse (`PlayStrip.cpp` 607); a "Free" macro knob has no parameter bound (`PlayStrip.cpp` 369).
- No count of further modulations by a knob's name (`paintKnobName`, `Rack.cpp` 1115 to 1121); the count shows only in the hint line's "mod:" list.
- Every ring is drawn: a knob with five modulations draws five.
- No ring can be dragged.
- `ModRoutings` cannot say which settings a source can reach. `add` checks neither the source nor an existing row: a voice's source (Env 1, LFO 1) put on an effect's setting makes an effect route the engine ignores (`EffectRoutes.h` 47 to 57, 77; `isPartWideSource` is used only by `BankFile.cpp` 561), and the same source on the same setting twice makes two rows. D415 records it, also from the Matrix's grid.
- Words that promise a drag ship already: the chip's hint "drag onto a knob: modulate" (`Sources.cpp` 504), the strip's label "Drag onto a knob" (652), "Not used. Drag onto a knob." (1034), the Matrix's "New modulation: drag a source onto a knob" (1403), and its MCP text "(in a later version)" (1356).
- "routing" is still in the MCP's texts (`Matrix.cpp` 853 and 877, `Rack.cpp` 2269) and in the undo names (`ModRoutings.cpp` 402, 452 to 482).
- The small knob's live dot is built on its band, at 7 from the middle (D431's build, `Knob.cpp` 228), while D422's approved drawing has the small knob's ring, arc and dot at 10.5. The drawing holds: this package moves the dot to the ring's radius with the arc (found by the drawing agent of `coolsynth-etched-questions-11.html`, 2026-12-05).
- Three points of "Not decided" are drawn for the user in `docs/design/mockups/coolsynth-etched-questions-11.html`, views 1 to 3, and answered in D444: the box from a name opens where it opens today; a small knob shows one ring and, while a source is dragged, its card's outline lit; the Semitone knob draws the pitch's moving arc and dot; a Free macro's line is `Free · Macro 6: not assigned`.

## Found out first, by whoever builds it

Before building, read the code and write a short "Found out, by the builder" section into this file.
- How a drag can run on the board, which is one component scaled by one transform: JUCE's `DragAndDropContainer` with its drag image under that transform, or the board's own mouse handling. Say which, and why.
- For each kind of source, which knobs and bars it can reach: a matrix row in its own layer, an effect route (part-wide sources only, `isPartWideSource`), the master effects through either layer's routes; and what a macro dragged while a layer's tab is in view reaches.
- Where a press on a ring can be told from a press on the knob's body on the 44 and 18 knobs: the ring's radius, the room left inside the knob's component, what the kit's knob does with a press there today (D425 leaves the line between them to the builder's measure).
- Where D420's placement (right of the knob, else left, inside the window) puts the box for every knob on a card, unfolded card, effects card and the modulator row.
- How the LFO rate in use is worked out from `lfoRateOctaves` (the knob's rate times 2 to that power, `Voice.cpp` 592 to 593), and when Sync makes the knob's own rate unused.
- What a frame costs while a drag is on with every slot filled: every target lit at once is a repaint of every knob; and with the moving arc on every modulated knob in view.

## Found out, by the builder (2026-12-06, bundles 1 to 3)

The drag mechanism.
- The board's own mouse handling, with one overlay over the board (`DragLayer`, `src/plugin/panel/Drag.h`), not JUCE's `DragAndDropContainer`.
- The container draws its drag image as a snapshot of the source in a component of its own, outside the board's one scale transform, and finds targets by `DragAndDropTarget` on each component (docs.juce.com, `DragAndDropContainer`). Here the lit rings, the copy and the dotted line all have to be drawn at the board's scale, and the targets are knobs that already exist.
- So a chip or a macro's name runs a small press tracker (`PressDrag`, 5 px), the rack finds the target under the tip itself (`Rack::dropTargetAt`), and the overlay draws the copy, the line and the lit marks. The overlay takes no mouse.

What each kind of source reaches (`ModRoutings::reach`, measured on Supersaw's layer A).
- A voice's source (the envelopes, LFO 1 and 2, Velocity, Key, Random, Drift): a matrix row in its own layer. Every movable knob and bar on the layer's cards, the Amp's Level and Pan, and the modulator row's LFO Rates. Never an effect: Env 1 lit 11, LFO 1 11, Velocity 10.
- A part-wide source (Global LFO 1 and 2, Global Env, Step Seq, Chaos, the macros, Mod Wheel, Pitch Bend, Aftertouch, Expression): the same, plus the layer's insert effects and the master effects through the layer's effect routes. Global LFO 1 lit 18 (seven of them the master's Delay and Reverb), Warmth (macro 1) 16, fewer as it already moves two.
- A macro dragged while a layer's tab is in view reaches that layer and the master effects. The other layer is not on screen and is not lit.
- A setting already moved by the source does not light; a drop on it opens its box.

A ring press against a body press.
- The 44 knob: body r = 11. The body takes a press out to r + 5.3 (16.3 from the middle), the band included. The first ring from 16.3 to 20, the second from 20 to 23.
- Rings only within 143 degrees either side of the top (the travel's 135 and 8 more), so the open gap under the knob stays the body's.
- The 18 knob: the body to 8.9 from the middle; the ring from 8.9 to 12, where no neighbouring small knob's middle is nearer.
- Before, a press anywhere in the knob's box turned the knob; the box outside the body had no other use. `hitTest` now also takes a drawn ring outside the box.

The box after a drop, by knob.
- The box is 320 wide. Right of the knob's 48 column, 8 after it, its top on the card's top: every lit knob on G1, P1 and P2, and the master's Delay and the Reverb's first two knobs, measured for Global LFO 1 and Env 1 on Supersaw.
- Left of it, 8 before, where the window has no room on the right: the Amp's Level and Pan, and the Reverb's Mix and Shimmer (the drop-amp-level picture: its right edge at 1044, the knob's column at 1052).
- None had to be moved in further. The list per knob is in the "Panel: the rack, worked" log.

The LFO rate in use.
- The engine scales each voice LFO's rate by 2 to the power of `lfoRateOctaves`, held within 8 octaves (`Voice.cpp` 676). The knob's Hz times that factor is the rate in use.
- With Sync on the knob's Hz is not used: the rate follows the tempo, and no arc or dot is drawn (`Rack.cpp` 176).

A frame during a drag (Debug, 175 %, software renderer; WP08: 3.8 ms a live pass with a note on three LFOs, 4.2 ms every slot filled; budget 3).
- Measured on Supersaw, over three runs; not with every slot filled.
- One move: 6.0 to 7.6 ms median, 6.5 to 9.3 worst. The board under the copy costs 1.9 to 2.4 ms; the drag's own drawing 0.3 to 0.4 ms.
- The first frame, every lit part asked on its own: 12 to 21 ms; as one rectangle 15 to 21 ms; the whole board 55 to 86 ms.
- One step of a ring drag repaints the knob, 0.53 ms (worst 0.58), and the hint line, 0.91 ms: within the budget.
- Over WP08's budget in Debug. The cost is the board under the copy, not the drag. Noted in `REVISIT.md`.

## What to build

The model (D389, D415).
- `ModRoutings` says whether a source can reach a setting: the setting can be moved (`canBeMoved`), the source is allowed for that kind of destination (a voice's source never on an effect route), and the layer has a free row of that kind.
- `add` refuses a source the destination cannot take, and an existing row with the same source and setting, so a drop never makes a dead or doubled row.
- Both checks get tests; the Matrix's grid uses the same check before it makes a row (D415).

What takes a drop (D425, D427).
- Every control `canBeMoved` passes, for a source that can reach it: the cards' knobs and bars, an unfolded card's further knobs, the modulator row's LFO 1 and LFO 2 Rate, every effect knob on whole, narrow and very narrow cards, the very narrow card's small knob, the master effects (D425).
- The Amp card's Level and Pan take the drop too: it makes the modulation of the layer's loudness or pan that the Matrix names after these knobs, "A · Amp · Level" and "A · Amp · Pan", and the knob shows its ring; the knob's own setting stays where it is (D427, `questions-6.html?q=5` way A).
- Not the Play strip's Always knobs, the tab row's Balance, Detune and Spread, the macros' own knobs, or any other setting `canBeMoved` refuses: they do not light during a drag (D425).

What is dragged (D389, D420, D427, the two-faces mock-up).
- Any chip of the source strip, used or not, and a macro's name on the Play strip, a "Free" macro's too.
- A press becomes a drag after 5 px of movement; a press that does not move stays a click, so a chip is still chosen by a click (WP08).
- A "Free" macro dropped on a knob makes that macro read by the layer; the strip then binds its knob as WP07 built it.
- A Free macro's knob reads `Free · Macro 6: not assigned` (D444).
- A macro's name shows that it can be dragged by a grip, six small dots before the name (D420, `questions-2.html?q=2` way B).
  - The grip is 5 wide and 7 high, its right edge 4 before the name, on the name's middle; dots of radius 0.8 at x 1 and 4, y 1, 3.5 and 6, in the dim lettering (`--dim`).
  - The view draws it on every macro, the four "Free" ones too (drawn at 40 %, as the Free knob is).

While dragging (D420, D427).
- A small copy of the chip follows the pointer (D420, `questions-2.html?q=1` way A): 22 high, its edge in the source's colour, its name, the floating shadow (`--f`), 12 right of and 14 under the pointer's tip.
  - It is 74 wide at least and grows to hold a longer name (Global LFO 1, Global LFO 2, Rel Velocity): a name is never cut (D427).
  - A macro's name dragged gets the same copy, with the macro's name, its edge in the macro's colour (D427, `questions-6.html?q=4` way A).
- A dotted line runs from the middle of the chip's top, on the strip, to the pointer's tip: round dots 2 across, 4 apart (the page's stroke 2 with round caps, dashes "0 6"), in the dragged source's colour (D427, `questions-6.html?q=1` way A).
- Every knob that can take the dragged source gets a full ring, 0 to 1, in the source's colour, as the next ring outside those it has (the kit's ring, 2.6 wide, r + 7.5 + 3 for each ring it already draws); a knob that already draws two rings gets it on the third track, outside them (D420, D427, `questions-6.html?q=2` way A, "added outside").
- A very narrow card's small knobs do not change while a source is dragged; the card's outline is lit instead, 1 px, radius 6, in the source's colour (D444 view 2, pick C).
  - A very narrow card where one small knob can take the source and another cannot is not drawn: nothing is built for it, and such a card does not light.
- A compact bar that can take it lights its whole edge in the source's colour; its strip stays (`questions-6.html?q=2` way A).
- Nothing is dimmed (over way B's dot with the rest dimmed, and way C's line with rings and dimming).
- "Can take" is the model's check above, for that source, not the setting's own flag alone.

A drop (D389, D420, D425, the two-faces mock-up).
- On a knob or bar that can take the source: a new modulation at +25 %, one undo step, and the knob's box opens on that knob.
- On a knob the source already moves: no new row; the box opens (D425's paper, as Vital reuses the connection).
- On a knob or bar that cannot take it, or on nothing: nothing is made, and the hint line says so.
- Esc during a drag cancels it: nothing is made, nothing stays lit (D429, the lead's call).
- A full layer is refused with the Matrix's notice for it.
- Drops on compact bars work as on knobs.
- The box after a drop opens beside its knob, so the knob and its new ring stay in view and the box stays inside the window (D420).
  - Right of the knob: its left 8 after the knob's right edge, its top on the card's top (`questions-2.html?q=7` way A).
  - Left of it where the window has no room on the right: its right edge 8 before the knob's left edge, its top on the card's top (`questions-6.html?q=5` way A, after the drop on the Amp's Level); moved in to stay inside the window.
- The box opened by a click on a knob's name opens where it opens today, as built in WP06; only a box opened by a drop takes D420's place (D444 view 1, pick C).

What a modulated knob shows (D420, D422, D425, D427; `modulation-explained.html?q=5` and `?q=6`, approved: "That's all good").
- The band: where the knob is set, as built (3.4 wide at r + 2.7 on the 58 and 44 knobs).
- The rings: the range each modulation sweeps, as built (2.6 wide at r + 7.5, the second 3 outside).
  - A ring runs both ways, from the value less the amount to the value plus the amount, when its source runs both ways and the row's curve is not Unipolar, or when its Via source runs both ways (D420, D425).
  - Both ways: LFO 1, LFO 2, Global LFO 1, Global LFO 2, Step Seq, Chaos, Drift, Key, Random, Pitch Bend. One way: Env 1, Env 2, Env 3, Global Env, Velocity, Rel Velocity, Aftertouch, Mod Wheel, Expression and the macros (D425, as `bothWays` has it). The rule follows the source's range, not what it plays.
  - A negative amount's ring runs down from the set value, in the source's colour, as built; no other colour or mark for the sign (D425).
- One moving arc and one dot show one value: the sum in use of every modulation on that setting (fixed connections, Brightness and Space included, held in the knob's range), for the newest voice (D425).
  - The arc lies on the first ring's track, from the set value to the value in use, round ends, in the live dot's colour (the page's `--ptr`: #f4f1ea on graphite, #16181b on silver; the kit's `live`) (D422).
  - On a knob with two rings the arc and its dot stay on the first ring's track, where a knob with one ring draws them (D427, `questions-6.html?q=3` way A).
  - On the 58 and 44 knobs the arc is 0.6 of the ring's width (1.56), so the ring's two edges stay visible along it.
  - The dot at the arc's tip, in the same colour, radius 2.2 on the 58 and 44 knobs, as built.
- The band then always means where the knob is set, also when the value swings below it (D422).
- On the 18 knob of a very narrow card, all four marks (D422): the ring at the body's radius plus 5.5 (10.5 from the middle), 1.5 wide; the arc the ring's full width, 1.5; the dot radius 1.3; the band as built (2.2 wide at r + 2). This replaces "no ring and no dot under 30".
  - The 18 knob draws ONE ring, its largest modulation's; the box lists the rest (D444 view 2, pick C). The live dot sits at 10.5 with the arc.
- The arc and the dot show only while the record gives a value in use that differs from the knob's own (D387, D425); the page's arc shrinks to its round end where they meet.
  - A setting with no value in use shows band and rings, no arc and no dot: a silent layer's knobs, an LFO Rate with Sync on (D425).
- Owner of the live dots that were missing: this part also draws the arc and dot for a generator's level, pan and pitch and its Amount, each Amp's Level and Pan, and LFO 1 and 2 Rate, by reading the record's D423 fields in `Rack::liveValueOf` and working the rate in use out from its offset (D382, D387, D423, D425). WP10 draws none of them.
  - A generator's pitch in use draws its arc and dot on the Semitone knob, with no ring: the set semitone moved by what the pitch in use differs from the set octave, semitone and fine (D444 view 3, pick A).
- Contrast, measured on the page: every mark at least 3 against its ground but the orange band on silver, 2.37, the approved band colour, kept (D422).
- Where the arc sits so the four marks stay apart, and what gives way on the 18 knob, was left to the builder's measure (D422); the approved views are that measure. Check the built marks against them at real size, both looks.
- The 58 measure has no modulated knob today: the macros take no drop (D425).

Rings (D389, D420, D425).
- A knob draws two rings, the two largest amounts by size, sign ignored; equal ones keep the Matrix's order (`ModRoutings::rows`), and the order holds while a ring is dragged, until the mouse is released (D425). The larger one is the first ring, nearest the knob.
- The engine's fixed connections count like any other: Env 2 on Cutoff at 20 % ranks against a modulation at 35 % (D425).
- A modulation at 0 % gets no ring and is not in the count; the box still lists it (D425). This keeps Velocity to Cutoff at 0 off every Cutoff.
- Further modulations show as a count by the knob's name: "+2", the number of those without a ring (D420, `questions-2.html?q=4` way A).
  - In the name's own lettering, in the dim lettering (`--dim`), 3 after the name, on the name's baseline.
  - Where a card has no room beside the name the count is left out; the box lists every modulation, as it does.
  - A click on the count opens the knob's box, as a click on the name does (D429, the lead's call).
- Every knob that takes a drop follows this.
- A ring is dragged to set its modulation's amount (D389, D425): a press on a drawn ring's track takes that modulation, a press on the knob's body turns the knob; drag up and down, up toward +100 %, down through 0 to -100 %; Shift for fine; a double-click sets 0; one undo step a drag through `beginDrag` and `endDrag`, as the box's bar is.
  - Only a drawn ring is dragged: a modulation counted in "+N" and a fixed connection change in the box or the Matrix; a fixed connection's ring is not dragged, as its row in the box has no amount (D425).
  - Removing is in the box or the Matrix, never on the ring.

Compact bars (D420, `questions-2.html?q=5` way A).
- One strip, as built, along the bar's foot; a second modulation shows only in the box (over two strips, which crowd the value, and over a dot, which costs the name).
- The strip is the largest modulation by the ring rule, not the first (D425's paper, "the compact bar's one strip follows the same rule").

The knob's box.
- As built (WP06), with the words of `WP11-hint-words.md`. New in it: it opens after a drop, placed as above (D420).
- It gets the dialogs' edge (D420: "it is a little dialog"; D421, `questions-5.html` way C; drawn on the box in `questions-6.html?q=5`), as Preferences, the browser, the menus and the small boxes get it:
  - A 1 px edge in #6e675a on graphite and #0e0f11 on silver.
  - A hairline of light just inside its top edge, the caps' own (`--caplit`: white at 14 % on graphite, white on silver).
  - The dialogs' shadow: 0 4 0 black at 34 %, then 0 9 0 black at 15 % (D421 kept the shadow and strengthened the edge, over way D's deeper shade).
- After a drop on the Amp's Level its head reads "Level" and "A · Amp", as `questions-6.html?q=5` way A draws it.

The word (D401).
- "modulation" on the panel, "mod" where room is short, never "routing": the MCP's texts at `Matrix.cpp` 853 and 877 and `Rack.cpp` 2269, and the undo names in `ModRoutings.cpp`, if a host or the panel can show them.
- The Matrix's MCP text loses "(in a later version)" once the drag works.

## Lines that must coincide (D406)

Alignment to shared lines outranks a drawing's own pixels.
- A knob's count sits on its name's line, on the same baseline as the name, and on whole pixels.
- A macro's grip on its name's middle; the grip's right edge the same 4 before every macro's name.
- The box after a drop: its top on the card's top line.
- The box's rows keep the middles "Panel: alignment" holds today (`tests/PanelAlignmentTests.cpp` 403).
- The rings keep the kit's radii: a second ring 3 outside the first on the 58 and 44 knobs, a lit third ring 3 outside the second; the moving arc centred on the first ring's track.
- Add each new line to "Panel: alignment" as a measured check, from the laid-out parts, as D414's builder did.

## The words

The builders' word list for this package's new parts is `docs/design/interface-packages/WP11-hint-words-packages-9-10.md`, section "Drag to modulate", approved with the first candidate of each pair (D429). A single line that reads wrong in the app is corrected on its own.
- Its grammar, terms and the lines already built stay those of `WP11-hint-words.md` (D393, D400, D401, D403).
- With D429: a drop target is a "highlighted" knob; a Free macro's name reads `Free · drag onto a knob: modulate`; a ring names its place, `LFO 1 → A · P2 Ladder · Cutoff: +25 % · drag · Shift: fine · double-click: 0`; the box's link reads `Show in the Matrix · click`, as the drawing prints it, replacing the built `Show in Matrix · click`.
- The two-faces mock-up's lines are not used.

Printed on the approved drawings, kept as printed.
- `Drag onto a knob` (the strip's label), `Free`, `fixed`, `+2` (the count, D420), `Show in the matrix ›` and `Reset` (the box's foot).

## Names for the MCP and the tests

- `macro.N.name` for a macro's name as something to drag.
- `<knob>.ring.1` and `<knob>.ring.2` for a knob's two rings, `<knob>.count` for its count.
- `read_screen` says, for a knob, each modulation with its amount, which two have rings, the count, and the value in use the arc ends on; while a drag is on, the source and the names of the lit targets.
- The MCP's `click` cannot drag: add a `drag` from one name onto another, so the lead can make a modulation in the running app as a player does.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin, each read and compared with its page before reporting:
  - A modulated knob at 44 and 18, an LFO moving it both ways, against `modulation-explained.html?q=5`.
  - The P2 Ladder card with an LFO on Cutoff and a macro on Resonance beside a very narrow Reverb card with Global LFO 1 on Damping, against `?q=6`.
  - A knob with two modulations playing, the arc on the first track, against `questions-6.html?q=3` way A.
  - A knob with one, two and four modulations, the last with "+2", against `questions-2.html?q=4` way A.
  - A drag in progress from Env 2 with the lid open (the chip's copy, the dotted line, the lit rings), against `questions-2.html?q=1` way A and `questions-6.html?q=1` way A; Step Seq over compact bars, a small knob and a two-ring knob, against `questions-6.html?q=2` way A; a macro's name dragged, against `?q=4` way A.
  - The Play strip's macro names with their grips, against `questions-2.html?q=2` way B.
  - The box just after a drop, beside its knob, with its edge, against `questions-2.html?q=7` way A and `questions-5.html` way C; a drop on the Amp's Level with the box at the knob's left, against `questions-6.html?q=5` way A.
  - A compact bar with two modulations.
- Tests: a drag from a chip and from a macro's name onto a knob, a bar and nothing; the new row at +25 % and one undo step; a source already on the knob makes no row; a voice's source on an effect's knob makes no row; a full layer's notice; which targets light for an envelope, an LFO, a macro and Velocity, and that the Always knobs, Balance, Detune, Spread and the macros never do; a drop on the Amp's Level makes "A · Amp · Level"; the two largest rings by size, sign ignored, equal ones in the Matrix's order, a 0 % one left out of rings and count; the count; both ways for each source of D425's list and for a Unipolar curve and a both-ways Via; the arc from the set value to the summed value in use, none on a silent layer; the 18 knob draws ring, arc and dot; the box beside the knob, inside the window; a ring dragged changes its amount as one undo step, Shift fine, a double-click to 0, a fixed connection's ring not dragged; a press that does not move still chooses the chip; Esc during a drag makes nothing; a click on the count opens the box; the copy's width holding "Global LFO 1"; every new name inside its section; "Panel: alignment" with the new lines.
- The frame time while a drag is on with every slot filled, with one ring dragged, and with every knob in view modulated and moving, against WP08's numbers.

## Not decided

None left. D444 answered the four points drawn in `coolsynth-etched-questions-11.html`; they now stand in the sections above. The builder's own calls are in `OPEN-POINTS.md` under WP09's build.

## Not in this package

- D421's edge on Preferences, the controller card and the menus already built: built with them (`kit::drawFloatingBox` in `Prefs.cpp`, `Controller.cpp`, `Menu.cpp`), as WP11's paper found.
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
