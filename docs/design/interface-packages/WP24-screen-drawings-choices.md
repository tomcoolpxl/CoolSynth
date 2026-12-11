# WP24: the screens, the repairs sorted and eight choices

The user's answer to WP23, 2026-12-11: fix everything it names unless that is not possible or a bad idea; then see where to go now that others draw other things, and decide by pick lists.
The measure stays WP23's, in the user's words a good balance between real, calculated and an abstract shape: a shaping drawing true to what its knobs do, a reading drawing real, a fault only where a drawing misleads.
Part one sorts every item of WP23 into three heaps; part two is the forks, one pick list each, drawn in `docs/design/mockups/coolsynth-etched-screens-picks.html`.
Nothing built or run; the code read at `0664266` (0.9.6), the engine at its pointer.

The page: http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-screens-picks.html (the mock-up server, port 47650).
One picture per part, 1300 wide, beside the page: `coolsynth-etched-screens-part1.png` to `-part8.png`, and `coolsynth-etched-screens-marks.png` for part one's marks.

## The sizes everything is judged against

From the panel's code, in design pixels at 100 %:
- A card's screen: 68 by 70 at 9, 35 in a 292 by 114 card; its drawing a 96 by 70 box stretched (`Rack.cpp` screenArea, `Screens.h`). Unfolded, the card adds a line at 113 and rows from 122.
- A chip: 114 by 58 (113 for the last two), its picture 40 high inside its edge, drawn from x 4 to width - 4 (`Sources.h`).
- The modulator row's large picture: 340 by 92, the chip's drawing stretched 2.3 times in height (`Sources.h`, pictureTop 6 and pictureFoot 36 of 40).
- The glass: 1246 by 112, a trace 26 high per layer (`PlayStrip.h` Measures).
- The Arp and Chord box: plates 550 and 210 by 120; five knobs leave 256 px free on the Arp plate, two leave 84 on the Chord plate (`ArpBox.cpp`).
- The window: the corner drags down to 50 % (`PanelEditor.cpp`, half the design size); the WINDOW SIZE row picked for 0.9.8 starts at 75 % (D483).

## Part one: the repairs sorted

### Repair, no question

