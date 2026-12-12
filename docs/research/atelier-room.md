# The room Atelier: 62 sounds from the sound-design study

The sounds the user kept from the sound-design study, as one room of the factory bank (D421, D428).
The bank text is `build/bank-fixes/bank/01-atelier.csbank`; `docs/research/factory-bank-fixes.md`, section "For the builder", says how it goes into the repository with the rest of the bank's changes. It went in with D436: the room is now `resources/presets/01-atelier.csbank`.
Nothing here was listened to; every number is measured from the offline renderer.
The work and its tools are in `build/bank-fixes/atelier/` (`build.py`, `lab.py`, `growl.py`, `state.json`).

## What is in it

Fourteen from the study's first round (D421), text from `docs/research/sound-study/takes-2026-12-04.csbank`:

- Quill Tines, Tin Lantern, Wire Hymn, Glass Stops, Bells Over Reeds, Choir Bellows, Octave Wake, Tape Bloom, Velour Stack, Comb Fog, Folded Dusk, Step Halo, Drawbar Drift, Worn Sunset.

48 kept takes of the 25 briefs, as `docs/research/sound-study/brief-picks.md` lists them, text from `docs/research/sound-study/briefs-takes-2026-12-04.csbank`.

Left out:

- Folded Reese, which is open until the engine's re-attack fix is built and it is heard again (D428). Since D435 it stays out.
- Every take the picks call not named or dropped, and all four drum takes.

By kind, in the order the browser lists kinds:

- Bass 5, Lead 12, Pad 12, Keys 14, Pluck & Bell 6, Strings 6, Brass & Winds 1, Arp & Sequence 3, Texture & FX 3.
- Drums & Hits has none.
- Each sound's kind is its brief's, and for the fourteen the study's; no take's kind differs from its brief's.

The room is the bank's second, directly after Workshop (D428); the file name `01-atelier.csbank` puts it there, since the loader sorts the file names.
Inside the room the sounds are sorted by kind, then by name.

## Names

No name clashes with the 139 factory sounds, and none among the 62.
The factory bank already has two names twice, Kalimba and Marimba (Greenhouse and Conservatory); the Atelier adds none.

Macro names follow the bank's style: one word, standard synth terms, no underscores.
Eighteen sounds had study names; each is a proposal, and the user may rename any of them:

