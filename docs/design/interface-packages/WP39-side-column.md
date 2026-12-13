# WP39: the side column and the x

The second half of 0.12.0 as built: the cards' edge of q3b variant B (D545, D546) and the x of q2 variant A (D544 Q2 A).
- No engine change, no parameter, no format change.
- The first half, the four picked changes, is WP38 (`WP38-picked-changes.md`).

## The side column

At a card's right edge, 14 wide: no band, no border, no hairline, no digit. Only two arrows, one above the other.
- The bigger "›" centred at the card's y 50, the smaller "‹" at y 66, each a chevron 3.4 by 7.4 drawn 1.6 wide in the ink.
- Their click spots are the column's 14 by 20, from y 38 and y 58.
- The one that cannot go further is drawn at 28 % and does nothing; the MCP says why.
- The modulation dot stays under them at y 101, in the ring colour of the largest hidden modulation.
- Every filled card has the column, including one that shows all its settings: a normal card is 84 + 54 a knob + 14.
- The plate runs under the column; the head and the knobs keep to the plate before it.

The bigger arrow is dimmed on a normal card that hides nothing and on the opened card. The smaller is dimmed on a folded card, and always on Amp EG and EG, which never fold.

Hints, on the hint line:
- bigger: `Unfold` on a folded card, `All settings · 5 more` on a normal one, then the hidden settings modulated, changed and pinned, as `mod: Pan · changed: Detune · pinned: Fine on knob 3`;
- smaller: `Fold` on a normal card, `Fewer settings` on the opened one.

The way to a hidden pinned setting rings the bigger arrow, 4 round.

The Arp's edge on the closed lid takes the same two arrows: the bigger opens the whole Arp, the smaller closes it.

## Three sizes

In the Sources, Filters, layer effects and master effects lanes.
- Folded: 58 wide at the lane's card height, the on/off dot at its top left, the name upright, no knobs. A click on it unfolds it.
- Normal: as before, with the column.
- All settings: the opened card, raised over the lanes, one at a time. Its smaller arrow, Escape or a click outside closes it. Its arrows sit inside its outline.

Folded by the player and folded by the lane:
- The smaller arrow folds a card; so does a lane's name strip, for every card in it. read_screen says `folded`.
- The effects lanes still fold a card by their own rule when full, the card touched longest ago first, and Keep this size holds a card's size. read_screen says `folded by the lane`.
- A folded card's read_screen line lists its first four settings' values.

## Compact went

- The 54-high compact card, the head's small triangle, the bars, and the lanes and window getting lower are gone. A lane keeps its 122.
- The effects row no longer folds to one line; a saved fold reads as open.
- The head's name moved 13 to the left, to x 27 after the dot (x 9 on Amp EG and EG), where the triangle was.
- A saved `compactCards` is read once as folded cards (not Amp EG or EG) and written back empty.

A click on a lane's name strip folds every card in it, or unfolds them all when all are folded. The Master effects strip does the same for the master's lane.

## The x

Drawn only while the pointer is on the card or the card has the keys' focus. Its room stays, so the name never moves.
- It is drawn in its spot's own paint, not in the lane's kept picture.
- None on Amp EG, EG or a folded card. A card of one or two knobs gets it when its whole name fits beside it. The opened card always shows it.
- Delete or Backspace clears the card in hand, as the x does: one undo step, the same notice and Undo. Not while a macro is armed, a menu or a text box is open, a dialog shows or a drag is held. A focused knob keeps its own Delete, back to its start.

## The MCP

- `card.X.Y.grow` and `card.X.Y.shrink`; `.arrow` and `.more` stay as names for grow; `.grow.dot` for the dot.
- `.compact`, `.bar.N` and `.arrow.pin` went, with a line in the server's text.
- read_screen gives each card's size: folded, folded by the lane, normal or all settings.
- `card.X.Y.opened.shrink` and `.opened.grow` on the opened card.
- `rack.M.effects` is the Master effects strip.
- `closed.arp.grow` and `closed.arp.shrink`; `closed.arp.more` stays as a name for grow.
- `card.X.Y.clear` says it is drawn while the pointer is on the card.

## Choices made

- Every filled normal card keeps the column, as both arrows are always there (D545: a card hiding nothing still has them, the bigger dimmed). Cards that showed everything are 14 wider.
- The x goes on a one- or two-knob card only when the whole name fits beside it.
- A folded card's read_screen lists its values from the settings, as it has no knobs.
- The x and the focus: the card has the focus when it or a part of it has the keys.
- Delete with the lid closed or on the Matrix does nothing new.

## Cost to the player

- Cards that showed every setting lose a knob where a lane was tight.
- Compact's bars, dragged without opening a card, are gone; a folded card shows no values on the panel.
- The count of hidden settings moved from the edge to the hint line.

## Times

- After both rounds, at 175 %, three runs: the whole window made anew 45.1 to 47.1 ms (0.11.2: 46.3 to 47.6).
- The whole board painted 12.3 to 16.7 ms plain, 14.1 to 19.7 armed (0.11.2: 14.4 to 15.6, 17.1 to 18.2).
