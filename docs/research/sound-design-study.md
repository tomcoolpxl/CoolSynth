# Sound design study: what the MiniFreak and Augmented designers do, and what CoolSynth can make of it

Research report, 2026-12-04, written beside a build session; nothing in the engine or the bank was changed.
Facts about Arturia's instruments come from the pages listed under Sources; facts about CoolSynth were checked in the code, with the file named.
Counts on the factory bank come from the bank files (`resources/presets/*.csbank`), by script, not by ear.
The two recordings the user supplied were measured, and 24 takes were written and rendered; the listening page is `build/sound-study/listen/index.html`.

## Contents

- [What the two pages show](#what-the-two-pages-show)
- [Their building blocks](#their-building-blocks)
- [The techniques, and how CoolSynth does them](#the-techniques-and-how-coolsynth-does-them)
- [Today's bank measured](#todays-bank-measured)
- [Two recordings measured](#two-recordings-measured)
- [The sound briefs](#the-sound-briefs)
- [The 25 briefs as takes](#the-25-briefs-as-takes)
- [Engine gaps](#engine-gaps)
- [Using recordings](#using-recordings)
- [Sources](#sources)

## What the two pages show

Neither page lists sound packs or preset counts.
Each shows single presets, one or two per designer, with a short note on how it was made and the designer's view of the instrument.
No page links to a pack, an interview or a video of its own; the designers' notes are on the pages themselves.

The MiniFreak page has eight presets.
- A pad that can sound smooth or plainly digital, played through both macros, velocity, pitch bend and the mod wheel, using all three effect slots (Solidtrax).
  - A search result quoting the same page adds that pressure speeds up its modulation; my own reads of the page did not return that sentence.
- A percussion sequence after Moog's DFAM, from the noise engine balanced between noise colours with enough body for a kick, played from the macros and the wheel (Red Means Recording).
- A vibrato on a square LFO whose rate climbs until it is too fast to hear as movement, and a slow filter fall with a long release that sounds like reverb without one; macros add chorus, delay, flanger and stutter (Simon Gallifet).
- An aggressive bass: simple sources through a long chain of distortions, sometimes heavy compression at the end, here a chorus before two distortion slots (Victor Morello).
- A detuned polyphonic lead of 2000s rave, glued by the multiband compressor with the reverb and the analogue noise floor (Florian Marin).
- Small percussive FM keys from the two-operator FM engine; both macros move it from a hammer on a tine to a bell organ by changing the oscillator mix and the FM ratio; velocity shapes it strongly (Yuli Yolo).
- A sound meant to show how each engine has a character of its own (Maxime Audfray).
- A harp from a noise click with a sharp envelope into the comb filter with a little damping, tuned for a long time (Matthieu Bosshardt).

The MiniFreak 49's sound design page, found while searching, has nine more.
- Inharmonic modal percussion with stereo spread kept dry, and a little audio-rate filter modulation tied to velocity for grit on the transients (Martin Rabiller).
- Keys with an LFO on the filter cutoff and on the multiband compressor, so changing the LFO rate changes the rhythm (Joseph Gilling).
- A sine-wave arpeggio with heavy random modulation, the wheel and macros morphing it (Michael Feiner).
- A trance lead built on stereo spread, which velocity, the wheel and both macros grow from small to huge (Solidtrax).
- A gritty lo-fi slow pad that two macros push toward a sharp lead (Drew Schlesinger).
- Minimal keys from Noise Engineering's SawX engine with a delicate instability (Florian Marin).
- A bouncing plucked arpeggio from FM with random FM and ring modulation (Si Begg).
- Supersaw swells spread across the stereo field that move through overtones on their own (Torcrafter).

The Augmented page has twelve presets across the series.
- A cluster chord, a sixth over a fifth, for brass (Victor Morello).
- Ambient pieces after Eno, a choir sample under a big reverb (Joe Sheldrick).
- A warm filtered hybrid choir whose timbre the mod wheel moves, adding space and brightness (Yuli Yolo).
- Horns that the Morph knob turns into heavy synth brass (Richard Veenstra).
- A slow cinematic pulse: sustained resampled winds morphing to granulated clarinet, LFO 1 on volume for the rhythm, pressure for a nostalgic touch (Marco Iodice).
- A familiar sample with a glassy synth over it, phaser, chorus, delay and reverb; Morph on held notes gives a fluttering choir (Ed Ten Eyck).
- Morph between ancient and modern instruments, automated across tracks for scene changes (Konstantin Klem).
- A choir with subtle inner movement from a swell through a formant filter (Quentin Feuillard).
- Strings morphing from organic to electronic (Zain Hayat); mallets combined with synth engines, then modulation, macros and effects (Gustavo Bravetti); two sounds morphed with effects and modulation (Arovane).

What they have in common.
- The sources are plain: one or two engines, often a classic one.
- What makes each sound is one move that changes it while it plays: a macro that crosses from one character to another, a modulation whose speed or depth is itself moved, an effect treated as part of the voice.
- Velocity, pressure and the wheel always do something beyond loudness.
- Arturia's product manager said in an interview that he asked the designers for "something edgier" than cutoff and decay: a plain patch plus one control that pushes it somewhere digital or aggressive.

## Their building blocks

The MiniFreak, from its product pages, Sound On Sound's review and the manual's pages on ManualsLib.
- Two digital oscillators; Arturia's pages give 22 modes in one place and 31 in another.
  - Engines named include basic waves, virtual analogue, waveshaper, two-operator FM, formant, chords, speech, modal, Karplus-Strong, superwave, harmonic (32 sines), wavetable, sample, several granular modes, noise, and three Noise Engineering engines (SawX, Harm, Bass).
  - Oscillator 2 can instead process oscillator 1: comb filter, phase filter, multimode filters, a "Destroy" folder and crusher, FM and ring modulation.
- A polyphonic analogue state-variable filter, low-pass, band-pass and high-pass, self-oscillating; the 49-key model adds audio-rate filter modulation and stereo spread.
- An ADSR on the amplifier and a cycling envelope per voice.
  - Modes Env, Run (free, all voices in phase) and Loop (retriggers each cycle, per voice).
  - Rise, Fall and Hold or Sustain, each slope's curve from exponential to logarithmic, a stage order that decides where a cycle restarts, retrigger from each key, the first key, any key or either LFO, and tempo sync.
- Two LFOs per voice: sine, triangle, saw, square, sample-and-hold, slewed sample-and-hold, two exponential shapes, and a drawn Shaper wave from a library of 16 factory and 8 user shapes; 0.015 to 100 Hz or synced; retrigger free, per key, first key, one cycle, from the other LFO, from the cycling envelope or from the sequencer's start.
- A separate vibrato LFO the wheel can bring in.
- A modulation matrix of 7 sources and 9 assignable destinations on three pages; a destination can be another routing's amount, which the manual calls modulating the modulation.
  - I could not read the seven sources' names from the manual pages that loaded; the review and the pages mention the envelopes, LFOs, velocity and pressure, the wheel, the keyboard and the macros.
- Two macros, each moving up to four parameters by offsets of up to plus or minus 100 %, outside the matrix.
- Three effect slots in series, each insert or send: chorus, phaser, flanger, reverb, delay, distortion, bit crusher, two EQs, multiband compressor, super unison and two vocoders.
- A 64-step sequencer with four modulation lanes recorded step by step or live, Spice and Dice to randomise gate, velocity, octave and envelope per step, and an arpeggiator with ratchet, repeat, mutate and octave randomise; chord and scale modes.
- Six voices, or twelve paraphonic; monophonic pressure from the keys, polyphonic pressure accepted over MIDI.
- Per-voice keyboard follow modes, from the product manager's interview: a fixed value per voice, as a Prophet-5's voices differ, or a new random value per note.

The Augmented series, from its pages.
- Two layers, each with two sources, sampled or synthesised (virtual analogue, granular, wavetable, harmonic, a sample player for impacts and noise).
- Morph blends the two layers, and the designers assign further parameters to it.
- Seven macros: Time, Color, Motion, FX A, FX B, Reverb, Delay.
- Two LFOs, two function generators, two random sources, four keyboard sources, vibrato and tremolo.
- Two effect slots per layer from sixteen types, delay and reverb as sends, and a 16-step arpeggiator with a chance lane and patterns that renew themselves.

## The techniques, and how CoolSynth does them

Each technique is listed with what CoolSynth has for it today, checked in `external/coolsynth-engine/src/synth/v3/`, and what is missing.

A plain source made alive by one move.
- Today: any slot value can be moved by the matrix's 24 routings per layer, with a second source scaling each routing (via) and six curves (`ModMatrix.h`).
- Missing: nothing in the engine; the bank rarely does it (see Today's bank measured).

One oscillator processing another.
- Today: a generator can sync, ring-modulate, frequency-modulate or amplitude-modulate the next (`Combine` in `Module.h`), and a Grain slot can play live grains of the generator before it.
  - Missing: the processors (Ladder, SVF, Comb, Formant, Folder, Crusher, Drive) take the sum of all generators; one generator cannot go through a comb while another stays dry, except by putting them on two layers.

A noise click into a tuned comb, and plucked models.
- Today: Noise with the third envelope on its level into the Comb processor (tune, feedback up to 0.98, damping, key track, polarity, mix); the String generator does a pluck natively, and Modal strikes wood, metal, glass and tine bars whose material morphs while they ring.

The cycling envelope.
- Today: all three envelopes and the global one can loop (attack, hold and decay while the key is held), each slope has its own curve, and the global envelope can loop, sync to the tempo and start at the first key or every key, which covers the Run mode for a whole layer (`Envelope.h`, `Part.h`).
- Missing.
  - A voice envelope cannot sync to the tempo.
  - It cannot be retriggered by an LFO.
  - Its times are read once per note (`ModMatrix.h`: "Envelope times are read once per note"), so a looping envelope cannot speed up while it runs; the bouncing-ball repeat must be built from an LFO whose rate an envelope moves, which works.
  - Modulation is computed every 32 samples at twice the sample rate (about 3,000 times a second at 48 kHz), so a looping envelope does not reach audio rate; audio-rate movement exists only in the Ladder's G3-to-cutoff input and the generator combines.

Drawn LFO shapes.
- Today: eight fixed shapes, sample-and-hold and smooth random among them, 0.01 to 50 Hz or 16 tempo divisions, delay, fade-in and one-shot (`Lfo.h`); the step source plays 16 drawn values with slides, but one per layer, tempo-locked, shared by all voices (`GlobalModulators.h`).
- Missing: a drawn or multi-segment shape per voice at a free rate.

Modulating a modulation.
- Today: every routing has a via source that multiplies it, and the wheel has a fixed path to LFO 1's depth.
- Missing: via can only scale; it cannot add a base amount the source then raises, so "a little always, more with the wheel" needs two routings; a macro cannot be a destination.

Macros that move several things.
- Today: eight macros, each a matrix source, so every destination a macro moves costs one of the 24 slots per layer, and an effect setting one of 8 effect routes per layer (`EffectRoutes.h`); in a two-layer sound, a macro that touches both layers costs a slot in each.
- In the 24 takes below, the eight macros took 2 to 8 matrix slots and up to 8 effect routes per layer; Tape Bloom used all 8 effect routes, and a two-layer take writes each shared macro twice (Velour Stack: five macro routings in each layer).

Velocity and pressure shaping the timbre.
- Today: velocity, release velocity, key, a per-note random value, a slow drift, pressure (the larger of the channel's and the key's own) and the expression pedal are all matrix sources (`Voice.cpp`); each envelope has its own velocity amount; the layer mode can split two layers by velocity.
- Missing: nothing; release velocity and pressure are unused in the bank.

Effects as part of the voice.
- Today: insert and master effect settings move by effect routes, but only from sources that are the same for every voice: macros, the global LFOs, the global envelope, the step source, Chaos, the wheel, bend, pressure and the pedal.
- Missing: velocity or a voice envelope cannot drive an effect; the per-voice Drive, Folder and Crusher processors stand in for "distortion that hits on the attack", and a global envelope set to every note stands in for an envelope on an effect.

Stacking effects of one kind.
- Today: six inserts per layer and six master slots, any type in any order, repeats allowed (`Inserts.h`), plus per-voice Drive, Folder and Crusher.
- Missing: the Compressor has only amount and mix, with no threshold, attack, release or sidechain; there is no multiband compressor and no gate.

Audio-rate filter modulation.
- Today: the Ladder's "G3 To Cutoff" moves the cutoff by generator 3's signal sample by sample, whatever G3's level in the mix (`LadderProcessor.h`).
- Missing: the SVF has no such input.

Stereo spread per voice and per key.
- Today: voice spread places each voice of a poly layer, unison spreads its copies, key can drive pan, and each layer has a pan and a fine tune.
- Missing: layer balance, detune and spread exist as parameters but the bank format cannot set them (`BankFile.cpp` has no key for them) and they are not modulation destinations.

Per-voice variation.
- Today: a per-note random value and a per-voice drift.
- Missing: a fixed value per voice number, the Prophet-like spread the product manager described.

Random and slow wander.
- Today: sample-and-hold and smooth random LFO shapes, the per-note random value, and Chaos, a smooth random walk of 0.01 to 10 Hz per layer.

Sequenced modulation and dice.
- Today: the step source (16 values, slides, 1 to 16 steps, locked to the song when its retrigger is off) and the arpeggiator: 11 patterns, Euclidean rhythms, ratchets with chance, note chance, accents, swing, latch and patterns that renew (`Arpeggiator.h`).
- Missing: a note sequencer, more than one modulation lane per layer, per-step probability for modulation, a mutate that keeps its changes, and a scale mode; the quantized curve snaps a pitch routing to semitones only.
- Missing: arpeggiator settings, global LFO rates, the step rate and the Chaos rate are not modulation destinations.

Morph between two layers.
- Today: no single control; a macro can raise one layer's generator levels and lower the other's (two to six routings), which works but is not equal-power and costs slots.

Sample and synth hybrids.
- Today: the Sample generator plays 40 recorded instruments and the player's own files; Grain plays five built-in sources, the player's files or the voice's own sound live; a layer can hold a recording and another a synth.

Formant movement.
- Today: the Formant processor's vowel and size are modulatable, and the Wavetable generator has a vocal table.

Wavetables scanned by an LFO.
- Today: position is modulatable; there are four factory tables of 16 frames (classic, digital, vocal, chip) and the player's own of 1 to 256 frames (`Wavetables.h`).
- Missing: more factory tables.

Audio input and vocoder.
- Missing: neither is in the engine.

## Today's bank measured

Counted by scripts over the 14 bank files; "routes" are matrix routings and effect routes, both layers together.

Size and layers.
- 139 sounds; 6 use both layers (Deep Field, Fizz Melody, Juno Pad, Sea Pad, Supersaw, Tine Clav).

Modulation.
- Matrix routes per sound: median 5, mean 5.7, most 18; 7 sounds have 12 or more, none uses more than 18 of the 24.
- Routes that act with every macro at 0 (neither source nor via a macro): median 0, mean 0.86; 88 sounds have none and 114 have at most one.
- 121 sounds have a routing gated by a macro, mostly LFO 1 to pitch behind macro 4, named Vibrato in 43 sounds.
- With the macros at rest, only 27 sounds have an envelope, LFO, global LFO, global envelope or step source moving a timbre setting; the rest change colour only through the fixed envelope 2 to P1's cutoff, or not at all.
- Envelope loop: 0 sounds. Chaos: 0. Global envelope: 1 (Riser). Step source: 5. LFO 2: 3. Global LFO 1: 26, of which 11 act at rest.
- 41 sounds have the per-note random value, every one behind a macro (Loose); 41 set a voice drift.

Macros.
- 97 sounds name four macros and 42 name three; macro 1 is unused in 41, all 40 Conservatory instruments among them.
- No sound uses macros 5 to 8.
- Macro routes per sound: median 6, most 16.
- Of 645 macro routes, 162 stretch envelope times, 92 change an LFO rate, 76 move a cutoff, 142 move an effect setting and 173 something else.
- The most common names are Vibrato and Bright (43 each), then Detune (24), Linger (22), Swell (21), Loose (18) and Tail (17): the same few jobs across the bank.
- Only one sound stores a macro position other than 0.

Playing.
- Velocity reaches more than loudness in 20 sounds; in 71 it only makes notes louder.
- 46 sounds have no velocity routing and an amplifier that ignores velocity; 37 of them are Conservatory instruments whose recordings carry velocity themselves; the other 9 are 808 Kit, Succession 808, Contact Opening I, FM Keys, Fizz Melody and the four Minimoog and Prophet-5 rebuilds (the 808 circuits may take velocity as accent; I did not check).
- Pressure: 0 sounds. Expression pedal: 0. Release velocity: 0. Pitch bend as a source: 0.
- Mod wheel: 7 sounds. Key as a source: 6, and key-scaled envelope times in 3.

Effects.
- 28 sounds have no effect, 67 one, 23 two, 15 three and 6 four or more.
- The plate reverb is in 92 sounds; then delay 22, drive 17, chorus 14, pitch 14, lo-fi 10, and room, EQ, compressor and stutter 3 each, phaser, pump and flanger 2 each; the Grain effect in none.
- 4 sounds move an effect from something other than a macro.

Sources and processors.
- Generator slots: VA 116, Sample 43, Noise 11, FM2 9, Wavetable 7, Chip 5, FM4 5, Grain 5, Modal 3, String 3, and one each of TB-303, Kick and the three 808 models.
- Processor slots: Ladder 69, SVF 12, Drive 5, Formant 3, Crusher 3, Folder 1, Comb 1.

Where it is thin.
- The Conservatory's 40 instruments average 3.9 routes, none moving the timbre at rest; their macros are Loose, Linger and Vibrato.
- The Night Bus's 17 sounds average 3.3 routes and 0.9 outside the macros.
- The Museum is the richest (9.2 routes on average), because the rebuilt instruments' own envelopes and key scaling were copied in.
- In short: one source, one filter, one reverb, four macros of which one stretches time and one adds vibrato, and nothing moving unless a macro is turned.

## Two recordings measured

The user supplied two recordings captured from the MiniFreak sound design page.
- "Seet" is the FM keys preset by Yuli Yolo: small percussive keys from the two-operator FM engine; both macros move it from a hammer on a tine toward a bell organ through the oscillator mix and the FM ratio; velocity matters.
- "Aevus Aeternu" is Solidtrax's pad, smooth or digital, played through both macros, velocity, bend and the wheel, using all three effect slots.
- Both are MP3s at 320 kbit/s and 44.1 kHz, so nothing above about 16 kHz is trusted.

Method.
- Decoded with ffmpeg to 48 kHz WAV in `build/sound-study/`, measured with numpy and scipy by scripts there (`overview.py`, `part.py`, `bandmod.py`, `chords.py`, `partial_decay.py`, `echoes.py`, `compare.py`).
- Python ran with `-E -P` rather than `-I`: `-I` hides the user site where numpy is installed; `-P` still keeps the script's folder off the import path for the data.
- Pictures: `seet_overview.png`, `aevus_overview.png` and the `*_zoom.png` files beside them.
- Brightness is the spectral centroid; width is the side signal's level against the mid in dB (0 dB means as much side as mid) and the left-right correlation; "top" is the 2 to 8 kHz band's share of the whole.

Renders.
- The renderer was copied once to `build/sound-study/CoolSynthRender.exe` and only that copy was used; it ran from there and opened no window.
- The renderer has no macro input, so each sweep was rendered from a copy of the bank where every macro 1 source reads the expression pedal instead, with CC 11 ramped from 0 to 127 over the played notes; it has no pressure input either, so what pressure does is written but not heard.
- Each phrase was levelled to −20 LUFS integrated (BS.1770, my own implementation of the K-weighting and gating) and its sweep given the same gain; no file needed trimming for peaks.
- The debug renderer printed its memory-leak report after the sounds using the Sample generator; the files were written and measured normally.

### Keys recording ("Seet")

Its parts.
- 0.65 to 15.7 s: struck FM keys playing an arpeggio (S1).
- 15.7 to 24.7 s: the same arpeggio with an organ partial two octaves up and a wider image (S2).
- 24.7 to 29.2 s: the last bar and the ring-out (S3).
- Boundaries: the start from silence; 15.7 s from the per-bar spectrum (the 4× partial appears from the sixth bar on, together with the drop in left-right correlation from 0.74 to 0.41); 24.7 s from the last onset.

Notes and tempo (sure).
- Each bar is eight eighth notes: G4 B♭4 D5 G5 A5 B♭5 A5 G5; in bars 3 and 7 the third note is E♭5; in bars 4 and 8 it is E5 and the fifth is C6.
- Onsets every 0.375 s: 160 BPM in eighths, or 80 BPM in sixteenths.

S1, the struck keys.
- Partials: the fundamental strongest, a partial at 2.40 times the note on every note (within 0.5 %) and a broad band at 0.4 times under the low notes (157 Hz under G4); 4× is weak (−28 dB against the fundamental at G4).
  - Sum and difference of the note and a modulator at 1.4 times it, as two-operator FM or a ring modulator gives; the ratio is sure, the method medium.
- Envelope: attacks under 10 ms (medium: 5 ms frames); the fundamental falls about 27 dB a second, a T60 of 2.2 to 2.3 s; the 2.4× partial falls 12 dB in the first quarter second while the fundamental falls 5, so the FM depth decays over roughly 0.3 to 0.4 s (medium).
- Brightness: median 777 Hz (462 to 926); its main movement is at 0.33 Hz, the bar itself as the arpeggio climbs, not an LFO (sure); the top band sits 30 dB down.
- Width: side 8.7 dB under mid, correlation 0.75.
- No steady vibrato was found (low confidence: changing notes hide it).

S2, the organ partial.
- A partial at exactly 4 times each note appears (G6 over G4 at about −2 to −12 dB), with a twin about 6 cents above it: a slow beat near 5 Hz (medium).
- The 2.4× partials are weaker; brightness median 873 Hz; top 19 dB down.
- Width: side 3.3 dB under mid, correlation 0.35, so much wider; consistent with the designer's note that the macros change the oscillator mix (here toward a second oscillator two octaves up, slightly detuned) and, perhaps, a chorus.

S3, the ring-out.
- The tail falls 15 to 17 dB a second, an RT60 of 3.4 to 4 s; dark (top 40 dB down) and wider than the notes (side 2 dB over mid, correlation −0.14).
- The left and right channels correlate best at a 0.30 s offset in the tail: probably a stereo echo (low confidence; the 0.375 s note spacing masks repeats during the phrase).

In MiniFreak terms (my reading, not the designer's).
- Oscillator 1 on the two-operator FM engine at a ratio near 1.4, its FM amount falling over a few hundred milliseconds from the main or cycling envelope, velocity on the FM amount.
- Oscillator 2 a sine or basic wave two octaves up, its level raised by the macro (the oscillator mix), slightly detuned; the analogue low-pass fairly low and not tracking much.
- Effects: chorus or super unison for the width in S2, a stereo delay and a dark reverb.

In CoolSynth terms.
- FM2 at ratio 1.4, the third envelope on Index, a sine two octaves up whose level macro 1 raises, an SVF low-pass near 2.4 kHz with little key tracking, chorus, ping-pong delay on the dotted quarter, plate.
- Or a ring modulator: a sine, and a second sine 5.83 semitones up (semi 6, fine −17) with combine Ring, its amount falling with the third envelope.

The takes for S1 (bank text below).
- Quill Tines, the closest: FM2 at 1.4 with a falling Index, a 30 ms noise strike, a sine two octaves up behind macro 1.
- Tin Lantern: a Modal bar between metal and glass (material 1.85, second partial near 2.36), struck at a random place each note; pressure bends the bar's partials while it rings.
- Wire Hymn: two layers, a plucked String and a quiet FM bark set apart in stereo; a global LFO at the bar's 0.33 Hz breathes the bark.
- Pulse Orchard: the ring-modulator version, with an eight-step lane giving every arpeggio step its own amount of bark, and Chaos wandering the ring partial.

The takes for S2.
- Chapel Bar, the closest: FM2 at 1.4 plus two sines two octaves up, 7 cents apart, through a wide chorus.
- Glass Stops: FM4 as two pairs, operator 2 barking at 1.4 into the note, operator 3 singing at 4 times, a slow global LFO on its level; each voice at its own stereo place.
- Bells Over Reeds: two layers, a Modal bar and a chip organ table two octaves up whose level an eight-step lane sets per note.
- Choir Bellows: a struck tine with a vocal wavetable two octaves up that swells in behind it, through a formant filter whose vowel wanders on Chaos.

The takes for S3.
- Long Hall Tines, the closest: the FM keys into a damped plate and a ping-pong echo.
- Octave Wake: a glass-and-tine bar whose echoes climb an octave each repeat through the Pitch effect's feedback, into a shimmering plate.
- Grain Afterglow: the ring-modulated keys into the Grain effect replaying the last 0.7 s as a wide cloud; pressure thickens it.
- Tape Bloom: a plucked String into a tape echo whose time wanders on Chaos and a worn lo-fi stage.

How close the numbers came (final renders).
- Quill Tines against S1: brightness 781 against 777 Hz; width −9.7 against −8.7 dB; the bar-rate movement at 0.33 Hz in both; the top band 17 dB down against 30; the 4× partial −19 against −28 dB; the per-note pulse in level is stronger in the render.
  - Three rounds: Index from 1.2 to 0.35 and its envelope halved (the first render was twice as bright), longer decay and release (the recording's notes ring 2.2 s), the filter down to 2.4 kHz with little key tracking.
  - What is left: the recording's top octaves are quieter and its notes blend more; a softer strike and an analogue filter's gentler slope would be the next moves, and the MP3 itself takes a little off the top.
- Chapel Bar against S2: brightness 965 against 873 Hz; width −4.0 against −3.3 dB, correlation 0.43 against 0.35; the 4× partial −9 against −2 dB at G4 (a crude measure, read at one note); top 11 against 19 dB down.
- Glass Stops against S2: brightness 887 against 873 Hz.
- Long Hall Tines against S3: RT60 5.2 against 3.4 s; top 20 against 40 dB down; width −3.4 against +2.1 dB.
  - The recording's tail is mostly side; the plate and ping-pong left more in the middle than its effects did, and a shorter, darker reverb would be the next round.
- The others were placed in the neighbourhood and left: brightness 893 to 1244 Hz, widths −4.7 to −12.4 dB.

### Pad recording ("Aevus Aeternu")

Its parts.
- 0 to 8 s: the pad swelling in under a C-minor chord (A1).
- 8 to 16 s: the held pad with the upper voices moving (A2).
- 16 to 24.2 s: the brightest stretch, then the top closing (A3); the recording stops before the sound ends.
- Boundaries: there is no silence; the parts follow the chord changes and the brightness curve, so they are less sharp than the keys' (medium).

Notes (sure for the bass, medium for the upper voices, read in 2 s windows).
- C2, C3 and E♭3 held throughout.
- 0 to 2.5 s: G3, E♭4, G4 above; then A♭3 enters; by 4.5 s B♭3; 6.5 to 8.5 s: A♭3 and B♭3 without G3.
- 8.5 to 12.5 s: G3 and A♭3; 12.5 to 14.5 s: A♭3, B♭3, C4; 14.5 to 16.5 s: A♭3, B♭3, E♭4.
- 16.5 s to the end: G3, C4, E♭4, with C5 briefly near 19 s.

Measurements.
- Partials: a dense harmonic series to about 10 kHz; peaks split into clusters at +6, +13, +16 and +26 cents: many detuned copies of a saw-like wave (sure); nothing inharmonic.
- Brightness: median 209, 248 and 269 Hz in the three parts; the voicing is bass-heavy (C2 and C3 among the loudest peaks); top 25, 22 and 19 dB down.
- Attack: the 400 Hz to 1.5 kHz band rises 25 dB in the first second; 1.5 to 5 kHz rises from −45 to −9 dB in the first second and to full at 2 s; overall within 3 dB of full at 2.3 s; so the amplifier opens in about a second and a filter over about two (medium).
- Movement: brightness ripples at 0.42 to 0.46 Hz in every part (about 2.2 s a cycle, medium to sure); level ripples at 0.89 to 1.0 Hz; the top band (5 to 14 kHz) breathes slowly, about 7.7 s a cycle (0.13 Hz), swinging 10 to 40 dB (medium: only three cycles); partials waver about 3.5 Hz with a spread of 7 to 14 cents (medium: chorus or vibrato, the two cannot be told apart here).
- Width: side within 2 dB of mid above 200 Hz, correlation about 0.2; 3 to 6 dB under mid below 200 Hz. Very wide, the bass included.
- The close: from about 19.5 s the 1.5 to 5 kHz band falls 45 dB in three seconds while 40 to 400 Hz falls only 4 to 8 dB until 22 s.
  - That is a filter closing while the bass sustains; whether the keys went up with a long amplifier release or a macro was turned down cannot be told from the sound.
- The left and right channels correlate best at a 0.24 s offset: perhaps a stereo delay (low confidence).
- No rhythm: no tempo.

In MiniFreak terms (my reading).
- Oscillator 1 on the superwave engine, oscillator 2 on a digital engine (a wavetable or SawX) for the "digital" side the designer describes, the macros moving the balance toward it.
- The analogue low-pass opened by a slow envelope, an LFO at about 0.45 Hz on the cutoff or a wave parameter, a slow 7 to 8 s movement on the top (an LFO or the cycling envelope in Run mode), the vibrato LFO or a chorus at about 3.5 Hz.
- All three effect slots: chorus, delay, reverb.

In CoolSynth terms.
- Two layers: seven detuned saws, with three saws and a sine an octave below, through the Ladder, and a five-voice digital wavetable on the second layer; the second envelope opening the cutoff over 2.6 s; a global LFO at 0.13 Hz on the cutoff and the wavetable position; LFO 1 at 3.5 Hz on pitch by about 10 cents; chorus at 0.45 Hz, ping-pong delay, plate.

The takes for A1.
- Velour Stack, the closest: the two-layer saw and digital wavetable stack above.
- String Vapour: a Grain cloud from the strings sample over a quiet saw stack; a looping global envelope, two bars up and two down, moves an SVF from low-pass to high-pass; Chaos walks the grains.
- Comb Fog: pink noise sung into pitch by a key-tracked comb at high feedback over a low saw; the comb's ring breathes on the slow global LFO.
- Folded Dusk: plain FM tones through a wavefolder whose drive rises with a slow envelope as a filter would open; an eight-step lane with slides walks the fold's symmetry.

The takes for A2.
- Tide Choir: a vocal wavetable stack through a formant filter, each voice's own slow LFO moving its vowel, so the moving top voices speak differently from the held bass.
- Two Moons, the closest: saws on the 7.7 s global LFO in one layer, a chip-table wavetable through the SID filter breathing at 0.45 Hz in the other.
- Step Halo: detuned saws whose brightness steps on the beat from an eight-step lane with slides, under a slow random wander.
- Drawbar Drift: four sines as an organ (2, 3 and 4.01 times), each voice drifting, no filter movement: the colour is in the operator levels.

The takes for A3.
- Ember Close, the closest: the saw and wavetable stack open and bright; on release the filter envelope shuts in 0.4 s while the amplifier takes five.
- Worn Sunset: saws through the Ladder and a tube drive pushed by the filter envelope, then a lo-fi stage whose wow wanders on Chaos.
- Prism Fall: a digital wavetable whose position climbs with the filter envelope and falls back on release, so the close is a change of timbre; a faint spectral octave above.
- Horn Dusk: two layers, the recorded horns sustaining and a saw stack whose filter closes on release.

How close the numbers came.
- Velour Stack against A1: brightness 281 against 209 Hz; top 25.0 against 24.6 dB down; within 3 dB of full at 2.7 against 2.3 s; the brightness ripple at 0.46 against 0.45 Hz and the level ripple at 0.89 against 0.89 Hz; width −3.0 against −1.9 dB, correlation 0.30 against 0.22.
  - Three rounds: cutoffs down by about an octave and a half, a sine under the saws, attacks lengthened to 3 s with a slow-starting curve, a deeper chorus.
  - What is left: the recording carries more of its energy in the bass; its width reaches the bass, where CoolSynth's chorus and unison spread are narrower.
- Two Moons against A2: brightness 261 against 248 Hz; top 34 against 22 dB down (darker than the recording); width −3.9 against −2.6 dB.
- Ember Close against A3: brightness 285 against 269 Hz; top 22 against 19 dB down.
  - The close: in the render the top falls 13 dB in the first second against the recording's 7, but the bass falls 7 dB against 1.
  - The recording's bass holds while its top closes; a release cannot do that, a filter moved while the keys are held can. The next round would close the filter with a macro or a long envelope decay instead of the release.
- The others: brightness 258 to 615 Hz against 209 to 269 Hz; the wavetable and folder takes stay brighter by design.

What these show CoolSynth can and cannot do.
- It made every kind of move these two sounds rely on: a falling FM depth, a second oscillator raised by a macro, detuned stacks, a slow filter opening, slow LFOs on brightness at the measured rates, a vibrato or chorus at the measured rate and depth, stereo width.
- Where the numbers missed, the reasons were these.
  - The chorus and unison do not widen the bass as much as the recording's pad (side 3 to 6 dB under mid below 200 Hz in the recording, more in the renders); a stereo detune between layers would help, but layer spread and detune cannot be set from the bank.
  - Budgets held (at most 14 of 24 matrix slots and 8 of 8 effect routes per layer), but one take filled its effect routes and two-layer takes had to write every shared macro twice; richer sounds will reach the limits.
  - The pad's close could be a filter moved while held or a release; the recording cannot say which.
  - Pressure was written into every take but could not be rendered: the renderer has no pressure input.
  - Nothing measured needed a block CoolSynth lacks; the drawn LFO shapes and the cycling envelope's retrigger options were not needed for these two.

### The takes' bank text

The whole bank is `build/sound-study/takes_final.csbank`; it renders with `CoolSynthRender --bank takes_final.csbank --preset NAME`. Room "Study" is a placeholder. Levels were not set for the factory bank: the page's files were levelled after rendering.

```
# Sound study takes (docs/research/sound-design-study.md, "Two recordings measured"). Drafts for listening, not factory sounds.
# S1: the struck FM keys arpeggio. S2: the same arpeggio with an organ partial two octaves up, wider.
# S3: the ring-out. A1: the pad swelling in. A2: the held pad with moving top voices. A3: the bright pad and its close.

# ---------------------------------------------------------------- S1: struck FM keys

[Quill Tines]
room = Study
kind = Keys
# Two-operator FM at 1.4 : 1, the measured sidebands at 0.4 and 2.4 times the note; the bark decays in about 0.4 s,
# the note in about 2.4 s; a 30 ms puff of noise is the strike.
g1 = FM2 ratio=1.4 index=0.35 carrier=1 feedback=0 level=0.8
g2 = Noise type=white tone=0.4 level=0
g3 = VA shape=sine oct=2 rand=0 level=0
p1 = SVF mode=lp cutoff=2400 res=0.05 key=0.2
env1 = attack=1 decay=3200 sustain=0 release=2600 decayCurve=-0.6 velocity=0.6
env2 = attack=0.5 decay=30 sustain=0 release=30
env3 = attack=0.5 decay=380 sustain=0 release=300 decayCurve=-0.4
lfo1 = shape=sine rate=5.2 delay=200 fade=300 retrigger=on
voice = env2ToP1=0 drift=1.5
arp = off tempo=160
mod = src=env3 dst=g1.index amount=0.12
mod = src=env2 dst=g2.level amount=0.06
mod = src=vel dst=g1.index amount=0.08
mod = src=key dst=g1.index amount=-0.12
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
mod = src=at dst=g1.feedback amount=0.4
i1 = Chorus rate=0.4 depth=0.3 mix=0.18
i2 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.14
i3 = Reverb size=0.6 damping=0.4 mix=0.22 predelay=20 lowcut=120
mix = level=-9
master = 0
macros = names=Bell,Hammer,Bark,Ring,Grit,Width,Echo,Space
mod = src=macro1 dst=g1.ratio amount=0.18
mod = src=macro1 dst=g3.level amount=0.35
mod = src=env2 dst=g2.level amount=0.4 via=macro2
mod = src=macro3 dst=g1.index amount=0.2
mod = src=macro4 dst=env1.time amount=0.5
mod = src=macro5 dst=g1.feedback amount=0.35
fx = src=macro6 dst=i1.mix amount=0.4
fx = src=macro6 dst=i1.depth amount=0.4
fx = src=macro7 dst=i2.mix amount=0.25
fx = src=macro7 dst=i2.feedback amount=0.3
fx = src=macro8 dst=i3.mix amount=0.25
fx = src=macro8 dst=i3.size amount=0.25

[Tin Lantern]
room = Study
kind = Keys
# A struck bar between metal and glass (material 1.85: a second partial near 2.36 times the note), each note struck at
# its own place; pressure bends the bar's partials while it rings.
g1 = Modal material=1.85 decay=2.4 hard=0.25 pos=0.22 damp=0.2 release=0.4 level=0.9
g2 = Modal material=tine decay=0.6 hard=0.8 pos=0.1 damp=0.4 oct=1 level=0.06
p1 = SVF mode=lp cutoff=3200 res=0.05 key=0.4
env1 = attack=0.5 decay=16000 sustain=0 release=2600 velocity=0.5
glfo1 = shape=sine sync=off rate=4.5 retrigger=off
voice = env2ToP1=0 drift=1
arp = off tempo=160
mod = src=vel dst=g1.hard amount=0.35
mod = src=vel dst=g2.level amount=0.2
mod = src=key dst=g1.decay amount=-0.35
mod = src=random dst=g1.pos amount=0.08
mod = src=at dst=g1.material amount=0.3
mod = src=glfo1 dst=vca amount=-0.5 curve=unipolar via=wheel
i1 = Delay sync=on division=1/8. mode=pingpong feedback=0.35 mix=0.12
i2 = Room size=0.55 damping=0.35 width=1 mix=0.3
mix = level=-6
master = 0
macros = names=Alloy,Mallet,Strike,Ring,Damp,Tremolo,Echo,Room
mod = src=macro1 dst=g1.material amount=0.35
mod = src=macro2 dst=g1.hard amount=0.3
mod = src=macro2 dst=g2.level amount=0.2
mod = src=macro3 dst=g1.pos amount=0.3
mod = src=macro4 dst=g1.decay amount=0.2
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=g1.damp amount=0.5
mod = src=glfo1 dst=vca amount=-0.6 curve=unipolar via=macro6
fx = src=macro7 dst=i1.mix amount=0.25
fx = src=macro7 dst=i1.feedback amount=0.3
fx = src=macro8 dst=i2.mix amount=0.3
fx = src=macro8 dst=i2.size amount=0.3

[Wire Hymn]
room = Study
kind = Keys
# Two layers: a plucked string, and an FM bark on its own layer, a little sharp and set apart in stereo. A slow global
# LFO at the phrase's own rate (0.33 Hz) breathes the bark in and out.
parts = stack
g1 = String excite=click decay=2.6 damp=0.4 pick=0.35 pos=0.3 release=0.5 level=0.9
p1 = SVF mode=lp cutoff=2600 res=0.05 key=0.5
env1 = attack=0.5 decay=16000 sustain=0 release=1600 velocity=0.5
voice = env2ToP1=0 drift=1
play = mode=poly voiceSpread=0.5
mix = pan=-0.25
mod = src=vel dst=g1.pick amount=0.3
mod = src=at dst=p1.cutoff amount=0.15
b.g1 = FM2 ratio=1.4 index=0.4 carrier=1 level=0.4
b.p1 = Off
b.env1 = attack=1 decay=1800 sustain=0 release=1200 velocity=0.8
b.env3 = attack=0.5 decay=300 sustain=0 release=200
b.glfo1 = shape=sine sync=off rate=0.33 retrigger=off
b.mod = src=env3 dst=g1.index amount=0.12
b.mod = src=glfo1 dst=g1.index amount=0.1
b.mod = src=wheel dst=g1.pitch amount=0.003
b.voice = env2ToP1=0 drift=2
b.mix = pan=0.3 fine=6 level=-4
arp = off tempo=160
f1 = Chorus rate=0.3 depth=0.35 mix=0.2
f2 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.12
f3 = Reverb size=0.6 damping=0.4 mix=0.22 predelay=20 lowcut=120
master = -6
macros = names=Blend,Pick,Sideband,Decay,Drift,Width,Echo,Space
mod = src=macro1 dst=g1.level amount=-0.4
mod = src=macro2 dst=g1.pick amount=0.3
mod = src=macro4 dst=env1.time amount=0.4
mod = src=random dst=pitch amount=0.002 via=macro5
b.mod = src=macro1 dst=g1.level amount=0.4
b.mod = src=macro3 dst=g1.index amount=0.25
b.mod = src=macro4 dst=env1.time amount=0.4
b.mod = src=random dst=pitch amount=0.003 via=macro5
fx = src=macro6 dst=f1.mix amount=0.4
fx = src=macro7 dst=f2.mix amount=0.25
fx = src=macro8 dst=f3.mix amount=0.25
fx = src=macro8 dst=f3.size amount=0.25

[Pulse Orchard]
room = Study
kind = Keys
# Ring modulation instead of FM: a sine times a sine 5.83 semitones up gives the same 0.4 and 2.4 partials. The ring's
# share fades with the third envelope, and an eight-step lane gives every arpeggio step its own bark.
g1 = VA shape=sine rand=0 level=0.6
g2 = VA shape=sine rand=0 combine=ring amount=0.2 semi=6 fine=-17 level=0.7
p1 = SVF mode=lp cutoff=3200 res=0.1 key=0.5
env1 = attack=1 decay=3000 sustain=0 release=2500 velocity=0.6
env3 = attack=0.5 decay=320 sustain=0 release=200
step = values=1,0.2,0.5,0,0.8,0.1,0.6,0.3 length=8 division=1/8 retrigger=off
chaos = rate=0.3
voice = env2ToP1=0 drift=1
arp = off tempo=160
mod = src=env3 dst=g2.amount amount=0.3
mod = src=step dst=g2.amount amount=0.2
mod = src=vel dst=g2.amount amount=0.2
mod = src=at dst=g2.pitch amount=0.02
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
lfo1 = shape=sine rate=5 retrigger=on
i1 = Pitch pitch=12 mix=0.12 mode=heads
i2 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.12
i3 = Reverb size=0.6 damping=0.45 mix=0.22 predelay=15 lowcut=120
mix = level=-7
master = 0
macros = names=Ring,Lane,Alloy,Length,Wander,Shadow,Tone,Space
mod = src=macro1 dst=g2.amount amount=0.6
mod = src=macro1 dst=p1.cutoff amount=0.1
mod = src=step dst=g2.amount amount=0.4 via=macro2
mod = src=macro3 dst=g2.pitch amount=0.04
mod = src=macro4 dst=env1.time amount=0.5
mod = src=chaos dst=g2.pitch amount=0.01 via=macro5
mod = src=macro7 dst=p1.cutoff amount=-0.25
fx = src=macro6 dst=i1.mix amount=0.35
fx = src=macro8 dst=i3.mix amount=0.25
fx = src=macro8 dst=i3.size amount=0.25

# ---------------------------------------------------------------- S2: bell and organ partial, wider

[Chapel Bar]
room = Study
kind = Keys
# The FM keys plus two sines two octaves up, seven cents apart: the measured partial at four times the note with its
# slow beating, wide through the chorus.
g1 = FM2 ratio=1.4 index=0.25 carrier=1 level=0.7
g2 = VA shape=sine oct=2 rand=0 level=0.5
g3 = VA shape=sine oct=2 fine=7 rand=0 level=0.38
p1 = SVF mode=lp cutoff=2300 res=0.05 key=0
env1 = attack=1 decay=3200 sustain=0 release=2600 velocity=0.5
env3 = attack=0.5 decay=350 sustain=0 release=250
voice = env2ToP1=0 drift=1.5
play = mode=poly voiceSpread=0.6
arp = off tempo=160
mod = src=env3 dst=g1.index amount=0.12
mod = src=vel dst=g1.index amount=0.12
mod = src=key dst=g2.level amount=-0.15
mod = src=at dst=g3.level amount=0.25
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
lfo1 = shape=sine rate=5.5 retrigger=on
i1 = Chorus rate=0.35 depth=0.7 mix=0.5
i2 = Delay sync=on division=1/4. mode=pingpong feedback=0.32 mix=0.14
i3 = Reverb size=0.65 damping=0.35 mix=0.25 predelay=20 lowcut=120
mix = level=-9
master = 0
macros = names=Organ,Bark,Beat,Ring,Grit,Width,Echo,Space
mod = src=macro1 dst=g2.level amount=0.3
mod = src=macro1 dst=g3.level amount=0.25
mod = src=macro2 dst=g1.index amount=0.2
mod = src=macro3 dst=g3.pitch amount=0.004
mod = src=macro4 dst=env1.time amount=0.5
mod = src=macro5 dst=g1.feedback amount=0.4
fx = src=macro6 dst=i1.mix amount=0.4
fx = src=macro6 dst=i1.depth amount=0.3
fx = src=macro7 dst=i2.mix amount=0.25
fx = src=macro8 dst=i3.mix amount=0.25
fx = src=macro8 dst=i3.size amount=0.2

[Glass Stops]
room = Study
kind = Keys
# Four operators as two pairs: 1 carries the note with 2 barking at 1.4, 3 sings two octaves up with 4 lightly on it.
# A slow global LFO breathes the upper pair; each voice sits at its own place in the stereo field.
g1 = FM4 algo=twoPairs ratio2=1.4 ratio3=4 ratio4=8 level2=0.02 level3=0.4 level4=0.01 fb=0 level=0.8
p1 = SVF mode=lp cutoff=2300 res=0.05 key=0
env1 = attack=1 decay=2600 sustain=0 release=1700 velocity=0.5
env3 = attack=0.5 decay=400 sustain=0 release=250
glfo1 = shape=triangle sync=off rate=0.33 retrigger=off
voice = env2ToP1=0 drift=1
play = mode=poly voiceSpread=0.8
arp = off tempo=160
mod = src=env3 dst=g1.level2 amount=0.08
mod = src=vel dst=g1.level2 amount=0.12
mod = src=glfo1 dst=g1.level3 amount=0.1
mod = src=at dst=g1.level4 amount=0.15
mod = src=wheel dst=g1.ratio4 amount=0.05
i1 = Room size=0.5 damping=0.3 width=1 mix=0.3
i2 = Reverb size=0.7 damping=0.3 mix=0.18 predelay=25 lowcut=150
mix = level=-8
master = 0
macros = names=Stops,Bark,Sparkle,Ring,Breath,Spread,Room,Hall
mod = src=macro1 dst=g1.level3 amount=0.3
mod = src=macro2 dst=g1.level2 amount=0.15
mod = src=macro3 dst=g1.level4 amount=0.12
mod = src=macro4 dst=env1.time amount=0.5
mod = src=glfo1 dst=g1.level3 amount=0.2 via=macro5
mod = src=random dst=pan amount=0.4 via=macro6
fx = src=macro7 dst=i1.mix amount=0.3
fx = src=macro7 dst=i1.size amount=0.3
fx = src=macro8 dst=i2.mix amount=0.3
fx = src=macro8 dst=i2.size amount=0.2

[Bells Over Reeds]
room = Study
kind = Keys
# Layer A strikes a bar near glass; layer B is a chip organ two octaves up whose level an eight-step lane sets for
# every arpeggio step, panned apart from A.
parts = stack
g1 = Modal material=1.9 decay=2.6 hard=0.28 pos=0.25 damp=0.2 release=0.3 level=0.9
p1 = Off
env1 = attack=0.5 decay=16000 sustain=0 release=1800 velocity=0.5
voice = env2ToP1=0 drift=1
mix = pan=-0.3
mod = src=vel dst=g1.hard amount=0.35
mod = src=key dst=g1.decay amount=-0.3
mod = src=at dst=g1.material amount=0.25
b.g1 = Chip chip=scc wave=table table=organ oct=2 level=0.35
b.p1 = SVF mode=lp cutoff=2600 res=0.05 key=0.5
b.env1 = attack=8 decay=2000 sustain=0 release=1200 velocity=0.7
b.step = values=1,0.3,0.6,0.1,0.9,0.2,0.7,0.4 length=8 division=1/8 retrigger=off
b.mod = src=step dst=g1.level amount=0.25
b.mod = src=lfo1 dst=pitch amount=0.004 via=wheel
b.lfo1 = shape=sine rate=5.5 retrigger=on
b.voice = env2ToP1=0 drift=3
b.mix = pan=0.35 fine=-5 level=-6
arp = off tempo=160
f1 = Chorus rate=0.3 depth=0.4 mix=0.25
f2 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.12
f3 = Reverb size=0.65 damping=0.35 mix=0.25 predelay=20 lowcut=120
master = -6
macros = names=Reeds,Lane,Glass,Ring,Mallet,Width,Echo,Space
b.mod = src=macro1 dst=g1.level amount=0.35
b.mod = src=step dst=g1.level amount=0.3 via=macro2
mod = src=macro3 dst=g1.material amount=0.35
mod = src=macro4 dst=env1.time amount=0.4
b.mod = src=macro4 dst=env1.time amount=0.4
mod = src=macro5 dst=g1.hard amount=0.3
fx = src=macro6 dst=f1.mix amount=0.4
fx = src=macro7 dst=f2.mix amount=0.25
fx = src=macro8 dst=f3.mix amount=0.25
fx = src=macro8 dst=f3.size amount=0.2

[Choir Bellows]
room = Study
kind = Keys
# A struck tine with a vocal wavetable two octaves up that breathes in behind it, both through a formant filter whose
# vowel drifts on Chaos: the organ partial becomes a small choir.
g1 = Modal material=tine decay=2.4 hard=0.28 pos=0.2 damp=0.2 release=0.3 level=0.8
g2 = Wavetable table=vocal pos=0.4 unison=2 detune=10 spread=1 oct=2 level=0
p1 = Formant vowel=1.5 size=1 res=0.4 mix=0.5
env1 = attack=0.5 decay=16000 sustain=0 release=1700 velocity=0.5
env3 = attack=250 decay=1600 sustain=0 release=800
chaos = rate=0.25
voice = env2ToP1=0 drift=2
arp = off tempo=160
mod = src=env3 dst=g2.level amount=0.35
mod = src=chaos dst=p1.vowel amount=0.25
mod = src=vel dst=g1.hard amount=0.3
mod = src=at dst=g2.pos amount=0.3
mod = src=wheel dst=p1.vowel amount=0.4
i1 = Chorus rate=0.3 depth=0.45 mix=0.3
i2 = Reverb size=0.75 damping=0.35 mix=0.28 predelay=25 lowcut=150 shimmer=0.1
mix = level=-6
master = 0
macros = names=Choir,Vowel,Mouth,Ring,Mallet,Width,Shimmer,Space
mod = src=macro1 dst=g2.level amount=0.35
mod = src=macro2 dst=p1.vowel amount=0.5
mod = src=macro3 dst=p1.size amount=-0.25
mod = src=macro4 dst=env1.time amount=0.4
mod = src=macro5 dst=g1.hard amount=0.3
fx = src=macro6 dst=i1.mix amount=0.4
fx = src=macro7 dst=i2.shimmer amount=0.4
fx = src=macro8 dst=i2.mix amount=0.25
fx = src=macro8 dst=i2.size amount=0.15

# ---------------------------------------------------------------- S3: the ring-out

[Long Hall Tines]
room = Study
kind = Keys
# The FM keys into a bright hall of about four seconds and a dotted-quarter echo: the measured tail.
g1 = FM2 ratio=1.4 index=0.35 carrier=1 level=0.8
g2 = VA shape=sine oct=2 rand=0 level=0.15
p1 = SVF mode=lp cutoff=3800 res=0.05 key=0.5
env1 = attack=1 decay=2500 sustain=0 release=2000 velocity=0.6
env3 = attack=0.5 decay=380 sustain=0 release=300
lfo1 = shape=sine rate=5.2 retrigger=on
voice = env2ToP1=0 drift=1.5
play = mode=poly voiceSpread=0.5
arp = off tempo=160
mod = src=env3 dst=g1.index amount=0.12
mod = src=vel dst=g1.index amount=0.15
mod = src=at dst=g2.level amount=0.25
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
i1 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.24
i2 = Reverb size=0.5 damping=0.75 mix=0.3 predelay=30 lowcut=150 modulation=0.6
mix = level=-9
master = 0
macros = names=Hall,Echo,Bark,Ring,Bright,Organ,Feedback,Predelay
fx = src=macro1 dst=i2.size amount=0.15
fx = src=macro1 dst=i2.mix amount=0.25
fx = src=macro2 dst=i1.mix amount=0.25
mod = src=macro3 dst=g1.index amount=0.2
mod = src=macro4 dst=env1.time amount=0.5
fx = src=macro5 dst=i2.damping amount=-0.15
mod = src=macro5 dst=p1.cutoff amount=0.15
mod = src=macro6 dst=g2.level amount=0.3
fx = src=macro7 dst=i1.feedback amount=0.35
fx = src=macro8 dst=i2.predelay amount=0.3

[Octave Wake]
room = Study
kind = Pluck & Bell
# A glass-and-tine bar whose echoes climb an octave each time through the Pitch effect's feedback, into a shimmering plate.
g1 = Modal material=2.2 decay=2.2 hard=0.3 pos=0.22 damp=0.25 release=0.3 level=0.9
p1 = SVF mode=lp cutoff=8000 res=0.05 key=0.4
env1 = attack=0.5 decay=16000 sustain=0 release=1600 velocity=0.5
voice = env2ToP1=0 drift=1
arp = off tempo=160
mod = src=vel dst=g1.hard amount=0.35
mod = src=key dst=g1.decay amount=-0.3
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
lfo1 = shape=sine rate=5 retrigger=on
i1 = Pitch pitch=12 mix=0.3 delay=375 feedback=0.35 mode=heads spread=8
i2 = Reverb size=0.8 damping=0.3 mix=0.32 predelay=20 lowcut=150 shimmer=0.3
mix = level=-6
master = 0
macros = names=Climb,Shimmer,Mallet,Ring,Alloy,Spread,Wet,Size
fx = src=macro1 dst=i1.feedback amount=0.4
fx = src=macro2 dst=i2.shimmer amount=0.5
mod = src=macro3 dst=g1.hard amount=0.3
mod = src=macro4 dst=env1.time amount=0.4
mod = src=macro4 dst=g1.decay amount=0.15
mod = src=macro5 dst=g1.material amount=0.25
fx = src=macro6 dst=i1.spread amount=0.4
fx = src=macro7 dst=i1.mix amount=0.3
fx = src=macro8 dst=i2.size amount=0.15
fx = src=at dst=i1.mix amount=0.3

[Grain Afterglow]
room = Study
kind = Keys
# The ring-modulated keys into a grain cloud that replays the last second, scattered wide, so the phrase lingers as a
# haze after the keys stop. Pressure thickens the cloud.
g1 = VA shape=sine rand=0 level=0.6
g2 = VA shape=sine rand=0 combine=ring amount=0.2 semi=6 fine=-17 level=0.7
p1 = SVF mode=lp cutoff=6000 res=0.05 key=0.5
env1 = attack=1 decay=2300 sustain=0 release=1600 velocity=0.6
env3 = attack=0.5 decay=320 sustain=0 release=200
voice = env2ToP1=0 drift=1
arp = off tempo=160
mod = src=env3 dst=g2.amount amount=0.45
mod = src=vel dst=g2.amount amount=0.2
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
lfo1 = shape=sine rate=5 retrigger=on
i1 = Grain size=220 density=24 position=700 spray=0.5 pitch=0 spread=1 mix=0.35
i2 = Room size=0.6 damping=0.4 width=1 mix=0.3
mix = level=-7
master = 0
macros = names=Cloud,Scatter,Ring,Length,Upper,Grain,Room,Tone
fx = src=macro1 dst=i1.mix amount=0.4
fx = src=macro2 dst=i1.spray amount=0.4
mod = src=macro3 dst=g2.amount amount=0.4
mod = src=macro4 dst=env1.time amount=0.5
fx = src=macro5 dst=i1.pitch amount=0.25
fx = src=macro6 dst=i1.size amount=0.3
fx = src=macro7 dst=i2.mix amount=0.3
mod = src=macro8 dst=p1.cutoff amount=-0.2
fx = src=at dst=i1.density amount=0.3
fx = src=at dst=i1.mix amount=0.2

[Tape Bloom]
room = Study
kind = Pluck & Bell
# A plucked string into a tape echo whose speed wanders on Chaos, and a worn tape stage: the tail warbles and darkens.
g1 = String excite=click decay=2.8 damp=0.35 pick=0.4 pos=0.25 release=0.5 level=0.9
p1 = SVF mode=lp cutoff=5000 res=0.05 key=0.5
env1 = attack=0.5 decay=16000 sustain=0 release=1800 velocity=0.5
chaos = rate=0.4
voice = env2ToP1=0 drift=2
arp = off tempo=160
mod = src=vel dst=g1.pick amount=0.3
mod = src=lfo1 dst=pitch amount=0.004 via=wheel
lfo1 = shape=sine rate=5 retrigger=on
i1 = LoFi wow=0.25 flutter=0.15 hiss=0.05 bandwidth=0.7 mix=1
i2 = Delay time=375 feedback=0.55 mix=0.25 mode=tape
i3 = Reverb size=0.7 damping=0.5 mix=0.22 predelay=10 lowcut=120
mix = level=-4
master = 0
macros = names=Wow,Echo,Pick,Ring,Hiss,Repeats,Space,Age
fx = src=macro1 dst=i1.wow amount=0.4
fx = src=macro2 dst=i2.mix amount=0.25
mod = src=macro3 dst=g1.pick amount=0.3
mod = src=macro4 dst=g1.decay amount=0.2
fx = src=macro5 dst=i1.hiss amount=0.2
fx = src=macro6 dst=i2.feedback amount=0.3
fx = src=macro7 dst=i3.mix amount=0.25
fx = src=macro8 dst=i1.bandwidth amount=-0.4
fx = src=chaos dst=i2.time amount=0.02
fx = src=at dst=i1.flutter amount=0.4

# ---------------------------------------------------------------- A1: the pad swelling in

[Velour Stack]
room = Study
kind = Pad
# Two layers: seven detuned saws, and a five-voice digital wavetable; a low-pass that opens over two seconds; the highs
# breathe on a 7.7 s global LFO; a 3.5 Hz wobble of about ten cents; very wide.
parts = stack
g1 = VA shape=saw unison=7 detune=28 spread=1 level=0.7
g2 = VA shape=saw oct=-1 unison=3 detune=12 spread=0.6 level=0.65
g3 = VA shape=sine oct=-1 rand=0 level=0.45
p1 = Ladder mode=lp24 cutoff=250 res=0.15 key=0.3 bass=1
env1 = attack=3000 attackCurve=0.3 decay=3000 sustain=1 release=3200 velocity=0.3
env2 = attack=2600 decay=4000 sustain=0.6 release=900
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
lfo1 = shape=triangle rate=3.5 retrigger=off
voice = env2ToP1=0 drift=3
mod = src=env2 dst=p1.cutoff amount=0.25
mod = src=env2 dst=p1.cutoff amount=0.1 via=vel
mod = src=glfo1 dst=p1.cutoff amount=0.08
mod = src=lfo1 dst=pitch amount=0.002
mod = src=at dst=lfo1.rate amount=0.25
b.g1 = Wavetable table=digital pos=0.3 unison=5 detune=20 spread=1 level=0.35
b.p1 = SVF mode=lp cutoff=800 res=0.1 key=0.4
b.env1 = attack=2400 decay=3000 sustain=1 release=3200 velocity=0.3
b.glfo1 = shape=sine sync=off rate=0.13 phase=180 retrigger=off
b.mod = src=glfo1 dst=g1.pos amount=0.15
b.mod = src=wheel dst=g1.pos amount=0.4
b.voice = env2ToP1=0 drift=4
b.mix = fine=5 level=-6
f1 = Chorus rate=0.45 depth=0.8 mix=0.45
f2 = Delay sync=on division=1/4. mode=pingpong feedback=0.35 mix=0.1
f3 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
master = -12
macros = names=Digital,Open,Breathe,Swell,Shimmer,Width,Wobble,Space
b.mod = src=macro1 dst=g1.level amount=0.35
b.mod = src=macro1 dst=g1.pos amount=0.3
b.mod = src=macro1 dst=p1.cutoff amount=0.25
mod = src=macro2 dst=p1.cutoff amount=0.2
b.mod = src=macro2 dst=p1.cutoff amount=0.2
mod = src=glfo1 dst=p1.cutoff amount=0.1 via=macro3
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro4 dst=env2.time amount=0.3
b.mod = src=macro4 dst=env1.time amount=0.3
mod = src=lfo1 dst=pitch amount=0.003 via=macro7
fx = src=macro5 dst=f3.shimmer amount=0.4
fx = src=macro6 dst=f1.mix amount=0.4
fx = src=macro8 dst=f3.mix amount=0.25
fx = src=macro8 dst=f3.size amount=0.15

[String Vapour]
room = Study
kind = Pad
# A grain cloud from the bowed-strings sample with a quiet saw stack under it; a looping global envelope, two bars up
# and two bars down, moves a state-variable filter from low-pass to high-pass and back; Chaos walks the grains.
g1 = Grain sample=strings pos=0.35 scan=0.05 size=260 density=36 spray=0.35 pitch=0.06 spread=1 level=0.8
g2 = VA shape=saw unison=3 detune=15 spread=0.8 level=0.3
p1 = SVF mode=lp>hp cutoff=800 res=0.15 key=0.3 morph=0
env1 = attack=2200 decay=3000 sustain=1 release=3500 velocity=0.2
genv = attack=2bars decay=2bars sustain=0 release=1500 loop=on sync=on
chaos = rate=0.15
voice = env2ToP1=0 drift=3
arp = off tempo=80
mod = src=genv dst=p1.morph amount=0.25
mod = src=chaos dst=g1.pos amount=0.15
mod = src=vel dst=p1.cutoff amount=0.12
mod = src=at dst=g1.density amount=0.25
mod = src=wheel dst=g1.p7 amount=0.25
i1 = Chorus rate=0.3 depth=0.4 mix=0.25
i2 = Reverb size=0.85 damping=0.4 mix=0.32 predelay=40 lowcut=150
mix = level=-6
master = 0
macros = names=Morph,Scatter,Body,Swell,Bright,Wander,Width,Space
mod = src=genv dst=p1.morph amount=0.3 via=macro1
mod = src=macro1 dst=p1.morph amount=0.5
mod = src=macro2 dst=g1.spray amount=0.35
mod = src=macro3 dst=g2.level amount=0.35
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p1.cutoff amount=0.2
mod = src=chaos dst=g1.pos amount=0.25 via=macro6
fx = src=macro7 dst=i1.mix amount=0.4
fx = src=macro8 dst=i2.mix amount=0.25
fx = src=macro8 dst=i2.size amount=0.12

[Comb Fog]
room = Study
kind = Pad
# Pink noise sung into pitch by a key-tracked comb at high feedback, over a low saw; the comb's ring breathes on the
# slow global LFO and its damping wanders on Chaos.
g1 = Noise type=pink tone=0.8 level=0.6
g2 = VA shape=saw oct=-1 unison=3 detune=14 spread=1 level=0.45
p1 = Comb tune=0 fb=0.9 damp=0.3 key=1 mix=0.85
p2 = SVF mode=lp cutoff=1500 res=0.1 key=0.4
env1 = attack=1600 decay=3000 sustain=1 release=3200 velocity=0.2
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
chaos = rate=0.2
voice = env2ToP1=0 drift=2
play = mode=poly voiceSpread=1
arp = off tempo=80
mod = src=glfo1 dst=p1.fb amount=0.06
mod = src=chaos dst=p1.damp amount=0.15
mod = src=vel dst=p2.cutoff amount=0.15
mod = src=at dst=p1.fb amount=0.08
mod = src=wheel dst=p1.tune amount=0.25 curve=quantized
i1 = Chorus rate=0.4 depth=0.5 mix=0.3
i2 = Reverb size=0.8 damping=0.45 mix=0.3 predelay=30 lowcut=150
mix = level=-4
master = 0
macros = names=Ring,Air,Saw,Swell,Bright,Wander,Width,Space
mod = src=macro1 dst=p1.fb amount=0.06
mod = src=macro1 dst=p1.damp amount=-0.3
mod = src=macro1 dst=p2.cutoff amount=0.15
mod = src=macro2 dst=p1.mix amount=-0.4
mod = src=macro3 dst=g2.level amount=0.3
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p2.cutoff amount=0.25
mod = src=chaos dst=p1.damp amount=0.25 via=macro6
fx = src=macro7 dst=i1.mix amount=0.4
fx = src=macro8 dst=i2.mix amount=0.25
fx = src=macro8 dst=i2.size amount=0.12

[Folded Dusk]
room = Study
kind = Pad
# A plain FM tone folded by a wavefolder whose drive rises with a slow envelope, as a filter would open; a sixteen-step
# lane with slides, one bar a step, walks the fold's symmetry; a slow phaser.
g1 = FM2 ratio=1 index=0.6 carrier=1 level=0.6
g2 = FM2 ratio=2 index=0.4 carrier=1 fine=9 level=0.4
p1 = Folder drive=3 sym=0 mix=1
p2 = SVF mode=lp cutoff=1100 res=0.1 key=0.4
env1 = attack=1200 decay=3000 sustain=1 release=3200 velocity=0.2
env2 = attack=2200 decay=4000 sustain=0.5 release=1000
step = values=0,0.4,0.8,0.3,-0.2,-0.6,-0.1,0.5 slides=1,1,1,1,1,1,1,1 length=8 division=1/2 glide=1 retrigger=off
voice = env2ToP1=0 drift=3
play = mode=poly voiceSpread=1
arp = off tempo=80
mod = src=env2 dst=p1.drive amount=0.35
mod = src=step dst=p1.sym amount=0.3
mod = src=vel dst=p1.drive amount=0.1
mod = src=at dst=p2.cutoff amount=0.15
mod = src=wheel dst=g1.index amount=0.25
i1 = Phaser rate=0.12 depth=0.6
i2 = Chorus rate=0.4 depth=0.45 mix=0.3
i3 = Reverb size=0.8 damping=0.45 mix=0.3 predelay=30 lowcut=150
mix = level=-6
master = 0
macros = names=Fold,Walk,Index,Swell,Bright,Phase,Width,Space
mod = src=macro1 dst=p1.drive amount=0.3
mod = src=step dst=p1.sym amount=0.4 via=macro2
mod = src=macro3 dst=g1.index amount=0.2
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p2.cutoff amount=0.2
fx = src=macro6 dst=i1.depth amount=0.35
fx = src=macro7 dst=i2.mix amount=0.4
fx = src=macro8 dst=i3.mix amount=0.25

# ---------------------------------------------------------------- A2: the held pad, top voices moving

[Tide Choir]
room = Study
kind = Pad
# A vocal wavetable stack through a formant filter; each voice's own slow LFO moves its vowel, so the moving top voices
# speak differently from the held bass; the highs breathe on the 7.7 s global LFO.
g1 = Wavetable table=vocal pos=0.45 unison=5 detune=22 spread=1 level=0.7
g2 = VA shape=saw oct=-1 unison=3 detune=12 spread=0.6 level=0.5
p1 = Formant vowel=1 size=1 res=0.45 mix=0.6
p2 = Ladder mode=lp24 cutoff=800 res=0.1 key=0.3 bass=0.6
env1 = attack=900 decay=3000 sustain=1 release=3200 velocity=0.3
lfo1 = shape=sine rate=0.2 retrigger=off
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
voice = env2ToP1=0 drift=3
arp = off tempo=80
mod = src=lfo1 dst=p1.vowel amount=0.3
mod = src=random dst=p1.vowel amount=0.2
mod = src=glfo1 dst=p2.cutoff amount=0.1
mod = src=vel dst=p2.cutoff amount=0.1
mod = src=at dst=p1.size amount=-0.2
mod = src=wheel dst=g1.pos amount=0.35
i1 = Chorus rate=0.45 depth=0.5 mix=0.3
i2 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
mix = level=-7
master = 0
macros = names=Vowel,Age,Open,Swell,Speak,Body,Width,Space
mod = src=macro1 dst=p1.vowel amount=0.5
mod = src=macro2 dst=p1.size amount=-0.3
mod = src=macro3 dst=p2.cutoff amount=0.2
mod = src=macro4 dst=env1.time amount=0.3
mod = src=lfo1 dst=p1.vowel amount=0.3 via=macro5
mod = src=macro6 dst=g2.level amount=0.3
fx = src=macro7 dst=i1.mix amount=0.4
fx = src=macro8 dst=i2.mix amount=0.25
fx = src=macro8 dst=i2.size amount=0.12

[Two Moons]
room = Study
kind = Pad
# Two layers breathing on two clocks: A's saws on the 7.7 s global LFO, B's chip-table wavetable through the SID
# filter at the measured 0.45 Hz ripple, half a beat apart in stereo.
parts = stack
g1 = VA shape=saw unison=5 detune=25 spread=1 level=0.7
p1 = Ladder mode=lp24 cutoff=600 res=0.15 key=0.3 bass=0.6
env1 = attack=1000 decay=3000 sustain=1 release=3200 velocity=0.3
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
voice = env2ToP1=0 drift=3
mix = pan=-0.2
mod = src=glfo1 dst=p1.cutoff amount=0.12
mod = src=vel dst=p1.cutoff amount=0.1
mod = src=at dst=p1.res amount=0.25
b.g1 = Wavetable table=chip pos=0.5 unison=3 detune=18 spread=1 level=0.4
b.p1 = SVF mode=lp cutoff=1200 res=0.35 key=0.4 char=sid6581
b.env1 = attack=1500 decay=3000 sustain=1 release=3000 velocity=0.3
b.glfo1 = shape=sine sync=off rate=0.45 retrigger=off
b.mod = src=glfo1 dst=g1.level amount=0.15
b.mod = src=glfo1 dst=p1.cutoff amount=0.06
b.mod = src=wheel dst=g1.pos amount=0.4
b.voice = env2ToP1=0 drift=4
b.mix = pan=0.3 fine=6 level=-6
arp = off tempo=80
f1 = Chorus rate=0.45 depth=0.5 mix=0.3
f2 = Delay sync=on division=1/4. mode=pingpong feedback=0.3 mix=0.1
f3 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
master = -12
macros = names=Moon,Open,Tide,Swell,Grit,Width,Echo,Space
b.mod = src=macro1 dst=g1.level amount=0.35
b.mod = src=macro1 dst=p1.cutoff amount=0.2
b.mod = src=macro1 dst=p1.res amount=0.3
mod = src=macro2 dst=p1.cutoff amount=0.2
b.mod = src=macro2 dst=p1.cutoff amount=0.15
mod = src=glfo1 dst=p1.cutoff amount=0.1 via=macro3
b.mod = src=glfo1 dst=g1.level amount=0.2 via=macro3
mod = src=macro4 dst=env1.time amount=0.3
b.mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p1.drive amount=0.3
fx = src=macro6 dst=f1.mix amount=0.4
fx = src=macro7 dst=f2.mix amount=0.25
fx = src=macro8 dst=f3.mix amount=0.25

[Step Halo]
room = Study
kind = Pad
# Detuned saws whose brightness steps on the beat: an eight-step lane with slides, a quarter note a step, locked to
# the tempo, under a slow random wander; a stereo echo on the dotted quarter.
g1 = VA shape=saw unison=5 detune=25 spread=1 level=0.7
g2 = VA shape=pulse pw=0.3 oct=-1 level=0.3
p1 = Ladder mode=lp24 cutoff=650 res=0.2 key=0.3 bass=0.6
env1 = attack=900 decay=3000 sustain=1 release=3000 velocity=0.3
step = values=0,0.6,0.2,0.9,0.1,0.5,-0.2,0.7 slides=1,0,1,0,1,0,1,0 length=8 division=1/4 glide=0.6 retrigger=off
lfo2 = shape=smoothRandom rate=0.3 retrigger=off
voice = env2ToP1=0 drift=3
arp = off tempo=80
mod = src=step dst=p1.cutoff amount=0.1
mod = src=lfo2 dst=g2.pw amount=0.2
mod = src=vel dst=p1.cutoff amount=0.1
mod = src=at dst=p1.res amount=0.25
mod = src=wheel dst=lfo2.rate amount=0.5
i1 = Chorus rate=0.45 depth=0.5 mix=0.3
i2 = Delay sync=on division=1/4. mode=pingpong feedback=0.35 mix=0.15
i3 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
mix = level=-8
master = 0
macros = names=Steps,Open,Pulse,Swell,Glide,Width,Echo,Space
mod = src=step dst=p1.cutoff amount=0.15 via=macro1
mod = src=macro2 dst=p1.cutoff amount=0.2
mod = src=macro3 dst=g2.level amount=0.3
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p1.res amount=0.25
fx = src=macro6 dst=i1.mix amount=0.4
fx = src=macro7 dst=i2.mix amount=0.25
fx = src=macro8 dst=i3.mix amount=0.25

[Drawbar Drift]
room = Study
kind = Pad
# Four sines as an organ (2, 3 and 4 times the note, the top one a little sharp), each voice drifting on its own,
# through a slow chorus and a big plate: a pad with no filter at all, its colour moved by the operator levels.
g1 = FM4 algo=organ ratio2=2 ratio3=3 ratio4=4.01 level2=0.35 level3=0.18 level4=0.12 fb=0.1 level=0.8
g2 = VA shape=saw unison=3 detune=18 spread=1 level=0.2
p1 = SVF mode=lp cutoff=6000 res=0.05 key=0.4
env1 = attack=1000 decay=3000 sustain=1 release=3200 velocity=0.3
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
chaos = rate=0.3
voice = env2ToP1=0 drift=6
play = mode=poly voiceSpread=1
arp = off tempo=80
mod = src=glfo1 dst=g1.level4 amount=0.15
mod = src=chaos dst=g1.level3 amount=0.12
mod = src=vel dst=g1.level2 amount=0.15
mod = src=at dst=g1.fb amount=0.3
mod = src=wheel dst=g1.level4 amount=0.35
i1 = Chorus rate=0.45 depth=0.6 mix=0.35
i2 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
mix = level=-7
master = 0
macros = names=Stops,Upper,Grit,Swell,Saw,Wander,Width,Space
mod = src=macro1 dst=g1.level3 amount=0.3
mod = src=macro2 dst=g1.level4 amount=0.3
mod = src=macro3 dst=g1.fb amount=0.4
mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=g2.level amount=0.3
mod = src=chaos dst=g1.level4 amount=0.2 via=macro6
fx = src=macro7 dst=i1.mix amount=0.4
fx = src=macro8 dst=i2.mix amount=0.25

# ---------------------------------------------------------------- A3: bright pad, then the close

[Ember Close]
room = Study
kind = Pad
# The detuned saw pad open and bright; on release the filter envelope shuts in under a second while the amplifier takes
# three, as measured: the top goes first and the body glows on.
parts = stack
g1 = VA shape=saw unison=7 detune=28 spread=1 level=0.7
g2 = VA shape=saw oct=-1 unison=3 detune=12 spread=0.6 level=0.6
g3 = VA shape=sine oct=-1 rand=0 level=0.45
p1 = Ladder mode=lp24 cutoff=240 res=0.15 key=0.3 bass=0.6
env1 = attack=900 decay=3000 sustain=1 release=5000 velocity=0.3
env2 = attack=1500 decay=3000 sustain=0.9 release=400
lfo1 = shape=triangle rate=3.5 retrigger=off
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
voice = env2ToP1=0 drift=3
mod = src=env2 dst=p1.cutoff amount=0.22
mod = src=glfo1 dst=p1.cutoff amount=0.06
mod = src=lfo1 dst=pitch amount=0.002
mod = src=vel dst=p1.cutoff amount=0.1
mod = src=at dst=p1.cutoff amount=0.12
b.g1 = Wavetable table=digital pos=0.55 unison=5 detune=20 spread=1 level=0.3
b.p1 = SVF mode=lp cutoff=600 res=0.1 key=0.4
b.env1 = attack=1200 decay=3000 sustain=1 release=4500 velocity=0.3
b.env2 = attack=1800 decay=3000 sustain=0.9 release=400
b.mod = src=env2 dst=p1.cutoff amount=0.3
b.mod = src=wheel dst=g1.pos amount=0.35
b.voice = env2ToP1=0 drift=4
b.mix = fine=5 level=-6
f1 = Chorus rate=0.45 depth=0.5 mix=0.3
f2 = Delay sync=on division=1/4. mode=pingpong feedback=0.35 mix=0.1
f3 = Reverb size=0.7 damping=0.6 mix=0.2 predelay=30 lowcut=150
arp = off tempo=80
master = -12
macros = names=Glow,Digital,Close,Swell,Wobble,Width,Echo,Space
mod = src=macro1 dst=p1.cutoff amount=0.2
b.mod = src=macro1 dst=p1.cutoff amount=0.2
b.mod = src=macro2 dst=g1.level amount=0.35
mod = src=macro3 dst=env2.time amount=0.5
b.mod = src=macro3 dst=env2.time amount=0.5
mod = src=macro4 dst=env1.time amount=0.3
b.mod = src=macro4 dst=env1.time amount=0.3
mod = src=lfo1 dst=pitch amount=0.003 via=macro5
fx = src=macro6 dst=f1.mix amount=0.4
fx = src=macro7 dst=f2.mix amount=0.25
fx = src=macro8 dst=f3.mix amount=0.25

[Worn Sunset]
room = Study
kind = Pad
# Saws through a ladder and a worn tape stage whose wow wanders on Chaos; the filter envelope closes on release; the
# drive stage is pushed harder the brighter the filter stands.
g1 = VA shape=saw unison=5 detune=22 spread=1 level=0.7
g2 = VA shape=triangle oct=-1 level=0.3
p1 = Ladder mode=lp24 cutoff=320 res=0.2 drive=4 key=0.3 bass=0.6
p2 = Drive drive=8 curve=tube tone=0.6 mix=0.5
env1 = attack=900 decay=3000 sustain=1 release=3000 velocity=0.3
env2 = attack=1500 decay=3000 sustain=0.85 release=800
chaos = rate=0.35
voice = env2ToP1=0 drift=4
arp = off tempo=80
mod = src=env2 dst=p1.cutoff amount=0.3
mod = src=env2 dst=p2.drive amount=0.15
mod = src=vel dst=p1.cutoff amount=0.1
mod = src=at dst=p2.drive amount=0.25
mod = src=wheel dst=p1.res amount=0.35
i1 = LoFi wow=0.2 flutter=0.1 hiss=0.03 bandwidth=0.75 mix=1
i2 = Chorus rate=0.45 depth=0.4 mix=0.25
i3 = Reverb size=0.75 damping=0.5 mix=0.28 predelay=20 lowcut=150
mix = level=-8
master = 0
macros = names=Sun,Heat,Close,Swell,Wow,Width,Hiss,Space
mod = src=macro1 dst=p1.cutoff amount=0.2
mod = src=macro2 dst=p2.drive amount=0.3
mod = src=macro3 dst=env2.time amount=0.5
mod = src=macro4 dst=env1.time amount=0.3
fx = src=macro5 dst=i1.wow amount=0.4
fx = src=chaos dst=i1.wow amount=0.15
fx = src=macro6 dst=i2.mix amount=0.4
fx = src=macro7 dst=i1.hiss amount=0.15
fx = src=macro8 dst=i3.mix amount=0.25

[Prism Fall]
room = Study
kind = Pad
# A digital wavetable stack whose position climbs with the filter envelope and falls back on release, so the close is a
# change of timbre more than of brightness; a faint octave-up spectral shadow.
g1 = Wavetable table=digital pos=0.2 unison=5 detune=24 spread=1 level=0.7
g2 = Wavetable table=classic pos=0.6 oct=-1 unison=3 detune=12 spread=0.6 level=0.35
p1 = SVF mode=lp cutoff=420 res=0.1 key=0.4
env1 = attack=900 decay=3000 sustain=1 release=3000 velocity=0.3
env2 = attack=1500 decay=3000 sustain=0.9 release=700
glfo1 = shape=sine sync=off rate=0.13 retrigger=off
voice = env2ToP1=0 drift=3
arp = off tempo=80
mod = src=env2 dst=g1.pos amount=0.2
mod = src=env2 dst=p1.cutoff amount=0.3
mod = src=glfo1 dst=g1.pos amount=0.08
mod = src=vel dst=g1.pos amount=0.1
mod = src=at dst=g2.pos amount=0.3
mod = src=wheel dst=p1.res amount=0.35
i1 = Pitch pitch=12 mix=0.1 mode=spectral
i2 = Chorus rate=0.45 depth=0.5 mix=0.3
i3 = Reverb size=0.8 damping=0.4 mix=0.3 predelay=30 lowcut=150
mix = level=-8
master = 0
macros = names=Prism,Open,Close,Swell,Breathe,Shadow,Width,Space
mod = src=macro1 dst=g1.pos amount=0.3
mod = src=macro2 dst=p1.cutoff amount=0.2
mod = src=macro3 dst=env2.time amount=0.5
mod = src=macro4 dst=env1.time amount=0.3
mod = src=glfo1 dst=g1.pos amount=0.15 via=macro5
fx = src=macro6 dst=i1.mix amount=0.3
fx = src=macro7 dst=i2.mix amount=0.4
fx = src=macro8 dst=i3.mix amount=0.25

[Horn Dusk]
room = Study
kind = Pad
# Two layers: recorded horns sustaining, and a saw stack whose filter closes on release; the horns fade a little slower,
# so the close ends on the real instrument.
parts = stack
g1 = Sample sample=horn style=sustain loop=on level=0.8
p1 = SVF mode=lp cutoff=1400 res=0.05 key=0.3
env1 = attack=700 decay=3000 sustain=1 release=3500 velocity=0
voice = env2ToP1=0
mix = pan=-0.15 level=-3
mod = src=lfo1 dst=pitch amount=0.003 via=wheel
lfo1 = shape=sine rate=4.5 delay=400 fade=600 retrigger=on
b.g1 = VA shape=saw unison=5 detune=22 spread=1 level=0.6
b.p1 = Ladder mode=lp24 cutoff=380 res=0.15 key=0.3 bass=0.6
b.env1 = attack=1100 decay=3000 sustain=1 release=2600 velocity=0.3
b.env2 = attack=1500 decay=3000 sustain=0.85 release=700
b.glfo1 = shape=sine sync=off rate=0.13 retrigger=off
b.mod = src=env2 dst=p1.cutoff amount=0.4
b.mod = src=glfo1 dst=p1.cutoff amount=0.06
b.mod = src=vel dst=p1.cutoff amount=0.1
b.mod = src=at dst=p1.cutoff amount=0.15
b.voice = env2ToP1=0 drift=3
b.mix = pan=0.2 fine=5 level=-6
f1 = Chorus rate=0.4 depth=0.4 mix=0.25
f2 = Reverb size=0.8 damping=0.45 mix=0.3 predelay=30 lowcut=150
arp = off tempo=80
master = -10
macros = names=Synth,Open,Close,Swell,Horns,Breathe,Width,Space
b.mod = src=macro1 dst=g1.level amount=0.3
mod = src=macro1 dst=g1.level amount=-0.3
b.mod = src=macro2 dst=p1.cutoff amount=0.2
b.mod = src=macro3 dst=env2.time amount=0.5
mod = src=macro4 dst=env1.time amount=0.3
b.mod = src=macro4 dst=env1.time amount=0.3
mod = src=macro5 dst=p1.cutoff amount=0.15
b.mod = src=glfo1 dst=p1.cutoff amount=0.1 via=macro6
fx = src=macro7 dst=f1.mix amount=0.4
fx = src=macro8 dst=f2.mix amount=0.25
```

## The sound briefs

Twenty-five sounds of CoolSynth's own, grouped by kind. None copies another maker's preset, name or description.

Amounts follow the matrix's units: 1 on a slot value sweeps its whole range (0.1 on a cutoff is about an octave), 1 on pitch is 48 semitones (0.0021 is 10 cents), 0.25 on an envelope time doubles it, 0.25 on an LFO rate doubles it.
Each brief keeps under 24 matrix slots and 8 effect routes per layer.

### Pads and textures

Lantern Choir: a choir pad whose voices each speak their own vowel and drift between them.
- Blocks: layer A Wavetable (vocal, unison 3, spread 0.8), a little pink Noise, Formant (vowel 1, mix 0.6), SVF low-pass; layer B Grain (choir sample, 30 grains a second, spray 0.4, spread 1).
- Moves: LFO 1 per voice, free-running at 0.07 Hz, to vowel 0.5; note random to vowel 0.25, so each note starts on its own vowel; Chaos at 0.15 Hz to B's grain position 0.3; a global LFO at 0.03 Hz to A's cutoff 0.08.
- Macros: Vowel (vowel 0.5), Age (formant size −0.3), Breath (noise level 0.3), Choir (B's level 0.6), Wander (Chaos to position, via), Width (both spreads), Swell (both amplifier times 0.25), Space (plate mix and size).
- Playing: velocity opens the SVF 0.15 and shortens the attack; pressure brings B's choir forward 0.5 and speeds LFO 1 by 0.4; the wheel gates the Chaos routing.
- Why alive: every voice moves on its own clock, and the choir answers the hand rather than a timer.

Tide Engine: a slow analogue pad whose two layers breathe on two clocks that never line up.
- Blocks: A VA saw, unison 5, Ladder low-pass 900 Hz; B VA pulse 0.3 through SVF in LP>HP mode.
- Moves: A's global LFO synced to 8 bars on cutoff 0.12; B's global LFO free at 0.11 Hz on pulse width; B's step source, 7 steps of a half note with slides, on the SVF morph 0.4, so B's colour walks a seven-step contour against A's eight-bar sweep; a looping global envelope synced to 4 bars on the phaser's depth.
- Macros: Glow (both cutoffs), Thickness (A's detune), Drift (A's voice drift via note random to pitch), Tide (step routing depth), Grain (a P2 Drive), Swell, Width (chorus mix), Space.
- Playing: velocity scales the second envelope's push on A's cutoff (env 2 via velocity); pressure widens B's pulse 0.3 and deepens the phaser by an effect route; the wheel moves the chorus rate.
- Why alive: two clocks of different length make every chord land on a different moment of the cycle.

Rust Cathedral: noise that sings chords through a tuned comb, the comb stepping in minor thirds.
- Blocks: A brown Noise and a quiet VA saw an octave down into Comb (key track 1, feedback 0.9, damping 0.35), Folder, Ladder; B band Noise into a Comb a fifth up with negative polarity (hollow).
- Moves: A's step source (four values, 2 bars a step) on comb tune with the quantized curve, which on a non-pitch value rounds to sixteenths of the range: 3 semitones a step over the comb's ±24; Chaos at 0.2 Hz on B's comb feedback 0.08 and damping 0.1.
- Macros: Rust (folder drive), Walk (the step routing, via), Ring (both comb feedbacks), Air (B's level), Dark (Ladder cutoff −), Hollow (B comb mix), Size (Room size), Freeze (Grain effect mix and density).
- Playing: velocity opens the Ladder; pressure drives the folder 0.3 and the Room's mix by an effect route; the wheel gates the step routing.
- Why alive: the chord inside the noise changes on its own, and the hand decides how rusty it gets.

Tremolo Garden: plucked strings struck as a fast tremolo, with a sustained cloud of their own grains over them.
- Blocks: A String (decay 3, pick 0.7) and Grain set to Live an octave up; arpeggiator on chord pattern at 1/32, chance 0.85, ratchet chance 0.15, gate 0.3; B (own arp, off) Modal glass bars playing the held chord once.
- Moves: the arpeggiator's chance makes the tremolo stumble; LFO 1 at 0.2 Hz free on the grain position.
- Macros: Pick, Cloud (grain level), Bars (B's level), Damp, Scatter (spray), Body (pick position), Shimmer (plate shimmer), Space.
- Playing: velocity brightens the pick 0.3 and raises B; pressure swells the grain cloud 0.5; the wheel lengthens the grains.
- Why alive: the arpeggiator's chance and the live grains make a held chord shimmer unevenly, as a real tremolo does.
- Note: the arpeggiator's rate and chance cannot be modulated, so no macro can speed the tremolo.

Bending Bowls: singing bowls struck by a rolling mallet, their partials bending as they ring.
- Blocks: Modal (glass, decay 6, hardness 0.3) and Grain set to Live; latched random-walk arpeggiator at 1/8 with chance 0.5 over two octaves.
- Moves: Chaos at 0.1 Hz on material 0.15, between glass and tine, so the partials glide while the bar rings (the resonators stay stable while their frequencies move); the step source on pitch with the quantized curve (0, 7, 12 semitones) for melodic leaps.
- Macros: Alloy (material), Mallet (hardness), Leap (step routing), Ring (decay), Cloud (grain level), Echo (ping-pong delay mix), Freeze (Grain effect mix), Space.
- Playing: velocity hardens the mallet; pressure deepens the material wander (via); the wheel raises the Grain effect's pitch an octave.
- Why alive: nothing repeats, and the bowls' tuning itself moves.

### Keys and plucks

Tine Weather: electric-piano-like keys whose bark and tremolo answer the hand.
- Blocks: Modal (tine, decay 3, hardness 0.35) and FM2 (ratio 1, a short Index envelope) for the bark; P1 Drive (tube, 6 dB); Phaser and Room.
- Moves: the third envelope (decay 120 ms) on the FM2 Index 0.25, scaled by velocity (via); key to the Index −0.15 and to the bar's decay −0.3; note random to strike position 0.08; a synced global LFO at 1/8T on pan behind pressure.
- Macros: Bark (FM2 level), Mallet (hardness), Tines (material toward glass), Ring (decay), Drive, Tremolo (pan routing depth), Phase (phaser depth), Room.
- Playing: velocity adds bark and, through the level, more drive; pressure deepens the stereo tremolo; the wheel deepens the phaser.
- Why alive: the same note played twice is struck in a different place, and harder notes break up.

Hollow Bloom: a pluck that blooms into a hollow fifth when leaned on.
- Blocks: String (click, pick 0.8, decay 2.5) into Comb tuned +7 with negative polarity, mix 0; SVF; ping-pong delay on the dotted eighth; plate.
- Moves: pressure to comb mix 0.7 and feedback 0.25; the third envelope (attack 300 ms) to comb feedback 0.2 behind velocity.
- Macros: Interval (comb tune, 0.104 for +5 semitones more), Bloom (comb mix base), Hollow (feedback), Damp, Pick, Echo, Space, Length.
- Playing: velocity brightens the pick and lets the bloom arrive by itself on hard notes; pressure is the bloom; the wheel adds vibrato.
- Why alive: the pluck changes into another instrument under the finger.

Bent Bells: FM bells whose partials slide while they ring, each note a slightly different alloy.
- Blocks: A FM4, two pairs, ratio 2 at 3.5 and ratio 4 at 1.41, inharmonic; B Modal (metal) an octave up, quiet.
- Moves: A's third envelope (attack 2 s) on ratio 2 by 0.03, so the partials bend slowly; note random on ratio 4 by 0.02; key on level 2 −0.3; B's third envelope on material 0.25, metal moving toward glass.
- Macros: Alloy, Bend (more envelope on the ratio), Strike (level 2), Glass (B's level), Decay, Shimmer (Pitch effect an octave up), Width, Space.
- Playing: velocity raises level 2 by 0.3; pressure brings in the octave shimmer by an effect route; the wheel moves ratio 4.
- Why alive: a bell whose tuning moves is something only a model with stable moving resonators does.

Felt and Wire: a felt-damped upright whose hard notes ring through wire.
- Blocks: velocity layer mode, split 96, fade 20; A the Conservatory's old upright through a low SVF; B a String (click, pick 0.9) into a Comb an octave up.
- Moves: Chaos on the Lo-fi effect's wow 0.15, so the tape wanders by itself; velocity on A's cutoff 0.2.
- Macros: Felt (A's cutoff), Wire (B's level), Wobble (the Chaos route, via), Tape (hiss and bandwidth), Shadow (Pitch effect an octave down), Room, Release, Age (P1 Drive).
- Playing: velocity crosses from felt to wire; pressure raises the Room's mix; the wheel brings in the octave-down shadow.
- Why alive: two instruments behind one keyboard, chosen by touch.

Ember Clav: a funk clav with a pressure wah and a key-up thump.
- Blocks: VA pulse 0.25 and a quiet saw, Ladder band-pass with a snappy second envelope, a short Noise on G3.
- Moves: release velocity to the noise level 0.5, heard through the short release: a harder key-up gives a louder thump; pressure on the cutoff 0.3 as a wah; key on the second envelope's time −0.2.
- Macros: Snap (envelope 2 amount), Body (Ladder mode toward low-pass via cutoff), Thump (noise level), Wah (pressure routing depth), Phase (phaser), Drive (Drive effect), Room, Width.
- Playing: velocity on the filter envelope; pressure is the wah; the wheel the phaser's depth.
- Why alive: the bank never uses release velocity; a key-up noise is what makes a clav feel physical.

### Basses

Acid Fold: a 303 line whose wavefolder sings a different shape on every step.
- Blocks: TB-303 (cutoff 870 Hz, resonance 0.6, envelope mod 0.6), Folder, Drive effect, legato with slides.
- Moves: the step source at 1/16, retrigger off so it locks to the song, on folder drive and symmetry; accent from velocity of 100 or more, as the 303's own.
- Macros: Cutoff, Resonance, Env Mod, Decay, Fold (drive), Symmetry, Grit (Drive effect), Space (delay).
- Playing: velocity is the accent; pressure pushes the folder 0.3; the wheel moves symmetry.
- Why alive: a modulation lane per step, which a bare 303 lacks.

Thump Line: a kick that is also a bass note, with a growl above it.
- Blocks: A Kick (909 model, gate trigger, decay 900 ms, punch 18 semitones), mono; B VA saw into the Ladder with "G3 To Cutoff" from a sine an octave down for a growl; Pump on the master.
- Moves: velocity on B's filter FM 0.3; the second envelope on B's cutoff.
- Macros: Thump (A's level), Punch, Click, Growl (filter FM), Cutoff, Decay, Drive, Pump.
- Playing: velocity growls harder; pressure opens B; the wheel deepens the pump.
- Why alive: two kinds of low end on one key, the drum and the string.

Pressure Reese: two detuned saws whose phasing is made by a notch moving between the layers.
- Blocks: A VA saw unison 3 into the Ladder; B VA saw 7 cents sharp (layer fine tune) into an SVF notch.
- Moves: B's global LFO at 0.15 Hz on the notch; Chaos on B's detune.
- Macros: Phase (LFO routing), Width (unison spread), Drive, Cutoff, Notch (B's cutoff), Sub (a sine G3), Decay, Space.
- Playing: velocity on A's cutoff; pressure drives the Ladder and sharpens the notch's resonance; the wheel speeds LFO 1's movement on A's detune.
- Why alive: the beating moves on its own and leans harder under pressure.

Wooden Rubber: an FM bass with a wooden knock.
- Blocks: FM2 (ratio 1, Index from the third envelope over 120 ms) and Modal (wood, hardness 0.6, decay 0.4) at the same pitch; Compressor and Drive effects.
- Moves: key on the Index −0.2 so high notes stay clean; velocity on the Index envelope (via).
- Macros: Bounce (Index envelope depth), Knock (Modal level), Body (FM carrier), Length, Drive, Squash (compressor amount), Tone (SVF), Space.
- Playing: velocity is the bounce; pressure lifts the FM feedback; the wheel adds vibrato.
- Why alive: the wood under the FM gives each note a different start.

### Leads

Glass Throat: an FM lead that sings vowels under the finger.
- Blocks: FM2 (ratio 2) into Formant; glide in legato.
- Moves: pressure on vowel 0.5; LFO 1 with a 400 ms delay and 600 ms fade on pitch 0.006, its depth from the wheel (via).
- Macros: Vowel, Mouth (size), Index, Feedback, Resonance (formant), Echo, Space, Width.
- Playing: velocity on the Index; pressure is the vowel; the wheel is the vibrato.
- Why alive: a vibrato that arrives late and a mouth that opens under pressure.
- Note: glide time is a setting, not a destination, so no macro can move it.

Chip Choir Lead: a SID pulse lead with a choir an octave above that answers pressure.
- Blocks: A Chip (SID 6581, pulse, duty LFO), SVF with SID 6581 character; B Wavetable vocal an octave up.
- Moves: LFO 1 at 5 Hz on duty 0.2; pressure on B's level 0.6.
- Macros: Duty, Filter, Choir, Vibrato, Octave (B's pitch jump by a quantized routing), Crush (Crusher), Echo, Space.
- Playing: velocity on the SVF; pressure brings the choir; the wheel the vibrato.
- Why alive: an 8-bit lead with a human shadow.

Pressure Sync: a hard-sync lead that screams upward as it is pressed.
- Blocks: VA saw, VA saw with combine Sync; Drive processor; ping-pong delay.
- Moves: the second envelope on G2's pitch 0.25 (a 12-semitone sweep), scaled by velocity; pressure on G2's pitch 0.2.
- Macros: Sweep, Scream (Drive), Tone, Detune, Sub (a sine G3), Echo, Space, Width.
- Playing: velocity sets the sweep; pressure is the scream; the wheel the vibrato.
- Why alive: the sync sweep follows both the strike and the hand that holds the note.

Steam Whistle: a breathy pitched-noise lead.
- Blocks: Noise band (resonance 0.85, key-tracked) and a quiet VA sine; legato glide.
- Moves: Chaos on band resonance 0.1; a delayed LFO 1 on pitch.
- Macros: Breath (noise level), Whistle (resonance), Sine, Vibrato, Air (SVF), Echo, Space, Width.
- Playing: velocity on breath; pressure raises breath 0.4; the wheel the vibrato.
- Why alive: the noise's resonance never settles, so held notes keep shifting between whistle and air.

### Sequences

Two Clocks: a polymetric two-layer sequence.
- Blocks: A Modal wood with its own arpeggiator, Euclidean 5 of 8 at 1/16; B FM2 bell with its own arpeggiator, Euclidean 3 of 7 at 1/8T.
- Moves: A's step source of 7 steps on hardness; B's of 5 steps on the Index; Chaos on B's pan.
- Macros: Wood, Bell, Hardness lane (via), Index lane (via), Decay, Echo, Space, Width.
- Playing: velocity on hardness and Index; pressure raises the delay's feedback by an effect route; the wheel moves B's ratio.
- Why alive: two layers that each run their own pattern is something one-layer instruments cannot do.

808 Ghost Machine: a generative percussion loop from the 808 circuits.
- Blocks: A 808 Drums in Kit mode with its own arpeggiator (random over held drum keys, chance 0.6, Euclidean 7 of 16); B 808 Metal in Kit mode (5 of 12, swing); Stutter on the master with chance 0.3; Pump.
- Moves: A's step source on the mid tom's tuning, so the toms play a melody; Chaos on the open hat's decay.
- Macros: Tom Walk (step routing), Hat Length, Cowbell Pitch, Accent, Stutter (chance), Drive, Room, Pump.
- Playing: velocity is the circuits' accent; pressure raises the stutter's chance; the wheel holds the stutter.

Talking Chords: chords that speak in steps.
- Blocks: VA saw unison 5 into Formant; chord memory on minor 9 with a 20 ms strum; Pump.
- Moves: the step source at 1/8 with slides on vowel 0.5, the values set at vowel positions.
- Macros: Speech (step routing via), Vowel, Mouth, Resonance, Pump, Echo, Space, Width.
- Playing: velocity on the SVF; pressure on the formant size; the wheel speeds a vibrato.
- Why alive: the chord says something different on each step, locked to the song.

### Hybrids of recordings and synthesis

Cello Undertow: real cellos with a synthetic shadow rising under them.
- Blocks: A Sample (cellos, sustain); B Wavetable digital and Grain set to Live, the third envelope closing the Scan so the grains freeze.
- Moves: macro 1 lowers A's level 0.6 and raises B's two generators 0.6 and 0.5: a morph.
- Macros: Morph, Freeze, Scatter, Digital (position), Bow (A's vibrato via LFO), Swell, Width, Space.
- Playing: the recordings carry velocity; pressure raises B 0.4; the wheel the cellos' vibrato.

Brass Engine: real horns when played soft, synth brass when played hard.
- Blocks: velocity layer mode, split 90, fade 30; A Sample (horn); B VA saw into the Ladder with a fast second envelope.
- Macros: Blat (envelope 2 amount), Bright, Horns, Synth, Drive, Swell, Echo, Space.
- Playing: velocity chooses the instrument; pressure opens B's filter 0.15; the wheel brings a vibrato.
- Why alive: the player crosses from recorded to synthetic brass by touch alone.

Ghost Piano: a grand whose notes leave a cloud of themselves.
- Blocks: A Sample (Steinway); B the same Sample at level 0 feeding Grain set to Live an octave up, frozen by the third envelope; plate with shimmer.
- Moves: pressure on B's grain level by a routing; macro on the plate's shimmer.
- Macros: Ghost, Freeze, Octave (grain pitch), Scatter, Dark, Shimmer, Release, Space.
- Playing: velocity is the piano's own; pressure is the ghost; the wheel the shimmer.

Balafon Circuit: a wooden balafon morphing into a crushed modal bar.
- Blocks: A Sample (balafon); B Modal wood into Crusher.
- Macros: Morph, Bits, Rate, Hardness, Decay, Echo, Room, Width.
- Playing: velocity on B's hardness; pressure on B's crusher rate; the wheel on B's material.

## The 25 briefs as takes

Each brief became four takes: the first as the brief is written, the other three reaching the same feel another way.
Every take has eight macros with names, velocity on the timbre and something on the wheel.
The bank text of all hundred is `build/sound-study/briefs_takes.csbank`, with a copy kept in `docs/research/sound-study/briefs-takes-2026-12-04.csbank`; each take names its brief in a `# brief:` line.
Each was rendered three times, levelled to -20 LUFS: a phrase of two to four bars, the phrase with macro 1 swept, and the brief's main move (a second macro, the wheel, or the phrase soft against hard).
The renderer has no pressure input, so where a brief leans on pressure the third render sweeps the same routings from the expression pedal; the takes keep `at` as the source.
The listening pages are in `build/sound-study/listen/`: `briefs.html` holds them all by kind, and `briefs-1.html` to `briefs-5.html` hold five briefs each.

What the user's earlier picks taught went into these: character and movement in the first two bars, no plain takes, and no take whose idea is only an effect tail.

### Pads and textures

- Lantern Choir
  - Lantern Choir: vocal wavetable voices through a formant, each voice's own LFO moving its vowel.
  - Paper Lungs: a choir of grains of the choir sample, a stepped lane with slides walking it.
  - Throat Singers: detuned saws through two formants in series, the second vowel swinging.
  - Bit Choir: a vocal wavetable on a step lane under a chip voice table an octave up.
- Tide Engine
  - Tide Engine: two layers on two clocks, an eight-bar synced LFO and a free 0.11 Hz one.
  - Moon Wavetables: two wavetable layers, one swept on a four-bar clock, one wandering free.
  - Organ Tides: four sines whose drawbars ride two global LFOs of 7.7 and 11 seconds.
  - Three Currents: one layer, three clocks on detune, filter and width.
- Rust Cathedral
  - Rust Cathedral: brown noise and a low saw sung into pitch by a key-tracked comb that steps.
  - Iron Choir: chip noise through two combs a fifth apart, a sample-and-hold stepping them.
  - Foundry Drone: a ring-modulated square for a clangorous metal drone.
  - Wind Organ Ruin: grains of recorded air blown through a stepping comb.
- Bending Bowls
  - Bending Bowls: glass bars struck by a random-walk arpeggio, Chaos moving the material.
  - Tin Monastery: four-operator FM bells whose upper ratio bends per voice.
  - Rolling Tines: tine bars through a ringing comb, struck in ratchets.
  - Bowl and Voice: random-struck glass bowls over a held sine choir.

### Strings

- Tremolo Garden
  - Tremolo Garden: a plucked string as a 1/32 chord tremolo with a live grain cloud over it.
  - Mandola Haze: the recorded dan tranh in the same tremolo, with its own cloud.
  - Looping Plectrum: no arpeggiator; a looping envelope re-plucks every voice, faster up the keys.
  - Dulcimer Rain: hammered bars struck in random ratchets, with a bowed second layer.
- Cello Undertow
  - Cello Undertow: recorded cellos over a digital wavetable and a grain cloud that freezes; macro 1 morphs.
  - Choir Undertow: the cellos over a five-saw choir in an 'o' formant an octave down.
  - Comb Undertow: the cellos through a negative comb an octave down that grows while held.
  - Growl Undertow: the cellos over a folded saw an octave down that pressure makes growl.

### Keys

- Tine Weather
  - Tine Weather: a modal tine with an FM bark only hard notes open, a tube drive and a pressure tremolo.
  - Suitcase Circuit: four-operator FM as two pairs, a 1:14 tine, ladder, drive and auto-pan.
  - Reed Bark: a pulse and saw through a folder that velocity bites, with an amplitude tremolo.
  - Two-Touch Keys: the recorded FM piano soft, a breaking-up modal tine hard.
- Felt and Wire
  - Felt and Wire: the recorded upright behind a low filter, a bright string and octave comb above velocity 96.
  - Model Upright: one plucked string whose pick, damping and comb all follow touch.
  - Hammered Grand: four-operator FM whose hammer and wire operators rise with velocity.
  - Taped Grand: the recorded grand behind a felt filter velocity opens, on wandering tape.
- Ember Clav
  - Ember Clav: a pulse and saw through a band-pass ladder, a pressure wah and a key-up thump.
  - Chip Clav: the NES's narrowest pulse through a resonant band-pass.
  - Comb Clav: a plucked string with a short octave comb for the twang.
  - FM Clavinet: a 3:1 FM twang whose band-pass a sixteen-step lane wahs.
- Ghost Piano
  - Ghost Piano: the recorded grand with a frozen grain cloud of itself an octave up.
  - Octave Echo Piano: the grand into an octave-up pitch echo with feedback.
  - Sympathetic Ghost: the grand into an octave comb that rings like undamped strings.
  - Backward Ghost: the grand with itself reversed on a second layer.

### Plucks and bells

- Hollow Bloom
  - Hollow Bloom: a plucked string into a negative comb a fifth up that pressure and a slow envelope open.
  - Bloom Cloud: the pluck blooms into a grain cloud of itself and a fifth.
  - Folded Fifth: an FM pluck and a triangle a fifth up, folded hollow.
  - Hollow Vowel: a pluck opening into an 'o' to 'u' formant.
- Bent Bells
  - Bent Bells: two-pair FM bells whose ratio bends while they ring, a metal bar turning to glass above.
  - Melting Carillon: a metal bar sliding toward glass, with a pitch echo climbing a fifth.
  - Ring Bells: two ring-modulated sines 17.6 semitones apart, the upper one bending.
  - Struck Pipes: a click into two inharmonic combs, the upper one sliding.
- Balafon Circuit
  - Balafon Circuit: the recorded balafon morphing into a crushed modal wood bar.
  - Cartridge Balafon: the balafon doubled by an NES blip that hard notes bring forward.
  - Folded Wood: a modal wood bar into a folder and crusher, cracking under hard notes.
  - Bent Balafon: the balafon into a fifth comb and a crusher whose rate Chaos drags.

### Basses

- Acid Fold
  - Acid Fold: the 303 into a folder whose drive and symmetry a sixteen-step lane sets.
  - SID Squelch: a SID saw through the 6581 filter, the lane setting each step's envelope depth.
  - Looping Squelch: a saw and sub whose filter envelope loops every 140 ms.
  - FM Acid: two operators whose depth the lane sets per step, into a folder and a resonant ladder.
- Thump Line
  - Thump Line: a 909-style kick held as the note, with a filter-FM saw growl on a second layer.
  - Drop Growl: a sine diving an octave in 40 ms under a folded saw.
  - Comb Kick Bass: an 808 kick through a comb at the note's pitch, a drum that rings as a string.
  - FM Thump: a 25 ms FM burst and pitch drop over a held body.
- Pressure Reese
  - Pressure Reese: unison saws in a ladder against a sharp saw through a moving notch, Chaos on the detune.
  - Chaos Reese: two saws whose beating Chaos speeds and slows, under a slow phaser.
  - Table Reese: the digital wavetable in five voices, its position crawling.
  - Folded Reese: two pulses drifting apart through a folder whose symmetry moves.
- Wooden Rubber
  - Wooden Rubber: 1:1 FM bounced by a 120 ms envelope over a modal wood knock.
  - Rubber Ladder: a square and sub with a five-semitone dive into a snapping ladder.
  - Slap String: a plucked string damped short, with a pitch flick.
  - Chip Bounce: the NES triangle with a pulse blip and a wood knock.

### Leads

- Glass Throat
  - Glass Throat: 2:1 FM into a formant; pressure moves the vowel, a late vibrato on the wheel.
  - Table Singer: the vocal wavetable sliding at each note's start, pressure scanning on.
  - Two Mouths: a saw through two formants, one fixed, one moving.
  - Folded Voice: a folded triangle lighting a fixed 'o' formant harder under pressure.
- Chip Choir Lead
  - Chip Choir Lead: a SID pulse with a vocal wavetable an octave up that pressure brings.
  - Arcade Choir: the NES square with a five-saw formant choir behind it.
  - Game Boy Halo: the Game Boy wave channel with a grain halo of itself.
  - Bit Choir Lead: chip and vocal wavetables in one voice, pressure crossfading, all crushed.
- Pressure Sync
  - Pressure Sync: a hard-synced saw swept down twelve semitones by velocity, pushed up by pressure.
  - FM Scream: 1:1 FM with feedback, a zap at every note and a tear under pressure.
  - Folder Scream: a sine whose fold sweeps like a sync sweep.
  - Vowel Scream: a driven saw whose formant shouts from 'u' to 'a' at every strike.
- Steam Whistle
  - Steam Whistle: key-tracked band noise and a quiet sine, Chaos on the resonance.
  - Comb Whistle: white noise rung into pitch by a comb near the edge.
  - Ocarina Steam: the recorded ocarina under a band of breath that comes and goes.
  - Vowel Whistle: a sine and breath in an 'u' formant whose size Chaos moves.

### Brass and winds

- Brass Engine
  - Brass Engine: the recorded horn soft, a saw brass with a blat hard.
  - Trumpet to FM: the recorded trumpet soft, FM brass with a lip swell hard.
  - Vowel Brass: one saw layer whose formant goes from 'o' soft to 'a' hard.
  - Trombone Cartridge: the recorded trombone soft, a crushed chip brass table hard.

### Sequences and drums

- Two Clocks
  - Two Clocks: wood on 5 of 8 sixteenths and an FM bell on 3 of 7 triplets, each layer its own arpeggiator.
  - Gate Clocks: the held chord cut by a 7-step and a 5-step gate lane on two layers.
  - Triplet Tremor: an arpeggiated string in sixteenths against a pad chopped in triplets.
  - Mallet Clocks: the recorded marimba and kalimba on the two Euclidean clocks.
- 808 Ghost Machine
  - 808 Ghost Machine: the 808 circuits in Kit mode, two random Euclidean arpeggiators, a tom melody lane, a stutter.
  - Tuned Ghosts: the kit through combs whose tuning a step lane moves, so hits ring a melody.
  - Bent Machine: the kit through a folder and a crusher Chaos drags, with ratchets and rising rolls.
  - Octave Ghosts: the kit with an octave-down pitch echo trailing every hit.
- Talking Chords
  - Talking Chords: a strummed minor-ninth chord of saws into a formant walked by a lane with slides.
  - Table Talk: the vocal wavetable as the chord, its position walked by the lane.
  - Chopped Speech: one lane gating the chord and jumping its vowel at once.
  - SID Talk: a SID saw chord whose 6581 band-pass the lane walks.

What could not be made as briefed:
- Release velocity cannot be heard in a render, because the renderer lifts every key at velocity 0; Ember Clav keeps the key-up thump in its text and adds a key-down knock on a macro.
- The arpeggiator's rate and chance are not modulation destinations, so no macro speeds the tremolo in Tremolo Garden and Mandola Haze.
- Envelope times are read when a note starts, so Looping Plectrum's speed changes from the next note on.
- Glide time is a setting, not a destination, so no macro moves Glass Throat's glide.
- The brief had the wheel hold 808 Ghost Machine's stutter; a held stutter repeats whatever sixteenth it lands on, often a silent one, so the wheel raises the stutter's chance and roll instead.
- The 303's cutoff knob spans only 314 to 2394 Hz, so Acid Fold's Cutoff macro moves less than a filter macro on the other generators.

## Engine gaps

Ordered by what they would add to the sounds above and to the bank, each with what it would take.

Drawn shapes per voice.
- Gain: a contour per note at any rate, the Shaper's and the function generators' job; today only the step source is drawable, once per layer and tied to the tempo.
- Takes: an LFO shape that reads a 16-point table with slides per LFO (the step source's code), stored per layer, a bank syntax like the step's, and the panel.

The cycling envelope's missing options.
- Gain: tempo-locked plucks and bounces, accelerating repeats.
- Takes: re-reading the time scale at each loop restart (the times are now read at note start only), a sync option on voice envelopes as the global one has, and a retrigger from LFO 1 or 2.

Macros outside the matrix, and a layer morph.
- Gain: eight macros that each move several things without eating the 24 slots, one assignment for both layers, and an equal-power morph between layers as the Augmented series has.
- Takes: a per-sound table of up to four destinations per macro with amount and curve, applied with the matrix's offsets; Layer Balance as a destination (or a macro target), its curve equal-power; bank keys for balance, layer detune and layer spread, which the bank cannot set today.

More lanes, chance and scale.
- Gain: generative sequences of the kind the MiniFreak's lanes and dice make.
- Takes: two to four step sources per layer, per-step chance on each, a scale quantizer for the arpeggiator and for pitch routings, and later a note lane; arpeggiator rate and chance as destinations.

Effects that follow notes, and real dynamics.
- Gain: distortion that hits on the attack, reverb that opens on release, glue.
- Takes: two part-wide sources, the last note's velocity and a held-keys gate with its own attack and release; a compressor with threshold, ratio, attack, release and a sidechain from the other layer; a three-band compressor later.

Per-generator routing.
- Gain: one generator through the comb while another stays dry, as the MiniFreak's second oscillator processes the first.
- Takes: a per-generator choice of which processor it enters (P1, P2 or after P3), at the cost of a second processor chain per voice.

Factory wavetables.
- Gain: wavetable sounds of more colours; there are four tables today.
- Takes: content more than code: tables built from spectra as the four are.

A per-voice index source.
- Gain: the fixed per-voice differences of a vintage polysynth.
- Takes: a source whose value is set by the voice's number, a few lines in `Voice.cpp`.

MPE.
- Gain: pressure and slide per note; the sources exist, the input does not (architecture.md).

## Using recordings

What the two recordings taught.
- A recording gives the neighbourhood quickly: register, partial ratios, brightness and its movement, envelope times, width and tail; these took the takes from twice too bright to within a few percent where the source was right.
- It does not tell which control made a movement, so every take had to choose.

What can be measured, and how it guides a patch.
- Partials and their ratios over the first 200 ms: harmonic or not; ratios like 2.4 point to FM or ring modulation at a known ratio, fixed sets like 2.76 and 5.40 to a modal bar of a known material (`tools/audition/measure_struck.py` does this for struck notes).
- Each partial's decay: the amplifier's and the FM depth's envelope times, and key scaling when several notes are given.
- Brightness over time: a filter envelope's attack and decay, and the rate of any LFO on brightness; whether that rate equals the tempo, the bar or neither.
- Level over time: attack, decay, sustain and release, tremolo rate.
- Pitch of one partial over time: vibrato rate and depth, glide, drift; beating between peaks a few cents apart: detune and unison.
- Width over time and by band: mid and side, left-right correlation, and at what lag the channels correlate best (a stereo delay's time).
- Tail: the decay rate after the last note (RT60), its brightness, its width.
- The project's own tools already fit sounds to recordings band by band (`tools/audition/phrase_fit.py`, `transcribe_mono.py`, `lib/phrase.py`), as the Museum was built.

What cannot be learnt that way.
- Which source moved what: an LFO, a step lane, a macro turned by hand and an automated knob look alike.
- How the sound answers velocity, pressure, the wheel or other notes: a recording is one performance.
- What the macros do, and how far.
- Whether a movement is per voice or shared, except loosely from chords (per-voice LFOs drift apart).
- Effects order, and a release told apart from a filter moved while keys are held (the pad's close above).
- Anything a mix, a reverb or MP3 coding hides: masked partials, the top octave, true attack shape.

What helps most from the user.
- Dry single notes at three pitches and two velocities, a held note of ten seconds, a held chord, the tempo, and a word on what was moved during the take.

## Sources

Arturia's pages.
- MiniFreak sound design: https://www.arturia.com/products/hardware-synths/minifreak/sound-design
- MiniFreak 49 sound design: https://www.arturia.com/products/hardware-synths/minifreak-49/sound-design
- Augmented series sound design: https://www.arturia.com/products/software-instruments/augmented/sound-design
- MiniFreak overview: https://www.arturia.com/products/hardware-synths/minifreak/overview
- MiniFreak details: https://www.arturia.com/products/hardware-synths/minifreak/details
- Augmented series: https://www.arturia.com/products/software-instruments/augmented
- Augmented Strings: https://www.arturia.com/products/software-instruments/augmented/strings

The MiniFreak manual, read as pages on ManualsLib (the PDF was not downloaded).
- Matrix navigation, routings and destinations: https://www.manualslib.com/manual/2931542/Arturia-Minifreak.html?page=57 , ?page=58 , ?page=59 , ?page=60
- LFOs and the Shaper: ?page=62 , ?page=63 , ?page=64
- Cycling envelope: ?page=74 , ?page=75 ; overview of the envelopes: ?page=16
- Velocity and pressure: ?page=80 ; macros: ?page=85 , ?page=86 ; modulation lanes: ?page=99 ; oscillators: ?page=25 , ?page=27

Reviews, articles and summaries.
- Sound On Sound, Arturia MiniFreak review: https://www.soundonsound.com/reviews/arturia-minifreak
- Guitar Center Riffs, interview with Arturia's product manager on the MiniFreak: https://www.guitarcenter.com/riffs/interviews/keyboards--midi/arturia-mini-freak
- Attack Magazine, synthwave basslines with MiniFreak V: https://www.attackmagazine.com/technique/synth-secrets/making-com-truise-style-basslines-with-minifreak-v/
- MATRIXSYNTH, a video of twelve MiniFreak tricks (chapter list only): https://www.matrixsynth.com/2026/11/minifreak-sound-design-12-tricks-i-use.html
- MATRIXSYNTH, Arturia's MiniFreak 49 modulation video (chapter list only): https://www.matrixsynth.com/2026/10/minifreak-49-modulators-mod-matrix.html
- Elektronauts MiniFreak thread, page 22: https://www.elektronauts.com/t/arturia-minifreak/181556?page=22

Could not be read.
- Arturia's MiniFreak tutorials page (403), Perfect Circuit's review (403), MusicTech's review (certificate error), manuals.online (403), the manual's PDF copies (not downloaded: the brief allowed pages only), and the videos themselves.

In this repository.
- `docs/architecture.md`; `external/coolsynth-engine/src/synth/v3/` (`ModMatrix.h`, `Modulation.h`, `Envelope.h`, `Lfo.h`, `GlobalModulators.h`, `EffectRoutes.h`, `Inserts.h`, `Voice.cpp`, `Part.h`, the generator and processor headers); `src/presets/BankFile.cpp`; `src/parameters/v3/PartParameters.cpp`; `resources/presets/*.csbank`; `tools/RenderPreset.cpp`; `tools/audition/`.
- The study's scripts, measurements, pictures and takes: `build/sound-study/` (not committed: `build/` is the build folder).
