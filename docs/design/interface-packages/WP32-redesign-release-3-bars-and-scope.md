# WP32: the redesign's third release, bars, scope and meters

The build drawing and engine specification of 0.10.2 (D496 part 4 B, D498, D491).
- A level bar along each chain chip's foot, dB from −48 to +6, a peak tick held a second, amber from −6 dB.
- One scope: the newest voice, synced to its pitch; the output of that voice by default, the chosen stage otherwise.
- A meter beside each of the four faders: Layer A, Layer B, Effects, Volume.
- The compressor's dot riding its curve (WP24 pick 3 A).
- The engine change behind them: read-only additions to the live record; the sound does not move by one sample.

Written overnight with the user asleep: at each fork the recommended option is taken and the others are kept below.

The drawing: `docs/design/mockups/coolsynth-redesign-r3.html`, served at `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-redesign-r3.html`.
- `?look=fresh` or `?look=ice`: the typical strip and the compressor card at true size.
- `?state=<name>`: one state, both looks; `?state=all&look=fresh` (or ice) every state.
- The names are chips, crowded, scope-output, scope-stage, scope-pitched, scope-noise, scope-sample, scope-effect, scope-rest, faders-rest, faders-moving, faders-clip, hint, compressor.
- `?fork=1` and `?fork=2`: one fork's options only.
- `window.__test()` returns `{ ok, fails }`: text overlapping text, text cut off, text under 4.5 to 1, signs under 3 to 1 against what they are drawn on, a hard chip without its notch, a silent chip without its word or dotted bar, a red clip without "Clip", a panel not at true size. It reports ok on the whole page and on every view above.

The pictures, 1300 wide, in `docs/design/mockups/`:
- `coolsynth-redesign-r3-fresh.png` and `coolsynth-redesign-r3-ice.png`: the typical strip.
- `coolsynth-redesign-r3-states-fresh.png` and `coolsynth-redesign-r3-states-ice.png`: every state.
- `coolsynth-redesign-r3-fork1.png` and `coolsynth-redesign-r3-fork2.png`: the two forks.

Palettes, type and every place on the strip are WP29's; this package changes only what 0.10.2 adds.

## What is there today

The engine publishes one live record per block, `LiveFrame` (`external/coolsynth-engine/src/synth/v3/LiveTap.h`, 6356 bytes), through a seqlock; the panel reads it 30 times a second (`Board::frame`).
- Per layer: the voice count, the layer's peak after its inserts and before its level, 13 traces (G1 to G3, P1 to P3, Amp, I1 to I6).
- Master: six effect traces, the unit's peak into the sum, the output's peak after the soft clip, and a clip flag.
- A trace is all voices summed after the Amp, two cycles of the lowest held note in 128 points scaled to its own peak (`LiveTrace.h`), snapshotted 60 times a second.

What is missing for 0.10.2:
- No level per stage: a trace is scaled to its own peak, so it carries no level.
- No level after a layer's fader, and none for the effects' wet bus.
- No single voice: every trace sums all voices, synced to the lowest note.
- The compressor's detector is private to `Compressor.cpp`.
- 128 points over two cycles alias on low notes (D491).

## The engine specification

Everything below is read only: it reads samples the engine already computes and writes them to memory nobody else reads.
No sample of the sound is changed, no order of a float operation, no branch the sound takes.
The engine is built without fast-math (`CoolSynthFlags.cmake`: MSVC `/O2` precise, clang `-O3`), so a new read beside an old computation cannot change the old one's result.

### The record grows at its end

Two blocks are appended after `masterTraces` in `LiveFrame`, so every existing field keeps its offset.
- `static_assert(offsetof(LiveFrame, ...))` for each old field's offset and for the two new ones; `sizeof(LiveFrame)` goes from 6356 to 6984.
- The app's `LiveState` reads the old fields by name and needs no change for them.

`LiveMeters meters`, 224 bytes, 56 floats, all linear peaks (absolute sample values), the largest since the panel last took the record.
- `layerStage[2][13]`: per layer, G1 G2 G3 P1 P2 P3 Amp I1 to I6, in the order of the traces.
  - G1 to P3: each voice on its own, before the Amp (fork 1 A); the largest of any voice; voice units at the voice's rate, the larger side.
  - Amp and I1 to I6: the layer's bus at the host's rate after the stage, all voices, the larger side; Amp is after `voiceHeadroom`, so it reads in the bus's own units, where 1.0 is 0 dBFS.
