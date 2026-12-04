# Factory bank fixes: dead knobs and ten weak sounds

Follows `docs/research/factory-bank-review.md`.
All of it went into the repository's bank on 2026-12-04 as the section "For the builder" says, the room files numbered 00 to 14 with Atelier 01, and the whole bank was levelled again by the tool on the engine with D426's fixes.
Only drafted sounds are touched: none of the 60 protected sounds, neither reference sound.
Nothing was listened to; every number is measured from the offline renderer.

The work and its tools are in `build/bank-fixes/`:

- `orig/` is a copy of `resources/presets/*.csbank`; `bank/` is the whole patched bank (next section).
- `patches.py` holds the edits, `evalfix.py` proves and measures them, `evalfix.txt` and `evalfix2.txt` are its reports.
- `drivecheck.py` measures the drive knobs and Power-Up's Warble; `crackcheck.py` runs the crackle detector.
- `ten_improved.csbank` and `listen/ten.html` are the ten weak sounds (last section).
- `assemble.py` writes `bank/`; `atelier/` builds the room Atelier (`docs/research/atelier-room.md`).

## For the builder

`build/bank-fixes/bank/` is the whole factory bank with everything settled in D424, D426 and D428, made from the repository's bank as it is now (no bank file has changed since `orig/` was copied).
It holds:

- the 28 macro repairs below (24 sounds);
- the seven improved sounds the user took (D428): Euclid Pulse, Sunset Strings, Power-Up, Pure Sub, Sync Lead, Shimmer Drone, Metal Hit;
  - Static Hit, Moog Bass and Clav Keys stay as they are, with their macro repairs;
- Rust Bass with `p1 = Folder drive=16` (D426), the rest of its text as it is;
- the room Atelier, 62 sounds, in the new file `01-atelier.csbank` (`docs/research/atelier-room.md`, which also lists the knobs and levels left for the user).

The seven taken sounds and Rust Bass were levelled again by the bank's rule (D153; `assemble.json`), master gain from the old value to the new:

- Pure Sub: 0 to -9.4 dB (it was 9.4 LU too loud with its drive).
- Power-Up: +4.5 to +2.6 dB (its chord peak limits it).
- Rust Bass: 0 to +0.8 dB (the fold at 16 is a little quieter).
- Metal Hit: 0 to +0.6 dB (its chord peak limits it, so it ends near -24 LUFS).
- Shimmer Drone: 0 to +0.4; Sunset Strings: 0 to +0.2; Euclid Pulse: 0 to -0.3; Sync Lead: 0 to -0.7.
- The macro repairs change nothing at rest, so the other sounds keep their levels.

What to copy:

- Copy every file of `build/bank-fixes/bank/` over `resources/presets/`.
  - Ten files change: `00-workshop`, `02-arcade`, `03-outrun`, `04-observatory`, `06-basement`, `07-studio-1982`, `08-main-stage`, `09-engine-room`, `10-clock-tower`, `13-night-bus`.
  - Four are byte for byte the repository's: `01-bedroom`, `05-greenhouse`, `11-conservatory`, `12-museum`.
  - One is new: `01-atelier.csbank`; each file keeps its own line ends.
- The bank then has 15 rooms (was 14) and 201 sounds (was 139).

The tests:

- No test pins 14 rooms or 139 sounds, so there is no count in a test to change.
  - `tests/V3BankTests.cpp` compares the program list with `getFactoryPresetCount()` and finds Moog Bass by name.
  - `tests/InterfaceModelTests.cpp` takes its room by position (`categories()[3]`) without a fixed name or count.
- Three tests in `tests/V3BankTests.cpp` play every factory sound (`every_factory_preset_sounds_and_stays_bounded`, `random_playing_across_presets_always_sounds_the_right_notes`, `cpu_load_per_preset`): they take the 62 new sounds too, and run about 45% longer.
- Tests that load by index (`setCurrentProgram(0)` and `(3)`, `getFactoryPreset(0)`) stay inside Workshop, which keeps its place.

Atelier is the second room, directly after Workshop (D428), and that moves what comes after it:

- The loader sorts the file names (`src/presets/FactoryPresets.cpp`), so `01-atelier` lands between `00-workshop` and `01-bedroom`.
  - Two files then share the number 01. It works, but a builder may prefer to renumber the rooms after it, 02 to 15.
  - Renumbering touches five files that name a room file: `tools/audition/make_nightbus.py` (`13-night-bus`), `tools/audition/make_graindemo.py` (`05-greenhouse`), `tools/audition/make_livegrains.py` (`04-observatory`), `docs/design/interface-packages/WP07-eight-macros.md`, `docs/design/mockups/coolsynth-two-faces.html`; `resources/museum-candidates/museum.csbank` names one in a comment.
