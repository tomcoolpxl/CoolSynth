# WP35: click to arm a macro

The short specification of question 14's answer C (D527, D528, 2026-12-13): the handle and click to arm.
- The drawing is options B and C on `docs/design/mockups/questions-2026-12-12/q14.html`, with `q14-ice.png` and `q14-fresh.png`. Where the drawing and this page differ, this page holds.
- No engine change, no parameter, no stored name, no format change: an armed macro is the panel's state only, and what it makes is a routing as a drop makes one.
- The handle (q14 A) was built after 0.11.0 with the click that selects a macro; this package adds the armed state beside it.

## What arms

A click on the macro's handle, a press let go without a move, arms it.
- The handle's drag keeps assigning one knob, as built; a drag from a handle ends an armed macro first.
- A click on the macro's name or knob keeps only showing what it moves (selected), as built.
- The handle's hint: `Warmth · drag onto a knob to assign · click: arm`; one that moves nothing: `Warmth moves nothing yet · drag onto a knob to assign · click: arm`.
- A free "+" and a default knob have no handle and cannot arm.

## Armed

The lid opens if it is closed, and the Pinned strip shows, as for pick mode.

The macro's place and handle show it is armed, clearly apart from selected:
- The handle filled in the ink, its arrows white on Ice and the frame's colour on Fresh.
- The word "Armed" in place of its tag, on a tag filled in the macro's colour.
- The place washed and edged in the macro's colour, as selected.
- Each of these at 3 to 1 or more on its ground, both looks.

Every knob and bar that can take the macro gets a thin dashed ring in the macro's colour.
- The drag's own lighting decides which: what a drop of the macro could take now.
- 2 wide, dashes 3 and 2.6, a knob's ring 1 out from a drag's ring, a bar's or a narrow card's round its box.

What it already moves keeps the selected outline, and its way rings (its chip, the other layer's tab, a card's side tab).

The hint line stands: `Warmth armed · drag on any knob to set how much it moves · Esc: done`.

## A drag on a ringed or outlined knob

It sets that macro's amount on that knob and does not turn the knob.
- Up is more, down is less, from -100 to +100 %; 180 pixels the whole way, Shift 800.
- The modulation's arc is drawn live on the knob, as its rings are today.
- The hint reads `Warmth → A · Ladder · Cutoff: +32 %` while it moves, and is said when it is let go.
- A knob with no routing from the macro gets one as the drag starts, past 3 pixels.
- One undo step a drag.

Let go at 0 %: the routing is removed, with the notice and the Undo button.
- A routing the drag made and let go at 0 % leaves nothing: the hint says `nothing added`.

A double-click on a ringed knob removes the macro's routing from it: one undo step, the notice with Undo.

The knob's box does not open while armed.

A knob that cannot take the macro, with no ring, does nothing while armed; the hint says why.
- `Mode takes no modulation`, `Layer A: all 24 mod slots in use.`

## What keeps it armed and what ends it

It stays armed through:
- The layer tabs, a card's side tab and arrow, the chain's chips, the lid's button.
- Scrolling, the keys and notes played, the MiniLab and a DAW's automation (they turn the knobs' values as always).

It ends with:
- Escape, a click on the armed handle again, a click on empty ground or on a control that is no setting (as pick mode takes such a click).
- Arming another macro: that one is armed then.
- The Matrix tab, a sound load, the macro stopping to be a macro.

Ending leaves the macro selected, its outline kept, and the hint says the selected line, `Warmth moves 3 settings`.

Never together with pick mode or MIDI learn: starting one ends the other.

## The keys and the screen reader

- The handle takes the focus by Tab; Return or Space arms, and ends it again.
- While armed, a focused ringed or outlined knob's Up and Down (Right and Left too) set the amount, 1 % a key, Shift 0.1 %; Delete removes it.
- The reader hears `Warmth armed` and each amount set.

## Through the MCP server

- A click on `macro.N.handle` arms, and answers with the ringed names; a second click ends it.
- read_screen has an `armed macro:` line: the macro, what is ringed and what it moves.
- The drag tool takes `macro.N.handle` with drop true, as today.
- While armed, a click on a ringed or outlined knob with `value` sets the amount (0.5 is none, 0 is -100 %, 1 is +100 %); the choice `remove` removes it.
- `escape` ends it.

## Built from

- Pick mode's cover, its pass rule and its lid opening (Board.cpp, `PickCover`, `pickPasses`, `startPick`).
- The selected macro's state: arming selects, and the armed knob sits beside `macroSelected`.
- The Matrix socket's held routing (`ModRoutings::addHeld`), and the ring drag's amount gesture.

## As built

- The dashed rings are drawn in the macro's own colour, where q14 B and C draw them in the ink; 3.2 to 4.4 to 1 on an Ice card, 6.5 and up on Fresh.
- "Armed" sits on the macro's colour in place of its tag, white letters on Ice with an ink edge, the desk's colour on Fresh; the handle is filled in the ink.
- A right click ends the armed state, as Escape does.
- A click on the top bar's sound arrows while armed ends it and loads nothing, as in pick mode.
- Through the MCP server a ringed knob clicked without a value sets nothing and says so; a value 0 to 1 sets the amount, 0.5 none.
- The whole board paints in about 17.3 ms armed with 24 rings, against 14.9 ms plain (the test program, Debug).
