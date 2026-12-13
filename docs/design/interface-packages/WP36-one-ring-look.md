# WP36: the one-ring look

The specification of 0.11.1 as built: the knob at the layout draft's size, one ring per knob (D535), the pin number on the cap, the card screens, the on/off dot and the selected card's outline (D532, D533, D535).
- The source is the layout draft's export of 2026-12-13 (Draft1, EncoderTest and ButtonTest), its values read from the text. Where the draft and this page differ, this page holds.
- No engine change, no parameter, no format change.

## The knob

Every knob the kit draws: cards, opened cards, the modulator row, Always, the Arp and Chord lanes and the combine block's Amount.
- A 44 knob's ring is 38.72 across, its cap 27.85, the arc 5.43 wide from the cap's edge to the ring's: no gap between them.
- 270 degrees with flat ends, on a dark track, #2b3740 on Ice and #3a3f48 on Fresh.
- The pointer from 4.2 to 10.3 out, 2.42 wide with round ends: #2b363f on Ice, Fresh's light #e9e6df.
- Everything else scales with the ring: the Pinned strip's knobs have a 48 ring (cap 34.5, arc 6.7, pointer 3.0), the narrow effect card's small knob 16.2 (cap 11.7, arc 2.3, pointer 1.4).
- The Matrix grid keeps its 30.8 ring in its 40 rows, drawn the new way.

The Ice cap: a 135 degree gradient, #d0d0d0 at the top left, #eeeeee in the middle, #ffffff at the bottom right.
- The draft's five shadows scaled to the cap (the draft's cap is 164): a white inner highlight at the top left, a soft inner shade at the lower right, a faint outer glow at the top left and two outer shadows at the lower right, the widest 36 of the draft's units.

