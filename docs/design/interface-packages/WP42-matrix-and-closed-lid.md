# WP42: the Matrix tab and the closed lid as the designer drew them

Release 0.18.0, phase C of D571. The outside designer's working page (`docs/design/prototyping/prototypes/2026-12-13-simplified-layout/`, states `?tab=matrix` and `?lid=closed`) draws both; the app follows it in sizes, places, plates and spacing.
- Only sizes, places and shapes change. Every row, control, state, menu, key, hint, screen-reader name and MCP part stays and keeps its name.
- No engine change, no change to saved sounds or settings files, no new automation parameter.
- Not in it: the open lid's layer view, the top band, the browser and the other screens.
- His page is 4 narrower each side (his content 20 to 1260, the app's 16 to 1264): his places are read from his lane's or box's own edge.

## The Matrix, his measures

The lane: under the tab row and the Pinned bar, 10 down, the layers' lane look (10 round, the modulation tint), its strip 22 wide joined at the left in the LFOs' blue, "Matrix".

The box: 28 in from the lane's left, 6 from its other edges, a card's plate, 8 round.
- 12 down and 14 in each side, its head line 16 high: Source, Amount at 160, Moves at 470, the count ("3 of 24") at the right end. Inter 10 Medium, dim.
- The rows from 34 down: 30 high, 36 apart.

A row:
- The source in a well, 150 by 28, 1 down, Inter 11 SemiBold in the source's colour, centred.
- The amount: a track 220 by 6 at 162, 12 down, 3 round; the fill from its middle in the source's colour, no handle.
- The value in a well, 68 by 20 at 394, 5 down, JetBrains Mono 11.
- The arrow and the target as words, "→ VA 2 · Detune", Inter 12 Medium, at 474.
- The curve's word, Inter 10 Medium, dim, its right 28 before the content's right; his ×, 16 wide, dim, at the right end.

The note "New modulation: drag a source onto a knob." in Inter 10 Medium, dim, its middle 12 over the box's foot.

Under the lane he draws the modulation section of the layer, where the layer tab has it.

## The Matrix in the app

The lane from the board's 330 (Pinned shown) to 13 over the hint line, as the layer tab's lanes end; the box in it as his.
- The columns from the content's left (58): the source well 58, the track 220, the value well 452, the target 532.
- The target as his words: a slot by its name ("VA 2 · Detune"); any other target by its own words when they name their part ("Env 1 · Times", "LFO 1 · Rate"), else after its section ("Amp · Pitch"), as his "Amp · Level".
- Kept from the app, in his type: Scaled by (the via's dot and "× name") at 974 with its head; the curve's word right-aligned at 1216; the × at 1228, its click 24 square.
- The group heads stay ("01 Layer A", its count and a line), at the content's left, the head-to-rows gaps as before.
- The head's count is the count of the layer shown last; the groups keep theirs.
- The fixed rows' fold, the effects groups, the selection's wash and its 3 wide bar, the stale and fixed rows at 62 %: kept, in the new places.
- The scroll mark: 3 wide, 6 in from the box's right (WP41).

The foot line, 6 over the box's foot: his note at the left, Grid and List at the right as WP41's buttons, 28 high, sized from Inter, the chosen one filled; Grid first, the view open last kept.

The Grid view in the same box: the column heads 8 down, the cells from 254 to the content's right (1244), the rows' names from the content's left, his type; the knob's box and its places as before.

The modulation section stays off the Matrix tab, and the lane keeps the full height.
- The section is the layer tab's (Rack): its live meters, its drags onto knobs and the card in hand all hang on the layer tab being shown. On the Matrix tab a chip's drag would start with no knob to land on.

## The closed lid, his measures

The Pinned bar right under the top band, as the open lid's: 10 down, 88 high, its strip and its eight places.

The lanes 10 under it (10 under the band while Pinned is hidden), 192 high, 10 apart:
- Sounds, the rest of the width.
- Arp: 120 off, 390 on.
- Chord: 120 off, 190 on.
- Voices: 244.
- A column of 130 at the right: Open the lid, filled in ink, 130 by 40 at the lanes' top; Hide pinned or Pinned (N), 130 by 40, 10 under it.

A lane: 10 round, its strip 22 wide joined at the left, its card 24 in and 6 from the other edges (180 high, 8 round); a card's head switches 20 high, 4 down and 8 in.

The Sounds lane: the search well and By room and By kind 28 high, 6 down, 10 apart; the list's well 8 under them to 6 over the lane's foot; rows 28 high.

The hint line 13 under the lanes, the keys under it.

## The closed lid in the app

The closed height: 592 with Pinned shown (184, 98, 10, 192, 13, 26 and 69), 494 hidden; the keys folded take 68 off as before.
- It was 559 and 487: ViewState, the window's fit and the snapshot tests follow.

The Pinned bar: the open lid's bar, knobs, names, handles and × in the same places, at the board's 184.

The lanes from 292 (194 hidden), in his order: Sounds, Arp, Chord, Voices, the buttons' column.
- The buttons' column 1134 to 1264: Open the lid (filled), then Hide pinned or Pinned (N), the open lid's words; no ▾ or ▴.
- Voices 880 to 1124, Chord 680 to 870, the Arp 270 to 670 on and 550 to 670 off; Sounds from 16 to 10 before the Arp.
- The Arp stays 400 wide while it plays: in his 390 the side tab would lie on the third knob of a row. The facts keep 400; his page reads his own 390.
- The Chord stays 190 while off: Learn, the keys and its two knobs stay in reach as today. Its two knobs keep the Arp's second row line (130 into the card), under the keys, as they did when the card stood 34 lower.
- Every lane gets his joined strip (22), his padding (6) and his 10 round corner; the cards keep their content.

The Sounds lane: the search, By room and By kind 28 high, 6 down, 8 apart (WP41's gap); the list's well 4 under them, 148 high with 4 inside, so that five rows of 28 still fit (his 8 leaves four and a half); one column of rows as today, so the keys and the scroll stay as they are.

The raised Arp, the Voices' A and B, Learn, the chord's keys, the list's menus and keys: as before, in the new places.

## Three small things

"Layer env" reads the same everywhere on the panel.

The dialogs and small boxes (Preferences, Save sound, the controller card, rename, delete, the knob's box) take the menus' soft shadow (0 8 24) of 0.17.0 in place of the banded one.

The snapshot panel-save-name-in-use types a name from My sounds, so the picture shows the warning.
