# WP30: the redesign's second release, the lid closed

The build drawing of 0.10.1 (D496 part 3, D500): the new panel with the lid closed.
- The top bar and the strip shared with the open lid, as WP29 draws them.
- Three lanes under them, always open: Sounds, a dark display of five rows in one column; the Arp, its pattern drawn; the Chord, its chord drawn on a small keyboard.
- The eight knobs in view, still macros, in eight fixed places of 152, knob N where the MiniLab's knob N is, so 0.10.3 only adds the pins' tags.
- The zone lines A and B under the keys while Split is on, and Preferences' WINDOW SIZE row.
- No level bars on the chips (0.10.2).

The drawing: `docs/design/mockups/coolsynth-redesign-r2.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r2.html`.
- `?look=fresh` or `?look=ice`: the typical sound at true size.
- `?state=<name>`: one state; `?state=all` every state; `?state=cases` the whole panels only, `?state=sheet` the parts only.
- The whole panels: arp-on, arp-94, random, worst, missing, search-none, top-level, macros-hidden.
- The parts: free-ctrl, free-none, idle, learn, wheel, row-menu, random-walk, chord-keys, notice, prefs-size, split; and measures, palettes.
- `?fork=1` and `?fork=2`: one fork's options only.
- `window.__test()` returns `{ ok, fails }`: text over text, text cut off (an ellipsis on purpose is allowed), text below the panel's foot, text under 4.5 to 1 against what is painted under it, signs under 3 to 1. It reports ok on the whole page and on every view above.
- `window.__measures()` returns the lanes' places for both arrangements.

The pictures, 1300 wide, at true size, in `docs/design/mockups/`:
- `coolsynth-redesign-r2-fresh.png` and `coolsynth-redesign-r2-ice.png`: the typical sound.
- `coolsynth-redesign-r2-states-fresh.png` and `coolsynth-redesign-r2-states-ice.png`: every case and state.
- `coolsynth-redesign-r2-fork1.png` and `coolsynth-redesign-r2-fork2.png`: the two forks.

Drawn by hand from today's code, WP29's drawing and its measures; nothing is copied from the design project, whose text was read as data.

## The panel in short

