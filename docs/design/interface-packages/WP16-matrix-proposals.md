# WP16, the Matrix tab: knobs in place of circles

The user's words after trying 0.9.0 by hand: the Matrix should open on the mod matrix (the grid), not the list; the grid is "quite bad"; "nobody does it like this, right?"; check what everyone does and make three proposals.
On the first three (now D, E and F): "I don't like your options"; then "Make 3 options where you use knobs instead of circles that grow and shrink." From those the user picked B with C's dots and A's number, and A's socket: "The pick" below.

The page to choose from: `docs/design/mockups/coolsynth-etched-matrix-proposals.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-matrix-proposals.html`.
- It opens with the pick, then the grid and the list as built, then the three knob grids A, B and C, then, under a line, the first three D, E and F; each the whole tab at true size, Supersaw or a worst case, Graphite or Silver.
- `window.__test()` returns `{ ok: true, fails: [] }` in both looks and both sounds, checked once at 1 / device pixel ratio.

## The pick

The user's words: the grid, "B with white dots like C and also draw percentage below (make sure it's on top of circle(s)"; the empty cell, "Sunk socket (Recommended)".
The page draws it first, titled "Picked", with Supersaw and the worst case, both looks, at true size; A to F follow under a line that quotes these words.

What it is: B's knob and rows, C's dot, A's number, A's socket.

The tab, in design pixels (the Matrix component 1280 by 627):
- Grid and List buttons at the top left, Grid lit and first; "New modulation: drag a source onto a knob" at the right.
- Source heads from y 42, 39 high; the cells from x 213, a column 70 wide per source, 15 in view, the rest scroll sideways.
- The rows' window from y 82 to 617; a group head 8 below the previous row (or the window's top), 14 high, then its rows; "▸ N fixed" at the head's right end.
- A row 40 high, striped every other one in `--stripe`; the destination's tag and name at x 10 in the row, centred on the knob's middle (measured 0.00 px off).
- The knob's middle 20 down the row, in the middle of its 70 px column.
- Supersaw: all 10 rows in view. The worst case: 27 rows, 12 wholly in view; 21 sources.

The knob, the kit's `knob(44)` unchanged (body radius 11, `--knob` gradient, its shadow 2 below, the pointer in `--ptr` 2 wide from 0.35 of the radius to 2 inside the rim, 11 tick marks in `.ktick` from radius 13.5 to 16.5):
- The printed line at radius 13.7 in `--printdim`, 1 wide, opacity 0.55, the whole travel.
- The band at radius 13.7, 3.4 wide, in the source's colour (the macro's `--m1` to `--m8`, `--env`, `--lfo`), from the top to the amount: right for plus, left for minus. None at 0.
- The travel is the knob's own, 270°; the amount -100 % to +100 % maps to the whole of it, 0 at the top.

