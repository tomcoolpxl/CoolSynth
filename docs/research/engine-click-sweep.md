# Engine click sweep: every block through the situations that click

The user's rule since the Folded Reese crackle: the engine must never click or crackle on its own; a click may only come from a sound's own extreme settings.
This paper plays every block of the engine through the situations in which synth engines usually click, and lists what does.
It measures; `engine-click-audit.md` reads the code, and its asks are measured here where the renderer can drive them.
No engine, app, bank or sound was changed.

## What was measured, and with what

The build: the renderer copy `build/sound-study/CoolSynthRender.exe` (MD5 b12a2964fb49abd3b2641be06683cebb, file time 2026-12-04 11:11), the engine as it was before today's fixes (the re-attack fix, the D426 DC blockers).
- Faults those fixes target (the crackle paper's group A, a sounding voice restarted) are counted once below and not investigated again.
- Every render is raw float, 48 kHz, blocks of 256 (other sizes and rates where said), one at a time with `COOLSYNTH_SAMPLE_MEMORY_MB=2048`; the scripts and every render are in `build/click-sweep/` (not committed).
- About 1,330 matrix and confirming renders and 1,813 bank-pass renders.
- Some sample renders wrote their whole file and then hung on exit; the harness ends such a process after 20 s with the file complete (`hangs.txt` lists them); four grand renders were refused as silent ("not installed") while another agent's renderer was loading samples, and were rendered again.

Two measures, both on the mono sum.
- The crackle detector (`build/crackle/detect.py`, copied unchanged): a step counts as a click when its loudest millisecond above 3 kHz stands 20 dB over the sound's own high band, has fallen 15 dB 2 to 8 ms later and reaches -90 dBFS; plus full-scale runs, dropouts (exact zeros cut out of sound) and bursts above 15 kHz.
- For pure tones, a stricter one: any millisecond whose high band (above 3 kHz) stands 15 dB over the median of its own surroundings (50 ms either side) and reaches -110 dBFS, with no tail test. A sine below 1 kHz has nothing up there, so any step shows.
- Sizes below are the loudest millisecond above 3 kHz in dBFS, with the tone's own peak level beside it where it matters.
- Each fault was labelled by what it follows: a note from silence, a new voice beside sounding ones, the same key struck again, a mono or legato restart, a pitch change under a held key, a steal, a key-up, a controller move, or nothing (inside a note).

The plain sounds: one generator, Processor 1 off or the one block under test, no effects, env1 attack 0.5 ms and release 1 ms (the shortest) or the default 2 ms and 300 ms.
- The tone for effects: a VA sine with a 100 ms attack and 300 ms release, so the source itself stays under -95 dBFS above 3 kHz; A3 held, E4 joining, A2 after, at three levels (peaks -37, -17 and -7 dBFS), then 6 s of tail to silence.

## What the renderer can drive

`tools/RenderPreset.cpp` and its flags, read for this sweep.
- Notes with start, length and velocity, so overlaps, gaps, repeated keys, chords and more notes than voices; all in any mode the bank text sets (poly, mono, legato, unison, kit), with glide.
- Controller changes at any time: CC 1 (wheel), CC 11 (expression pedal), CC 64 (sustain), CC 120, 121 and 123; each lands at the start of its block, not its sample.
- A pitch bend held from the start (`--tune`), not moved.
- Sample rate (`--rate`, 22.05 to 192 kHz) and block size (`--block`, 16 to 4096).
- Tempo only through the bank text (`arp = off tempo=N`), fixed for the render; no transport, so no host loop or locate.
- Macros only by rewriting a sound's `src=macroN` to `src=expression` and sweeping CC 11 (as the earlier agents did); a macro parameter itself cannot be automated.
- Earlier sounds played before the one under test (`--history`), but no sound change while notes sound.

What it cannot drive, so these go to the engine's own test program:
- Host automation of a single parameter (a knob, a sustain or a mode moved mid-note), a slot switched on, off or to another type mid-note, a layer's level, pan, solo or mute moved.
- A sound loaded while notes sound, four quick preset changes, Stop, the host's bypass.
- Pressure (channel or poly), MPE, a moving pitch bend, a transport start, loop or locate, a tempo change mid-render.
- Blocks under 16 samples and a host's uneven block lengths.

## The matrix as run

Blocks covered, each as a plain sound and a worst honest case:
- VA (saw, sine, pulse, and a 7-copy saw at 200 cents with sub).
- Ladder (800 Hz; 500 Hz at full resonance, drive 24, FM 3) and SVF (800 Hz; 500 Hz at full resonance and drive 24; the SID 6581 character).
- The amp envelope, through every voice situation below.
- Effects, each as an insert and the plain one on a master slot: Delay (250 ms; 1000 ms at feedback 0.85; 1 to 5 ms; ping-pong), Reverb (and its worst: size 1, damping 0, modulation 1, shimmer 1, pre-delay 250 ms), Chorus, Phaser, Flanger, Drive, LoFi, Compressor, EQ, Pump, Grain, Room, Pitch (heads and spectral).
- The arp at 1/32 with gate 0.1 and at 1/16 with four ratchets, poly, mono and legato; the Stutter in ten settings at 90 and 174 BPM.
- The other generators, each plain and worst: Noise (white through the ladder; band at full resonance), FM2 (index 1; index 10 with full feedback), FM4 (a stack; ratios 7, 3, 1 at full levels and feedback), Wavetable (classic; digital at the end with five copies), String (plain; the click excitation undamped), Modal (wood; a hard tine), Sample (violins, steinway grand), Grain (glass), Chip (NES pulse; SID saw through the ladder), TB-303.
- The other processors: Crusher at 4 bits and 8 kHz, Folder (drive 6, Symmetry 0.5; drive 30, Symmetry 1 into a ladder), Drive (Tube at 24 dB; Hard at 36 dB), Formant at full resonance, Comb (feedback 0.98, positive on a saw, negative on a sine).
- Modulation: every LFO shape at full depth on cutoff, level, pan and pitch; the global LFO's square and sample-and-hold; the step lane; per-note random, chaos, drift, velocity; env2, env3 and the global envelope at 0.5 to 1 ms attack; the pedal and the wheel swept and jumped; stepped sources on wavetable position and random on sample start; an LFO's delay and fade on a mono restart.
- The audit's asks the renderer can drive: CC 120 and 123, Modal position, hardness and material under an LFO and a vibrato at the top of the range, String legato an octave and its pick and position under an LFO, the four combine modes' amount under a square LFO, list settings moved by an LFO (VA unison count and shape, pulse width, FM4 algorithm, Noise tone), LoFi bandwidth and Drive tone around their bypass points, the plate's modulation swept and jumped, a global LFO restarting under a flanger, 17 held bass notes (one steal), a kick struck again an octave apart, a quiet resonant ladder restarted.

Voice situations, for every voice block: notes from silence at C2, C4 and C6 at velocity 30, 100 and 127 with the shortest and the default envelope; the same key in its release and struck again while held; a ten-note line with 50 ms overlaps and with 50 ms gaps in poly, mono and legato; legato with an 80 ms glide and mono with glide over gaps; legato jumps of two octaves without glide; six-note chords on four voices and fast single notes after; three-note chords every 1/16 with short gates; unison of 2 and of 8 voices over gaps and repeated keys.

Effect situations: the tone at three levels with its tail to silence; a saw's starts and tail; the main settings swept slowly on the expression pedal (each of the 128 values, 0 to 127 in 2.5 s and back in 1.8 s), jumped (0, 127, 0, 64, 127, 0, a second apart), stepped by the step sequencer without glide and by a sample-and-hold global LFO at 6 Hz, all at full depth up and down.

## Confirmed faults: the engine's own

### An effect reaching zero cuts instead of fading (Chorus Depth, Delay Mix, Drive Mix, Phaser Depth)

Chorus Depth at 0 drops the wet sound in one sample and empties the line; coming back, the wet starts from an empty line.
- Sizes on the tone at a -23 dBFS peak: the pedal swept slowly through the point where Depth reaches 0: -53.9 dBFS, 2 clicks; the pedal jumped to it: -52.3 to -62.7; a step lane or a sample-and-hold LFO taking it to 0: -42 to -44 dBFS, a click at every step that touches 0.
- Isolated: the same step lane with Depth kept above 0 (amount 0.4 on depth 0.5): clean; the pedal jumping Depth to 0.05 instead of 0: clean.
- The same at every block size from 32 to 2048 and at 44.1, 48 and 96 kHz: -50.6 to -53.4 dBFS, 21 clicks in 6 s.
- Cause: `GlobalFxRack.cpp` 283 to 291 (`processChorus`): at `depth <= 0` it resets the chorus and sets its mix to 0 at once (the audit's C12).
- Reproduce: `i1 = Chorus rate=0.6 depth=0.5 mix=0.5`, `fx = src=expression dst=i1.depth amount=-1`, a held A3, CC 11 from 0 to 127 over 2.5 s.

Delay Mix at exactly 0 clears the lines and stops; above 0 again it restarts from empty lines, so the first echo begins with a hard edge and every echo after it repeats the edge.
- The pedal swept slowly down through 0: -70.4 dBFS on the first echo after Mix leaves 0, then the same click in each echo, 6 dB less each time at feedback 0.5; the pedal jumped: -53.9 to -61; a step lane touching 0: -50.5 dBFS, 23 clicks in 5 s.
- Isolated: the same sweep stopping at mix 0.01: clean; a jump to 0.01: clean.
- Cause: `GlobalFxRack.cpp` 336 to 348 (`processDelay`): `hasAudibleDelayTail` is false at mix 0, the delay is cleared and skipped (the audit's C12).
- Reproduce: `i1 = Delay time=250 feedback=0.5 mix=0.4`, `fx = src=expression dst=i1.mix amount=-0.41`, a held A3, the pedal as above.
- It touches any sound whose macro brings a delay in from mix 0; the factory bank and the kept takes have none whose routes reach 0 (`build/click-sweep/touch.py`).

The Drive effect's Mix at 0 skips the effect, and the effect's dry path runs through the 2x oversampler too, so leaving or reaching 0 shifts the whole signal by the oversampler's delay and restarts its filters from stale state.
- The pedal swept slowly through 0: -61.3 dBFS on a -23 dBFS tone; jumped: -32.8 dBFS, the loudest effect fault in the sweep.
- Isolated: the same sweep stopping at 0.01: clean; the jump to 0.01: -79 dBFS (the amount's own step).
- Cause: `GlobalFxRack.cpp` 234 to 236 skip the effect once the smoothed mix rests at 0; lines 264 to 275 send dry and wet through `driveUpsamplers` and `driveDecimators`, so the processed path is a few samples later than the skipped one.
- Reproduce: `i1 = Drive amount=0.3 mix=1`, `fx = src=expression dst=i1.mix amount=-1`, a held A3, the pedal jumped 0, 127, 0.

Phaser Depth at 0 resets the phaser and sets its wet to 0 at once, like the chorus.
- Jumped to 0: -55.5 dBFS on the -23 dBFS tone; swept slowly through 0: clean (the wet is already near 0 there).
- Cause: `Phaser.cpp` 51 to 58.
- Flanger Depth, Compressor Mix, LoFi Mix and Grain Mix taken to 0 the same ways: clean.

### Play-mode unison starts every voice at the same phase

In Unison play mode all voices of a note start at one and the same "random" phase, so the stack's first edges coincide and the note starts with one hard edge eight voices strong.
- With the unison detune at 0, eight voices are exactly eight times one voice (residual -140 dB against a single voice scaled), though Phase Rand is 1.
- At 8 voices the first millisecond is 13 dB brighter than the held note: a saw -25.5 dBFS (flagged, 84 dB over the silence before, gone 29 dB within 8 ms), a pulse -24.5, a sine -56.6 against -75.6 for one voice; through the SVF -53.9 to -56.5.
- Cause: `VaGenerator.h` 671 to 672: every VA starts its random numbers from the same constant (`randomStart`), and its `prepare` (line 74) ignores the slot seed that `Voice::prepare` hands each slot; so every voice draws the same phases for its first, second, third note.
- The same holds for two layers playing one key with the same VA, and for a chord's notes on fresh voices (all start at one phase); not flagged there.
- Reproduce: `g1 = VA shape=saw level=0.8`, `play = mode=unison unison=8`, key-ups between notes.
- No factory sound and no kept take uses Unison play mode (they use the VA's own unison copies, which draw separate phases).

### LoFi Bandwidth and the Drive processor's Tone switch their filter out at the top

Both run a low-pass that is switched off once the knob passes 0.999; moved across that point, the filter drops out in one sample and comes back from the state it had when it stopped.
- LoFi Bandwidth moved by a 2 Hz sine around 0.95 (plus and minus 0.1) on a held -27 dBFS sine: -56.4 dBFS above 3 kHz at each crossing; around 0.99 (plus and minus 0.02): -47.1; around 0.85, never reaching the top: clean.
- The Drive processor's Tone around 0.95 the same way: -67.6 dBFS at each crossing (strict measure 72 dB over its surroundings); around 0.8: clean.
- Cause: the audit's L5, `LoFi.h` 141 (`filtering = bandwidth < 0.999f`) and `v3/ShaperProcessors.h` 276 (`toneOn = toneAmount < 0.999f`).
- Reproduce: `i1 = LoFi wow=0 flutter=0 bandwidth=0.99`, `glfo1 = shape=sine sync=off rate=2 retrigger=off`, `fx = src=glfo1 dst=i1.bandwidth amount=0.02`, a held A3.
- Factory: Metal Hit (`07-basement.csbank`, Drive Tone 0.8 with Macro 1 adding 0.2) reaches the top at the macro's end; no LoFi in the bank or the takes is routed up to 1.

### All Sound Off cuts at once

CC 120 mid-note cuts every voice and the effects in one sample.
- A low saw through the 800 Hz ladder and a reverb, at a -14 dBFS peak: -37.3 dBFS above 3 kHz at the cut; a dry 110 Hz sine at -18 dBFS: -35.9 dBFS, 104 dB over the silence after it; CC 123 (All Notes Off) at the same place releases the notes: clean.
- Cause: the audit's C7, `v3/Part.cpp` 781 to 794 and `v3/SoundUnit.cpp` 458 to 459; Stop fades, All Sound Off does not.
- Reproduce: `g1 = VA shape=saw oct=-1 level=0.8`, `p1 = Ladder cutoff=800 res=0.1 key=0.5`, `i1 = Reverb size=0.6 mix=0.4`, `mix = level=-6`, A2 and E3 at velocity 110 from 0.1 s, CC 120 at 1.003 s.
- Touches every sound when a host sends CC 120 (some may at Stop); no bank setting reaches it.

### The mod wheel reaches the voices unsmoothed

The expression pedal and key pressure are smoothed over 10 ms in each voice (`v3/Voice.cpp` 570 to 585); the wheel goes in as its raw 7-bit value (`v3/Part.cpp` 692, 646 for the effects).
- The wheel on pan at full depth, a held -24 dBFS sine: swept slowly, 184 one-millisecond steps stand out on the strict measure (loudest -92.8 dBFS above 3 kHz); jumped 0 to 127, -59.2 dBFS; the pedal on the same route: no steps swept, -79.1 jumped.
- The wheel pulling the level of a held -27 dBFS sine from full to silence: swept slowly, 148 steps (loudest -92.4 dBFS); jumped, -68.2 dBFS, flagged at every jump; the pedal on the same route: no steps swept, -97.8 jumped.
- The wheel's slow sweep on level at blocks of 32 to 2048 and at 44.1 and 96 kHz: 204 to 226 steps, two flagged by the detector at -85 dBFS.
- On cutoff (through the 800 Hz ladder on a saw) and on pitch at a vibrato's depth the steps stay hidden.
- Reproduce: `g1 = VA shape=sine level=0.8`, `mod = src=wheel dst=pan amount=1`, a held A3, CC 1 from 0 to 127 over 2.5 s.
- The kept takes route the wheel to pitch, a processor's tune, resonance, Modal material, wavetable position, an LFO's rate, an insert's depth and mix (88 routes in the two take banks; 4 in the factory bank, to LFO rate, a processor's drive and a stutter's hold).

### A sampled key struck again keeps its first velocity

A Sample generator's voice struck again in its release plays at the old note's velocity: velocity 30 then 100 on the same key comes back about 20 dB under a fresh voice at 100 (the steinway grand -52 against -30 dBFS, the violins -71 against -52), and the old velocity's recording is picked too.
- Confirmed: C4 at 30, then C4 at 127 inside its release: the grand peaks at -48.8 dBFS, the violins at -61.3; the 127 on a fresh voice (D4 first): -23.5 and -30.8.
- Not a click, a level fault the sweep ran into: in the Sample generators' notes from silence at the default 300 ms release, each key's second and third note (struck while the first still releases) came out 20 dB low.
- Cause: `v3/Voice.cpp` 172 to 175 strike the generators with the new velocity, but `SampleGenerator.h` 245 has only `strike()` without one, so `Module.h` 447 calls it and `noteVelocity` keeps the first note's (used at 542 to 543).
- Reproduce: `g1 = Sample sample=steinway-grand style=grand loop=on level=0.9`, env1 release 300, C4 at velocity 30 for 0.3 s, C4 again at 0.6 s at 127.
- Touches every factory sound and take with a Sample generator played with repeated keys in poly, any new key in mono, or legato notes over gaps (`v3/Part.cpp` 835 to 838 and 981 to 985 send all of these to `retrigger`); the velocity of the voice's first note stays until the voice is let go fully.

### The Folder and the Tube drive start every note with a DC thump

A Folder with Symmetry above 0, or a Drive processor on the Tube curve, puts its DC into the first 20 ms of each note, because both reset their DC blocker with the voice.
- A 220 Hz sine through Folder drive 6, Symmetry 0.5: the mean of the first 20 ms is 11 % of the note's peak (+0.0094 on 0.085), 1.6 % half a second later; Symmetry 0: 3.4 %; Drive 24 on Tube: -12 %; the plain sine: under 2 %.
- A low thump, not a tick: above 3 kHz the starts measure -59 to -74 dBFS (the plain sine's group B, -70 to -86), so the crackle detector only half sees it.
- Cause: the audit's C4 and M11, `v3/ShaperProcessors.h` 126 to 131 and 173 to 190, with `v3/Voice.cpp` 98 to 109 resetting the processors at each fresh note.
- Reproduce: `g1 = VA shape=sine level=0.8`, `p1 = Folder drive=6 sym=0.5 mix=1`, env1 at the default, A2 for 1.2 s from silence.
- Factory: Rust Bass (Folder, Symmetry 0.15), Neuro Growl and Buzz Drop (Tube); kept takes: Reed Bark, Folded Reese, Folded Voice, Growl Undertow, Folded Wood (Folder), Tine Weather, Taped Grand, Table Reese, Pressure Sync, FM Scream (Tube).

## Confirmed faults: a sound's extreme settings, made worse by the engine

### The reverb's shimmer runs away at large sizes

At Size 1 and Damping 0 with Shimmer 0.75 or more the plate's loop gain reaches one: the tail grows to full scale and stays there; at Shimmer 0.5 it all but holds.
- Shimmer 1, size 1, damping 0, modulation 1, pre-delay 250 ms, mix 1, the tone at -17 dBFS: the output reaches 0 dBFS (the soft clip's ceiling) within 1.5 s and holds it for the 10 s rendered after the last key-up: 953 flagged full-scale runs.
- Shimmer 0.5 at size 1, damping 0: -0.1 dBFS, still near -3 dBFS 8 s after the key-up.
- Without shimmer at size 1: -3.2 dBFS peak and a normal decay; shimmer 1 at size 0.5: -4.0 dBFS and a normal decay.
- Cause: `PlateReverb.h` 22 to 25 and 244 say the tank's own decay keeps the shimmer from running away; at sizes near 1 it does not; the shifter's soft limit (`shiftUp`) holds the feedback below infinity, not below unity.
- A sound's extreme settings, but against the code's promise; a ceiling on shimmer times tank gain would keep it a long tail.
- Reproduce: `i1 = Reverb size=1 damping=0 mix=1 shimmer=0.5`, the tone.
- Where it starts, from a grid at mix 0.5 (decay measured 2 to 10 s after the key-up): the tail holds or grows only at Size 1 with Damping 0 and Shimmer 0.75 or more; it lasts over a minute (T60) from Size 0.95 with Shimmer 0.5 (Damping 0) or 0.75 (Damping 0.5), and from Size 0.9 with Shimmer 1 at Damping 0.
- Shimmer lengthens every tail: at Size 0.8 and Damping 0, T60 13 s at Shimmer 0.25, 23 s at 1.
- Sounds whose settings come near (size 0.85 or more and shimmer 0.25 or more, routes included), held two notes for 4 s with every macro at 0 and at full: factory Shimmer Drone T60 19 s and 46 s; kept take Sympathetic Ghost 14 and 18 s; study takes Choir Bellows 10 and 21 s, Octave Wake 13 and 49 s, Velour Stack 12 and 34 s. None holds or grows; the longest are a sound's choice.

## A sound's extreme settings and design

Effect settings jumped across their whole range: the effect takes the new value at the next block, unsmoothed, and the jump shows.
- On the -23 dBFS tone, pedal jumps 0 to 127: EQ High or Low 0 to 12 dB -44 dBFS; Drive Amount -38 to -47; Flanger Mix -60, Flanger Depth -66; Grain Mix -57, Grain Size -53; Pump Release -77.
- The same jumps over a quarter of the range: clean for EQ, Drive Amount, Flanger Mix and Grain Size; slow sweeps of all of them: clean.
- A full-range jump of a held tone's effect setting is a sound's extreme (a macro or pedal slammed); per-sample or per-block ramps (the chorus and delay mix already have them) would take most of it off.

Stepped sources (the step lane without glide, a sample-and-hold LFO) at full depth on an effect setting: -33 to -63 dBFS steps, the step is the sound's, sharpened by the block edge where the new value lands.
- The Pitch insert's delay stepped: -58 and -62 dBFS, a jump in the read head like the delay time.
- The Pump at full depth: -69 dBFS at each beat's corner on a -7 dBFS tone, its shape by design.
- LoFi at 4 bits: exact zeros where the tone rounds to 0, its dropouts by design.

The stepped delay time: a step lane or sample-and-hold on Delay Time at full depth (1 to 1000 ms) gives a pitch swoop of the repeats up to about 25 times faster, -41 dBFS above 3 kHz for a few milliseconds on a -21 dBFS tone.
- By design: the time follows an 80 ms one-pole slew, like a tape head (`GlobalDelay.h` 40); a sine LFO on the time at full depth only bends the pitch (clean); the step comes from the sound.

The reverb mix stepped between 0 and 1: 3 to 5 ms of exact silence each time it jumps from 0 to 1 (6 dropouts in 5 s).
- The tank empties when the mix has faded to 0 (D170, `GlobalFxRack.cpp` 368 to 375), and a 100 % wet plate starting from empty is silent until its first reflections; the jump is the sound's.

The output soft clip: a two-sine chord driven to -1 dBFS ticks at every beat peak, -72 dBFS above 3 kHz.
- `EngineV3.h` 181 to 188: a tanh knee from 0.8, continuous in value and slope, not in curvature; reached only by sounds far above the bank's -20 LUFS.

The Stutter's repeats: on a -23 dBFS tone each repeat edge leaves -70 to -79 dBFS above 3 kHz, 45 to 55 dB under the tone.
- `StutterInsert.h` 174, 182, 250: linear 2 ms fades (shorter for repeats under 8 ms); a raised cosine would take some 15 dB off; by design.
- Its dropouts (up to 98 ms of exact silence) are repeats of a slice caught before the note began: the effect repeating silence, by design.

Stepped modulation sources at full depth on a voice: a saw-up, saw-down, square, sample-and-hold or steps LFO, the step lane, a sample-and-hold global LFO.
- On the level of a -27 dBFS sine: -68 to -71 dBFS at each step; on pan (-24 dBFS): -59 to -61; on pitch at a depth of 0.05: -83 to -85 at each corner.
- Each is the source's own corner, the sound's setting; sine, triangle and smooth-random shapes, chaos and drift at full depth: clean on cutoff, level, pan and pitch.
- The step lane's Glide works only on the steps marked in `slides=`; without them glide 0.5 gives the same render as glide 0 (by design, `11-clock-tower.csbank` line 60 shows the use).

The shortest envelope: attack 0.5 ms and release 1 ms tick on a sine (-59 dBFS at C6) and on a dark ladder (-64 dBFS at key-up); the knob's bottom, a sound's extreme.
- The same release on brighter sources cuts louder at key-up: the Folder -41.5 dBFS, the Tube drive -40.5, FM2 -48, the worst wavetable (digital, five copies) -32, String -54, the steinway grand -59, the Modal tine -68, SID chip -67, Grain -71.

Hot stacks: eight unison voices at the same phase (the play-mode fault above) through a resonant comb or a pluck reach the soft clip: Comb with negative polarity at feedback 0.98, -0.7 dBFS peak and -33 dBFS at a start; String with the click excitation, -0.5 dBFS and -50 dBFS bursts at key-up.

## Already known, counted once

The crackle paper's group A (a sounding voice restarted) shows wherever the matrix restarts one: the same key in its release in poly, mono and legato notes over gaps, unison over gaps, ratchets and short-gate arps in mono.
- Through the 800 Hz ladder: -72 to -84 dBFS; at full resonance -64 to -77; SVF -64 to -75; sine -67 to -78; a bright saw hides it.
- In the other blocks: FM2 -68 to -87, FM4 -77 to -80, Grain -77 to -90, SID chip -74 to -88, the Folder on a sine -61 to -81, the Tube drive -63 to -74, a Modal wood bar struck again while it rings -62, eight-voice unison on it -51.

Group B (a note from silence with the 2 ms default attack on a pure tone): -70 to -86 dBFS on the sine, by pitch and velocity.

A legato pitch change without glide on a sine (the audit's M3, Pure Sub's tick): a corner in the wave, -60 dBFS at a two-octave jump on a -27 dBFS sine (C4 to C6), -80 dBFS at a third.
- The same jump on other blocks: FM2 -50, FM4 -65, the Folder -44, String with the click excitation -42 (its delay line changes length at once), Modal tine -72.

## The bank pass

Every factory sound (139), the 49 kept brief takes and the 24 study takes, each alone in its own bank text, through four phrases chosen to provoke (`build/click-sweep/bankpass.py`, results in `bank.jsonl`).
- A mono-style line of ten notes from A2 to C4 with 50 ms overlaps and 50 ms gaps in turn; one key (A3) sixteen times at 1/16 with short gates and an accent every fourth; an 18-note chord from C2 to C6, wider than any sound's voices; A3 and E4 held 5.4 s while each named macro (moved to the pedal) sweeps 0 to 127 over 3 s and back over 2 s; and the wheel swept the same way for every sound with a wheel route.
- 1,813 renders of 210 sounds; every flag sorted by what it follows.

No new engine fault came out of the bank; what it found falls into the classes above.
- Group A, by far the most: the same key struck again in its release, mono and legato notes over gaps (about 250 flags, -61 to -90 dBFS).
- Note starts with attacks of 0.5 to 1 ms on bright sources, the sound's own attack: the arps (Basic Arp -25 dBFS on a -8 dBFS peak, Euclid Pulse -32, Ratchet Run -35, Night Drive -56), Donk -28 at every mono note, Hand Chimes, the 808 sounds, Tine Clav, Mallet Clocks, TX81Z LatelyBass, Clav Keys; a looping 0.5 ms envelope on cutoff (Looping Plectrum, -47).
- Group B and summed starts: two-note and wider chords from silence on pure tones (Basic Sine, Pure Sub, Long Hall Tines, Quill Tines, Pulse Orchard, Grain Afterglow, -63 to -73); the 18-note chord on Basic Sine, -50 at its start.
- The legato pitch step (M3): Bedroom Bass, Rust Bass, Slap String, FM Scream, FM Knock, Succession 808, -57 to -78.
- By design: the LoFi crackle (Dusty Mallet, Washed Poly) and the square-LFO gates (Gated Pad, Riser's Chop).
- The 18-note chord on the kept Folded Wood and on the study take Comb Fog reaches the output soft clip (0 dBFS, seven and four full-scale runs); a chord far past normal play.
- Satellite Ping's flags are its own sines above 3 kHz (two octaves up, an arp over two more), not clicks.
- No macro sweep or wheel sweep flagged inside a held note except where the macro brightens the arp's attacks or opens a gate; no sound reaches a confirmed engine fault through its macros, except Metal Hit's Macro 1 at its very top (the Drive Tone bypass point, too small to flag here).

## Clean

- Voice stealing: the 5 ms steal fade leaves nothing of its own; the flags on the sine at a steal are the new note's attack (group B), 5 ms after the key.
- Glide (legato and mono) and mono and legato lines with overlaps on the saw and the filters.
- The ladder and the SVF from silence with the default envelope, plain and at full resonance.
- Poly arps through the ladder; the 1/64 stutter.
- Delay: the tone at three levels, feedback 0.85 at 1 s, 1 and 5 ms times, ping-pong, the master slot, its tail to silence; feedback swept, jumped and stepped; mix moved anywhere above 0.
- Reverb: the tone at three levels and its tail to silence on an insert and the master; size, pre-delay and shimmer swept, jumped and stepped; mix swept and jumped (one -81 dBFS tick at a jump of 0.4 to 1).
- Chorus: rate swept, jumped and stepped; depth anywhere above 0; the tone at full depth and rate 10 Hz.
- The other generators outside group A, group B and the shortest envelope: Noise, FM2, FM4, Wavetable, String, Modal, Grain, Chip NES and SID, TB-303, through every voice situation; Crusher, the Folder at full drive into a ladder, Hard drive, Formant, Comb (positive) likewise.
- Modal position, hardness and material moved by an LFO, a vibrato near the top; String legato an octave, pick and position moved; ring, AM, FM and sync amounts under a square LFO; VA unison count, shape and pulse width, FM4 algorithm and Noise tone moved by an LFO (all through the ladder); the plate's modulation; a global LFO restarting under a flanger; a mono restart under an LFO's delay or fade; 17 held 40 Hz notes with a steal (saw clean, sine only its attacks).
- Wavetable position under a step lane and a sample-and-hold; random sample start; chaos, drift and smooth LFO shapes on every destination.
- Host block size and sample rate: twelve cases (an LFO on cutoff and on level, the wheel swept on level, sine starts, a restruck ladder, mono over gaps, the chorus depth stepped to 0, the tone through the delay, reverb, phaser and drive, the ratchet arp) at blocks of 32, 128, 512 and 2048 and at 44.1 and 96 kHz: the same flags at the same sizes within 3 dB in every one; no fault comes from the block or the rate.
- Tempo-synced effects at 90 and 174 BPM: the synced delay (dotted 1/8; 1/16 ping-pong at feedback 0.7) and a synced global LFO (square 1/16, sine 1/8) on cutoff: clean; the Pump at 1/8 and at its worst (1/16, release 0.05): -77 to -89 dBFS at the beat corners, its shape.
- Phaser, Flanger, Drive, LoFi, Compressor, EQ, Pump, Grain, Room and Pitch: the tone at three levels and the tail to silence; slow sweeps of every main setting; Room one -88 dBFS tick in all; Pitch's pitch, mix and fine moved any way.

## Stimuli for permanent tests

- Chorus Depth, Phaser Depth, Drive Mix and Delay Mix taken to exactly 0 and back by a route on a held 220 Hz sine, slowly and in one block: no millisecond above 3 kHz more than 20 dB over the same render with the value stopping at 0.01.
- Unison play mode at 8 voices and unison detune 0: the output must not equal eight times one voice; the first 10 ms no brighter than the next 100 ms.
- Reverb at size 1, damping 0, shimmer 1, a tone for 3 s: the tail must decay (peak 10 s after the key-up at least 40 dB under the peak while held).
- LoFi Bandwidth and the Drive processor's Tone moved by a 2 Hz sine across 0.999 on a held 220 Hz sine: no step above 3 kHz more than 20 dB over the same render held at 0.98.
- CC 120 mid-note on a held 110 Hz sine at -18 dBFS: the largest sample step at the cut no larger than the sine's own largest step.
- The wheel jumped 0 to 127 on a route to the level of a held 220 Hz sine: no louder above 3 kHz than the expression pedal on the same route.
- A Sample voice struck at velocity 30, then the same key at 127 inside its release: the second note's peak within 1 dB of a 127 on a fresh voice.
- A 220 Hz sine from silence through Folder drive 6, Symmetry 0.5, and through Tube drive 24: the mean of the first 20 ms under 2 % of the note's peak.

## Needs a test in the engine's own test program

What the renderer cannot drive, each with the stimulus to build; the audit's number where it has one.
- A slot switched off or to another type mid-note (C2): a 110 Hz saw through a Comb at feedback 0.8, P1 switched off at 1 s; the output against a 5 ms linear crossfade of an "on" and an "off" render, residual near zero.
- A combine source switched off (C3): G1 VA saw ring-modulating G2 VA saw at amount 1, G1 off mid-note; no step at the switch sample.
- Layer level, pan, effects share, solo and mute (C5): two layers of a 55 Hz saw, solo toggled at blocks of 1, 32, 64 and 512; the energy above 5 kHz around the switch against a 20 ms fade.
- Stop (C6): a held 55 Hz saw stopped at blocks of 1, 32 and 512; the largest sample step in the fade no larger than the wave's own.
- Quick preset changes (C7): four changes 100 ms apart, each with a held note; the largest sample step.
- A layer emptied under its insert tails (C8): layer B a pad into a 2 s plate, its only generator set to Off after a key-up; the output at the block the voice ends.
- Files arriving and leaving (C10): a user WAV whose last sample is 0.5 played one-shot to its end; the slot's file changed mid-note; a large user table loaded with a key held.
- An insert switched on and off 5 ms apart, and a Stutter replaced by a Drive in its gap (C13).
- The Pump under a host loop of three beats and a division change mid-beat (C14).
- An envelope's sustain moved during its decay (C16): a 55 Hz sine, decay 1 s, sustain stepped from 0.2 to 0.8 at 0.3 s.
- A transport jump under a song-locked LFO or step lane (C18): the host looping 15 beats, a dotted-quarter sine LFO on the level.
- Macro and Brightness smoothing in short blocks (C19): a driven ladder, Brightness end to end, at blocks of 1 and 512.
- The host's bypass mid-note (C20): a hosted-plugin test.
- A single knob automated by the host (any setting the sweep moved through a route here, moved as a host parameter instead), at blocks of 1, 32 and 512; host blocks under 16 samples and uneven block lengths.
- A moving pitch bend and pressure, channel and polyphonic, and MPE (L10 for the bend): a bend sent in 7-bit and 14-bit steps on a held sine; pressure stepped 0 to 127 on a route to the level.
- Undo, redo and the layer actions under ringing notes (L11).
- A tempo change while an arp, a synced delay and a synced LFO run.

## Left

- The engine with today's fixes (the re-attack fix, the D426 DC blockers): every case here is cached by its bank text, so a renderer built from the new engine reruns the sweep by swapping `build/click-sweep/CoolSynthRender.exe` and clearing `renders/` and the result files.
- Everything in "Needs a test in the engine's own test program".
- Kit play mode on its own (only through the 808 sounds of the bank pass), two layers sounding together beyond the bank's own sounds, Sample instruments other than the violins and the steinway grand, user files, wavetables other than classic, digital and vocal.
- The VA unison count, FM4 algorithm and Noise tone moved by an LFO were measured through the 800 Hz ladder only; on an open sound they may show (the audit's L4).
- Effect jumps at a quarter of their range were clean; the size of jump where each starts to flag was not searched.
