# WP25: the growing card and the drags, settled and seven choices

The user's picks on WP24 for 0.9.8 (D486): the Arp box draws the pattern's steps and the chord on a small keyboard (4A), the envelope is dragged on the modulator row's large picture (5A), the sample's Start and Loop marks and the filter's cutoff and resonance as one point are dragged in the grown card (6A, 6B), the Wavetable's Position is dragged up and down on the card's small screen (6C), and a click on a card's screen grows the card downward with a 274 by 142 screen (7A).
Two items were held back for a pick: a 2-second trace for the sources with no shape, and lines for the layers' zones.
This package settles every point with one sensible answer, with its reason, and draws the real forks as pick lists in `docs/design/mockups/coolsynth-etched-098-picks.html`.
Nothing built or run; the code read at `2ce52a0` (0.9.7 bundle 5), the engine at its pointer.

The page: http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-098-picks.html (the mock-up server, port 47650).
One picture per part, 1300 wide, beside the page: `coolsynth-etched-098-part1.png` to `-part7.png`.

## The sizes everything is judged against

From the panel's code, in design pixels at 100 %:
- A card: 292 by 114, its screen 68 by 70 at 9, 35, knobs of 44 at 83 + 52 i, 36.08 (`Rack.cpp`).
- Unfolded ("N more"): a line at 113, the further knobs four a row from 122, 76 apart, the card 122 + 76 rows + 1 high, its shadow 12 more (`Unfolded::setUp`).
- Grown (WP24 7A): the line at 113, the large screen 274 by 142 at 9, 122, the card 273 high.
- The window (`ViewState.h`): lid open 1082.34; folded keys 68, effects row 90, modulator row 86, a compact row 60. The Sources' cards stand at 370.34, so the window's foot is 712 under them with every row open and 408 in the smallest layout that keeps the Sources whole.
- The modulator row's picture: 340 by 92, the chip's 40-high box stretched 2.3 times; an envelope from 13.8 to 82.8, x 4 to 336; today's level line from 23 to 317 (`Sources.cpp`).
- The Arp plate's pattern screen (WP24 4A): 244 by 66 at 295, 43; the Chord plate's keyboard 72 by 66 at 127, 43.
- The keys row (`KeysRow.cpp`): 69 high; the keys' ground from 105 to 1263, 56 high, its top 3 carrying your keyboard's line (D431); the keys 3 to 53 inside it, C2 to B6 in 35 white keys of 32.97; under the ground a margin of 12, then the frame's edge 1.
- A click and a drag (`Drag.h` PressDrag): a press that moves 5 is a drag; Windows' own drag box is 4 px either way (learn.microsoft.com, SM_CXDRAG).
- The knobs' law (`Knob.cpp`): 180 px the whole travel, 800 with Shift; a double-click resets, a Ctrl-click types; a gesture begins at the first move, so a click alone leaves no undo step.
- The window can be dragged down to 50 %; the WINDOW SIZE row starts at 75 % (D483). A 20 px target is 15 at 75 % and 10 at 50 %.

## Found while measuring

- The unfolded card is never kept inside the window's foot. `Unfolded::setUp` keeps it inside the rows' right edge only; G2 Sample unfolded is 503 high and in the smallest layout passes the window's foot by 95, its last row cut off. Repair settled below, needed whatever Part 1 picks.
- Loop Start, Loop End and Loop Fade act on the five built-in samples only (Glass, Choir, Strings, Air, Harp; `SampleGenerator.h`, `SampleBank::sampleCount`). An instrument from the library or a file of yours loops on the loop recorded in it (`zone->loopStart`, the smpl chunk); the knobs do nothing there, yet the small screen marks them. WP24's own 6A example (Marimba, Loop Start 40 %) was such a case. This is Part 3.
- The arp has no four octaves and no seven-note chord: Octaves is 1 to 3, a chord adds at most 6 notes (Minor 11 is the widest; Learned keeps up to 6), and the arp keeps at most 16 notes (by pitch; As Played up to 64 presses). The worst case is Up/Down over 16 notes and 3 octaves, 94 steps before it repeats, and As Played latched, 192.
- There is no Mixer page in the new panel and no control that sets the Layer Mode, the key zones or the velocity split; they come from a sound's "parts" line or the host, and no factory sound uses Split or Velocity. This is Part 7.
- Escape does not fold an unfolded card today (`PanelEditor::closeCards`: learn, drag, menu, small box, knob box, save sound, browser, controller card, preferences).

