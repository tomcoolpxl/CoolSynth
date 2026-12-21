# One layer or two: how the panel could use its room (research, 2026-12-21)

The question: the panel spends room on layer B that 199 of 219 factory sounds never use.
It shows which layer you edit only by a small tab.
Cards are often half empty: an envelope card has room for 16 knobs and mostly uses 4, and the Voices row sits beside empty room.

Looked at: `screenshot.png`, `docs/interface-v3.md`, `docs/design/ux-review-2026-12-21.md`, `src/plugin/panel/` (file sizes, Board.h, Editor.h, Rack.h, TopLayout.h), D640 to D642.

## What the references do

The reference set is the one in the project's rule: Serum 2, Phase Plant, Pigments, u-he Diva and Hive, FabFilter Twin 3, Ableton's Wavetable and Operator, and Logic's Alchemy.
For the layer question I added two kinds of reference, as the rule allows for each type of component:
- Hardware synths with two or three parts on one panel: Novation Summit and Moog One. Sound On Sound praises both panels ("simple to navigate and program"; "the layout is intuitive").
- The host's own layer devices: Ableton's Instrument Rack and Bitwig's Instrument Layer.
- Most of the core set has no layers at all. Diva and Hive have one voice path. Serum 2, Phase Plant and Twin 3 stack oscillators or generators, not layers. So the layer points rest on Pigments, Alchemy, Wavetable and the four added references, not on the core five.
- I saw no screens myself. Every point below comes from a manual's or a review's words, as noted.

### (a) One part against two or more

Most show one part's controls at a time and pick the part with a tab or a lit button (6 of the 8 that have parts):
- Pigments (version 1 to 6): the two engines share one area and you pick one by its tab. Tape Op calls it "selectable by tabs"; a Future Music review's only quibble is that you can't see Engine 1 and Engine 2 at once. In the default sound only Engine 1 is on (Splice).
  - https://tapeop.com/reviews/gear/130/pigments
  - https://www.pressreader.com/australia/future-music-9629/20190307/282501479925345 (seen as a search excerpt only)
  - https://splice.com/blog/arturia-pigments-feature-guide
- Alchemy (Logic 10.4): four sources A to D. The A, B, C, D buttons show one source each, and Global shows all sources with the master controls. The same buttons turn a source on and off; Option-click solos it.
  - https://help.apple.com/logicpro/mac/10.4/en.lproj/lgsi2cec5611.html
- Ableton Wavetable (Live 12 manual): each oscillator has a tab; a click on it shows that oscillator's settings, and the tab carries its on switch. A Sound On Sound review describes the expanded view with the oscillators across the top.
  - https://www.ableton.com/en/manual/live-instrument-reference/
  - https://www.soundonsound.com/node/4918672 (seen as a search excerpt only)
- Ableton Instrument Rack: the chain selected in the Chain List decides which chain's devices show. The Chain List and the key and velocity zone editors can each be hidden.
  - https://www.ableton.com/en/manual/instrument-drum-and-effect-racks/
- Novation Summit: buttons A and B choose the part the whole panel edits; pressed together they edit both ("Both").
  - https://userguides.novationmusic.com/hc/en-gb/articles/25003988877074 (the page refused my fetch; the facts are from a search excerpt of it)
- Moog One: Panel Focus buttons Synth 1, 2 and 3 choose which timbre the panel edits; hold several to edit them together.
  - https://moogmusic-help.freshdesk.com/en/support/solutions/articles/69000840716 (search excerpt)

Two add parts only when asked, so an unused part takes no room (2 of 8):
- Twin 3: oscillators come with a `+` under the last one and go with an `x` on hover, up to four.
  - https://www.fabfilter.com/help/twin/using/oscillators
- Phase Plant: a module comes from the dashed area under the stack, up to 32. Groups split the stack and can be open or closed.
  - https://kilohearts.com/docs/phase_plant
- Bitwig's Instrument Layer works the same way for chains: no fixed count, an Add button per chain.
  - https://www.bitwig.com/userguide/latest/advanced_device_concepts (search excerpt)

What an unused part looks like:
- Pigments: Engine 2 off, its tab still there. Alchemy: the source's letter stays, off. Wavetable: the tab with its switch off.
- Twin 3 and Phase Plant: nothing at all until added.
- None of them draws an empty second part at full size.

### (b) Which part the visible controls belong to

- The tab or lit button is the usual sign: Pigments, Alchemy, Wavetable, Summit, Moog One and the Rack all use it (6).
- A colour per part: only the Summit, as far as I found. Part A is blue, B orange and Both white on the panel's lights. Search excerpt of Novation's guide only; I could not open the page.
- A tint on the selected part: Bitwig shows the selected layer with a silvery tint (4.4 guide, search excerpt).
  - https://www.bitwig.com/userguide/bws44-504/advanced_device_concepts
