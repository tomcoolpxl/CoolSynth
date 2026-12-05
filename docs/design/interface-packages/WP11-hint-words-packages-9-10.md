# WP11, the hint words for packages 9 and 10: draft

Approved (D429): built with the first candidate of each pair; a single line is corrected when it reads wrong in the app. This is the builders' word list for the new parts of packages 9 and 10. The lead's calls on "Not words: to decide first" are in D429, and where hints show while the browser is open in D430 (in the browser's foot).

81 lines, new or changed.
16 of them have two candidates; the first is the one I would take.
The widest: `Arp · layer B · Ratchet Chance: 100 % · drag · Shift: fine · double-click: reset · right-click: MIDI learn · idle: arp off`, 595.5 px of the hint line's 1128.

Drafted for the user to approve in one go; nothing here is built. The approved list is `WP11-hint-words.md`: its grammar (D393), its terms (D400, D401) and its additions (D403) hold here unchanged.
Words printed on the approved drawings stay as printed, and the hint of a printed thing starts with its place, then the printed words.
Every line fits; none had to be shortened.

## How it was measured

The hint line is 1128 wide (`KeysRow.cpp` 154: 1263 less the fold's 110, 17 and 8) in Archivo Medium at an em of 12 px (`type::hint()`, `Parts.h` 38).
Each line was shaped with HarfBuzz (Pillow's raqm) from `resources/fonts/Archivo-Medium.ttf`, as `kit::shapedWidth` shapes it.
The number after each line is its width with the widest real value in each place, not the example's.
- Source: Global LFO 2 (71 px), of the 19 chips and the bank's 152 macro names.
- Setting with its place: `B · G3 808 Snare & Clap · Snappy Decay` (218 px), of 2048 the Matrix can target.
- Slot: `Master · F3 Compressor` (130 px). Setting alone: Release Damp (79 px).
- Sound: Minimoog Trilogy Lead (122 px), of the bank's 139. Sample: `Renaissance Organ, Full` (133 px), of the catalogue's 76.
- Arp setting: `Ratchet Chance: 100 %` (128 px). Chord: Dominant 7. Filter row: Mallets and Bells.
A player's own sound, file and macro names have no length limit; the room left for one is given where it matters, and a longer line ends in "…" as the list's rule says.
The tightest: 763 px for a name in the D390 notice, six times the widest factory name.

## Drag to modulate (package 9)

Kept as approved, re-measured.
- `Global LFO 1 · click: edit · drag onto a knob: modulate`, 287 px
- `Rel Velocity · not used · drag onto a knob: modulate`, 283 px
- The knob's box: `Close · click`, `Reset Cutoff · click`, `Warmth → Cutoff: -35 % · drag · Shift: fine · double-click: 0`, `Remove modulation · click`, and its two sentences.
- A full layer, on the drop and while over its knobs: `Layer A: all 24 mod slots in use.`, `Layer A: all effect mod slots in use.`

A macro's name, and its grip (the grip gives the name's line).
- `Warmth · drag onto a knob: modulate`, 218 px
- A Free macro's name: `Free · drag onto a knob: modulate`, 181 px
  - Or: `Macro 6: not assigned · drag onto a knob: modulate`, 275 px, the approved Free knob's words. The first starts with the printed word.

While dragging, the line under the pointer.
- Over nothing: `LFO 1 · drop onto a highlighted knob: modulate`, 290 px
  - Or: `LFO 1 · drop onto a lit knob: modulate`, 239 px. The first is the manuals' word (FabFilter: "the highlighted target").
- Over a knob or bar that takes it: `LFO 1 → A · P2 Ladder · Cutoff · drop: modulate`, 397 px
  - Or: `LFO 1 → A · P2 Ladder · Cutoff · drop: add +25 %`, 404 px. The first repeats the chip's own verb.
- Over a knob the source already moves: `LFO 1 → A · P2 Ladder · Cutoff: +25 % · drop: modulation`, 455 px (it opens the box, as the knob name's `click: modulation` does)
- Over a knob or bar that cannot take it, and the notice on a drop there: `Env 1 can't modulate A · I1 Delay · Time.`, 375 px (the Matrix's approved notice)
- Over a knob nothing can modulate (Always, Balance, Detune, Spread, the macros): `LFO 1 can't modulate Brightness.`, 231 px

After a drop.
- On nothing, a notice: `No modulation added.`, 119 px
- On a knob that took it, a notice: `Modulation added: LFO 1 → A · P2 Ladder · Cutoff: +25 %`, 451 px

A ring.
- `LFO 1 → A · P2 Ladder · Cutoff: +25 % · drag · Shift: fine · double-click: 0`, 535 px, also while it is dragged
  - Or: `LFO 1 → Cutoff: +25 % · drag · Shift: fine · double-click: 0`, 397 px, the box's bar's form. The first names the place, as the Matrix's amount does, since no box is open.
- A fixed connection's ring, not dragged: `Env 2 → A · P1 Ladder · Cutoff: fixed`, 206 px

The count.
- `+2 · mod: Thickness +15 %, Velocity +10 % · click: modulation`, 398 px with "+22"
  - A longer list is shortened by the hint line's own `mod:` rule to "… and 3 more".

The knob's box, its other parts.
- The head: `Cutoff · A · P2 Ladder`, 219 px; after a drop on the Amp's Level `Level · A · Amp`
- The value: `Cutoff: 632 Hz`, 147 px
- A row's dot and source: `Warmth → Cutoff: -35 %`, 215 px
- A fixed row: `Env 2 → Cutoff: fixed`, 200 px
- `Show in the Matrix · click`, 133 px, replacing the approved `Show in Matrix · click`: the drawing prints "Show in the matrix ›" (D403: printed and hint the same).

## The top bar

- The sound's name: `Sound: Supersaw (edited) · click: browser`, 427 px with two sounds, `Sound: Reese + Glass Bell (edited) · click: browser`; room for one name 823 px
  - Or: `… · click: browse`, 423 px. The first names what opens, as `CPU load: 12 % · click: Preferences` does.
- The Arp cap, and the Arp box's switch: `Arp: off · click: on`, 139 px with `Arp · layer B`
- `Arp: on · click: off`, 139 px; on a layer's own arp `Arp · layer A: on · click: off`
- Revert (D430, the lead's call in D442): `Revert: back to Supersaw as loaded · click`, 294 px with the widest name, 429 with two, `Revert: back to Reese + Glass Bell as loaded · click`

## The glass

- A block: `A · G1 Sample · click: edit`, 190 px; the whole name also where the block prints `Smp` or its tag alone
  - The Amp `A · Amp · click: edit`, a master effect `Master · F2 Reverb · click: edit`
- A layer's letter: `Layer A: Reese`, 169 px
  - Or: `Layer A`, 41 px. The first says which sound plays there when two do.
- `Layer B: empty`, 81 px
- Out: `Out: -6.0 dB peak`, 102 px, the louder side, following the meter as the CPU reading follows its own
  - Or: `Out: output peak meter`, 124 px, a line that stands still.

## A card's lamp

- `A · G1 VA: on · click: off`, 204 px
  - Or, for a filter, shaper or effect: `A · P2 Ladder: on · click: bypass`, 230 px. The first is one word for one lamp, as the host's "A G1 On" and Live's device on/off.
- `A · G1 VA: off · click: on`, 204 px
  - Or: `A · P2 Ladder: bypassed · click: on`, 243 px.

## The Arp and Chord box

The place before a setting is the head as printed: `Arp`, `Arp · layer A` on a layer's own arp, `Chord`; the settings by their whole names (D395).
- A knob: `Arp · Rate: 1/16 · drag · Shift: fine · double-click: reset`, 596 px with `Arp · layer B · Ratchet Chance: 100 %`, MIDI learn and `idle: arp off`
  - Or: `A · Arp · Rate: 1/16 …`, 567 px, the card's order. The first starts with the printed head.
- Pulses, Steps, Rotation: `Arp · Pulses: 4 · drag · Shift: fine · double-click: reset · idle: rhythm straight`, 572 px
- `Arp · Latch: off · click: on`, 178 px
- `Arp · Latch: on · click: off`, 178 px
- `Arp · New Patterns: off · click: on`, 221 px
- "10 more": `Arp · click: show all 10 more`, 196 px
  - Or: `Arp · 10 more · click: show`, 187 px. The first is the card's approved form, one rule for every "N more".
- "Less": `Arp · click: show less`, 159 px
- The plate: `Arp · sets both layers`, 113 px
- The plate on a layer's own arp: `Arp · layer A`, 65 px
- Chord: `Chord: Minor 7 · drag · Shift: fine · double-click: reset`, 473 px with `Chord · layer B: Dominant 7` and MIDI learn; the place is left out where it is the setting's own name
- `Chord · Strum: 0 ms · drag · Shift: fine · double-click: reset`, 497 px
- Learn: `Chord · Learn: off · click: on`, 193 px
- Learn listening: `Chord · Learn: play a chord · click: cancel`, 267 px

## The browser

- `Sounds · click`, 76 px
- `My sounds · click`, 93 px
- `Samples · click`, 81 px
- `Search by name · Ctrl+F`, 130 px
- `Search samples · Ctrl+F`, 130 px
- `Into layer A · click`, 94 px, as built in the list
- `Into layer B · click`, 94 px
- `Close · click · Esc`, 95 px; also the Save sound box's ×
  - Or: `Close · click`, 65 px, the knob's box's. The first names the key, as the search names Ctrl+F.
- A filter row: `Main Stage · click: filter`, 155 px with Mallets and Bells
  - Or: `Room: Main Stage · click`, 141 px. The first starts with the printed row.
- An "All" row: `All rooms · click: clear filter`, 151 px; also `All kinds`, `Anything`, `All families`
- A sound's row: `Supersaw · click: load · double-click: load and close · right-click: menu`, 444 px; room for the name 806 px
- A sample's row: `Vibraphone, Soft · click: choose · double-click: choose and close`, 389 px
- Play: `Preview: Supersaw · click: play`, 234 px
- Stop: `Preview: Supersaw · click: stop`, 235 px; the foot's button the same
- A sample's play: `Preview: Vibraphone, Soft · click: play`, 245 px
- A star: `Supersaw · Rating: 3 stars · click: 4 stars`, 285 px; the foot's stars the same
  - Or: `Rating: 3 stars · click: 4 stars`, 154 px. The first gives the row's place, as a card's knob does.
- The star a sound has: `Supersaw · Rating: 3 stars · click: clear`, 276 px
- No rating: `Supersaw · Rating: none · click: 1 star`, 270 px
- The foot's sound: `Sound: Supersaw (edited)`, 209 px, as the top bar's
- The foot's sample: `A · G1 Sample · Sample: Steinway Grand, Grand`, 267 px, as a card's approved list setting
- The foot's Undo from a card: `Undo: back to Steinway Grand, Grand · click`, 244 px, the form of `Undo: back to Supersaw (edited) · click`
- `For A · G1 Sample: Steinway Grand, Grand`, 237 px
- My sounds empty: `Show folder · click`, 98 px
- The closed lid's list, a sound's row, replacing the approved `Supersaw · click: load`: `Supersaw · click: load · right-click: menu`, 285 px

The row menu, if menus put lines on the hint line (see the last section).
- `Load into layer A · click`, 123 px
- `Load into layer B · click`, 123 px
- Dim: `Load into layer A · idle: uses both layers`, 212 px
- `Rename · click`, 79 px
- `Delete · click`, 69 px
- `Show in folder · click`, 110 px
- `Back · click`, 61 px, as approved for the list

## The small boxes and Save sound

- Rename's well and Save sound's: `Sound name: Big Room Stab`, 197 px
- `Rename · click · Enter`, 117 px
- `Cancel · click · Esc`, 101 px
- "Name already in use": `Name already in use: Reese Wide`, 238 px
- The Replace step's cap: `Replace: old "Reese Wide" to Recycle Bin · click · Enter`, 354 px
- The Delete box's cap: `Delete: move to Recycle Bin · click · Enter`, 223 px
  - On the Mac: `Delete: move to Trash · click · Enter`, 189 px
- `Save · click · Enter`, 99 px
- Kind: `Kind: Bass · click: change`, 199 px with Arp & Sequence
  - Or: `Kind: Bass · click: choose`, 199 px. Both are in the approved list; the first is what Curve and Scaled by say, a menu on a value.
- `Kind: No kind · click: change`, 153 px

## Notices

- Delete could not move the file: `Could not move "Glass Choir Layered" to the Recycle Bin.`, 322 px, after the approved `Could not save "<name>" to <folder>.`
  - On the Mac: `Could not move "Glass Choir Layered" to the Trash.`, 288 px
- Layer B keeps its own macros (D390): `Glass Bell's macros stay at default: Reese uses macros 5 to 8.`, 487 px
  - Or: `Layer B: Glass Bell's macros at default, 5 to 8 stay Reese's.`, 471 px. The first names the sounds first, as `Supersaw uses both layers: A and B replaced.` does.

## Not words: to decide first

- The browser covers the hint line: it floats 16 in from the window's edges, over the hint line at 520 to 546 of the closed window's 614. Every browser line above waits for where they show: the hint line kept above the dimming, a line in the browser's own foot, or none.
- Menus put nothing on the hint line today (`Menu.cpp` sets no help text): the row menu's lines apply only if menus get them.
- The "+2": whether it takes the name's click and opens the box; the line assumes it does.
- Esc during a drag: whether it cancels; the lines name no key for it.
- The Arp box's knobs: whether they have the right-click MIDI learn; measured with it.
- The Chord plate on a layer's own arp: no drawing changes its head; the lines assume `Chord · layer A`, as the Arp's.
- Out with a value: the line has to follow the meter while the mouse rests on it.
- A right-click on a room's or kind's row in the closed lid's list: back one level as today, or nothing, now that sound rows open a menu.
- Ctrl+F while the browser is open: whether it reaches the browser's search.
- The row lines for a pick on Sounds from a Sample card, and on Samples from the sound's name: answered in D442, a row keeps its own tab's line in either browser (a sound's row above, a sample's row above).
- Save sound over a name in use: the approved `"<name>" already exists. Replace?` against Rename's `Replace "<name>"?` (D427), and whether Save's Replace also moves the old sound to the Recycle Bin.
- The Free macro: its knob's approved line reads `Macro 6: not assigned` while the knob prints "Free" (D403's rule); its name's line follows the user's pick above.

## Looked up

- FabFilter Twin 3's help: press a source's drag button, "drop the icon on the highlighted target" (fabfilter.com/help/twin/using/modulationslots).
- Steinberg HALion: a valid destination shows "a green overlay" while a source is dragged on it (steinberg.help, HALion 7, creating modulations using drag and drop).
- Ableton Live 12 manual: the browser's Preview toggle; "double-clicking or pressing Enter" loads; "Show in Explorer (Win)/Finder (Mac)" (ableton.com/en/live-manual/12/working-with-the-browser).
- Ableton Live 12 manual: a device's Activator switches it on and off, the audio passing through (ableton.com/live-manual/12/working-with-instruments-and-effects).
- Surge XT manual: an effect is disabled or enabled, an oscillator muted in the mixer (surge-synthesizer.github.io/manual-xt).
- Windows' own prompt: "Are you sure you want to move this file to the Recycle Bin?" (technipages.com, on disabling that dialog).
- Vital, Serum 2 and Pigments: no manual text for their drag hint, rating or bypass words was found in free sources.