## The pick lists

Each with its question, its options (context, consequence, side effects) and the recommended first, with its source.
The pictures are on the page, one part each.

### Part 1: a card unfolded and grown at once

The question: "17 more" unfolds a card downward with its further knobs; a click on its screen grows it downward with the large screen. What when both are asked of one card?

A, recommended: one at a time; the large screen and the further rows take turns.
- On the panel: a click on the screen of an unfolded card swaps its further rows for the large screen (the card 273 high, its head saying "17 more" again); "17 more" on a grown card swaps back. One card is unfolded or grown at a time, as one is unfolded today.
- Context: FabFilter Twin 3 opens a source to its large editor and closes the others (fabfilter.com/help/twin/using/modulation); Bitwig shows a device's expanded view or its remote controls, not both stacked (bitwig.com user guide, the device panel).
- Consequence: the grown card is always 273 high and fits every window; the further rows are one click away.
- Side effects: build small; one state of three values (folded, unfolded, grown) in place of two flags.

B: both at once, the large screen under the main four and the further rows under it.
- On the panel: the screen at 122, a line at 273, the further rows from 282: 663 high for G2 Sample.
- Consequence: everything side by side; in the smallest layout it passes the window's foot by 255 and must scroll or be lifted over the window's top.
- Side effects: build medium; a scroll inside a floating card, and a drag on the sample's handles and a scroll share the pointer and the wheel.

C: both at once, the further rows first and the large screen under them (WP24's note).
- On the panel: the further rows from 122, a line at 493, the screen from 502: 653 high.
- Consequence: the large screen lands 502 under its card's head, far from the small screen clicked; in the smallest layout it is wholly under the window's foot.
- Side effects: build medium, as B.

### Part 2: where the dragged point is drawn while an envelope's time is dragged

The question: WP24 5A draws no attack, decay or release narrower than 48 px so each point can be caught. While a time is dragged, where is its point drawn?
Drawn: Env 2 at the worst case (Attack 2.0 ms, Decay 400 ms, Sustain 60 %, Release 6.00 s), its Release dragged to 600 ms; pressed, held, let go.

A, recommended: the point stays under the pointer while held; the picture refits when let go.
- On the panel: the time moves at the knob's law (180 px the whole travel, 800 with Shift), counted from the press; the point is drawn where the pointer is, inside the picture; the other stages hold still. Let go, the picture refits once.
- Context: as a knob drag: the value follows the hand at a fixed rate and what is under the hand moves. Twin 3 and Phase Plant drag points with Shift for fine (fabfilter.com/help/twin/using/eg; kilohearts.com/docs/basic_usage); neither manual says how the time scale behaves during a drag.
- Consequence: the hand never loses the point; while held the dragged stage is not to scale (here 128 px for 600 ms beside 170 for 6 s); the hint line and the knob say the time.
- Side effects: build small, part of 5A.

B: the point drawn at its time on the scale held from the press (WP24's words).
- On the panel: the time is where the pointer is on the held scale, 28.27 px a second here; the 48 px floor still holds.
- Consequence: a dead zone: every release under 1.70 s is drawn at 48 px, so at 600 ms the point stops 31 px from the pointer; a long time beside short ones leaves a few pixels for a wide range.
- Side effects: build small.

C: the picture refits at every move.
- On the panel: as A for the value; the whole picture refits at each move.
- Consequence: the dragged end point stays at the picture's end while the pointer goes left (42 px apart at 600 ms): the point runs from the hand.
- Side effects: build small.

### Part 3: the sample's Loop marks

The question: the Loop knobs act on the five built-in samples only. What should the marks in the grown card do?

A, recommended: Start everywhere; the loop dragged on the built-in samples, and the recording's own loop drawn still on the rest.
- On the panel: Glass, Choir, Strings, Air and Harp have three handles. An instrument or a file of yours has the Start handle and its own loop as dashed lines without handles; the small screen's marks follow the same rule (a repair: today it marks the knobs' loop there).
- Context: Serum 2 and Phase Plant draw only what their sampler plays (Serum 2 "What's New" pdf, static.xferrecords.com; kilohearts.com/docs/phase_plant). A mark that moves nothing is a fault by WP23's measure.
- Consequence: what is drawn is what is heard; an instrument's loop cannot be moved, as today.
- Side effects: build small to medium, part of 6A: the panel must know whether the slot plays a built-in sample and read the recording's own loop with its outline (from the screens' read, no engine change). The three loop knobs on an instrument or a file should say so when hovered ("built-in samples only"), as Normalize says "built-in instrument".

