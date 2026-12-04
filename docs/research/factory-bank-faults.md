# Factory bank faults

The causes of the faults `factory-bank-review.md` measured and could not explain, found in the code (engine at 01d3d5f) and in renders.

Nothing was changed: no code, no bank, no sound.

Every render here was made with a private copy of `CoolSynthRender` and of `CoolSynthPresetNormalizer` in `build/bank-faults/` (48 kHz, the sample memory capped at 1 GB), from the review's own sound files; `run.py` there lists each render and its edit, and `measure.py`, `dcblock.py`, `notes.py`, `kit.py`, `diffs.py`, `hits.py`, `scan.py` and `lfsr.py` measure them; `levels.sh` runs the levelling tool.

A fix that changes how a protected sound sounds is yours to decide; each section says what its fix would change, so the choice can be made on the facts.

## Energy below 10 Hz

Nothing on the way out blocks DC.

- The layers' outputs are added and go through the soft clip and out (`EngineV3.cpp:549-556`, the clip in `EngineV3.h:154`); the part, the voice and the plugin add no high-pass.
- Only some blocks clean up after themselves: the FM4 generator (5 Hz, and only for carriers on a wave other than the sine, `Fm4Generator.h:188-195`), the folder (10 Hz), the string, the Chip generator, the TB-303 and the 909 kick.

Each sound's offset has its own source.

- DX7 E.PIANO 1: the FM4 generator's second pair.
  - Algorithm Two Pairs (`Fm4Generator.h:173`): operator 4 at ratio 1.000867 modulates operator 3 at 0.999134.
  - Phase modulation at a ratio near 1:1 puts a sideband at the difference of the two frequencies, about 0.0017 times the note (0.45 Hz at C4); the key routes to ratio3 and ratio4 narrow the gap up the keyboard, and the renders put it between 0.2 and 0.5 Hz from C3 to C5.
  - The FM4 generator's own 5 Hz blocker does not run, because both carriers are sines (`Fm4Generator.h:193`, `:309`).
  - A held C4: 23 % of the energy under 10 Hz; with operator 4's routes taken out 0.0 % (-48 dB); with both ratios at 1, 0.0 % (-33 dB); with the feedback off 12.8 %. The review's phrase: 41 %.
  - The real DX7 has the same arithmetic; its DAC's output is centred at 7.5 V and converted to a zero-centred voltage before its 16 kHz low-pass (Ken Shirriff's reverse-engineering, https://www.righto.com/2022/02/yamaha-dx7-chip-reverse-engineering.html); I found no source on whether its output is AC-coupled.
- Static Hit: the Chip noise in Short mode.
  - The register's 93-step cycle from its seed holds 16 ones and 77 zeros (`NoiseGenerator.h:220-224`), so the ±0.5 output (`:228`, `:331-338`) averages +0.33: an offset of two thirds of the wave's peak under every hit.
  - Measured: every hit's first 100 ms has a mean of +0.39 of its RMS.
  - Long mode is balanced over its 32767 steps, but each fresh voice starts it from the seed, whose first 1200 steps average +0.08 (measured +0.23 per hit in a render with fresh voices); with Long the drum phrase still has 10 % under 10 Hz, against 26 % with Short.
  - The NES is unipolar too; its output's high-passes at 90 and 440 Hz take the offset away (NESdev, APU Mixer: https://www.nesdev.org/wiki/APU_Mixer).
  - Static Hit is the bank's only Chip noise.
- Ladder Chords and Step Filter: the ladder itself.
  - The ladder's input pair is a tanh of the input minus the resonance's feedback (`LadderProcessor.h:210`, `:247`); a filtered saw is lopsided, and an odd curve on a lopsided wave leaves a mean, a step under each note.
  - Bass raises the input by 1 + Bass × the feedback (`LadderProcessor.h:162`, `:177`), so it raises the step too.
  - Ladder Chords' chord: 9.4 %; the ladder off 0.0 %; Resonance 0, 0.0 % (-44 dB); the saw at a tenth of its level, 0.0 % (-42 dB); Bass 0, 0.9 %.
  - Step Filter on a held C3: 0.8 %, its ladder off 0.0 %. Moog Bass (1.9 %) and Reese (1.6 %) carry it in the review's chords; 69 slots of the bank use the ladder.
- Prophet-5 Sync II: hard sync.
  - A synced pulse is cut short at every master cycle (`VaGenerator.h:181-196`); a part of a cycle has a mean that is not zero, and env2 sweeps the synced oscillator's pitch, so the offset follows the 9.9 s envelope.
  - Held C4: 9.0 %; sync off 0.0 %; the sweep off 0.0 %; the pulse at 50 % instead of 53.5 %, 9.1 % (not the width); the ladder off 6.7 %, so most of it is the sync.