- `layerFader[2][2]`: per layer, left and right after the layer's level, pan and effects share, wet and dry together, as the layer reaches the sum; computed with copies of the mix ramps' values the block already uses.
- `masterStage[6]`: the master bus after F1 to F6, the larger side.
- `effects[2]`: the master effects' wet bus after F6, before the dry part joins and before the master gain; this is the Effects fader's meter.
- `compressorIn[2][6]` and `masterCompressorIn[6]`: the compressor detector's largest input per insert slot and per master slot, 0 where the slot is not a compressor (18 floats, 72 bytes; D491 said 48, which miscounted the slots).

`LiveScope scope`, 404 bytes, written only in the blocks that snapshot traces (60 a second).
- `int32 stage`: the stage code actually shown (see below).
- `int32 note`: the newest voice's MIDI note, −1 when there is none.
- `float hz`: the frequency the window is synced to, 0 when it runs free.
- `float peak`: the window's largest absolute sample, linear.
- `int32 who`: 0 nothing playing, 1 the newest voice, 2 all voices (a bus stage).
- `int8 minMax[2 × 192]`: 192 columns, each the smallest and largest sample in its slice, −127 to 127 of max(peak, 0.001); 192 is the scope box's inner width (200 less two 4-pixel margins), so one column is one pixel.
- Min and max per column end the low-note aliasing D491 left for the engine: a 40 Hz note's two cycles at 48 kHz are 2400 samples, and every one of them lands in a column.

`LiveTap` gains two atomics, beside `wantedFlag`.
- `std::atomic<std::int32_t> scopeAsk`: the panel writes what it wants scoped; the engine reads it once per block, relaxed.
  - Codes: −1 the default (the newest voice after its Amp in the layer in view); layer × 16 + 0 to 12 for G1 to I6; 32 + 0 to 5 for F1 to F6; 48 for the main output.
  - The layer in view rides in bits 8 and up, for the default.
- `std::atomic<std::uint64_t> taken`: `read()` stores the sequence it copied after a good copy (release); the writer, at the start of a block, compares it with its own sequence (acquire) and clears its held meters when they match.
  - The held meters live in a `SoundUnit` member, not in `liveFrame` (which is cleared each block), and are copied into the record at publish.
  - They are also cleared when live turns on, so a window opening never shows an old peak.
  - So a one-block spike between two reads at 30 a second is held until the panel has it.

`publish(frame, withTraces)` gets a third skip range: the scope block is copied only with the traces, as they are today.
- Every block then copies 56 more words for the meters; the traces' blocks 101 more for the scope.

### Where each value is written

Voice stages G1 to P3, in `Voice::renderPiece` (`Voice.cpp`).
- `VoiceGlobals` gains `float* stagePeaks` (six floats) and `float* scope` plus `int scopeStage`; both null unless live is wanted, `scope` set only for the newest voice.
- After each generator is summed, a separate loop under `if (globals.stagePeaks)` takes the largest |sample × level| on each side, with the same ramp formula the sum uses (`from + step × (s + 1)`), so the value is what was added, not a second guess.
- After each processor's `process(mixL, mixR, n, params)`, the same check takes the largest |mixL| and |mixR|.
- The existing loops are not touched; the new loops sit beside them and only read.
- `Part` keeps `stagePeaks[16][6]`, one row per voice, and after each span merges the largest into the unit's held `layerStage` (G1 to P3).

Amp, in `Part` at the host rate, after `voiceHeadroom` and the decimation: the bus's larger side, into `layerStage[l][6]`.

Inserts I1 to I6 and the master F1 to F6, in `SoundUnit::render`, after each slot's `process`: the larger side of the slot's output, into `layerStage[l][7 + i]` or `masterStage[i]`.

The layer faders and the effects bus, in `SoundUnit::render`, where the wet and dry parts are formed from the layer's gains (`gainsFor`, the `mixRamps`).
- The meter runs its own small loop over the samples the render already wrote, with the same ramp values, and keeps the largest; the render's own arithmetic is not reordered.
- `effects` is read after F6 on the wet bus, before the dry joins.

The compressor, in `Compressor.cpp`.
- The sample loop becomes `template <bool meter>`; `process` calls `processImpl<true>` only when `setMetering(true)` was set, otherwise `processImpl<false>`, the loop the sound runs today with no added instruction.
- With metering on, the loop keeps `blockDetector = max(blockDetector, detector)` of the linked peak it already computes.
- `GlobalFxRack` and `InsertSlot` pass `setMetering(bool)` down and offer `takeCompressorPeak()`, read and cleared after each slot; this works across `runInSteps` pieces.

