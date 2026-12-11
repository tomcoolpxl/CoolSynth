# WP23: the little screens, a sanity check

The user's question, 2026-12-11: are the little drawings always correct, is none forgotten, is each modelled on the real thing where it can be.
One careful pass over the code at `09cec46` (0.9.6 bundle 7), the engine at its pointer then; nothing built, run or changed.
Each drawing is judged by its purpose.
A shaping drawing (an envelope, an LFO, a curve one sets) is good when it is true to what the knobs do: the order and proportion of its parts, the right curve law, every shaping setting moving it.
A reading drawing (a filter's response, the wave really played, a meter) should be real, because one reads a value off it.
An abstract drawing is not a fault; a drawing is a fault only where it misleads.

## Verdict

Every engine type has a drawing: all 15 sources, all 7 filters and shapers, all 14 effects, the Amp and the Notes cards, and all 19 modulation sources.
Most are honest: the waves, tables, recordings, EQ, Folder, LFOs, steps, the glass and the delay's spacing are the engine's own maths or signal.
Two misleading faults stand out: every envelope drawing bends its decay and release the wrong way, and the Ladder's low-pass shows a 20 to 50 dB resonant peak that the filter does not have.
Third: the modulation rings on Pan, the Amp's Level and LFO Rate draw a different range from the one the engine moves.
The rest are small: drive curves of the wrong law, a few settings that change the sound and not the picture, the OUT meter missing short peaks.
No drawing follows modulation except the marks (the envelope dot, the LFO dot, the lit step), the glass and the knobs' live arcs; that is common practice, not a fault.

## Faults, worst first

Measured with a script of the engine's and the drawing's formulas side by side; per cent is of the drawing's height, dB on the filter screen's own scale (0.45 of the box a dB).

Envelope decay and release bend the wrong way.
- Where: `Screens.cpp` `envelope()` and `envelopeMark()`, after the chips mock-up's `bend()`; used by the Amp card's screen, the four envelope chips and the modulator row's picture.
- Drawn: the travelled share of the decay and release is `bend(t, -curve)`, so the default curve -0.6 draws a shoulder that holds high and falls at the end.
- Engine: `Envelope.h`, `(e^(c t) - 1) / (e^c - 1)` with c = 8 x curve, the same law for all three segments; -0.6 is an RC fall, fast first.
- Difference: half way through a default decay the engine has gone 92 % of the way to the sustain, the drawing 3 %; worst 89 % of the height at -0.6, 65 % at -0.3, 98 % at -1. Positive curves are wrong the other way by the same amount.
- The live dot is placed by the level on that wrong curve, so in a decay or release it runs to the segment's end almost at once and waits there.
- The attack is drawn the right way; its power law differs from the engine's exponential by 12 % at most.
- Repair: draw and unbend every segment with the engine's own shape(t, curve), decay and release with the curve as it is. Small.

The Ladder's low-pass is the mock-up's hand curve, not the filter.
- Where: `Screens.cpp` `filter()`, the final `else` (LP24 and LP12 of the Ladder).
- Drawn: a peak 10 units high at a resonance of 0.05, growing to 26; LP12 the same picture as LP24; Bass does not move it.
- Engine: `LadderProcessor.h`, four stages in a loop, k = 4 sqrt(r / 0.9); at the card's default resonance of 10 % the peak is 1 dB, at 0 none.
- Difference: drawn peak +24 dB against a real +1 dB at 10 %; +20 dB at 0 against none; worst gap 34 dB (LP24) and 25 dB (LP12) half an octave above the cutoff; 44 dB at 50 % resonance.
- Repair: the real response, as the Ladder's band-pass already has: (1 + Bass k) G^4 / (1 + k G^4), G^2 on top for LP12. Small.

The modulation rings on three kinds of knob draw the wrong range.
- Where: `Rack.cpp` `Rack::ringOf`, the value plus the amount in the knob's own 0 to 1 travel.
- Engine: `ModMatrix.h` and `Voice.cpp`: Pan adds the amount in -1 to 1 units; LFO Rate moves 4 octaves at an amount of 1 over a knob of 12.3 octaves; the Amp's level is clamp(1 + amount, 0, 1) on a -60 to +6 dB knob.
- Difference: Pan's ring twice as wide as the swing; LFO Rate's 3.07 times too wide; the Amp's Level at -50 % reaches -33 dB on the ring and -6 dB in the sound, and a positive amount draws up to +6 dB where the engine adds nothing.
- The live arc is right, so the moving dot stops short of the ring.
- Repair: scale the ring per destination (Pan x 0.5, LFO Rate x 4 / 12.3, Level as dB of 1 + amount, never upward). Small.

The SVF's Clean high-pass and the Ladder's HP12 still use the hand high-pass.
- Where: `Screens.cpp` `filter()`, `mode.startsWith("HP")`; the chips' HP and every other SVF mode are already real.
- Difference: at the default 10 % within 9 dB, four octaves down; at 50 % the drawn peak is +26 dB against a real +13 dB, at 100 % +58 dB against +32 dB, worst 29 to 59 dB an octave under the cutoff.
- Repair: response() with the SVF's high tap for Clean and the ladder's own HP12 tap. Small.

The OUT meter sees one audio block in each frame.
- Where: `EngineV3.cpp` writes the block's own peak and clip flag into the live record; `LiveTap::read` gives the panel the newest; `PlayStrip::Meter::show`.
- Difference: at 48 kHz and 128-sample blocks the meter reads 8 % of the audio; a one-block clip is seen about one time in twelve, and then lit for one frame.
- Repair: the engine keeps the highest peak and any clip since the panel last read; the red cells held about 1.5 s. Medium (engine).

The Drive effect is drawn as a hard clip; the engine's is a tanh.
- Where: `Screens.cpp` `clipped()` for the effect's Amount.
- Engine: `GlobalFxRack.cpp`, tanh(g x) / tanh(g) with g = 1 + 15 x Amount.
- Difference: corners where the sound is round, and a gentler curve than the real one: 21 % of the height at the default 30 %, 27 % at 100 %.
- Repair: draw tanh(g x) / tanh(g), as the Folder's transfer curve is drawn. Small.

The Drive shaper's curves are out of proportion, and Tube is drawn as Soft.
- Where: `Screens.cpp`, kind 1 "Drive": Hard by `clipped()`, Soft and Tube by the page's S-curve bent by Drive / 12.
- Engine: `ShaperProcessors.h` `DriveProcessor::shape`, a gain of 0.25 x 10^(dB/20), peak-normalised; Hard starts clipping only above 12 dB; Tube is biased and asymmetric.
- Difference: Hard at the default 12 dB drawn clipping from half the input where the engine does not clip (24 %); at 36 dB drawn from 0.27 of the input, real from 0.06 (38 %); Soft 11 % at 12 dB, 25 % at 36 dB.
- Repair: draw `DriveProcessor::shape` with its normalisation, the curve chosen. Small.

The Crusher draws silence where it crushes hardest.
- Where: `Screens.cpp`, kind 1 "Crusher".
- Drawn: the level step is 2^(8 - Bits) units of the box, so at 1 and 2 bits every step rounds to the middle line; at the default 8 bits and 48 kHz (no rate reduction) it draws nine coarse steps.
- Engine: 2^Bits levels across -1 to 1; 1 bit is a loud three-level square, 8 bits all but clean.
- Repair: steps on the real grid (2 / 2^Bits of the wave's height), the page's held steps only once Rate is below 48 kHz. Small.

The VA's in-between shapes are not the engine's.
- Where: `Screens.cpp` `wave()` and `shapeAt()`.
- Drawn: its triangle and saw start at the bottom; the pulse is +1 and -1 at every width.
- Engine: `VaGenerator.h` `makeShape`: every wave starts at zero rising, so a morph never cancels the fundamental; the pulse keeps no offset (-0.4 to +1.6 at a width of 20 %).
- Difference: the pure shapes agree; between them 20 to 25 % at the half-way points, 40 % between saw and a pulse of 20 %.
- Repair: draw `Shape::value` of the engine. Small.

Settings that change the sound and leave their picture still, where a player would look for them.
- Chip: always a pulse; Wave (Triangle, Saw, Noise, the sums, Table) does not move it. Repair: the chosen wave from `ChipWaves`. Small.
- Formant: Vowel, its main setting, and Resonance do not move it (Size does, the right way). Repair: the three band-passes' response from `vowelAt`. Small.
- FM2: only Index moves it, and only up to 2 of its 10; Ratio, Carrier, Feedback and Mix do not, while FM4 beside it is real. Repair: FM4's own method, one cycle at C4. Small.
- TB-303: Waveform, saw to square, does not move it. Small.
- Every source: Combine (sync, FM, ring, AM with the slot before) is not drawn; sync changes the cycle most. Medium.
- Comb: Tune (the teeth's spacing) and Polarity (negative halves them) are not drawn. Repair: |1 / (1 - fb z^-N)| at C4. Small.
- Compressor: Amount bends the line above a fixed knee; the engine's threshold moves from 0 to -24 dB as the ratio goes from 1 to 6. Repair: the static curve from `computeGainReductionDb`. Small.

The Pump's depth stops at 72 %.
- Where: `Screens.cpp` "Pump": the dip is 42 units times Depth / 0.6, held at 1.2 of it.
- Difference: every Depth from 72 % to 100 % draws the same dip; the default 60 % (gain down to 0.4) is drawn as 81 % of the height; the recovery always ends at the next beat, the engine's at the Release share of it.
- Repair: draw `Pump::gainAt`, which is the designed curve. Small.

The reverbs' tails grow in a straight line with Size, the sound's by 27 times.
- Where: `Screens.cpp` `decay()` and "Room".
- Engine: Plate 1.6 s at Size 0, 8.6 s at 0.75, 43 s at 1; Room 0.1 to 1.2 s.
- Difference: Size 0 draws 3 % of the page's tail where the sound has 18 % of it; Size 1 draws 1.33 times where the sound has 5 times. The Size knob already says the seconds.
- Repair: the length by the logarithm of `plateTailSeconds` and `roomTailSeconds`. Small.

Small ones.
- Step Seq: the steps past Length are drawn as if they play, on the chip and in the row (`Sources.cpp`). Small.
- The glass's traces have no level gate: a tail far under hearing, or a layer at zero volume, still draws a full-height wave. Small.
- The glass's traces alias on low notes (128 points over two cycles, no peak-keeping): above 2.1 kHz on a C2 the picture is a false slower wiggle. Small, engine.
- The glass's span ignores a source's own octave: a slot at -2 octaves shows half a cycle. Medium.
- The meter and the glass freeze when the host stops processing. Small.
- `interface-v3.md` says the meter is red above -1 dB; it is red when the clip works, from -1.9 dBFS. Small, words.
- The Matrix's curve marks for Exponential, Logarithmic and S-Curve are drawn as one curve from -1 to 1; the engine keeps the sign, so Exponential is flat through zero. Small.

## The three known faults of TODO 45, in the committed code before 0.9.6

At `dd34ada`, before bundles 6 and 7; not counted as new.
- The user's wavetable: the screen drew the factory table the Table setting names, at Position, while the slot played the user's file. Fixed in `09cec46` (`userFrame`).
- The SVF's modes: LP and HP were the hand pictures; Character and Curve, which move a SID's cutoff and step its resonance, did not move the screen. Fixed in `6855d9a` for LP, the sums and the chips; the Clean HP is still the hand picture (above).
- The SVF's low-pass: drawn as the Ladder's 24 dB hand curve with its peak, for a 12 dB filter with Q 0.5 to 40. Fixed in `6855d9a`; the same hand curve remains on the Ladder (the second fault above).

## Parts without a drawing

- The Arp and Chord box: no picture of the pattern or the chord.
- Narrow and very narrow effect cards: knobs only, by design (D375).
- Glide, the Mixer page, Split and Velocity zones: settings only.
- Chaos, Drift, S&H and Smooth Random LFOs, and the hands' sources: a line at the value now, no shape; right, they have none to draw.
- An envelope's Loop and One Shot, an LFO's Delay, Fade and One Shot: not shown on the shapes.
- `ProcessorScopeFifo` is filled every block and read by nothing: dead audio-thread work, not a drawing.

## Drawings that move when the sound does not

- The Ladder low-pass's peak at a resonance of 0.
- The Crusher's steps at the default 8 bits and 48 kHz.
- The glass's traces of an inaudible tail or a silenced layer.
- The rings past the engine's real range.
- The Step Seq's steps past Length.

## Abstract drawings that could be real

All of these are cheap on the message thread: the engine's formulas are static and pure, as FM4, the Folder and the EQ already show.
- Ladder LP and HP, SVF Clean HP: reading drawings, should be real (faults above).
- Comb, Formant: frequency responses one reads; real helps.
- Compressor, effect Drive, shaper Drive, Crusher: transfer curves; real helps.
- Pump: `gainAt` is the designed curve itself; real helps.
- FM2, Chip, TB-303: the wave played; real helps, as on FM4 and the Wavetable.
- Reverb and Room: a tail as long as the real seconds helps; a real impulse response would only add noise.
- The envelopes: keep the stages proportional and the sustain a fifth, as the user wants it, with the true law; a real time axis would hide short attacks.
- Noise, String, Modal, Kick, the 808s, Chorus, Phaser, Flanger, LoFi, Grain, Pitch, Stutter: the schematic pictures help shaping; real ones (a noise trace, a phaser's moving notches) would add noise.
- The filter screens could also follow the cutoff in use (the knob's live arc has it), as Twin 3 draws a second, thin curve; nice later, not needed.

## How others draw each part

A core of five for every part: Serum 2, Phase Plant, Pigments, Hive (Diva where Hive has none), Twin 3; on top, per part, the two or three products best regarded for that drawing, each with a source showing the praise.
A product doing something is an example, not evidence; where a point rests on one product it says so.
Vital, Surge XT, Massive X and Omnisphere are left out; their full manuals (Serum 2, Pigments, Hive, Diva) are PDFs and were not opened, so those are the thinnest.

What the core five are praised or criticised for, as far as drawings go:
- Serum 2: its real-time wave display (Sound On Sound, on Serum 1, https://www.soundonsound.com/reviews/xfer-records-serum); "some interface elements can feel a little cramped" (MusicRadar, https://www.musicradar.com/music-tech/plugins/a-copy-of-serum-might-be-the-smartest-investment-any-budding-producer-makes-xfer-serum-2-review).
- Phase Plant: a "clean single-window interface", crowded in the modulation lane (MusicRadar, https://www.musicradar.com/reviews/kilohearts-phase-plant).
- Pigments: lets one "see almost the entire patch in real time" (Tape Op, https://tapeop.com/reviews/gear/130/pigments).
- Hive 2: no independent praise of its drawings confirmed; u-he's own page names the scope (https://u-he.com/products/hive/).
- Twin 3: "a beautifully thought-out minimalist user interface" (Sound On Sound, https://www.soundonsound.com/reviews/fabfilter-twin-3).

Oscillator and wavetable.
- Picks: the five, Ableton Wavetable (https://splice.com/blog/how-to-use-ableton-wavetable/), Waldorf Nave (https://www.musicradar.com/reviews/tech/waldorf-nave-581520).
- All draw the real wave or frame inside the oscillator's own module (Hive in its shared centre); Phase Plant and Pigments animate it with the sound (https://kilohearts.com/docs/phase_plant); a drag in it (position) only in Ableton Wavetable.
- Ours: the real frame (Wavetable, FM4) or the true wave (VA) on the card's screen above its knobs, the knob's value only; the same practice, except the VA's morphs and FM2, Chip and the 303 (faults above).

Sample player.
- Picks: the five, Ableton Simpler, Serato Sample.
- Phase Plant draws the sample with start and loop points one drags, Shift for fine (https://kilohearts.com/docs/phase_plant); Serato's points are "easily draggable" (https://djbooth.net/pro-audio/2018-04-30-serato-sample-review/, a snippet only).
- Ours: the real outline with Start and Loop marks, not draggable; the same picture.

Noise.
- No product's noise drawing found praised; Pigments draws each noise layer's sample. Ours: a schematic line moved by Tone; nothing to differ from.

Filter.
- Picks: the five, FabFilter Volcano 3 (https://www.mixonline.com/technology/reviews/plug-ins/fabfilter-volcano-3-plug-in-a-real-world-review).
- Twin 3: a thick curve for the set response, a thin one for the modulated, dots to drag, Shift for fine, a double-click to type (https://www.fabfilter.com/help/twin/using/filters); Pigments' curve moves with its modulation (Tape Op above).
- A real response is the shared practice; a curve moving with modulation is in about half of the picks; the drag in two (Twin 3, Volcano 3).
- Ours: real on the SVF, hand-drawn on the Ladder's LP and HP, knob values only, on the card above its knobs. The Ladder's peak would confuse anyone used to these.

Drive, distortion and shaper.
- Picks: the five, FabFilter Saturn 2 (https://www.attackmagazine.com/reviews/gear-software/fabfilter-saturn-2/), Ableton Roar (its curve one drags, https://www.ableton.com/en/manual/live-audio-effect-reference/).
- Roar draws the real shaper curve; Twin 3's Drive has no display.
- Ours: a transfer curve on every shaper and the Drive effect; real on the Folder, of the wrong law on the Drives.

Envelope.
- Picks: the five, Logic's Alchemy (https://help.apple.com/logicpro/mac/10.4/en.lproj/lgsica2ce73e.html), Bitwig's curves (https://www.soundonsound.com/reviews/bitwig-studio-6).
- Twin 3 opens a large envelope to drag (https://fabfilter.com/help/twin/using/eg); Phase Plant a graph with knobs beside it (https://kilohearts.com/docs/basic_usage); Pigments a live scope in its modulator strip.
- Ours: the shape on the Amp card, every envelope's chip and the modulator row, with a live dot; proportional times, the sustain a fifth. Where most are, except the wrong-way decay and release.
- A counter-example: a review of Massive X named "No Envelope/LFO shape displays" as a fault (https://www.soundonsound.com/reviews/native-instruments-massive-x?page=2).

LFO and other modulators.
- Picks: the five, Cableguys ShaperBox 3 (https://www.soundonsound.com/reviews/cableguys-shaperbox-3), Bitwig.
- Live position dots (Pigments, Phase Plant's small live displays, https://kilohearts.com/docs/modulation); drawable shapes in Serum 2, Phase Plant, Twin 3's XLFO, ShaperBox; Hive's scope can show any modulator.
- Ours: the engine's exact shape with a live dot, the Step Seq's bars to drag; no shape to draw, as we have only fixed shapes.

Delay.
- Picks: the five, FabFilter Timeless 3 (https://tapeop.com/reviews/gear/146/timeless-3-delay-plug-in), Ableton Echo.
- Timeless draws taps and feedback filters, editable; Echo's tunnel shows time and feedback and is dragged (Ableton's manual); the core five's delay drawings are not confirmed.
- Ours: taps at their real spacing, heights by feedback; more than most synths draw.

Reverb.
- Picks: the five, FabFilter Pro-R, with an animated decay display (https://www.soundonsound.com/reviews/fabfilter-pro-r).
- Ours: a schematic tail by Size; fine, once its length follows the seconds.

Chorus, phaser, flanger and the others.
- Only NI Phasis found praised for its animated display (https://ra.co/reviews/22250); no core synth's confirmed.
- Ours: a schematic picture each; more than the core five show.

EQ.
- Picks: the five, FabFilter Pro-Q 4 (https://www.soundonsound.com/reviews/fabfilter-pro-q-4), its curve with dots to drag.
- Ours: the real response of the three shelves; right.

Compressor and dynamics.
- Picks: the five, FabFilter Pro-C 2 (https://bedroomproducersblog.com/2016/06/22/fabfilter-pro-c2-review/), sonible smart:comp 2 (https://www.soundonsound.com/reviews/sonible-smartcomp-2).
- Both draw the real transfer curve with the level on it; Twin 3 meters only.
- Ours: a schematic knee whose threshold does not move (fault above).

Arpeggiator and sequencer.
- Picks: the five, Logic's Step Sequencer (https://www.soundonsound.com/techniques/logic-pro-step-sequencer), Kirnu Cream (praised for programming, not drawing).
- Pigments' lanes, Hive's sequencer in its centre, Logic's steps dragged.
- Ours: the Step Seq's bars, dragged; the Arp box draws nothing. Most picks draw the steps; the arp itself is drawn by few.

Mod matrix.
- Picks: the five, Bitwig, Alchemy.
- Serum's matrix "shows every source and destination connection"; Twin 3, Pigments and Phase Plant show rings or indicators on the knobs (https://fabfilter.com/help/twin/using/modulationvisualization).
- Ours: rings on the knobs with a live arc, the Matrix page with amount bars and curve marks; the same practice, once the rings' ranges are right.

Output meter and scope.
- Picks: the five, FabFilter Pro-L 2 (https://www.soundonsound.com/reviews/fabfilter-pro-l-2), iZotope Insight.
- Hive and Diva have a scope (https://u-he.com/products/diva/); Phase Plant a scope per generator; Twin 3 no meter.
- Ours: the glass, a live trace per slot in a shared display at the top, and the OUT meter; more than most synths show, once the meter catches every peak.

Where the drawings sit: in the picks, inside the part's own module beside or above its knobs (Phase Plant, Twin 3, Pigments' modules), or in a shared centre (Hive), or a larger panel opened from the part (Twin 3's envelope); none only on hover.
Ours: on the card above its four main knobs, the source chips in a strip, the chosen one large in the modulator row beside its knobs, the glass shared at the top; the same pattern.

## Dragging in the drawing

What the picks allow:
- Envelope points and bends: Twin 3, Phase Plant, Ableton, Bitwig, Alchemy; the commonest.
- LFO shape points: Phase Plant, Pigments' Function, ShaperBox, Twin 3's steps; for drawn shapes only.
- Filter cutoff and resonance as one node: Twin 3, Volcano 3.
- EQ bands: Pro-Q.
- Delay taps: Timeless 3, Echo.
- A shaper's curve: Roar.
- Wavetable position: Ableton Wavetable alone.

What players say:
- For: Serum is "easiest" as one can draw the LFOs and envelopes on the front page (https://www.kvraudio.com/forum/viewtopic.php?p=7759779).
- Against: Twin 2's "little drag points are much harder to click on" than its knobs (FabFilter's forum, a snippet; FabFilter made them larger).
- Against: graphs on a touch screen "require much more concentration" than knobs (https://discourse.zynthian.org/t/new-adsr-envelope-widget/10269?page=3).
- Mixed: Sound On Sound found it "rarely quicker to sketch" an EQ than to place its bands (Pro-Q 4 review above).
- Sources are thin; nothing found on Gearspace or Reddit worth quoting.

What it means for the knobs:
- Every pick that lets one drag keeps the same settings as knobs or numbers beside the drawing, in step (Phase Plant, Twin 3, Ableton).
- Automation, MIDI learn and a controller act on those settings; nothing found says a dragged point is learnt or automated on its own.
- Fine steps by Shift (Twin 3, Pro-Q, Kilohearts, Serum); typing a value by a double-click on a point (Twin 3, Pro-Q).
- A small drawing loses most: points a few pixels apart, no touch, and no pick documents screen-reader access to its points; our knobs have it (WP12).

For CoolSynth, as proposals for later, not for the running releases:
- Envelope: worth adding on the modulator row's 340-wide picture only (times, sustain, the three curve bends), the knobs staying the settings; not on the Amp card's 68-wide screen; harmful on the chips, where a drag already means "drag onto a knob". Medium.
- Step Seq: already dragged in its bars; keep.
- Sample Start and Loop: worth it on a larger view, not on the card. Medium.
- Wavetable Position by a vertical drag on the screen: one product does it; not worth it. Small.
- Filter node: two of the picks; not worth it on a 68-wide screen. Medium.
- LFO, EQ, delay taps, shaper curves: not worth it; our shapes are fixed lists and our EQ three fixed shelves.

## The full inventory

The cards' screens (`Rack.cpp` `RackScreen`, `Screens.cpp`): the knob values only, read on the message thread when a setting changes; blank on an empty slot, pale on an off one, none on a narrow card.
- VA: `wave()`, shaping and reading; Shape and Pulse Width; real shapes, morphs not (fault).
- SVF: `filter()`, reading; Cutoff, Resonance, Mode, Morph, Character, Curve; real except the Clean HP (fault).
- Ladder: `filter()`, reading; Cutoff, Resonance, Mode; real BP, hand LP and HP (faults).
- Delay: `taps()`, shaping; Time or Division at the tempo, Feedback; real spacing, heights the square root of each echo's level.
- Reverb: `decay()`, shaping; Size; length linear (fault).
- Amp: `envelope()` of envelope 1 with the live dot `envelopeMark()`, shaping; times, sustain, curves; law wrong (fault).
- Notes: `dashes()`, a dash a voice of the Voices setting, up to 16; real count.
- FM4: `fm4Cycle()`, reading; algorithm, ratios, levels, feedback, waves, one cycle at C4; real.
- Wavetable: `wavetableFrame()` and `userFrame()`, reading; Table or the user's file, Position; real.
- Sample and Grain: `outlineOf()` with marks, reading; the recording, Start and the loop, or Position and Size; real once the recording is read, the page's picture until then.
- Folder: `folderCurve()`, reading; Drive, Symmetry, Mix; real.
- EQ: `eqResponse()`, reading; Low, Tilt, High; real, the engine's own shelves.
- Noise (Tone), FM2 (Index), String (Pick and Pick Position), Modal (Decay), Kick (Decay), TB-303 (Resonance), Chip (Duty), the three 808s (each voice's level): the page's picture moved by those; shaping.
- Crusher (Bits, Rate), Drive (Drive, Curve), Formant (Size), Comb (Feedback): shaping pictures of reading things (faults above).
- Drive effect (Amount), LoFi (Wow), Phaser (Depth), Flanger (Mix), Chorus (Depth), Compressor (Amount), Pump (Depth, Release), Grain (Spray), Room (Size), Pitch (Pitch, real ratio), Stutter (Grid): the page's picture moved by those; shaping.

The source strip and the modulator row (`Sources.cpp` `shapeOf`, `markOf`): the knob values, with live marks from the live record; a source nothing uses dim.
- Env 1 to 3, Global Env: `screens::envelope()` with a live dot; law wrong (fault).
- LFO 1 and 2, Global LFO 1 and 2: one cycle of the engine's exact shape (sine, triangle, saws, square, 16 steps) with a dot at the live phase; S&H and Smooth Random a line at the value.
- Step Seq: sixteen bars, the playing one lit, dragged in the row; steps past Length not shown as off (fault).
- Chaos, Drift, Velocity, Rel Velocity, Key, Random, Aftertouch, Mod Wheel, Pitch Bend, Expression: a line at the live value.
- The row's picture: the chip's, 340 by 92.

The rest of the panel:
- The glass (`PlayStrip.cpp` `BlockView`): each slot's real signal, two cycles of the lowest note, each trace scaled to its own peak; follows modulation by being the sound; flat when silent or empty.
- The OUT meter (`PlayStrip::Meter`): the main output's sample peak in dB, falling 20 dB in 1.7 s; misses most blocks (fault).
- The knobs' rings (`Rack::ringOf`, `Draw.cpp`): the two largest routings, abstract from the amount; the live arc and dot, real, from the live record.
- The Matrix: amount bars (abstract, -100 to 100 %) and curve marks (abstract).
- The Pitch and Mod strips: the wheels' real positions; the keys lit by the notes heard.
- The layer bars (Balance, Detune, Spread): the setting only.
- Count: 67 drawings, 38 card screens, 20 modulator pictures and 9 others; 28 real, 8 partly real (Ladder, Delay, the six envelope pictures), 31 abstract.

## What I could not check

- Nothing was run: the app, the MCP server and the meter's behaviour in real hosts are unseen; one existing picture (`panel-open-a.png`) shows the envelope's shoulder and the Ladder's peak as computed here.
- The 6581's level-dependent filter and the ladder's saturation: the drawings are the linear filters, as any response display.
- The FM4 cycle against a rendered note, the Grain's 4-second assumption for its marks, the Sample outline of a library instrument against its zones.
- Whether arp notes light the keys; colours and contrast.
- The references: the Serum 2, Pigments, Hive and Diva manuals are PDFs and were not opened; claims marked as snippets rest on a search result's text.
