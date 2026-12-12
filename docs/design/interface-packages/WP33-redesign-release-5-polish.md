# WP33: the redesign's fifth release, polish

The specification and build drawing of 0.10.4 (D515): a polish release on the new panel.
- WP25's grown card and drags, moved onto the 0.10.0 to 0.10.3 layout. Only what is still open or needs a new place is drawn; D486, D490 and D500 settle the rest.
- The three WP31 parts not built in 0.10.3 (D514, TODO 66): the hover ring on both knobs, the hint line's word order, the pin badge on faders.
- The effects lane's room left (D506, D509), the bars' amber (D512), the unfolded card's width: three forks.
- The small look and press fixes from TODO 66's "Found while building" lists; the rest is listed as left out, with why.
- No engine change, no sound change, no format change.

The drawing: `docs/design/mockups/coolsynth-redesign-r5.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r5.html`.
- `?look=fresh` or `?look=ice`: the lid open with a card grown (1280 by 869), and with the Pinned strip, pointing at knob 1 (1280 by 941).
- `?state=<name>`: one state, both looks; `?state=all&look=…` every state.
  - The names: grown, grown-edge, grown-filter, grown-sample, wt-drag, env-drag, trace, unfold-wide, pin-hover-strip, pin-hover-card, hint-renamed, marks, marks-framed, badge-fader, meter-press, name-spot.
  - Also measures (the offsets, printed) and palettes (the contrast lists).
- `?fork=1`, `?fork=2`, `?fork=3`, with `&look=` for one look: one fork's options only.
- `window.__test()` returns `{ ok, fails }`: text over text, text cut off, text under 4.5 to 1 on what is painted under it, signs under 3 to 1, panels not at 1280. It reports ok on the whole page and on every view above, in both looks.

The pictures, 1300 wide, at true size, in `docs/design/mockups/`:
- `coolsynth-redesign-r5-fresh.png`, `-ice.png`: both faces.
- `coolsynth-redesign-r5-states-fresh.png`, `-states-ice.png`: every state.
- `coolsynth-redesign-r5-fork1-fresh.png` and `-ice`, the same for fork2 and fork3.
- `coolsynth-redesign-r5-measures.png`: the offsets and the grown card measured.

Built on r4's helpers (WP29's measures, palettes and fonts) with r3's bars and meters (WP32).
- The effects lane is drawn with a port of `effectsRow::fit` as built (Rack.cpp, 0.10.3), not the drawing's old `sizeLane`.
- The effects Drive, Pitch and Flanger carry the places the engine's `Inserts.h` lists.

## The grown card (WP25 Part 1 A, D500)

### Today, from the code

- A card's screen (`RackScreen`) takes no mouse: `setInterceptsMouseClicks(false, false)`. A click on it only selects the card, through the card's press watch.
- The card's head has the compact arrow, the name (the type list), the power dot, "N more" or "+N", and the × (Clear) on cards of three knobs or more.
- "N more" opens `Unfolded`, a float over the card at the card's own width, rows of as many knobs as the card shows, 76 apart from 122, 122 + 76 per row + 1 high, a 12 shadow.
- `Unfolded` is placed over its card whatever its height; nothing lifts it or scrolls it.
- `closeCards` (PanelEditor.cpp) closes, in order: MIDI learn, a drag, a menu, the small box, the knob's box, Save, the browser, the controller card, Preferences. Nothing folds an unfolded card.

### What changes

- A click on a card's screen grows the card, for the types WP25 lists:
  - sources VA, Wavetable, FM2, FM4, Chip, TB-303, Sample, Grain;
  - filters and shapers SVF, Ladder, Crusher, Drive, Formant, Comb, Folder;
  - effects Delay, Reverb, Drive, Compressor, Pump, EQ.
- Not the Amp, Notes, the schematic pictures, compact or very narrow cards: their screen click selects the card as today.
- The grown card is a float over its card, like `Unfolded`:
  - its top is the card's top;
  - its width is the card's, at least 292;
  - it widens to the right; if that would cross its lane's card edge, it moves left to end there;
  - the lane's card edge is 1260 in the effects lane, 932 in the Sources and Filters lanes.
- The float draws:
  - the card's head and first knob row at its own width, as many knobs as that width holds, up to the card's places; "N more" counts what is still hidden;
  - a 1 px line in the hair colour at y 113;
  - the large screen, 274 by 142 at (9, 122);
  - 273 high in all, with the unfolded card's 12 shadow.