- "Lane" (the study's word for a step-sequence depth) to Steps: Bells Over Reeds, Bit Choir, Organ Tides, Paper Lungs; Mallet Clocks' Bright_Lane to Steps too.
- Arcade Choir: Chorus_Width to Width.
- Cartridge Balafon: Blip_Depth to Blip.
- Dulcimer Rain: Strings_Under to Strings.
- FM Scream: Ratio_Up to Ratio.
- Game Boy Halo: Grain_Size to Grain.
- Iron Choir: Second_Comb to Comb.
- Looping Plectrum: Pluck_Depth to Pluck.
- Mandola Haze: Octave_Cloud to Octave.
- Melting Carillon: Strike_Point to Position.
- Organ Tides: Upper_Stops to Upper, Low_Stop to Pedal.
- Paper Lungs: Low_Choir to Choir.
- Reed Bark: Fold_Shape to Symmetry.
- SID Squelch: Lane_Depth to Envelope (it adds filter-envelope depth on top of the step lane's).
- Throat Singers: First_Vowel to Vowel, Second_Vowel to Formant.
- Two Mouths: Second_Mouth to Mouth, First_Vowel to Vowel, Glide_Vowel to Glide.

## What was changed from the take the user heard

Every change is listed per sound below. In short:

- Level: every sound's master gain is set by the bank's levelling rule (D153), as the levelling tool would set it.
  - The pages played each take at a common loudness, so the user heard them levelled; the master gain makes the bank do the same.
- Macro names, as above.
- Macro ranges: some knobs' depths were narrowed (too loud at 1) or widened (doing almost nothing), never the sound at rest.
  - Every sound with a range change renders sample for sample as before with its knobs at rest: 0 values differ, in all of them.
  - Macro 1 is never changed: it is the knob the take pages swept, so its range is part of what the user heard.
- SID Squelch takes the fix the user picked by ear beside the take: `env2 = attack=0.5 decay=180 sustain=0 release=60 decayCurve=0.3` (`docs/research/crackle-investigation.md`, The kept takes).
  - Its filter falls more slowly at first, so each note's squelch is a little longer and brighter in its first 50 ms, and the lone tick on the brightest notes is gone.
  - It was levelled again with the new line: master 0 to +6 dB, the ceiling (below).
- Growl Undertow: the growl 4 dB up, as on the page the user heard and approved ("Growl raised is good").
  - The growl is layer B: a saw an octave under the cellos, through a wavefolder and then a 24 dB ladder at 450 Hz, swelling in over 2 s; layer A is the recorded cellos.
  - Raised by its layer level, `b.mix = level=0` to `4`; the sound's master was then levelled again (-12.3 dB).
  - Measured on the page's phrase: cellos alone -27.1 LUFS, growl alone -23.2 before and -19.2 after; the whole sound -21.8 to -18.6 LUFS at the same gain.
  - Before the raise the growl was already the louder layer below 300 Hz (alone below 80 Hz, about 5 dB over the cellos from 80 to 300 Hz); above 600 Hz it was 17 dB under the cellos, 26 dB from 1.2 kHz and 45 dB from 2.5 kHz, because the ladder after the folder takes off the fold's harmonics.
  - So the 4 dB raise makes the low end heavier as well as the growl clearer; a higher ladder cutoff on layer B would bring the rasp forward without more low end. That changes the sound, so it is only noted here.
  - The page: http://localhost:47650/CoolSynth/build/bank-fixes/listen/growl.html; both players are click-free.

## Levels

The rule, ported from `tools/NormalizePresets.cpp` (`build/bank-fixes/atelier/lab.py`), checked against the tool's own levels on seven factory sounds (within 0.2 dB):

- The test chord at velocity 100 (one note for mono, arp and chord-memory sounds; for a sampled instrument the middle of its range less 6) is brought to -20 LUFS, the loudest 400 ms.
- The chord's peak stays at -7.94 dBFS or under, and the loudest of six places over the range at full velocity at -2 dBFS or under.
- The master gain is set to the smallest of the three, within -36 to +6 dB.

What it did:

- 61 of 62 masters moved (Tape Bloom kept its own): 45 up, 16 down, by 4.2 dB in the middle, at most 12.4 (Bit Choir, -9 to +3.4).
- 44 are set by loudness and sit at -20 LUFS; 8 more would be, but meet the ceiling; 9 are set by the chord's peak and one by the range's peak.

Not at target, by the rule, and left so:

- Eight stop at the master's ceiling of +6 dB and stay under -20 LUFS: Mandola Haze and Vowel Scream -24.8, Glass Throat -23.6, Two Mouths -22.9, Throat Singers -22.2, Folded Voice -21.2, Rolling Tines -20.9, SID Squelch -20.7.
  - The levelling tool would stop at the same ceiling.
  - To reach -20 these need their own layer or mix levels raised; where a drive or a fold comes after that, it changes the sound, so it is the user's choice per sound.
- Ten are held under -20 LUFS by their peaks, as the rule means for sharp attacks: Bells Over Reeds -24.7, Cartridge Balafon -24.4, Slap String and Wire Hymn -24.2, Hollow Bloom -24.0 (range), Mallet Clocks -21.6, Comb Clav -21.4, Octave Wake -21.2, Tin Lantern -21.0, Tremolo Garden -20.9.

These levels are a first pass, rendered by the renderer copy in `build/bank-review/`, built before D426's engine fixes; once those are built, the levelling tool sets the whole bank again.
The tool did so as the bank landed (2026-12-04), on half-dB steps; the masters below are the first pass. Most moved 0.2 dB or less; three moved more because the tool plays a single note to a sound whose layer runs its own arp, where the first pass played a chord: Tremolo Garden -10 to -2.5 dB, Dulcimer Rain +0.5 to +3, Mallet Clocks +5 to +6 (the ceiling).

## Knob rules

Each knob was measured on a held test note at velocity 100, knob at 1 against knob at rest (the method of `docs/research/factory-bank-fixes.md`): level, brightness, width, envelope times, movement.
The bank's rules: a knob changes the level by at most 4 dB, and does what its name says.

A held note misses knobs that act on the first moments of a note, on velocity, or on a layer that pressure brings in, so every knob the held note read as "almost nothing" was also checked on the sound's own phrase: knob at rest against knob at 1, and the level of the difference against the phrase (renders are deterministic, so any difference is the knob).
How a range was fixed:

- Too loud: the knob's route amounts scaled down until it stays inside 4 dB; kept only if it then still does something, still does what its name says, and keeps at least a quarter of its range.
- Almost nothing: widened (twice, then four times) only if it hardly changes its own phrase (difference under -30 dB); kept only if it then does what its name says.
- Macro 1 never: the take's page swept it, so its range is part of what the user heard.

Narrowed, 20 knobs in 16 sounds; each at 1 changed the level by more than 4 dB, now within 4:

- Arcade Choir Choir, FM Scream Space, Two Mouths Glide, Vowel Scream Mouth, Vowel Whistle Tone, Comb Clav Body, Growl Undertow Growl: x0.85.
- Cello Undertow Width x0.81, Vowel Brass Space x0.75, Glass Throat Index x0.66, Growl Undertow Width x0.60, Folded Voice Overtone x0.59 and Fold x0.53, Bending Bowls Freeze x0.58, Folded Wood Symmetry x0.54.
- Vowel Scream Drive x0.49, Comb Whistle Dark x0.41, Comb Clav Peak x0.38, Ember Clav Drive x0.38, SID Talk Resonance x0.29.

Widened, one: Folded Wood's Bits x2 (it changed its phrase by only -32 dB; now a change of tone at +1.2 dB).

Every sound with a range change renders its phrase sample for sample as before with the knobs at rest.

Too loud at 1 and left as they are, for the user:

- Macro 1, heard on the page: Choir Bellows Choir +4.6 dB, Growl Undertow Undertow +4.3, Two Mouths Mouth +5.2, Sympathetic Ghost Ghost +5.3, Cello Undertow Morph +5.4, Folded Dusk Fold -5.7, Cartridge Balafon Chip +6.8, Comb Whistle Air -4.8.
- Narrowing would leave a quarter of the range or less: Throat Singers Vowel +9.6 dB (x0.19), Comb Clav Wah -20.5 (x0.17), Reed Bark Symmetry -14.2 (x0.25), SID Talk Cutoff -16.7 (x0.21), Vowel Whistle Vowel -9.2 (x0.05).
  - Vowel, wah and cutoff knobs change the level as they sweep the spectrum; a quarter of their sweep would be a different knob.
- Velour Stack Swell -10.4 dB: a slow swell that has not reached full level inside the measure's 4 s; narrowed to 4 dB it would hardly swell. Not a fault of the knob.

Almost nothing, left as they are:

- 72 knobs the held note read as almost nothing do change their own phrase (difference -30 dB or more), so they work: mallet, hammer, knock and envelope knobs, velocity and step knobs. Their ranges are as the takes had them.
- Five act only on a layer that pressure brings in, so they change nothing without pressure (the phrases play none): Arcade Choir Vowel and Width, Chip Choir Lead Octave, Game Boy Halo Scatter and Grain. They are by design; with pressure they work.
- Subtle in the phrase (-30 to -45 dB) and still subtle at four times the range: Quill Tines Hammer, Worn Sunset Hiss, Chip Choir Lead Crush, Comb Fog Wander, Table Talk Nasal and Bright, Glass Stops Sparkle (wider it turns darker, so it was not widened).
- Dead: SID Talk's Mode routed to the filter's Morph, which only acts in the filter's LP>HP mode; SID Talk's filter is band-pass.
  - Repaired as the bank landed, a proposal the user can change: the knob is Vibrato now, `mod = src=lfo1 dst=pitch amount=0.006 via=macro8` on the sound's own 4 Hz LFO; same at rest, at 1 the pitch swings 23.9 cents rms (7.6 at rest), level -0.2 dB.

Against their names, measured; reversed as the bank landed, each the same at rest sample for sample:

- Pressure Reese Decay and Mallet Clocks Length shortened the note (env1 time amount -0.4); now +0.4: release x2.6 (was x0.36), decay x1.6 (was x0.51, Mallet Clocks +1.4 dB).
- Table Talk Width narrowed it (spread amount -0.6); now +0.6: width +1.7 dB (was -5.1), as its spread rests at 0.8 of 1.
- Cartridge Balafon Bright darkened it (cutoff amount -0.3); now +0.3: +0.18 octave (was -0.60).
- Table Singer Bright opens the cutoff (+0.3) and measures 0.28 octave darker, left as it is: the filter's resonance sits in 4 to 8 kHz at rest and opening moves it above 8 kHz, where the vocal table has little (4 to 8 kHz -7 dB, above 8 kHz +13 dB); reversed it is darker still (-0.78 octave, -5.9 dB).

The held note cannot show these, so they are only noted:

- Ring knobs that lengthen the amp envelope or the modal decay of sustained keys (Quill Tines, Glass Stops, Bells Over Reeds, Choir Bellows, Dulcimer Rain, Rolling Tines), and Chip Bounce's Length: the note is held past the measure's end.
- Ring knobs that raise a comb's feedback or a filter's resonance (Comb Fog, Iron Choir, Comb Whistle, Vowel Whistle, Sympathetic Ghost): ring as in resonance, not length.
- Width and Spread knobs on sounds already wide, under 0.5 dB wider (Choir Bellows, Folded Dusk, Organ Tides, Octave Wake, Glass Stops, Ember Clav, Taped Grand, Mallet Clocks); Comb Fog's Width, an insert's mix, measures 1.1 dB narrower.
- Swell, Release and Bright knobs that change the phrase but not the held note (Cello Undertow, Looping Plectrum and Vowel Brass Swell; Mandola Haze and Sympathetic Ghost Release; Paper Lungs, Suitcase Circuit, Dulcimer Rain, Arcade Choir Filter, Tine Weather Glassy, Worn Sunset Sun).

## Clicks

`build/crackle/detect.py` ran on each sound's phrase (the brief's or the study's phrase, with 3 s of tail), as the room's final text.
57 are clean; five are flagged, each a cause `docs/research/crackle-investigation.md` already names:

- SID Squelch: 3 clicks, worst at 1.68 s, -65 dBFS above 3 kHz. Group A, a legato note restarting a sounding voice.
  - With the env2 fix the loud ticks inside notes (group D, up to -23 dBFS before) are gone, as the crackle paper found.
- Slap String: 22 clicks, worst -59 dBFS above 3 kHz. Group A on the restruck notes, over its designed slap knock.
  - The crackle paper: the re-attack adds about 4 dB on restruck notes; the knock itself stays, by design.
- FM Scream: 7 clicks, worst -57 dBFS above 3 kHz. Group A.
- Dulcimer Rain: 11 bursts above 15 kHz, worst -67 dB. Group C, the bright hammer attacks at its arp notes, by design.
- Mallet Clocks: 4 bursts above 15 kHz, worst -47 dB at 7.1 s. Group C; the crackle paper traced it to the kalimba recording's own zone at A4 (+9.9 dB in the library's manifest), no fix in the sound.

The three in group A wait for the engine's re-attack fix (the crackle paper's queued fix); no bank-text fix is offered for them.
The other kept takes the crackle paper names (Ember Clav, Looping Plectrum, Chip Bounce, Tine Weather, Bending Bowls) are clean in this phrase, and the paper gives them no bank-text change.
Seven sounds' phrases have sharp attacks the detector reads and clears as attacks, not clicks (Quill Tines, Tin Lantern, Wire Hymn, Glass Stops, Bells Over Reeds, Choir Bellows, Octave Wake).

