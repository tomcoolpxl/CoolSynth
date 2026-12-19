Alignment review of the built panel: a measured list of everything on the built panel that should share a line, a gap or a middle and does not (D406), at commit c292bba, from the test program's pictures of 2026-12-03 23:42 to 23:43.

The pictures are `build/CoolSynthMidiLearnTests_artefacts/Debug/*.png`, 1280 wide at scale 1. Some of them are gone: `panel-compact` went with compact in 0.12.0, and WP39's tests wrote others under new names.
A first pass measured the copies of 2026-11-30 01:59 to 02:07 (commit 4f75fdb); the builder rewrote them during the review, and every number below was read again in the new copies.
The layout code did not change between 4f75fdb and c292bba (only the layer tabs' menu and the menus' lens room).
All y and x are picture pixels; "a..b" is the first and last pixel row or column of a thing.
The silver twins share the layout code; panel-play-silver measured the same as panel-play.
The scripts are in `build/align-review/` (m.py and its crops).

## The case already decided, for reference

Not counted below: on the Play strip the Macros and Always groups are centred on each other (D406).

- Measured in panel-play.
  - Labels: Macros 189..197, Always 196..204.
  - Plate tops 209.5 and 216.5, bottoms 313.34 and 306.34.
  - Knob names 281..287 and 274..280, values 293..299 and 286..292.
  - All 7 apart, from PlayStrip.cpp:59-63.

## Top bar

Five findings.

- The texts of the bar sit on five different middles.
  - In panel-play, the middle of each text's capitals: room line "MAIN STAGE" 17..25 and the CPU reading 17..25 at 21; the sound's name in its well 17..26 at 21.5; Panic and Prefs 18..26 at 22; the logo 17..28 at 22.5; the tempo's digits 19..27 at 23.
  - The caps and wells themselves are 10.5..36.5, middle 23.5: the room line and CPU sit 2.5 above it, the name 2, the caps' words 1.5, the tempo 0.5.
  - Code: PlayStrip.cpp:27 barMiddle 23; the read-outs are placed with whole() at y 10 and letter at barMiddle - 10.5 (lines 149, 154, 160, 164), so their middle is 22.5; the caps letter at their area's middle (Parts.h:166).
  - Fix: one middle line for the bar, the caps' and wells' middle, with each text's capital height centred on it.
- The tempo's number and its unit do not share a baseline.
  - panel-play: "120.0" ends on row 27, "BPM" on row 25: 2 apart.
  - Code: PlayStrip.cpp:160-161, each centred on its own font, the number 0.5 lower.
  - Fix: the unit on the number's baseline.
- The caps and wells stand on half and odd fractions of a pixel, so their 1 px edges smear over two rows or columns.
  - panel-play: every cap and well spans 10.5..36.5 (rows 10 and 36/37 half dark); previous 150.97..173.22 (right edge over columns 172 and 173), the name's well 181.22..411.22, next 419.22..441.47 (columns 419/420 and 440/441), the tempo's well moved by a fraction with Panic (PlayStrip.cpp:42-55).
  - Code: PlayStrip.cpp:28-35 and 47-55.
  - Fix: every cap and well on whole pixels, the bar's 8 gaps kept.
- The gap before Panic is 21 where the bar's gaps are 8.
  - panel-play: "CPU 0%" ends at x 1117, Panic starts at 1139; the tempo's well ends at 1072 and the CPU reading starts at 1080.
  - Code: PlayStrip.cpp:48-51, the reading left-aligned in a box as wide as "CPU 100%".
  - Fix: the reading right-aligned in its box, so Panic keeps the 8 and the room for a longer reading falls between the tempo and the reading.
- Every cap's words sit above the cap's middle, here and across the panel.
  - Top bar 1.5 (Panic 18..26 in a cap of 10.5..36.5, panel-play); By room and By kind 1 (342..350 in 334..360, panel-play); the tabs 1 (342..350 in 334..360, panel-open-a); the lid's button 1.2 (246..255 in 231.67..271.67, panel-play).
  - The search field's words beside By room sit at middle 347, the caps' words at 346.
  - Code: Parts.h:44-50 and 166, letter() centres the font's whole box, descent included, not the capitals.
  - Fix: the capitals' middle on the cap's middle.

## Live picture

Two findings.