The output: unchanged; the Volume meter keeps today's path (`outputPeakLeft/Right`, `outputClipped`, the app's `holdOutput`).

### Rate and cost

Measured today: filling the record costs 20.4 µs a block with every slot filled (DECISIONS_LOG, the cost test); one stage's peak was estimated at a few hundred ns to 2 µs (WP28).

Estimates for the additions, to be measured by the cost test:
- Voice stages: one compare per sample per side per stage, at the voice's rate; 16 voices, 3 generators and 3 processors, 128 samples, 2× oversampling, is about 37 000 compares, about 2 to 8 µs a block.
- The bus stages, faders and effects bus: 15 stages per unit, 256 samples, about 1 to 2 µs.
- The compressor: one max per sample per compressor in use.
- The scope: one ring write per host sample for one voice, plus a 192-column scan 60 times a second.
- The publish: 56 words a block, 101 more in the traces' blocks.

Zero when not wanted.
- `wantedFlag` is read once per block, as today; when it is off, `stagePeaks` and `scope` stay null, the compressor stays in `processImpl<false>`, and no meter loop runs.
- The only cost left is the null check per piece, a few branches a block.
- The live window closed, the plug-in in a session not shown, a render: all take this path; `CoolSynthRender` renders with the tap not wanted.

Memory: the record 628 bytes more per `SoundUnit`, the scope ring (0.1 s at the host rate, stereo mean as one channel, 32 KB at 96 kHz) per `Part`, sized in `prepare`; nothing is allocated on the audio thread.

### The newest voice