The dot:
- The skin's `.klive`, radius 2.2, at the band's end on the band's radius (13.7), drawn last, over the band and the tick marks.
- Its fill: in Graphite `--printdim` (#b9ad94, Skin `paleLine`, the tick marks' grey), after the user's "white light grey"; in Silver the ink (#16181b), as before.
- Its rim, 0.8 wide: in Graphite `--knobedge` (#050505), in Silver `--card` (#e2e4e6). The fill alone is lost on a band of its own lightness (1.02 to 1 in Graphite, 1.00 in Silver, where a playing source's band is the ink); with the rim it shows at 7.32 to 1 in Graphite and 3.77 in Silver at the worst band.
- At 0 it stands at the top.
- The pointer stays. Dot and pointer stand on one line from the middle, so they read as one mark; without the pointer the cell would be the only knob on the panel without one, and at 0 the knob would read as a plain button with a dot.

The number:
- The setting's own text ("-35 %", "0.6 %"), PlexMono 500 10 px, centred under the knob.
- Its colour, after the user's "make orange darker": in Graphite `--gen` (#e8742a, Skin `source` and `valueBand`), in Silver #7a3a04, new; no Silver value of the skin is a dark enough orange. It was `--amber` (#e8a15c, #9a4a06).
- Its box set 36 down the knob's 44 px box (the knob's box starts 2 above the row): the text box runs 34 to 47, so 5 px into the row below; the glyphs 37 to 44, 2 px into it.
- It is drawn in a layer over every cell, after them all, so nothing of a knob or socket can come over it.
- Under its box lie, at most: its own knob's shadow 1.50 px; the row below's dot 0.36 px (when the knob below sits at 0).
- Under its glyphs: nothing, measured on every knob of both sounds in both looks. They are 1.50 px clear of their own knob's lowest marks (the shadow; the tick marks end at 33.7) and 2.64 px clear of the row below's highest (its dot at 0; 3.30 px for its band or tick marks).
- So no backing is drawn. Against the ground, before and after: Graphite 6.89 to 4.95 on a plain row, 6.31 to 4.53 on a striped one; Silver 3.65 to 5.03 and 3.33 to 4.60.
- The round part nearest its glyphs is its own knob's shadow, 1.50 px away, on every knob: 6.23 to 1 in Graphite. In Silver it is 1.23: a number dark enough to read 4.5 to 1 on the light ground cannot also be 4.5 from the dark knob beside it, so there the 1.5 px of ground between them does the work. The check holds that rule.

What the user saw ("the light orange text on the white circle", Graphite):
- The selected knob's ring, 2 px of `--text` (#e9e4d8) at radius 19 to 21, ran through the lower half of its number's glyphs (glyphs 37 to 44 down the knob's box, the ring 41 to 43). Amber on it was 1.71 to 1.
- The pane draws the page at 1:1 in CSS pixels (its viewport is 1687 wide, the picture fits at 100 %), so the overlap was the same there as at true size; only the device's 1.87 scale magnifies it.
- The white dots were not it: the nearest was 18 px from a number in these sounds; at ±100 % a dot comes to 3 px over its number.
- Now the selection ring runs over the knob's travel and 15° past it each way (±120°), radius 20, 2 wide, in `--printdim` in Graphite and the ink in Silver, open at the bottom: at least 4.00 px from the widest number's glyphs ("+100 %", 36 px wide). An orange number cannot be 4.5 to 1 against a light grey ring and against the dark ground at once (the new pair is 1.36), so the ring keeps clear rather than relying on colour.

If the whole panel followed, these Skin values would change (contrast before, then after):
- `number`, Graphite #e8a15c to #e8742a. Used by: the cards' knob values (`Knob.cpp`), the padlock on a locked knob, the cards' bar values (`Rack.cpp`), a choice's name in a knob's round place (`Rack.cpp` 1126), the effect box's rows, the Matrix list's amounts (`Matrix.cpp`), the layer marks (`Parts.h`), the preferences' CPU readouts, and the keyboard focus mark (`Focus.cpp`). On the panel 6.89 to 4.95; on a plate 7.86 to 5.65; on the strip 7.51 to 5.40; on a bar's screen 8.90 to 6.40; on a knob's lit face 5.15 to 3.71, below 4.5, which touches the choice names drawn in a knob's place. It would equal `valueBand` and `source` exactly (1.00 to 1), so a card's value would be the colour of its own value band, and the focus mark the colour of the source accents and of `--sel`.
- `number`, Silver #9a4a06 to #7a3a04, new. The same users. On the panel 3.65 to 5.03; on a plate 4.91 to 6.77; on the strip 4.37 to 6.03; on a bar 5.58 to 7.70; on the dark knob face 3.16 to 2.30.
- `live`, Graphite #f4f1ea to #b9ad94 (= `paleLine` and `tick`), with a rim in `knobEdge` that `drawKnobMoving` (`Draw.cpp`) and the bars' live mark (`Rack.cpp` 656) would need to draw. On the panel 13.24 to 6.73; on a plate 15.11 to 7.68; on the knob's lit face 9.91 to 5.04. On a card knob the dot rides its ring over the tick marks, which are the same grey, so without the rim it would merge with them.
- `live`, Silver: unchanged; a rim in `plate` (#e2e4e6) would be new.
- The grid's selection ring is new drawing in `paleLine` (Graphite) and `ink` (Silver); no Skin value changes for it.

The empty cell, the sunk socket:
- A circle of radius 11 at the knob's middle, black at 30 % in Graphite and 12 % in Silver (`.lt`), its lower rim lit: an arc from (11.6, 24) to (32.4, 24) through the bottom in `--caplit`, 1 wide.
- With 24 of 24 in a layer, that layer's sockets at opacity 0.35.

The rest:
- Fixed, opened from the fold: a ring of radius 7 in the source's colour, 2 wide, opacity 0.62, filled `--bg`.
- Selected: the open ring above (radius 20, ±120°, 2 wide); the knob's box opens beside the grid, or beside the column when the grid is wide.
- Scaled by: a dot of 5 px in the cell's top right corner (44 - 6 across, 1 down) in the scaling source's colour.
- Bypassed: the knob and its number at opacity 0.4.
- Everything else as "Settled for A, B and C alike" below.

## The straight answer

No synth found draws its mod matrix as circles sized by the amount.
- Nearest: Ableton Wavetable and Meld, a grid with the amount as a number in the cell; Arturia MiniFreak, MatrixBrute and PolyBrute, a grid of LEDs, lit for a connection, the amount on a screen or encoder.
- Erica Synths' Matrix Mixer shows the level by an LED's brightness, in about three steps; the EMS VCS3 by the colour of the pin.
- Everyone else lists rows: Serum, Vital, Zebra, Surge XT, Omnisphere, Hydrasynth, Prophet, Peak and Summit, Moog One, Virus, Blofeld.

## Does anyone put a knob in every cell?

No plugin or keyboard synth found does it for its mod matrix.
- Doepfer A-138m, a Eurorack matrix mixer: 4 inputs by 4 outputs, a knob at each of the 16 crosspoints, a switch per output for unipolar or bipolar. doepfer.de/A138m.htm; perfectcircuit.com/doepfer-a-138m.html.
- A Csound and Cabbage paper (ICSC 2022) builds a mod matrix as a grid of sources by destinations with a number slider in each cell. csound.com/icsc2022/proceedings, "Creating Modulation Matrices for Modern Synthesizers and Effects in Csound and Cabbage".
- Arturia MatrixBrute: 16 by 16 crossings, each with its own amount, but one shared Mod Amount knob turns the selected one. soundonsound.com/node/4915691 (Gordon Reid, January 2017).
- Erica Synths' Matrix Mixer: 16 by 16 LEDs, set with two encoders. soundonsound.com/reviews/erica-synths-matrix-mixer.
- EMS VCS3 and Synthi 100: a pin per crossing, the amount by the pin's resistor.
- Arturia Synthi V's pin matrix: not confirmed, its support page refused the fetch.

So a knob per cell is known from modular matrix mixers, not from synth plugins; CoolSynth would be the one to do it in a mod matrix.

## A, B and C: the grid with knobs

All three keep the grid's idea, a source meets a destination in a cell, and open on it.
- Destinations down the side, in their layer's group with the list's heads; their names read across.
- Sources across the top, 70 px columns, the name over a bar in its colour, two lines at most; 15 columns in view.
- The fixed connections fold into the group's head, "▸ 6 fixed".
- The selected knob opens its box beside the grid (or beside its column when the grid is wide): the routing, its amount, Scaled by, Curve, Bypass, "Show in the list ›", Remove.

### A, knob with its number, recommended

The cards' own knob, `knob(44)` from the kit, in each connected cell.
- Its band from the top in the source's colour, right for plus, left for minus, 3.4 wide at 2.7 outside the body, as the window drawing's bands.
- Its amount under it in the list's number (PlexMono 10 px, `--amber`), as under every card knob.
- Rows 48 high; an empty cell a sunk socket the size of the knob's body.

Gain: it reads like every other knob on the panel, a knob and its value, so the amount is known without hovering; sign by side and by number.
Lose: rows of 48 against 24 in D, so 9 or 10 destination rows in view; Supersaw's tenth row already scrolls.
Cost: medium. Each cell is the panel's own `Knob` bound to the row's amount, so drag, Shift, the wheel, typing, the menu and undo come with it; new are the turned axes, the sockets in the kept image, the box opened from a cell, the keys over the cells.

### B, knob and band only

The same knob without its number.
- Rows 40 high; an empty cell the knob's printed line etched alone.
- The number only in the box, on the hint line and for the screen reader.

Gain: a calmer grid; 12 destination rows in view in the worst case.
Lose: the number in the cell; 0.6 % shows as a knob at the top with no band to see.
Cost: medium, as A less the number.

### C, arcs in carved tracks

No knob body: every cell carries the same carved track, a groove with its lower edge lit, and a connection lights an arc in it from the top with the knob's dot at its end.
- Rows 32 high; empty and connected cells share the carving.

Gain: the most in view, 16 destination rows in the worst case; quiet with 3 or 24 connections.
Lose: no pointer or body, so it looks less like something to turn; no number in the cell.
Cost: medium to large. A new control with its own drawing, drag, keys and screen-reader handling; the cards' `Knob` is not used.

### The empty cell, carved four ways

The legend draws them side by side:
- A sunk socket the size of the knob's body, its lower rim lit (A). Recommended: it says "a knob goes here" and stays quiet. In Silver its fill is lighter (black at 12 % against 30 % in Graphite), or it reads as heavy as a knob.
- The knob's printed line etched alone (B).
- The carved track (C).
- The dot of the grid as built: quietest, but it does not say a knob goes there.

### Settled for A, B and C alike

- Default: the grid; List the second view, the same two buttons, Grid first.
- Add: double-click a socket for a knob at +25 %, as a drop on a card knob makes; or drag up from a socket, which adds and sets in one gesture; or drag a source onto a card knob.
- Change: drag up or down, Shift fine, the wheel; in A, double-click the number to type.
  - Scaled by and Curve in the knob's box, opened by a click on the knob, as a card knob's box opens from its name.
- Remove: right-click › Remove, Delete on the selected knob, or Remove in the box.
  - A double-click sets 0 and leaves the knob at 0, as every knob's double-click does.
- Bypass: in the box and the right-click menu; the knob dims and keeps its amount. It needs a saved on/off per slot, new, a state version step.
- Scaled by: a dot in the cell's top right corner in the scaling source's colour, named in the box.
- Fixed: opened from the fold, a ring in the cell, no knob, nothing to turn or remove.
- 24 of 24: the group head reads 24 of 24, that layer's sockets fade to 35 %, and a double-click says "Layer A: all 24 mod slots in use."
- Heads: the widest one-word source, Aftertouch, 67.7 px in 68; Global LFO 1 and 2 keep "LFO 1" together on the second line; the longest destination, "G3 808 Snare & Clap · Snappy", 173 px in a 196 px column.
- Keys: the arrows move from cell to cell, empty ones too; Enter takes the knob, then Up and Down turn it (Shift fine) as package 12's knobs; Escape lets go.
- Names: `matrix.cell.<source>.<destination>` as now; a knob is a slider named "Warmth → A · P2 Ladder · Cutoff", its value "-35 %"; a socket a button "Add Warmth → A · P2 Ladder · Cutoff".

### The recommendation

A: the grid the user asked for, with the knob the user already turns everywhere else, and the number under it as under every card knob, so nothing needs hovering. The socket says where a knob can go.

### Measured, true size

Read by `window.__measures()` at 1 / device pixel ratio, both looks:
- Supersaw: 5 sources, 10 destination rows; in view A 9, B and C all 10.
- The worst case: 21 sources (15 columns in view, the rest scroll sideways), 27 destination rows, 32 knobs; in view A 10, B 12, C 16.
- A destination's words stand 0.00 px from the knob's middle by their middles, in all three.
- A's number: its top 0.30 px under the tick marks' lowest ends (33.7 px down the knob), its foot 1.00 px over the row's; by computed style the list's own number, no difference.
- The knob is the kit's `knob(44)` unchanged; only the band is added, as `bands()` draws it on the cards.

## The first three, which the user did not like

D, E and F, kept on the page under a line.
The same sound in all three: Supersaw (`09-main-stage.csbank`, 5 routings in A, 2 in B, 3 effect routes, 10 fixed).
The worst case, made up: layer A's 24 slots in use with 20 sources and the longest words (808 Snare & Clap, Pick Position, Brilliance, Global LFO 2, Rel Velocity, Logarithmic), B 4, the master effects 4.

### D, grid with numbers

Who: Ableton Wavetable and Meld; Arturia's hardware grids light the cell and show the amount on a screen.
- The axes turned as in A to C; a cell a small well 52 by 20 with its amber number with sign and a bar from the middle along its foot; an empty cell a hole.
- The selected routing in full under the grid: the list's own row, lit, with Source, Scaled by, Curve and remove.

Gain: every amount as a number, the most rows in view (24 px each).
Lose: Scaled by and Curve only for the selected cell; sideways scrolling past 15 sources.
Cost: medium.

### E, one table, every field

Who: Serum 2, Vital, Zebra 3, Surge XT, Omnisphere, Hydrasynth, Prophet, Peak and Summit, Moog One.
- A row, 26 high: switch and slot number, source, amount bar and number, arrow, destination, Scaled by, Curve in full, remove; "+ Add modulation" under each layer.

Gain: every field in view, adding from the Matrix.
Lose: no picture of the whole; the grid, the view the user asked for, goes.
Cost: small for the table, medium with Add.

### F, by source, plates

Who: Arturia Pigments, Bitwig, Matrix-12 V, Ultra.
- A plate per source with its destinations, amount bar and number; By destination the second view.

Gain: a macro's whole job on one plate.
Lose: no single order to scan.
Cost: large.

Their measured offsets, true size:
- D: a cell's number stands 0.25 px from its row's destination words by their middles; a head's words end 5.00 px over its colour bar.
- E: every part of a row stands -0.75 to 0.00 px from the row's middle.
- F: on a line, the layer letter, tag, bar, number and switch stand 0.00 to 0.75 px from the destination's words.

## The Matrix as built

`src/plugin/panel/Matrix.cpp` and `.h`, D375, D378, D396, D403, D405, D442; `docs/interface-v3.md`, "The Matrix"; WP05.

Two views under the List and Grid buttons; the list first (`ViewState::matrixAsGrid` false), kept while the plugin is loaded.
- At the row's right end: "New modulation: drag a source onto a knob".
- The tab is as tall as the layer tab last in view (D377): the Matrix component is 1280 by 627 design pixels.

The sources, in the menus' four groups:
- Macros: the sound's 8, by the names the sound gives them (Warmth, Thickness, Tail, Vibrato, else Macro 5 and so on).
- Envelopes: Env 1 to 3, Global Env.
- LFOs and random: LFO 1 and 2, Global LFO 1 and 2, Step Seq, Chaos, Drift, Random.
- Playing: Velocity, Rel Velocity, Key, Aftertouch, Mod Wheel, Pitch Bend, Expression.
- Colours: each macro its own (macros 5 to 8 from D380), the envelopes `--env`, the LFO family `--lfo`, the rest the ink.

The destinations: a layer letter, a tag, the type and the setting, `A · P2 Ladder · Cutoff`; a whole layer's `AMP Pitch`, `Level`, `Pan`; `ENV Env 1 · Times`; `LFO LFO 1 · Rate`, `Depth`.

The list:
- Three groups: `01 LAYER A 5 OF 24`, `02 LAYER B 2 OF 24`, `03 MASTER EFFECTS 3`; a layer has 24 matrix slots, its effect routes go to the third group.
- Column heads SOURCE, AMOUNT, MOVES, SCALED BY, CURVE; rows 32 high.
- A row: the source's lens and name; the amount as a bar from the middle (238 wide) with the setting's own number ("-35 %"); an arrow; the tag and name; `× Vibrato` for what scales it; the curve's glyph and word (Exp and Log where the whole word would crowd, D442); a remove button.
- The amount: drag, Shift for fine, double-click for 0, the wheel, Enter or a double-click on the number to type; one undo step a drag.
- Source, Scaled by and Curve open the etched menu; remove is one undo step.
- The connections the engine always makes (Env 1 to Level, Env 2 and Velocity to P1's first value, Velocity to Level, Mod Wheel to LFO 1 Depth, Pitch Bend to Pitch) fold to one line a layer, "▸ 6 FIXED"; opened, they read "Always made by the engine", dimmed, with no amount, curve or remove.
- A stale row is drawn pale and still works.

The grid:
- Only the sources and destinations in use; sources down the side 40 apart, destinations across 48 apart, their names slanted at 52°, a destination once per layer with A, B or M at its foot.
- A routing is a lit lens of radius 6 + 7 √|amount| with its number beside it, without unit; a fixed connection a ring of radius 7; every other square a hole.
- A click selects (a ring round the lens and its row and column lines); a drag up or down changes the amount (180 px the whole travel, 800 with Shift); a double-click on an empty square adds a routing at 50 %, or says why not ("Layer A: all 24 mod slots in use.").
- No remove, no Scaled by, no curve, no right-click menu.
- Legend: "Lens: modulation, larger for a larger amount · Ring: fixed". Hovering an empty square: "Warmth → A · P2 Ladder · Cutoff · double-click: add".

Keys and names (WP12):
- The list is a listbox: Up, Down, Page keys, Home, End and typed letters move the selection and the focus; Tab goes from the cursor's row into its amount, Source, Scaled by, Curve and Remove.
- The grid: the arrows go to the nearest lens that way; Return and Space select.
- Names: `matrix`, `matrix.list`, `matrix.grid`, `matrix.rows`, `matrix.lenses`, `matrix.row.N` with `.amount`, `.source`, `.via`, `.curve`, `.remove`, `matrix.fixed.A` and `.B`, `matrix.cell.Warmth.A.P2.Ladder.Cutoff`.
- A screen reader hears "Warmth → A · P2 Ladder · Cutoff, -35 %".

What WP15 found that touches it:
- E3: a row's destination is a slot's setting by number, so a type change re-aims it with no word; the grid and list then name the new setting.
- E5: Swap and Copy with modulation move rows by number and lose some.
- E12: a press near a ringed knob's rim takes the ring.
- E13: removing a modulation is three levels down; a ring's double-click leaves a 0 % row in the Matrix holding a slot.
- E14: "what moves what" needs the Matrix; Warmth and Tail read as one blue.
- E15: folds hide state, including the fixed fold.
- Polish: a drop adds +25 % of the whole range and clips near the top; amount drags open a host gesture inside another (Matrix and Rack.cpp).

## What is hard to read in the grid as built, measured

With Supersaw, at true size:
- 10 sources by 16 destinations, 160 squares, 10 lenses and 10 rings: 88 % of the squares are empty holes.
- The worst case: 23 by 31, 713 squares, 94 % empty; the grid is 1768 by 1106 in a window of 1246 by 578 and scrolls both ways.
- A lens is 12 px across at 0 % and 26 px at 100 %; 15 % is 17.4 px, 50 % 21.9 px: three times the amount is 4.5 px more.
- The sign is not in the lens, only in its number: PlexMono 9 px in the dim ink, below and right of the lens, no unit ("0.6" for 0.6 %).
- The destination names stand at 52° in ArchivoSC 9.5 px and take 120 of the grid's 578 px of height; the same setting shows twice (A and B) with only a dim letter apart.
- 10 of the 20 marks are fixed rings the player cannot change, drawn as large as small lenses.
- Scaled by and Curve are not shown: LFO 1 → Pitch reads 0.6 with no sign of Vibrato.
- A source or destination not yet in use has no row or column, so the grid cannot add Env 2 to anything until a drag on a knob has.

## What everyone does

Grids:
- Ableton Wavetable: sources across, destinations down, drag in a cell for -100 to +100; touching a control adds a row, a row at 0 goes when another control is touched; modulation is not shown on the knobs. ableton.com/en/manual/live-instrument-reference; soundonsound.com/node/4920424; ableton.com/en/blog/new-wave-depth-look-wavetable.
  - That the cell shows a number is read from Sound On Sound's wording ("set the Env 2 column of the Osc 1 Pos row to 100"); no page describes the cell itself.
- Arturia MiniFreak and MiniFreak 49: 7 sources by 7 destinations (3 assignable), a lit cell for a connection, the depth on the Matrix encoder. musicradar.com/reviews/arturia-minifreak; soundonsound.com/reviews/arturia-minifreak; arturia.com MiniFreak 49 overview.
- Arturia Matrix-12 V: not a grid; 40 slots of source, amount, destination and Clear, plus a page per destination with its six sources. Manual pp. 62-63.
- Pigments: a bar of sources; grab a knob's rim or press + to assign; a ring on the knob; select a source to list its destinations. soundonsound.com/reviews/arturia-pigments; splice.com/blog/arturia-pigments-feature-guide.
- Bitwig: drag from the source to set the full amount; cyan markers on modulated controls; the Inspector lists routings by source and by destination, with an x. bitwig.com/userguide/latest/the_unified_modulation_system.
- u-he Zebra 3: 32 slots as columns, each with on/off, delete, source, a bipolar depth bar, a via source with its own depth, target, and curve and quantize buttons. Zebra 3 user guide pp. 92-93. Hive 2: drag a bullseye onto a control, set the depth in the slot (kvraudio.com forum).
- Sequential Rev2 8 slots, Pro 3 32 slots (sequential.com/hybrid-analog/pro-3); Waldorf Blofeld 16 slots and 4 modifiers, Iridium 40 slots (waldorfmusic.com); Korg opsix and modwave: source, intensity, a source that scales it, destination (manualslib, korg.com, excerpts only); ASM Hydrasynth 32 slots, depths themselves modulatable; Novation Peak and Summit 16 slots, two sources multiplied, depth, destination; Moog One 20 slots of source, controller, transform, destination (soundonsound.com reviews).
- Access Virus TI: 6 slots of 3 destinations (Wikipedia, not checked further).
- GForce's new Oberheim Matrix-12 (November 2026): "a grid you can sort, filter, and edit"; what a cell shows was not found (sonicstate.com).

Lists:
- Serum 2: a row has a drag handle, source, source curve, amount with a live marker, polarity, destination, an output meter, aux source with invert and curve, output, bypass and remove; rows reorder by drag. static.xferrecords.com, Serum 2 What's New, p. 15.
- Vital: a row has a bypass toggle labelled with its number, source, bipolar, stereo, a power curve, a bipolar amount bar, destination; heads sort; it shows one empty row past the last. github.com/mtytel/vital, modulation_matrix.cpp.
- Phase Plant: + on a source puts small knobs by every target; right-click lists a control's modulations with on/off, amount, curve and x; yellow for a modulation of a modulation. kilohearts.com/docs/modulation.
- Surge XT: one list for both scenes, sorted by source or target, with a filter and add; mute, edit and X per row. surge-synthesizer.github.io/manual-xt.
- Omnisphere: two pages of 12, source, depth, target, a live range line, smoothing, mute, invert. support.spectrasonics.net, Omnisphere mod matrix.
- Massive X: two slots under each knob and a sidechain slot that scales them; Delete from the slot's right-click. docs.native-instruments.com, Massive X manual, modulation.
- Reason Thor: 7 buses of source, destination, scale, Clear (docs.propellerheads.se). FabFilter Twin 3: drag onto a control opens a slot panel with level, +/-, on/off and remove (fabfilter.com/help/twin).

On the control: Pigments, Massive X, Vital, Serum and Bitwig draw rings, arcs or markers; Surge a bar; CoolSynth already has rings and drag to modulate, so the Matrix is the overview.

What the well-liked ones share:
- A row always shows source, amount and destination without hovering; most also an on/off and a delete.
- The amount is a bar from zero; the better ones show a live marker.
- Adding is a drag onto a control or a touch while assigning; the matrix is for checking and fine-tuning.
- The scaling source has its own column and its own depth (aux, via, control source, sidechain).
- Sorting or filtering by source or destination (Surge, Vital, Ultra, GForce).

What players complain about:
- Too little shown on the controls, so a complex patch is hard to read; arcs mislead for bipolar sources (kvraudio.com, Zebra 3 thread).
- Vital's ring that goes round twice hides the sign; players fall back on the matrix for the number (forum.vital.audio, modulation amount rotary indicator).
- Exact amounts cannot be read from knob-style matrices (Image-Line forum). This speaks for A's number.
- Depth only in the slot, not on the knob (Hive); no delete per row (HISE forum); menu diving on hardware slots (Peak, Elektronauts); having to switch to a separate matrix page (Vital, kvraudio.com).
- Wavetable: rows vanish, and a routing cannot be removed from the grid itself.

## What could not be found out

- What a cell of Ableton Wavetable's grid shows, from a primary page; the number is inferred from Sound On Sound's wording.
- What MiniFreak V's and GForce's Matrix-12 grid cells show; their manuals were refused or too large to fetch.
- Whether Arturia Synthi V's pin matrix sets an amount per pin; its support page refused the fetch.
- Hydrasynth's and modwave's screens, Hive 2's slot count, Prophet-6, Iridium and Elektron details.
- Forum complaints are users' reports, not checked.

## In the Matrix as built: bugs, not design

- The grid draws one routing per square: a second routing with the same source and destination gets no lens (`Matrix::rebuild`, the `none_of` over `pins`). The panel's own adds refuse it (`reach`, "already"), but a sound file holding both, or a matrix row on a fixed connection's pair, loses one from the grid; not checked whether a bank file can. A knob grid has the same question: one knob per cell.
- The header says `matrix.row.N` counts from 0; the map names them from 1 (`Matrix.cpp` 996).
- In `panel-matrix-list.png` the hint line reads "Modulation added: LFO 1 → A · Amp · Level: +25 %" while no such row is listed; probably an earlier step of the snapshot test that was undone with the notice left standing; not checked.

## Found out, by the builder

The pick as built: the grid first, the panel's own card knob in each modulation's cell, sockets, the knob's box, Bypass, the keys and names. My own calls, each with what I did not take:

- The keys follow the APG grid pattern: one Tab stop, the arrows cell to cell, Enter into the knob, Escape back out (w3.org/WAI/ARIA/apg/patterns/grid).
  - Not taken: a Tab stop per knob, 30 or more stops on a full sound.
- An arrow onto a knob selects it and opens its box; onto a socket the box closes.
  - Not taken: the box opening only on Enter, which leaves the box showing a knob the keys have left.
- The box closes with its ×, with Escape, or when the arrows move onto a socket.
  - Not taken: closing on a click anywhere outside it, which a drag on a neighbouring knob would trip.
- Columns are keyed by the source's name, in the order of the sources' list.
  - Not taken: one column per source slot, which splits a macro used on both layers into two columns.
- A second routing of the same source and setting gets a second row of that setting; that row has knobs only, no sockets, so a double-click never adds a third.
  - Not taken: two knobs in one cell, or a badge "×2", which hides the second amount.
- With `▸ N fixed` open, the fixed connections are cells of their own: a ring on the setting's row, which takes no drag or keys.
  - Not taken: a separate block of rows under the grid, which repeats settings already listed.
- A layer is full by its own kind of slot: the 24 matrix rows for A and B, the 8 effect routes for the master effects group.
  - Not taken: one count for all, which faded the effects' sockets when a layer was full.
- The knob's printed line follows the value-marks preference, as the cards' knobs do.
  - Not taken: always printed, which would make the grid the one place the preference does nothing.
- A setting's name in the grid's left column is cut before x 207, short of the first column.
  - Not taken: a smaller font or two lines, which breaks the shared row lines.
- The Bypass switches are host parameters at the end of the host's list, "A Mod 1 Bypass" .. "B FX Route 8 Bypass", ids `pA.mod1.bypass` and `pA.fx1.bypass`, so no parameter before them moves, as D382, D390 and D446 did.
  - Not taken: inside each row's own group beside its five, which moves every later parameter's place; Logic keeps automation when new parameters are appended, not when they are inserted (forum.juce.com, "Adding parameters post launch to a plugin?").
- A bypassed row reaches the engine with amount 0; the engine is unchanged.
  - Not taken: a flag in the engine's slot, which changes the engine.
- The slot clipboard reads copies of the new format and of the one before, so an older copy still pastes.
  - Not taken: refusing the older copy, which loses a copy made before the update.
- The grid's number in Graphite is `#ee7a30`, a touch lighter than the drawing's `#e8742a`: on the panel's etched ground the drawing's colour reads 4.44 to 1 on a striped row (4.31 on its lightest pixels), under 4.5; the new one reads 4.76 (4.55) there and 5.24 on a plain row. Silver's `#7a3a04` reads 4.67 (4.58) and 5.13 as drawn.
  - Not taken: the drawing's colour as it is, under 4.5; a lighter stripe, which changes the list too. WCAG measures against the ground the text is drawn on (w3.org/WAI/WCAG21/Understanding/contrast-minimum).
- The cells' window is a named group for a screen reader, "Knobs and sockets", inside the grid's group.
  - Not taken: an ignored role, under which JUCE shows only the window's first cell; hiding it, which hides every cell.
- The grid's knobs read their settings only while the grid shows; switching back reads them once.
  - Not taken: reading them behind the list as well, a repaint per change for nothing on screen.

- Silver's `number` is #7a3a04 on the whole panel (D465); a choice's name drawn in a knob's dark round place keeps #9a4a06 (`numberOnKnob`), where the new one would drop to 2.30 to 1.

Seen, not built:
- A card's own knob still shows the band of a bypassed row on its rings.
- Dragging up from a socket to add and turn in one move.
- Where two knobs stand one above the other in a column, the upper one's number nearly touches the lower one's tick marks (rows 40 apart, the number 36 down the 44 box, as drawn); seen in `panel-matrix-grid.png`, Reverb Size over Delay Feedback.