## The 62, by kind

Each with one plain line, where it comes from, its knobs, and what changed from the take the user heard; "Left" marks a rule break left for the user.

### Bass

- Chip Bounce: A chip bass with a blip and a wooden knock on each note.
  - From the brief Wooden Rubber; macros Blip, Knock, Bounce, Duty, Tone, Length, Squash, Echo.
  - Level: master +0.0 to -0.2 dB.
- Pressure Reese: A Reese bass whose beating never repeats; pressure deepens it.
  - From the brief Pressure Reese; macros Phase, Width, Drive, Cutoff, Notch, Sub, Decay, Space.
  - Level: master -6.0 to -11.5 dB.
  - Decay reversed (+0.4), so it lengthens the release.
- SID Squelch: An acid bass on the SID chip's filter, each step opening by its own amount.
  - From the brief Acid Fold; macros Cutoff, Resonance, Envelope, Decay, Sub, Bite, Echo, Room.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Renamed: Lane_Depth to Envelope.
  - env2 takes `decayCurve=0.3`, the user's pick by ear.
  - Clicks: 3 faults (click 3); group A.
- Slap String: A slapped-string bass with a rubbery flick.
  - From the brief Wooden Rubber; macros Slap, Mute, Flick, Sub, Tone, Grit, Squash, Room.
  - Level: master +0.0 to +1.7 dB, held by the chord's peak.
  - Clicks: 22 faults (click 22); group A.