The newest voice is the active voice with the highest `state[i].order` in `Part`, chosen again at each `renderSpan`, so a note-on inside a block moves the scope from that sample.
- A unison note's voices share one order: the newest voice is the whole stack, summed, synced to the note's centre pitch (each voice's pitch less its own `detuneCents`); the detuned copies drift against it, which is what is heard.
- A released voice stays the newest until a newer note starts: the release tail is drawn as it fades.
- A stolen voice starts its new note with a newer order, so the scope moves to it; the stolen note's fade is not drawn.
- Legato and glide continue the same voice and the same order: the window follows the pitch as it glides.
- When the newest voice or the asked stage changes, the scope ring restarts and the record keeps the previous picture until two cycles are written, so the box never shows a half window.

### What the scope is synced to

The window is two periods long, as today's traces; the sync is to the voice's own pitch, not to the lowest note held.
- A generator stage (G1 to G3): that generator's own `frequencyHz` from `beginCell`, which already holds the note, key tracking, its octave, semitone and fine, glide, bend, drift and the matrix's pitch per cell; a sync hard to a fixed pitch with key tracking off stays at its fixed pitch.
- A processor stage and the Amp: the lowest `frequencyHz` among that voice's generators that are on, above zero level, key-tracked and pitched.
- Unpitched generators run free: Noise, Kick, the 808 drums, metal and snare-clap (`generatorType` 2, 11, 13, 14, 15).
- A Sample: synced to the note's pitch; a tuned recording stands still; a loop or a drum hit, whose pitch the engine does not know, moves like noise, which is honest.
- Free running: the newest 10 ms of the voice, `hz` 0, the head says "free-running".
- A bus stage (an effect, "→ Out"): all voices (fork 2 A), synced to the newest voice's Amp pitch in the layer in view, or the other layer's when it has none.
- The trigger is locked to the period: the next window starts at the last start plus a whole number of periods, moved to the nearest rising zero crossing within a quarter period; so vibrato, pitch modulation and glide move the window with the pitch, and a noisy crossing cannot make it jump.
- The picture is scaled to max(peak, −60 dB), so a fading tail shrinks rather than growing to fill the box.

### Thread safety

- The record stays one seqlock: one writer (the audio thread at the end of the block), the reader retries up to three times, as today.
- `scopeAsk` and `wantedFlag` are read once per block, relaxed; a change takes effect at the next block.
- `taken` pairs a release store in `read()` with an acquire load in the writer; a lost race only keeps a peak one read longer.
- Where units render on worker threads, each touches only its own held meters and its own `liveFrame`; nothing is shared between units until the engine's publish.
- No lock, no allocation, no system call on the audio thread.

### What the other two products see

CoolSynth808 builds `EngineV3 engine { EngineShape::singleLayer() }` and never calls `setLiveTap`.
- Every new loop is behind the wanted flag, so none runs; the compressor is not in its rack and would run `processImpl<false>`.
- It sees only memory: 628 bytes more per sound unit and the scope ring per part.
- It includes `SoundUnit.h`, `Voice.h` and `EngineV3.h`; the new members are additive and nothing it calls changes signature.

CoolSynth303 uses `Tb303Voice`, `DriveProcessor`, `GlobalDelay` and the shapers directly, not `EngineV3`, `SoundUnit` or `Part`; it includes `Voice.h` only for its types.
- `VoiceGlobals` grows by three members with null defaults; the 303 does not construct it.

Neither product names `LiveTap` or `LiveFrame` (grep over both checkouts finds nothing); the only readers are this app's `LiveState`, `Board`, `PlayStrip`, `Rack`, `Sources` and the engine's own tests.

The proof for both: the submodule pointer moves only after the engine's own tests pass, and the builder runs each product's test program against the new engine before pushing (see the builder's list).

### The engine tests

In `external/coolsynth-engine/tests/V3LiveTapTests.cpp` and its cost test.

The sound unchanged, bit for bit.
- The existing test (no tap, a tap not wanted, a tap wanted, 200 blocks of a moving sound) is extended with the tap wanted and the scope asked for each kind of stage in turn (a generator, a processor, the Amp, an insert, a master effect, the output), a compressor in an insert and in the master, unison, glide and a stolen voice.
- Each run's output must equal the no-tap run's, sample for sample.

Known levels through a known chain, each stage within 0.5 dB.
- One layer: VA 1 a sine (or a square, whichever shape has an exactly known peak) at level 0.5, centred, the Ladder wide open with its drive at 0 dB, the Amp's sustain at 1 with no velocity scaling, one insert with a known gain (a Utility or an EQ at a set gain), one master effect off.
- Expected values from the formulas: the generator's peak per side (pan law 0.707 at centre), the Ladder's output, the Amp's bus after `voiceHeadroom` 0.5, the insert's gain, the layer fader's level and the effects share, the effects bus with the master effect's mix.
- Each `layerStage`, `layerFader`, `masterStage` and `effects` value within 0.5 dB of the expected one after 50 blocks.

A short peak is caught.
- A one-block spike (a note-on into a fast attack, or a step in a sample) between two reads 1600 samples apart: the next read carries it, the read after it does not.

The scope.
- A steady saw: the column of the rising edge moves by no more than one column between 20 snapshots.
- A glide from C3 to C4: `hz` follows within 1 % at each snapshot, and the edge stays within two columns.
- Noise: `hz` 0 and `who` 1.
- An effect asked: `who` 2.
- Nothing playing: `note` −1, `who` 0.
- A new note: the previous picture stays until two cycles of the new one are written.

The compressor.
- A sine at −6 dBFS into an insert compressor: `compressorIn` reads −6 dB within 0.1 dB; the slot after a non-compressor reads 0.

The cost.
- `V3LiveTapCostTests` (48 kHz, 128-sample blocks, turns of 70 blocks, trimmed mean) gains a case with every slot filled, 16 voices, three generators and processors each, two compressors and the scope on a processor: the added time under 10 µs a block, and the not-wanted case within the noise of today's.

The record.
- `offsetof` asserts for every old field; the new size; a reader that never sees a half-written record still passes with the larger record.

Whole renders.
- `CoolSynthRender` gains `--live`: the tap wanted, the scope asked for each stage in turn every 20 blocks.
- A fixed set of 24 factory sounds, at least one each of a VA, wavetable, FM, sample, noise, string or modal, 303, 808 drum, a compressor in an insert, one in the master, unison, glide, a pad of 14 voices; `--raw` renders before the change and after it, with and without `--live`, all equal byte for byte.
- Then the "Sound runs" workflow on GitHub over the whole bank, green, before the tag (D498).

## The clipping map

From the code: the signal is float from the generators to the output; nothing hard-clamps audio; `scrubBroken` only replaces a NaN or an infinity.

Where the sound bends by design, not an error:
- The Ladder's and the SVF's drive: tanh(x × 0.25 × drive) normalised (`kDriveHeadroom` 0.25); at 0 dB drive a full-scale input of 1.0 bends under 2 %, 2.0 by 0.68 dB, 4.0 by 2.4 dB; their state lines saturate inside as well (the SVF 4 tanh(v / 4)).
- The Drive processor: Soft, Hard and Tube, peak-normalised, headroom 0.25, 12 dB of drive by default.
- The Drive effect: tanh(x × pre) / tanh(pre), pre at least 1; at 0.5 in it already bends about 7 %.
- The Delay's feedback (tanh), the Pitch effect's feedback (the soft clip), the modern effects' line (tanh), the Comb's feedback.

The only real clip: the output's soft clip in `EngineV3` (`softClip`): straight to 0.8 (−1.94 dBFS), a tanh knee above, never past 1.0; `outputClipped` counts samples past 0.8.

So red appears only on the Volume fader's meter; everything else that is hot is amber, "driving the next stage hard".

## The reference levels

Two scales, one per kind of stage; all numbers are starting points for the builder to tune on rendered factory sounds.

Voice stages, G1 to P3, in voice units.
- 0 dB on the bar is 2.0 a side: 6 dB above 1.0, the full scale the Ladder, SVF and Drive processor are designed around.
- Amber from −6 dB, that is from 1.0: where the filters' drive stops being nearly clean (the 2 % above).
- A default VA (level 0.8, centred, a saw) reads about −11 dB: green, in the middle of the bar.
- Two saws at full level into P1 reach −3 dB: amber, as the filter then really bends.

Bus stages, the Amp on, the effects, the master, the faders: dBFS, 0 dB = 1.0.
- Amber from −6 dBFS: the Drive effect already bends about 7 % at 0.5, and the output's knee is 4 dB above.
- Over 0 dBFS (a layer or the effects): an amber triangle over the meter; no red, because nothing clips there.

Per voice against the summed bus.
- A 14-voice pad and a mono bass of the same patch read the same on G1 to P3, the loudest voice, as each voice's filter sees it (fork 1 A).
- From the Amp on, the pad reads hotter: about +11 dB for 14 voices not in phase; the bass's Amp about −11 dBFS, the pad's about 0 dBFS, amber, which is true: the effects get it that hot.

The tuning target for the builder, measured from renders: a default single oscillator green; two full-level oscillators amber at P1; amber on no more than about a quarter of the factory sounds' voice stages while a typical chord plays; if more, move the voice scale's 0 dB, not the −6 dB rule.

Measured in 0.10.2 (the "Levels (0.10.2)" test: 209 factory sounds, C3 E3 G3 C4 at velocity 100, about half a second each); nothing moved, the voice scale's 0 dB stays 2.0.
- A default VA saw at level 0.8: −11.0 dB at G1 and P1, green; two VA saws at level 1: −3.4 dB at P1, amber.
- Voice stages amber in 33 of the 533 that play (6.2 %): G1 9 of 204, G2 1 of 87, G3 0 of 11, P1 15 of 144, P2 7 of 46, P3 1 of 10. A 0 dB of 1.46 would put the −6 dB line at their 75th percentile.
- The bus stages are amber far more often: the Amp 128 of 209, the inserts 103 of 157, the master effects 11 of 19, the effects bus 36 of 209, the faders 38 of 209, the output 32 of 209. Left as it is and parked in TODO item 66: a chord's bus is that hot.

## The drawing's measures

Pixels at 100 %, on WP29's strip (y 52 to 164; the chain from x 44; the scope at x 624, 200 wide).

The chip (40 high):
- Name at y 5, 14 high (600 11 Archivo SemiCondensed); second line at y 19, 12 high (500 10 Plex Mono); the bar at y 33, 4 high, from x 6 to the width less 6, round 1.
- The scale −48 to +6 dB, straight in dB; −6 dB sits at 77.8 % of the bar.
- The track `barTrack`; from −6 dB on, the track tinted with 22 % amber over the well, and a 1 × 6 mark at −6 (y 32) in the well's dim ink.
- The fill in the section's colour up to −6, amber beyond it.
- Hard: a 2 × 8 amber notch at the fill's end (y 31 to 39), standing out of the bar, so hard is told by shape and place, not by colour alone (Fresh's filter yellow and the amber are close).
- The peak tick: 2 × 4 in the well's ink, held 1 s, then falling with the bar.
- Silent (notes playing, the stage under −60 dB for half a second): the name and second line in the dim ink, the second line reads "Silent", the bar empty.
- At rest (nothing playing): the track only.
- The chip's width is at least the width of "Silent" plus 16 (52), so the word never cuts; the crowded rule uses the new widths.
- Never red on a chip.

The crowded chain's short chip (26 high): name at y 3, 14 high; the bar at y 19, 3 high, from x 4; the notch 2 × 6 at y 18; the tick 2 × 3; silent is the bar drawn dotted in the dim ink (there is no second line).

The scope:
- Head at y 64, 14 high: "Scope · A · Ladder" (128 wide) and at the right "Newest voice" or "All voices" (72 wide).
- The box at y 80, 200 × 72, the well, round 6; the trace 1.3 wide in the stage's colour, one column a pixel, each column from its min to its max joined to the next; a dotted centre line in the dim ink.
- Under the box at y 153, 11 high: the note and its frequency in Plex at the left ("E4 · 329.6 Hz", "on E4 · 329.6 Hz" for all voices, "E4 · no pitch"), "synced to its pitch" or "free-running" at the right.
- Nothing playing: a flat line, "Play a note" in the box, "No note" under it.

The four faders' meters (beside the track at cx):
- Two columns at cx + 7 and cx + 11, 3 wide, from ty + 6 to ty + 64: −60 to 0 dB straight in dB, one pixel about one dB.
- The fill in `mFill` up to −6, amber above; a 3 × 1 mark at −6 dB beside the right column in the ink, so amber's start is shown by place.
- The peak tick 3 × 1.5 in `mTick`, held 1 s, on all four.
- The top cell at ty, 7 × 4: on Volume a rectangle, red and "Clip" in place of the value for 1.5 s when the output passed the knee (WP29); on Layer A, Layer B and Effects a triangle, filled amber over 0 dBFS, hollow otherwise.
- The OUT meter's ten uneven cells become the same straight scale, and its amber moves from −3 to −6 dB, so the four meters read alike.

The compressor's screen (68 × 70 in the card, the well):
- Input −48 to 0 dB across, output up, a faint 1:1 diagonal, the curve 1.6 wide in the effects colour, before the make-up gain, from the same `computeGainReductionDb` the sound uses.
- The dot: radius 3, the well's ink, a 1.5 ring of the well, at (input peak, curve(input peak)), riding the curve; no dot at rest.

The hint line, pointing at a chip: its level, its peak, what follows it and whether that bends.
- "Ladder: −9 dB a voice, peak −7 dB. Goes on to the Amp; nothing after it bends."
- "Ladder: −3 dB a voice, peak −1 dB: hot. Goes on to the Amp and LoFi; nothing after it bends, so it is heard as the Ladder's own drive."
- "Compressor: input peak −4 dB, turned down 3.7 dB (Amount 40 %: threshold −9.6 dB, ratio 3:1)."

### The colours added

Fresh: `barTrack` #262a31, `barAmber` #ffb35c, `tick` #e9e6df, `mark` #a3a5aa, `mTrack` #3a3f48, `mFill` #5fd0c0, `mAmber` #ffb35c, `mTick` #e9e6df.

Ice: `barTrack` #2a343d, `barAmber` #ffb35c (on the dark well), `tick` #dfe7eb, `mark` #9fb0ba, `mTrack` #2b3740, `mFill` #7fd4ff, `mAmber` #ffb35c (on the dark column), `mTick` #ffffff; the "over" triangle on the pale plate takes Ice's amber #8a4400.

The signs measured on the page, the lowest of each, Fresh then Ice:
- The bar's fill on its track: 5.69 and 3.74 (Ice's source pink is the lowest); the amber past −6 on its tinted zone: 6.76 and 6.05; the notch on the chip: 5.88 and 5.61; the peak tick on the track: 9.61 and 8.56; the −6 mark in the track: 5.84 and 5.67.
- The meter's fill on its column: 5.68 and 7.41; amber on the column: 5.97 and 6.88; the peak tick: 8.49 and 12.19; the −6 mark on the plate: 13.82 and 8.94; the clip cell: 6.12 and 5.20; the over triangle: 9.73 and 4.41.
- The scope's trace on the well: 7.53 and 5.14 at the lowest (a source); the compressor's curve 8.54 and 9.01, its dot 15.29 and 13.89.
- WP28's two Ice failures (amber on the grey fill, the tick at 2.24) are gone: the bars sit on the dark well in both looks.