- The glass is 2 wider than the panel's right line.
  - panel-play: the glass ends at x 1264 (1265 open); Prefs, the lid's button, the tab row's other-layer box, the modulator plate and the keys end at 1262 (1263 open).
  - Code: PlayStrip.cpp:57, glassArea 17 + 1248.
  - Fix: 1246 wide, ending on 1263, the same line as the rest (or the whole panel's right line moved to 1265; see the rack's fourth column).
- What is printed on the glass is packed to the left: 16 inside the glass on the left, about 146 on the right.
  - panel-play: the glass from x 17, the letter A at 33, the first patch at 55; the meter's patch ends at about 1119, the glass at 1265.
  - Code: PlayStrip.cpp:69-71, columnX, jx, fx and mx fixed from the left.
  - Fix: equal room each side, the columns and the meter spread or the whole picture centred in the glass.

## Play strip

Two findings, besides the decided case.

- The lid's button is not centred on the plates beside it.
  - panel-play: the button 231.67..271.67, middle 251.7; both plates' middle 261.4 (209.5..313.34 and 216.5..306.34): 9.7 high.
  - Code: PlayStrip.cpp:65-66, lidClosedArea and lidOpenArea at y 231.67.
  - Fix: the button's middle on the plates' shared middle, once the decided case gives them one top and one bottom.
- The plates and the lid's button stand on fractions of a pixel, so their edges smear.
  - panel-play: Macros plate top 209.5 (row 209 half), bottom 313.34; Always 216.5 and 306.34; the lid's button rows 231/232 and 271/272, its left edge 1115.45 closed (columns 1115/1116) and 1108.91 open.
  - Code: PlayStrip.cpp:60-61 and 65-66.
  - Fix: whole pixels for the shared lines the decided case sets.

## Sound list and the Arp place

One finding.

- The search field's right edge and both caps stand on fractions of a pixel.
  - panel-play: the field ends at 302.31, By room 310.31..397.70, By kind from 405.70: their edges smear over two columns.
  - Code: SoundList.cpp:14-16.
  - Fix: whole pixels, the 8 gaps kept; By kind still ends on 487 with the list.
- The rest of the list is on its lines; see the last section.
- The Arp place is not built; see "Could not measure".

## Tab row

One finding.

- The tabs' gaps are 7 where the panel's are 8, and the other layer's box starts on a fraction.
  - panel-open-a: Layer A 17..85, Layer B 93..162, Matrix 170..235, so 7 clear between them; the tabs are 69, 70 and 66 wide from rounding outward; the box's dashed left edge at 251.34 smears over columns 251 and 252.
  - Code: Editor.cpp:20-23 (fractional areas), 122 and 129 (getSmallestIntegerContainer).
  - Fix: whole-pixel tabs 8 apart, the box from a whole pixel.

## The rack's rows

Ten findings.

- An empty slot is 1 lower than a card beside it, in every row.
  - panel-open-a: Sources, G1's bottom edge on row 483, the G2 slot's on 482; Filters 605 and 604; effects row, Delay 727, the tiles and very narrow cards 726 (panel-effects-5 too).
  - Code: Rack.cpp:39 slotHeight 113 against cardHeight 114, used at 1438 and 1463.
  - Fix: slots and very narrow cards 114, so a row has one bottom line.
- The fourth column (Amp, Notes) moves 2 with the sound and then ends past the right line.
  - With an empty slot in the row the Amp card is 971..1262 (panel-open-a); with all four filled it is 973..1264 (panel-screens-1, both rows), 2 past the line 1263 that Prefs, the lid, the tab row's box and the modulator plate keep.
  - Code: Rack.cpp:37 and 39, laid out at 1432-1441: four cards of 292 and three gaps of 8 need 1192, the row has 1190 (73 to 1263).
  - Fix: one column grid for every sound inside 73..1263; whole numbers that fit are cards 293 with gaps 6, or cards 290 with gaps 10; else the panel's right line moves to 1265 everywhere.
- Empty slots take fractional widths, so their columns miss the cards above them.
  - panel-layer-b, Filters with three empty slots: P1 ends at 363.33, P2 starts at 372.33, P3 at 671.67, each edge smeared over two columns; above them G1 ends at 364 and the slots start at 373 and 672: 0.7 to 1.7 off.
  - Code: Rack.cpp:1433, share = (room - filled cards) / empties.
  - Fix: whole-pixel widths, and an empty slot under a filled card takes that card's column lines.