- Alchemy marks each source letter with a coloured light: blue when it is on, green when it morphs.
- An overview of all parts: Alchemy's Global page, the Rack's Chain List, Bitwig's layer list. The detail stays one part at a time.
- Editing several parts at once has a control of its own in three: Summit (A and B together), Moog One (several Panel Focus buttons), Twin 3 (Alt while turning moves that knob on every oscillator).
- In short, a sign is common but colour coding is rare. Where a panel edits one part at a time (Summit, Moog One), the part's light is the sign. None I found tints the whole editing area, except Bitwig's selected chain.

### (c) Empty room and rarely used controls

- Controls behind a click or a "more" (4 of the set and its fx plugins):
  - Twin 3's effects each show one Amount knob and an on button; a click in the knob's centre opens all of that effect's settings.
    - https://www.fabfilter.com/help/twin/using/fxsection
  - Twin 3's modulation section starts with its sources hidden; `>>` shows them, and opening one folds the others "to save space".
    - https://www.fabfilter.com/help/twin/using/modulation
  - Alchemy's Simple view is the name bar and 16 performance controls (eight knobs, two XY pads, an ADSR); Advanced shows everything.
    - https://support.apple.com/en-kg/guide/logicpro/performance-controls-overview-lgsi7f5355c2/10.5/mac
  - FabFilter Pro-G's Expert mode enlarges the plugin to show extra controls, which are off while hidden.
    - https://fabfilter.com/help/pro-g/using/expertmode
  - Wavetable moves settings between the device view and its expanded view to fit the screen (Live manual, above).
- Shown only when used (2): Twin 3's sources and oscillators; u-he hides modulators not in use (a u-he developer on KVR, about Zebra and Diva's panels: https://www.kvraudio.com/forum/viewtopic.php?p=6638834).
- Fixed panels where every control has its place (2): Diva and Hive. Hive's maker praises its "clear layout", with the arp, sequencer and effects in one central area (https://u-he.com/products/hive/). Their room is never empty because nothing is optional; they have no layers.
- Collapsing: Phase Plant's groups open and close. Twin 3's sources fold when another one opens.
- In short, the majority keeps a short set on show and puts the rest one click away. Cards that size to their own contents (Twin 3, Phase Plant) beat fixed slots when things are optional.

## What the room costs today, measured

- The top card's chain plate is 127 high with two rows. With one layer, the B row is roughly half of it (about 60).
- With B empty, four controls do nothing: the B fader, Balance, Detune and Spread; Copy to B and the Layer B tab do little.
- That is about 60 px of height and four controls, so the larger empty room is elsewhere: in cards that keep slots they do not fill (envelopes, Voices).
- So a fix for layer B alone will not fill the panel; the card sizing must change too.

## Four ways the panel could go

### Way 1: colour the layer, keep the layout

- The strip stays as today, both rows always there; an empty B row is faint, with `+ Layer B` in it.
- Layer identity: each layer gets a colour, for example A blue and B orange as on the Summit. It shows on its tab, on its letter in the strip, as a 4 px rule down the rack's left edge, and as a light tint behind the rack's lanes. The row of the layer in view is lit in the strip; the other is dimmed.
- With B empty, Balance, Detune, Spread and the B fader stay where they are, drawn pale (as today). Copy to B and the Layer B tab stay.
- Card room: envelope cards show Attack, Decay, Sustain and Release, plus "N more"; lanes pack by their contents (below, for every way).
- Player gains: "where am I" is answered at a glance and nothing moves.
- Costs: the empty B row keeps its room. The colour must not collide with the section colours (sources pink, filters orange): the layer colours have to be different hues from those, or carried by the rule and tint only.
- Code: small. Editor (the tabs), the Rack's lane drawing and Skin's palette; PlayStrip's chain row dimming.
- Works like: Summit (part colour), Bitwig (tint on the selected layer), Alchemy (lit letters).

### Way 2: B on demand, the strip as the layer switch