- Table Reese: A wavetable Reese whose beating also changes the tone; pressure carves a hole in it.
  - From the brief Pressure Reese; macros Crawl, Table, Cutoff, Hollow, Detune, Grit, Width, Space.
  - Level: master +0.0 to +5.7 dB.

### Lead

- Arcade Choir: A NES square lead with a choir behind it that pressure fades in.
  - From the brief Chip Choir Lead; macros Wobble, Duty, Choir, Vowel, Filter, Width, Echo, Space.
  - Level: master -5.0 to -0.5 dB.
  - Renamed: Chorus_Width to Width.
  - Choir's range x0.85: at 1 it changed the level +4.0 dB, now +3.2.
  - Left: Vowel acts on the layer pressure brings in, so it does nothing without pressure.
  - Left: Width acts on the layer pressure brings in, so it does nothing without pressure.
- Chip Choir Lead: A SID pulse lead with a choir that pressure brings in.
  - From the brief Chip Choir Lead; macros Duty, Filter, Choir, Vibrato, Octave, Crush, Echo, Space.
  - Level: master -5.0 to -0.6 dB.
  - Left: Octave acts on the layer pressure brings in, so it does nothing without pressure.
  - Left: Crush is subtle (difference -37 dB against the phrase), also at four times its range.
- Comb Whistle: A whistle rung out of noise by a comb, thinning to air and back.
  - From the brief Steam Whistle; macros Air, Ring, Damp, Octave, Vibrato, Dark, Echo, Space.
  - Level: master +0.0 to +2.6 dB.
  - Left: Air, macro 1, the knob the take's page swept, changes the level -4.8 dB at 1.
  - Dark's range x0.41: at 1 it changed the level -8.5 dB, now -2.9.
- FM Scream: An FM lead with a zap at the start that tears under pressure.
  - From the brief Pressure Sync; macros Zap, Tear, Ratio, Drive, Tone, Vibrato, Echo, Space.
  - Level: master +0.0 to +3.8 dB.
  - Renamed: Ratio_Up to Ratio.
  - Left: Zap, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -6 dB).
  - Space's range x0.85: at 1 it changed the level -4.1 dB, now -3.5.
  - Clicks: 7 faults (click 7); group A.
