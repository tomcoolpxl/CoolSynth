# CoolSynth architecture

CoolSynth is a polyphonic software synthesizer for Windows, the Mac and Linux, a VST3 and CLAP plugin (and an Audio Unit on the Mac) and a standalone app, written in
C++20 with JUCE 9.0.5. This page describes how it is built: the engine, its threads, the interface, how sounds are
stored, and where each part lives in the source.

![CoolSynth V3 engine map: keys and MIDI feed two layers, each with a note layer, voices of three generator and three processor slots, modulation and six insert effects; both layers are mixed into six master effect slots, the master gain, a soft clipper and the stereo output.](architecture/engine-map.svg)

The map is drawn by [`tools/site/build_engine_map.py`](../tools/site/build_engine_map.py). A light version,
3200 pixels wide, is [engine-map.png](architecture/engine-map.png). When the engine changes, edit the facts in
that script, run `python tools/site/build_engine_map.py --png`, and commit `docs/architecture/`.

## Contents

- [The code and its libraries](#the-code-and-its-libraries)
- [The two layers and the master chain](#the-two-layers-and-the-master-chain)
- [Signal flow](#signal-flow)
- [Modulation](#modulation)
- [The note layer](#the-note-layer)
- [Effects](#effects)
- [Sounds, and how they are checked](#sounds-and-how-they-are-checked)
- [Threads](#threads)
- [The interface](#the-interface)
- [State and presets](#state-and-presets)
- [Source map](#source-map)
- [Tests and tools](#tests-and-tools)
- [Build and release](#build-and-release)

## The code and its libraries

![CoolSynth code map: the host, the plugin formats, the processor, the engine as its own library, the web editor, the page, the interface model, the MCP server, the test programs and the tools, each coloured by whose code it is.](architecture/code-map.svg)

The code map shows the program's parts by layer, whose code each is, what is built apart, and where the audio and message threads meet.

JUCE 9 (`external/JUCE`) gives the plugin formats and the standalone wrapper, the processor's base and its parameters, the audio devices, file and audio-file reading, threads, sockets and the web view.

The sound is our own code.
- From `juce::dsp` the engine takes only `FFT` (building band-limited wavetables, measuring the player's files, finding a file's pitch, the Pitch effect's phase vocoder) and `FilterDesign` (the 2x half-band filter's coefficients, computed once).
- Every oscillator, filter, envelope, modulator and effect is written here; no `juce::dsp` processor is used.

Other third-party code, with licences in [THIRD_PARTY_NOTICES.txt](../THIRD_PARTY_NOTICES.txt):
- clap-juce-extensions with CLAP and clap-helpers, for the CLAP (`external/clap-juce-extensions`).
- The VST3 SDK, inside JUCE.
- The system's web view: WebView2 on Windows (fetched by `src/screen/Screen.cmake`), WKWebView on the Mac, WebKitGTK on Linux.
- The fonts Inter, JetBrains Mono and Archivo, in the page's kit.
- fishhook, in the test programs on the Mac only.

The engine is its own repository and CMake project, `external/coolsynth-engine`.
- Its targets `coolsynth_engine` and `coolsynth_sync` (the beat sync) are interface libraries: their sources compile into each program that links them, with that program's JUCE.
- It uses JUCE's core, audio_basics, audio_formats and dsp modules, and no GUI module.

The `CoolSynth` target builds every format; the test programs and the tools compile the same shared sources (`COOLSYNTH_SHARED_SOURCES` in `CMakeLists.txt`) and link the engine.

## The two layers and the master chain

A sound is two layers, A and B. Each layer is a whole sound of its own: its own patch, note layer, voices,
modulation and six insert effect slots, I1 to I6. The 8 macros are the sound's, and so are the arpeggiator and
the chord; a switch per layer says whether the arp plays that layer (0.29.0). After the layers are mixed come six
master effect slots, F1 to F6, then the master gain. The master chain belongs to the combination; one-layer
presets keep their effects in layer A and leave the master slots empty.

The layer mode decides which layer the keys reach (`PartMode` in `src/synth/v3/Part.h`):

- **Layer** plays both layers on every key ("Stack" before 0.34.0; a bank file still writes `stack`).
- **Split** gives each layer its own key range.
- **Velocity** chooses by how hard a key is struck: from the split velocity up (64 by default) layer B plays,
  with a fade between the two over a range of velocities (16 by default).

Each layer also has a transpose, and with both layers playing, a velocity range. A layer with every slot Off
is empty and is left out. Everything that is not a note, such as the wheels and the pedal, reaches both layers.

The two layers share 16 voices. Each layer may use what its patch asks for (its polyphony, one voice for mono
and legato, its unison count), is sure of 8, and gets more when the other layer asks for fewer
(`SoundUnit::voiceLimits` in `src/synth/v3/SoundUnit.h`). A heavy patch gets fewer: its voices and effects must
fit half a block on the development machine, by each module's measured worst case, so the count depends on the
patch alone, the same live and bounced (`src/synth/v3/VoiceCost.h`, D222); the screen shows it. A released voice
whose one-shot recording has ended frees itself once it has been silent for 100 ms, instead of running out its
release (`Voice::canEndEarly`). The voices run near 96 kHz: at twice a host's rate up to 48 kHz, at its own from
88.2 kHz (`Part::oversampleFor`, D258). Quality High in Preferences (0.27.0, D626), the computer's like Multicore,
runs them at twice that, near 192 kHz, brought down by two half-band stages (`HalfBandDecimator4x`, the outer one
wider), and the Drive effect at 4x; Standard is the sound of every version before, bit for bit. The voice cap stays
priced at Standard, so a patch plays the same notes at both. Measured with the cost report (D626), percent of a 256-sample block at 48 kHz for sixteen voices: a saw through the Ladder 20.5 at Standard and 40.8 at High, FM4 22.1 and 44.4, empty voices 8.1 and 16.0; about twice. Live and short of time, the quietest
released voice fades out (D222).

In the code a layer is a `Part` (`src/synth/v3/Part.h`), and a whole sound, both layers with their inserts,
the master slots, the mix and the master gain, is a `SoundUnit` (`src/synth/v3/SoundUnit.h`). The two names
come from before the layers were called layers.

### Changing sound while notes ring

Since 0.10.4 (D517, in place of D158's earlier sounds ringing on) a real sound change ends the sound before: it
fades out over 10 ms, the raised cosine Stop uses, with its held and released notes, the notes on the pedal, its
arp and its effects' tails. The new sound starts in a fresh unit, told where the pedal, the bend and the wheels
are; a key held through the change is silent until pressed again. So a load never needs Panic. A load, a load
into one layer, Revert, the host's program and state, and an undo or redo step that brings back another sound in
a layer all count (`NewSoundScope` in `SynthAudioProcessor`). The engine (`EngineV3`, `src/synth/v3/EngineV3.h`)
keeps four sound units, the one being played and up to three fading out, so quick changes each fade on their own.
Since 0.23.0 a load that changes one layer alone, while the other layer sounds, fades only that layer in the same
unit over the same 10 ms and starts it afresh (`followSoundChange`, `SoundUnit::fadeLayer` and `endLayer`); the
other layer's notes ring on, and notes played meanwhile wait for the fade. A load that also moves the other layer,
the mix or the master effects ends the whole sound as before.
With a dropout near, the playing sound's quietest released voice fades out. The units are
summed, take the Master fader and the Master Boost above it (0 to +12 dB, D225), and pass through a 5 Hz DC
blocker (D426) and one soft clipper to the output.

Every random number, from the voices' drift to the effects' crackle, comes from a seed of its sound, layer,
voice and slot, and a reset or the host's transport starting takes them all back to it, with the sampled takes'
turn and the Chip noise's level (D436): a song plays and bounces the same each time, bit for bit (D222). Bouncing never lets a sound go for lack of time and waits for
the sampled instruments and the player's own sounds to load, up to a minute each, as the renderer does (0.9.4).

## Signal flow

Per voice:

1. **Three generator slots**, G1 to G3. Each holds any of 10 generator types (VA, Noise, FM2, FM4, Wavetable,
   String, Modal, Sample, Grain, Chip). A generator can sync,
   ring-modulate, frequency-modulate or amplitude-modulate the next one. Modal (`ModalGenerator.h`) sets a bar's
   partial levels at the strike, so moving its values never re-levels what rings (D430). Grain (`GrainGenerator.h`)
   starts a note's cloud full, with the grains a running cloud would be playing, rising over 5 ms (0.9.4). Chip (`ChipGenerator.h`, D231) plays the NES, Game Boy, SID, AY, YM and SCC
   with their frame tables (`docs/design/CHIP_GENERATOR.md`). Type numbers 11 to 15 were the Kick, the TB-303 and the
   808 kit's three sources, which left in 0.21.0 (D590, D593): the numbers stay taken, as silent Off types
   (`RetiredGenerator` in `OffModules.h`), and a saved sound with one loads on a stand-in (`src/plugin/RetiredSources.h`:
   a VA saw with the Diode, Accent and Slide; a VA sine with its pitch drop on EG int's Target; an empty slot). Their
   code is in the engine's history at the tag `machines-last`, and the apps CoolSynth 303 and CoolSynth 808 carry
   their own copies (`docs/engine-handover-2026-12.md`).
2. The generators are summed into **three processor slots in series**, P1 to P3. Each holds any of 8
   processor types (Ladder, Diode, SVF, Comb, Formant, Folder, Crusher, Drive). The Diode (`DiodeProcessor.h`,
   D588) is a diode ladder of four coupled stages after Zavalishin and Stinchcombe, solved without delay, its
   cutoff the resonant peak and its feedback held under oscillation; since 0.23.0 it takes its band-pass and
   12 dB high-pass outputs too (Mode, crossfaded over 5 ms). Generator 3 can modulate the ladder's
   cutoff at audio rate. The SVF also morphs from low-pass to high-pass as the Oberheim SEM does, and takes the
   C64 SID's 6581 and 8580 characters (`SvfProcessor.h`, D233). The Folder's Symmetry and the Drive's Tube curve
   leave DC, which a 10 Hz blocker takes out; at a fresh note the Tube's settles on the curve's even part from
   100 Hz down over 50 ms, and the Folder's starts from a weighted mean of its even part over 20 ms, so the note
   starts without a thump (D430, TODO 49). A low-pass that is passed by at the top of its
   knob (Drive Tone, LoFi Bandwidth) fades out and in over 2 ms there.
3. **The amplifier**, with pan.

A slot has a type and twelve generic values, named and ranged by its type's descriptor
(`src/synth/v3/Module.h`). Changing a slot's type under a held note crossfades in 5 ms; nothing else in the
patch moves. Every slot, effects included, has a switch (`pA.g1.on` and so on, WP10): off, it plays as Off through
that crossfade, so a source is silent and a filter or effect is passed by, its settings kept.
The type fading out keeps its own values, a combine input fades with it, a list or mode moved under a note
(unison, a filter's mode, a curve) takes the same crossfade, a combine mode fades over 5 ms, and an insert
changed twice in its fade, or out of its own silent gap, still fades.

Every voice is computed at twice the sample rate and brought down once per layer, so FM and hard sync fold
back less. FM2 and FM4 also hold the index, note by note, where the first sideband that would fold back into
the audible band stays under −80 dB. Modulation is computed in cells of at most 32 samples at the doubled
rate, which is 3,000 times a second at 48 kHz, and values ramp between updates: a pan, a processor's value and
the sound's own glide sample by sample across each cell, an insert's values across each 32-sample piece of its
route (`BlockRamp.h`), a value or Space the host moves over a fixed 20 ms carried across blocks, and an effect
taken to 0 fades out and comes back from there. A voice's cells start at its note, a glide or a steal and carry
on across the host's blocks, as Surge XT's internal block does: a block that cuts a cell plays both pieces with
the cell's values and its ramps run on, so a sound is the same at any block the host sends (TODO 50). The
part's global LFOs, chaos, step and macros lie on the same kind of 32-sample grid.

Per layer, after the voices: the six insert slots, then the mix. Each layer has a level, a balance and an
effects share. The level is the layer's one volume, Layer Volume (`pX.mix.level`), which the layer's fader moves
and the sound saves (0.34.0, D664; an older state's or sound's fader is added into it on load). The effects share: that share passes through the master slots F1 to F6, and the rest joins after them, before the
master gain. The mix's gains move over 20 ms, a layer left with no slot runs its inserts on until their tails are
quiet, and Stop, All Sound Off, a host's bypass and a sound cut to make room fade over 10 ms.

## Modulation

Per voice:

- **Three envelopes** with delay, attack, hold, decay, sustain and release, a curve per stage, times that
  shorten up the keyboard, loop and one-shot; each has Times, a factor on all its times at once, under the
  matrix's envelope-time routes (D382). A key that restarts a sounding voice brings a climb steeper than a 2 ms
  ramp back over a raised cosine, env2's and env3's never in under 2 ms (D432); a sustain moved during the decay
  is followed from the decay's end.
- **Two LFOs** with 8 shapes, sample-and-hold and a 16-step staircase among them, in hertz or 16 tempo
  divisions, with delay and fade-in. A key struck again on a sounding voice starts the delay and fade-in again,
  the LFO gliding there over 5 ms; one locked to the song glides the same way where a loop or locate jumps it (D433).
- **Per note**: velocity, release velocity, key position, a random value, a slow drift, and key pressure (the
  keyboard's or the key's own).

Per layer, shared by its voices:

- **Two global LFOs** with one phase for all voices, which can lock to the song position.
- **A global envelope** that opens with a phrase's first key or with every key, and can loop; it has Times too (D388).
- **A 16-step sequencer** with a slide and an accent per step, 1 to 16 steps, locked to the tempo.
- **Eight macros**, the sound's (D380: both layers are given the same 8, `macroCount` in `Part.h`; macros 5 to 8
  come after Chaos in `ModSource`, so every saved source number keeps its meaning), **chaos** (a slow random
  walk), the mod wheel, pitch bend and the expression pedal (CC 11). **An envelope follower** (0.27.0, source 30
  after Macro 8, `EnvelopeFollower` in `GlobalModulators.h`) follows this layer's or the other layer's voices,
  after the headroom and before the effects: each frame's peak on a grid of the sound unit's own, then a one-pole
  Attack and Release and a Gain. While a routing reads it, both layers render in frame-sized pieces, A then B, so a
  layer can follow the other without a block's delay and the host's block size never changes the sound; with none,
  a layer renders whole blocks as before. The pieces cost a saw through the Ladder in sixteen voices 22.9 % of a block against 20.5 % whole, so the voice cap counts 0.15 % more a voice while a follower is read (VoiceCost.h). The macros, Brightness, the wheel, pressure
  and the pedal move over 10 ms at any block size, in the voices and on the effects; bend is taken as it comes.

**The matrix** (`src/synth/v3/ModMatrix.h`) has 24 routings per layer. Each routing has a source, a
destination, an amount, a second source that scales it (via) and one of 6 curves; one curve snaps pitch to
semitones. Destinations are pitch, level and pan, every slot's values, each generator's pitch, level, pan and
combine amount, the LFO rates and the envelope times. Some connections are always made without a routing:
envelope 1 to the amplifier, envelope 2 to the cutoffs, velocity to both, the wheel to LFO 1's depth, bend to
pitch, and key tracking per slot.
Envelope 2's Target (`envTarget` in `Voice.h`, three stops since 0.31.0) sends it to the cutoff of every Ladder, SVF
and Diode slot, to every generator's pitch, or to both, with Env Amount as its amount; since 0.34.0 (D664) velocity's
cutoff connection opens every Ladder, SVF and Diode too (it moved slot 1's first setting, whatever its type, before). The wheel can open the layer's Layer LFO 1 too (in the part, for its voices and effect routes alike).

MPE, each note with its own bend, pressure and slide, is planned and not built.

Host modulation (0.30.0, D638): a CLAP host may add an offset to a setting without moving it (CLAP's parameter modulation).
`src/plugin/ClapHostModulation.h` takes the host's notes with their ids and its offsets straight from the CLAP wrapper.
An offset for the whole sound is added to the setting's 0..1 in a copy the processor reads instead of the setting, only while any is set, so with none the engine reads exactly what it read before.
An offset per note goes to the engine's table (`src/synth/v3/HostModulation.h`): each host note has a handle, the voices it starts carry it, and they add its offsets as one more Matrix row, gliding to them over 10 ms.
Only a voice's own Matrix destinations are per note: the slots' values, a source's level, pan, fine tune, mix amount and End, the envelopes' Times, the Voice LFOs' rates and Accent; every other continuous setting is for the whole sound, and switches, choices and whole numbers are not modulatable.
When no voice holds a note any more and its key is up, the host is told it ended (CLAP_EVENT_NOTE_END), and the plugin reports its voices through CLAP's voice-info.

The live tap (`src/synth/v3/LiveTap.h`, D375) is the one way modulation reaches the screen: once per block the playing sound's unit fills a record, per layer the newest sounding voice's sources, what each slot was given, its envelopes and LFOs, the inserts after the effect routes and the peak, and for the whole sound the master effects and its peak.
- Since D382 the engine publishes it after its sum and soft clip, adding the main output's peak (a sound fading out after a change included) and whether the clip worked; the effects' values are those they are processed with, after Space.
- Since WP10 it carries each block's waveform for the glass (`src/synth/v3/LiveTrace.h`): two cycles of the lowest note from a rising zero crossing, every voice of the slot summed, 128 points, taken 60 times a second; how far each envelope is through its stage, the global envelope's stage, and the Amp's level and pan in use. 6356 bytes, about 20 us of a 128-sample block with every slot filled.
- Since 0.10.2 (WP32) three blocks follow, the old fields unmoved: the meters (every stage's peak, voice stages as the loudest single voice, held by the engine until a window takes the record), the scope (two cycles of the newest voice or a bus, period-locked, since 0.10.4 starting at the latest rising crossing when it loses the lock, as under a fast vibrato; 192 min-max columns, its stage asked with `LiveTap::askScope`) and each layer's arp (step, cycle, Euclidean step, notes held). Each layer's envelope follower after them (0.27.0), then each layer's arp step lanes (0.33.0: the step playing, the note each step last played): 7232 bytes, about 7 us more a block; with no window showing none of it runs.
- It sits behind a sequence lock for one writer, so a window copies it without the audio ever waiting; `src/plugin/LiveState` owns it and counts the windows showing.
- The record is the newest block's, so since 0.9.7 `LiveState` also holds the main output's highest peaks and any clip from every block until the window takes them (atomics, from the processor after the engine renders), and the meter's red stays 1.5 s; with no record for 0.25 s the meters and the scope rest.
- Since 0.9.7 the cards' screens draw from the record too while a note sounds: a source's picture at its values in use, a filter's thin second curve. The Compressor's curve comes from the engine's own `Compressor::staticGainReductionDb` (0.10.4).
- With no window showing nothing is filled or published, and the sound is bit for bit the same either way.

## The note layer

Each layer has its own note layer, in this order (`Part.h`). Since 0.29.0 the sound has one chord and one
arpeggiator's settings, handed to both layers; since 0.31.0 one choice, `arpLayers` (A, B or A+B), says which
layers the arp plays (`ids::arpPlaysLayer`); the chord has its own switch, `chord.on`. Each layer still runs its own `Arpeggiator` on its own keys, seeded per layer, so with Random or
Chance the two layers draw apart (as with D380's sound arp before). The layers' own arps and chords (D194, Own arp)
are gone.

1. **Chord memory** (`src/synth/v3/ChordMemory.h`): while `chord.on` is on, one key plays a chord, one of 12 chord types or one of three
   custom chords (Custom 1 to 3) of up to 6 notes learned from the keys, strummed up or down if wanted. Learn
   writes into the custom slot the type is on, one Undo step; on a built-in type the processor turns Learn off.
   An empty custom slot plays the key alone.
2. **The arpeggiator** (`src/synth/Arpeggiator.h`): 19 patterns, 13 divisions (1 to 1/32, triplets, dotted),
   chance, swing and Hold. Under Hold every key press is a step of a line of up to 64, the same key again too;
   As Played plays the line as pressed, the other patterns each of its notes once (D373). On its own clock the
   first key after silence starts the clock at its own sample, and no step plays a key before it went down
   (D416); with a host playing the steps keep to its beat.
   - Euclid runs two loops on the clock's steps (`src/synth/EuclideanRhythm.h`): at step k the trigger loop says
     whether the current note plays, then the note loop whether the walk moves on to its next note. A note keeps
     its pitch through its gate; a step Chance drops still lets the note loop move. Offset (-8 to +8) shifts both
     loops, positive later. With Euclid off every step plays and moves.
   - The loops count from the first key on the arp's own clock, from the song's start while a host plays (before
     0.29.0, from each bar).
   - Swing delays every odd clock step, the first after a start on time (before 0.29.0, every other note played).
   - The step lanes (0.33.0, D658): clock step k is lane step k mod Steps (1 to 16). A step sounds where its mark is
     on and, with Euclid on, the trigger loop fires too; an off step is a rest, and the walk still moves as under
     Chance. Its velocity scales the key's, its length the gate. All on at 100 %, the default, plays as before.
     `Arpeggiator::LiveView` gives the step just played and the note each step last played to the live tap.
   - Ratchets, accents and New patterns left in 0.29.0; a saved sound that used them loads without them.
   - 0.35.0 adds eight orders after the first 11 (Down/Up, Up then Down, Down then Up, Thumb Up and Down, Pinky
     Up and Down, Diverge Up), so older sounds keep their index, and edited notes: per lane step a held note
     (counted from the bottom, wrapping round in the same octave) and an octave shift, carried to the audio thread
     in `ArpParametersV2` (`stepNote`, `stepOctave`) and saved in the sound's `ARP_NOTES` child, not as host
     parameters.
3. **The play mode**: poly, mono, legato, unison (2 to 8 voices on one note, spread in pitch and across the
   stereo field) or kit (one voice struck by every note and let go at once, note-offs ignored; strikes that land
   while the voice's note waits to start wait with it, D252; made for the 808 kit sources, it left the menu with
   them in 0.21.0 and a sound saved in it still plays so), with glide,
   key priority (last, low or high) and voice spread. Without glide a sounding voice still slides to a new pitch,
   over 2 ms (D432, D433). Accent and Slide are each layer's voice settings (D588): a note at or over the
   threshold velocity is louder, sends more of Env 2 and shortens its decay, with a charge in the part building
   over close accents; Slide glides into an overlapping note in a fixed time, Glide taking the rest.
4. **The voice allocator.** In poly mode a key that is still sounding takes its own voice again, so repeated
   notes never stack; otherwise the least recently used silent voice, then the quietest released voice, then
   the quietest voice held only by the pedal, then the oldest held voice.

The tempo is the host's when it reports one, otherwise the arpeggiator's own, so the arpeggiator, synced LFOs
and synced delays always agree. Since 0.23.0 the app's own tempo can follow a MIDI clock
(`src/midi/MidiClockFollower.h`: 24 pulses a beat, timed on the sample clock and smoothed), with Start and Stop
if chosen, and a saved sound can bring its own tempo (`soundOwnTempo`).

## Effects

There are 16 effect types, and any of them can sit in any insert slot or master slot, in any order
(`src/synth/v3/Inserts.h`): Drive, Lo-fi, Phaser, Flanger, Chorus, Delay, Plate reverb, Compressor, EQ, Pump
(tempo-synced ducking), Grain, Room, Pitch, Stutter, Vintage Chorus and Tremolo. An empty slot costs nothing.

Nine of them run the code of the older fixed master rack (`src/synth/GlobalFxRack.h`, with one rack per slot
that has only that stage switched on), so an effect sounds the same in an insert slot as in a master slot.
Seven have code of their own:

- **EQ** (`src/synth/v3/EqInsert.h`, 0.35.0): four bands in a row, each Low cut, Low shelf, Bell, Notch, High
  shelf or High cut with Freq, Gain and Width (Q), RBJ biquads with smoothed settings, and Output. The three-gain
  EQ before it (Low shelf 150 Hz, Tilt as two shelves at 1 kHz, High shelf 6 kHz) is converted on load into bands
  that play it the same (`src/presets/EqConversion.h`), routes on its gains included.

- **Grain** (`src/synth/v3/GrainInsert.h`) replays the last 4 seconds as a cloud of up to 32 grains, and can
  freeze.
- **Room** (`src/synth/v3/RoomInsert.h`): 24 early reflections of a box-shaped room into a 16-line feedback
  delay network. A change of Size crossfades in a room built at the new Size over 20 ms.
- **Pitch** (`src/synth/v3/PitchInsert.h`, decision D205) shifts up to two octaves either way, by delay-line
  heads with correlation-matched splices or by a peak-shifting phase vocoder (on `juce::dsp::FFT`), and has a delay whose feedback
  returns into the shifter, so each repeat climbs or falls another step.
- **Stutter** (`src/synth/v3/StutterInsert.h`, decision D220) catches a slice on the beat, by chance or while
  Hold is on, and repeats it, each repeat optionally shorter, lower, quieter or backwards, as Ableton's Beat
  Repeat does.
- **Vintage Chorus** (`src/synth/v3/VintageChorusInsert.h`, D609 to D612): two delay lines swung apart by one
  triangle, as the Juno's BBD chorus, with Hermite reads, Width and a Low Cut that leaves the bass dry.
- Tremolo (`src/synth/v3/TremoloInsert.h`, 0.33.0): a gain LFO from sine to square (a cosine bent by tanh, so
  the square's edges stay smooth), free or on the host's beat, the right side up to 180° behind the left, with a
  0.5 ms glide on the gain so no change clicks.

When a slot's effect is switched, the old one fades out and the new one fades in along a raised cosine, with
no corner where a fade begins or ends.

## Sounds, and how they are checked

There are 219 factory presets in 15 rooms, as the sound browser lists them: Atelier, Workshop, Bedroom, Arcade, Outrun,
Observatory, Greenhouse, Basement, Studio 1982, Main Stage, Engine Room, Clock Tower, Conservatory, Museum and
Night Bus. The player's own sounds appear as one more room, My Sounds, first in the browser.
The host's program list keeps the bank's order, the Workshop first, so 0.9.0's program numbers never move
(`factoryShownOrder` in `FactoryPresets.h` is the browser's order).

- **The Conservatory** holds 40 recorded acoustic instruments in seven families, from free (CC0) sample
  libraries: 2,213 lossless recordings, every recorded pitch, dynamic layer and take, at full length, in stereo.
  They play through the Sample generator, so a piano or a cello section sits in a slot like any oscillator.
  A key struck again while it sounds plays at its own velocity, its layer and its level (D430).
  A looped recording crosses its loop's seam with gains set by how alike the two ends are, measured once at
  load, so the level holds through the seam (0.24.0).
  The recordings are not in this repository; they are downloaded separately into
  `C:\ProgramData\CoolSynth\Library`.
- **The Museum** holds classic synth sounds rebuilt from the instruments' own patch data (DX7 voice data,
  Prophet-5 factory programs, a 1974 Minimoog sound chart, the TX81Z preset table), or from a record when no
  data exists. A sound is admitted only after a side-by-side listening test against a recording of the real
  instrument. Since 0.24.0 it also holds ARP and Oberheim sounds and an Alpha Juno hoover built in the manner
  of those instruments from published descriptions, without that test.

Every module has unit tests. Sounds are measured against recordings (harmonic levels, band levels, envelopes,
pitch) before they are judged by ear. Every factory preset is levelled to one loudness offline, and a click
detector renders every preset and looks for clicks.

## Threads

The audio thread never waits for another thread, never takes a lock and never allocates memory while it
renders. Work it cannot do in time, such as reading a file, is asked for and picked up in a later block.

- **The audio thread** (the host's, or the standalone app's audio device) runs `SynthAudioProcessor::processBlock`
  and the whole engine.
- **The audio helpers** (`src/synth/v3/AudioWorkers.h`, D164). When more than one sound unit is sounding, for
  example just after a preset change, the units render on helper threads inside the same block. There is one
  pool for the whole program, with at most the physical cores less two. The helpers register with Windows as
  "Pro Audio" threads (on Linux they are real-time threads at priority 20 where allowed, D408) and sleep until a
  block wakes them. The output is the same, bit for bit, with or without them.
- **The message thread** runs the editor, the interface model, the MiniLab driver, saving and loading sounds.
- **The sample loader** (`SampleLibrary`, `src/synth/v3/SampleLibrary.h`): the audio thread asks for an
  instrument's recordings and gets them if they are in memory and nothing otherwise; the asking alone makes
  this low-priority background thread read them in, with a pool of decoders on all cores but two.
- **The user library loader** (`UserLibrary`, `src/synth/v3/UserLibrary.h`) reads the player's own wavetables
  and samples in the same way, from My Samples (`Documents/CoolSynth/My Samples`) and then the library's older User
  folder. A file that arrives or leaves under a note
  fades in or out over 5 ms, read meanwhile from memory that stays for seconds after (D430). A slot plays its
  file at the file's levelling gain (`userGainDb`, D235, D425), the file itself unchanged.
  - Tune Auto plays a file from the note found in it (`userRootNote`): `PitchFinder.h`, a YIN pitch finder run once
    when the file is measured; `FileNoteNames.h` reads a note in a file's name (C4 is middle C) when there is no
    clear pitch. `FolderPlay.h` plays a folder by the slot's Files: Kit, Keymap, Round Robin or Random.
  - `src/plugin/OwnFiles.h` copies a drop or Add files' choice into My Samples, a name in use saved as "Name (2)".
- The file leveller (`Leveller`, `src/plugin/UserFileLevel.h`): a file a Sample or Grain slot takes is
  measured on a background thread (BS.1770, its loudest 400 ms to -11.5 LUFS, the library's median loud note, D445) and the gain set on the message
  thread, unless the slot has moved on meanwhile (WP10 chunk 11).
- **The flight recorder** (`src/diagnostics/FlightRecorder.h`): every thread, the audio thread included, writes
  events into a lock-free ring buffer, and a background thread writes them to
  `%LOCALAPPDATA%\CoolSynth\logs` (one file per session, the last 20 kept).
- **Notes from outside the audio thread**, such as the on-screen keyboard and the MiniLab's keys, go through a
  lock-free queue and play one block later at their exact time (D159).

## The interface

The interface's logic is `InterfaceModel` (`src/interface/InterfaceModel.h`), independent of drawing: the
navigation, Home as the sound browser and live page, the type lists, the knobs, the faders with pickup, and
what the MiniLab's own screen and pads show. Since 0.9.8 it says when a knob does nothing, with the reason
and the step that wakes it (`idleOf`, the rules in `src/interface/IdleRules.cpp`, each held by a render in
`tests/IdleKnobsTests.cpp`), and keeps the setting a MIDI learn waits for. It runs on the message thread.
Three things drive the same model and read it back:

- The screen is a web page in a web view since 0.36.0 (D684, D685; [design/screen.md](design/screen.md)).
  The C++ panel that came before it (`PanelEditor`, `src/plugin/panel/`, `src/ui/`) is deleted.
  - The editor of the app and of every plugin format is `src/screen/WebEditor.cpp`, holding the view in
    `ScreenView.cpp`: JUCE's WebBrowserComponent (WebView2 on Windows, WKWebView on the Mac, WebKitGTK 4.1 on
    Linux), the keys the page leaves (to the computer keys in the app, to the host's window in a plugin,
    `HostKeys.cpp`) and the fit of the page to the window.
  - The pages are built into the program: `src/screen/Screen.cmake` zips `src/screen/page-play/` (the Play,
    Synth and Matrix views, the sound browser, Preferences, About, the controller setup), `src/screen/shared/`
    (`link.js`, `screen.js`, the made-up synth `link-fake.js`, the kit's copies) and the looks' three pictures, and
    the resource provider serves the zip. `COOLSYNTH_WEB_PAGES=<checkout>` serves them from disk instead and reloads
    on a save; `COOLSYNTH_WEB_LOG=1` writes the editor's log.
  - The link, `src/screen/LinkBridge.cpp`, is the one channel between the synth and the page: topics the page
    watches (the chain, meters and scope, the cards, the routes, the keys, Preferences and more), actions it sends
    (a setting's drag as one gesture, a slot's menu, a route, a sound's load and save), and a setting's right-click
    menu as JUCE's PopupMenu over the web view. A kit element with `setting="<id>"` is bound by that attribute alone.
  - What the page shows and says comes from `src/interface/`, one home for each rule: a card's
    settings and words (`CardSettings`, `Cards`), the chain (`Chain`), the modulators (`Modulators`), the pictures
    (`Pictures`), the meters (`Levels`), the Matrix's lines and menus (`RouteLines`), the setting and slot menus
    (`SettingMenu`, `SlotMenu`, `MenuSpec`), the keys (`KeysRules`, `ComputerKeys`), the arp's walk (`ArpPattern`),
    the view's steps and kept state (`ViewSteps`, `ViewState`), Preferences, the layer menu, the Samples tab and Add
    files (`Preferences`, `LayerMenu`, `SampleTab`, `AddFiles`). The sound browser's stars live in `ratings.json`
    beside My Sounds (`src/presets/Ratings.h`).
  - The test group Link (`tests/LinkBridgeTests.cpp`) drives the bridge with no web view.
- **The MiniLab driver**, `MiniLab3Driver` (`src/interface/MiniLab3Driver.h`), in the app and in the plugin
  (D211). It opens the MiniLab's DAW port, turns its knobs, pads and faders into interface actions, and keeps
  its screen and pad colours in step with the model. In the app it also passes the keys, bend, wheel and
  pressure to the sound; in a plugin the host brings them. One CoolSynth drives it at a time: the one whose
  window opened last. A plugin shares the port with the host through Windows MIDI Services, and drops the
  host's copy of a MiniLab message only when the driver heard the same bytes within 100 ms, so a second
  controller's messages pass.
- **Any other controller**, through `ControllerInput` (`src/interface/ControllerInput.h`): the computer's
  controller setup (`src/midi/ControllerSetup.h`, kept in `%APPDATA%\CoolSynth\controller.json`) ties a
  controller's knobs, faders, pads and buttons to the interface's places (the main knob, knobs 1-8, faders, pads,
  Shift) or to one sound setting. Known controllers have ready setups (`src/midi/ControllerMap.cpp`); a guided
  setup and a right click's Learn make the rest; since 0.35.0 a learned control has a range (low and high ends on the setting), listed on the setup card. Linked messages reach the interface model through a lock-free queue and
  never the sound.
- **In a DAW** (D216, [design/CONTROLLERS.md](design/CONTROLLERS.md)) the host's own mapping comes first: the
  first parameters are the eight knobs of the Pinned strip, then Glide, Brightness, Space and the master volume, and the CLAP
  publishes remote control pages that follow the open card (`src/plugin/RemoteControlPages.h`). The eight knobs'
  host names follow what each one moves, as "1 Cutoff" (`MacroParameter`, D248; pins and defaults since 0.10.3); since 0.10.4 a pinned or default lane's default is its setting's, so a host's reset puts the setting at its own default, and the host is told when the target changes. Every other setting's host name puts its place first in the panel's words,
  "A Filter 2 Cutoff", "A Voice LFO 1 Rate", the slot by its place and number and the setting by the slot's type (0.30.0, D638); the list is held in `tests/data/host-parameters-0.9.5.txt`. IDs and order
  stayed 0.9.5's until 0.29.0, which deleted the arp settings that lost their use and put Div's and Chord's choices in the
  panel's order (D635); an older project's automation on CoolSynth may then point at another setting. 0.34.0 (D664)
  took out Layer A Volume and Layer B Volume (the faders move each layer's Layer Volume) and renamed the envelopes
  and the layer's settings (Amp Env, Filter Env, Env Amount, Layer Volume, Layer Pan, Layer Transpose, FX Mix, Arp Rotate).

The deleted panel as a player saw it is described in [interface-v3.md](interface-v3.md), kept as history, and the MiniLab 3
protocol, as tested on the device, in [minilab3-screen.md](minilab3-screen.md).

## State and presets

- **Parameters** are a JUCE `AudioProcessorValueTreeState`, laid out in `src/parameters`
  (`ParameterLayout`, and in `src/parameters/v3` the per-layer and per-slot parameters).
- **The processor state**, which a host saves in its project, is XML with the root `COOLSYNTH_PROCESSOR_STATE`,
  at format version 33 (0.34.0). It holds the parameters, the sound's name, kind and file, each layer's sound, the macros' 8
  names, the pins (`pin1` to `pin8`, 0.10.3) and the player's files a slot uses with their levelling gains. The controller setup is not in it: it is the
  computer's (D211).
- **A patch file** (`.cspatch`, `src/presets/PatchState.h`) holds one sound, at format version 32 (0.34.0), with its 8
  macro names, its pins, its kind and its layers' volumes (the layer faders' since 0.34.0). The player's own sounds are patch files in `Documents\CoolSynth\My Sounds` (`src/presets/MySounds.h`).
- **The factory presets** are text bank files, `resources/presets/*.csbank`, one per room, read by
  `src/presets/BankFile` and compiled into the binary. 0.9.0's 209 sounds keep their places in the list, which are the
  host's program numbers (`src/presets/ProgramOrder090.inc`, K17); a sound added later goes after them. A sound that
  left keeps its place as a stand-in that loads nothing and is in no list (`retired`: Basic Kit and 808 Kit, D590).
- **Older formats from 0.9.0's on** (state 21, patch 20) load in a later version, a setting they do not name at its
  default (K1); a state of this version names every setting. Since 0.29.0 (D635) settings that lost their use are
  deleted, not kept; an older state's plain arp and chord settings are carried over on load (Rate to Div, Rotation to
  Offset, Rhythm to Euclid with the note loop equal to the trigger loop, Latch to Hold, Learned to Custom 1), and what
  was removed on purpose is not read. Older ones and newer ones are refused, with no migration
  (D375, since WP07): a refused project's state is kept as it came and handed back to the host's next save until the
  player loads or edits, and the hint line says so.

## Source map

The engine is its own repository, `coolsynth-engine`, in the submodule `external/coolsynth-engine` (D265); the paths under it below are inside it.

In the app:
- `src/plugin`: `SynthAudioProcessor` (the JUCE processor: state, MIDI in, the audio callback), the live state, the undo history, the player's files, the CLAP's remote pages and host modulation.
- `src/screen`: the editor, the web view (`WebEditor`, `ScreenView`), the link to the page (`LinkBridge`), the keys to a host (`HostKeys`), file drops (`NativeDrop`), the MCP server's window picture (`WindowPicture`), the pages (`page-play/`, `shared/`), the test host (`host/`).
- `src/interface`: `InterfaceModel`, the interface's logic; the MiniLab driver; `ControllerInput`, any controller; `ModRoutings`, `ViewState`, `Binding`; the rules the page shows: cards, the chain, modulators, pictures, meters, the Matrix's lines, menus, keys, Preferences.
- `src/parameters`: the parameter layout and IDs; `v3/` holds the per-layer and per-slot parameters.
- `src/presets`: bank files, the factory presets, patch files, My Sounds, ratings.
- `src/midi`: the controller map, ready setups and the computer's setup; the MiniLab 3 protocol; the MIDI clock follower; the filter that plays a note arriving by two routes once, and which of the app's MIDI inputs open on their own.
- `src/standalone`: the standalone app, its settings and its audio device choice.
- `src/mcp`: the MCP server and its tools.
- `src/diagnostics`: quiet failures and run shards for the test programs and the tools.
- `resources`: the preset banks, the MiniLab scripts for Ableton, Bitwig and FL Studio (`daw-scripts`), the app's icon, the Museum's candidate sounds.
- `tests`: the app's test program; `tools`: the command-line tools and the Python scripts.

In the engine:
- `src/synth/v3`: `EngineV3`, `SoundUnit`, `Part` (a layer), `Voice`, every generator and processor, the modulators and matrix, the insert effects, the sample and user libraries, `AudioWorkers`.
- `src/synth`: the arpeggiator, Euclidean rhythms, the effects of the master rack, the 2x half-band filter.
- `src/sync`: the beat sync, its own target `coolsynth_sync`.
- `src/diagnostics`: the flight recorder and the audio thread's allocation alarm.
- `resources`: the instrument catalogue; `tests`: the engine's test program; `tools`: the beat sync's console peer.

## Tests and tools

**The app's MCP server** (`src/mcp`, D225). Switched on in the app's Prefs, the app answers the Model Context
Protocol on `http://127.0.0.1:47613/mcp` (Streamable HTTP, written with JUCE's sockets and JSON): Claude Code reads
and sets the sound by the values the screen shows, loads presets and files, plays notes and measures the output,
pictures the window or one part of it enlarged and reads the flight log, which now also logs every knob change
and file choice. It reads the page as text and clicks, hovers and drags its parts by name (D227): `src/screen/shared/screen.js` lists
every part shown by its `part=` (else `setting=`) with its words, value and box, and sends the mouse's own events
there; C++ runs it through the web view and waits for the answer. `screenshot` pictures the window with the web view
in it, on Windows only (`WindowPicture`). Its tools run on the message thread. The page's accessibility is the
browser's own.

**Tests.** The tests are two programs, run by `ctest`: the engine's `CoolSynthEngineTests`, built from the engine's
`tests/` with nothing but the engine, and the app's `CoolSynthMidiLearnTests` (the name is older than what it tests),
built from `tests/*.cpp`. `CoolSynthScreenHost` (Windows, by target) hosts the built VST3 twice and drives its web editors.
What follows is the app's program. Set `COOLSYNTH_TEST_ONLY` to part of a test's name to run only those
tests. Since 0.22.0 the program runs its groups in a child copy of itself: a group that crashes it is reported as
`CRASHED` and counted as a failure, and the run goes on from the next group; a group that checks before its first
`beginTest` is a failure too. The test program replaces the global memory allocator and counts every allocation made inside an
audio block, and watches the C heap, locks, waits, sleeps and file calls there too; the audio scenario tests
expect none (the engine's `tests/AudioThreadAlarm.cpp`, D161, D222). The determinism test renders every preset fresh and
after a reset and expects the same bits (`tests/DeterminismTests.cpp`). The click detector (`tests/ClickDetectorTests.cpp`) renders every
factory preset; `COOLSYNTH_CLICK_ONLY` narrows it to presets whose names contain a given text. Its bank-wide
guard runs the click sweep's detector over the bank against each sound's own flags, a host's knob at blocks of 1
to 512 and a tempo change, with the transport running. The test
program also hosts the built VST3 as a DAW does (`tests/HostedPluginTests.cpp`, D228): it plays, saves and
reopens its state, bounces twice and opens its editor; the hosted plugin, told by `COOLSYNTH_TEST_HOST`, leaves
the MiniLab and the flight log alone. Every parameter's typed text must read back as shown, and random settings
must come back after a reload (`tests/ParameterRoundTripTests.cpp`); a typed value is read by the parameter's own
display (`src/parameters/TextToValue.h`). Outside the tests, pluginval (VST3) and clap-validator (CLAP) check
the plugins, from `tools/validators` (downloaded, not committed).

**Command-line tools** (C++, built by target, not by the `build-debug` preset):

- `CoolSynthRender` (`tools/RenderPreset.cpp`) renders a preset playing given notes to a WAV file, through the
  real plugin signal path.
- `CoolSynthPresetNormalizer` (`tools/NormalizePresets.cpp`) gives every factory preset one loudness
  (BS.1770), and with `--apply` writes the result into the bank files.
- `CoolSynthPackLibrary` (`tools/PackLibrary.cpp`) packs the instrument recordings losslessly, one file per
  style, and checks every recording after packing.

Rebuild `CoolSynthRender` and `CoolSynthPresetNormalizer` after any change to a bank file or the engine.

**Scripts** (Python):

- `tools/audition` builds the listening pages and does the measuring and fitting behind the Museum and the
  Conservatory.
- `tools/listening-pass` is a local page that sets each sound up in the running app, through its MCP server, and
  plays it for the ear.
- `tools/release/package_library.py` packs the instrument library into one zip per family for download.
- `tools/site/build_engine_map.py` draws the engine map at the top of this page.

## Build and release

CMake with presets (`CMakePresets.json`) and Visual Studio 2022; JUCE is a submodule in `external/JUCE`. The
`CoolSynth` target builds the VST3, the CLAP (through clap-juce-extensions, `external/clap-juce-extensions`),
the Audio Unit on the Mac and the standalone app. The engine comes from the submodule `external/coolsynth-engine` as `coolsynth_engine`,
which hands its sources to each program, and brings the shared build settings (`cmake/CoolSynthFlags.cmake`) and
its own test program, `CoolSynthEngineTests`.

- **Debug** is compiled with optimisation (`/O2`), so the Debug plugin and app play in real time, and uses the
  debug runtime DLLs, which only a machine with Visual Studio has.
- **Release** links the C++ runtime statically (`/MT`), so the app and the VST3 need only Windows' own DLLs,
  and writes symbols to a `.pdb` beside each binary (`/Zi`, `/DEBUG /OPT:REF /OPT:ICF`). The shipped
  binaries are the same as without symbols.

On macOS (D234, D272): Apple silicon only (`arm64`), macOS 13 or newer, the `macos` preset (Ninja Multi-Config in
`build`, so the same `--config Debug` and `ctest -C Debug` commands work), Debug at `-O2 -g`. The engine renders on
the plain paths there for now (no SSE, the helper threads start only on Windows). The settings, the controller setup
and `library.path` live in `~/Library/Application Support/CoolSynth`, the logs in `~/Library/Logs/CoolSynth`, the
library in `~/Music/CoolSynth/Library`. `installer/macos/package.py` signs the bundles ad hoc, zips them and builds the
unsigned installer, one package per choice, installed for the current user only.

On Linux (D408, `docs/design/LINUX.md`): x86_64, the `linux` preset (Clang, Ninja Multi-Config in `build`); GCC builds
too. VST3, CLAP and the app, released since 0.13.1 (D564). The settings and `library.path` live in
`~/.config/CoolSynth`, the logs in `~/.local/state/CoolSynth/logs`, the library in `~/.local/share/CoolSynth/Library`.
`installer/linux/coolsynth-instruments` downloads the recorded instruments into it (D565): every package installs the
command, which the user runs; `package.sh` writes the families of `installer/Instruments.iss` into it, the list the
Windows and Mac installers use.

GitHub Actions: `release.yml` builds, packages and publishes a release when a version tag (`v*.*.*`) is pushed, with no
tests (D457; Windows only while D376 holds); `sound-runs.yml` ("Sound runs", by hand) runs the full sound runs before
a release that changes sound: one Release build handed as an artefact to 15 runners side by side (the engine's suite,
the levelling tool, the click run with the bank-wide guard, determinism, the app's suite and its timing groups, each
in shards), then a summary that checks the shards covered every sound and every group
(`docs/design/interface-packages/WP20-sound-runs-on-github.md`); `macos.yml`, `linux.yml` and
`windows-manual-validation.yml` build and test by hand.