B: make the loop knobs act on every recording.
- On the panel: three handles on every sample.
- Consequence: one rule for every recording; an instrument's loop, set at its seam when recorded, can be moved off it and click.
- Side effects: build large, on the sound track: an engine change in `SampleGenerator`, a saved-sound migration (0 % and 100 % mean "the recording's loop" for instruments today), the sound track's full runs.

C: Start alone is dragged.
- On the panel: the Start handle on every recording; the loop drawn still everywhere.
- Consequence: the loop is set on its knobs only; WP24 6A partly declined.
- Side effects: build small.

### Part 4: an arp pattern longer than the screen

The question: the pattern screen draws 16 steps across. A pattern can run to 94 steps (Up/Down, 16 notes, 3 octaves) or 192 (As Played latched). How is a long one drawn?

A, recommended: pages of 16 that follow the step playing, with a page mark ("2/6").
- On the panel: 16 steps across, 14.5 px each; while it plays the page turns with the step playing, at rest the first page; the page and the count at the top right in 9 px letters; no mark at 16 steps or fewer.
- Context: Serum 2 pages its arp by the bar with an overview bar (edmprod.com/serum-2-arpeggiator/); Hive 2's sequencer is one page of 16 (u-he.com/products/hive/).
- Consequence: Gate, Swing, Ratchet and Accent stay readable at every length; the whole of a long pattern is seen only as it plays.
- Side effects: build small, part of 4A.

B: the whole pattern shrunk into the screen.
- On the panel: 94 steps of 2.47 px, bars 1.23 wide; 192 steps would be 1.21 px.
- Consequence: the whole shape at a glance; Gate, Swing and Ratchet unreadable; under 2 px a step at 75 %.
- Side effects: build small.

C: the first 16 steps, the rest cut.
- Consequence: steps 17 to 94 never seen, nor the step playing past 16.
- Side effects: build small.

### Part 5: Random and Random Walk on the pattern screen

The question: the arp draws its next note at each step from a generator that Chance and Ratchet draw from too, so the order cannot be known before it plays. What does the screen draw for them?

A, recommended: each step drawn as the range of notes it can play.
- On the panel: Random, every step a bar from the lowest to the highest note of the sweep. Random Walk starts at the sweep's lowest note and moves one up (1/2), one down (1/4) or stays, so its range opens by one note a step from the start (a fan) and is the whole sweep after that; at rest and after a restart the fan, while it plays the whole range. The step playing in amber; timing, Gate, Swing and the Rhythm's rests as for any pattern.
- Context: Pigments draws a lane's randomness as a range with its dice (soundonsound.com/reviews/arturia-pigments); Cthulhu draws the steps it may pick from (its manual, audiofanzine.com).
- Consequence: true before it plays: what the notes can be and when they come.
- Side effects: build small, part of 4A; no engine change.