- Folded Voice: A folded triangle lead that speaks louder the harder you press.
  - From the brief Glass Throat; macros Symmetry, Fold, Vowel, Mouth, Overtone, Vibrato, Echo, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Fold's range x0.53: at 1 it changed the level +6.7 dB, now +1.6.
  - Overtone's range x0.59: at 1 it changed the level +6.0 dB, now +4.0.
- Game Boy Halo: A Game Boy lead with a grain halo that pressure grows.
  - From the brief Chip Choir Lead; macros Bits, Scatter, Grain, Bright, Halo, Vibrato, Echo, Space.
  - Level: master +0.0 to +5.4 dB.
  - Renamed: Grain_Size to Grain.
  - Left: Bits, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -6 dB).
  - Left: Scatter acts on the layer pressure brings in, so it does nothing without pressure.
  - Left: Grain acts on the layer pressure brings in, so it does nothing without pressure.
- Glass Throat: A gliding FM lead that speaks vowels under pressure.
  - From the brief Glass Throat; macros Vowel, Mouth, Index, Feedback, Resonance, Echo, Space, Width.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Index's range x0.66: at 1 it changed the level +5.3 dB, now +1.5.
- Pressure Sync: A hard-sync lead that screams under pressure.
  - From the brief Pressure Sync; macros Sweep, Scream, Tone, Detune, Sub, Echo, Space, Width.
  - Level: master +0.0 to +4.5 dB.
- Table Singer: A wavetable lead that says 'wah' on every note.
  - From the brief Glass Throat; macros Say, Vowel, Nasal, Bright, Chorus, Vibrato, Echo, Space.
  - Level: master +0.0 to +4.2 dB.
  - Left: Bright measures 0.28 octave darker on a held note though it opens the cutoff (its resonance moves above the table's top); reversed it is darker still.
- Two Mouths: A saw lead through two vowels at once, the second one moving.
  - From the brief Glass Throat; macros Mouth, Vowel, Size, Resonance, Bright, Glide, Echo, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Renamed: Second_Mouth to Mouth, First_Vowel to Vowel, Glide_Vowel to Glide.
  - Left: Mouth, macro 1, the knob the take's page swept, changes the level +5.2 dB at 1.
  - Glide's range x0.85: at 1 it changed the level +4.1 dB, now +3.2.
- Vowel Scream: A driven saw lead that screams vowels.
  - From the brief Pressure Sync; macros Shout, Drive, Mouth, Resonance, Tone, Vibrato, Echo, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Drive's range x0.49: at 1 it changed the level +7.2 dB, now +3.3.
  - Mouth's range x0.85: at 1 it changed the level +4.1 dB, now -1.1.
- Vowel Whistle: A breathy whistle that wanders between vowels.
  - From the brief Steam Whistle; macros Breath, Vowel, Wander, Ring, Tone, Vibrato, Echo, Space.
  - Level: master +0.0 to -0.1 dB.
  - Left: Vowel changes the level -9.2 dB at 1; narrowing it to 4 dB (x0.05) would keep less than a quarter of its range.
  - Tone's range x0.85: at 1 it changed the level +4.0 dB, now +3.5.

### Pad

- Bit Choir: A choir half human, half eight-bit.
  - From the brief Lantern Choir; macros Bits, Steps, Vowel, Bright, Mouth, Width, Swell, Space.
  - Level: master -9.0 to +3.4 dB.
  - Renamed: Lane to Steps.
- Comb Fog: Noise sung into pitch by a comb filter over a low saw: a misty pad.
  - From the study's first round; macros Ring, Air, Saw, Swell, Bright, Wander, Width, Space.
  - Level: master +0.0 to -8.9 dB.
  - Left: Wander is subtle (difference -37 dB against the phrase), also at four times its range.
- Drawbar Drift: An organ-like pad of four sines, each voice drifting, through chorus and a big plate.
  - From the study's first round; macros Stops, Upper, Grit, Swell, Saw, Wander, Width, Space.
  - Level: master +0.0 to +1.1 dB.
- Folded Dusk: A folded FM pad whose tone opens slowly and walks step by step.
  - From the study's first round; macros Fold, Walk, Index, Swell, Bright, Phase, Width, Space.
  - Level: master +0.0 to -5.4 dB.
  - Left: Fold, macro 1, the knob the take's page swept, changes the level -5.7 dB at 1.
- Organ Tides: An organ pad whose drawbars move by themselves and never repeat.
  - From the brief Tide Engine; macros Upper, Steps, Growl, Pedal, Phase, Swell, Width, Space.
  - Level: master +0.0 to +1.9 dB.
  - Renamed: Upper_Stops to Upper, Lane to Steps, Low_Stop to Pedal.
- Paper Lungs: A grain choir whose vowel is drawn by a step sequence, over a sub.
  - From the brief Lantern Choir; macros Vowel, Steps, Scatter, Choir, Sub, Bright, Swell, Space.
  - Level: master +0.0 to +5.5 dB.
  - Renamed: Lane to Steps, Low_Choir to Choir.
- Step Halo: A detuned-saw pad whose brightness steps in time, with a stereo echo.
  - From the study's first round; macros Steps, Open, Pulse, Swell, Glide, Width, Echo, Space.
  - Level: master +0.0 to +1.3 dB.
- Three Currents: A detuned-saw pad moved by three clocks drifting against each other.
  - From the brief Tide Engine; macros Currents, Open, Detune, Sub, Squelch, Swell, Width, Space.
  - Level: master +0.0 to -0.3 dB.
- Throat Singers: A saw choir with a whistling overtone rising and falling above each chord.
  - From the brief Lantern Choir; macros Overtone, Mouth, Vowel, Formant, Drift, Bright, Swell, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Renamed: First_Vowel to Vowel, Second_Vowel to Formant.
  - Left: Vowel changes the level +9.6 dB at 1; narrowing it to 4 dB (x0.19) would keep less than a quarter of its range.
- Tide Engine: A slow analog pad whose two layers move on two clocks that never line up.
  - From the brief Tide Engine; macros Glow, Thickness, Drift, Tide, Grit, Swell, Width, Space.
  - Level: master -10.0 to -9.2 dB.
- Velour Stack: A very wide detuned-saw and wavetable pad that opens slowly and breathes.
  - From the study's first round; macros Digital, Open, Breathe, Swell, Shimmer, Width, Wobble, Space.
  - Level: master -12.0 to -7.5 dB.
  - Left: Swell changes the level -10.4 dB at 1; narrowing it to 4 dB (x0.34) would do almost nothing.
- Worn Sunset: A warm saw pad on worn tape whose filter closes as you let go.
  - From the study's first round; macros Sun, Heat, Close, Swell, Wow, Width, Hiss, Space.
  - Level: master +0.0 to +1.1 dB.
  - Left: Sun, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -5 dB).
  - Left: Hiss is subtle (difference -37 dB against the phrase), also at four times its range.

