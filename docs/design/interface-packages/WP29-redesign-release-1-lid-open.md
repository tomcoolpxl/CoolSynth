# WP29: the redesign's first release, the lid open

The build drawing of 0.10.0 (D496, D498): the new panel with the lid open.
- Only loaded modules, named, packed left; a "+" at each row's end.
- Two looks, Fresh (dark) and Ice (pale), replacing Graphite and Silver.
- The top strip: a chain of named chips per layer, no level bars yet (they come in 0.10.2), and one scope of the chosen stage, all voices.
- The eight knobs stay macros, in the strip's new look, behind a Macros button; pins come in 0.10.3.
- The lid closed keeps today's arrangement until 0.10.1; only the top part it shares with the open lid changes (see "The lid closed in 0.10.0").

The drawing: `docs/design/mockups/coolsynth-redesign-r1.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r1.html`.
- `?look=fresh` or `?look=ice`: the typical sound at true size.
- `?state=<name>`: one state; `?state=all` every state; the names are chosen, idle, rings, learn, box, menu-sources, menu-filters, menu-effects, menu-mods, drag, macros, missing, notice, worst, empty-b, one-card, unfolded, measures, palettes.
- `?fork=1` and `?fork=2`: one fork's options only.
- `window.__test()` returns `{ ok, fails }`: text overlapping text, text cut off, text under 4.5 to 1 against what is painted under it, signs under 3 to 1. It reports ok on the whole page and on every view above.

The pictures, 1300 wide, at true size, in `docs/design/mockups/`:
- `coolsynth-redesign-r1-fresh.png` and `coolsynth-redesign-r1-ice.png`: the typical sound.
- `coolsynth-redesign-r1-states-fresh.png` and `coolsynth-redesign-r1-states-ice.png`: every state.
- `coolsynth-redesign-r1-fork1.png` and `coolsynth-redesign-r1-fork2.png`: the two forks.

Drawn by hand from today's code and measures; nothing is copied from the design project, whose text was read as data.

## The panel in short

1280 wide, as today; 869 high with the lid open (today 1082), 941 with the Macros strip open, 54 more when the modulator chips need a second line.
- Top bar 47; the strip 112 (chain, scope, Always with four faders); the tab row 26; three lanes of 122 (Sources, Filters, Effects); the modulation lane 170; the hint line 26 and the keys 69; gaps of 8.
- The lanes: Sources and Filters on the left (892 for cards), Amp and Voices (the Notes card) in a column of 320 on the right; the effects lane across the width, the layer's effects, then "Master effects" and the master effects.
- A card is 84 + 52 per knob wide, so a four-knob card is today's 292 and its first four knobs sit where they sit today (x 105 + 52k, y 58 in the card).

