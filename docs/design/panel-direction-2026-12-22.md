A starting point from the owner's remarks of 21 and 22 December 2026, for the designer to draw from; nothing is built.

# The panel after 0.31.0: the direction

The drawing is docs/design/mockups/direction-2026-12-21/index.html; all numbers are px of the 1280 panel, measured there.

## Settled

The navigation (D643, D644)
- One row under the top bar holds Layer A, Layer B, Matrix, Play, Editor, Controls, Keys, each a button with a light.
- Play and Editor are one joined pair and exactly one is on: the rows show the Play view or the Editor view, never both (the owner's pick of 22 December, D647). A saved state with both on opens in Editor.
- Controls (the row of pinned knobs) and Keys (the keyboard) stand apart from the pair, two on/off buttons.
- With no layer B the second button reads "+ Layer B" and has no light.
- The sound's name with ‹ and ›, Save and Revert sit at the row's right end.
- The sound list opened from the name has Init at the very top, under its own small heading, above the banks; the designer asked for Init within easy reach.
- A layer button's right-click menu: Copy to Layer B (on B: Copy to Layer A), Delete layer. The light is part of the button.
- Deleting A while B exists makes B the new A: a single layer is always A, and the button reads "+ Layer B" again.
- A click on a row of the strip also picks its layer.
- The eye before the views goes; today it is drawn only and takes no click.
- Arp stays in the top bar: the row holds what you look at, the Arp button what plays.

The strip's tiles
- Every tile in the strip has one width.
- The floor is the fullest chain spread evenly over the strip's 752: layer A with 3 sources, 3 filters, Amp and 6 effects (13 tiles), then the bracket and the 6 master effects in 3 columns.
- That gives 34.3, so no tile is ever narrower than 34.
- At the floor the links narrow from 20 to 10; a link with a mode flag (FM, Sync, Ring, AM) stays 16.
- With fewer tiles they share the room evenly, up to 140; wider, one or two tiles would turn into slabs.
- A tile shows one of three steps, laid out alike:
  - smallest (under 64 wide): the short name from the designer's list (Ldr, Cho, Phsr, Flngr, Dly, Rev, Comp), centred, and the level bar;
  - middle: the on/off lamp, the name, the level bar;
  - largest (full height and 76 wide or more): the lamp, the name, the small picture, the main value with its name, the level bar.
- The main value: a source's Level, a filter's Cutoff, an effect's Mix, the Amp's Level.
- With one layer the tiles take the plate's full height (94); the scope and the faders keep the plate at two rows.
- On this page: the fullest chain is 34 wide (smallest), an ordinary two-layer sound 99 (middle), the one-layer sound 82 (largest).

The picked layer on the strip
- A pale blue plate behind the picked row, from the look's own accent (Ice's blue; Fresh takes its own accent), clearly lighter than the track tone; the owner found the grey plate of the drawing faded, like the dimmed row. One tint for "picked", not a colour per layer.
- The row's letter becomes a lit button with the light; the other row's tiles at half strength.
- The same for A and B; with one layer there is nothing to pick and no plate.

The cards
- The states:
  - tiny: the FM or + block between two sources;
  - folded: 68 wide, picture and Open ›;
  - normal: four knobs, the least an open card shows;
  - wide: after the ›, more of its own knobs in the row;
  - full view: opened large over the rows, which dim; × closes it.
- The first four knobs of a card never move. VA's are Shape, Octave, Semitone, Level.
- When a sound loads, each row is laid out once: every card at four knobs; if four do not fit, the last cards fold, from the right; then from the left each card takes one more knob in turn while there is room.
  - Built 0.32.0: the row's first card never folds while one knob fits; it shows fewer knobs instead (a master lane of Delay and Reverb would otherwise load all folded).
- After that only the player's clicks change a card. When one opens or widens and the row has no room, the others step down:
  - the card touched longest ago first;
  - a wide card goes back to four knobs first, then a card at four knobs folds.
- The › is only on a card that still hides settings; the + after a row's last card is a small plain button on the card's middle.
- The Chord card's wide state shows the chord's keys (the chord on C, its notes lit, the root marked) beside its controls with Learn, so the chord is seen in the row; the Chord stands in the second row after the Voices to have that room (the owner, 22 December).
- The Voices card in the Play view has no A / B buttons of its own: it shows the layer picked in the navigation row, like every other card, and its row name says whose settings they are, "Voices · Layer A" or "Voices · Layer B".
- The Arp card's layer choice is the EG card's three-stop Target switch with the words A, B, A+B and "Plays" under it on the line of "Arp" and "Hold", in one row with them (the owner's pick of 22 December); the three stacked buttons go.

The full views
- A head line: the card's light and name at the left, then all its switches and stepped choices, × at the right, a hair line under it.
  - Arp: On, Hold, Euclid, Plays A / B / A+B, Div, Pattern, Oct. Amp EG: Loop, One Shot. VA: Shape. Chord: On, Learn, Chord.
  - A card with no switches has its name alone in the head.
- Below: only knobs, in their groups, the picture large at the left.
- The Arp's Hold is the older arp's Latch (arpLatch): keeps the arp playing after release. Latch's name and the older pattern choices do not return.

The Matrix
- With a busy sound the routes stand in two columns across the width, Layer A at the left, Layer B at the right.
- At the Editor rows' height (543) a column holds 12 routes with its heading and its fixed line.

The fullest sound, as loaded: no row runs over
- Two layers, A picked: 3 sources, 3 filters, both envelopes, 6 modulators, 6 effects and 6 master effects.
- Sources: needs 1091 at four knobs a card, has 840. VA 2 and Noise fold, then VA 1 takes 8 knobs, 31 left.
- Filters: needs 997, has 840. Comb folds, the Ladder takes 5 knobs, 38 left.
- Amp env and Envelope: 307 of 324, 17 left. Fx and Master fx in halves (D641): all six fold in each half, 110 left.

## Not decided

- The fullest Sources row misses two open sources and a folded one by 2 px, so as loaded only VA 1 stays open; the 2 px could come from a 6 gap in a full row, or from the + moving into the row's name strip.
- The full views' style: A, the card with its screen as the Arp had it before 0.29.0, or B, the grid; and which the others follow.
- The largest tile (140), the step break points (64; full height and 76) and the order in which untouched cards step down (from the right): guesses.
- How far the › widens a card: four more of its own knobs, or as many as the row holds.
- The window's height with one layer: kept, since the scope (94) and the faders (127) need two rows.
- The Mods row's own eye hides the chosen modulator's card (Rack.cpp, modulatorRowFolded); the owner found two eyes confusing.
- Master fx at today's width, Matrix as its own switch, the sound's place, a lit button's "on", and what the + opens.