B: the notes as played, from the live record.
- On the panel: the steps already played at their notes, the rest empty; at rest an empty screen.
- Consequence: what was heard, after it was heard.
- Side effects: build small to medium; the engine puts the note played into the live record beside 4A's step (4 bytes, no sound change, no saved format).

C: the timing only, and a die.
- On the panel: ticks on the middle line with their timing, a die at the top right.
- Consequence: says "random", draws nothing of the notes.
- Side effects: build small.

### Part 6: the last 2 seconds of a source with no shape (held back in D486)

The question: Chaos, Drift, S&H, Smooth Random and the hand sources (Velocity, Rel Velocity, Key, Random, Aftertouch, Mod Wheel, Pitch Bend, Expression) draw a line at the value now on the modulator row's large picture. Draw their last 2 seconds?

A, recommended: a trace of the last 2 seconds, the newest at the right.
- On the panel: the value as a line from 2 s ago (left) to now (right), scrolling, the dot at its right end; S&H as steps; both-way sources about the dashed middle, the rest from the foot; the LFO family in teal, the hand sources in the screen's ink, as today's line; a per-voice source follows the newest voice, as now; at rest it runs flat.
- Context: Hive 2's Scope "scrolls like a heart rate monitor", up to four traces (u-he Hive 2 user guide, p. 59, the pdf on gear4music.com); Phase Plant gives each modulator a small live display (kilohearts.com/docs/modulation).
- Consequence: Chaos's and Drift's pace and range are seen; a hand gesture is seen after it is made.
- Side effects: build small: the panel keeps the shown source's last 2 seconds of values from the live record, one a frame; no engine change. It samples at the frame rate, so an S&H faster than 30 Hz or Chaos at its fastest aliases into slower steps; while the window sleeps (4 frames a second) it stalls. Only on the row, not on the chips.

B: the value now, with its range over the last 2 seconds.
- On the panel: today's line over a shaded band from the lowest to the highest value of the last 2 s.
- Context: a meter's peak hold; no synth reference found that draws a modulator so.
- Consequence: how far it wanders, not how fast.
- Side effects: build small, as A.

C: the line at the value, as today.
- Consequence: one value; movement seen only as the line moves.
- Side effects: none.

### Part 7: the layers' key zones under the keys (held back in D486)

The question: with the Layer Mode on Split, A plays its key zone and B its own (A C-1 to B3, B C4 to G9 by default); only the play strip's room line says "SPLIT". Mark the zones under the on-screen keys?
Measured first: the margin of 12 under the keys' ground is the only free room (a 9.5 px letter and a 2 px line fit); the ground's foot under the keys is 3 px (a line, no letter). There is no Mixer page and no zone control in the new panel, so no bars there. Velocity zones have no place on the keys; the room line already says "VELOCITY 64".

A, recommended: thin lines lettered A and B in the margin under the keys, while Split is on.
- On the panel: under each zone a 2 px line in the lettering's ink, its letter at its left end; nothing in Stack or Velocity.
- Context: Ableton's Instrument Rack draws key and velocity zones as bars over a keyboard ruler (ableton.com/en/manual/instrument-drum-and-effect-racks/); Kontakt and Komplete Kontrol colour key ranges (snippets only); Pigments has no key split (forum.arturia.com/t/split-keyboard-in-pigments/4451).
- Consequence: a split sound shows which keys play which layer; with no control to set it, a read-out.
- Side effects: build small; two lines and two letters from mix.keyLow and keyHigh; the screen reader says the zones with the keys' name; the letters are 7.1 px at 75 %.

B: lines in the ground's foot under the keys, B dashed, no letters.
- On the panel: a line on the ground's foot as your keyboard's line is on its top; the hint line names them when the pointer is on the keys.
- Consequence: quieter; which is which is read from the dash or the hint line.
- Side effects: build small.