- Program numbers of every sound after Workshop's seven move up by 62.
  - A saved project finds its sound by name (`SynthAudioProcessor.cpp`, restoring state), so saved projects keep their sound.
  - The start sound Reese is found by name (`startSoundName`, `SynthAudioProcessor.h`), so it stays the start sound.
  - A DAW that stored a program number rather than the plug-in's state would land 62 sounds later; this is the plug-in's ordinary behaviour when a bank grows.
  - My Sounds are numbered after the factory sounds at run time, so they move up by 62 too, by the same rule.
- The browser's Rooms column lists rooms in file order: Atelier shows second without a code change.
- The MCP's `list_presets` and `load_preset` (`src/mcp/CoolSynthTools.cpp`) number by index; any note, script or test prompt that loads a sound by number after Workshop must add 62. Loading by name is unchanged.
- Docs that count rooms or sounds:
  - `docs/design/interface-packages/WP10-play-face.md` already says 15 once Atelier is in, and that the browser page draws 14: the page needs its fifteenth row.
  - `docs/design/SOUND_BANK_V3.md`, "Shipped so far": add the room and the counts.
  - `docs/sound-kinds.md`: add the 62 under their kinds.

Levels:

- Every level here is a first pass, measured by a port of the levelling tool's rule (D153) on the engine as it is.
- D426's engine fixes change some sounds' output; once they are built, run the levelling tool over the whole bank again and keep what it writes.

## How each repair was checked

At rest, sample for sample:

- Each sound was rendered from the original text and from the patched text, as raw 32-bit floats.
- Two renders per sound: its kind's phrase from the review, and a held test note with a soft re-hit.
- Every float was compared; the count that differ is given per sound. It is 0 for every repair below.

The macro at 1:

- A held test note (C2 for basses, C3 for hits, textures and arps, C4 otherwise), 4 s, with the note starting at 0.6 s.
- Level is the loudest momentary level, knob at 1 against knob at 0; the bank's rule is within 4 dB.
- Brightness is the spectral centroid, in octaves.
- Times are the attack, the time to fall 20 dB, and the release, as ratios.
- Movement knobs are measured over a 20 s note: how far the brightness swings (octaves), and their level over the whole note.

The review started its note at 0 s, before a stored macro had settled; knobs that set envelope times (read once at note start) measured as doing nothing there.
Remeasured with the delayed note, some of the review's "almost nothing" knobs work (listed below), and some "too loud" figures were a short window's artefact.

## Repairs

28 macros in 24 sounds.
Every one: "at rest: 0 samples differ".

Workshop (`00-workshop.csbank`):

- Basic Saw, Warmth: darkened by 1.1 octave but dropped 3.8 dB; now the same move, a little less.
  - was `mod = src=macro1 dst=p1.cutoff amount=-0.45`
  - now `mod = src=macro1 dst=p1.cutoff amount=-0.35`
  - at 1: level -3.8 to -2.0 dB, brightness -1.13 to -0.90 octave.
  - at rest: 0 samples differ (of 1,344,000).