### Keys

- Bells Over Reeds: A glassy struck bar with a chip organ above it, stepped note by note.
  - From the study's first round; macros Reeds, Steps, Glass, Ring, Mallet, Width, Echo, Space.
  - Level: master -6.0 to -5.5 dB, held by the chord's peak.
  - Renamed: Lane to Steps.
- Choir Bellows: A struck tine with a small choir breathing in behind it.
  - From the study's first round; macros Choir, Vowel, Mouth, Ring, Mallet, Width, Shimmer, Space.
  - Level: master +0.0 to +5.1 dB.
  - Left: Choir, macro 1, the knob the take's page swept, changes the level +4.6 dB at 1.
- Comb Clav: A plucked-string clavinet with a metallic twang; pressure is the wah.
  - From the brief Ember Clav; macros Twang, Wah, Snap, Peak, Mute, Phase, Body, Room.
  - Level: master +0.0 to +4.2 dB, held by the chord's peak.
  - Left: Wah changes the level -20.5 dB at 1; narrowing it to 4 dB (x0.17) would keep less than a quarter of its range.
  - Peak's range x0.38: at 1 it changed the level -9.3 dB, now -2.9.
  - Body's range x0.85: at 1 it changed the level -4.1 dB, now -3.5.
- Ember Clav: An analog clavinet; pressure is the wah.
  - From the brief Ember Clav; macros Snap, Body, Knock, Auto-Wah, Phase, Drive, Room, Width.
  - Level: master +0.0 to -0.8 dB.
  - Left: Snap, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -3 dB).
  - Drive's range x0.38: at 1 it changed the level +7.2 dB, now +3.7.
- Glass Stops: FM keys with a bark and a voice two octaves up that slowly breathes.
  - From the study's first round; macros Stops, Bark, Sparkle, Ring, Breath, Spread, Room, Hall.
  - Level: master +0.0 to +4.6 dB.
  - Left: Sparkle is subtle (difference -30 dB against the phrase), also at four times its range.
- Hammered Grand: An FM piano that goes from felt to wire with touch.
  - From the brief Felt and Wire; macros Wire, Hammer, Felt, Detune, Ring, Grit, Width, Room.
  - Level: master +0.0 to -2.3 dB.
- Quill Tines: An FM electric piano with a short bark at each strike and a breath of noise.
  - From the study's first round; macros Bell, Hammer, Bark, Ring, Grit, Width, Echo, Space.
  - Level: master +0.0 to +3.4 dB.
  - Left: Hammer is subtle (difference -45 dB against the phrase), also at four times its range.