The Fresh cap is EncoderTest's dark one: #4a5863, #2b363f at 45 %, #1c242b.
- A white inner highlight at the top left (30 %), an inner shade at the lower right (black, 45 %), a small outer shadow under it; no white glow.
- The pointer reads 9.9 to 1 on the cap's middle, 5.9 to 1 at its lightest.
- The cap's edge on Fresh's card (#14161a): 2.5 to 1 at the top left, 1.15 to 1 at the lower right, where the cap melts into the card as the draft's dark encoder does.

The cap and its shadow are rendered once per diameter, look and screen scale into kept pictures, as the soft shadows of the boxes are. A paint only places them: no blur inside a paint.
- The still picture of a row holds the track, the shadow and the cap.
- The live value arc is drawn over the shadow, not under it: the shadow drawn again over the arc, held to the arc's shape, cost 1.86 ms more on the whole board (15.92 against 17.77 ms, about 12 %), not next to nothing. The switch stays in the kit (kit::setKnobShadowOverArc) for a later look.

Kept as ours, not the draft's:
- The value arc from the middle on knobs with a middle (pan, pitch, Brightness, Space, the amounts): the draft draws none there.
- The idle state at 40 %, the padlock on the cap, Volume's 0 dB tick.

Cards, opened cards, the modulator row and the Arp lane put their knobs 54 apart, one spacing everywhere (the EG's 58.5 in the draft is not taken).
- A card is 84 wide and 54 a knob, 14 more with its side tab. The opened card has rows of at most 14.
- The left lane is 8 narrower, 898 with 870 for cards; the right column 8 wider, 342 at 922, so Amp EG and EG keep four knobs and their tab (314, to 1260).
- The Arp lane's knobs start at 279 so the seventh ring ends inside its card; Chord and Strum stand 27 either side of their card's middle.
- The Always strip, the Pinned strip's layout, the lanes' and cards' heights and the lid's height do not move: the knob's box stays 44.

## One ring

A knob shows one ring and nothing round it. Gone: the two modulation rings and the "+N" count, the live arc, the drag ring, the outline ring of a hovered source, the armed and pick dashed rings, the pin hover ring, the learn ring and the box ring.

The rest dot: a knob moved by modulation shows a dot under its ring at 6 o'clock, in the gap between the ring's ends, on the ring's middle line.
- 4 across on a 44 knob. One source: its colour; several: the ink (Fresh: #eef3f6).
- On Ice a coloured dot has a 1 px ink rim (#1f2a31); on Fresh none.
- A modulation that is bypassed or at 0 % does not count; a knob with none shows no dot.
- A click on the dot opens the knob's box, where every modulation is listed and set.

The live dot: while a note plays and the value in use differs, a white dot 4.4 across with a 1 px ink rim on the ring's middle line at the value in use.

Ranges on demand: a selected, hovered or armed source (a modulation chip, a macro's name or knob, the modulator row) shows its span on every knob it moves.
- On the empty track the span is the source's colour inset in the track: the track's width less 1 on each side, so 1 px of track frames it and the ring stays whole. Over the value arc it is a 1.8 line in the track's colour along the arc's middle.
- The knob under the pointer or with the keys' focus shows the reach of all its modulations together, drawn the same way: the source's colour for one, #eef3f6 for several.
- A drag on a span of the selected or armed source sets that source's amount, one undo step, Shift for fine; let go at 0 the modulation goes, with a notice and Undo. Arming's own drag on a knob is unchanged.

Can take what you hold: while a source or a macro's handle is dragged, a macro is armed or pick mode is on, every knob that can take it has its whole ring cut into segments.
- The same gaps run through the value arc as through the empty track, in the card's colour, so a knob at full value shows it too: coloured segments beside dark ones.
- Ice: the empty track's segments in its own colour; Fresh: #8a9aa6. Segments 3 and gaps 2.6 along the ring's middle, scaled with the ring.
- An armed source's existing spans stay solid and uncut. One mode shows at a time.
- A compact card's bars and a very narrow card keep their lit or dashed outlines; the small knob follows the knob's rules on its one band.

What went, and where it is now:
- The learn ring: the amber Learn tag in the value line stays.
- The box ring: the box itself points at the knob with its tail.
- The "+N" count: the rest dot in ink, its click opening the box; the box lists them all.
- The pin hover ring: the pin's number inverts and its strip place lights.
- The keyboard's focus mark is a rounded box round the knob, its name and its value.

## Pins and the controller's numbers

A pinned knob wears its number on its cap: a #1f2a31 circle 15.7 across on a 44 knob, the number in white mono, drawn over the pointer so the pointer's tip shows past it toward the value. It replaces the 13 px square at the top left.
- On a pinned knob the pointer reaches the cap's edge less 2 (11.9 out on a 44 knob), so 4.1 of it shows past the circle; the draft's 10.3 left 3.6, which read as a stub.
- With the pointer on the pinned knob or on its strip knob, the circle inverts (white, an ink rim, an ink number) and the strip's place lights as on hover; no ring. read_screen's hover line stays.
- A fader keeps its square.

The controller's knob number on the card in hand is a 13 rounded square (corner 3), filled in the card's colour with a 1.5 ink edge and an ink number, at the knob's top right, on the card and on the opened card alike. The Pinned strip's layout and its own small marks are unchanged.

## Screens

A card's screen (its little picture, not the scope, chips, sound list, pattern screen or modulation chips): a 1 px edge and a glass, corners 6, both 135 degree gradients.
- Ice: the edge #c3d0d9, #50606c at 45 %, #0c1115; the glass #46586a, #1c262e at 40 %, #05080a.
- Fresh: the edge #5a626e, #272c34 at 45 %, #050607; the glass #2a313a, #12161b at 40 %, #050608.
- The curve is held inside the rounded glass. Size and place unchanged; an off card's screen at 40 % as before.
- The curves where the glass is lightest: Ice's pink 2.16 to 1 on #46586a (orange 3.11, green 3.80), 4.5 to 1 and more past the middle; Fresh's at least 5.2 to 1 (5.9 and 8.0 for the others), against 7.5 to 11.6 on its old flat screen.

## The on/off dot

First in the card's head, where the screen's left edge is: the dot, 6 after it the arrow, then the name.
- Ice: 12 across with a 1.5 #1f2a31 ring; inside the section's colour when on, the card's colour when off; flat, with the draft's glow at the top left and shadow at the lower right, kept as one picture per colour, state and scale.
- Fresh: the same place, its ring in the section's colour as before, filled when on, no glow.
- The click covers the dot and 3 round it. The MCP's names stay (card.A.G1.lamp).
- Compact cards and the envelope cards keep their heads; the combine block's dot stays where it is, drawn the same way.

## The selected card

The card in hand's outline is 2 wide inside the plate, over the side tab's hairline and edge, 5 round: #1f2a31 on Ice, the ink on Fresh.

## The MCP

- card.X.Y.knob.N.ring.1, .ring.2 and .count are gone; card.X.Y.knob.N.mod is the rest dot: a click opens the box, read_screen lists its sources and amounts.
- Each knob's read_screen line keeps what modulates it and the value in use, and adds its rest dot, the span it shows, its dashed track and why, and its pin.
- A line ONE RING lists the knobs showing a span (and whose) and the knobs dashed (armed, pick or drag).
- The drag tool takes `<knob>.span` with an amount: the span of the selected or armed source.
- The hover tool on a knob shows its reach and says it.

## As built

Choices the layout draft left open, each taken closest to its picture:
- No cap shadow over the value arc (see The knob).
- The right column 8 wider and the left lane 8 narrower, so Amp EG and EG keep four knobs; the other way, they drop Release behind their tab.
- The controller's square 3 further out each way than the old circle (12 right of the knob's middle, 28 over it), so its corner keeps off the larger ring.
- The Always strip's knobs stay 52 apart: its faders' places are fixed.
- A connection the engine always makes counts for the rest dot.
- A knob the armed macro moves already is cut too, its span solid and uncut: it takes the armed drag like the rest.
- While a macro is armed, a click on a free place's "+" ends the armed state first (WP35); a second click starts pick mode. So the two dashed modes never meet.

The heights do not move: the knob's box stays 44 high, so the lanes, the cards and the lid keep 0.11.0's heights.

The cards that show fewer knobs at 54 than at 52, in the narrower lane (the effects lose none):
- A lone source of any type: 13 knobs and its tab, against 14 (VA now hides Key, which cannot be pinned).
- Three sources: 2 each, against 3.
- Two filters: the first 5, against 6; the second and three filters unchanged.

Times, the whole board with the lid open (software renderer at 175 %, before and after):
- Plain: 14.56 and 14.54 ms. Armed: 17.29 and 17.37 ms.
- The warm first paint after the lid opens: 21.2 and 21.1 ms.
- The opened card and its shadow: 7.11 ms closed, 13.71 ms open (the repair's limit 6.95 for the difference holds, 6.60).
- The cap's shadow over the arc would add 1.65 to 1.86 ms.

The pictures (panel-look-*.png, Ice then Fresh) against the layout draft's:
- The draft's on/off dot is followed by the name, its arrow being the Fold button under the screen; here the arrow stays between the dot and the name.
- The draft numbers the Pinned strip's knobs on their caps; the strip's layout is unchanged here, its numbers at the top left.
- The draft has no side tab count, no controller squares and no outline for the card in hand.
- The caps, rings, arcs and pointers match the draft's in size and colour; the pointer reads a little shorter.

## Repair round

Five findings from the pictures, fixed in 0.11.1:
- A shown span is inset, the track framing it, so the ring reads whole on the light card.
- "Can take what you hold" cuts the whole ring, the value arc too, so a knob at 100 % shows it.
- The opened card drew the controller's numbers as filled squares at the top left; it now draws the card's outlined squares at the top right.
- A pinned knob's pointer is longer (see Pins).
- Pick mode's words stayed on the hint line after Esc when the pointer rested on nothing, as did the armed words; both now go when their mode ends.

panel-look-knobs.png is a row of real knobs cut from the board at 2x, one per state, each state set through the knob shown by its own setting; the pinned two come from the opened card, where Spread and Mix are. Its two several-sources cells show Detune with four sources, not three: the sound already routes one to it.

The cut's gaps are filled ring pieces in one path, filled once; stroked arcs cost 1.07 ms on 23 knobs, the pieces 0.77.

Times, medians of three runs with nothing else running:
- Before this round's last build: the whole board 14.89 ms plain and 18.49 armed; the warm first paint after the lid opens 21.8 ms.
- After: 14.60 plain and 17.25 armed (17.37 before the cut existed); the warm first paint 21.5 ms; the opened card and its shadow 13.55 open, 7.03 closed.
- Last round's 16.16 for the plain board was the machine: the same build gave 14.89 with nothing else running.