- Basic Noise, Darken: turned the sound mostly off (-17.5 dB, -4.4 octaves); now a real darkening.
  - was `mod = src=macro1 dst=p1.cutoff amount=-0.45` (the Basic Noise block's line)
  - now `mod = src=macro1 dst=p1.cutoff amount=-0.1`
  - at 1: level -17.5 to -3.8 dB, brightness -4.44 to -0.98 octave.
  - white noise through a low-pass always loses level as it darkens; -0.1 is the deepest cut inside the 4 dB rule.
  - at rest: 0 samples differ (of 1,440,000).
- Basic Arp, Decay: lengthened the notes but added 5.5 dB.
  - was `mod = src=macro3 dst=env1.time amount=0.5` and `mod = src=macro3 dst=env2.time amount=0.5`
  - now both `amount=0.3`
  - at 1: level +5.5 to +3.3 dB, decay x1.83, release x5.3 to x2.9.
  - at rest: 0 samples differ (of 1,344,000).

Arcade (`02-arcade.csbank`):

- Power-Up, Buzz: the duty sweep's depth at 1 was weak.
  - was `mod = src=macro2 dst=g1.depth amount=0.6`
  - now `mod = src=macro2 dst=g1.depth amount=1`
  - at 1: level -0.3 to -1.8 dB, brightness +0.13 to +0.36 octave.
- Power-Up, Length: stretched the blip x4 but added 6.4 dB.
  - was `mod = src=macro3 dst=env1.time amount=0.5`
  - now `mod = src=macro3 dst=env1.time amount=0.3` (the env2 line, the rise, stays at 0.5)
  - at 1: level +6.4 to +3.8 dB, decay x3.96 to x2.16.
- Power-Up, Warble: a 2 Hz wobble of half a semitone could not show in a 130 ms blip.
  - was `mod = src=lfo1 dst=pitch amount=0.01 via=macro4` and `mod = src=macro4 dst=lfo1.rate amount=0.5`
  - now `mod = src=lfo1 dst=pitch amount=0.04 via=macro4` and `mod = src=macro4 dst=lfo1.rate amount=0.75`
  - at 1 the LFO runs at 16 Hz instead of 8 Hz; the blip's pitch moves away from the plain blip by 115 cents rms (was 34), at most 165 cents (was 106); level +0.2 dB.
  - at rest: 0 samples differ (of 1,440,000), all three.
- Static Hit, Muffle: -6.6 dB at 1.
  - was `mod = src=macro1 dst=g1.tone amount=-0.5`
  - now `mod = src=macro1 dst=g1.tone amount=-0.3`
  - at 1: level -6.6 to -2.7 dB, brightness -2.75 to -1.10 octave.
- Static Hit, Decay: +4.3 dB at 1.
  - was `mod = src=macro3 dst=env1.time amount=0.35`
  - now `mod = src=macro3 dst=env1.time amount=0.3`
  - at 1: level +4.3 to +3.7 dB, decay x2.65 to x2.30.
- Static Hit, Vary: the per-hit randomness was too small to hear.
  - was `mod = src=random dst=g1.clock amount=0.04 via=macro4`
  - now `mod = src=random dst=g1.clock amount=0.1 via=macro4`
  - ten hits at 1: brightness spread from hit to hit 0.12 to 0.27 octave; at 0 it is 0; level unchanged.
  - at rest: 0 samples differ (of 1,248,000), all three.
- SCC Lead, Grit: lowering the crusher's sample rate did nothing audible on this lead.
  - kept `mod = src=macro2 dst=p1.rate amount=-0.35`
  - added below it `mod = src=macro2 dst=p1.bits amount=-0.12` (4 bits down to about 2 at 1)
  - at 1: level +2.1 dB, brightness -0.34 octave, level wobble +1.7 dB; the attack reads x4.7 slower because the coarser steps hold the first sixteenths quieter.
  - at rest: 0 samples differ (of 1,344,000).

Observatory (`04-observatory.csbank`):

- Nebula Pad, Shine: +0.10 octave at 1.
  - was `mod = src=macro1 dst=p1.cutoff amount=0.15`
  - now `mod = src=macro1 dst=p1.cutoff amount=0.3`
  - at 1: level -0.1 dB, brightness +0.10 to +0.15 octave. Modest: the pad has little above its filter.
  - at rest: 0 samples differ (of 1,536,000).
- Deep Field, Swell: the attack grew only x1.26.
  - was `mod = src=macro3 dst=env1.time amount=0.2` and `b.mod = src=macro3 dst=env1.time amount=0.2`
  - now both `amount=0.4`
  - at 1: attack x1.26 to x1.96, level -0.1 to -2.5 dB.
  - at rest: 0 samples differ (of 1,536,000).
- Satellite Ping, Ring: rang x4.3 longer but added 4.6 dB.
  - was `mod = src=macro3 dst=env1.time amount=0.4`
  - now `mod = src=macro3 dst=env1.time amount=0.3`
  - at 1: level +4.6 to +3.4 dB, decay x4.32 to x1.54.
  - at rest: 0 samples differ (of 1,344,000).

Basement (`06-basement.csbank`):

- Concrete Pad, Crush: the crusher's reach was too short to hear.
  - was `mod = src=macro2 dst=p3.bits amount=-0.25` and `mod = src=macro2 dst=p3.rate amount=-0.15`
  - now `amount=-0.5` and `amount=-0.3`
  - at 1: level +0.1 dB, brightness +0.01 to +0.19 octave (the crushing adds aliasing above).
  - at rest: 0 samples differ (of 1,536,000).

Studio 1982 (`07-studio-1982.csbank`):

- Moog Bass, Growl: drive and resonance too shallow to hear.
  - was `mod = src=macro2 dst=p1.drive amount=0.3` and `mod = src=macro2 dst=p1.res amount=0.15`
  - now `amount=0.6` and `amount=0.3`
  - at 1: level +0.4 to +1.9 dB, crest factor -0.3 to -1.4 dB (more saturation), brightness about unchanged.
  - at rest: 0 samples differ (of 1,344,000).

Main Stage (`08-main-stage.csbank`):

- Pluck Drop, Length: +4.1 dB at 1.
  - was `mod = src=macro3 dst=env1.time amount=0.4`
  - now `mod = src=macro3 dst=env1.time amount=0.35`
  - at 1: level +4.1 to +3.6 dB, decay x2.21 to x1.69.
  - at rest: 0 samples differ (of 1,344,000).

Engine Room (`09-engine-room.csbank`, LF line ends):

- Pure Sub, Edge: the sine's shape moved too little.
  - was `mod = src=macro1 dst=g1.shape amount=0.12`
  - now `mod = src=macro1 dst=g1.shape amount=0.3`
  - at 1: harmonics above 100 Hz rise from -74 dB of the total to -20 dB (was -28); level -0.6 to -1.5 dB.
  - at rest: 0 samples differ (of 1,344,000).
- FM Knock, Bright: the low-pass opened over a tone with nothing above it.
  - was `mod = src=macro1 dst=p1.cutoff amount=0.12`
  - now `mod = src=macro1 dst=p1.cutoff amount=0.25` and, below it, `mod = src=macro1 dst=g1.index amount=0.15`
  - at 1: brightness +0.00 to +1.14 octave, level -0.1 to +1.3 dB.
  - at rest: 0 samples differ (of 1,344,000).
- Donk, Ring: resonance too shallow.
  - was `mod = src=macro2 dst=p1.res amount=0.1`
  - now `mod = src=macro2 dst=p1.res amount=0.2`
  - at 1: brightness +0.04 to +0.11 octave, level +0.4 dB. Modest.
  - at rest: 0 samples differ (of 1,344,000).

Clock Tower (`10-clock-tower.csbank`):

- Euclid Pulse, Sweep: the clocked filter wobble was too shallow.
  - was `mod = src=glfo1 dst=p1.cutoff amount=0.12 via=macro4`
  - now `amount=0.25`
  - over 20 s at 1: brightness swing 1.27 to 1.50 octave (was 1.32); level -0.1 dB.
  - at rest: 0 samples differ (of 1,344,000).
- Chord Trigger, Sweep: the same, at the edge of hearing.
  - was `mod = src=glfo1 dst=p1.cutoff amount=0.1 via=macro4`
  - now `amount=0.25`
  - over 20 s at 1: brightness swing 1.61 to 2.30 octave (was 1.85); level -0.2 dB.
  - at rest: 0 samples differ (of 1,344,000).

Night Bus (`13-night-bus.csbank`):

- Whisper Air, Breath: -4.1 dB at 1.
  - was `mod = src=macro1 dst=p2.cutoff amount=0.15`
  - now `amount=0.12`
  - at 1: level -4.1 to -3.5 dB, brightness +2.17 to +2.00 octave.
  - at rest: 0 samples differ (of 1,440,000).
- Fizz Melody, Fizz: +4.1 dB at 1.
  - was `fx = src=macro2 dst=i1.amount amount=0.3`
  - now `amount=0.2`
  - at 1: level +4.1 to +3.2 dB; energy above 3 kHz +0.8 dB, crest -0.7 dB.
  - at rest: 0 samples differ (of 1,344,000).
- Pirate Radio, Push: +4.1 dB at 1.
  - was `fx = src=macro4 dst=i4.amount amount=0.4`
  - now `amount=0.35`
  - at 1: level +4.1 to +3.8 dB, crest -1.4 dB.
  - at rest: 0 samples differ (of 1,344,000).
- Stutter Chords, Steady: +4.4 dB at 1.
  - was `mod = src=step dst=vca amount=0.5 curve=unipolar via=macro4`
  - now `amount=0.4`
  - at 1: level +4.4 to +3.6 dB; the chopping's level swing falls from 5.9 to 2.3 dB (was 1.9), still steady.
  - at rest: 0 samples differ (of 1,344,000).
- Vocal Mask, Vowel: -9.8 dB at 1.
  - was `mod = src=macro1 dst=p1.cutoff amount=0.15`
  - now `amount=0.05`
  - at 1: level -9.8 to -2.1 dB, brightness +0.77 to +0.55 octave.
  - at rest: 0 samples differ (of 1,536,000).
- Trance Glass, Shimmer: the reverb's shimmer barely showed.
  - was `fx = src=macro4 dst=i3.shimmer amount=0.4`
  - now `amount=0.75`
  - at 1: the tail's brightness 855 Hz at rest to 2155 Hz (was 1274), level +2.4 dB.
  - at rest: 0 samples differ (of 1,344,000).
- Bowed Haze, Grit: +5.0 dB at 1.
  - was `fx = src=macro4 dst=i2.amount amount=0.4`
  - now `amount=0.25`
  - at 1: level +5.0 to +3.7 dB, crest -0.9 dB.
  - at rest: 0 samples differ (of 1,440,000).

## Not repaired

Each needs the user's word; the knob is left exactly as it is.

- Basic Wavetable, Grit: the ladder's drive on an open filter mostly adds loudness.
  - at depth 1: +7.7 dB; at 0.55: +2.2 dB with the crest only 0.6 dB lower and no more upper harmonics.
  - a real grit needs a Drive insert; the Basic sounds are kept bare on purpose, so that is the user's call.
- Granular Sky, Air: the glass cloud has nothing above its filter.
  - opening the cutoff twice as far, and lowering the reverb's damping by 0.35, both measured +0.00 octave.
- Random Walk, Bright: the triangle that carries the melody has nothing above the filter either; doubling the cutoff depth gave +0.04 octave.
- Square Grit, Grit: the square is already clipped hard at 26 dB; more drive, or the drive's tone, changes nothing measurable.
- Shimmer Drone, Waver: its filter wobble hides under the shimmer reverb.
  - over 20 s it swings 0.63 octave against 0.46 at rest; doubling the LFO depth reached 0.66 only.
  - the Ten's improved Shimmer Drone (below) moves the drone by other means.
- Buzz Drop, Glide: glide is not a modulation destination, so no macro can turn it.
- Pure Sub's second knob, named "-": there is no name to make true; it routes nothing.
- Fizz Melody, Strings: the strings layer already plays at 0.9 of 1; its -17 dB mix level is not a destination.
- Cut-Up Chords, Chance: the chance rests at 0.7 and the knob can only take it to 1.0, fewer cuts; over 20 s it measured nothing.
- Vinyl Choir, Wander: needs no repair.
  - over a 20 s note it changes the level by +0.1 dB; the review's +5.6 dB came from a 4 s window catching the vowel's first sweep.

## Review knobs that work after all

The delayed note shows these doing what their names say, so they were left alone:

- Sunset Strings Swell (attack x2.2) and Vibrato; Nebula Pad Swell; Grid Keys Decay (release x1.27).
- Grid Keys Autopan: left-right swing 8.9 dB at rest, 13.9 dB at 1.
- Static Hit Crunch: -0.71 octave.
- Deep Field Tide: brightness swing 1.02 to 1.39 octave over 20 s.
- Metal Hit Sizzle (+0.32 octave) and Shudder.
- Pirate Radio Drift: pitch wander 4.9 to 13.8 cents.
- Wheel Stutter Roll and Drop: they act with the mod wheel up, as designed (Drop bends 383 cents).

## Other knobs that do almost nothing

Found by the delayed-note pass, outside the review's list, not touched:

- Boss Bass Tail, SCC Lead Smooth, Gated Pad Wah, Satellite Ping Warble, Live Shimmer Breathe.
- Glass Bell Metal, Crystal Pluck Bright, Siren Snarl and Fade, Prophet Brass Swell, OB Strings Swell.
- Moog Bass Wobble, Pluck Drop Bright and Squelch, 808 Boom Vibrato, Wobble Speed, Fat Analog Vibrato.
- Ratchet Run Bright, Chord Trigger Bite, Tine Clav Wobble.

## Click check

`build/crackle/detect.py` ran on every repaired knob's sweep (the knob ramped 0 to 1 over 5 s on a held note) and on the same note with the knob still.
No sweep has a fault its still note lacks; nothing the repairs add clicks.

What it flags belongs to the sounds, and `docs/research/crackle-investigation.md` already lists each:

- Moog Bass, FM Knock and Pure Sub: one tick at the note's start or end, in the sweep and the still note alike.
- Basic Arp: clicks at its arp notes' attacks (3 in the sweep, 7 in the still note).
- Euclid Pulse: short bursts above 15 kHz at its pluck attacks, -50 to -39 dB.

## Ten weak sounds, improved

The page `build/bank-fixes/listen/ten.html` holds the review's ten weakest sounds, each as it is and improved, both at -20 LUFS on the same phrase.
Served at http://localhost:47650/CoolSynth/build/bank-fixes/listen/ten.html.
Each improved sound is the repository's sound with the repairs above, plus one move:

- Static Hit (Arcade, drums and hits): a per-hit random amount on the noise clock; the hit-to-hit brightness spread goes from 0.09 to 0.22 octave.
- Euclid Pulse (Clock Tower, arp): an octave up, so it no longer sits beside Night Drive; +0.81 octave.
- Moog Bass (Studio 1982, bass): velocity opens the filter envelope much more (`velToP1` 0.15 to 0.4); heard in an accented phrase.
- Sunset Strings (Outrun, strings): a gentle 5.5 Hz vibrato fades in over 0.9 s, so it stops measuring like OB Strings.
- Power-Up (Arcade, texture): the blip and its rise last three times longer (decay 130 to 400 ms, rise 120 to 350 ms).
- Pure Sub (Engine Room, bass): a Drive insert at 0.6 adds upper harmonics, so it is heard on small speakers.
- Sync Lead (Studio 1982, lead): a slow LFO keeps sweeping the synced oscillator while the note holds.
- Shimmer Drone (Observatory, texture): chaos drifts the filter cutoff.
- Clav Keys (Studio 1982, keys): key pressure opens the filter, the clavinet's wah; heard with pressure pressed into the held notes.
- Metal Hit (Basement, drums and hits): velocity opens the second filter, so harder hits ring brighter; +0.31 octave on a hard hit.

The user's picks (D428):

- Taken improved, and in `bank/`: Euclid Pulse, Sunset Strings, Power-Up, Pure Sub, Sync Lead, Shimmer Drone, Metal Hit.
- Kept as they are: Static Hit, Moog Bass, Clav Keys; their macro repairs above still go in.

Levels:

- Pure Sub improved renders 9.4 LU louder than as it is; Power-Up 2.5 LU louder; the rest within 0.5 LU.
- The page hides this by levelling both players to -20 LUFS.
- The seven taken were levelled again for `bank/` (section "For the builder").

Click check of the twenty page renders:

- Moog Bass improved: one click at a soft note's start, -32 dBFS above 3 kHz; as it is has one at -34. It is the mono re-attack the crackle paper describes, made a little brighter by the deeper velocity.
- Pure Sub, both: eight ticks at legato pitch steps, the sine's own (crackle paper); the drive makes them louder, -66 to -53 dBFS above 3 kHz at the worst.
- Euclid Pulse, both: bursts above 15 kHz at its attacks, as before.
- The other fourteen are clean.

The improved sounds' full text, as in `build/bank-fixes/ten_improved.csbank`, before levelling; Static Hit, Moog Bass and Clav Keys improved are not used:

```
# The ten weakest factory sounds of the bank review, each with one move (build/bank-fixes/improved.py).
# Each is the repository's sound with the dead-knob repairs of docs/research/factory-bank-fixes.md, plus the move.

[Static Hit]
room = Arcade
kind = Drums & Hits
# The NES noise channel in short mode, its 93-step buzz on the played note, cut short.
g1 = Noise type=chip chip=short level=0.8
p1 = Off
env1 = attack=0.5 decay=80 sustain=0 release=60 velocity=0.4
mod = src=random dst=g1.clock amount=0.06
voice = env2ToP1=0
mix = level=-3.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Muffle, Crunch, Decay, Vary
macros = names=Muffle,Crunch,Decay,Vary
mod = src=macro1 dst=g1.tone amount=-0.3
mod = src=macro2 dst=g1.clock amount=-0.125
mod = src=macro3 dst=env1.time amount=0.3
mod = src=random dst=g1.clock amount=0.1 via=macro4

[Euclid Pulse]
room = Clock Tower
kind = Arp & Sequence
# A short pulse pluck on a five-in-eight Euclidean rhythm at 1/16.
g1 = VA shape=pulse pw=0.4 oct=1 level=0.8
p1 = Ladder cutoff=1600 res=0.28 key=0.5
env1 = attack=1 decay=200 sustain=0 release=150 velocity=0.4
env2 = attack=1 decay=150 sustain=0 release=100
voice = env2ToP1=0.36
arp = on rate=1/16 pattern=up octaves=1 gate=0.5 rhythm=euclidean pulses=5 steps=8
i1 = Delay sync=on division=1/8. feedback=0.3 mix=0.15
i2 = Reverb size=0.4 damping=0.5 mix=0.1
mix = level=2.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Bright, Nasal, Length, Sweep
macros = names=Bright,Nasal,Length,Sweep
mod = src=macro1 dst=p1.cutoff amount=0.12
mod = src=macro2 dst=g1.pw amount=-0.2
mod = src=macro3 dst=env1.time amount=0.4
mod = src=macro3 dst=env2.time amount=0.4
mod = src=glfo1 dst=p1.cutoff amount=0.25 via=macro4
# Effect routes of the macros (drafted 2026-11-15 for the user's review, D179)
fx = src=macro3 dst=i1.feedback amount=0.2

[Moog Bass]
room = Studio 1982
kind = Bass
g1 = VA shape=saw sub=0.5 level=0.8
g2 = VA shape=saw oct=-1 fine=3 level=0.5
p1 = Ladder cutoff=330 res=0.35 key=0.3 drive=4 bass=0.7
env1 = attack=1 decay=400 sustain=0.9 release=80 velocity=0.4
env2 = attack=1 decay=280 sustain=0.15 release=120
voice = env2ToP1=0.36 velToP1=0.4 glide=30
play = mode=legato priority=low glideLegato=on
mix = level=-6.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Open, Growl, Decay, Wobble
macros = names=Open,Growl,Decay,Wobble
mod = src=macro1 dst=p1.cutoff amount=0.15
mod = src=macro2 dst=p1.drive amount=0.6
mod = src=macro2 dst=p1.res amount=0.3
mod = src=macro3 dst=env1.time amount=0.3
mod = src=macro3 dst=env2.time amount=0.3
mod = src=lfo1 dst=p1.cutoff amount=0.06 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.25

[Sunset Strings]
room = Outrun
kind = Strings
# Two four-saw stacks spread left and right through a gentle low-pass, a slow phaser and a hall.
g1 = VA shape=saw unison=4 detune=12 spread=0.8 pan=-0.3 fine=-4 level=0.6
g2 = VA shape=saw unison=4 detune=12 spread=0.8 pan=0.3 fine=4 level=0.6
p1 = Ladder mode=lp12 cutoff=2800 res=0.08 key=0.5
env1 = attack=700 decay=1500 sustain=1 release=1200 velocity=0.3
lfo2 = shape=sine rate=5.5 fade=900 retrigger=on
mod = src=lfo2 dst=pitch amount=0.003
voice = env2ToP1=0 drift=4
i1 = Phaser rate=0.3 depth=0.5
i2 = Reverb size=0.8 damping=0.45 mix=0.3
mix = level=-9.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Bright, Ensemble, Swell, Vibrato
macros = names=Bright,Ensemble,Swell,Vibrato
mod = src=macro1 dst=p1.cutoff amount=0.1
mod = src=macro2 dst=g1.detune amount=0.12
mod = src=macro2 dst=g2.detune amount=0.12
mod = src=macro3 dst=env1.time amount=0.35
mod = src=lfo1 dst=pitch amount=0.003 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.4

[Power-Up]
room = Arcade
kind = Texture & FX
# The NES's square bleep that rises an octave in 120 ms and stops. Buzz brings in the duty sweep.
g1 = Chip chip=nes wave=pulse duty=0.5 seq=dutysweep depth=0 level=0.75
p1 = Off
env1 = attack=1 decay=400 sustain=0 release=30
env2 = attack=350 attackCurve=0 decay=1 sustain=1 release=30
mod = src=env2 dst=pitch amount=0.25
voice = env2ToP1=0
mix = level=-6
master = 4.5
# Macros (drafted 2026-11-15 for the user's review, D177): Thin, Buzz, Length, Warble
macros = names=Thin,Buzz,Length,Warble
mod = src=macro1 dst=g1.duty amount=-0.375
mod = src=macro2 dst=g1.depth amount=1
mod = src=macro3 dst=env1.time amount=0.3
mod = src=macro3 dst=env2.time amount=0.5
mod = src=lfo1 dst=pitch amount=0.04 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.75

[Pure Sub]
room = Engine Room
kind = Bass
g1 = VA shape=sine level=0.9
p1 = Off
env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3
voice = env2ToP1=0
play = mode=legato
i1 = Drive amount=0.6 mix=0.6
mix = level=-8.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Edge, (none), Release, Vibrato
macros = names=Edge,-,Release,Vibrato
mod = src=macro1 dst=g1.shape amount=0.3
mod = src=macro3 dst=env1.time amount=0.5
mod = src=lfo1 dst=pitch amount=0.004 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.36

[Sync Lead]
room = Studio 1982
kind = Lead
# G1 is the silent master; G2 is synced to it a fifth and a bit higher. The filter envelope
# also sweeps the slave's pitch down from two octaves above, the Prophet-5 poly-mod sync sweep.
g1 = VA shape=saw level=0
g2 = VA shape=saw combine=sync semi=7 fine=30 level=0.85
g3 = VA shape=saw oct=-1 level=0.3
p1 = Ladder cutoff=3600 res=0.2 key=0.5
env1 = attack=3 decay=300 sustain=1 release=160
env2 = attack=2 decay=700 sustain=0.25 release=200
mod = src=env2 dst=g2.pitch amount=0.5
lfo2 = shape=triangle rate=0.5 retrigger=off
mod = src=lfo2 dst=g2.pitch amount=0.1
voice = env2ToP1=0.22 glide=45
play = mode=mono
i1 = Delay time=330 feedback=0.3 mix=0.18
i2 = Reverb size=0.4 damping=0.5 mix=0.1
mix = level=-1.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Edge, Zap, Sweep, Vibrato
macros = names=Edge,Zap,Sweep,Vibrato
mod = src=macro1 dst=g2.pitch amount=0.125
mod = src=macro1 dst=p1.cutoff amount=0.06
mod = src=env2 dst=g2.pitch amount=0.2 via=macro2
mod = src=macro3 dst=env2.time amount=0.3
mod = src=macro3 dst=env1.time amount=0.2
mod = src=lfo1 dst=pitch amount=0.006 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.4
# Effect routes of the macros (drafted 2026-11-15 for the user's review, D179)
fx = src=macro3 dst=i1.feedback amount=0.2

[Shimmer Drone]
room = Observatory
kind = Texture & FX
# A dark saw and sine held under a plate that sends its own tail back an octave higher, again
# and again, so a haze of rising octaves hangs above every note.
g1 = VA shape=saw level=0.5
g2 = VA shape=sine rand=0 level=0.6
p1 = SVF mode=lp cutoff=1800 res=0.1 key=0.3
env1 = attack=1500 decay=2000 sustain=1 release=5000
chaos = rate=0.5
mod = src=chaos dst=p1.cutoff amount=0.25
voice = env2ToP1=0 drift=3
i1 = Reverb size=0.85 damping=0.35 mix=0.45 predelay=40 lowcut=120 shimmer=0.6
mix = level=-19
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Glow, Grit, Swell, Waver
macros = names=Glow,Grit,Swell,Waver
mod = src=macro1 dst=p1.cutoff amount=0.15
mod = src=macro2 dst=p1.drive amount=0.4
mod = src=macro2 dst=p1.res amount=0.2
mod = src=macro3 dst=env1.time amount=0.25
mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4
mod = src=macro4 dst=lfo1.rate amount=-0.6
# Effect routes of the macros (drafted 2026-11-15 for the user's review, D179)
fx = src=macro1 dst=i1.shimmer amount=0.15
fx = src=macro3 dst=i1.size amount=0.05
fx = src=macro4 dst=i1.modulation amount=0.3

[Clav Keys]
room = Studio 1982
kind = Keys
g1 = VA shape=pulse pw=0.28 level=0.8
p1 = Ladder cutoff=1500 res=0.3 key=1
p2 = Ladder mode=hp12 cutoff=160 res=0
env1 = attack=0.5 decay=320 sustain=0.2 release=70 velocity=0.8 decayCurve=-0.8
env2 = attack=0.5 decay=110 sustain=0 release=80 decayCurve=-0.8
mod = src=at dst=p1.cutoff amount=0.4
voice = env2ToP1=0.32 velToP1=0.2
i1 = Drive amount=0.12 mix=0.6
mix = level=-7
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Treble, Quack, Decay, Wah
macros = names=Treble,Quack,Decay,Wah
mod = src=macro1 dst=p1.cutoff amount=0.12
mod = src=macro2 dst=p1.res amount=0.2
mod = src=macro2 dst=g1.pw amount=-0.12
mod = src=macro3 dst=env1.time amount=0.3
mod = src=macro3 dst=env2.time amount=0.3
mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.25

[Metal Hit]
room = Basement
kind = Drums & Hits
# A saw ring-modulated by a second saw at the inharmonic ratio 2.76 (17.58 semitones up), hard
# driven per voice and cut short: a clang that never settles into a pitch.
g1 = VA shape=saw level=0.25
g2 = VA shape=saw combine=ring amount=1 oct=1 semi=6 fine=-42 level=0.8
p1 = Drive curve=hard drive=14 tone=0.8 mix=1
p2 = Ladder cutoff=4500 res=0.2 key=0.5
env1 = attack=0.5 decay=250 sustain=0 release=200 velocity=0.5
mod = src=velocity dst=p2.cutoff amount=0.2
voice = env2ToP1=0
i1 = Reverb size=0.3 damping=0.4 mix=0.2
mix = level=0.5
master = 0
# Macros (drafted 2026-11-15 for the user's review, D177): Sizzle, Crunch, Length, Shudder
macros = names=Sizzle,Crunch,Length,Shudder
mod = src=macro1 dst=p2.cutoff amount=0.12
mod = src=macro1 dst=p1.tone amount=0.2
mod = src=macro2 dst=p1.drive amount=0.06
mod = src=macro2 dst=p2.res amount=0.1
mod = src=macro3 dst=env1.time amount=0.2
mod = src=lfo1 dst=g2.pitch amount=0.03 via=macro4
mod = src=macro4 dst=lfo1.rate amount=0.5
```
