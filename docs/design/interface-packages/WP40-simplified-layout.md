# WP40: the designer's layout in the app

The outside designer's board `docs/design/prototyping/prototypes/2026-12-13-simplified-layout/` taken into the app's layout, under the owner's decisions of D566.
- The lid stays: two fixed views. The open view gets the Pinned bar under the tab row and Hide pinned.
- Every part of today's panel the board leaves out stays, with its function, where today's panel has it as far as the new layout leaves room.
- The Pinned bar's empty places stay empty, with the plus sign; the four defaults (Glide A, Brightness, Space, Volume) no longer fill them, on the open and the closed lid alike.
- A card keeps today's two arrows and shows as many knobs as fit; Fold is added under its picture.
- The Matrix and the closed lid are restyled only.
- No engine change, no change to saved sounds, no new automation parameter. The envelope's Target switch and Wheel on the layer LFO are not built.

Three builders, one after another; each run is a release of its own.
- Builder 1, 0.14.0: the open lid from the tab row down, without the modulation section's inside: the tab row, the Pinned bar and Hide pinned, the rows and cards with Fold, the tile between the sources, the envelope cards, the effects rows, the empty Pinned places on both lids.
- Builder 2, 0.15.0: the top band (top bar, chain, scope, Always and the faders) and the modulation section's inside.
- Builder 3, 0.16.0: Copy to B and Copy to A, the Layer LFO name, the kit's facts and its picture of the panel, the documents and the version. Everything skipped in 0.14.0 and 0.15.0 is done there: the README and its pictures, `docs/interface-v3.md`, the history line in GEMINI.md and the kit's `panel.html`.
  - Left by 0.15.0: the settings card's Matrix button, 104 by 14 under its picture at 9, 74.5; that place is empty.
  - Left by 0.15.0: "Layer LFO 1" on the tile and the card; both still read "LFO 1".
  - Built in 0.18.1 (D575): the card's amount bar, 68 wide at 126, shows one of the source's modulations and sets its amount as its Matrix row; a menu chooses among several, a dim "None" stands for none; the knobs start at 230, as his.
  - Left by 0.15.0: the card's dot is today's fold triangle, in the dot's place; what the source moves and its sentence follow the name on the head line on a card without knobs, and stand in two lines 15 after the last knob on one with knobs (his board has neither; the dials reach into the head line).
  - Left by 0.15.0: `panel.html` still draws the 0.13 top band and modulation lane; the README pictures and `docs/interface-v3.md` show the old ones too.
  - Left by 0.15.0: the scope stays 200 wide (the engine's 192 columns, one pixel each) with its box 80 high and the note line under it, not his 180 by 90.5.
  - Left by 0.15.0: the voices and the CPU reading stay two parts 10 apart, not his one line with a dot.
  - Left by 0.15.0: the band ends at 184, one short of his 185 (plates 126 high, not 127): a multiple of 4 keeps every part under it on whole pixels at 125, 150 and 175 %, as 164 did; the open panel is 950 and 852, the closed 559.

## How it was measured

The page rendered headless in Chrome at width 1280, every element's box read with `getBoundingClientRect` after the kit had laid out (a copy of the page with a small script, in the builder's scratch folder).
- The page reports 978 high, but 27 of that is the look switch drawn under the panel; the panel itself ends at 950.5 with Pinned shown and 852.5 with it hidden.
- His face is inset 10 with 10 of padding, so his content runs from 20 to 1260. Today's runs from 16 to 1264.
- Below, "his" numbers are on his page; "app" numbers are where 0.14.0 puts them, under today's top band.

## His sizes, top to bottom

The top bar: 48 high, its controls 28 high from y 10; Prev and Next 28.5 wide, the sound's name well 210, Revert 58.5, the tempo well 85, Panic 53, Prefs 51.5, 10 apart.

The chain band: two plates 127 high at y 58, 10 apart; the left 790 wide, the right 440.
- The chain in two rows of chips 42 high, at y 16.5 and 69 in the plate, from x 12; five chips 111.2 wide, 4 apart.
- The scope at x 598 in the plate, 180 wide: its head 14 at y 8, its box 90.5 high 4.5 under the head.