- A compact card's head sits 3 below its first row of bars.
  - panel-compact, G1: the tag 380.5..396.5 and the arrow, middle 388.5; the first bars 376..395, middle 385.5; the tag's "G1" at middle 387.5, the bars' names ("SHAPE" 381..388) at 384.5.
  - The title "VA" shares its baseline (411) with the second bars' names: that line is right.
  - Code: Rack.cpp:1002-1003, the arrow at y + 18.5 and the tag at y + 10.5, against barsY 6 at Rack.cpp:47.
  - Fix: the tag and arrow on the first bar row's middle (y + 15.5), the tag on a whole pixel.
- A compact bar's value sits on the fill and against the name, as the bars D406 turned down for the tab row.
  - panel-compact: "50 ct" 227..256 lies across Detune's fill and its end; "85 %" 326..351 across Level's fill end; Ladder's "12.00 kHz" on its fill; "DETUNE" ends at 225 and "50" starts at 227, 2 apart.
  - Code: Rack.cpp:340-349 (RackBar::paint, the value right-aligned 6 in, over drawBar's fill) and 303 (nameGap 1.95).
  - Fix: the value off the fill, in its own well at the bar's right as D406 chose for Balance, Detune and Spread, and at least the gap the panel keeps between words.
- The compact Sources row leaves 15 under it where every other row leaves 8.
  - panel-compact: the compact cards end on row 423, the Filters cards start on 439; Filters to the effects line is 8 (492 to 501).
  - Code: ViewState.h:47 compactSources 53.25 (the row stays 60.75 for its label), used at Rack.cpp:2310.
  - Fix: 54 as the compact Filters row; the upright "SOURCES" is 47 long and fits.
- Tags stand on half and quarter pixels, and a whole card's tag sits 0.5 off a very narrow card's.
  - panel-effects-5: Reverb's and Chorus's tags 619.5..635.5 (rows 619 and 635 half), F1's and F3's on the very narrow cards 620..636, crisp.
  - panel-compact: the compact tag 380.5..396.5. panel-open-a: an empty slot's tag outline over rows 417/418 and 434/435 (y + 47.5); a tile's over 653/654 and 670/671 (y + 39.75).
  - Code: Rack.cpp:41 tagY 5.5 (drawn at 1078), 1003 (10.5), 991 (empty slot), 985 (tile); the very narrow card's slimTopY 6 at Rack.cpp:54.
  - Fix: every tag on a whole pixel, one tag top (6) for whole, narrow and very narrow heads.
- An unfolded card's further knobs drift off the four above them.
  - panel-card-unfolded: Level's value "85 %" at middle 333.5, Phase rand's "100 %" under it at 331.5; from the code the columns are 0.3, 1, 1.7 and 2.3 to the left; the rows step 75.84, so every second row falls between pixels.
  - Code: Rack.cpp:45 moreX 82.67, moreStep 51.33, moreRowStep 75.84; used at 1693; the main knobs use knobX 83 and knobStep 52 (Rack.cpp:43).
  - Fix: the further knobs on the main knobs' columns (83 + 52 per knob), rows a whole 76 apart.
- The knob's box closes with a mark 1.5 below its head's line.
  - panel-knob-box: the close mark at middle 454, "CUTOFF" and "A · P2 LADDER" at 452.5; the head's middle is set at 15.75.
  - Code: Rack.cpp:1813 boxHeaderMiddle 15.75, the mark lettered at 2199.
  - Fix: the head on a whole-pixel middle and the mark centred by its own ink on it.
- The knob's box will put a routing's amount on its fill when the amount is large.
  - From the code, not pictured: the fill runs from the middle across the bar's full height, and the value stands 6 in from the right end; in panel-knob-box the bar is 516..665 and "-35 %" is 631..659, so any amount above about +55 % lies under the value.
  - Code: Rack.cpp:1875-1891 (BoxAmount::paint).
  - Fix: as for the compact bars, the value off the fill.

## Effects row

One finding (its slots' bottoms and tags are under the rack's rows).

- The row never reaches the right line, and ends somewhere else in every state.
  - Its last place ends at x 1240 in panel-open-a, 1160 in panel-effects-5 and 1146 in panel-effects-12; the other rows end at 1262.
  - Code: Rack.cpp:1453-1467 lays the places 8 apart from 73 and leaves the rest; the fit rule only shrinks (Rack.h:57-66).
  - Fix: the row's last place ends on 1263, the slack spread over the gaps or put before the master group.

## Source strip

Two findings.

- The chips are 113.59 wide, so every chip edge after the first smears over two columns.
  - panel-open-a: the second chip's left edge over columns 192 and 193, the third's over 312 and 313, and so on along both lines.
  - Code: Sources.h:125-127, chipWidth (1190 - 54) / 10.
  - Fix: whole widths, six chips of 114 and four of 113, gaps 6, ending on 1263.
- The strip stands 10 under the effects row and 8 over the modulator row; the rack's rows are 8 apart.
  - panel-open-a: Delay ends on 727, the chips start on 738; the chips end on 859, the plate starts on 868.
  - The chosen chip's outline takes 2 of the 10 (rows 735 and 736).
  - Code: Rack.cpp:2317, stripTop effects bottom + 10.
  - Fix: 8 to the chips' outline line, or 8 to the chips with the outline drawn inside the chip; one rule for both sides.

## Modulator row

One finding.

- Shown in the effects row's place, the plate leaves 14 above the strip.
  - panel-live-in-effects: the plate 614..723 (110 high), the chips from 738; in the same place the effects row ends at 727.
  - Code: Rack.cpp:2317-2318 and 2349 keep the strip under a 114 row; Sources.h:175 plateHeight 110.
  - Fix: the plate 114 high in that place, so the window keeps its height and the strip its gap.
- The row's own parts are on their lines; see the last section.

## Matrix

Six findings.

- The group heads start on two lines of their own.
  - panel-matrix-list: "01" at x 17 and "LAYER A" at 39; the column head "SOURCE" and the rows' lamps start at 27, the rows' names ("WARMTH") at 44.
  - Code: Matrix.cpp:1422-1426 (rowX, rowX + 22).
  - Fix: the number on the lamps' line 27, the name on the names' line 44.
- The groups' rule is a 1 px line on a half pixel, two rows of half strength.
  - panel-matrix-list: rows 438 and 439 both 48 against a ground of 42.
  - Code: Matrix.cpp:1431, y + 4.5.
  - Fix: a whole pixel.
- List and Grid stand on fractions of a pixel.
  - panel-matrix-list: List ends at 78.7 (columns 77/78), Grid 86.7..151.61 (86/87 and 150/151).
  - Code: Matrix.cpp:35-36.
  - Fix: whole pixels, 8 apart.
- The grid's lines are 1 px lines on whole coordinates, each smeared over two pixels.
  - panel-matrix-grid: every row line over rows 575 and 576 (and 615/616 and on), every column line over 210 and 211 (and 258/259 and on).
  - Code: Matrix.cpp:1584 and 1595, and the chosen lens's lines at 1615-1616.
  - Fix: the lines on the pixels' middles (+0.5).
- The grid's source names start 1 to the right of the list's.
  - "WARMTH" at x 45 in panel-matrix-grid, 44 in panel-matrix-list; the grid's lamp 26..35, the list's 27..35 (middles 30.5 and 31.5).
  - Code: Matrix.cpp:1586-1587 (lamp at o.x + 14, name at o.x + 28) against 42 (dotX 10, sourceX 27).
  - Fix: the grid's lamp and name on the list's lines.
- The Matrix's fold line letters its words 3 further in than the rack's fold lines.
  - The "6 fixed" line in panel-matrix-list: arrow 32..34, words from 40; the effects line and the modulator line in panel-compact: arrow 29..31, words from 37.
  - Code: Matrix.cpp:1467-1469 (box + 16.5 and + 23) against Rack.cpp:1543-1544 and Sources.cpp:1254-1255 (28 and 28 + 6.27).
  - Fix: one inset for every fold line.

## Hint line and keys

One finding.

- The hint line's words start 1 right of the panel's left line.
  - panel-play and panel-open-a: "Point at a control" from x 18; the logo, "MACROS" and the Matrix's "01" start at 17.
  - Code: KeysRow.cpp:146 (the line from 17) and 136; the hint face's own side bearing.
  - Fix: the words' first ink on 17.
- The keys, their ground and "Hide the keys" are on the lines; see the last section.

## Preferences

Two findings.

- The caps, and the line over CPU, stand on half pixels.
  - prefs-app: every cap's top edge half on its first row (Save sound 142.5..168.5, Reset sound 414.5..440.5, the same on the right); the line over CPU over rows 477 and 478.
  - Code: Prefs.cpp:31-33 (capsDown 15.5, saysDown 47.5, rowWithoutSays 41.5, footLine 25.5 and the like), the line drawn at 307.
  - Fix: whole pixels for every row; the labels of the two columns already meet at 127 and 398 and should keep that.
- The keyboard size caps are not evenly spaced.
  - prefs-app: Off 281..339, 25 346..395, 37 403..452, 49 from 459.5, 61 516..565, 88 from 572.5: gaps 6, 7, 6.5, 6 and 6.5, with smeared edges.
  - Code: Prefs.cpp:31 capGap 6 after caps of fractional width.
  - Fix: whole-pixel cap widths, every gap 6.

## Menus

No findings.

- menu-source: heads and lenses share the column's inset (40 after the plate's 27; 190 after the column line 178), every row's words, lens and right-hand words share its middle (Warmth 519..527, lens middle 523.5), the plate and columns are on whole pixels.