### What redraws each frame

The live pass runs 30 times a second (`Board::frame`), within WP10's 3 ms.
- Only what moved: a chip's bar region (its 4-pixel strip) when the bar or tick moved a pixel or a state changed; the scope's box (192 columns); the four meters' columns; the compressor's dot if its card is in view; the hint line while pointing at a chip.
- Not the names, the plates, the thumbs, the cards.
- 24 chips at most change on a frame; each repaint is a strip of 4 × width pixels.
- The builder measures it with `PanelLiveTests`' frame-time test (175 %, the software renderer) against 3 ms.

## Settled details, with the reasons

The scope's default, with nothing chosen, is the newest voice after its Amp, in the layer in view: "the output" of a synth in the sense the user hears one note; head "Scope · A · Amp", "Newest voice".
- Once that voice has ended while a delay or reverb is still heard, the default shows the main output until the tail is silent (below -80 dB); head "Scope · Output", "Tail". A new note takes it back (D563, after Folded Dusk's reverb outlasted the picture by 3 s).
- The main output itself is one click away on "→ Out" (fork 2 A).

The bar replaces nothing: the chip keeps its second line (Ladder's mode, VA's shape, "Missing") and the bar goes under it.
- WP29 put the bar in the second line's place; measured, the second line carries the only words that tell two Ladders or two VAs apart, and 40 high holds both with the bar at y 33.

The Amp chip's bar is the layer's bus while the default scope is one voice after the Amp: the bar answers "how hot is what reaches the effects", the scope "what does one note look like".

Amber is "driving the next stage hard", never an error; red is only where signal really clips, the output past the knee.

Hard is told three ways: amber, the notch standing out of the bar, and the place beyond the −6 mark; silent by the word or the dotted bar; clip by "Clip"; over by the triangle's shape.

The peak tick holds 1 s on every bar and meter; the clip holds 1.5 s, as today.

The meters fall as today's (20 dB in 1.7 s), and the bars fall the same way, so a chip and its fader agree.

The scale −48 to +6 on chips leaves room above 0 for voice stages that legitimately run hot; the meters' −60 to 0 is the faders' own, as today's OUT meter.

The scope's picture stands still on a steady note: synced to the voice's pitch, two cycles, the edge locked by period (WP28 Part 4 B, Bitwig's Grid scope as the model).

The MCP server reads every new part.
- `read_screen` on `chain.A.G1` adds level, peak and state (rest, lit, hard, silent); on `scope` the stage, who, note, frequency and synced or free; on `fader.layerA`, `.layerB`, `.effects`, `.volume` the meter's level, peak and over or clip; on the compressor's card the input peak and the reduction.
- `screenshot` and `click` as for every part; a sound output is already there.

## The forks

Two, recommended first, the recommended taken.

### Fork 1: what a source's or a filter's bar measures

Picture: `docs/design/mockups/coolsynth-redesign-r3-fork1.png` (`?fork=1`).

The question: today the strip's traces draw each source and filter as all voices summed after the Amp's envelope; should a bar show that, or each voice on its own before the Amp, which is what the next stage is driven by?

A, recommended and taken: each voice on its own, before the Amp, the loudest voice; from the Amp chip on, the bus of all voices.
- Context: Bitwig's Grid scope offers the last voice played or the sum of all voices, per voice by choice (https://bitwig.com/userguide/latest/grid_modules); Phase Plant processes its lanes per voice and draws generators per voice (https://kilohearts.com/docs/phase_plant); FabFilter meters read above 0 dBFS because their insides have headroom (https://www.fabfilter.com/help/pro-c/using/displays).
- Consequence: a pad and a bass of the same patch read the same on the sources and filters; amber there means a filter or shaper is really pushed; bars do not fall with the release, they show the voice as it enters the Amp.
- Side effects: the engine keeps a peak per voice per stage (the 2 to 8 µs above); the chain changes scale at the Amp chip, which the hint line names ("a voice" against "dBFS").

B: all voices summed, as heard, after the Amp's envelope, as today's traces.
- Context: today's glass; most synths' output meters are summed.
- Consequence: one scale along the whole chain; a chord reads up to about 9 dB hotter than one note (8 voices).
- Side effects: a source can be amber while no filter is driven harder; every bar falls in the release; amber no longer means "the next stage bends".

### Fork 2: what the scope shows when an effect is chosen

Picture: `docs/design/mockups/coolsynth-redesign-r3-fork2.png` (`?fork=2`).

The question: an effect works on all voices together, so the newest voice alone does not exist there; today a click on an effect opens its card; does it also choose the effect for the scope?

A, recommended and taken: the effect's output, all voices, framed on the newest voice's pitch; "All voices" in the scope's head; "→ Out" chooses the main output the same way.
- Context: Bitwig's scope offers the sum of all voices (https://bitwig.com/userguide/latest/grid_modules); Hive's scope views the audio output (https://u-he.com/products/hive/); Pro-L 2 shows the whole output's level and waveform (https://fabfilter.com/help/pro-l/using/metering).
- Consequence: every chip chooses the scope the same way; the chorus's or delay's effect is seen; a chord is busy there, one note clean.
- Side effects: the engine scopes a bus as well as a voice (the same ring, fed at the host rate); the head must say who is shown.

B: effects are not scoped; a click on an effect chooses only its card, and the scope stays on the newest voice.
- Context: the scope stays a single-voice tool, as Phase Plant's per-generator views.
- Consequence: the scope is always one clean cycle.
- Side effects: an effect's change to the waveform is seen only on its card's screen; the chips no longer all behave the same.

## The builder's list

0.10.2 in six bundles, in this order; one build, test run and commit each; the engine first because every app bundle reads its record.
Each app bundle adds its parts to the MCP server and its states to the PanelSnapshot test, in both looks.

Bundle 1: the engine, in the submodule.
- `LiveMeters`, `LiveScope`, `scopeAsk`, `taken`, the third skip range; the voice, bus, fader, effects and compressor meters; the newest voice and the scope's sync; `CoolSynthRender --live`.
- Proof: the engine's tests above (bit for bit with every scope stage and compressors, known levels within 0.5 dB, the short peak, the scope, the compressor, the cost under 10 µs, the record's offsets); the 24 sounds' `--raw` renders equal before and after; CoolSynth808's and CoolSynth303's test programs green against the new engine.
- Then: pushed in the submodule; the pointer committed in CoolSynth with the app still building (the old fields unchanged).

Bundle 2: the chips' bars and the hint line.
- The bar, its track, the −6 mark, amber, the notch, the peak tick, silent, rest; the crowded short chips; the widths with "Silent"; the hint line's words; `LiveState` reading the meters and clearing on `taken`.
- MCP: `read_screen` on `chain.*` with level, peak and state.
- Proof: snapshots of chips, crowded and hint in both looks; a contrast test of every new pair at 3 to 1; a `PanelLiveTests` case with a known sound reading the right state per chip.

Bundle 3: the scope.
- `scopeAsk` from the chosen chip, the layer in view and "→ Out"; the head, the box at 192 columns, the note line, "Play a note".
- MCP: `scope` reads stage, who, note, frequency and synced or free.
- Proof: snapshots of output, stage, pitched, noise, sample, effect and rest; a test that the rising edge stays within two columns over a second of a held note through the panel.

Bundle 4: the four faders' meters.
- The columns, −6 mark, peak ticks, triangles, Volume's clip and "Clip"; the OUT meter's straight scale and amber at −6.
- MCP: `fader.*` read level, peak, over or clip; `meter.out` stays.
- Proof: snapshots at rest, moving and clip; the clip held 1.5 s; a layer over 0 dBFS lights its triangle and nothing red.

Bundle 5: the compressor's dot.
- The curve from the engine's function, the dot from `compressorIn`, no dot at rest.
- MCP: the compressor card's `read_screen` gives the input peak and the reduction.
- Proof: snapshots at rest, under and over the knee; the dot's height equals the curve's output at its input within a pixel.

Bundle 6: the frame time and the docs.
- `PanelLiveTests`' frame-time test with all of it live, under 3 ms; the reference levels tuned on renders of the factory bank (amber on at most about a quarter of voice stages), the numbers written back here.
- The docs: `docs/interface-v3.md` (bars, scope, meters, dot), a line in the architecture doc for the record's new blocks, the README's picture.

Before the tag: the "Sound runs" workflow on GitHub over the whole bank, green (D498).

## What I could not check

- The cost figures are estimates; the builder's cost test in bundle 1 measures them, and if the voice meters pass 10 µs a block the lead decides between measuring every second sample and keeping them.
- The bit-for-bit claim rests on reading the code; bundle 1's extended test and the 24 renders prove it, and the "Sound runs" workflow over the whole bank before the tag.
- The reference levels come from the code's constants, not from rendered sounds; bundle 6 tunes them on the factory bank and writes the numbers here.
- How the scope's sync behaves on very fast pitch modulation (FM-like vibrato above 20 Hz) and on wide unison was reasoned, not seen; bundle 3's test with vibrato and an 8-voice unison shows it, and the lead looks at the snapshot.
- Whether 808's and 303's builds take the changed headers without a warning: the builder builds both against the new engine in bundle 1.
- Serum 2's scope, Pigments' meters and FabFilter Twin 3's metering were not confirmed from a free source (a forum says Twin 3 has no in and out meters); none is cited for a fork. Whoever wants them in the record reads their manuals' free pages.
- The drawing measures text with the browser's metrics; JUCE's may differ by a pixel. The snapshot test's text-fit check in bundle 2 finds a cut "Silent" or note line.
- The frame time is estimated from what redraws; bundle 6 measures it.
