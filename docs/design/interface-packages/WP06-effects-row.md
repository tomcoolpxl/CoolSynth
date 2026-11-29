# WP06, the crowded effects row: a card in three sizes

Built by an agent on 2026-11-29 (`src/plugin/panel/Rack.*`, the test "Panel: the effects row", the pictures panel-effects-*.png); checked from its pictures and tests only, not in the app or a host. The user's own design, approved as drawn on 2026-11-29 (D382).
Checked by the lead against its page (D391): its open points are settled as built, and an unfolded effect's card shows its pin. Only the hint line's words for the arrow and a very narrow card wait, for the one list of hint words (D390).
The measure is `docs/design/mockups/coolsynth-etched-effects-row.html`, in graphite and in silver; open it and read its style sheet and its `fit` function before building.
It replaces what the rack does today when a row is crowded (the cards share the room and drop their screen and the knobs that do not fit).
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (effects row question)" and list it in the report.

## What it is for

A layer's effects row holds twelve slots (the layer's I1 to I6, the master's F1 to F6) in a room of 1246, and a whole card is 292 wide.
21 of the 139 factory sounds fill more than two effects in a layer's row.
With this, every filled effect stays in the row with its knobs within reach, whatever is filled.

## The three sizes

Whole.
- The card as built today, 292 wide.

Narrow.
- The same card without its little screen, as wide as its head and its knobs need. Its head: arrow, tag, name, lamp, pin; no "n more".
- On the page a narrow card of two knobs is 144 wide, of three 169, of four 221; the built card's knob is wider than the drawing's (56, WP06), so take the built card's own measures.

Very narrow.
- 58 wide and as tall as every card (113), on the card's own plate with its edge, corners and shadow.
- On top, in one line 16 high, 5 from the top: the tag at the left, the lamp 6 after it, the pin at the right; 4 at the sides.
- Under it, side by side and centred: the name upright (reading upward, the row labels' lettering at 9.5 in the card name's ink) and the card's main knobs small, one under the other, 18 each and 2 apart.
- A small knob is the kit's knob at 18: the printed line and the value band, eleven tick marks, the shadow, the body, the pointer; no name and no value. On the page its body is 5 in radius, the band 2.2 thick at radius 7, the ticks from 6.9 to 8.7 and 0.7 thick, the pointer 1.4 thick.
- A small knob turns like any knob; under the mouse the hint line says its name and value.

## The rule

- Every filled card starts whole.
- While the row is wider than its room, the card touched longest ago that is not pinned steps down one size (whole, narrow, very narrow); the same card again if it can, then the next oldest.
- Pinned cards step down only when no unpinned card can, the one touched longest ago first.
- Empty slots keep their tile of 44.
- The worst case: twelve filled is one whole and eleven very narrow, 1130 of 1246. A second whole card does not fit then, so a pin cannot hold one.
- The row is laid out again whenever what it depends on changes: a slot filled or emptied, a type changed, a card touched, a pin, a size stepped by hand.

By hand.
- The arrow in a whole or narrow card's head steps that card down one size.
- A click on a very narrow card, outside its knobs, lamp and pin, opens it whole and counts as touching it.
- The pin holds a card at the size it has; a click on a lit pin lets it go, and the card keeps that size until the row needs room or a click opens it (D391).
- An effect's card unfolded keeps its pin in its head, where the whole card has it (D391).

What counts as touching a card, the user's pick (D384): everything that moves it.
- A mouse press anywhere on the card, a turn of one of its knobs with the mouse included.
- One of the slot's settings changed by a controller's knob or by the host's automation.
- Not a routing moving a setting: an LFO on a Mix does not touch the card, only the setting itself changing does.
- Loading a sound is not a touch of every card: after a load every card starts whole and the rule fits them, slot order deciding between cards never touched.
- The user knows the cost and chose it: with automation running, cards change size by themselves during playback. So the row is laid out again only when the outcome of the rule changes, never once per changed value, and the touches are read on the frame clock, not on the audio thread or in a parameter callback. Measure a layer tab's frame time with two effects automated in turn and report it.

What is remembered, the user's pick (D384): as the folds are.
- A card's size by hand, its pin and the order of touching are view state, kept the way the rows' and the keys' folds are kept (`ViewState`), and come back with the session.
- A pin stays on its slot through a sound's load only while that slot is still filled. Nothing of this goes into a sound's own saved format.

## Names for the MCP and the tests

- `card.<layer>.<slot>.pin`, and `card.<layer>.<slot>.knob.N` on a very narrow card as on a whole one. The arrow keeps the name it has.
- `read_screen` says each effect card's size in a word.

## Pictures and tests

- Pictures, each with its `-silver` twin, beside the test program: the mock-up page's rows rebuilt on real sounds or on slots filled by the test: two, three, five, five with Delay pinned, eight, all twelve, all twelve with four pinned. Read each and compare it with the page before reporting.
- Tests: the rule's results for those seven rows (which card has which size); no row wider than its room for any number of filled slots from 0 to 12 with every type; nothing of a very narrow card outside its box or on another part, for every effect type (the longest name is "Compressor"); a press on a small knob changes its setting; the arrow, the click that opens, the pin; every name inside its section.
- The frame time of a layer tab with twelve effects, against today's.

## Not in this piece

- The sources' and filters' rows: their cards keep compact as built.
- The effects row's own arrow, which still folds the whole row to its line.
- Any movement between sizes: a card changes size at once.

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md`, `docs/design/INTERFACE_ARCHITECTURE.md` and `WP06-rack.md` first.
- One optimised Debug build per change, only the tests the change touches; the test program calls `coolsynth::diag::keepFailuresOffTheScreen()` first; never a loop that waits and kills; no screen control.
- Rows and cards are pooled and never deleted inside their own click (WP05's fault).
- Commit by path with a message file, fetch, push; docs and `TODO.md` in proportion.