The Always box: its strip 22 wide, three knobs (40.9 across, white caps) at a pitch of 55.3 from x 31, their boxes 52 by 70 at y 26; then a hair, and four faders 48 wide at a pitch of 55.4, 98 high from y 4, the thumb 15, its meter 4 wide 33.6 in.

The tab row: 28 high, 10 under the band.
- Layer A and Layer B 64 wide, Matrix 57.5, 8 apart; the words Inter 11 semibold, 12 each side.
- Copy to B 92.5 wide, 8 after Matrix.
- Balance, Detune and Spread 18 after it, 14 apart: the name Inter 10, 8 to a well 24 high (1 under the row's top), its value in JetBrains Mono 11 with 10 each side.
- At the right end Hide pinned 88 wide and Close the lid 89.5, 8 apart, ending at the content's edge.

The Pinned bar: 88 high, 10 under the tab row.
- Its strip 22 wide at the left, the bar's whole height, "Pinned" upright.
- A box 6 in from the bar (76 high), the places 6 in from the box: eight places 144 by 64, 6 apart.
- A pinned place: its knob 54.6 across (the pin variant, a white cap, its number in an 18 circle on the cap) with its middle at 36, 32 of the place; its tag at 69, 9.5 (14 high, Inter 9 semibold, the section's colour on the dark well); the name at 69, 26.5 (Inter 12 semibold); the value at 69, 39 (JetBrains Mono 10); × 7 from the right and 4 from the bottom.
- An empty place: a dotted ring 48 across at 12, 8 (its middle at 36, 32) with the place's number in an 18 circle; nothing else.

The rows: a lane is 109 high with 6 of padding, its strip 22 wide joined at its left, the cards 6 after the strip.
- Sources and Filters 874 wide at the left, Amp env and Envelope 358 at the right, 8 apart; Filters 7.5 under Sources.
- A card is 97 high, 101 + 54 a knob wide, 6 apart: its dot 12 at 8, 7; its name Inter 12 semibold at 26 (the middle at 13); its picture 52 by 44 at 8, 25.5; Fold under it, 52 by 14 at 8, 74, the words "‹ Fold" Inter 9 semibold on the small buttons' fill.
- The knobs: 44 across at a pitch of 54, the first one's middle at 104.75, 36.3; the name 12 high under the knob, the value 15 under the name.
- The side: a hair line at 80 + 54 a knob, then a column 20 wide with "›" whose middle is at 50.5.
- The plus tile after the cards: 22 wide, the card's height, dashed.
- The tile between two sources: 60 wide, the card's height, 6 from each card; its dot at 8, 9, its knob 44 across at 8, 20.4, its value 41.6 under the knob's top, the mode's foot 20 high at its bottom, the whole width.

The envelope cards at the right: Amp EG and EG, 316 wide, no dot, the name at 8; the picture at 8, 25.5; four knobs with the first one's middle at 94.75, the hair line at 295; no Fold. EG's third knob is EG int, the first filter's envelope amount (`pX.voice.env2ToP1`); its fourth place is the Target switch, which needs the engine.

The modulation section: 158 high, 9.5 under Filters, the whole width.
- The tiles 104 by 44, 6 in, 6 apart; "+ Add modulator" 150 wide.
- One settings card under them, 6 lower, 96 high (849 wide for the layer LFO): its picture 104 by 44 at 9, 26 and a Matrix button 104 by 14 under it; the amount bar 68 wide at 126; knobs at the 54 pitch, the hair separators 17 to 31 wide; Sync, Retrigger and One shot as upright pills 52 by 44.

The effects rows: 10 under the modulation section, a lane of 109 (the page rounds it to 108.5), the cards as the Sources'.
- Layer effects 874 wide at the left, Master effects 358 at the right; "+ Add a master effect" 176.5 wide.

The hint line: 8 under the face, 16 high, Inter 11 at x 16, "Hide the keys" at the right.

The keys: 6 under the hint line, 56 high, 12 under them; 52 white keys 22 wide, 2 apart, from x 16 to 1264; black keys 14 by 32.5; no wheels.

The open panel: 950.5 high with Pinned shown, 852.5 with it hidden.

## Where 0.14.0 puts it, under today's top band

Today's top band (0 to 164) and today's content edges, 16 to 1264, stay until builder 2; every row below shares those edges.
- The tab row at 174, 28 high (10 under the band).
- The Pinned bar at 212, 88 high; with Pinned hidden everything under it is 98 higher.
- Sources at 310 and Filters at 427, 109 high, 8 apart (his 7.5, whole pixels).
- The modulation section at 545, today's 170 high with today's inside (9 under Filters; his 9.5).
- The effects at 725, 109 high (10 under the section).
- The hint line at 847, today's 26 high; the keys at 873, today's 69 (13 under the effects: his text line and total kept).
- The lanes: the left one 16 to 898 (882, his 874 plus the 8 of today's wider content), the right one 906 to 1264 (358). The cards from 44; Amp EG and EG at 934.
- The Pinned bar from 16 to 1264, its box 44 to 1258 and its places 145 wide (his 144), 6 apart, so its edges are the lanes'.
- The open panel: 942 high with Pinned shown, 844 with it hidden, 54 more for a second line of modulation tiles. Closed: 539, as before.
- Builder 2: his band is 21 taller (185, not 164) and his modulation section 12 shorter (158, not 170). With both, the open panel is 951 and 853, his own.

## The kept parts he did not draw

- Save, Undo, Redo and the Arp light: in the top bar where they are; builder 2.
- The master effects chain: in the chain band where it is; builder 2.
- Own arp: in the tab row, 14 after Spread, as today. It costs the other layer's box 86 of width.
- The other layer's box: in the tab row from 16 after Own arp to 10 before Hide pinned, about 300 wide (441 today).
- The Pinned menu: today's Pinned (N) button. With the lid open it is the board's Hide pinned at his place, and reads "Pinned (N)" while the bar is hidden. With the lid closed it stays where it is. No cost.
- The pitch and mod wheels: left of the keys, as today. They cost his 52 keys: the keys stay today's 35 from x 107.
- Each voice's LFO 1: in the modulation section, as today; builder 2.
- Close the lid: at the tab row's end, his place. With the lid closed "Open the lid" stays where it is.
- Everything on the closed lid stays where it is.

## Open points of the board, and what was taken

- The board draws one arrow; the owner kept two. Both sit in his 20-wide column, 16 apart round the card's middle (the bigger at 40.5, the smaller at 56.5).
- The board draws no ×; the app's × stays in the card's head, only under the pointer, as today.
- Fold on a folded card: the board's kit says "Open ›"; the app's folded card is today's narrow card with its arrows, so Fold shows on normal cards only.
- Fold on Amp EG and EG: none, as the board; they never fold.
- EG int: built in 0.18.1 (D575) as the first filter's Env, the same setting as the filter card's Env knob. EG shows Attack, Decay, EG int and Sustain; Release is first behind the arrow; the EG card's controller and CLAP pages move Hold to the second page. Idle with no first filter or with it off.
- The Target switch: not built (it needs the engine).
- The effects lane: the page rounds it to 108.5; its cards are 97 high with 6 of padding, so it is 109 as the others.
- The gaps of 7.5 and 9.5 are 8 and 9 on whole pixels; the sum stays his.
- The keys: 52 of his keys do not fit beside the wheels, which are kept; today's 35 keys stay.
- Hide pinned keeps its state as today's Pinned button does with the lid open, on this computer; a new install starts with the bar shown.
- The free places 5 to 8 no longer move Glide A, Brightness, Space and Volume, in the panel, on a controller or from the DAW's lanes 5 to 8: those four have their own knobs in the Always box and the faders.

## Left for 0.17.0's paperwork

- The panel's guide (docs/interface-v3.md): the × on a Pinned place, a card's Copy to layer B, the Loop and Trigger switches, the names Envelope and Layer env, the voices and CPU line.
- The README's pictures: the 0.16.1 corners, wells, voices line and names.
- The kit's panel.html: the lanes' 10 corners, the fitted wells, the voices line, the Pinned place's ×, the Loop and Trigger switches, the names.
- GEMINI.md's history: 0.16.1.