What changed against the prototype, and why:
- The master effects stay in the effects row and are not moved to the right-hand column: in that column two master effects get one knob each and six do not fit (fork 1).
- Every card keeps its screen (WP28; D484, D486 made them true and draggable).
- The modulator picture stays 340 by 92 (WP28, WP25's envelope drag is measured for it).
- The faders' meters: only Volume has one in 0.10.0, the OUT meter moved; the other three wait for 0.10.2's engine work.
- Lettering: Archivo and IBM Plex Mono, the fonts the app embeds, in place of the prototype's Inter; sizes 10 to 12 at 100 %.
- Save is in the top bar as today (WP28: the prototype left it out).
- The "+" opens today's type menu, not a centred box (fork 2).
- Balance, Detune and Spread stay draggable (the prototype drew read-outs).

## The inventory

Every part of today's panel with the lid open (`docs/interface-v3.md`, the code under `src/plugin/panel/`), with its fate and what says so.
Kept means as today in the new palette; redrawn means the same control drawn anew; moved means elsewhere on the panel; replaced means another part does its job; gone means nothing takes its place.

The window
- 1280 wide: kept (the brief; nothing needs more).
- About 1080 high with the lid open: redrawn, 869 and 941 (see the measures).
- The corner resizing from half size to the screen's height: kept.
- The app's window moving up when the lid would push it off the screen: kept.
- The Matrix tab as tall as the layer tab shown last: kept.
- Compact rows, folded rows and folded keys making the window shorter: kept.
- What is remembered on the computer (folded rows, compact cards, effect cards' sizes, the chosen source): kept; the effect card's pin becomes "Keep this size", see the effects row.

The top bar (WP28, "What the prototype leaves out": whatever is not drawn is kept)
- COOLSYNTH: redrawn, "COOL" in ink and "SYNTH" in the sources' colour.
- ‹ and ›: kept.
- The sound's name with ▾, opening the browser: kept.
- SAVE: kept (WP28: back in today's place).
- REVERT while edited: kept, only while edited.
- The room line: kept.
- ARP with its lamp: redrawn, a hollow ring when off and a filled dot when on.
- TAP and the tempo: kept.
- The voices: kept.
- The CPU reading, amber and red, its click opening Preferences: kept.
- NO AUDIO in the CPU's place: kept, with a "!" so it does not rest on red.
- Undo and Redo: kept.
- PANIC and PREFS: kept.
- Capitals: redrawn in sentence case on the whole panel.

The glass
- The blocks with a trace each: replaced by the chain of named chips (D496 part 4).
- The slot tags G1, P2, I1, F1: gone from the panel (D496 part 5); the hint line and the knob's box still name the place.
- The Ladder's and SVF's mode on the block ("LADDER · LP24"): moved to the chip's second line.
- Names shortened, then the tag alone: replaced by full names, then short names on one line, then three lines of short chips (A, B, the master effects).
- "+" between sources and arrows after them: kept.
- The master effects after both layers, ending at OUT: kept, a bracket from both rows to the master chips, then "→ Out".
- A slot switched off left out: kept.
- A quiet block flat, the glass flat after 0.25 s without data: kept for the scope.
- MISSING on a block: moved to the chip, "Missing" on its second line, a red dot on a short chip.
- A click on a block opening the lid on its card: redrawn, a click on a chip chooses that stage for the scope and the card in hand; with the lid closed it also opens the lid.
- The first start's words in the empty layer B row: kept, in the empty B row.
- The OUT meter, two columns, red clip cells, 1.5 s hold, its peak on the hint line: moved to the Volume fader, with the word "Clip" beside the red cell.

Macros and Always
- The macros row with the lid open: moved behind the Macros button in the tab row (D496 part 16), opening a strip of 64 under the tabs.
- A macro's name, FREE drawn faint, Rename, the six drag dots, its colour, "→ Glide" on a free 5 to 8: kept, in the strip.
- Pointing at a macro outlining its knobs: kept.
- Glide, Brightness and Space as knobs: kept (WP28).
- Layer A, Layer B, Effects and Volume as knobs: replaced by four faders (D496 part 4, WP28's four faders).
- Volume's 0 dB mark and +12 dB: kept, a mark on the fader's track.
- An Always knob that does nothing drawn idle: kept (D483's idle look).
- OPEN THE LID / CLOSE THE LID: moved to the tab row's right end.
- The controller badges F1 to F4 on Layer A, Layer B, Effects and Volume: moved onto the faders.

The tab row
- LAYER A, LAYER B, MATRIX: redrawn, the chosen tab filled in ink (WP27 finding 19).
- SOLO and MUTED on a tab: kept.
- The tab's right-click menu: kept.
- BALANCE, DETUNE and SPREAD as bars: redrawn as dark wells with a fill line, dragged as today.
- Their padlock: kept.
- The other layer's dashed box with CLICK TO EDIT: redrawn, a solid hairline box with "Edit" (WP27 finding 18: dashed means "add here" only).

The rows
- SOURCES, FILTERS, LAYER A EFFECTS, MASTER EFFECTS as labels over the rows: redrawn as upright tabs in the section's colour at the lane's left.
- A click on Sources or Filters making the row compact: kept.
- A click on the effects label folding the row to one line: kept.
- A label lit under the pointer: kept.
- Every slot drawn, G1 to G3, P1 to P3, I1 to I6, F1 to F6: replaced by loaded modules only, packed left (D496 part 6).
- `+ ADD A SOURCE` and `+ ADD A FILTER OR SHAPER` in each empty slot: replaced by one dashed "+" tile at the row's end, and one wide "+ Add a source to start Layer B" tile for an empty layer.
- An empty effect slot's narrow "+" tile: kept, one per group.
- The Amp card at the Sources row's end: moved to the right-hand column, beside Sources.
- The Notes card at the Filters row's end: moved to the right-hand column, its lane named Voices.
- The master effects after the layer's effects: kept (fork 1, recommended).

Cards
- The head's arrow making the card compact: kept.
- The slot tag in the head: gone (D496 part 5).
- The type's name opening the type list: kept, in the section's colour on Fresh and in ink on Ice.
- The lamp: redrawn as a power dot, filled with a ring when on, hollow when off (WP28's repair).
- "N MORE" and LESS: kept; on a card of one or two knobs "+N".
- The little screen: kept on every card (WP28).
- The four main knobs: kept at their places.
- An off slot's pale knobs and screen and "slot off" hint: kept, in the off ink.
- A compact card's bars and pale name: kept.
- "N MORE" unfolding over the rows below, one card at a time: kept.
- The dot by "N MORE" for a modulated hidden setting: kept.
- The Amp card, ENV 1, Level, Pan, Pitch, Velocity, the envelope with its moving dot: kept.
- The Notes card, OWN ARP, Mode, Voices, Glide, Bend, 7 MORE: kept.
- The sample's name in the first knob's place, its click opening Samples: kept.
- `Missing` in red: kept, with "!" over it, Ice's red repaired.
- NORMALIZE: kept.
- The screen drawing the recording or the user's table: kept.
- The slot menu on the head (Change type, Copy, Copy with modulation, Paste, Swap with, Reset, Clear): kept.
- The card width: redrawn, a card grows by whole knobs into the row's room.

The effects row
- Whole, narrow (knobs only) and very narrow cards: redrawn, a card first loses knobs from the right with its screen kept, then the least recently touched turn very narrow; the knobs-only size is gone (WP28: screens stay on every card).
- The arrow making a card one size smaller, a click on a very narrow card opening it whole: kept.
- The card touched longest ago shrinking first: kept.
- The row holding still while the pointer rests on it: kept.
- The pin keeping a card at its size: moved to the card's head menu as "Keep this size", because 0.10.3's pins take the word and the drawn pin.
- Loading a sound making every card whole: kept.
- A very narrow card's one ring, its lit outline during a drag: kept.

The source strip and the modulator row
- The strip's label DRAG ONTO A KNOB: gone; a chip's hint says it.
- 19 chips, the unused dim: replaced by chips of the sources in use, Env 1 always (D496, WP28 "Modulators").
- A chip drawing its source moving: kept.
- A click on a chip showing it in the row, a drag modulating: kept.
- The modulator row with name, count, sentence, picture 340 by 92 and knobs: kept.
- The step sequencer's 16 steps: kept.
- The row folding to one line: kept.
- The modulator's Copy, Paste and Reset: kept.

Knobs
- Drag, Shift, wheel, double-click, Ctrl-click, Enter value: kept, and on the four faders too.
- The pale line and the bright band: redrawn, a dark track and an arc in the section's colour (orange on every card today).
- KNOB VALUE ARCS: kept.
- The two rings, "+N", a ring dragged for its amount: kept.
- The moving arc and dot while a note plays: kept.
- The padlock: kept.
- The idle knob (D483 A): kept, the knob at 40 % and its words full strength in the dim ink.
- The controller's outline numbered 1 to 8 on the open card: redrawn, the card in hand's ink frame with badges 1 to 8 (WP27 finding 2).

The knob's box and drag to modulate
- The box over the knob: moved beside the knob with a tail, flipping left at the panel's edge (D489).
- Its head, value, rows, fixed rows, words and foot: kept.
- Dragging a chip or a macro's dots onto a knob, the lit rings, the hint, the drop at ±25 %: kept; a macro's dots are in the Macros strip.

The overlays and the parts under the lanes
- The Matrix: kept, in the new palette.
- The browser, Samples, Save sound, the controller setup and guided setup: kept, in the new palette.
- Preferences: kept, THEME reads Fresh and Ice (D496 part 2).
- The right-click menus and type lists: kept, in the new palette; the type lists also open from "+" (fork 2).
- The hint line, its notices, KEYS, OCTAVE, VELOCITY, HOLD: kept.
- The keys, held keys lit, PITCH and MOD, the computer keys' letters, the range line, HIDE THE KEYS: kept, held keys in the sources' colour.

The looks
- GRAPHITE and SILVER: replaced by Fresh and Ice (D496 part 2); a saved Graphite opens as Fresh, Silver as Ice.
- Silver's heavier lettering: gone; each look's weights are set by measured contrast instead (WP27 finding 6).
- Colour kept for meaning (the tag's and the screen's colour per kind): redrawn, one colour per section in each look.

New parts, each named by a decision:
- The chain chips, the scope's head ("Scope · A · Ladder", "All voices") (D496 part 4).
- The "+" tiles and their menus, "+ Add modulator" in four groups (D496 part 6, WP28).
- × on a card's head: Clear, one undo step (D496 part 6).
- A drag of a card by its head onto another: Swap (`clip::swap`), one undo step, the hint line saying "the DAW's lanes and learned controls stay with the place" (D496 part 6).
- MIDI learn waiting: the amber ring and the Learn tag in the value line (D489).
- The Macros button and strip (D496 part 16).

The count: 112 parts of today's panel.
- Kept: 76.
- Redrawn: 15.
- Moved: 10.
- Replaced: 7.
- Gone: 4 (the slot tags on the glass, the slot tag in the card's head, the strip's label DRAG ONTO A KNOB, Silver's heavier lettering); the effects' knobs-only size goes inside a redrawn part.
- Not placed: none.

## The measures

The width: 1280, as today; the lanes and the strip fill it with 16 at each side.

The heights, top to bottom, at 100 %:
- Top bar 0 to 47; buttons 26 high at y 10.
- The strip, y 52 to 164: plate 1 at x 16, 820 wide (chain at x 44, 568 wide; rows A at y 64 and B at y 112, 40 high; the master chips at y 88; scope at x 624, 200 wide, its head at y 64, its box y 80 to 152); plate 2 at x 844, 420 wide (Glide A, Brightness, Space, a hairline, four faders).
- The tab row at y 172, 26 high.
- The Macros strip, when open, 64 high under it, 8 apart; the lanes move down 72.
- Three lanes of 122, 8 apart: 4 of padding, a 16 wide upright label and 4 of gap.
- The modulation lane 170: chips 120 by 48 (narrowing to 88, gap 6), the "+ Add modulator" tile 140 wide, the panel 110 high, its picture at x 160 (340 by 92), its knobs from x 512.
- The hint line 26 and the keys 69.

The totals:
- 869 with the lid open; 941 with the Macros strip; 923 and 995 when the modulator chips need a second line (more than 11 sources in use).
- On a 1080-high screen with a 31 title bar and a 48 taskbar there are 1001 for the window: 995 fits with 6 to spare; today's 1082 does not fit.
- At 75 %: 652, 706 and 746. At the corner's smallest, 0.5: 435 to 498.
- Lettering 10 to 12 at 100 %, so 7.5 to 9 at 75 % (today's 9 to 9.5 give about 7 at 75 %).

A card:
- 114 high, head 26; width 84 + 52 per knob (136 for one knob, 292 for four, as today); very narrow 58; the "+" tile 40.
- Screen 68 by 70 at (9, 35); knob centres at x 105 + 52k, y 58; name line 80, value line 92.
- Knob body radius 11, band radius 13.7 (3.4 wide), rings at 18.5 and 21.5 (2.6 wide), as today.
- In the left lanes all cards of a row get the same number of knobs; the largest shrinks first.
- The right-hand column holds Amp and Notes at four knobs (292).

The effects lane with the master effects in it (fork 1 A):
- The layer's effects, then the upright "Master effects" sub-label, then the master effects, each group ending in its "+".
- Two plus two (typical): every card keeps its screen with three knobs.
- Twelve effects at most fit, as today, the least recently touched very narrow.

Neighbours share lines:
- The tab row's buttons share one top and bottom; the Always knobs' names share one baseline, the faders' names another (the drawing's measures view, `?state=measures`, marks the lines).
- The Amp and Notes cards' knob lines are the Sources' and Filters' knob lines.
- Every lane's label strip starts at x 16 + 4, every card's left at the label's right + 4.

The knob's box: 320 wide, 46 + 26 per row + 8 + 29.5 high, as today, beside the knob with a tail.
The menus: rows 22 high, at least 190 wide, two columns from 9 rows on, at most 16 rows a column.

## The palettes

Fresh, the dark look:
- Frame and faceplate #111317, plates #191b20, cards #14161a, wells and screens #0e1013.
- Ink #e9e6df, dim ink #a3a5aa, off ink #8b8d92; the knob's track #3a3f48, its cap #2a2e35.
- Sources #f0883e, filters #e6c94a, Amp #d8d5cc, effects #6fb1ff, envelopes #b3a6ee, LFOs #5fd0c0.
- Lane tints: sources #2b2018, filters #2a2718, effects #17242f, Amp and Voices #22252b, modulation #221d33.
- Amber #ffb35c with dark ink, red #ff6a58; macros as Graphite's (#6db7ff, #9fd06a, #7fd3e8, #f060e8, #ff8496, #ffb890, #f2ea6a, #7ef0b4).

Ice, the pale look:
- Frame #0b0f12, faceplate #cdd8de, plates and lanes #c0ccd3, cards #dce5ea, wells and screens #141b20.
- Ink #1f2a31, dim ink #3f4d57, off ink #53626c, button edges #5d6d78; the knob's track #2b3740, its cap #e9eff2.
- Sources #ff3d7a, filters #ff8a1f, Amp #f4f8fa, effects #19d3a2, envelopes #9d8cff, LFOs #7fd4ff; on a card the rings use #5b45c8 (envelopes) and #0a756d (LFOs).
- Amber #8a4400 with white ink, red #9a1208.
- Macros darkened for the pale card: #1f6fe0, #1f8a36, #0a7fa6, #c81ac0, #d8304e, #96582a, #7d7d00, #008f66.
- The lane labels filled in the section's colour with ink #0d1114.

The contrast, measured on the drawing (WCAG 2, as `contrastRatio` in `Skin.cpp`):
- Every text on the page passes 4.5 to 1 against what lies under its middle; `__test` checks each.
- Fresh: off ink on a card 5.45 (WP28's 3.37 repaired), dim ink on a card 7.35, on the sources' lane 6.44, amber's ink 10.50.
- Ice: off ink on a card 4.93, dim ink on a lane 5.32, white on amber 7.22, red on a lane 5.20 and on a card 6.67 (it was 4.20 with #b3180c).
- Signs, 3 to 1: Fresh's value arcs on their track 4.18 to 7.21, rings 6.51 to 14.45, the chosen card's frame 12.74; Ice's arcs 3.60 to 11.41, rings 3.21 to 5.25, the learn ring 5.65, the power dot's ring 11.47, the unchosen tab's edge 3.69 (it was 2.36), the fader thumb's edge 8.94, the clip cell 5.20.
- Fresh's track against the card is 1.71: accepted, the pointer and the arc carry the value.

WP28's failures, repaired:
- Ice's power dot: on and off now differ by shape (filled with a ring against hollow), not by fill.
- Ice's chosen chip: a 2 px edge in its colour on the dark chip, 7.38 at worst.
- Ice's unchosen tab: its edge 3.69.
- Ice's arcs against the card: they sit on a dark track, 3.60 at worst.
- Fresh's off lettering: 5.45.
- Ice's level bar amber and peak tick: no bars in 0.10.0; 0.10.2 gives "hard" a notch at the bar's end as well as amber.

WP27's look findings, checked:
- Finding 2: one ink frame, the card in hand.
- Finding 6: weight by measure, not by look.
- Finding 8: the tabs' contrast.
- Finding 9: separate signs for chosen, learn, idle and modulated.
- Finding 10: the power dot is not a lamp.
- Finding 17: no slot tags.
- Finding 18: dashed means only "add here".
- Finding 19: the chosen tab is ink, not orange.

No state rests on colour alone:
- Chosen chip: fill and a 2 px edge; chosen card: the ink frame; idle: the knob at 40 %; learn: the ring and the word Learn; on and off: filled and hollow; missing: the word and "!"; clip: the word Clip; CPU and No audio: "!".

## Settled details, with the reasons

- The fonts: Archivo Semi Condensed for words, IBM Plex Mono for values, already embedded; narrower than Inter, so names fit the 52 pitch. Inter was not measured.
- Sentence case everywhere, as the prototype; the hint line was already so.
- The top bar keeps every item in today's order (WP28: whatever is not drawn is kept).
- The chain chips are 40 high with the name and a second line (the Ladder's mode, a VA's shape, "Missing"); 0.10.2 puts the level bar in the second line's place.
- Off slots are left out of the chain, as today.
- A crowded chain goes to three lines of short chips, A, B and the master effects after "A + B →", in place of the glass's tag-only blocks.
- The muted layer's row is darkened with a tag; the empty layer B row is a dashed "+ Add a source to start Layer B" with the first start's words as today.
- The scope shows the chosen stage's existing trace, all voices, until 0.10.2 (D496); its head names the stage, "Scope · A · Ladder", and "All voices"; with nothing chosen, "Scope · Output".
- The OUT meter moves to the Volume fader, two columns, red cell, "Clip", the 1.5 s hold; the other faders get no meter until 0.10.2.
- Glide A follows the layer in view and says which (WP27 finding 5).
- The faders work as knobs: drag, Shift, the wheel, double-click, Ctrl-click, the menu.
- Balance, Detune and Spread stay draggable wells with a fill line; a read-out would take away a control.
- The other layer's box is a solid hairline; dashed means "add here".
- The card in hand (the chosen card, which is also the controller's card) is the only ink frame, with badges 1 to 8 when a controller is set up.
- A chosen chain chip or modulator chip is filled in its colour (26 % on Fresh, 30 % on Ice) with a 2 px edge.
- The compact arrow stays on every card; × on the head is Clear, one undo step, and is left off one- and two-knob cards (Clear stays in the head's menu there), where "N more" reads "+N".
- A drag by the head swaps slots with `clip::swap`, one undo step, the hint line saying what stays with the place.
- An empty row shows one wide "+ Add …" tile.
- The "+" menus have no "Off"; the card name's type list keeps today's "Off" at its end.
- The Macros strip: eight equal places of 152, the knob 44 at the left, then the name, the value and a tag ("2 settings", "→ Glide"), the drag dots, the macro colours. Named Macros in 0.10.0; Pinned waits for 0.10.3.
- The modulator chips: those in use plus Env 1; a chip whose last routing goes stays until the next load (WP28); chips narrow to 88, then take a second line.
- "N more" unfolds downward with rows of the card's own knob count.
- The knob's box sits beside the knob with its tail, flipping left at the panel's edge.
- The Matrix, the browser, Preferences, Save sound, the hint line and the keys keep today's measures in the new palette.
- The effect card's pin becomes "Keep this size" in its head menu; 0.10.3's pins take the word.
- Ice's amber is #8a4400 with white lettering, 5.65 on the card as a ring.
- A Graphite setting opens as Fresh and Silver as Ice; nothing else in the saved state changes.

The lid closed in 0.10.0:
- The top bar and the strip are one part shared by both faces today; drawing them twice would build the old strip again for one release.
- So the lid closed gets the new top bar and strip, then a 26 row with "Open the lid ▾" where the lid button sits today, the Macros strip, and today's sound list and Arp and Chord box in the new palette; about 599 high against today's 614.
- 0.10.1 then redraws the rest (D496 part 3).

## The forks

Two, each for the user, one at a time, the recommended first.

### Fork 1: where the master effects sit

Picture: `docs/design/mockups/coolsynth-redesign-r1-fork1.png` (`?fork=1`).

The question: today the master effects share the effects row, after the layer's effects; the prototype puts them in the right-hand column, 292 wide, under Amp and Voices; where do they go?

A, recommended: one effects lane across the width, the layer's effects, then "Master effects", then the master effects.
- Context: Phase Plant draws its effect lanes beside the generators and the master lane at the bottom right, one strip of modules each (https://kilohearts.com/docs/phase_plant); Pigments has two insert buses and a send bus, three effects each, on its FX page (https://www.arturia.com/store/software-instruments/pigments, https://musictech.com/reviews/software-instruments/arturia-pigments-3-review/); Serum 2 adds two effect busses beside the main chain (https://static.xferrecords.com/Serum%202%20What's%20New.pdf); Twin 3's effects are a fixed row (https://www.fabfilter.com/help/twin/using/fxsection).
- Consequence: in the typical two plus two every effect card keeps its screen and three knobs, each group its "+"; twelve effects fit as today.
- Side effects: the right-hand column holds only Amp and Voices; the lane is 1248 wide, so a shrink rule runs over both groups; the master effects show on both layers' tabs, as today.

B: the master effects in the right-hand column, as the prototype.
- Context: the prototype's drawing; none of the five puts the master chain in a narrow column beside the voice.
- Consequence: the layer's effects get more room (four to six knobs each); two master effects share 292 and show one knob each.
- Side effects: no room for a "+" (a third master effect needs the card's menu); six master effects do not fit even very narrow (6 × 58 + 40 = 388 against 292); the window keeps its height.

Not offered: a lane of its own for the master effects, across the width, because it makes the panel 999 high, 1099 with the Macros strip, which fails the 1080 screen.

### Fork 2: what a "+" opens

Picture: `docs/design/mockups/coolsynth-redesign-r1-fork2.png` (`?fork=2`).

The question: today an empty slot's "+ ADD" and a card's name open the type list as a menu; the prototype opens a box in the middle of the panel with the choices as buttons in groups; which does "+" open?

A, recommended: a menu at the "+", as today.
- Context: Phase Plant's dashed area opens a pop-up menu of modules (https://kilohearts.com/docs/phase_plant); Twin 3's "+" lists the available options at the place (https://www.fabfilter.com/help/twin/using/oscillators, https://www.fabfilter.com/help/twin/using/modulation).
- Consequence: the same list as the card's name and the right-click's "Change type ›"; long lists in two columns, 16 rows at most.
- Side effects: today's keys, screen-reader names and MCP menu names stay; nothing new to test.

B: a box in the middle of the panel, as the prototype.
- Context: the prototype's drawing.
- Consequence: every choice in view at once, larger targets.
- Side effects: it covers the middle of the panel; a new box with its own keys, screen-reader names, MCP names and tests; the card's name keeps the menu, so two ways to pick a type.

## The builder's list

0.10.0, in five bundles; one build, test run and commit each, in this order, because each later bundle draws on the earlier one's parts.
Every bundle adds its parts to the MCP server (screenshot, `read_screen`, `click`) and its states to the PanelSnapshot test (`tests/InterfaceModelTests.cpp:1093`), in both looks.

Bundle 1: the looks.
- Fresh and Ice in the kit's Palette (`Skin.h`, `Skin.cpp`) with the values above, Graphite and Silver gone; Preferences' THEME row; a saved Graphite opens as Fresh, Silver as Ice.
- Sentence case, the fonts' sizes, the knob's track and section-coloured arc, the power dot, the Ice repairs.
- Proof: a contrast test over every named pair above at its floor (4.5 text, 3 signs); PanelSnapshot `panel-*.png` and the `-ice` copy in place of `-silver`; Preferences' test reading Fresh and Ice; tests naming Graphite or Silver rewritten (FirstMinutesTests and the snapshot).

Bundle 2: the top part.
- The chain chips (name, second line, missing, muted, empty B, the crowded three lines), the scope of the chosen stage, Always with the four faders, the OUT meter on Volume, the Macros button and strip, the lid button in the tab row.
- MCP: `glass.A.G1` becomes `chain.A.G1` (and `chain.master.F1`, `chain.A.amp`), still by place, `read_screen` adding the name; new `scope`, `fader.layerA`, `fader.layerB`, `fader.effects`, `fader.volume`, `macros`; `meter.out`, `macro.N`, `lid` and `always.*` stay.
- Proof: snapshots of the typical, crowded (worst), muted, empty-B and missing chains; the scope naming the chosen stage; a fader dragged, wheeled and typed as a knob; the meter's clip held 1.5 s on Volume; PanelLiveTests' glass checks rewritten for the chain.

Bundle 3: the lanes and cards.
- Loaded modules only, packed left; the "+" tiles; the right-hand column with Amp and Voices; the effects lane with its sub-label (fork 1's pick); the card widths by whole knobs; the effects' shrink rule; "Keep this size"; × as Clear; the drag that swaps; the type menus from "+" (fork 2's pick).
- MCP: `card.A.P2.*` stays by place; new `card.A.P2.clear`, `add.A.sources`, `add.A.filters`, `add.A.effects`, `add.master`, `card.A.P2.drag`; `card.*.pin` becomes `card.*.keep`; `rack.A.sources`, `.filters`, `.effects` stay.
- Proof: snapshots of the typical, worst, one card, empty B and unfolded cases; a test that the first four knobs sit at x 105 + 52k in every card; a swap by drag as one undo step with the hint line's words; the 303 library's row-click test (D358) still passing; PanelRackTests, PanelAlignmentTests and PanelModelTests rewritten for packed rows.

Bundle 4: the modulation lane.
- The chips in use plus Env 1, kept until the next load; "+ Add modulator" with the four groups; the second line of chips; the panel as today.
- MCP: `source.env1` and the others stay for the chips shown; new `source.add`; `modrow.*` stays.
- Proof: snapshots with 5 and with 13 sources in use; a drag from a chip still modulating at +25 %; the tests that count 19 chips rewritten (PanelTests, EditingModulationTests where they count).

Bundle 5: the knob's states, the tab row and the heights.
- MIDI learn's amber ring and Learn tag; the knob's box beside the knob with its tail; the ink frame with badges 1 to 8; the tab row's wells, the ink tab, the other layer's hairline box; the window's heights 869 and 941 (923, 995) and the lid closed's 599.
- MCP: `box.*` stays; `card.A.P2.knob.N` reads "learning" while learn waits; `tab.balance`, `tab.detune`, `tab.spread`, `tab.other` stay.
- Proof: snapshots of chosen, idle, rings, learn, box (left and flipped), drag and macros; PanelLidTests' heights (1082 to 869 and 941, 614 to 599); PanelAccessTests' names; MatrixPickTests and PanelKeysTests where they read heights or places.
- The docs: `docs/interface-v3.md` rewritten for the new panel, README's picture and a line in the architecture doc.

Not in 0.10.0: the level bars, the newest-voice scope and the three faders' meters (0.10.2); the pins (0.10.3); the lid closed's new arrangement (0.10.1); the growing card's drag and WP25's held points (D496: built into the new panel in those releases or straight after).

## What I could not check

- Inter was not measured against Archivo: it is not installed and nothing was downloaded. Whoever wants Inter: the builder measures the names at the 52 pitch with the font embedded, in a PanelSnapshot, before the type is changed.
- The drawing measures text with the browser's metrics, JUCE's may differ by a pixel or two. The builder checks in bundle 3 that no knob name is cut at 52, by the snapshot test's text-fit check, and shortens with the drawing's short names (Pulse Width to P Width and the rest) where it is.
- The 1080 screen's room assumes a 31 title bar and a 48 taskbar at 100 % Windows scaling; at 125 % scaling the app's 995 is 1244 device pixels. The builder runs the app on the user's screen through the MCP's screenshot at 100 % and 125 % and reports whether the window's foot is in view.
- The card screens in the drawing are stills, not the 0.9.7 drawings; the builder keeps the 0.9.7 screens and the snapshot shows them.
- The effects' shrink rule was tried on four made-up sounds, not on the factory bank. The builder runs the PanelSnapshot over every factory sound in bundle 3 and lists any sound where a card goes very narrow, for the lead.
- The lid closed's 599 is estimated, not drawn at true size. Bundle 5's PanelLidTests measures it; if it is over 614, the lead decides.
- How the Ice palette looks on a real screen beside other plug-ins: the lead looks at the snapshots through the MCP's screenshot once bundle 1 is in.
- Serum 2's control for adding an effect and Hive's effect page were not confirmed from a free source; neither is cited for a fork's recommendation.