- Reed Bark: An analog reed piano that barks when played hard, with tremolo.
  - From the brief Tine Weather; macros Bark, Reed, Symmetry, Bright, Tremolo, Ring, Phase, Room.
  - Level: master +0.0 to -4.3 dB.
  - Renamed: Fold_Shape to Symmetry.
  - Left: Bark, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -4 dB).
  - Left: Symmetry changes the level -14.2 dB at 1; narrowing it to 4 dB (x0.25) would keep less than a quarter of its range.
- Suitcase Circuit: A classic FM electric piano with grit and an auto-pan.
  - From the brief Tine Weather; macros Tine, Body, Bright, Grit, Ring, Pan, Chorus, Room.
  - Level: master +0.0 to +0.1 dB.
- Sympathetic Ghost: The recorded grand with strings that seem to sing back above it.
  - From the brief Ghost Piano; macros Ghost, Ring, Damp, Bloom, Dark, Shimmer, Release, Space.
  - Level: master +0.0 to +3.6 dB.
  - Left: Ghost, macro 1, the knob the take's page swept, changes the level +5.3 dB at 1.
- Taped Grand: The recorded grand behind felt and worn tape.
  - From the brief Felt and Wire; macros Felt, Heat, Wow, Hiss, Room, Release, Width, Age.
  - Level: master +0.0 to +4.4 dB.
- Tin Lantern: A struck bar between metal and glass; pressure bends its partials as it rings.
  - From the study's first round; macros Alloy, Mallet, Strike, Ring, Damp, Tremolo, Echo, Room.
  - Level: master +0.0 to +2.2 dB, held by the chord's peak.
- Tine Weather: An electric piano that breaks up when played hard, with a tremolo pressure deepens.
  - From the brief Tine Weather; macros Bark, Mallet, Glassy, Ring, Breakup, Tremolo, Phase, Room.
  - Level: master +0.0 to -0.5 dB.
- Wire Hymn: A plucked string with an FM bark beside it that slowly breathes in and out.
  - From the study's first round; macros Blend, Pick, Sideband, Decay, Drift, Width, Echo, Space.
  - Level: master -6.0 to -7.3 dB, held by the chord's peak.

### Pluck & Bell

- Cartridge Balafon: The recorded balafon doubled by an eight-bit blip on hard notes.
  - From the brief Balafon Circuit; macros Chip, Duty, Wood, Bright, Length, Blip, Echo, Room.
  - Level: master +0.0 to +2.1 dB, held by the chord's peak.
  - Renamed: Blip_Depth to Blip.
  - Left: Chip, macro 1, the knob the take's page swept, changes the level +6.8 dB at 1.
  - Bright reversed (+0.3), so it brightens.
- Folded Wood: A wooden bar that cracks into circuit noise when struck hard.
  - From the brief Balafon Circuit; macros Crack, Bits, Rate, Hardness, Decay, Symmetry, Echo, Room.
  - Level: master +0.0 to -6.2 dB.
  - Bits's range x2: it did almost nothing in its phrase; now a change of tone, level +1.2 dB.
  - Symmetry's range x0.54: at 1 it changed the level -6.5 dB, now -3.0.
- Hollow Bloom: A plucked string through a hollow comb that blooms on hard notes.
  - From the brief Hollow Bloom; macros Bloom, Interval, Hollow, Damp, Pick, Echo, Space, Length.
  - Level: master +0.0 to -3.9 dB, held by the range's peak.
- Melting Carillon: A bell that slides from metal to glass as it rings, with climbing echoes.
  - From the brief Bent Bells; macros Melt, Mallet, Position, Ring, Damp, Climb, Echo, Space.
  - Level: master +0.0 to +1.4 dB.
  - Renamed: Strike_Point to Position.
  - Left: Melt, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -4 dB).
- Octave Wake: A bell whose echoes climb an octave each time into a shimmering plate.
  - From the study's first round; macros Climb, Shimmer, Mallet, Ring, Alloy, Spread, Wet, Size.
  - Level: master +0.0 to +4.3 dB, held by the chord's peak.
- Tape Bloom: A plucked string into a wandering tape echo that warbles and darkens.
  - From the study's first round; macros Wow, Echo, Pick, Ring, Hiss, Repeats, Space, Age.
  - Level: master +0.0 to -0.0 dB.

### Strings

- Cello Undertow: Recorded cellos with a frozen digital shadow underneath.
  - From the brief Cello Undertow; macros Morph, Freeze, Scatter, Digital, Bow, Swell, Width, Space.
  - Level: master -5.0 to -3.3 dB.
  - Left: Morph, macro 1, the knob the take's page swept, changes the level +5.4 dB at 1.
  - Width's range x0.81: at 1 it changed the level -4.3 dB, now -4.0.