C: not drawn; the room line's "SPLIT" only.
- Consequence: as today; revisit when the panel gets a Layer Mode control.
- Side effects: none.

## Settled, with the reasons

### The grown card

- What folds it: a second click on its small screen, Escape, a click elsewhere (`Rack::clickedOn`, as the unfolded card), and a change of lid or tab (`closeAll`). Escape is added to `closeCards` after the knob box, and folds an unfolded card too; the reason: every floating part of the panel closes on Escape but this one.
  - Not taken: a fold button in the large screen's corner (one more target; the card's own small screen already toggles).
- It floats whole with the unfolded card's shadow, over the rows under it; the window's height never changes (`ViewState.h`: "an unfolded card grows over the rows below it and changes nothing here").
- It stays grown when its row changes size or another layer's row moves, and folds when its slot changes type to one that does not grow.
- The foot repair, for the unfolded and the grown card alike: the card is lifted to stay inside the window's foot, never above the editor's top + 36 (the knob box's rule, `Rack.cpp`); if it still cannot fit, its further rows scroll inside it with the wheel. Only an unfolded card can need the scroll (a grown one is 273). The reason: today the last row of a long card is out of reach in a small window.
  - Not taken: growing the window (the user drags its size; a window that jumps is worse); cutting the card (as today).
- One card is grown or unfolded at a time (Part 1 A recommended); growing one folds any other, as unfolding does today.

### Which cards grow

The rule: a card grows when its screen draws the engine's own picture, where a larger view shows more; a schematic picture does not grow, it would only be a large cartoon.
- Sources that grow: VA, Wavetable, FM2, FM4, Chip, TB-303 (each a cycle played by its generator, 0.9.7), Sample and Grain (the recording's outline with its marks).
- Sources that do not: Noise, String, Modal, Kick, 808 Drums, 808 Metal, 808 Snare & Clap (schematic pictures moved by their knobs).
- Shapers and filters that grow: SVF and Ladder (the response, 6B's point), Crusher, Drive, Formant, Comb, Folder (the engine's curves, 0.9.7).
- Effects that grow: Delay, Reverb (the taps and the tail), Drive, Compressor, Pump, EQ (the engine's curves).
- Effects that do not: LoFi, Phaser, Flanger, Chorus, Grain, Room, Pitch, Stutter (schematic, moved by a knob or two).
- The Amp card does not grow: the modulator row is its envelope's large view, and WP24 5B (the Amp card's own large envelope) was not picked.
- The Notes card, an empty slot and a still picture (a Sample or Grain whose outline is still loading) do not grow; the click does nothing and the hint line offers none.
- A compact card and the effects row's narrow and very narrow cards have no screen, so nothing to click; they unfold or widen as today.
- On the large screen the Sample and Grain outline is read finer: one column every 2 px (133 for the 266 inside the screen) in place of the small screen's 24; a panel-side read, no engine change.

### The Wavetable's screen: a click grows, a drag moves Position (6C with 7A)

Safe to build as below; the two do not get in each other's way.
- The threshold: a press that moves 5 px in window pixels, in any direction, is a drag; less is a click. In window pixels and not design pixels, so it is 5 at every WINDOW SIZE (5 design pixels would be 3.75 at 75 % and 2.5 at 50 %, under Windows' own 4). The reason: Windows treats a move within its drag box as a click (SM_CXDRAG 4; devblogs.microsoft.com/oldnewthing/20100304-00/?p=14733), and a click with a shaking hand must still grow the card.
- A drag never grows or folds the card, even if it comes back to where it started.
- Position moves with the vertical part of the drag at the knob's law (180 px the whole travel, 800 with Shift), counted from where the threshold was crossed, so nothing jumps when the drag starts. Up raises it.
- A drag that returns to its start changes nothing and leaves no undo step (`ParameterUndoHistory` keeps a step only when values changed); any other drag is one undo step, with the host's gesture begin and end.
- A click grows on its mouse-up; the second click of a double-click is ignored (no reset on a screen; the knob beside it resets).
- The pointer: an up-and-down arrow (UpDownResizeCursor) over the Wavetable's small and large screens; a pointing hand over every other screen that grows; the plain arrow over the rest.
- The hint line: "A · G1 Wavetable · Position: 35 % · drag up or down · click: larger"; on the grown card "… · click: smaller". Other growing cards: "A · P2 Ladder · click: larger".
- The large screen of a grown Wavetable takes the same up-and-down drag.
- The MCP: `click` on `card.A.G1.screen` grows or folds the card; with a value (0 to 1) it sets Position as one drag, Wavetable only. `read_screen` says "grown" on a grown card.
- A wrong guess costs little: a drag of 5 px moves Position by 2.8 %, and undo takes it back.
  - Not taken: a drag on every screen for its first knob (only 6C was picked); a click on the Wavetable's screen for a frame list (none exists).

### Dragging the envelope on the modulator row (5A)

- The peak moves Attack, across only (the peak's height is 1: velocity sets it, `Envelope.h`).
- The corner moves Decay across and Sustain up and down in one gesture, one undo step for both, a host gesture on each.
- The end point moves Release, across only.
- Times move at the knob's law, relative from the press (180 px the whole travel of their logarithmic range, 800 with Shift); Attack 0.5 ms to 10 s, Decay and Release 1 ms to 20 s; the Global Env's to 60 s. Where the point is drawn while held is Part 2.
- Sustain moves directly with the pointer: the picture's height, 69 px from 13.8 to 82.8, is 0 to 100 %, relative from the press; Shift 800 px.
- The bends (the hollow dots mid-curve) move their curve up and down: 92 px the whole travel of -1 to 1, Shift 800. Up raises the curve's middle: the attack's curve more negative, the decay's and the release's more positive (`shape(t, c)`, a negative curve starts fast).
- Limits clamp at the settings' ends; the points never pass each other, each moves its own stage only.
- A double-click on a point resets its settings to their defaults (the corner both), on a bend its curve; one undo step. No typing on the picture: Ctrl-click on the knob types.
- The 48 px floor (WP24) for attack, decay and release, as drawn in Part 2's states. Delay, Hold and Times stay knobs.
- While dragging, the knobs turn in step and the hint line says only the setting: "Env 2 · Release: 600 ms"; resting on a point: "Env 2 · Release: 6.00 s · drag · Shift: fine · double-click: reset"; on the corner "Env 2 · Decay: 400 ms, Sustain: 60 % · drag · Shift: fine · double-click: reset"; on a bend "Env 2 · Dec Curve: -0.60 · drag up or down · double-click: reset". Values in the parameters' own text.
- The point dragged is drawn in the lens's amber (#ffb067) while held; points 9 across, bends 5; hit circles 20 at 100 %, 15 at 75 %, 10 at 50 %; where two hit circles overlap, the nearer centre takes the press.
- The pointer: a pointing hand over a point or bend; the picture elsewhere takes no click, as today.
- The picture is not a stop of the keys; the knobs are the keyboard's and the screen reader's way, as now.
- The MCP: `mod.<source>.point.attack`, `.corner`, `.end`, `.bend.attack`, `.bend.decay`, `.bend.release`; `click` with a value (0 to 1, the corner two: "decay,sustain") sets them as one drag; `read_screen` lists each with its position and value.

### The filter's point in the grown card (6B)

- A dot 9 across on the curve at the cutoff's x (not at the peak: the cutoff is what the knob sets).
- Across moves Cutoff at the drawing's own rate, so the dot stays under the pointer: place 0 to 1 spans 141 px of the 274 wide screen (`Screens.cpp` cornerOf), relative from the press; Shift 800 px the whole travel.
- Up and down moves Resonance, relative from the press, 142 px (the screen's height) the whole travel, up more. Relative, because the peak's height is far from linear in Resonance (the Ladder at fc: -12 dB at 0 %, +12.8 dB at 80 %), so the dot is not drawn under the pointer vertically.
- One gesture, one undo step for both, a host gesture on each; a double-click resets both.
- Hit circle 20 at 100 %, 15 at 75 %; the dot is kept 5 px inside the screen's edges when the cutoff is at an end.
- Hint: "A · P2 Ladder · Cutoff: 1.20 kHz, Resonance: 80 % · drag · Shift: fine · double-click: reset"; while dragging the two values only.
- The wheel and Alt are not used (Twin 3 uses the wheel for slope; no slope knob here).
- The MCP: `card.A.P2.large.point`, `click` with "cutoff,resonance" (0 to 1 each) as one drag.
  - Not taken: dragging across the resonance's self-oscillation with a stop (no stop on its knob either).

### The sample's marks in the grown card (6A)

Which handles show is Part 3; the rules for every handle that shows:
- Start: a line with its 9 px handle at the top. Loop Start and Loop End: lines with handles at the foot, Loop Start's left of its line and Loop End's right of its, so the two never cover each other even at the shortest loop (64 frames, 0.18 px on a 2 s recording; their centres 9 px apart).
- Across moves the mark directly with the pointer over the outline's 266 px, relative from the press; Shift 800 px the whole travel.
- Loop Start stops 64 frames before Loop End, Loop End 64 after Loop Start (the engine's `shortestLoopFrames`); Start is free of the loop.
- Hit circles 20 at 100 %, 15 at 75 %, 10 at 50 %; where Loop Start's and Loop End's overlap, the press goes to the handle on its side of the middle between them.
- One undo step a drag; a double-click resets that setting.
- Hint: "A · G2 Sample · Loop Start: 40 % · drag · Shift: fine · double-click: reset".
- With Slices on, Start is a skip within each slice; the mark is drawn on the first slice's outline only. To check (below).
- The MCP: `card.A.G2.large.start`, `.loopStart`, `.loopEnd`, `click` with a value.

### The Arp box's pattern screen (4A), from the engine's own order

- The steps come from `Arpeggiator.cpp` run on the message thread with the settings: the working set (held notes plus the chord's, sorted by pitch, at most 16; As Played in order of pressing, up to 64), swept octave first (each octave's notes, then the next), Up, Down, Up/Down (2 N - 2), As Played, Converge, Diverge, Inside, Outside as the engine indexes them.
- Higher notes higher; bars 5 high, 3 when more than 12 pitches share the 66 px.
- Each step as long as the Gate (5 to 95 %); Swing delays every second step played by Swing times half a step (the engine counts steps played, not the grid).
- Ratchet splits a step's gate into 2, 3 or 4 bars only when Ratchet Chance is above 0, pale (45 %) below 100 %. Chance is not drawn (a random skip).
- Accent Every makes every Nth step 2 px taller (the engine counts every step emitted).
- The Euclidean Rhythm's rests are empty steps; the pattern does not move on over a rest, so the note after it is the one the rest would have played.
- The Chord pattern draws all notes of each step stacked in one column, the octave moving per step.
- Latch draws as it plays (no change to the drawing).
- Nothing held: C E G drawn pale; the arp off: the screen dark with its beat lines.
- Long patterns are Part 4; Random and Random Walk are Part 5.
- The step playing needs the arp's step in the live record (engine, 4 bytes, no sound change), as WP24 4A said.

### The Chord plate's keyboard (4A)

- The chord drawn on C, its root marked with a dark dot (WP24's picture); Off: no key lit.
- White keys from C up to the chord's top note's octave end, at least 11 (C to F, the built-in chords, Minor 11 the widest) and at most 22 for a Learned chord (intervals up to 36 semitones); keys 6.18 px at 11, 3.09 at 22. The reason: every note of the chord must show.

## What the builder does, per interaction

- Grown card: the state folded, unfolded or grown on the card view; one card at a time; the foot repair; Escape after the knob box; the hint words and the MCP names above; `read_screen` says the state.
- Wavetable screen: the click and drag rules above, the threshold taken in window pixels (the design threshold divided by the window's scale).
- Envelope picture: the targets, laws, hint words, undo and MCP above; Part 2's pick for the drawing while held.
- Filter point and sample marks: as above, on the large screen only; Part 3's pick for which handles show.
- Arp and chord: as above; Parts 4 and 5 for long and random patterns.
- Held items: Parts 6 and 7, built only if picked.
- Each new part goes to the MCP: screenshot, `read_screen`, `click` and `control`, as the panel's rule (MCP covers every new part).

## The check

`window.__test()` on the page at 1:1 (headless Chrome, device scale 1): ok, no fails.
- New words: the lowest the hint line's words at 4.79 to 1 (Graphite); the page mark "2/6" 8.70; the zone letters 11.77 (Graphite) and 10.37 (Silver).
- New lines and dots on their ground: the lowest the Random span at 45 % (3.81), the range edge in Part 6 B (3.95), the teal trace in Silver (3.47, near the limit); handles, points and the now dot 15.21; the zone lines 11.77 and 10.37 on the panel, 15.41 in the keys' ground.
- The large screen: 0.00 from the small screen's left, its top 122 in the card, 9 inside the card's right; in Part 1 A its foot 9 above the card's foot.
- The pattern screen: its top 0.00 from the knobs' tops, 11 inside the plate's right and foot, 12 after Swing's box; the page mark 5 inside the screen's right and top.
- The zone lines: the letters 1.25 to 10.75 under the keys' ground, the lines 5 to 7 under it, 5 above the frame's edge; the split at 568.6 (C4's left).
- Part 2: start peak 52, corner 100, sustain to 166.4, end 336; held scale 28.27 px a second; the pointer's way 41.85 px (186 with Shift); A 0 px between pointer and point, B 31.04, C 41.85; end attack 48, decay 87.04, release 130.56.
- Part 3: handle centres Start 35.92, 8.5; Loop Start 105.9, 133.5; Loop End 234.6, 133.5.

## What I could not check

- How Twin 3, Phase Plant and Serum 2 hold their time scale while a point is dragged: their manuals do not say. The user, with a demo of one of them, if Part 2's answer should follow one.
- Whether the panel can tell a built-in sample from an instrument and read a recording's own loop cheaply with its outline: the builder, reading `SampleGenerator.h` and the screens' read, before Part 3 A is built.
- Where Start marks with Slices on: the builder, against `SampleGenerator.h`.
- That Random Walk starts at index 0 after a reset and that Swing counts the steps played across rests: the builder, in a truth test against `Arpeggiator.cpp`.
- The 2-second trace by time, not by 120 frames: on a 120 or 144 Hz screen the frame clock runs faster; the builder keeps 2 seconds of values whatever the rate.
- The fastest Chaos and LFO rates against the 30 Hz the trace can show: the builder, from the parameters' ranges.
- The threshold of 5 window pixels on a Windows display scaled to 150 %: the user, by hand, after the build.
- The further rows' long knob names (Sensitivity, Key Track): drawn as built without the check; the panel fits them in `Knob.cpp`. The builder's panel snapshot.
- The Silver teal trace at 3.47 to 1 on the screen: passes, near the limit; the user's eye on Silver.
- Pigments' and Cthulhu's range drawings, Kontakt's and Komplete Kontrol's zones, and Logic's arp grid: from reviews and snippets, not their manuals.
- The pictures at 75 % and 50 %: the numbers are scaled, not drawn; the builder's panel snapshots at those sizes.