- One layer: the strip shows A's chain alone, centred in the plate's height, its chips as today. Under it a thin dashed `+ Layer B` line (one chip high) where B's row would be.
- `+ Layer B` opens a short menu: Empty, Copy of A, A an octave down, From a sound…; this replaces Copy to B's first use. Copy to B as a button goes; the copy menu moves to the layer's right-click menu, where it already is.
- Two layers: both rows as today. A click on a row (or its letter) shows that layer's cards. The lit row in the layer's colour is the sign of what you edit. The Layer A and Layer B tabs leave the bar; Matrix stays.
- B empty: the B fader stays in place, pale with a `+` on its cap, so the faders never move. Balance, Detune and Spread stay in place, pale.
- Layer identity as in Way 1: the layer's colour on its strip row, its letter and the rack's left rule.
- The bar gets back about 130 px (the two tabs and Copy to B), for the sound's name or a wider Matrix button.
- Player gains: the chain he looks at is the layer switch, as on the Summit's lit buttons and in Ableton's Chain List; one layer looks like one layer.
- Costs: adding B moves nothing under the hand if A's row stays at the top and B appears under it (rather than centring A). The tabs' keyboard reach (Tab, F6) and the MCP names move to the strip's rows.
- Code: medium. PlayStrip (4128 lines; the chain rows, hits and faders), Editor (429; tabs out), Board's layout and TopLayout's plate widths, the Matrix's "Back to Layer A".
- Works like: Twin 3 and Phase Plant (added when asked), Pigments and Alchemy (one part's controls at a time), Summit and Moog One (the panel follows the lit part).

### Way 3: Way 2 plus a Layers card that takes the empty room

- The strip and bar as in Way 2.
- Balance, Detune and Spread leave the top slider row and go to a Layers card in the Play view, beside Voices, where the room is empty today. Glide goes to Voices, as the UX review asks. The slider row keeps Brightness and Space and the other sliders the designer wants there.
- The Layers card, with B empty: one line, `+ Layer B` and its menu. With B in use: Mode (Stack, Split, Velocity), the split key (click a key or learn), each layer's key and velocity range on the keyboard's A and B lines, Balance, Detune, Spread, and A, B or A+B for the arp (D640's choice, if the designer wants it here).
- This also unblocks the only blocked task of the UX review: splitting and velocity layers, whose parameters exist but have no panel control.
- Edit both: a held Shift on a strip row, or an A+B item, so a knob moves the same setting on both layers where both have that card. Optional; Summit, Moog One and Twin 3 have it.
- Player gains: everything about how the layers play together sits in one place, shown only when there are two, and the Play view's empty room is used.
- Costs: Balance, Detune and Spread move from where players have learned them (the top card) to the Play view, which is hidden when Controls or Editor alone are open. Pins can still put them on the top knobs.
- Code: medium to large. Way 2's work, plus a new card in PlayStrip's Play lanes, KeysRow's A and B lines turned draggable, and Board's heights.
- Works like: Ableton's Instrument Rack (chain list, key and velocity zones), Alchemy's Global page (all sources with their master controls), Moog One (each timbre's key range); plus Way 2's references.

### Way 4: side by side when there are two layers

- One layer: the rack full width, as today.
- Two layers: the rack splits into an A column and a B column, each half the width, with each card showing fewer knobs. The strip as today, tabs gone.
- Layer identity: by place (left and right) and the column's colour.
- Player gains: both layers in view at once, no switching.
- Costs: at 1280 wide a half column fits about 9 knobs a lane, so most cards fall to two or three knobs, and every card moves and shrinks when B is added. The rack's fit rules (Rack.cpp, 8211 lines) work on one lane width and would need two.
- Code: large. Rack, Board's layout, Matrix, Sources, the knob boxes' positions.
- Works like: Wavetable's expanded view and Alchemy's Global page show parts side by side, but only their few main controls, not full cards. None of the references shows two full parts side by side.

### For every way: cards that take the room they need

- An envelope card shows its four main knobs (Attack, Decay, Sustain, Release; on the Amp EG the same) and "N more", which opens the rest over the lanes below as cards already do. The Rack's "N more" and its fit rules exist (Rack.h, WP36); this is a card's places set to 4 by default with the rest behind "more".
  - Like Alchemy's Simple view (an ADSR among 16 controls), Twin 3's effects (one knob, the rest a click away), Pro-G's Expert mode.
- A lane gives its spare width to the card with the most hidden settings, as the effects lane already does (`pastEven`); extend it to Sources, Filters and the envelopes' column.
- Voices: the room beside it goes to the Layers card (Way 3) or, in Ways 1, 2 and 4, to the arp's steps and the learned chord, as the UX review suggests.

## Recommendation

Way 3: B on demand with the strip as the layer switch, and a Layers card in the Play view's empty room.
It follows what most references do: one layer's controls at a time, the second part added when asked, a lit part as the sign; the Summit and Ableton's Rack together are the closest models.
It answers all three complaints at once and unblocks the split, the UX review's only critical finding; build it in two steps (Way 2's strip first, then the Layers card) if a release needs it smaller.

## What I could not check

- I saw no reference's screen; every point rests on manuals, reviews and search excerpts, marked where only an excerpt was seen. Plan: the owner or designer opens Pigments' and Alchemy's demos (both free trials or part of Logic), and screenshots of the engine tabs and Global page go into `docs/design/`.
- The Summit's part colours and the Moog One's Panel Focus are from search excerpts of the makers' pages; Novation's guide refused my fetch. Plan: read the Summit manual PDF (Focusrite's download, free) for the colour wording before the designer relies on it.
- Serum 2: its manual pages on oscillators answered 404 to me, so Serum 2 is left out of every count. Plan: one more look at the current web manual's oscillator page.
- Hive and Diva have no layers; I did not confirm whether Hive's central area switches views or shows them all.
- I did not open `screenshot-fresh.png` or the Play view's pictures; the Voices row's empty room is from the brief. Plan: shoot `panel-0290-play-arp.png` and measure the free width before the designer draws the Layers card.
- The 60 px of the B row is read from TopLayout.h's plate (127 high, two rows), not measured on a picture.
- Whether layer colours can sit beside the section colours in Ice and Fresh without a clash was not tried; the designer's call, checked by contrast against Skin.cpp's palette.
- How often players use edit-both on the Summit or Moog One is not known from any source; it is in Way 3 as optional.