1280 by 539 at 100 % (today 614); 467 with the Macros strip hidden; 471 with the keys hidden.
- Top bar 47 and the strip 112, as WP29 (y 0 to 164).
- The lanes at y 172, 192 high: Sounds from x 16, 403 wide; the Arp from x 427, 652 wide; the Chord from x 1087, 177 wide, under the two buttons.
- The Macros button and "Open the lid ▾" at y 172, where they sit with the lid open (WP29's tab row), so the lid's button never moves.
- The Macros strip 372 to 436, WP29's strip unchanged; the hint line 444 to 470; the keys 470 to 539.

Where it leaves the first drawing (WP28 Part 3 B, the design project's closed lid), and why:
- The lanes come directly under the strip, and the eight knobs sit above the keys (fork 1): the lid's button keeps one place in both faces, as today and as the reference products keep their one view toggle; the MiniLab's knobs sit above its keys too.
- All fourteen Arp settings are in view, two rows of seven, beside a 244 by 141 pattern screen (fork 2): the lane is 192 high anyway, because the list's five rows need it.
- 539 high, not about 560: the lanes share one height and nothing is stacked twice.
- The Chord lane is a column under the two buttons, 177 wide; the first drawing's 72 by 66 keyboard (WP24) grows to the card's width, 131 by 38.
- The pattern screen is 141 high, not WP24's 66; bars are 6 high, 4 when the notes span more than two octaves (WP25's 5 and 3 were for 66).
- Values and words in WP29's sentence case and fonts; the Arp and Chord in the LFOs' colour.

## The inventory

Every part of today's panel with the lid closed (`docs/interface-v3.md`, `src/plugin/panel/` with `ArpBox`, `SoundList`, `PlayStrip`, `IdleRules.cpp`), with its fate and what says so.
Kept means as today in the new palette; redrawn means the same control drawn anew; moved means elsewhere on the panel; replaced means another part does its job; gone means nothing takes its place.
The top bar and the strip are WP29's parts and keep the fates WP29 gives them; they are listed here in one line each.

The window
- 614 high, 546 with the keys hidden: redrawn, 539 and 471 (D496 part 3, WP28 Part 3 B).
- The corner resizing and keeping the shape, half size at the smallest: kept.
- The app always opening with the lid closed (D375): kept.
- The app's window moving up when the lid would push it off the screen: kept.
- The lid and the window's size saved with a DAW's project: kept.
- The lid opened on a small screen fitted to it, and the chosen size given back when the lid closes (WP22): kept, see "The window on a 1080 screen".

The top bar and the strip (WP29)
- The top bar, every item in today's order: kept as WP29 redraws it; the Arp switch's dot is filled while the arp is on.
- The sound's name well opening the browser: kept; a long name is cut with an ellipsis and " (edited)" stays whole after it, as today.
- The room line: kept, the room spelled as the bank spells it ("Main Stage"; WP29's drawing wrote "Main stage").
- The glass: replaced by the chain and the scope (WP29, D496 part 4).
- The OUT meter: moved to the Volume fader (WP29).
- Glide, Brightness and Space: kept (WP29's plate 2).
- Layer A, Layer B, Effects and Volume as knobs: replaced by WP29's four faders.

The macros row
- Eight knobs under the glass: moved, to WP29's Macros strip above the hint line (fork 1 A), y 372 to 436.
- A macro's name, Free drawn faint, Rename up to 12 characters, the six drag dots, its colour: kept, in the strip.
- "→ Glide", "→ Brightness", "→ Space", "→ Volume" on a Free 5 to 8 with a controller set up (D467): kept, as the strip's tag.
- The controller's badges 1 to 8 on the knobs, F1 to F4 on the faders: kept.
- Pointing at a macro: the hint line names what it moves: kept.
- The row always in view: redrawn; in view unless hidden by the Macros button, remembered apart from the open lid's (new, see the settled details).

The lid's button
- "Open the lid ▾" at the right of the Always knobs: moved, to x 1169, y 172, 95 wide, its place with the lid open (fork 1 A).

The sound list
- The search field, "Search sounds", Ctrl+F: kept, a well in the lane's head; while searched, the words and a ×.
- By room and By kind: redrawn as WP29's caps, the chosen one filled in ink.
- The top level's rows (Undo: back to …, Clear layer A or B, Show by kind or by room, then the rooms or kinds): kept.
- ‹ Back inside a room: kept.
- A sound's boxes of what makes it (VA, FM, WT, Smp and so on) and A+B: redrawn as outlined pills at the row's right, 6 apart.
- A search's room beside each sound: redrawn, the room's pill first.
- A, B or AB on a loaded sound's row: kept, at the row's left; the row lit, a 2 px bar at its left edge.
- The lens on the other rows: gone; the lit row and its letters say which sound plays, the rows say nothing more with a sign each (Komplete Kontrol's and Keyscape's lists have none).
- A not installed instrument's row greyed: redrawn, greyed and with a "Not installed" pill, so it does not rest on grey alone.
- A search with no hit showing only "‹ Back": redrawn, "‹ Back" and the words "No sounds found" (the screen reader already says them).
- Five rows in view: kept.
- Click, double-click and a click on the loaded sound: kept.
- Up, Down, Page Up, Page Down, Home, End, Enter, Backspace after a click on the list: kept.
- The wheel only scrolling, the lit row staying on the sound playing (D489): kept, with a 3 px scroll mark at the display's right while there are more than five rows (new).
- The row's menu: Load into layer A, Load into layer B, Rename…, Delete…, Show in folder, Back: kept.
- A right click elsewhere going back one level, Escape going back one level: kept.
- The Rename, Delete and Replace boxes: kept, in the new palette.
- The MiniLab's main knob through the list, its screen with " *" on the sound playing: kept.

The Arp and Chord box
- One box beside the list: replaced by two lanes, Arp and Chord, always open (WP28 Part 3 B).
- ON/OFF: redrawn as a switch cap with a dot, "On" filled in ink, "Off" with a hollow ring.
- LATCH: redrawn, the same cap; Latch with a key kept down adding steps: kept.
- NEW PATTERNS, shown only while unfolded: moved into the Arp card's head, always in view (fork 2 A).
- SETS BOTH LAYERS: kept, at the head's right in sentence case, "Sets both layers".
- ARP · LAYER A while the layer's own arp is on: redrawn, "Layer A's own arp" at the head's right and the lane's label "Arp · Layer A".
- Rate, Pattern, Octaves, Gate, Swing: kept, row 1.
- 10 MORE and LESS: gone (fork 2 A).
- Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation: moved into view; Ratchet and Ratch Prob end row 1, so the ratchet's pair sits together; Chance to Rotation make row 2.
- The idle Arp knobs and their reasons (IdleRules): kept; every Arp knob idle while the arp is off, Ratch Prob while Ratchet is Off, Accent while Acc Every is Off, Pulses, Steps and Rotation while Rhythm is Straight, Rhythm and Rotation while Pulses fill Steps, the sound's arp while both layers play their own.
- Chord and Strum: kept; Strum idle while Chord is Off.
- LEARN: redrawn as a switch cap; while it waits, filled.
- The knobs' menu (Reset, Enter value, MIDI learn, Lock, Host): kept.
- Values longer than 8 characters under a knob: redrawn short (Played, Rnd walk, Euclid, Dom 7); the hint line and the menu give the full name.
- Strum's value: kept to one decimal under 100 ms, whole ms from 100 ("-200 ms"), so it keeps to 8 characters.

The hint line and the keys
- The hint line, its resting words, its notices, "Loading <instrument>…": kept.
- Keys, Octave ‹ C4 ›, Velocity, Hold, Hide the keys: kept.
- Five octaves from C2, held keys in the sources' colour: kept (WP29).
- Pitch and Mod: kept.
- The computer keys' letters: kept; on a held key in the keys' black, 7.35 against the held orange (the grey letter was 4.30).
- The range line of the keyboard's size: kept.
- The first start's words: kept, in the chain's empty B row (WP29).

Notices and faults
- MISSING on a block: moved to the chain chip, "! Missing" on its second line (WP29); the path on the hint line.
- NO AUDIO in the CPU's place: kept, with "!".
- A project's sound whose file is gone, "(file missing)": kept.

The rest
- The browser, Save sound, the controller setup, Preferences: kept, in the new palette.
- F6's regions: redrawn, in the new order: the top bar, the strip, Sounds, Arp, Chord, Macros, the keys.
- Screen-reader names: kept; the new parts get theirs (see the builder's list).
- The lid closed's knobs on a controller: 1 to 8 hold the macros, a Free 5 to 8 hands on (D467): kept.

New parts, each named by a decision
- The Arp's pattern screen (WP24 pick 4 A, WP25 part 4 A and part 5 A).
- The Chord's keyboard (WP24 pick 4 A, WP25's settled screen).
- The zone lines A and B (D500).
- The WINDOW SIZE row in Preferences (D483, WP22 pick 1 A).
- The list's scroll mark, its "No sounds found" and "Not installed" (this package, settled details).
- The Macros button with the lid closed (this package, fork 1).

The count: 67 parts of today's closed panel.
- Kept: 43.
- Redrawn: 13.
- Moved: 6 (the macros row, the lid's button, New patterns, the nine further Arp knobs, the OUT meter, MISSING).
- Replaced: 3 (the glass, the four volume knobs, the Arp and Chord box).
- Gone: 2 (10 MORE and LESS, the lens on the other rows).
- Not placed: none. Every Arp setting has a knob in view (14), every switch a cap (On, Latch, New patterns, Learn).

## The measures

The width: 1280; 16 at each side, 8 between lanes, as WP29.

The heights, top to bottom, at 100 %:
- Top bar 0 to 47; the strip 52 to 164 (WP29).
- The lanes 172 to 364, 192 high; the Chord lane 206 to 364, 158 high.
- The Macros button (x 1087, 74 wide) and "Open the lid ▾" (x 1169, 95 wide) at y 172, 26 high: the very places of the open lid's tab row.
- The Macros strip 372 to 436, 64 high, eight places of 152 (WP29).
- The hint line 444 to 470; the keys 470 to 539 (keys 56 high, 7 of foot under them).

The totals:
- 539; 467 with the Macros strip hidden; 471 with the keys hidden; 399 with both.
- At 75 %: 404. At the corner's smallest, 0.5: 270.
- On a 1080-high screen at 100 % Windows scaling (31 title bar, 48 taskbar, 1001 for the window): fits to 185 %, so 75, 100, 125 and 150 fit and 200 does not.
- On a 1080-high screen at 125 % Windows scaling (1080 / 1.25 = 864 logical, 785 for the window): fits to 145 %, so 75, 100 and 125 fit, 150 and 200 do not.

A lane: radius 8, 4 of padding, an upright label strip 16 wide, 4 to the card; the card 184 high, radius 6 (WP29's lane).

The Sounds lane (x 16, 403 wide; the card from x 40, 375 wide):
- The head: the search well from the card's left, 26 high at y 4; By room (62) and By kind (58) at the right, 8 apart; the chosen one in ink.
- The display: at y 36 in the card, 152 high, padding 6; rows 28 high, five in view; the row's letters at x 8, its name at x 30; pills 15 high, outlined, right-aligned 6 apart; the lit row filled with 16 % of the well's ink and a 2 px bar at its left.
- The scroll mark: 3 wide at the display's right, as long as the part in view.

The Arp lane (x 427, 652 wide; the card from x 451, 624 wide):
- The head: On or Off (48), Latch (60), New patterns (95), 20 high at y 3, 6 apart; "Sets both layers" or "Layer A's own arp" at the right.
- The pattern screen 244 by 141 at (9, 35): WP29's screen place.
- The knobs from x 281 at WP29's 52 pitch, seven a row; knob lines y 58 and 130, names 80 and 152, values 92 and 164: row 1's lines are WP29's card lines, so the Arp's first row lines up with the open lid's cards.

The pattern screen:
- 16 steps of 14.5 from x 6; beat lines every four steps; bars 6 high, 4 when the notes span more than 24 semitones; 18 free at the top for the mark, 14 at the foot.
- The step playing in amber (#ffb35c on the well) with a small triangle above it in the well's ink.
- More than 16 steps: pages of 16 that follow the step playing, the page mark ("2/6") in 9 px at the top right, 5 inside; at rest the first page; no mark at 16 or fewer.
- Gate as the bar's length; Swing shifts the even steps; Ratchet splits the step, drawn at 55 % under 100 % chance; an accented step 2 px taller; a Euclidean rest left empty.
- Random: every step a rectangle from the lowest to the highest note it can play. Random Walk: a fan opening one note a step from the lowest, then the whole range (WP25 part 5 A).
- Nothing held: C E G drawn pale, the words "No notes held: C E G shown" at the foot. The arp off: the dark screen with its beat lines and "Arp off".

The Chord lane (x 1087, y 206, 177 wide; the card from x 1111, 149 wide, 150 high):
- The head: Learn (61) at the right, 20 high at y 3; "Layer A" at the left while the layer's own chord shows.
- The keyboard at (9, 32), 131 by 38: white keys from C, at least 11 and at most 22; the chord on C lit in the LFOs' colour, the root marked with a dot in the well's colour; Off lights none.
- Chord and Strum 52 apart about the card's middle, knob line y 96, names 118, values 130.

The zone lines (Split on):
- 2 px in the keys' 7 px foot, A from the keys' left to the split, B from the split to the right; the split at C4's left (x 105 + 14 × 1158 / 35 = 568.2 in the keys); the letters A and B in 8 px at the lines' left ends.

Neighbours share lines:
- The three lanes share one top (172) and one foot (364); the Chord lane's foot is theirs.
- The two buttons share the open lid's tab row line (172 to 198).
- The Arp's first knob line is WP29's card knob line (card y 58).
- `?state=measures` marks every edge, x 16, 40, 419, 427, 732, 1087, 1169, 1264 and the y lines above.

## The palettes

WP29's two palettes, by name, unchanged; two entries added in each:
- amberOnWell, #ffb35c in both looks: the step playing on a dark screen (on Ice it is WP29's own CPU warning colour on the dark top bar).
- keyOffWell, Fresh #60646a, Ice #686d73: an unlit key on the Chord's dark keyboard.
- The Sounds, Arp and Chord lanes use laneAmp, the neutral lane; the Arp and Chord's arcs, steps, lit keys and Fresh labels use lfo; Ice's labels are filled in lfo with ink #0d1114, as WP29's lanes.

The contrast, measured on the drawing (WCAG 2, as `contrastRatio` in `Skin.cpp`):
- Every text on the page passes 4.5 to 1 against what lies under its middle; `__test` checks each.
- Fresh: the list's ink on the well 15.29, its dim ink 7.73; on the lit row 10.30 and 5.21; the Arp label in lfo on the lane 8.24; dim ink on the lane 6.23; a switch's ink on the ink fill 14.92.
- Ice: the list's ink on the well 13.89, its dim ink 7.78; on the lit row 8.98 and 5.03; the label's ink on lfo 11.53; dim ink on the lane 5.32; a switch on 13.71.
- Signs, 3 to 1: a step on the well 10.23 (Fresh) and 10.57 (Ice); the step playing 10.76 and 9.82; a lit key against an unlit one 3.19 and 3.17; an unlit key against the well 3.20 and 3.33; the root dot on a lit key 10.23 and 10.57; the Arp's arcs on their track 5.68 and 7.41; a switch's ring off 6.62 and 6.82; the zone lines 14.92 and 15.36.
- The macro arcs keep WP29's numbers.

No state rests on colour alone:
- The step playing: amber and the triangle above it.
- On and off: filled cap with a dot, against a hollow ring.
- The lit row: fill, the bar and the A, B or AB letters.
- Not installed: grey and the word.
- Idle: the knob at 40 %; learn: the ring and the word Learn.
- Split: the lines and their letters.

## Settled details, with the reasons

- The top bar and the strip are WP29's, unchanged; the lid closed and open share them, so there is one to build.
- The lanes are always open; nothing in them folds.
- The browser stays on the sound's name well, as today; no second button in the list. The brief's "the browser's button as today" is that well.
- Room names are names, spelled as the bank spells them ("Main Stage", "Studio 1982"); WP29's "Main stage" is corrected in 0.10.1.
- The not installed row keeps its grey and gets a "Not installed" pill.
- An empty search shows "No sounds found" under ‹ Back.
- The scroll mark is new: the wheel only scrolls now (D489), and five rows hide the rest; the mark says there is more and where you are.
- Switches are caps with a dot: on is filled in ink with a filled dot, off is the button with a hollow ring (WP29's power dot, WP27 finding 10).
- The Arp and the Chord take the LFOs' colour in neutral lanes, the first drawing's Ice blue.
- New patterns is always in view, in the head, as a switch (D222's meaning: random choices go on instead of repeating).
- A value longer than 8 characters under a knob gets a short form; the hint line keeps the full name.
- The pattern screen needs the arp's position from the engine (see the builder's list, bundle 3): a small read-only block at the end of the live record, no sound change, no saved format. 0.10.1 is a UI release; this is its one engine touch, and without it the screen cannot follow the step playing or draw latched notes.
- The Chord's keys are drawn from the chord type on C (WP25), not from the notes played.
- The zone lines lie in the keys' 7 px foot, the letters beside the lines' ends, because under the keys there is no room in 539.
- In the closed lid the Macros strip can be hidden by its button, remembered on the computer apart from the open lid's (the open lid hides it by default, WP29; the closed lid shows it by default, because the eight knobs are the MiniLab's).
- Free knobs without a controller show no tag; with a controller, 5 to 8 show "→ Glide", "→ Brightness", "→ Space" and "→ Volume" (D467); the eight places never move, so 0.10.3's pins only add their tags.
- The 12-letter macro names fit the strip's place (worst case drawn: "Brightness 2", "Thickness XL", "Long Release").
- The longest factory name ("Minimoog Trilogy Lead") is cut in the top bar's well with an ellipsis, " (edited)" kept; in the list it fits at 403.

The window on a 1080 screen (WP22, D483):
- On first start the app opens with the lid closed (D375) at 100 %: 1280 by 539, 1600 by 674 device pixels at 125 % Windows scaling; it fits the 785 there.
- Opening the lid: 869 is more than 785, so the window is fitted to the screen, 90 % (1156 by 785); the worst open lid, 995, at 79 %.
- Closing the lid gives the chosen size, 100 %, back (WP22's rule, as today).
- The WINDOW SIZE row's line names the sizes too large for this screen ("Too large here: 150, 200. The open lid is fitted."), as Twin 3 and u-he grey theirs out; the caps still work, and a size too large is fitted.

## The forks

Two, each the user's, one at a time, the recommended first. Both were taken overnight (D497): the recommended each time, the options not taken kept below.

### Fork 1: the closed lid's order, and where the lid's button sits

Picture: `docs/design/mockups/coolsynth-redesign-r2-fork1.png` (`?fork=1`).

The question: does the lid's button stay where it is with the lid open, with the eight knobs above the keys, or do the knobs come first under the strip with the buttons in a column, as first drawn?
Today: the button sits in one place in both faces, (1115, 241) closed and (1108, 241) open, and the knobs are under the glass.

A, recommended and taken: the lanes under the strip, the Macros button and "Open the lid ▾" at their open-lid places (y 172), the Chord lane under them, the eight knobs above the keys.
- Context: the reference products keep one view toggle in one place. Pigments' view selector sits in its fixed top bar (https://www.edmprod.com/arturia-pigments-synth/, https://www.musicradar.com/news/guide-arturia-pigments-4); Serum 2's browser is one icon in one place (https://monosounds.studio/serum-2-preset-browser/); Phase Plant's Browse toggle stays in its header (https://kilohearts.com/docs/presets); Komplete Kontrol's header is fixed (https://docs.native-instruments.com/online-guides/komplete-kontrol-manual/en/komplete-kontrol-overview); Twin 3 is one window with no view tabs (https://www.fabfilter.com/help/twin/using/overview). Pigments' Play view puts its macros in the lower third with the keyboard (edmprod, above); Analog Lab's controls sit in the keyboard strip and can be hidden (its manual, seen only as a search snippet). Phase Plant puts its macros at the top (https://kilohearts.com/docs/phase_plant).
- Consequence: the lid's button never moves; the sound list is 403 wide; the knobs sit over the keys, as on the MiniLab.
- Side effects: the Chord lane is a narrow column (177); the lid's button sits over the Chord, not beside the knobs; PanelLidTests' places change from (1115, 241) to (1169, 172).

B: as first drawn, the Macros strip under the strip, the lanes below it, the buttons in a column at the right.
- Context: the design project's first drawing, WP28 Part 3 B.
- Consequence: the knobs come first under the sound's top; the lid's button 72 lower than with the lid open (y 244).
- Side effects: the sound list 300 wide (the search well short, the long names cut); the button moves when the lid opens.

### Fork 2: where the Arp's nine further settings go

Picture: `docs/design/mockups/coolsynth-redesign-r2-fork2.png` (`?fork=2`).

The question: are all fourteen Arp settings in view, or five with the other nine behind "9 more", as today?
Today: the box shows Rate, Pattern, Octaves, Gate and Swing; "10 MORE" unfolds nine knobs and New Patterns over the hint line.

A, recommended and taken: all fourteen in view, two rows of seven beside the pattern screen.
- Context: Twin 3 shows its 11 arp settings in one panel (https://www.fabfilter.com/help/twin/using/arpeggiator); Serum 2 about 15 on its module (https://www.edmprod.com/serum-2-arpeggiator/); Ableton Live's arpeggiator about 20 controls, a few behind a toggle (https://www.ableton.com/en/manual/live-midi-effect-reference/); Bitwig's note effects show theirs at once (https://bitwig.com/userguide/latest/note_fx); Komplete Kontrol about 17 in groups (https://docs.native-instruments.com/online-guides/komplete-kontrol-manual/en/using-scales-and-the-arpeggiator). Hive 2 has its arp in a window of its own (https://u-he.com/products/hive/); Phase Plant has none (https://www.kvraudio.com/forum/viewtopic.php?p=8890654).
- Consequence: every setting a knob in its place, nothing unfolds, nothing covers the knobs or the hint line; the card 624 wide.
- Side effects: the sound list 403 wide; the MCP's `arp.more` goes; PanelArpBoxTests' unfold tests go.

B: five in view, "9 more" unfolding the card over the Macros strip and the hint line, as today; New patterns only while unfolded.
- Context: today's box; the first drawing's "10 more".
- Consequence: the card 520 wide, the second row empty while folded; one card unfolded at a time (D500).
- Side effects: the sound list 507 wide; the unfolded card covers four macros and the hint line; `arp.more` stays.

## The builder's list

0.10.1, in five bundles; one build, test run and commit each, in this order, because each later bundle draws on the earlier one's places.
Every bundle adds its parts to the MCP server (screenshot, `read_screen`, `click`, `control`) and its states to the PanelSnapshot test (`tests/InterfaceModelTests.cpp:1093`), in both looks.
UI only, as D500's order says, except bundle 3's read-only live record block; no sound tests run.

Bundle 1: the frame.
- The closed lid's layout: lanes at 172, 192 high; the Macros strip above the hint line; the two buttons at the open lid's tab-row places; the heights 539, 467, 471, 399; F6's regions in the new order; the Macros strip's hide remembered apart from the open lid's.
- MCP: `lid` and `macros` stay, at their new places; new `lane.sounds`, `lane.arp`, `lane.chord`.
- Proof: PanelLidTests' heights (614 to 539, 546 to 471) and the lid button's place, the same in both faces; PanelAlignmentTests' lines for the closed lid (the lanes' top and foot, the button row, Arp row 1 on WP29's card line); ControllerTests' lid rules (knobs 1 to 8 the macros, a Free 5 to 8 handing on) unchanged; snapshot `panel-closed.png` and `-ice`.

Bundle 2: the Sounds lane.
- The head (search well, By room, By kind caps), the dark display, rows of 28, the letters and lit row with its bar, the pills, "Not installed", "No sounds found", the scroll mark; the room names spelled as the bank's.
- MCP: `search`, `list.byRoom`, `list.byKind`, `list.row.N`, `list.row.N.menu` stay; new `list.scroll` (read only: first row in view and the count); `read_screen` adds the row's pills and "Not installed".
- Proof: PanelSoundListTests and LoadingReviewTests rewritten for the new rows (keys, wheel only scrolling, the lit row on the sound playing, the menu's six rows, the empty search's words); the 303 library's row-click test (D358) still passing; snapshots typical, search, search with no hit, top level, missing.

Bundle 3: the Arp lane and its pattern screen.
- The card's head switches (On, Latch, New patterns as caps), the 14 knobs in two rows of seven, the short values, the idle rules as today; the pattern screen with pages, the step playing, Random and Random Walk as ranges, ratchet, accent, swing, rests, "No notes held", "Arp off".
- The engine touch: a read-only block at the live record's end (after today's fields; 0.10.2's WP32 blocks then go after it): per arp (the sound's, layer A's, layer B's) the walk's position, its length, the Euclidean step and the notes it walks (held or latched, up to `maxArpLatchedNotes`, 64). No sound change, no saved format; written only while the tap runs.
- MCP: `arp.on`, `arp.latch`, `arp.newPatterns`, every `arp.*` knob stay; `arp.more` goes; new `arp.screen` (read: the page, "2/6", the step playing, the pattern's length).
- Proof: PanelArpBoxTests rewritten (fourteen knobs in view, no unfold, the head's switches, the own arp's words); a headless test that the live block's position moves with a 1/16 arp at 120 BPM and wraps at the pattern's length; snapshots arp off, arp on (16 steps), 94 steps on page 2, Random, Random Walk, worst.

Bundle 4: the Chord lane and the zone lines.
- The Chord card in the column under the buttons, Learn as a cap, the keyboard from the type on C with its root dot and 11 to 22 white keys, Strum's whole-ms value from 100; the zone lines A and B in the keys' foot while Split is on.
- MCP: `chord.type`, `chord.strum`, `chord.learn` stay; new `chord.keys` (read: the lit notes) and `keys.zones` (read: the split note).
- Proof: snapshots Chord Off, Major, Minor 9, Learned, Learn waiting, Split on; a test that the split line sits at the split note's left in the keys.

Bundle 5: the WINDOW SIZE row, the words and the docs.
- Preferences' WINDOW SIZE row (75, 100, 125, 150, 200; the one in use lit; the line naming the sizes too large here); WP22's rules as today.
- MCP: new `prefs.windowSize.75` to `prefs.windowSize.200`.
- Proof: Preferences' test reading the row and its line on a simulated 1080 screen at 100 % and 125 %; PanelSnapshot `panel-prefs.png`; PanelAccessTests' names for every new part.
- The docs: `docs/interface-v3.md`'s closed-lid sections rewritten, README's closed picture, a line in the architecture doc.

Not in 0.10.1: the level bars, the newest-voice scope and the meters (0.10.2); the pins' tags in the Macros strip (0.10.3); the growing card and the drags (0.10.4).

## What I could not check

- The drawing measures text with the browser's metrics; JUCE's may differ by a pixel or two. The builder checks in bundle 3 that no Arp name or value is cut at the 52 pitch, by the snapshot test's text-fit check, and uses the drawing's short values where it is.
- The live record's block size and place are mine, not measured against the record's code (WP32 gives today's record as 6356 bytes). The builder confirms the offset in bundle 3 and tells the 0.10.2 builder, whose WP32 blocks move after it; the lead checks the two packages agree before 0.10.2 starts.
- The 94-step pattern and the Random Walk fan are drawn from WP25's rules, not from the engine's walk. The builder's bundle 3 test compares the screen's steps with the arp's notes over one cycle at 16 held notes and three octaves.
- The 1080 screen's room assumes a 31 title bar and a 48 taskbar; at 125 % Windows scaling the numbers are logical. The builder runs the app on the user's screen through the MCP's screenshot at 100 % and 125 % and reports whether the window's foot is in view, closed and open.
- The Analog Lab manual and Pigments' Play view manual were seen only as search snippets; neither carries a fork's recommendation alone. Whoever wants them confirmed: the lead opens Arturia's manual pages in the Browser pane.
- No reference product's simple view was found moving its "to the editor" button; fork 1 rests on the products that keep one toggle in one place.
- The Ice palette's lfo lane labels and lit keys on a real screen: the lead looks at bundle 4's snapshots through the MCP's screenshot.
- The worst-case search row with a long user sound name was made up ("A Very Long Name I Gave My Own Lead Sound"); the builder's bundle 2 snapshot runs a search over the factory bank and My Sounds and lists any name the row cuts.