Each a line as WP23 measured it; size after the dash.
- Envelope decay and release bend the wrong way: draw and unbend with `Envelope.h`'s shape(t, curve) for all three segments, on the Amp card, the four envelope chips and the row. Small.
- The Ladder's LP24 and LP12 are the mock-up's hand curve: the real (1 + Bass k) G^4 / (1 + k G^4), G^2 on top for LP12. Small.
- The modulation rings on Pan, LFO Rate and the Amp's Level draw another range: scale each per destination (Pan x 0.5, LFO Rate x 4 / 12.3, Level as dB of 1 + amount, never upward). Small.
- The SVF's Clean high-pass and the Ladder's HP12 still use the hand high-pass: response() with the SVF's high tap and the ladder's HP12 tap. Small.
- The OUT meter reads one block a frame: the engine keeps the highest peak and any clip since the panel last read; red held about 1.5 s. Medium, engine (the live record, no sound change).
- The Drive effect drawn as a hard clip: tanh(g x) / tanh(g), g = 1 + 15 Amount. Small.
- The Drive shaper out of proportion, Tube drawn as Soft: `DriveProcessor::shape` with its normalisation, per curve. Small.
- The Crusher draws silence at 1 and 2 bits: steps on the real 2 / 2^Bits grid, held steps only below 48 kHz. Small.
- The VA's in-between shapes: `VaGenerator.h` makeShape and Shape::value (drawn already on the page's Part 2). Small.
- Chip's Wave not drawn: the chosen wave from `ChipWaves`. Small.
- Formant's Vowel and Resonance not drawn: the three band-passes from `vowelAt`. Small.
- FM2's Ratio, Carrier, Feedback, Mix and Index past 2 not drawn: FM4's own method, one cycle at C4. Small.
- The TB-303's Waveform not drawn: its saw to square as the engine plays it. Small.
- Combine (sync, FM, ring, AM) not drawn where both slots have a cycle (VA, Wavetable, FM2, FM4, Chip, TB-303): the combined cycle at C4. Medium.
- Comb's Tune and Polarity not drawn: |1 / (1 - fb z^-N)| at C4. Small.
- The Compressor's fixed knee: the static curve from `computeGainReductionDb`, Amount moving the threshold 0 to -24 dB and the ratio 1 to 6 (Part 3 decides whether the level rides on it). Small.
- The Pump stops at 72 % and ignores Release: draw `Pump::gainAt`. Small.
- The reverbs' tails in a straight line with Size: the length by the logarithm of `plateTailSeconds` and `roomTailSeconds`. Small.
- The Step Seq's steps past Length drawn as playing: drawn pale, on the chip and in the row. Small.
- The glass draws inaudible tails and silenced layers full height: a trace whose peak is under -60 dBFS, or a layer at zero volume, drawn flat. Small.
- The glass aliases on low notes: the engine's trace keeps each point's highest and lowest sample, not one sample. Small, engine.
- The glass's span ignores a source's own octave: each slot's span from its own pitch. Medium.
- The meter and glass freeze when the host stops: both fall to rest when no frame has come for 0.25 s. Small.
- `interface-v3.md` says the meter is red above -1 dB: it is red where the clip works, from -1.9 dBFS. Small, words.
- The Matrix's curve marks drawn as one curve from -1 to 1: drawn with the sign the engine keeps (Exponential flat through zero). Small.
- An envelope's Loop and One Shot, an LFO's Delay, Fade and One Shot missing from the shapes: the marks below, drawn on the page's last part. Small.
- Chaos, Drift, S&H, Smooth Random and the hands' sources show only a line at the value: on the row's large picture, the last 2 seconds of the value as a trace from the live record; the chips keep the line. A reading drawing (their shape is their past), as Pigments' modulator strip shows its sources live. Small.
- Split and Velocity zones have no picture: while the layer mode is Split, each layer's Key Low to Key High as a thin line in its layer's colour under the on-screen keys; on the Mixer page each layer's Vel Low to Vel High as a bar of 0 to 127. Medium.
- `ProcessorScopeFifo` is filled every block and read by nothing: removed with its two writes and clears (`SynthAudioProcessor.cpp` 825, 846, 1227, 1231). Small.

The marks for Loop, One Shot, Delay and Fade (`coolsynth-etched-screens-marks.png`, chips at true size in both looks):
- Envelope, Loop: attack, hold and decay repeat while the key is held, the attack from where the decay left it (`Envelope.h` endDecay, startAttack); the sustain's fifth shows that repeat as a 1 px line in the envelope's colour, then the release.
- Envelope, One Shot: the decay runs straight into the release whatever the gate does; the sustain's fifth drawn dashed, as skipped.
- LFO, Delay and Fade: one time scale across the picture, the delay flat at the middle, the fade with its cycles growing, then one whole cycle; a fade of more than four cycles drawn as its growing outline, not its cycles.
- LFO, One Shot: one cycle in the first 85 %, then held at its end value to a 2 px stop bar (`Lfo.h`: it finishes and holds).
- All from settings the pictures already read; the large picture by the same rule.

### Not possible

- A screen on narrow and very narrow effect cards: a narrow card is its knobs plus 14 px and a very narrow one 58 wide with 18 px knobs (`Rack.cpp`, D375); a 68 px screen fits only on a whole card, which the effects row gives when it has the room.
- Combine drawn where a slot has no single cycle (Noise, Sample, Grain, String, Modal, Kick, the 808s): there is no cycle to draw; the glass shows the result.
- The arp's order for Random and Random Walk (if Part 4 draws the pattern): not known before it plays; only the notes' range and the steps' timing can be drawn.

### A bad idea