- One card is grown or unfolded at a time (D500).
  - Growing a card folds any other grown or unfolded card.
  - "N more" on a grown card turns it into the unfolded card at the same x.
  - A click on the large screen (without a drag), Escape, or a press on the panel outside the float folds it.
- Escape folds the grown or unfolded card in `closeCards`, after the knob's box and before Save.

### Places, measured (the measures view prints them)

- The Wavetable of Layer A, lid open, no strip: the float at (40, 210), 396 by 273, ending at 483; the hint line at 774, 291 clear.
- Its knob row's centres at y 268, the neighbour card's at 268 (offset 0); its first knob at x 145, the card's 145.
- The large screen's left at 49, the small screen's left 49 (a shared line); 9 + 274 + 9 = 292, the narrowest grown card.
- At the lane's end (Fizz Melody A, the master Reverb, 188 wide at x 984): grown x 968 to 1260, moved left 16.
- The lowest a grown card reaches: an effects card with the Pinned strip open, top 542, foot 815, the hint line at 846: 31 clear. So the grown card never needs WP25's foot repair.

### Colours

- The float: the card colour (Fresh #14161a, Ice #dce5ea) with the float shadow; it is told from its lane by the shadow and its edge, as `Unfolded` is (1.14 and 1.28 to 1 against the lane: a ground, not a sign).
- The line at 113: the hair colour (Fresh #3a3f48, Ice #7d8d97).
- The large screen: the well (Fresh #0e1013, Ice #141b20) and the section's colour on the well.
  - Fresh: sources 7.53, filters 11.63, effects 8.54, Amp 12.98 to 1.
  - Ice: sources 5.14, filters 7.38, effects 9.01, Amp 16.28 to 1.

### Words

- On a small screen that grows: "A · G1 Wavetable · click: larger".
- On a Wavetable's small screen: "A · G1 Wavetable · Position: 35 % · drag up or down · click: larger".
- On the large screen: "A · G1 Wavetable · click: smaller".
- The grown card's head keeps the card's words ("3 more", "Off · ", ×).

### MCP

- `card.A.G1.screen`: "screen, A · G1 Wavetable (a click grows the card)"; for a type that does not grow: "screen, A · Amp".
- `card.A.G1.grown`: "grown card, A · G1 Wavetable, 292 by 273 at 968, 542 (a click on its screen, Escape or a click outside folds it)".
- `card.A.G1.large`: "large screen, A · G1 Wavetable".
- The grown card's head and knobs take the card's names under `card.A.G1.grown.*` while it shows (`.type`, `.more`, `.clear`, `.power`, `.knob.N`), as `Unfolded` does today.
- read_screen lists the grown card after the lanes.

### Tests and snapshots

- Panel: a click on a growing card's screen shows the float with the card's top, at least 292 wide, inside its lane, 273 high; a second click, Escape and a press outside fold it.
- Panel: growing one card folds an unfolded one, and the other way.
- Panel: a non-growing card's screen click only selects it.
- Panel: Escape order: with the knob's box open, the first Escape closes the box, the second folds the card.
- PanelSnapshot: `panel-card-grown` (the Wavetable), `panel-card-grown-edge` (Fizz Melody's master Reverb), each with its `-ice` twin.

## WP25's drags, in their new places

The rules are WP25's (Parts 2, 3 A, 6 A, the Wavetable drag, D490); only their places move to the new panel.

### Today, from the code

- `ModulatorRow::Picture` (Sources.cpp) draws the chosen modulator's shape and a marker, 340 by 92 at x 160 of the panel; it takes no drag.
- The filter card's and the sample card's small screens draw the response and the waveform; no point, no marks.
- `Steps::Bar` already uses the up-down cursor; no screen does.

### What changes, and where

- The Wavetable's small screen (68 by 70 at (9, 35)): the up-down cursor; a press that moves 5 window px is a drag of Position at the knob's law, up raises, Shift fine; a press that does not move is the click that grows the card. Position's knob shows the value while dragging.
- The filter point, on the large screen of a grown filter card (274 by 142): cutoff across (141 px for 0 to 1 at the knob's law), resonance up (142 px), Shift fine, Alt one direction, double-click resets both.
  - A 10 circle filled with the well, its edge 2 wide in the section's colour; pointed or dragged, an ink ring of 17 around it, 1.5 wide.
- The sample marks, on the large screen of a grown Sample card: Start, Loop start, Loop end, each a 1.5 line in the well's ink with an 8 by 6 head at the top; the loop's lines dashed 3 and 2; the loop's span a 3 high bar along the foot in the section's colour.
  - On the small screen: the same lines without heads (WP25's loop-mark repair).
- The envelope points, on the modulator panel's picture (340 by 92 at x 160, y 9 in the panel) when an envelope is chosen:
  - the peak (Attack across), the corner (Decay across, Sustain up), the end (Release across): 8 circles in the envelope colour, edged 1.5 in the well;
  - a 5 dot on each curve bends it (Atk, Dec, Rel curve);
  - the pointed point gets a 15 ring in the well's ink.
- The 2-second trace, on the same picture when an LFO is chosen: the last two seconds of its value as a trail of 3 dots, fading from 15 % to full, the newest at the moving marker; drawn only while a note plays.

### Colours

- Points and the trace on the well. Fresh: envelope #b3a6ee 8.72, LFO #5fd0c0 10.23, the ink ring and marks #e9e6df 15.29 to 1. Ice: envelope #9d8cff 6.32, LFO #7fd4ff 10.57, ink #dfe7eb 13.89 to 1.

### Words

- "A · P1 Ladder · Cutoff: 1.69 kHz, Resonance: 10 % · drag · Shift: fine · double-click: reset".
- "A · G2 Sample · Loop start: 42 % · drag left or right · Shift: fine · double-click: reset".
- "Env 2 · Decay: 500 ms, Sustain: 90 % · drag · Shift: fine · Alt: one direction · double-click: reset".

### MCP

- `card.A.P1.large.point`, `card.A.G2.large.start`, `.loopStart`, `.loopEnd`, and the small screen's `card.A.G2.screen.start` and so on.
- `mod.Env 2.point.attack`, `.corner`, `.end`, `.bend.attack`, `.bend.decay`, `.bend.release`.
- `mod.LFO 1.trace`: "trace, the last 2 seconds of LFO 1 (shown while a note plays)".
- Each says its value, and the MCP's drag moves it as a mouse drag does.

### Tests and snapshots

- Panel: a 5 px move on a Wavetable screen changes Position by the knob's law; a still press grows the card.
- Panel: the filter point drag moves Cutoff and Resonance by the stated px; Alt keeps one; double-click resets both.
- Panel: each sample mark drags its setting; the loop marks cannot cross.
- Panel: the envelope points move their settings; a bend dot moves its curve.
- MCP: each name above exists while its part shows and drags.
- PanelSnapshot: `panel-card-grown-filter`, `panel-card-grown-sample`, `panel-wt-drag`, `panel-env-points`, `panel-lfo-trace`, each with its `-ice` twin.

## The unfolded card's width (fork 3)

### Today, from the code

- `Unfolded::setUp`: `knobsAcross = max(1, knobsShown)`, the card's own width; `moreRows = ceil((count − across) / across)`.
- Over the factory bank (193 effects lanes, 96 effect cards that can unfold), 8 reach past the hint line; the tallest is Washed Poly A's LoFi, 655 px (a script ports `effectsRow::fit` over the bank).

### What changes (fork 3 A, recommended)

- The unfolded card is at least 292 wide and four knobs across, placed as the grown card (from its card's x, moved left to stay inside its lane).
- At most two more rows on any effect (12 places): 275 high; no factory card reaches past the hint line, so WP25's lift and wheel scroll are not needed.
- A guard stays: if a card ever would cross the foot, it is lifted to end 8 above the hint line (never above the editor's top + 36). It does not happen with today's types.
- Measured: Washed Poly A's Pitch, x 236, 292 by 275, ending at 745, 21 above the foot at 766.

### Tests and snapshots

- Panel: every factory sound's effects cards unfold inside the window (the bank walk the leftover test already does).
- PanelSnapshot: `panel-lanes-unfolded` stays; add `panel-effects-unfolded-narrow` (Washed Poly A's Pitch) and its `-ice` twin.

## The effects lane's room left (fork 1)

### Today, from the code

- `effectsRow::fit`: the even share `floor(((space − 8(n − 1)) / n − 84) / 52)`; too wide, the card with most knobs shrinks first, then the card touched longest ago turns very narrow; room back to the even share, smallest first.
- Then (D506) the room left goes a knob at a time to the card with most settings hidden, place order on ties.
- `space = 1192 − (inserts "+" ? its width + 8 : 0) − (master "+" ? its width : −8)`, the "+" 40, or 150 when its group is empty.

### What changes (fork 1 A, recommended)

- The room left goes a knob at a time to the card showing the fewest knobs that still hides settings; on a tie, the one hiding most, then place order.
- Measured over the 193 factory lanes: the spread between cards that still hide settings is at most 1 (today up to 3, 10 lanes at 2 or more); 10 lanes change; the same room is used.
- Washed Poly A: 2 2 1 2 1 1 (today 1 4 1 1 1 1). Fizz Melody A: 1 2 2 1 2 2 (today 1 2 4 1 1 1). Spiral FM A: 2 6 5 (today 2 7 4).

### Tests

- Panel: the factory bank's lanes all have a spread of 1 or less; Fizz Melody A reads 1 2 2 1 2 2; the lane is never wider than its space.
- PanelSnapshot: `panel-effects-leftover` changes (Fizz Melody A); its `-ice` twin.

## The pins: the hover ring, the hint, the badge and its marks

### Today, from the code

- `PinBadges` (Board.cpp): one layer over the sections, clicks passing through; for each visible `Knob` with a parameter and not a fader whose setting is pinned, a 13 square at (cx − 22, cy − 25), a 1.5 ink edge, radius 2, the number in Plex 9 bold in the ink; no fill.
- Faders are left out (`! knob->fader`).
- A learned control's marks: `paintKnobMarks` from the knob box's top left, (cx − 24, cy − 22), 11 high; on the card in hand the controller's knob number is a 13 circle at (cx + 9, cy − 25) (`paintKnobBadge`).
  - So a pinned and learned knob draws its square and its mark over each other (x cx − 24 and cx − 22, y cy − 22 and cy − 25).
- The strip's hint (PlayStrip.cpp, the describe lambda) for a pin: "Knob 1 · Cutoff: A · Ladder · Cutoff, 1.69 kHz · Env 2 and LFO 1 move it · right-click to unpin", then `Knob::hint` adds " · drag · Shift: fine · double-click: reset · right-click: menu".
  - The knob's name, then the tag, then the setting's name again; two right-click phrases.
  - A card knob's hint puts the place first: `CardView::where()` "A · P1 Ladder", then "Cutoff: 1.69 kHz".
- Pointing at a pinned knob rings nothing.

### What changes

- Pointing at strip knob N rings the setting's own knob; pointing at a pinned setting's own knob rings strip knob N while the strip shows.
  - The card knob's ring is the shape `Rack::lightUp` gives a drag, in the ink, 2 wide: a ring outside its rings, at 18.5 + 3 per ring (up to two: 18.5, 21.5, 24.5); a compact card lights its bar's edge, a very narrow card its outline.
  - Only what shows: nothing on another layer's tab, past "N more", or under a float.
  - The strip knob's ring stays WP31's: 21.5, 2 wide.
  - The ring is drawn under the pin badges.
- The pin badge's square is filled with its ground (the card, the modulator panel, the top strip's plate), so a ring under it stops at its edge and does not run through the number.
- A pinned knob's learned marks follow the square on its line: from cx − 7 (2 after the square), y cy − 24 (centred on the square, offset 0).
  - On the card in hand, where the controller's circle is at cx + 9, the room is cx − 7 to cx + 7, 14 px; every learned mark is wider (P3 15, CC1 21, CC74 26), so there the learned mark is left out; the hint and read_screen still say it.
  - A learned knob that is not pinned keeps its mark at (cx − 24, cy − 22).
- The hint line names the place first, as a card knob does, and says the right-click once:
  - "Knob 1 · A · P1 Ladder · Cutoff: 1.69 kHz · Env 2 and LFO 1 move it · drag · Shift: fine · double-click: reset · right-click: menu".
  - Renamed: "Knob 7, Shimmer Tail · Master · F2 Reverb · Mix: 25 % · …".
  - A default: "Knob 5 · Glide A: 0.0 ms · Default · …"; a macro and a free knob as today.
  - The pin's "right-click to unpin" goes: `Knob::hint` already ends with "right-click: menu", and the menu's "Unpin Cutoff" names it.
- Faders wear the square: a 13 square at (cx − 26, 68), filled with the plate.
  - Its top on the meter columns' top line (68, offset 0); its left on the marks' left (cx − 26, offset 0).
  - 2 under the controller's marks (55 to 66), 3 left of the thumb (cx − 10), 8 right of the previous fader's −6 mark (cx − 34).
  - Layer A's square at 1044 to 1057; the hair at 1032; Always' Space ring ends at 1020.
  - The Always knobs' squares stay knob-relative, y 67 to 80, 1 under the marks' line (as built; listed in REVISIT).

### Measured

- The strip ring at 21.5 ends about 1 px from the place number "1" (0.6 by the drawing's glyph box); the knob's own outer ring (21.5, 2.6 wide) is as close today, so the ring adds no new crowding. At 24.5 it would cross the number, which is why the strip keeps 21.5.
- The card ring at 24.5 on the Ladder's Cutoff (two rings) clears the small screen by 2.5 and the head by 6.5.

### Colours

- The hover ring, the square's edge and number, the marks: the ink.
  - Fresh #e9e6df: on the card 14.53, on the strip's plate 13.82 to 1.
  - Ice #1f2a31: on the card 11.47, on the plate 8.94 to 1.
- The marks' words, the face on the ink: Fresh 14.92, Ice 10.09 to 1.

### MCP

- read_screen adds "hover ring: knob 1 and A · P1 Ladder · Cutoff" while one shows (`Board::hoverRingsShown()`, for the tests too).
- `Board::pinBadgesShown()` lists faders too: "Layer A 3".
- The knob's description keeps its controller marks, so a mark left out on the card in hand is still said.

### Tests and snapshots

- Pins: pointing at strip knob 1 rings the Ladder's Cutoff and the strip knob; pointing at the Cutoff rings both; on Layer B's tab nothing rings on the cards; a compact card lights its bar.
- Panel: the hint: the strip's pin line starts "Knob 1 · A · P1 Ladder · Cutoff: 1.69 kHz" and has one "right-click".
- Pins: a pinned and learned knob's square and mark do not overlap (their drawn boxes, `kit::noteDrawn`), 2 apart; on the card in hand no mark overlaps the circle.
- Pins: a pinned fader wears its square at (cx − 26, 68).
- PanelSnapshot: `panel-pins-hover-strip`, `panel-pins-hover-card`, `panel-pins-marks`, `panel-faders-badge`, each with its `-ice` twin.

## The faders' meters pass their presses

### Today, from the code

- Each fader's `Meter` sits at (cx + 7, 62), 7 by 64, over the fader's box (cx − 26, 56, 52 by 98), and takes the mouse: a press there gives the meter's hint and does not move the fader (0.10.2, all four faders).

### What changes

- The meter keeps its hover words and passes a press, drag, wheel and double-click to its fader, as if made on the fader.
- Its hint while pointed: "Layer A meter: -8.0 dB peak · drag: Layer A fader".
- The MCP's `meter.out` and the faders' lines are unchanged; a click on the meter's box moves the fader.

### Tests and snapshots

- Panel: a drag starting on Layer A's meter moves Layer A's fader as a drag on its track does; the wheel and double-click too.
- PanelSnapshot: none (nothing new is drawn).

## The bars' amber (fork 2)

### Today, from the code

- Every chip bar (−48 to +6 dB) turns amber from −6 dB, with the notch and "hard"; voice stages in voice units (0 dB = 2.0), bus stages from the Amp on in dBFS.
- Every fader meter (−60 to 0 dB) turns amber from −6 dB with a −6 mark beside it; Volume has its red "Clip"; the other faders an amber triangle over 0 dBFS.
- The only real clip is the output's soft clip past 0.8 (−1.94 dBFS).
- On a four-note chord: the Amp amber in 128 of 209 sounds, the inserts 103 of 157, the master effects 11 of 19, the voice stages 33 of 533 (6.2 %, tuned in WP32).

### What changes (fork 2 A, recommended)

- Voice stages keep amber from −6 dB (they feed the filters' drive).
- Bus stages (the Amp, the inserts, the effects bus, the master effects) turn amber only over 0 dBFS: their mark moves to 0 dB, 88.9 % along the bar.
- The Layer A, Layer B and Effects meters lose their −6 mark and their amber fill; their triangle over 0 dBFS stays.
- Volume's meter keeps amber from −6 dB and its "Clip": it feeds the soft clip.
- The colours are WP32's, unchanged: barAmber #ffb35c on the track (Fresh 8.13, Ice 7.15 to 1), the mark (Fresh 5.84, Ice 5.67), the meter amber (Fresh 5.97, Ice 6.88), the triangle (Fresh 9.73; Ice's dark amber #8a4400 on the plate 4.41).

### Tests

- Levels (0.10.2): the counts at the new marks, printed for both marks (−6 and 0 dBFS) for the bus stages, so the change is measured.
- Panel: a bus chip at −3 dBFS is not amber, at +1 it is, with the notch; a voice chip at −4 is amber; Layer A's meter at −3 shows no amber, Volume's does.
- PanelSnapshot: the WP32 bar and fader states change (`panel-chips-hard`, `panel-faders-clip`); their `-ice` twins.

## Small fixes taken in

- The "+N" name's click spot and MCP box follow the drawn name (Rack's knob names): the name's box from its drawn left, the count's box after it, both 14 high at the name's line. Test: a click on the moved name's left part opens the box; the MCP box equals the drawn words. Snapshot: none.
- The power dot's MCP name becomes `.power` and its words "power, on: the slot plays (a click switches it off)"; `.lamp` stays as an alias for one release (`map.addAlias`). Test: both names answer; read_screen says "power".

## Forks

### Fork 1: where does the room left in the effects lane go?

- A, recommended: to the card showing the fewest knobs that still hides settings (water-filling).
  - Why: it is max-min fairness, the textbook way to share what is left (Wikipedia, "Max-min fairness"); CSS flex-grow with equal factors shares the free room equally (MDN, flex-grow and flex-shrink). Measured on the bank: spread at most 1.
  - Consequence: cards read as a set of near-equal cards; 10 factory lanes change; Pitch and LoFi lose the large share.
  - Side effects: the `panel-effects-leftover` snapshot and the leftover test's numbers change; D506's "most hidden first" is replaced.
- B: as 0.10.3, to the card with most settings hidden.
  - Consequence: the card with most places stands out (one card of four beside cards of one); nothing to build.
  - Side effects: none.
- C: nobody; the even share only, the rest empty (WP29's drawing).
  - Consequence: the calmest lane, but 27 px more empty on average and up to 248 px (Fizz Melody A at one knob each).
  - Side effects: undoes D506.
- Device chains in Bitwig and Phase Plant keep each device's own width and scroll the chain (Bitwig user guide, working with devices; Kilohearts, Phase Plant); none documents sharing a lane's room. One synth is an example, not evidence: the recommendation stands on the bank measure.

### Fork 2: where do the level bars turn amber?

- A, recommended: voice stages from −6 dB, bus stages only over 0 dBFS, the output from −6 dB.
  - Why: amber where level changes the sound. No reference warns 6 dB below full scale on a stage that cannot clip:
    - Logic lights orange on non-output strips and red on outputs, both only above 0 dB (Apple, peak level display and clipping);
    - Pro Tools lights yellow above 0 dBFS inside and red at the real clip (Avid help);
    - Pro-Q 4 and Pro-C 3 cannot clip themselves and warn for the next stage (FabFilter help, output and displays);
    - Pro-L 2 lights past the set ceiling (FabFilter, metering);
    - Ableton says tracks can run into the red without harm, the main out matters (Live manual, mixing);
    - Sound On Sound: floating-point mixers do not clip inside, level matters where a nonlinear stage follows (Q&A, gain staging).
  - Alert-fatigue writing and ISA-101 practice keep strong colour rare (uxdesign.cc, aufaitux); amber already means MIDI learn waiting, the keys' focus and CPU from 60 %.
  - Consequence: in the drawn chord, 3 places lit (VA 2, the Ladder, Volume) against 9 today.
  - Side effects: two marks on one strip (−6 on voice chips, 0 on bus chips); the three bus fader meters lose their −6 mark.
- B: amber from −6 only where the next stage bends (a drive, LoFi, the output's clip).
  - Consequence: closest to the sound; 4 lit.
  - Side effects: a bar's meaning changes with the next card (a Reverb swapped for a Drive turns the Amp amber at the same level); needs the chain's knowledge of which types bend.
- C: no amber inside; only the output's meter warns.
  - Consequence: the calmest strip; 1 lit; a voice stage driving its filter hard shows nothing but its length.
  - Side effects: the notch and "hard" go from the chips.
- D: as 0.10.2, every bar and meter from −6 dB.
  - Consequence: one rule; 9 of 11 lit while nothing clips.
  - Side effects: none.
- The UI-praised synths (Serum 2, Phase Plant, Pigments, Hive, Diva, Twin 3) document no meters on inner stages; only their output meters are documented (Xfer, Serum 2 main output; FabFilter, Twin 3 output). So the reference is metering practice, not a synth.

### Fork 3: how wide does a narrow card unfold?

- A, recommended: at least four across, 292 wide, as the grown card.
  - Why: measured, 8 of 96 factory effect cards that can unfold reach past the hint line today (up to 655 px); at four across none does (at most 275).
  - Consequence: no lift, no scroll; the float covers its right neighbour, as the grown card does; one width rule for both floats.
  - Side effects: the rows no longer sit under the card's own knobs when the float moves left at the lane's end.
- B: the card's own width, with WP25's foot repair (lifted, then the rows scroll with the wheel).
  - Consequence: the rows stay under the card's knobs; Washed Poly A's Pitch (503 high) is lifted 207 px over the Sources and Filters lanes; a Stutter of one knob (959) would scroll.
  - Side effects: the lift and the wheel scroll must be built and tested.
- Bitwig's devices and Phase Plant's modules keep their own width and the chain scrolls (Bitwig user guide; Kilohearts docs); a float over the lane has no direct counterpart in them, so the recommendation stands on the bank measure.

## The other sources

- The hint's word order: NN/g's "first 2 words" (front-load the words that tell items apart); the panel's house rule puts the place first; Bitwig's window footer and Twin 3 put the parameter first (an example, not evidence).
- The hover ring: Bitwig's unified modulation system and Twin 3's modulation view light the targets; Pigments colours targets while assigning (Bitwig user guide; FabFilter help; Sound On Sound's Pigments 6 review).
- The drags: Twin 3's envelope and filter displays (FabFilter help, eg and filters: Shift for fine, Alt for one direction, double-click to reset); Pro-Q's display; Phase Plant's curves and sample points (Kilohearts docs).
- The badge on a fader: Ableton puts the automation mark in the slider's thumb or at the top left of a pan control (Live manual, automation).

The pages read (free, opened as web pages; no file downloaded):
- https://en.wikipedia.org/wiki/Max-min_fairness
- https://developer.mozilla.org/en-US/docs/Web/CSS/flex-grow and https://developer.mozilla.org/en-US/docs/Web/CSS/flex-shrink
- https://support.apple.com/en-my/guide/logicpro-ipad/peak-level-display-and-clipping-lpip44ffab9d/1.0/ipados/16.0
- https://apps.avid.com/proToolsFirstHelp/version12.3/enu/Pro%20Tools%20First%20Help/sess3.tracks.14.36.html
- https://www.fabfilter.com/help/pro-q/using/output, https://www.fabfilter.com/help/pro-c/using/displays, https://fabfilter.com/help/pro-l/using/metering
- https://www.fabfilter.com/help/twin/using/eg, https://www.fabfilter.com/help/twin/using/filters, https://www.fabfilter.com/help/twin/using/knobs, https://www.fabfilter.com/help/twin/using/output, https://fabfilter.com/help/twin/using/modulationvisualization
- https://www.ableton.com/en/live-manual/12/mixing/ and https://www.ableton.com/en/live-manual/12/automation-and-editing-envelopes/
- https://www.soundonsound.com/sound-advice/q-does-it-matter-when-my-software-meters-light-red-if-cant-hear-problem and https://www.soundonsound.com/techniques/gain-staging-your-daw-software
- https://www.meterplugs.com/blog/2016/10/14/k-system-metering-101.html; ITU-R BS.1771 (red for overload)
- https://uxdesign.cc/how-to-design-to-alert-users-without-overwhelming-them-4bb41feda9f0 and https://www.aufaitux.com/blog/hmi-color-coding-psychology-safety-design/
- https://www.nngroup.com/articles/first-2-words-a-signal-for-scanning/
- https://bitwig.com/userguide/latest/the_window_footer, https://bitwig.com/userguide/latest/working_with_devices, https://www.bitwig.com/userguide/latest/the_unified_modulation_system/
- https://kilohearts.com/docs/phase_plant, https://kilohearts.com/docs/modulation, https://kilohearts.com/docs/curves_lfos_remaps
- https://xferrecords.com/web-manual/serum-2/controlling-the-main-output-volume
- https://www.soundonsound.com/reviews/arturia-pigments-6

## Left out, with why

- Escape through the MCP's keys while MIDI learn waits: a hands check, not a drawing; it goes to the next hands session.
- Learn words shown in another window: test infrastructure.
- The MiniLab's copy held 100 ms: controller timing, not the panel.
- The state walk cannot hold notes: test infrastructure.
- "+ Add modulator" covering the panel while its menu is open: as drawn (WP29).
- The closed lid's list 39 px taller than 0.9.8's: not a fault, it makes room for Preferences.
- The window's foot at 100 and 125 %: needs the running app; not this drawing.
- The 303 library's row-click test: another repository.
- The arp starting elsewhere than the pattern screen's first step: engine.
- preset_loudness.csv out of date: the sound track's levelling run.
- The "Top strip" test group crashing when run first: a test-only fix (move each expect after the first beginTest); suggested to the lead, not a UI part.
- The scope wandering with fast vibrato or unison: a design question for WP32's follow-up.
- The compressor's law copied in the panel and its live gain reduction: engine.
- The Euclidean pattern's swing parity: the arp.
- A host's "reset to default" on a pinned lane: the VST3 wrapper; in REVISIT.
- Macro rings lagging a block: not visible.
- No BankFile pinN key: no factory sound needs pins.
- The Always knobs' squares 1 px under the marks' line: no overlap; in REVISIT for a look with the app running.

## Could not check

- How many sounds fork 2 A lights at 0 dBFS: the Levels test logs counts at −6 only. Plan: bundle 3's builder makes the test print the bus counts at both marks and reports them before the snapshot.
- The grown card's large screen drawn at its real refresh (the moving trace on 274 by 142): the drawing is a still. Plan: a PanelSnapshot of the grown card while a note plays (`panel-card-grown` with a held note), and the frame-time check the screens already have.
- The strip ring's distance to the place number at the real font (the drawing's 0.6 px uses a glyph box). Plan: zoom the `panel-pins-hover-strip` snapshot at 1:1 and measure the gap in pixels.
- The Ice look of the hover ring over Ice's dark card screens is not drawn (rings sit on the card, not the well). Plan: the `-ice` snapshot twins show it.

## Bundles

Three bundles, each one optimised Debug build and one test run, in this order:
- Bundle 1, the cards: fork 1 A (the room left), fork 3 A (the unfolded width), the grown card (screen click, float, Escape, MCP), the "+N" name spot, `.power`.
  - First, because the room left sets every card's width, and the grown and unfolded floats take their width and place from it.
  - Tests: Panel (the rack, Escape), MCP server, PanelSnapshot (effects-leftover, lanes-unfolded, card-grown, card-grown-edge, effects-unfolded-narrow).
- Bundle 2, the drags: the Wavetable drag, the filter point, the sample marks, the envelope points, the trace.
  - After bundle 1: the filter point and the sample marks live on the grown card's large screen; the Wavetable drag shares the screen's press with the grow click.
  - Tests: Panel (the rack, the modulators), MCP server, PanelSnapshot (grown-filter, grown-sample, wt-drag, env-points, lfo-trace).
- Bundle 3, the pins and the strip: the hover ring both ways, the hint order, the filled square and the marks beside it, the fader square, the meters passing presses, fork 2 A.
  - After bundle 1: the ring shows "only what shows", which needs the grown and unfolded floats to know what they cover; the badge layer walks the rack bundle 1 changed.
  - Fork 2 A changes the Levels test's numbers; it is the bundle's longest test and the only one that plays sound, so it runs once at the end of this bundle.
  - Tests: Pins, Panel (the hint, the faders), Levels (0.10.2), MCP server, PanelSnapshot (pins-hover-strip, pins-hover-card, pins-marks, faders-badge, the WP32 bar and fader states).