- Dulcimer Rain: Hammered metal bars in random ratchets over plucked strings: a dulcimer in the rain.
  - From the brief Tremolo Garden; macros Strings, Hammer, Alloy, Ring, Damp, Echo, Bright, Space.
  - Level: master -8.0 to +0.5 dB.
  - Renamed: Strings_Under to Strings.
  - Left: Strings, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -24 dB).
  - Clicks: 11 faults (burst 11); group C.
- Growl Undertow: Recorded cellos over a growling folded bass an octave down.
  - From the brief Cello Undertow; macros Undertow, Growl, Cutoff, Breathe, Bow, Swell, Width, Space.
  - Level: master -5.0 to -12.3 dB.
  - The growl (layer B) +4 dB: `b.mix = level=0` to `4`, the user's pick by ear.
  - Left: Undertow, macro 1, the knob the take's page swept, changes the level +4.3 dB at 1.
  - Growl's range x0.85: at 1 it changed the level +4.1 dB, now +3.8.
  - Width's range x0.60: at 1 it changed the level -4.9 dB, now -3.5.
- Looping Plectrum: Detuned saws re-plucked about thirteen times a second: a mandolin-like tremolo.
  - From the brief Tremolo Garden; macros Pluck, Speed, Wire, Body, Bite, Width, Swell, Space.
  - Level: master +0.0 to +2.8 dB.
  - Renamed: Pluck_Depth to Pluck.
- Mandola Haze: The recorded dan tranh as a fast tremolo with a drifting grain cloud an octave up.
  - From the brief Tremolo Garden; macros Haze, Bright, Scatter, Octave, Release, Width, Shimmer, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
  - Renamed: Octave_Cloud to Octave.
- Tremolo Garden: A plucked chord played as a fast tremolo, with a grain cloud above and glass bars below.
  - From the brief Tremolo Garden; macros Pick, Cloud, Bars, Damp, Scatter, Body, Shimmer, Space.
  - Level: master -8.0 to -10.0 dB, held by the chord's peak.

### Brass & Winds

- Vowel Brass: A synth brass that goes from horn to trumpet with velocity.
  - From the brief Brass Engine; macros Blat, Vowel, Breath, Bright, Mouth, Swell, Echo, Space.
  - Level: master +0.0 to +1.6 dB.
  - Space's range x0.75: at 1 it changed the level +4.6 dB, now +3.5.

### Arp & Sequence

- Mallet Clocks: Marimba and kalimba on two clocks that drift apart and meet again.
  - From the brief Two Clocks; macros Steps, Kalimba, Marimba, Dark, Length, Echo, Space, Width.
  - Level: master -5.0 to +5.0 dB, held by the chord's peak.
  - Renamed: Bright_Lane to Steps.
  - Left: Steps, macro 1, the knob the take's page swept, reads as almost nothing on a held note, but changes its phrase (difference -25 dB).
  - Length reversed (+0.4), so it lengthens the note.
  - Clicks: 4 faults (burst 4); group C.
- SID Talk: A strummed SID chord whose filter talks.
  - From the brief Talking Chords; macros Talk, Cutoff, Resonance, Grit, Pump, Echo, Space, Vibrato.
  - Level: master +0.0 to +5.9 dB.
  - Left: Cutoff changes the level -16.7 dB at 1; narrowing it to 4 dB (x0.21) would keep less than a quarter of its range.
  - Resonance's range x0.29: at 1 it changed the level -12.1 dB, now -1.0.
  - Mode, which did nothing (the filter's Morph on a band-pass), is Vibrato now: the sound's LFO on the pitch, a proposal.
- Table Talk: A strummed wavetable chord that changes vowel on the eighths.
  - From the brief Talking Chords; macros Speech, Vowel, Nasal, Bright, Pump, Echo, Space, Width.
  - Level: master +0.0 to +0.5 dB.
  - Left: Nasal is subtle (difference -34 dB against the phrase), also at four times its range.
  - Left: Bright is subtle (difference -34 dB against the phrase), also at four times its range.
  - Width reversed (+0.6), so it widens.

### Texture & FX

- Bending Bowls: Singing bowls struck by a wandering mallet, their partials bending as they ring.
  - From the brief Bending Bowls; macros Alloy, Mallet, Leap, Ring, Cloud, Echo, Freeze, Space.
  - Level: master +0.0 to +4.1 dB.
  - Freeze's range x0.58: at 1 it changed the level -6.0 dB, now -3.0.
- Iron Choir: Noise through two combs that sing hollow chords, stepping at random, a little crushed.
  - From the brief Rust Cathedral; macros Steps, Ring, Comb, Crush, Damp, Width, Swell, Space.
  - Level: master +0.0 to -2.7 dB.
  - Renamed: Second_Comb to Comb.
- Rolling Tines: Tine bars rolled through a ringing comb, each note's partials rising as it sounds.
  - From the brief Bending Bowls; macros Rise, Mallet, Comb, Ring, Alloy, Echo, Damp, Space.
  - Level: master +0.0 to +6.0 dB, at the ceiling.
