# CoolSynth's facts for prototypes

Version 0.29.0.
Generated from the code by the test group "Prototyping facts" (tests/PrototypingFactsTests.cpp): never edit by hand.
After a change to the code, run that group with COOLSYNTH_WRITE_FACTS=1 and commit the result; without it the group fails while a file is stale.

## The files

- settings.json: every parameter of the plugin, in the host's order: id, the name a DAW shows, group, layer, kind, range, default, unit, choices.
- modules.json: every module type per slot kind (sources, filters and shapers, a layer's effects, master effects) with its knobs, as the engine describes them and the panel names them.
  - cardKnobs: the knobs a card shows at normal size, in the card's order.
  - firstSlotCardKnobs: a filter's card in P1, the Env knob second; firstSlotEnv is the setting Env moves (layer A's id).
  - restKnobs: the knobs behind a card's arrow, in order; shown: a setting's words at its lowest and highest value.
  - sourceExtras: the settings every source slot has besides its type's knobs.
- parts.json: the panel's named parts, the names the app's MCP server reads and clicks, with kind, the setting each moves and its bounds in the 1280-wide panel's pixels.
  - Three states of the bar's view switch: Controls, Play and Keys shown with the Editor hidden (play), Controls, the Editor on layer A and Keys, as the panel first opens (layerA), the Matrix tab (matrix); the sound Supersaw, the Ice look.
- looks.json: the two looks, Ice and Fresh, every colour by the code's name; the fonts with their files and sizes; the panel's named measures.
- FACTS.md: this page, the same facts in short lines.

## Reading an id

- pA. / pB.: layer A / layer B (layer "A" or "B"); an id without either belongs to the whole sound (layer null)
- pX.g1-g3: the layer's sources (group source)
- pX.p1-p3: the layer's filters and shapers (group filter)
- pX.i1-i6: the layer's effects (group effect)
- f1-f6: the master effects, after the layers are mixed (group masterEffect)
- <slot>.type: the slot's type, one of modules.json's types for that slot kind; Off is a type
- <slot>.p1-p12 (pN of a slot): generic knob whose meaning follows the slot's type, see modules.json (generic true, stored 0 to 1, its name and range the type's)
- <slot>.on: the slot's switch; pX.gN.level, .pan, .oct, .semi, .fine, .key, .combine, .amount, .norm: every source slot's own settings (modules.json sourceExtras)
- pX.env1-env3: the layer's envelopes, env1 the amp envelope (group envelope)
- pX.lfo1, pX.lfo2: per-voice LFOs (group lfo); pX.glfo1, pX.glfo2: the layer's global LFOs (group layerLfo)
- pX.genv: the layer's global envelope (group layerEnvelope)
- pX.step: the step sequencer (group stepSequencer); pX.chaos: the chaos source (group chaos)
- pX.follow: the layer's envelope follower, Input, Attack, Release and Gain (group follower)
- pX.voice: glide, drift and the like (group voice); pX.play: mode, voices, unison, bend (group play)
- pX.mix: the layer's level, pan, pitch, key and velocity range, effects share (group mix)
- pX.mod1-mod24: the modulation matrix's rows; pX.fx1-fx8: the effect routes (both group matrix)
- pX.chord, chord: a layer's chord and the sound's (group chord)
- pX.arp*, arp*, pX.ownArp: a layer's arpeggiator, the sound's, and whether a layer plays its own (group arp)
- macro1-macro8: the sound's macros (group macro)
- part.*: between the layers: mode, velocity split, balance, detune, spread (group mix, layer null)
- masterGainDb, brightness, space, volumeA, volumeB, volumeFx, volumeMaster, masterBoost and arpInternalTempoBpm (the tempo while no host plays): the sound's master settings (group master)
- anything else: group other

Units:

- %: stored 0 to 1 and shown times 100 (0.25 is 25 %)
- Hz: shown as kHz from 1000; ms: shown as s from 1000
- st: semitones; ct: cents; dB: decibels
- an empty unit: a plain number, a choice or a switch
- shown (settings.json): the text at min and at max, given where the number shown is not the stored one (a volume fader's 0 to 1 shown in dB)

## Counts

- 1333 settings.
  - arp: 53
  - chaos: 2
  - chord: 24
  - effect: 168
  - envelope: 84
  - filter: 84
  - follower: 8
  - layerEnvelope: 26
  - layerLfo: 36
  - lfo: 36
  - macro: 8
  - master: 10
  - masterEffect: 84
  - matrix: 384
  - mix: 24
  - play: 18
  - source: 156
  - stepSequencer: 104
  - voice: 24
- source slots (g1, g2, g3): 11 types, Off included.
- filter slots (p1, p2, p3): 9 types, Off included.
- effect slots (i1, i2, i3, i4, i5, i6): 16 types, Off included.
- masterEffect slots (f1, f2, f3, f4, f5, f6): 16 types, Off included.
- Parts: 292 names in all.
  - play: 113
  - layerA: 223
  - matrix: 138
- Panel: 1280 wide, 673 high in the play state, 994 as it first opens.

## Module types and their knobs

Each type: its stored name, the name the panel shows, its index in the type choice, then its knobs p1, p2 ... in order.
A sub-line gives the card's knobs at normal size, in the card's order.

### Sources (source: g1, g2, g3)

- Off (index 0): no knobs
- VA (index 1): Shape, Pulse Width, Unison, Detune, Spread, Mix, Phase Rand, Sub
  - card: Shape, Semitone, Fine, Octave
  - behind the arrow: Level, Pan, Unison, Detune, Pulse Width, Spread, Mix, Phase Rand, Sub, Key Track
- Noise (index 2): Type, Tone, Resonance, Chip Mode, Clock, Width
  - card: Type, Tone, Resonance, Level
  - behind the arrow: Chip Mode, Clock, Width, Pan, Octave, Fine, Semitone, Key Track
- FM2 (index 3): Ratio, Fine, Index, Feedback, Carrier, Mix
  - card: Ratio, Index, Feedback, Level
  - behind the arrow: Fine, Carrier, Mix, Pan, Octave, Fine, Semitone, Key Track
- FM4 (index 4): Algorithm, Op 2 Ratio, Op 3 Ratio, Op 4 Ratio, Op 2 Level, Op 3 Level, Op 4 Level, Feedback, Op 1 Wave, Op 2 Wave, Op 3 Wave, Op 4 Wave
  - card: Algorithm, Op 2 Level, Feedback, Level
  - behind the arrow: Op 2 Ratio, Op 3 Ratio, Op 4 Ratio, Op 3 Level, Op 4 Level, Op 1 Wave, Op 2 Wave, Op 3 Wave, Op 4 Wave, Pan, Octave, Fine, Semitone, Key Track
- Wavetable (index 5): Table, Position, Unison, Detune, Spread, Phase Rand
  - card: Table, Position, Detune, Level
  - behind the arrow: Unison, Spread, Phase Rand, Pan, Octave, Fine, Semitone, Key Track
- String (index 6): Decay, Damping, Pick, Pick Position, Release Damp, Excitation
  - card: Decay, Damping, Pick Position, Level
  - behind the arrow: Pick, Release Damp, Excitation, Pan, Octave, Fine, Semitone, Key Track
- Modal (index 7): Material, Decay, Hardness, Strike Pos, Damping, Release Damp
  - card: Material, Decay, Hardness, Level
  - behind the arrow: Strike Pos, Damping, Release Damp, Pan, Octave, Fine, Semitone, Key Track
- Sample (index 8): Sample, Start, Loop, Loop Start, Loop End, Loop Fade, Reverse, Style, Slices, Count, Sensitivity, First Key
  - card: Sample, Start, End, Loop
  - behind the arrow: Level, Loop Start, Loop End, Loop Fade, Reverse, Style, Slices, Count, Sensitivity, First Key, Pan, Octave, Fine, Semitone, Key Track, Normalize, Tune, Files
- Grain (index 9): Sample, Position, Scan, Size, Density, Spray, Pitch Spray, Spread
  - card: Sample, Position, Size, Level
  - behind the arrow: Scan, Density, Spray, Pitch Spray, Spread, Pan, Octave, Fine, Semitone, Key Track, Normalize, Tune
- Chip (index 10): Chip, Wave, Duty, Table, Sequence, Speed, Depth, Decay, Sweep, Frame, Output, Raw
  - card: Chip, Wave, Duty, Level
  - behind the arrow: Table, Sequence, Speed, Depth, Decay, Sweep, Frame, Output, Raw, Pan, Octave, Fine, Semitone, Key Track

### Filters and shapers (filter: p1, p2, p3)

- Off (index 0): no knobs
- Ladder (index 1): Cutoff, Resonance, Drive, Key Track, Mode, Bass, Source 3 To Cutoff, Leak
  - card: Cutoff, Resonance, Mode, Drive
  - behind the arrow: Key Track, Bass, Source 3 To Cutoff, Leak
  - card in P1: Cutoff, Env, Resonance, Mode (Env is pA.voice.env2ToP1)
- SVF (index 2): Cutoff, Resonance, Drive, Key Track, Mode, Morph, Character, Curve
  - card: Cutoff, Resonance, Mode, Drive
  - behind the arrow: Key Track, Morph, Character, Curve
  - card in P1: Cutoff, Env, Resonance, Mode (Env is pA.voice.env2ToP1)
- Crusher (index 3): Bits, Rate, Mix
  - card: Bits, Rate, Mix
  - card in P1: Bits, Env, Rate, Mix (Env is pA.voice.env2ToP1)
- Folder (index 4): Drive, Symmetry, Mix
  - card: Drive, Symmetry, Mix
  - card in P1: Drive, Env, Symmetry, Mix (Env is pA.voice.env2ToP1)
- Drive, shown as Saturator (index 5): Drive, Curve, Tone, Mix
  - card: Drive, Curve, Tone, Mix
  - card in P1: Drive, Env, Curve, Tone (Env is pA.voice.env2ToP1)
- Formant (index 6): Vowel, Size, Resonance, Mix
  - card: Vowel, Size, Resonance, Mix
  - card in P1: Vowel, Env, Size, Resonance (Env is pA.voice.env2ToP1)
- Comb (index 7): Tune, Feedback, Damping, Key Track, Polarity, Mix
  - card: Tune, Feedback, Damping, Mix
  - behind the arrow: Key Track, Polarity
  - card in P1: Tune, Env, Feedback, Damping (Env is pA.voice.env2ToP1)
- Diode (index 8): Cutoff, Resonance, Drive, Key Track, Mode
  - card: Cutoff, Resonance, Mode, Drive
  - behind the arrow: Key Track
  - card in P1: Cutoff, Env, Resonance, Mode (Env is pA.voice.env2ToP1)

### A layer's effects (effect: i1, i2, i3, i4, i5, i6)

- Off (index 0): no knobs
- Drive, shown as Distortion (index 1): Amount, Mix
  - card: Amount, Mix
- LoFi (index 2): Wow, Flutter, Hiss, Crackle, Bandwidth, Bits, Rate, Mix
  - card: Wow, Bandwidth, Bits, Mix
  - behind the arrow: Flutter, Hiss, Crackle, Rate
- Phaser (index 3): Rate, Depth
  - card: Rate, Depth
- Flanger (index 4): Rate, Depth, Feedback, Mix
  - card: Rate, Depth, Feedback, Mix
- Chorus (index 5): Rate, Depth, Mix
  - card: Rate, Depth, Mix
- Delay (index 6): Time, Feedback, Mix, Sync, Division, Mode
  - card: Time, Feedback, Mix, Mode
  - behind the arrow: Sync, Division
- Reverb (index 7): Size, Damping, Mix, Pre-Delay, Low Cut, Modulation, Shimmer
  - card: Size, Damping, Mix, Shimmer
  - behind the arrow: Pre-Delay, Low Cut, Modulation
  - Size reads 1.6 s to 43 s
- Compressor (index 8): Amount, Mix
  - card: Amount, Mix
- EQ (index 9): Low, Tilt, High
  - card: Low, Tilt, High
- Pump (index 10): Depth, Division, Release
  - card: Depth, Division, Release
- Grain (index 11): Size, Density, Position, Spray, Pitch, Spread, Freeze, Mix
  - card: Size, Density, Pitch, Mix
  - behind the arrow: Position, Spray, Spread, Freeze
- Room (index 12): Size, Damping, Width, Mix
  - card: Size, Damping, Width, Mix
  - Size reads 0.10 s to 1.2 s
- Pitch (index 13): Pitch, Fine, Spread, Mix, Delay, Sync, Division, Feedback, Mode, Window, Character
  - card: Pitch, Fine, Spread, Mix
  - behind the arrow: Delay, Sync, Division, Feedback, Mode, Window, Character
- Stutter (index 14): Interval, Offset, Chance, Hold, Grid, Gate, Variation, Roll, Pitch, Decay, Reverse, Mode
  - card: Interval, Chance, Roll, Mode
  - behind the arrow: Offset, Hold, Grid, Gate, Variation, Pitch, Decay, Reverse
- Vintage Chorus (index 15): Rate, Depth, Mix, Width, Low Cut
  - card: Rate, Depth, Mix, Width
  - behind the arrow: Low Cut

### Master effects (masterEffect: f1, f2, f3, f4, f5, f6)

- The same types and knobs as effect.

### Every source slot's own settings (sourceExtras)

- level: Level, 0 to 1 %, default 0.8
- pan: Pan, -1 to 1, default 0
- oct: Octave, -2 to 2, default 0
- semi: Semitone, -12 to 12, default 0
- fine: Fine, -50 to 50 ct, default 0
- key: Key Track, off or on, default on
- combine: Combine, choice of 6: Off, Sync, Ring, FM, AM, Live; default Off
- amount: Combine Amount, 0 to 1 %, default 0.5
- on: On, off or on, default on
- norm: Normalize, off or on, default on
- tune: Tune, choice of 2: Off, Auto; default Off
- files: Files, choice of 4: Kit, Keymap, Round Robin, Random; default Kit
- end: End, 0 to 1 %, default 1

## Settings outside the slots

Layer A's are listed; layer B has the same under pB. Matrix rows mod2 to mod24, effect routes fx2 to fx8 and steps s2 to s16
have the same fields as the first.

### macro

- macro1: Macro 1, 0 to 1 %, default 0
- macro2: Macro 2, 0 to 1 %, default 0
- macro3: Macro 3, 0 to 1 %, default 0
- macro4: Macro 4, 0 to 1 %, default 0
- macro5: Macro 5, 0 to 1 %, default 0
- macro6: Macro 6, 0 to 1 %, default 0
- macro7: Macro 7, 0 to 1 %, default 0
- macro8: Macro 8, 0 to 1 %, default 0

### voice

- pA.voice.glide: A Glide, 0 to 5000 ms, default 0
- pA.voice.env2ToP1: A Env 2 to P1, -1 to 1 %, default 0.2
- pA.voice.velToP1: A Velocity to P1, -1 to 1 %, default 0
- pA.voice.glideMode: A Glide Mode, choice of 2: Time, Rate; default Time
- pA.voice.glideDown: A Glide Down, 0.25 to 4, default 1
- pA.voice.drift: A Drift, 0 to 25 ct, default 0
- pA.voice.wheelToLfo1: A Wheel to LFO 1, 0 to 1 %, default 0
- pA.voice.env2Target: A Env 2 Target, choice of 4: Cutoff, Pitch, Pitch 2, Cutoff + Pitch 2; default Cutoff
- pA.voice.wheelToGlfo1: A Wheel to Global LFO 1, 0 to 1 %, default 0
- pA.voice.accent: A Accent, 0 to 1 %, default 0
- pA.voice.accentThreshold: A Accent Threshold, 1 to 127, default 100
- pA.voice.slide: A Slide, 0 to 500 ms, default 0

### master

- brightness: Brightness, -1 to 1 %, default 0
- space: Space, -1 to 1 %, default 0
- volumeMaster: Master Volume, 0 to 1 dB, default 1 (shown off to 0.0 dB)
- arpInternalTempoBpm: Internal BPM, 40 to 240 BPM, default 120
- masterGainDb: Master Gain, -60 to 6 dB, default -6
- volumeA: Layer A Volume, 0 to 1 dB, default 1 (shown off to 0.0 dB)
- volumeB: Layer B Volume, 0 to 1 dB, default 1 (shown off to 0.0 dB)
- volumeFx: Effects Volume, 0 to 1 dB, default 1 (shown off to 0.0 dB)
- masterBoost: Master Boost, 0 to 12 dB, default 0
- soundOwnTempo: Own Tempo, off or on, default off

### mix

- part.mode: Layer Mode, choice of 3: Stack, Split, Velocity; default Stack
- part.velSplit: Velocity Split, 2 to 127, default 64
- part.velFade: Velocity Fade, 0 to 64, default 16
- part.balance: Layer Balance, -1 to 1, default 0 (shown A 100% to B 100%)
- part.detune: Layer Detune, 0 to 50 ct, default 0
- part.spread: Layer Spread, 0 to 1 %, default 0
- pA.mix.level: A Layer Level, -60 to 6 dB, default 0 (shown off to 6.0 dB)
- pA.mix.pan: A Layer Pan, -1 to 1, default 0
- pA.mix.transpose: A Layer Transpose, -36 to 36, default 0
- pA.mix.fine: A Layer Fine, -100 to 100 ct, default 0
- pA.mix.keyLow: A Key Low, 0 to 127, default 0
- pA.mix.keyHigh: A Key High, 0 to 127, default 59
- pA.mix.velLow: A Velocity Low, 1 to 127, default 1
- pA.mix.velHigh: A Velocity High, 1 to 127, default 127
- pA.mix.fx: A Layer Effects, 0 to 1 %, default 1

### arp

- arpEnabled: Arp, off or on, default off
- arpRateDivision: Arp Rate, choice of 6: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32; default 1/16
- arpPattern: Arp Pattern, choice of 11: Up, Down, Up/Down, As Played, Converge, Diverge, Inside, Outside, Random, Random Walk, Chord; default Up
- arpOctaveRange: Arp Octaves, 1 to 3, default 1
- arpGate: Arp Gate, 0 to 1 %, default 0.5
- arpSwing: Arp Swing, 0 to 0.75 %, default 0
- arpChance: Arp Chance, 0 to 1 %, default 1
- arpRatchetCount: Arp Ratchet, choice of 4: Off, x2, x3, x4; default Off
- arpRatchetChance: Arp Ratchet Chance, 0 to 1 %, default 0
- arpAccentEvery: Arp Accent Every, choice of 4: Off, /2, /3, /4; default Off
- arpAccentAmount: Arp Accent Amount, 0 to 1 %, default 0
- arpRhythm: Arp Rhythm, choice of 2: Straight, Euclidean; default Straight
- arpEuclideanPulses: Arp Euclidean Pulses, 1 to 16, default 4
- arpEuclideanSteps: Arp Euclidean Steps, 1 to 16, default 8
- arpEuclideanRotation: Arp Euclidean Rotation, 0 to 15, default 0
- arpLatch: Arp Latch, off or on, default off
- arpNewPatterns: Arp New Patterns, off or on, default off
- pA.ownArp: A Own Arp, off or on, default off
- pA.arpEnabled: A Arp, off or on, default off
- pA.arpRateDivision: A Arp Rate, choice of 6: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32; default 1/16
- pA.arpPattern: A Arp Pattern, choice of 11: Up, Down, Up/Down, As Played, Converge, Diverge, Inside, Outside, Random, Random Walk, Chord; default Up
- pA.arpOctaveRange: A Arp Octaves, 1 to 3, default 1
- pA.arpGate: A Arp Gate, 0 to 1 %, default 0.5
- pA.arpSwing: A Arp Swing, 0 to 0.75 %, default 0
- pA.arpChance: A Arp Chance, 0 to 1 %, default 1
- pA.arpRatchetCount: A Arp Ratchet, choice of 4: Off, x2, x3, x4; default Off
- pA.arpRatchetChance: A Arp Ratchet Chance, 0 to 1 %, default 0
- pA.arpAccentEvery: A Arp Accent Every, choice of 4: Off, /2, /3, /4; default Off
- pA.arpAccentAmount: A Arp Accent Amount, 0 to 1 %, default 0
- pA.arpRhythm: A Arp Rhythm, choice of 2: Straight, Euclidean; default Straight
- pA.arpEuclideanPulses: A Arp Euclidean Pulses, 1 to 16, default 4
- pA.arpEuclideanSteps: A Arp Euclidean Steps, 1 to 16, default 8
- pA.arpEuclideanRotation: A Arp Euclidean Rotation, 0 to 15, default 0
- pA.arpLatch: A Arp Latch, off or on, default off
- pA.arpNewPatterns: A Arp New Patterns, off or on, default off

### chord

- chord.type: Chord, choice of 14: Off, Octave, Fifth, Major, Minor, Sus2, Sus4, Major 7, Minor 7, Dominant 7, Major 9, Minor 9 and 2 more; default Off
- chord.strum: Chord Strum, -200 to 200 ms, default 0
- chord.n1: Learned Note 1, 0 to 36, default 0
- chord.n2: Learned Note 2, 0 to 36, default 0
- chord.n3: Learned Note 3, 0 to 36, default 0
- chord.n4: Learned Note 4, 0 to 36, default 0
- chord.n5: Learned Note 5, 0 to 36, default 0
- chord.learn: Chord Learn, off or on, default off
- pA.chord.type: A Chord, choice of 14: Off, Octave, Fifth, Major, Minor, Sus2, Sus4, Major 7, Minor 7, Dominant 7, Major 9, Minor 9 and 2 more; default Off
- pA.chord.strum: A Chord Strum, -200 to 200 ms, default 0
- pA.chord.n1: A Learned Note 1, 0 to 36, default 0
- pA.chord.n2: A Learned Note 2, 0 to 36, default 0
- pA.chord.n3: A Learned Note 3, 0 to 36, default 0
- pA.chord.n4: A Learned Note 4, 0 to 36, default 0
- pA.chord.n5: A Learned Note 5, 0 to 36, default 0
- pA.chord.learn: A Chord Learn, off or on, default off

### envelope

- pA.env1.delay: A Env 1 Delay, 0 to 5000 ms, default 0
- pA.env1.attack: A Env 1 Attack, 0.5 to 10000 ms, default 2
- pA.env1.hold: A Env 1 Hold, 0 to 5000 ms, default 0
- pA.env1.decay: A Env 1 Decay, 1 to 20000 ms, default 300
- pA.env1.sustain: A Env 1 Sustain, 0 to 1 %, default 1
- pA.env1.release: A Env 1 Release, 1 to 20000 ms, default 300
- pA.env1.attackCurve: A Env 1 Attack Curve, -1 to 1, default -0.3
- pA.env1.decayCurve: A Env 1 Decay Curve, -1 to 1, default -0.6
- pA.env1.releaseCurve: A Env 1 Release Curve, -1 to 1, default -0.6
- pA.env1.velocity: A Env 1 Velocity, 0 to 1 %, default 1
- pA.env1.keyTime: A Env 1 Key Time, 0 to 1 %, default 0
- pA.env1.loop: A Env 1 Loop, off or on, default off
- pA.env1.oneShot: A Env 1 One Shot, off or on, default off
- pA.env2.delay: A Env 2 Delay, 0 to 5000 ms, default 0
- pA.env2.attack: A Env 2 Attack, 0.5 to 10000 ms, default 2
- pA.env2.hold: A Env 2 Hold, 0 to 5000 ms, default 0
- pA.env2.decay: A Env 2 Decay, 1 to 20000 ms, default 400
- pA.env2.sustain: A Env 2 Sustain, 0 to 1 %, default 0.3
- pA.env2.release: A Env 2 Release, 1 to 20000 ms, default 400
- pA.env2.attackCurve: A Env 2 Attack Curve, -1 to 1, default -0.3
- pA.env2.decayCurve: A Env 2 Decay Curve, -1 to 1, default -0.6
- pA.env2.releaseCurve: A Env 2 Release Curve, -1 to 1, default -0.6
- pA.env2.velocity: A Env 2 Velocity, 0 to 1 %, default 0
- pA.env2.keyTime: A Env 2 Key Time, 0 to 1 %, default 0
- pA.env2.loop: A Env 2 Loop, off or on, default off
- pA.env2.oneShot: A Env 2 One Shot, off or on, default off
- pA.env3.delay: A Env 3 Delay, 0 to 5000 ms, default 0
- pA.env3.attack: A Env 3 Attack, 0.5 to 10000 ms, default 5
- pA.env3.hold: A Env 3 Hold, 0 to 5000 ms, default 0
- pA.env3.decay: A Env 3 Decay, 1 to 20000 ms, default 500
- pA.env3.sustain: A Env 3 Sustain, 0 to 1 %, default 0.5
- pA.env3.release: A Env 3 Release, 1 to 20000 ms, default 500
- pA.env3.attackCurve: A Env 3 Attack Curve, -1 to 1, default -0.3
- pA.env3.decayCurve: A Env 3 Decay Curve, -1 to 1, default -0.6
- pA.env3.releaseCurve: A Env 3 Release Curve, -1 to 1, default -0.6
- pA.env3.velocity: A Env 3 Velocity, 0 to 1 %, default 0
- pA.env3.keyTime: A Env 3 Key Time, 0 to 1 %, default 0
- pA.env3.loop: A Env 3 Loop, off or on, default off
- pA.env3.oneShot: A Env 3 One Shot, off or on, default off
- pA.env1.times: A Env 1 Times, 0.0625 to 16 %, default 1
- pA.env2.times: A Env 2 Times, 0.0625 to 16 %, default 1
- pA.env3.times: A Env 3 Times, 0.0625 to 16 %, default 1

### lfo

- pA.lfo1.shape: A LFO 1 Shape, choice of 8: Sine, Triangle, Saw Up, Saw Down, Square, S&H, Smooth Random, Steps; default Sine
- pA.lfo1.rate: A LFO 1 Rate, 0.01 to 50 Hz, default 2
- pA.lfo1.sync: A LFO 1 Sync, off or on, default off
- pA.lfo1.division: A LFO 1 Division, choice of 16: 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T and 4 more; default 1/4
- pA.lfo1.phase: A LFO 1 Phase, 0 to 360 °, default 0
- pA.lfo1.retrigger: A LFO 1 Retrigger, off or on, default on
- pA.lfo1.delay: A LFO 1 Delay, 0 to 10000 ms, default 0
- pA.lfo1.fade: A LFO 1 Fade In, 0 to 10000 ms, default 0
- pA.lfo1.oneShot: A LFO 1 One Shot, off or on, default off
- pA.lfo2.shape: A LFO 2 Shape, choice of 8: Sine, Triangle, Saw Up, Saw Down, Square, S&H, Smooth Random, Steps; default Sine
- pA.lfo2.rate: A LFO 2 Rate, 0.01 to 50 Hz, default 2
- pA.lfo2.sync: A LFO 2 Sync, off or on, default off
- pA.lfo2.division: A LFO 2 Division, choice of 16: 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T and 4 more; default 1/4
- pA.lfo2.phase: A LFO 2 Phase, 0 to 360 °, default 0
- pA.lfo2.retrigger: A LFO 2 Retrigger, off or on, default on
- pA.lfo2.delay: A LFO 2 Delay, 0 to 10000 ms, default 0
- pA.lfo2.fade: A LFO 2 Fade In, 0 to 10000 ms, default 0
- pA.lfo2.oneShot: A LFO 2 One Shot, off or on, default off

### layerLfo

- pA.glfo1.shape: A Global LFO 1 Shape, choice of 8: Sine, Triangle, Saw Up, Saw Down, Square, S&H, Smooth Random, Steps; default Sine
- pA.glfo1.rate: A Global LFO 1 Rate, 0.01 to 50 Hz, default 2
- pA.glfo1.sync: A Global LFO 1 Sync, off or on, default on
- pA.glfo1.division: A Global LFO 1 Division, choice of 16: 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T and 4 more; default 1/4
- pA.glfo1.phase: A Global LFO 1 Phase, 0 to 360 °, default 0
- pA.glfo1.retrigger: A Global LFO 1 Retrigger, off or on, default off
- pA.glfo1.delay: A Global LFO 1 Delay, 0 to 10000 ms, default 0
- pA.glfo1.fade: A Global LFO 1 Fade In, 0 to 10000 ms, default 0
- pA.glfo1.oneShot: A Global LFO 1 One Shot, off or on, default off
- pA.glfo2.shape: A Global LFO 2 Shape, choice of 8: Sine, Triangle, Saw Up, Saw Down, Square, S&H, Smooth Random, Steps; default Sine
- pA.glfo2.rate: A Global LFO 2 Rate, 0.01 to 50 Hz, default 2
- pA.glfo2.sync: A Global LFO 2 Sync, off or on, default on
- pA.glfo2.division: A Global LFO 2 Division, choice of 16: 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T and 4 more; default 1/4
- pA.glfo2.phase: A Global LFO 2 Phase, 0 to 360 °, default 0
- pA.glfo2.retrigger: A Global LFO 2 Retrigger, off or on, default off
- pA.glfo2.delay: A Global LFO 2 Delay, 0 to 10000 ms, default 0
- pA.glfo2.fade: A Global LFO 2 Fade In, 0 to 10000 ms, default 0
- pA.glfo2.oneShot: A Global LFO 2 One Shot, off or on, default off

### matrix

- pA.mod1.src: A Mod 1 Source, choice of 31: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1, Env 2, Env 3 and 19 more; default Off
- pA.mod1.dst: A Mod 1 Destination, choice of 98: Off, Pitch, VCA, Pan, LFO 1 Rate, LFO 2 Rate, G1 Pitch, G1 Level, G1 Pan, G1 Amount, G1 Param 1, G1 Param 2 and 86 more; default Off
- pA.mod1.amount: A Mod 1 Amount, -1 to 1 %, default 0
- pA.mod1.via: A Mod 1 Via, choice of 31: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1, Env 2, Env 3 and 19 more; default Off
- pA.mod1.curve: A Mod 1 Curve, choice of 6: Linear, Unipolar, Exponential, Logarithmic, S-Curve, Quantized; default Linear
- pA.fx1.src: A FX Route 1 Source, choice of 31: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1, Env 2, Env 3 and 19 more; default Off
- pA.fx1.dst: A FX Route 1 Destination, choice of 145: Off, I1 Param 1, I1 Param 2, I1 Param 3, I1 Param 4, I1 Param 5, I1 Param 6, I1 Param 7, I1 Param 8, I1 Param 9, I1 Param 10, I1 Param 11 and 133 more; default Off
- pA.fx1.amount: A FX Route 1 Amount, -1 to 1 %, default 0
- pA.fx1.via: A FX Route 1 Via, choice of 31: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1, Env 2, Env 3 and 19 more; default Off
- pA.fx1.curve: A FX Route 1 Curve, choice of 6: Linear, Unipolar, Exponential, Logarithmic, S-Curve, Quantized; default Linear
- pA.mod1.bypass: A Mod 1 Bypass, off or on, default off
- pA.fx1.bypass: A FX Route 1 Bypass, off or on, default off

### layerEnvelope

- pA.genv.delay: A GEnv Delay, 0 to 60000 ms, default 0
- pA.genv.attack: A GEnv Attack, 0.5 to 60000 ms, default 1000
- pA.genv.hold: A GEnv Hold, 0 to 60000 ms, default 0
- pA.genv.decay: A GEnv Decay, 1 to 60000 ms, default 1000
- pA.genv.sustain: A GEnv Sustain, 0 to 1 %, default 1
- pA.genv.release: A GEnv Release, 1 to 60000 ms, default 1000
- pA.genv.attackCurve: A GEnv Attack Curve, -1 to 1, default 0
- pA.genv.decayCurve: A GEnv Decay Curve, -1 to 1, default -0.6
- pA.genv.releaseCurve: A GEnv Release Curve, -1 to 1, default -0.6
- pA.genv.loop: A GEnv Loop, off or on, default off
- pA.genv.sync: A GEnv Sync, off or on, default off
- pA.genv.trigger: A GEnv Trigger, choice of 2: First Note, Every Note; default First Note
- pA.genv.times: A GEnv Times, 0.0625 to 16 %, default 1

### stepSequencer

- pA.step.s1: A Step 1, -1 to 1, default 0
- pA.step.slide1: A Step 1 Slide, off or on, default off
- pA.step.division: A Step Division, choice of 16: 8 Bars, 4 Bars, 2 Bars, 1 Bar, 1/2, 1/2T, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T and 4 more; default 1/16
- pA.step.length: A Step Length, 1 to 16, default 16
- pA.step.glide: A Step Glide, 0 to 1 %, default 0.5
- pA.step.retrigger: A Step Retrigger, off or on, default on
- pA.step.accent1: A Step 1 Accent, off or on, default off
- pA.step.accent2: A Step 2 Accent, off or on, default off
- pA.step.accent3: A Step 3 Accent, off or on, default off
- pA.step.accent4: A Step 4 Accent, off or on, default off
- pA.step.accent5: A Step 5 Accent, off or on, default off
- pA.step.accent6: A Step 6 Accent, off or on, default off
- pA.step.accent7: A Step 7 Accent, off or on, default off
- pA.step.accent8: A Step 8 Accent, off or on, default off
- pA.step.accent9: A Step 9 Accent, off or on, default off
- pA.step.accent10: A Step 10 Accent, off or on, default off
- pA.step.accent11: A Step 11 Accent, off or on, default off
- pA.step.accent12: A Step 12 Accent, off or on, default off
- pA.step.accent13: A Step 13 Accent, off or on, default off
- pA.step.accent14: A Step 14 Accent, off or on, default off
- pA.step.accent15: A Step 15 Accent, off or on, default off
- pA.step.accent16: A Step 16 Accent, off or on, default off

### chaos

- pA.chaos.rate: A Chaos Rate, 0.01 to 10 Hz, default 0.5

### play

- pA.play.mode: A Play Mode, choice of 5: Poly, Mono, Legato, Unison, Kit; default Poly
- pA.play.priority: A Key Priority, choice of 3: Last, Low, High; default Last
- pA.play.voices: A Voices, 1 to 16, default 16
- pA.play.unison: A Unison Voices, 2 to 8, default 4
- pA.play.unisonDetune: A Unison Detune, 0 to 100 ct, default 15
- pA.play.unisonSpread: A Unison Spread, 0 to 1 %, default 0.7
- pA.play.voiceSpread: A Voice Spread, 0 to 1 %, default 0
- pA.play.bendRange: A Bend Range, 0 to 24, default 2
- pA.play.glideLegato: A Glide Legato Only, off or on, default off

### follower

- pA.follow.input: A Follower Input, choice of 2: This layer, Other layer; default This layer
- pA.follow.attack: A Follower Attack, 0.1 to 1000 ms, default 10
- pA.follow.release: A Follower Release, 1 to 5000 ms, default 200
- pA.follow.gain: A Follower Gain, -24 to 24 dB, default 0

## The fonts

- label: Inter Medium, weight 500, Inter-Medium.ttf
  - sizes used (px): type::silk 10, type::wellNameUnit 10, type::item 12, type::itemKind 10, type::glassName 10, Knob::nameFont 10
- labelBold: Inter SemiBold, weight 600, Inter-SemiBold.ttf
  - sizes used (px): type::cap 11, type::capBig 12, type::glassLetter 11, type::glassTag 8
- title: Archivo ExtraBold, weight 800, Archivo-ExtraBold.ttf
  - sizes used (px): type::logo 16
- body: Inter Regular, weight 400, Inter-Regular.ttf
  - sizes used (px): type::hint 11
- stencil: Inter SemiBold, weight 600, Inter-SemiBold.ttf
  - sizes used (px): type::cap 11, type::capBig 12, type::glassLetter 11, type::glassTag 8
- mono: JetBrains Mono Regular, weight 400, JetBrainsMono-Regular.ttf
  - sizes used (px): type::wellNumber 12, type::wellUnit 10, type::wellName 12, type::engine 9, Knob::numberFont 10
- monoBold: JetBrains Mono Medium, weight 500, JetBrainsMono-Medium.ttf

## The panel's parts by state

Grouped by the name's first part; kinds, settings and bounds are in parts.json.

### play

- arp: arp.accent, arp.accentEvery, arp.chance, arp.gate, arp.latch, arp.newPatterns, arp.octaves, arp.on, arp.pattern, arp.pulses, arp.ratchet, arp.ratchetChance, arp.rate, arp.rhythm, arp.rotation, arp.screen, arp.steps, arp.swing
- arpBox: arpBox
- brightness: brightness
- chain: chain.A.amp, chain.A.G1, chain.A.P1, chain.A.P2, chain.B.amp, chain.B.G1, chain.master.F1, chain.master.F2
- chord: chord.keys, chord.learn, chord.on, chord.strum, chord.type
- closed: closed.voices.accent, closed.voices.bend, closed.voices.glide, closed.voices.layerA, closed.voices.layerB, closed.voices.mode, closed.voices.slide, closed.voices.threshold, closed.voices.voices
- editor: editor
- fader: fader.effects, fader.layerA, fader.layerB, fader.volume
- glide: glide
- hint: hint
- hintLine: hintLine
- keyboard: keyboard
- keys: keys.mod, keys.pitch
- keysRow: keysRow
- lane: lane.arp, lane.chord, lane.voices
- load: load
- macro: macro.1, macro.1.handle, macro.1.name, macro.1.unpin, macro.2, macro.2.handle, macro.2.name, macro.2.unpin, macro.3, macro.3.handle, macro.3.name, macro.3.unpin, macro.4, macro.4.handle, macro.4.name, macro.4.unpin, macro.5, macro.5.pick, macro.6, macro.6.pick, macro.7, macro.7.pick, macro.8, macro.8.pick
- meter: meter.out
- picture: picture.A, picture.B
- play: play.arp, play.panic, play.revert, play.save
- playStrip: playStrip
- prefs: prefs
- redo: redo
- scope: scope, scope.lock
- sound: sound.name, sound.next, sound.previous
- space: space
- tab: tab.balance, tab.copy, tab.detune, tab.layerA, tab.layerB, tab.matrix, tab.ownArp, tab.spread
- tempo: tempo
- undo: undo
- view: view.controls, view.editor, view.keys, view.play
- voices: voices

### layerA

- add: add.A.effects, add.A.filters, add.A.sources, add.master
- brightness: brightness
- card: card.A.AMPEG, card.A.AMPEG.grow, card.A.AMPEG.knob.1, card.A.AMPEG.knob.1.name, card.A.AMPEG.knob.2, card.A.AMPEG.knob.2.name, card.A.AMPEG.knob.3, card.A.AMPEG.knob.3.name, card.A.AMPEG.knob.4, card.A.AMPEG.knob.4.name, card.A.EG, card.A.EG.grow, card.A.EG.knob.1, card.A.EG.knob.1.name, card.A.EG.knob.2, card.A.EG.knob.2.name, card.A.EG.knob.3, card.A.EG.knob.3.name, card.A.EG.knob.4, card.A.EG.knob.4.name, card.A.G1, card.A.G1.clear, card.A.G1.drag, card.A.G1.fold, card.A.G1.grow, card.A.G1.knob.1, card.A.G1.knob.1.name, card.A.G1.knob.2, card.A.G1.knob.2.name, card.A.G1.knob.3, card.A.G1.knob.3.name, card.A.G1.knob.4, card.A.G1.knob.4.name, card.A.G1.knob.5, card.A.G1.knob.5.name, card.A.G1.knob.6, card.A.G1.knob.6.name, card.A.G1.knob.7, card.A.G1.knob.7.name, card.A.G1.knob.8, card.A.G1.knob.8.mod, card.A.G1.knob.8.name, card.A.G1.knob.9, card.A.G1.knob.9.name, card.A.G1.knob.10, card.A.G1.knob.10.name, card.A.G1.knob.11, card.A.G1.knob.11.name, card.A.G1.knob.12, card.A.G1.knob.12.name, card.A.G1.knob.13, card.A.G1.knob.13.name, card.A.G1.lamp, card.A.G1.type, card.A.P1, card.A.P1.clear, card.A.P1.drag, card.A.P1.fold, card.A.P1.grow, card.A.P1.knob.1, card.A.P1.knob.1.name, card.A.P1.knob.2, card.A.P1.knob.2.name, card.A.P1.knob.3, card.A.P1.knob.3.name, card.A.P1.knob.4, card.A.P1.knob.4.name, card.A.P1.knob.5, card.A.P1.knob.5.name, card.A.P1.lamp, card.A.P1.type, card.A.P2, card.A.P2.clear, card.A.P2.drag, card.A.P2.fold, card.A.P2.grow, card.A.P2.knob.1, card.A.P2.knob.1.mod, card.A.P2.knob.1.name, card.A.P2.knob.2, card.A.P2.knob.2.name, card.A.P2.knob.3, card.A.P2.knob.3.name, card.A.P2.knob.4, card.A.P2.knob.4.name, card.A.P2.knob.5, card.A.P2.knob.5.name, card.A.P2.lamp, card.A.P2.type, card.M.F1, card.M.F1.clear, card.M.F1.drag, card.M.F1.fold, card.M.F1.grow, card.M.F1.keep, card.M.F1.knob.1, card.M.F1.knob.1.name, card.M.F1.knob.2, card.M.F1.knob.2.mod, card.M.F1.knob.2.name, card.M.F1.lamp, card.M.F1.type, card.M.F2, card.M.F2.drag, card.M.F2.fold, card.M.F2.grow.dot, card.M.F2.keep, card.M.F2.lamp
- chain: chain.A.amp, chain.A.G1, chain.A.P1, chain.A.P2, chain.B.amp, chain.B.G1, chain.master.F1, chain.master.F2
- editor: editor
- fader: fader.effects, fader.layerA, fader.layerB, fader.volume
- glide: glide
- hint: hint
- hintLine: hintLine
- keyboard: keyboard
- keys: keys.mod, keys.pitch
- keysRow: keysRow
- load: load
- macro: macro.1, macro.1.handle, macro.1.name, macro.1.unpin, macro.2, macro.2.handle, macro.2.name, macro.2.unpin, macro.3, macro.3.handle, macro.3.name, macro.3.unpin, macro.4, macro.4.handle, macro.4.name, macro.4.unpin, macro.5, macro.5.pick, macro.6, macro.6.pick, macro.7, macro.7.pick, macro.8, macro.8.pick
- meter: meter.out
- modrow: modrow, modrow.amount, modrow.delay, modrow.delay.name, modrow.division, modrow.division.name, modrow.dot, modrow.fade, modrow.fade.name, modrow.matrix, modrow.oneShot, modrow.oneShot.name, modrow.phase, modrow.phase.name, modrow.rate, modrow.rate.mod, modrow.rate.name, modrow.retrigger, modrow.retrigger.name, modrow.shape, modrow.shape.name, modrow.sync, modrow.sync.name, modrow.wheelToLfo1, modrow.wheelToLfo1.name
- mods: mods.eye
- picture: picture.A, picture.B
- play: play.arp, play.panic, play.revert, play.save
- playStrip: playStrip
- prefs: prefs
- rack: rack, rack.A.effects, rack.A.filters, rack.A.sources, rack.M.effects
- redo: redo
- scope: scope, scope.lock
- sound: sound.name, sound.next, sound.previous
- source: source.add, source.bend, source.lfo1, source.velocity
- space: space
- tab: tab.balance, tab.copy, tab.detune, tab.layerA, tab.layerB, tab.matrix, tab.spread
- tempo: tempo
- undo: undo
- view: view.controls, view.editor, view.keys, view.play
- voices: voices

### matrix

- brightness: brightness
- chain: chain.A.amp, chain.A.G1, chain.A.P1, chain.A.P2, chain.B.amp, chain.B.G1, chain.master.F1, chain.master.F2
- editor: editor
- fader: fader.effects, fader.layerA, fader.layerB, fader.volume
- glide: glide
- hint: hint
- hintLine: hintLine
- keyboard: keyboard
- keys: keys.mod, keys.pitch
- keysRow: keysRow
- load: load
- macro: macro.1, macro.1.handle, macro.1.name, macro.1.unpin, macro.2, macro.2.handle, macro.2.name, macro.2.unpin, macro.3, macro.3.handle, macro.3.name, macro.3.unpin, macro.4, macro.4.handle, macro.4.name, macro.4.unpin, macro.5, macro.5.pick, macro.6, macro.6.pick, macro.7, macro.7.pick, macro.8, macro.8.pick
- matrix: matrix, matrix.cell.Tail.A.AMP.Pitch, matrix.cell.Tail.A.ENV.Env1.Times, matrix.cell.Tail.A.G1.VA.Detune, matrix.cell.Tail.A.LFO.VoiceLFO1.Rate, matrix.cell.Tail.A.P2.Ladder.Cutoff, matrix.cell.Thickness.A.AMP.Pitch, matrix.cell.Thickness.A.ENV.Env1.Times, matrix.cell.Thickness.A.G1.VA.Detune, matrix.cell.Thickness.A.LFO.VoiceLFO1.Rate, matrix.cell.Thickness.A.P2.Ladder.Cutoff, matrix.cell.Vibrato.A.AMP.Pitch, matrix.cell.Vibrato.A.ENV.Env1.Times, matrix.cell.Vibrato.A.G1.VA.Detune, matrix.cell.Vibrato.A.LFO.VoiceLFO1.Rate, matrix.cell.Vibrato.A.P2.Ladder.Cutoff, matrix.cell.VoiceLFO1.A.AMP.Pitch, matrix.cell.VoiceLFO1.A.ENV.Env1.Times, matrix.cell.VoiceLFO1.A.G1.VA.Detune, matrix.cell.VoiceLFO1.A.LFO.VoiceLFO1.Rate, matrix.cell.VoiceLFO1.A.P2.Ladder.Cutoff, matrix.cell.Warmth.A.AMP.Pitch, matrix.cell.Warmth.A.ENV.Env1.Times, matrix.cell.Warmth.A.G1.VA.Detune, matrix.cell.Warmth.A.LFO.VoiceLFO1.Rate, matrix.cell.Warmth.A.P2.Ladder.Cutoff, matrix.cells, matrix.fixed.A, matrix.fixed.B, matrix.grid, matrix.list, matrix.rows
- meter: meter.out
- modrow: modrow, modrow.amount, modrow.delay, modrow.delay.name, modrow.division, modrow.division.name, modrow.dot, modrow.fade, modrow.fade.name, modrow.matrix, modrow.oneShot, modrow.oneShot.name, modrow.phase, modrow.phase.name, modrow.rate, modrow.rate.mod, modrow.rate.name, modrow.retrigger, modrow.retrigger.name, modrow.shape, modrow.shape.name, modrow.sync, modrow.sync.name, modrow.wheelToLfo1, modrow.wheelToLfo1.name
- mods: mods.eye
- picture: picture.A, picture.B
- play: play.arp, play.panic, play.revert, play.save
- playStrip: playStrip
- prefs: prefs
- redo: redo
- scope: scope, scope.lock
- sound: sound.name, sound.next, sound.previous
- source: source.add, source.bend, source.lfo1, source.velocity
- space: space
- tab: tab.balance, tab.copy, tab.detune, tab.layerA, tab.layerB, tab.matrix, tab.spread
- tempo: tempo
- undo: undo
- view: view.controls, view.editor, view.keys, view.play
- voices: voices