Whether it is heard:

- The offsets sit at 0.15 to 0.5 Hz or are steps under notes: below hearing, and below what speakers reproduce.
- They are heard only through something that bends: the soft clip above -1.9 dBFS (none of these four sounds goes near it), or a saturator or compressor the player puts after CoolSynth, whose detector sees the offset as level.
- A loudness meter shows nothing (BS.1770's K-weighting cuts under about 38 Hz); a peak meter and an RMS meter do, and a waveform display shows the baseline drifting with each note.

What other synths do:

- Surge: its developer says there is "DC compensation elsewhere in the signal chain" and a robust DC blocker used for its wave shapers, later added to its VCV Rack oscillators on request (https://community.vcvrack.com/t/surge-xt/18631?page=7).
- Vital: ships a one-pole DC filter whose pole is 1 - 1/sample rate, a corner near 0.16 Hz (https://cdn.jsdelivr.net/npm/vita-node@1.1.0/src/synthesis/filters/dc_filter.cpp and `dc_filter.h`, a mirror of its source); where it sits I did not confirm.
- u-he's Urs Heckmann: some synths do not block DC at all, a small offset is expected, "nothing to worry about" (https://www.kvraudio.com/forum/viewtopic.php?p=8662542).
- The NES: two high-passes at the output, above.
- The one-pole form and its corner: Julius O. Smith, https://ccrma.stanford.edu/~jos/filters/DC_Blocker_Software_Implementations.html.

A one-pole DC blocker at the output, before the soft clip (`EngineV3.cpp:549`), simulated on every one of the review's renders (`dcblock.py`, the same y = x - x1 + R y1 the FM4 generator and the folder use):

- At 5 Hz: -0.12 dB at 30 Hz, -0.03 dB at 60 Hz.
  - DX7 E.PIANO 1's phrase: peak 0.8 dB lower, an RMS meter about 2.3 dB lower, loudness unchanged.
  - Static Hit: peak unchanged (+0.06 dB), RMS about 1.3 dB lower.
  - Ladder Chords: peak +0.6 dB; Prophet-5 Sync II's chord: peak +1.1 dB (with the step gone the wave's other side is the taller one).
  - Every other sound (134 phrases): loudness within 0.1 LU; peaks from -0.7 to +1.9 dB (Square Grit +1.9, 808 Boom +1.1: a high-pass tilts the flat tops of a low square or a long sine drop); the difference signal at least 11 dB and typically 34 dB under the sound, nearly all of it a phase turn of the lowest bass partials.
- At 10 Hz: -0.46 dB at 30 Hz; loudness up to -0.35 LU (808 Boom), peaks up to +2.3 dB, the difference at least 6 dB under; too much for the basses.
- No stored render would need replacing: the determinism tests compare two runs, not files.

The smallest right fixes, from narrowest to widest:

- DX7 E.PIANO 1: let the FM4 generator's 5 Hz blocker run for every carrier (the condition at `Fm4Generator.h:193`). It touches the five FM4 sounds (DX7 E.PIANO 1, DX7 BASS 1, TX81Z LatelyBass, Grid Keys, Tine Clav); the sideband at 0.5 Hz falls by about 20 dB; nothing after the generator in DX7 E.PIANO 1 bends, so it would sound the same.
- Static Hit: take the Short cycle's mean off the register's output in `runChip` (a constant, exact, no phase turn), which is what the NES's high-passes end up doing; only Static Hit changes.
- The ladder and the sync: a 5 Hz one-pole at the ladder's output would catch Ladder Chords, Step Filter, Moog Bass, Reese and most of Prophet-5 Sync II, and touch all 69 ladder slots by the 30 Hz numbers above.
- One blocker at the output catches all of it and every future source, at the cost of the peak shifts listed; it is the one place, as a hardware synth's output capacitor is.

## Tuba out of phase

The cause is the recording, not the engine.

- The Sample generator plays a recording's two channels as they are, with a balance, not a pan (`SampleGenerator.h:558-561`); Tuba has no width, chorus or stereo effect, only a reverb at 18 %.
- The recording the held C4 plays (`brass/tuba/sustain/022.flac`, root 62, from the source's "Mid" microphones) has a correlation of -0.85 and loses 7.8 dB summed to mono, alone; the render of it: -0.84 and 8.5 dB.
- It is a delay, not a flipped channel.
  - By band: in phase below 120 Hz (+0.8), out of phase from 120 to 500 Hz (-0.56 to -0.90), where the tuba's strongest partials are.
  - The two channels match best with one shifted 65 to 81 samples, 1.5 to 1.8 ms at 44.1 kHz (a spaced pair about 50 to 60 cm apart in path), and then correlate at +0.76 to +0.97.
  - Summed, that delay is a comb with its first notch near 280 to 330 Hz.
  - Flipping one channel would put the bass out of phase instead.
- Over all 23 Tuba recordings: median correlation -0.28, median mono loss 4.3 dB, worst 7.8 dB (root 62) and 7.7 dB (root 58, quietest layer).

The other Conservatory instruments, summed to mono, in the review's renders (held C4 at velocity 100, then the phrase):

- For scale: two channels with nothing in common lose 3 dB in mono; a loss near 3 dB is a wide recording, more than 3 dB is a recording partly out of phase.
- Balafon 7.0 and 2.5 dB (its held C4 plays a recording at correlation -0.62, the next case after Tuba).
- Tubular Glock 3.9 and 3.8; Violins 3.8 and 2.8; Tubular Bells 3.4 and 3.2; Didgeridoo 2.7 and 2.7; Folk Harp 2.5 and 2.4.
- Timpani 1.9 and 1.5; Marimba 1.8 and 2.5; Saxello 1.7 and 1.2; Steinway Grand 1.7 and 2.1; Pipe Organ 1.4 and 1.9; Trombone 1.3 and 1.7; Tenor Sax 1.3 and 0.8; Wine Glasses 1.2 and 1.4; Flute 1.2 and 1.6.
- Italian Harpsichord 1.1 and 0.9; Horn 1.1 and 0.6; Violas 1.1 and 1.0; Cellos 1.0 and 1.4; Yamaha Upright 0.8 and 3.1; Old Upright 0.7 and 3.2; Solo Violin 0.7 and 2.4; Flemish Harpsichord 0.8 and 1.8; Bassoon 0.8 and 1.0; Glockenspiel 0.8 and 0.6.
- Under 0.7 dB held: Double Bass, Old Trombone, Trumpet, Ocarina, Xylophone, Renaissance Organ, Clarinet, Recorders, Dan Tranh, Harmonica, Hand Chimes, Kalimba, Vibraphone, FM Keys (mono recordings).

The recordings themselves, every note of every style (`recphase.py`, and `bandphase.py` for the bands and the delay):

- Tuba's kind of fault, one delay of a millisecond or more through the whole instrument, recurs in a smaller amount in three:
  - Wine Glasses: 1.0 to 1.5 ms, median loss 4.0 to 4.3 dB, worst 7.7 dB (root 86).
  - Recorders: 1.2 ms in the soprano (the bank's style) and alto recordings; median loss 1.0 to 1.2 dB, worst 4.7 dB in the soprano (root 94), 10.8 dB in the alto (root 82).
  - Marimba: 0.85 ms, median 2.1 dB, worst 7.6 dB (root 83).
- Single notes lose much more than their instrument: Folk Harp 14.3 dB (root 70), Yamaha Upright 12.6 (root 72), Old Upright 11.8 (root 72), Tubular Glock 10.8 (root 86), Renaissance Organ's 8' 10.8 (root 88), Steinway Grand 10.4 (root 94), Tenor Sax 8.7 (root 88), Balafon 7.2 (root 61). There the channels are a fraction of a millisecond apart and one strong partial falls into the comb's notch: a note's fault, not an instrument's.
- Violins are wide, not inverted: median correlation +0.03, loss 2.9 dB, as two unrelated channels.
- Every other style the bank uses loses at most 3.1 dB at its median (Tubular Glock 3.1, Folk Harp 2.7, Yamaha Upright 2.6, Didgeridoo 2.6, Old Upright 2.5): wide recordings, not out of phase as a whole.
- The whole list is `build/bank-faults/recphase.txt`.

The smallest right fix: line the two channels up by each recording's measured delay when the library is packed (`tools/PackLibrary.cpp`), or by a delay the manifest names, applied at load.

- What it changes: mono keeps the tuba whole (lined up, its recordings correlate at +0.76 to +0.97, a mono loss of about 0.1 to 0.6 dB); in stereo the image narrows a little, since the delay is part of the room's width; the level in stereo stays the same.
- The same would serve Wine Glasses, Recorders and Marimba; the single bad notes are not helped by it.
- Packing changes the library's zips, so it reaches players with the next library release; the bank does not change.
- A width setting on the layer would do the same for any recording, but there is none (the effect types have no width).

## Trombone, Balafon, Horn and the levels under target

The levelling tool (`tools/NormalizePresets.cpp`) holds them down on purpose, by its third rule.

- Its rules (`:501-509`): the chord's loudest 400 ms at -20 LUFS; the test chord at velocity 100 peaking at most -7.9 dBFS; and the test chord at velocity 127 at six places over the instrument's recorded range (`:416-491`) peaking at most -2.0 dBFS, just under the clip's knee at -1.94 dBFS. The level is the least of the three.
- This is D153's rule, chosen after you heard Horn distort on chords high up.
- Run on each sound (a copy of the tool, without `--apply`), the limit that sets it:
  - Trombone: range, its full-velocity chord at root 53 peaks -2.18 dBFS; it could reach -22.7 LUFS, it measures -22.8.
  - Horn: range, -1.88 dBFS at root 65; -22.5 LUFS.
  - Balafon: range, -2.10 dBFS at root 64; -26.9 LUFS. Its test chord at velocity 100 peaks -10.3 dBFS: the velocity 100 to 127 layer is the same recording, louder with velocity, and four struck notes at once add their attacks.
  - Kalimba (Conservatory): range, -1.90 dBFS at root 68; -22.5 LUFS.
  - Old Upright: range, -1.88 dBFS at root 24; -21.7 LUFS.
  - Timpani (-24.0 LUFS), Tubular Glock (-22.7) and Didgeridoo (-21.7): the test chord's 6 dB of room.
- So Trombone's phrase peak of -2.2 dBFS is what the rule allows: under the knee, nothing bends.
- Sea Pad and Nebula Pad are at target by the tool (-20.2 and -20.1 LUFS, limited by loudness); the review measured them differently.
  - Sea Pad: its second layer runs an arp, so the review played one note instead of the tool's four-note chord.
  - Nebula Pad: the tool holds the chord through its 2 s attack and measures the 4 s after it; the review let go at 4 s, 2 s earlier, while the pad was still rising (1.3 LU).

What rule would level the held sounds rightly is a choice of what may bend.

- The rule as it is: no full-velocity four-note chord anywhere in the range may reach the clip. Safe, and it leaves struck and loud-topped instruments 2 to 7 LU under.
- A ceiling that counts only what is held, not the attack: struck sounds (Balafon, Kalimba, Old Upright) would come up to target; a full-velocity chord's first milliseconds would go into the soft clip, which rounds a transient but is the sound that started D153 on a sustained Horn.
- Measuring the range at a playing velocity (110) instead of 127: the five held by the range come up by velocity's share (1 to 2.5 dB, by how each instrument follows velocity), and a chord played harder bends.
- A limiter at the output instead of the clip as the safety net would let every sound sit at target and catch only the rare chord; it is an engine change, and it colours what it catches.

## Rust Bass darker the harder it is played

Velocity deepens the fold, as written (D43: "the fold deepening with ENV3 and velocity"), but a sine folder does not get brighter steadily as it is driven.

- The route: `mod = src=velocity dst=p1.drive amount=0.15` in `07-basement.csbank`, up to 4.5 dB more drive at full velocity on top of 6 dB and env3's share (13.5 dB at its peak, 2.7 dB at its sustain).
- The folder is sin(π/2 × the input) (`ShaperProcessors.h:160`); when a saw's peak reaches twice full scale, its ramp folds into exactly one sine cycle and the saw's jump disappears: the wave turns almost into a sine.
- Measured on a held C2 with the ladder off, brightness against fold drive: 90 Hz at 6 dB, 115 at 9, 113 at 12, 52 at 15, 98 at 18, 183 at 24.
- The sound's held notes sit at about 10 to 13 dB once env3 has settled, on the way down into that valley, so velocity darkens them.
- The whole sound at velocity 30, 80 and 127: 67, 60 and 46 Hz; without the velocity route 62, 61 and 61 Hz (the route is the whole cause); without the ladder 127, 118 and 77 Hz (the folder already does it).
- Whether it is meant: the fold deepening is; the darkening is a side effect of where 6 dB sits. Fixes, each a sound change for you to hear: start the fold past the valley (about 16 dB and up, where more drive brightens), or keep the notes under about 11 dB so velocity stays on the rising side. Rust Bass is drafted, not protected.

## The macros a held note could not show

All of them work.

- Cut-Up Chords' Chance and Roll move the stutter, which catches a sixteenth on the beat and repeats it (`StutterInsert.h:103-187`). On a held chord a repeated slice sounds like the chord itself, so the review measured nothing.
  - Rendered over changing chords (four per bar at 120 for 8 s): against no stutter, the stored sound differs in most quarter-second windows by as much as the sound itself; Chance at full (0.7 to 1.0) adds the stutters the dice had skipped (from 2.25 s and 6.25 s); Roll at full (0 to 0.6) shortens every repeat to 0.66 of the one before, changing every stutter.
- Wheel Stutter's Roll and Drop act only while the mod wheel holds the stutter (`fx = src=wheel dst=i1.hold`; its Chance is 0). The review's held note had the wheel down.
  - With the wheel up from 1 s to 5 s: Roll at full (0.35 to 0.85) changes the repeats by -1 to -6 dB against the stored render; Drop at full (1 to 4.6 semitones lower per repeat) by up to +11 dB; without the wheel nothing happens.
- Acid's Decay sets the 303's filter envelope for notes that are not accented. A note at velocity 100 or more is accented (`Tb303Generator.h:269`), and an accented note's envelope falls in 200 ms whatever Decay says (`:495`), as on the 303.
  - Every test note and every note of the review's bass phrase was at velocity 100, so all were accented.
  - At velocity 80, Decay at full (380 to about 950 ms) keeps the note brighter: 98 against 138 Hz from 0.4 to 0.9 s, 2 dB louder; at velocity 110 the renders are identical to the bit.
  - A player who draws every note at velocity 100 hears an accent on each and no Decay at all; that is the 303's rule, kept on purpose, and worth a word in the sound's comment or the manual.
- 808 Kit's Tune and Decay act on other voices than the snare.
  - Tune moves the three toms: the low tom from 83 to 106 Hz between 0 and 1 (about 4 semitones), its peak 4.4 dB higher at the top.
  - Decay stretches the bass drum (30 dB down in 42 ms at 0, 1086 ms at 1), the open hat (94 to 607 ms) and the cymbal (571 ms to over 1.5 s).
  - The snare has Tone and Snappy and neither macro reaches it, so the review's snare note showed nothing.

## The silent Cellos render

The renderer says "not installed" for any instrument the sample library gives up on, and it gives up when the process's sample memory is smaller than the instrument.

- Each process plans its sample memory once, at the first instrument asked: half of the free memory, at most the whole library (3.65 GB in memory, `SampleLibrary.cpp:440-447`), committed and locked at once.
- An instrument bigger than that memory is marked missing for the life of the process (`SampleLibrary.cpp:538-548`), `loadNow` returns nothing at once (`:345`), and the renderer prints its one message (`tools/RenderPreset.cpp:259-260`).
- Reproduced: Cellos with the memory capped at 50 MB (its sustain style takes 72 MB) prints exactly that message and renders silence; at 200 MB it plays.
- The review rendered eight at a time, each process committing up to 3.65 GB beside the sound study's renders; this machine has 32 GB and a commit limit of 47.6 GB (17.7 GB committed while I looked). One process that started when the free memory or the commit room was short got too little, or none, and its instrument was "missing"; the retry ran with room.
- I cannot tell from the record which of the two (a small plan or a failed commit) it was; both end in the same message.
- A slow load is not the cause: `loadNow` waits up to 60 s before giving up.

The app and a host's bounce can meet the same.

- The app plans once, at the first recorded instrument of the session. If memory is short at that moment (a DAW full of sample libraries), an instrument larger than half of the free memory is missing until CoolSynth is restarted; the interface's hint line shows the library's warning (`InterfaceModel.cpp:2013`, "needs X GB; the sample memory holds Y GB"), which the renderer does not print.
- A bounce waits for sounds to load (`SynthAudioProcessor.cpp:620-626`) but not for one marked missing, so it would bounce that layer silent.
- A host that runs each plugin in its own process plans once per instance, each taking up to the whole library.

Smallest fixes:

- For batch renders: cap each process's memory (`COOLSYNTH_SAMPLE_MEMORY_MB`, as `build/bank-faults/run.py` does) or render fewer at once.
- In the renderer: print the library's own reason (`memoryReport().problem`) instead of "not installed".
- In the engine: plan the memory by what the sounds in use need rather than the whole library, or let a style marked missing for lack of room be tried again when memory frees; that is a change to D155 and D162's rules.

## Not settled

- Whether any offset below 10 Hz is heard by you on your speakers; the reasoning above says not, with nothing after CoolSynth that bends, but no one has listened.
- The DX7's own output stage: I found no source on whether it removes the slow sideband.
- Which of the two memory failures silenced the Cellos render.
- The exact change each local DC fix would make: estimated by filtering the review's renders at the output, not rendered through a changed engine.
- How the Rust Bass sounds with either fold fix; only measured.