- Envelopes on a real time axis: at the worst case drawn (Attack 2 ms, Release 6 s) the attack is 0.08 px wide on the row's 340 px picture; proportional stages with the sustain a fifth stay, as the user wants.
- A real impulse response for Reverb and Room: a new noise every note, no setting to read off it; the tail's real length is the repair.
- A real trace for Noise: random, new every frame, says nothing about Tone.
- Chorus, Phaser and Flanger drawn moving (a phaser's moving notches): motion with nothing to set; the schematic moved by Depth or Mix stays.
- String, Modal, Kick and the 808s as their real output: thousands of cycles decaying, a filled block on 68 px; the schematic moved by Decay and the voices' levels shows more.
- LoFi, Grain, Pitch and Stutter as a real picture: they vary in time; no still picture of them is real.
- A picture for Glide: one time, which its knob says; no reference draws one.
- A picture on the Mixer page's levels and pans: they are knobs, and the glass shows each layer's sound (the zones are in the first heap).
- Dragging an LFO's fixed shapes, the EQ's three fixed shelves, delay taps or a shaper's curve: the knobs set them exactly and there is nothing freer to drag (Part 8 is the drawable shape).
- Dragging on the chips: a drag on a chip already means "drag onto a knob" (D420).

## Part two: the forks

Each pick list: the question, then the options, the recommended first.
Sizes: small is a day's build, medium a few days, large a release of its own.
"Live record" is the engine's `LiveFrame` the panel reads each frame; adding to it is engine work without a sound change and is not the saved format.

The forks touch each other:
- Part 7 A is what Part 5 B and Part 6 A and B stand on; decide 7 before 5 and 6.
- Part 6 C and Part 7 A both use the card's screen: a click (no move) grows the card, a drag of 5 px or more moves Position, as a chip already tells click from drag (`Drag.h` PressDrag).
- Parts 1 A and 2 A are one live pass over the cards' screens; built together.
- Part 3 A and Part 4 A's lit step add to the live record, as the meter's repair does; one engine change for all three.
- Part 8 is the sound track's; it waits for the library release.

### Part 1: the filter's screen and modulation

Question: a filter's screen draws its response at the knobs' settings; while an envelope or LFO moves the cutoff, only the knob's live arc moves. Should the screen show the cutoff in use?
Drawn: the Ladder in LP24 after its repair, Cutoff 1.20 kHz, Resonance 80 % (k 3.77, its peak 12.82 dB over the pass band's 0 dB line, the bass -13.57 dB at Bass 0 as the engine has it), Env 2 moving the cutoff +3 octaves, at the moment it is at 4.80 kHz. Picture: `coolsynth-etched-screens-part1.png`.

A, recommended: a second, thin curve for the cutoff in use; the set curve stays.
- Context: FabFilter Twin 3 draws "the modulated result curve as a thin yellow curve that gets fuzzy for quick modulation" beside its thick set curve (https://www.fabfilter.com/help/twin/using/filters); Volcano 3 the same (https://www.mixonline.com/technology/reviews/plug-ins/fabfilter-volcano-3-plug-in-a-real-world-review).
- Consequence: the thick curve one shapes with never moves under the hand; the thin one shows where the modulation takes it.
- Side effects: build small; the live record already carries each slot's values as processed (`LiveSlot.value`), no engine and no saved-format change. Message thread: six filter cards redraw one 185-point curve each per frame while a note sounds, about 0.1 ms; nothing at rest. The thin curve is 1 px at 75 %, contrast 5.94 to 1 on the screen; at 75 % it is 0.75 px and at 50 % half a pixel, nearly gone.

B: the curve itself moves with the modulation.
- Context: Pigments and Phase Plant animate their filter displays (https://tapeop.com/reviews/gear/130/pigments, https://kilohearts.com/docs/phase_plant).
- Consequence: the screen shows what is heard; what the knob sets is seen only at rest.
- Side effects: build small, as A. The curve jumps under the hand while shaping a modulated cutoff; a fast LFO makes the fill flicker. Same cost as A; the same at the smallest size.

C: the knobs' values only, as today.
- Context: WP23 found a moving curve in about half of the picks; the other half draw the setting.
- Consequence: steady; the cutoff now is read off the knob's live arc only.
- Side effects: none.

### Part 2: the oscillator's screen and modulation

Question: a source's screen draws its wave or frame at the knobs' settings; an LFO on Shape or a wavetable's Position moves the sound and not the screen. Should the wave follow?
Drawn: the VA after its repair, Shape Saw, Pulse Width 25 %, LFO 1 moving Shape +0.8, at the moment it is at 2.8. Picture: `coolsynth-etched-screens-part2.png`.

A, recommended: the wave or frame moves with the sound.
- Context: Phase Plant animates its generators' waves (https://kilohearts.com/docs/phase_plant); Pigments (https://tapeop.com/reviews/gear/130/pigments); Serum's real-time wave display (https://www.soundonsound.com/reviews/xfer-records-serum, on Serum 1); Ableton Wavetable's frame follows Position (https://splice.com/blog/how-to-use-ableton-wavetable/). None draws a second wave.
- Consequence: a modulated Shape or Position is seen where it is set; one wave, nothing crosses. The same rule for the Wavetable's Position, FM4's levels, FM2's Index.
- Side effects: build small; the values are in the live record, no engine or saved-format change. Message thread: up to six source cards redraw a 700-point wave per frame while notes sound, under 0.2 ms; the Wavetable's frame is read from the table in memory. At 50 % the four cycles are 34 px wide and still read. Contrast 6.40 to 1.

B: a thin second wave for the shape in use, as Part 1 A.
- Context: no reference draws it; it would match Part 1 A by rule.
- Consequence: two waves of one colour cross four times on a 68 px screen and are hard to tell apart (drawn).
- Side effects: build small, as A. The thin wave 4.03 to 1.

C: the knobs' values only, as today.
- Consequence: the screen shows the setting, the glass the sound.
- Side effects: none.

### Part 3: the compressor's screen

Question: part one repairs the Compressor's screen to the engine's real curve. Should the level going in also be shown on that curve?
Drawn: Amount 100 % (threshold -24 dB, 6:1, a 6 dB knee), input -48 to 0 dB across; in A a dot at an input peak of -6 dB, -21 dB out, before the make-up gain. Picture: `coolsynth-etched-screens-part3.png`.

A, recommended: the real curve with the live level on it.
- Context: FabFilter Pro-C's transfer curve "will turn green, indicating the current input level" (https://www.fabfilter.com/help/pro-c/using/displays, Pro-C 3's help; Pro-C 2's knee display shares the level meter's scale, https://bedroomproducersblog.com/2016/06/22/fabfilter-pro-c2-review/); sonible smart:comp 2 draws its curve with the level (https://www.soundonsound.com/reviews/sonible-smartcomp-2). Twin 3 meters only.
- Consequence: one sees how far over the knee the sound goes, which says what Amount does to this sound.
- Side effects: build small to medium; the engine puts each compressor's detector level in the live record (one float per insert slot and master effect, 48 bytes), engine work with no sound change and no saved-format change. Message thread: one dot moved per frame. The dot is the envelope mark's, 6 across in the screen's ink, 15.21 to 1; 3 px at 50 %.

B: the real curve alone.
- Consequence: what Amount sets is true; how hard the sound hits it is heard, not seen.
- Side effects: build small, part one's repair only.

### Part 4: the Arp and Chord box

Question: the box draws nothing today. What should it draw?
Drawn: the arp on, Rate 1/16, Pattern Up Down, Octaves 2, Gate 50 %, a Minor 11 chord, the widest (C to F an octave up), both looks. Picture: `coolsynth-etched-screens-part4.png`.
Where: the pattern screen 244 by 66 at 295, 43 in the Arp plate, the keyboard 72 by 66 at 127, 43 in the Chord plate; both on the knobs' top line (0.00 off), 11 inside the plates' edges at the right and foot (the plates' inner line), 12 after the last knob's box.
What the pattern screen draws: the notes the pattern plays from the notes held (C E G when none are), 16 steps of the Rate, each as long as the Gate, higher notes higher, a line a beat; Swing shifts the even steps, Ratchet splits a step, Accent Every makes every Nth step taller, the Rhythm's rests leave gaps; while it plays, the step now lit in the lens's amber.

A, recommended: both, the pattern's steps and the chord on a small keyboard.
- Context: Logic's Arpeggiator has a grid of 16 steps with velocity, length, rest and tie (https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgce1465941c.html); Serum 2's arp has a pattern editor whose rows pick notes of the held chord (https://www.edmprod.com/serum-2-arpeggiator/); Hive 2 keeps its ARP/SEQ in its centre (https://u-he.com/products/hive/); Cthulhu shows a chord's notes on its keyboard (https://ra.co/reviews/13139). Few synths draw the arp itself (WP23); most picks draw a sequencer's steps.
- Consequence: what Pattern, Octaves, Gate, Swing, Rhythm and Chord do is seen before a key is pressed.
- Side effects: build medium; the pattern from the arp's own order (the engine's `Arpeggiator.cpp`, run on the message thread from the settings); the lit step needs the arp's step in the live record (4 bytes, engine, no sound change, no saved format). The keyboard's white keys are 6.18 px at 100 %, 4.6 at 75 %, 3.1 at 50 %, where it reads as lit marks only. Lit keys 3.13 to 1 against unlit, unlit keys 3.43 against the screen, steps 15.21, the lit step 10.71.

B: the pattern's steps only.
- Consequence: the arp drawn; the chord read off its knob.
- Side effects: build medium, A without the keyboard.

C: the chord on a small keyboard only.
- Consequence: the chord's notes seen; the arp stays knobs.
- Side effects: build small, no engine change.

D: nothing, as today.
- Consequence: the glass and the on-screen keys show what plays.
- Side effects: none.

### Part 5: dragging the envelope

Question: an envelope is set by its knobs only. Should one also drag its shape?
Drawn: Env 2 after the repair, Attack 2.0 ms, Decay 400 ms, Sustain 60 %, Release 6.00 s, curves -0.3, -0.6, -0.6. Three points (the peak for Attack, the corner for Decay and Sustain, the end for Release), 9 across in the screen's ink, and three hollow bend dots in the middle of each curve, dragged up or down for its curve. Delay, Hold, Times and the rest stay knobs. Picture: `coolsynth-etched-screens-part5.png`.
In A and B: the knobs stay the settings and move with the drag, in step; automation, MIDI learn and a controller act on them as now; one undo step a drag; Shift drags fine; a double-click resets, as on a knob.
Measured:
- A target's hit area is a circle 20 px across at 100 %, 15 at 75 % (the smallest WINDOW SIZE), 10 at 50 % (the corner's smallest); the dot 9, 6.75, 4.5.
- WCAG 2.5.8 asks 24 by 24 px, or 24 px circles round smaller targets that do not overlap (https://www.w3.org/WAI/WCAG22/Understanding/target-size-minimum.html).
- In proportion the attack's peak lies 0.08 px from the start and the decay is 16.59 px long: nothing could be caught. So while dragging is on, the large picture draws no attack, decay or release narrower than 48 px (their times stay on the knobs); it no longer matches its chip exactly.
- The nearest two targets are then 24.11 px apart on the row (the decay's bend and the Decay and Sustain point), 18.08 at 75 %, 12.05 at 50 %: WCAG's spacing holds at 100 % and up only. On the grown Amp card, 24.32, 18.24, 12.16.
- While a point is dragged the time scale holds still and refits when the mouse is let go, or the points would run from the pointer.
- Contrast: points and bends 15.21 to 1 on the screen, the curve 4.85.

A, recommended: on the modulator row's large picture only.
- Context: Phase Plant draws its envelope beside its knobs (https://kilohearts.com/docs/basic_usage); Twin 3, Ableton, Bitwig and Alchemy drag points and bends (WP23, https://www.soundonsound.com/reviews/bitwig-studio-6); a Serum user found it "easiest" to draw envelopes on the front page (https://www.kvraudio.com/forum/viewtopic.php?p=7759779). Against: Twin 2's drag points were "harder to click on" than its knobs (FabFilter's forum, a snippet, WP23); graphs on a touch screen "require much more concentration" (https://discourse.zynthian.org/t/new-adsr-envelope-widget/10269?page=3).
- Consequence: the three envelopes and the global one shaped by hand where their knobs are; the chips and the Amp card's screen stay pictures.
- Side effects: build medium; the hit test, the drag into the settings, the screen reader's words for the points, the MCP's click on a point; no engine and no saved-format change. Message thread: the picture redrawn per mouse move, as now per setting.

B: also in a large envelope opened from the Amp card.
- Context: Twin 3 opens a large envelope from its source's button, slope dots in the middle of each curve, knobs kept (https://fabfilter.com/help/twin/using/eg).
- Consequence: the amplitude envelope shaped beside the Amp's knobs, on a 274 by 142 screen.
- Side effects: build medium to large, A plus Part 7 A for the Amp card; needs Part 7 A.

C: no dragging; the knobs only.
- Consequence: as today, after the repair of the curves.
- Side effects: none.

### Part 6: dragging elsewhere, choose any

Question: besides the envelope and the Step Seq's bars, should anything else be dragged in its drawing?
In all: the knobs stay the settings, in step, one undo step a drag, Shift for fine. A and B need room: on a 68 by 70 screen a Start mark and a loop end lie a few pixels apart, so they are drawn in Part 7 A's larger view. Picture: `coolsynth-etched-screens-part6.png`.
Recommended: A and B if Part 7 gives a larger view; with none, D.

A, recommended: the sample's Start and Loop marks, in the larger view.
- Context: Phase Plant's sampler drags start and loop points, Shift for fine (https://kilohearts.com/docs/phase_plant); Serato Sample's points "easily draggable" (https://djbooth.net/pro-audio/2018-04-30-serato-sample-review/, a snippet).
- Consequence: a loop set against the recording's outline, where its attack and tail are seen.
- Side effects: build medium, needs Part 7 A; no engine change, the outline is read already (0.9.6). Handles 9 across, hit 20 as Part 5; 15.21 to 1.

B, recommended: the filter's cutoff and resonance as one point, in the larger view.
- Context: Twin 3 drags a filter's dot for frequency and peak (https://www.fabfilter.com/help/twin/using/filters); Volcano 3 (https://www.mixonline.com/technology/reviews/plug-ins/fabfilter-volcano-3-plug-in-a-real-world-review).
- Consequence: the two-hand filter sweep with one hand.
- Side effects: build small to medium, needs Part 7 A; a drag up crosses the Ladder's self-oscillation from 90 % without a stop.

C: the wavetable's Position by an up-and-down drag on the card's screen.
- Context: Ableton Wavetable alone (https://splice.com/blog/how-to-use-ableton-wavetable/).
- Consequence: one more place to turn the same knob.
- Side effects: build small; shares the card's screen with Part 7 A's click (click grows, drag moves).

D: nothing else.
- Consequence: the envelope and the Step Seq's bars are the only drawings dragged.
- Side effects: none.

### Part 7: a larger view of a card's screen

Question: a card's screen is 68 by 70 and takes no click (`RackScreen` intercepts none). Should a click on it show that drawing large?
In all: the same drawing by the same rule, so it shows what Parts 1 to 3 pick; the card's knobs stay. Picture: `coolsynth-etched-screens-part7.png`.

A, recommended: the card grows downward with the large screen, as "8 more" unfolds it.
- Context: Twin 3 expands a source's button into its full editor (https://fabfilter.com/help/twin/using/eg); the panel already unfolds cards downward, floating.
- Consequence: the drawing four times larger beside its own knobs; room for Parts 5 B and 6 A and B.
- Measures: the line at 113 and the screen 274 by 142 from 122, on the unfolded rows' lines; its left edge on the small screen's (0.00 off), 9 inside the card's edges; the card 273 high. At 50 % the large screen is 137 by 71.
- Side effects: build medium; the grown card, its folding (a second click, Escape or a click elsewhere), its hint ("click: larger"), the MCP. While grown it covers the row under it, as an unfolded card does; a card unfolded for "8 more" and grown at once needs a rule (the screen under the further knobs).

B: in the glass at the top, as Hive's shared centre.
- Context: Hive 2 and Diva show the part chosen in a shared centre (https://u-he.com/products/hive/).
- Consequence: the largest view (720 by 82 in the glass) with the layout unchanged; meanwhile the glass shows no sound, and in the open lid it is up to 700 px from the card whose knobs one turns.
- Side effects: build medium; a second mode for the glass; drags there far from the knobs they move.

C: the screens stay as they are.
- Consequence: Part 5 B and Part 6 A and B fall away.
- Side effects: none.

### Part 8: a drawable LFO shape

Question: the LFOs have fixed shapes (sine, triangle, saws, square, 16 steps, S&H, Smooth Random). Serum 2, Phase Plant, Twin 3's XLFO and ShaperBox let one draw the shape. Plan one?
What it is: a Custom shape in the LFOs' Shape list (or a modulator of its own; the drawing is the same), points added, dragged and removed on the row's large picture, each curve between two points bent as an envelope's; the chip draws it small. Picture: `coolsynth-etched-screens-part8.png`.

A, recommended: plan it for the sound track, after the library release.
- Context: ShaperBox 3 praised for its drawn shapes (https://www.soundonsound.com/reviews/cableguys-shaperbox-3); Phase Plant's LFOs (https://kilohearts.com/docs/modulation); Twin 3's XLFO (https://www.fabfilter.com/help/twin); a Serum user on drawing LFOs on the front page (https://www.kvraudio.com/forum/viewtopic.php?p=7759779).
- Consequence: any rhythm or curve without the Step Seq; kept out of 0.9.7 and 0.9.8 by the fixed short list per release.
- Side effects: build large; engine work (the shape played per sample with its curves, per-note and global LFOs), a saved-format change (the points kept in sounds and projects; nothing to migrate, as it is new), editing as Part 5; the sound track's full runs on GitHub. Message thread as the envelope's picture. Points 9 across, 4.5 at 50 %.

B: not now; the fixed shapes stay.
- Consequence: the Step Seq stays the way to draw a rhythm.
- Side effects: none.

## The check

`window.__test()` on the page returns ok, no fails, at 1:1 in headless Chrome and at 1 / 1.87 in the browser pane.
- Words: every new word 4.5 to 1 or better, the lowest 9.03 ("Click the glass: back to the sound" on the glass); words as built from 4.65 (an effect's tag) up.
- Lines on the screens (3 to 1 asked): curves 4.85 (an envelope) to 9.91, the thin wave 4.03, the thin curve 5.94, points, bends, handles and the level dot 15.21, the keyboard's lit keys 3.13 against unlit and the unlit 3.43 against the screen.
- Offsets: every card screen at 9, 35, 68 by 70, the first knob 1.08 under its top as `Rack.cpp`; the Arp box's screens 0.00 from the knobs' top line, 11.00 inside the plates at the right and foot, 12.00 after the last knob; the grown card's screen 0.00 from the small screen's left, its top at 122 and the line at 113.
- No word over another, no part over another but a plate holding it.

## What I could not check

- Nothing was built or run; the drawings are the engine's formulas ported to the page, not the app's paint.
- The cost figures on the message thread are estimates from point counts, not timed.
- The arp's own order for each pattern, Ratchet, Accent and Rhythm is not ported; the page draws Up Down by hand from the engine's enum.
- The keys row's and the Mixer page's room for the zones' lines is not measured.
- Serum 2's, Pigments', Hive's and Diva's manuals are PDFs and were not opened; points resting on a snippet say so.