## Could not measure

- The Arp place in the top bar and the Arp box: not built (the GAP at PlayStrip.cpp:32), nothing to measure.
- D406's additions (Always with seven knobs, the tab row's three wells, Solo and Muted tags, the Pitch and Mod strips, "Into A / B", the outlined card): not built yet.
- A layer's tab menu (menu-layer) and the controller pictures: not opened; the menus' code is shared with menu-source.
- The compact bars' and the knob box's look with large amounts: no picture shows them; the knob box's case is from the code.
- Text that is cut off rather than misplaced (compact bars' "C...", "RESONA...") is a matter of room, not of lines, and is left out.

## Checked and found aligned

- Top bar: the gaps between previous, the name's well, next and the room line (8 each); Panic to Prefs 8; logo, glass, "MACROS" and the list on 17.
- Live picture: the glass 10 under the bar's rule and 10 over its own; the layer letters on the blocks' middles (A 90..97 on 94); "OUT" on the tags' line (67..73); the effects' tags midway between the layers.
- Play strip: each plate's inner padding left and right (Macros 20 and 20, Always 15 and 15) and top (11 each).
- Sound list: rows 28 apart on whole pixels; in a row the lamp, the name and the engine pills share the middle (408 for Reese); By kind and the list end on 487.
- Tab row: the tabs' words and the box's words on one line (342..350); the box ends on 1263.
- Rack: the cards' columns at 73, 373 and 673 with a gap of 8 when cards and slots are whole; rows 8 apart (483 to 492, 605 to 614); the open card's head (arrow 382..384, tag middle 383.5, lamp 378..388, name and "10 more" 378..387) within 1; knob names on one line and values on one line across every card of a row, with and without a little screen, whole and narrow effect cards, the Amp and Notes cards (Sources 453..459 and 465..471, Filters 575..581 and 587..593, effects 697..703 and 709..715); the upright labels all at x 36..44 and on their rows' middles.
- Effects row: the tiles 44 wide and 8 apart; "Master effects" in the middle of its column; whole and narrow cards share their tops (614).
- Source strip: both lines of chips on whole rows (738 and 802), the names on one line per chip line.
- Modulator row: plate 17..1263, its name column, picture and knobs inside a 10 by 9 padding; the knobs' names and values on one line on both sides of the thin line (936..942 and 948..954).
- Matrix list: column heads over their columns (Amount 199, Moves 533 on the tags, Scaled by 953 on its lamp, Curve 1135 on its line); in a row the lamp, name, bar, number, arrow, tag, target, curve and remove share the middle (463.5); the rows' lamp and remove 10 in from each end.
- Knob box: its words on 406 on the left and its right-hand parts 13 from its right edge; the routing's row on one middle (496.5).
- Hint line and keys: the words on the line's middle (527..535 in 519..544), "Hide the keys" ending on 1262; the keys' ground 17..1262.
- Preferences: plate padding 20 each side; both columns' first and last labels on one line (127 and 398); the divider from the labels' top.
