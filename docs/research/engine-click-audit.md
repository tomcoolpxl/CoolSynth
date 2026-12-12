# Engine click audit: every place the output can jump on its own

The rule from the user (after the Folded Reese crackle, `crackle-investigation.md`): the engine must never click or crackle on its own; a click may only come from a sound's own extreme settings.
This paper reads the whole engine, block by block, and lists every place where the output, or a value that reaches it, can jump without the player having asked for a jump.
It is a code audit: nothing was built, rendered or changed. For each finding it names the render that would prove it; the measuring is `engine-click-sweep.md`'s (another agent's).

Since then: the fixes that came from it, and which are built, are in `docs/design/interface-packages/ENGINE-CLICK-FIXES.md`.

## What was read

The engine submodule at its HEAD `6f9527e` (Live tap: the traces go into the record only at their 60-a-second tick), with CoolSynth at `291bd90` to `608a131`.
- A builder has uncommitted edits in `EngineV3.cpp`, `EngineV3.h` and `Fm4Generator.h` (latency, the live record, the D426 DC blockers): those three were read as committed (`git show HEAD:...`), so their line numbers are HEAD's.
- The D426 output DC blockers are not in HEAD; they were looked at in the working copy only (see the sound list).
- After the reading the builder pushed `51faac6` (FM4's DC blocker on every carrier, D426); it touches only `Fm4Generator.h` and changes one line of L4 below; nothing else here moves.
- Paths below are inside `external/coolsynth-engine/src/synth/` unless they start with `src/plugin` (CoolSynth's own).
- Voices, envelopes, modulation, the note layer, the arp and the mix were read line by line for this paper; the generators, the processors and effects, and the path from the host to the engine were each read by a helper with the same brief and their line numbers spot-checked (the slot switch, the Folder, the combine link, the sample end, the chorus, the delay, the pump, Modal's normalisation, the unit cut, the layer gains and the Stop fade were re-read here).

Numbers used for step sizes: a 48 kHz host, voices at 96 kHz, a voice sub-block of 32 voice samples (0.33 ms), modulation read once per sub-block.
- A host or knob value moves at most one full range per 10 ms (`SlotBase`, `v3/Modulation.h` 130 to 184); a choice jumps at once (D151).
- Matrix offsets are not smoothed: each sub-block gets the sources' value at its start (`v3/Voice.cpp` 591).
- What ramps inside a sub-block: a slot's level (`v3/Voice.cpp` 698 to 713), the VCA (604 to 618), the filters' cutoff and resonance, FM2 and FM4 index, ratios and feedback, the wavetable position.
- What holds one value per sub-block: pan in every generator, combine amount, most other generator and processor values.

The loudness judgement: a step's size against full scale (1.0), and whether it is broadband (a corner or a step in the wave) or low (a DC thump).
- Loud: a step of 0.1 or more at full level, or a corner on a dark sound (the Folded Reese tick was a slope change, not a step, and was clearly heard).
- Soft: 0.01 to 0.1, or a step hidden under a bright sound.
- Faint: under 0.01 (-40 dBFS) on its own.

## How such faults are classed elsewhere

Zipper noise: a value set once per block or per control event is a staircase, and each stair is a step in a gain or a coefficient; the cure is a per-sample ramp or one-pole smoother whose time is fixed in seconds, not in blocks.
- [JUCE forum, SmoothedValue still zipping](https://forum.juce.com/t/still-glitchy-zipping-noises-after-using-smoothedvalue/59589) (ramp time in seconds, independent of block size); [Steinberg forum, zipper noise on faders](https://forums.steinberg.net/t/zipper-noise-on-channel-and-master-faders/753010) (smoothing as a low-pass on the staircase); [chuck-users, zipper noise](https://lists.cs.princeton.edu/pipermail/chuck-users/2007-November/002301.html).

Voice stealing: the stolen voice is faded out over a few milliseconds before reuse, 5 to 15 ms in most reports; shorter fades still tick on low sounds.
- [JUCE forum, voice steal pops](https://forum.juce.com/t/voice-steal-pops/30923), [Cycling '74, poly~ stealing without clicks](https://cycling74.com/forums/poly~-voice-stealing-without-clicks), [Polyend, fade-out on killed voices](https://backstage.polyend.com/t/short-fade-out-on-killed-voices-to-avoid-clicks/23940).

Envelope retrigger and minimum attack: a retrigger that drops or climbs the amplifier abruptly clicks; synths set a minimum attack (Waldorf's Pulse 1.9 ms) or sync the oscillator below it (Apple's Retro Synth below 0.5 ms).
- [KVR, why some synths click on a static-phase sine](https://www.kvraudio.com/forum/viewtopic.php?p=8488138), [Logic Pro, Retro Synth envelope](https://help.apple.com/logicpro-instruments/mac/10.1/en.lproj/lgsi05e6c72a.html), [Vital forum, click at the start of the envelope](https://forum.vital.audio/t/click-at-start-of-envelope/8251), and the crackle paper's own sources.

Delay-time changes: small changes are read with an interpolated, slewed head (Doppler, no click); large ones crossfade between an old and a new read head.
- [J. O. Smith, Large Delay Changes](https://ccrma.stanford.edu/~jos/Interpolation/Large_Delay_Changes.html), [KVR, delay line interpolation](https://www.kvraudio.com/forum/viewtopic.php?p=3593086).

Click-free bypass and effect switching: crossfade wet and dry over about 10 ms (linear, equal-power or S-curve) instead of switching; latency and DC must match on both sides.
- [beamer-core, soft bypass](https://docs.rs/beamer-core/0.2.0/src/beamer_core/bypass.rs.html), [Dragonfly Reverb issue 105](https://github.com/michaelwillis/dragonfly-reverb/issues/105), [x42 xfade.lv2](https://github.com/x42/xfade.lv2).

Filters under modulation: a topology-preserving (TPT) structure with its cutoff gains before the integrators stays stable under any cutoff motion, but smooth coefficients still need smooth control values.
- [Zavalishin on music-dsp](https://www.mail-archive.com/music-dsp@music.columbia.edu/msg02487.html), [KVR, fast modulation of filter parameters](https://www.kvraudio.com/forum/viewtopic.php?p=7382991), [JUCE StateVariableTPTFilter](https://docs.juce.com/master/classdsp_1_1StateVariableTPTFilter.html).

Denormals: feedback structures (IIR filters, delay feedback, reverbs) decay into denormals; flush-to-zero in the processor plus explicit flushing in feedback paths.
- [musicdsp, denormal numbers](https://musicdsp.readthedocs.io/en/latest/_downloads/d81fc9af8a9fa63332b248772fbb4a54/denormal.pdf), [Mozilla bug 1027624](https://bugzilla.mozilla.org/show_bug.cgi?id=1027624).

In those terms this engine's faults fall into six kinds.
- A state restarted or swapped under sound: a re-attack, a filter or DC blocker reset, a read head or loop jump, a module's input changed mid-fade.
- A gain or coefficient stepped once per block or sub-block without a ramp (zipper).
- A ramp whose length is counted in host blocks, so a small block makes it a step.
- A cut where a fade was meant: an effect reaching zero, a file leaving, a sound being cut to make room.
- A filter coming back from a bypass with stale state.
- A modulator jumping where the player asked for continuity (the LFO's delay and fade, a song-locked phase at a loop).

## Certain faults

Each is in the code as read; the size is computed where the code allows.

### C1. A sounding voice restarted climbs back with a sharp corner (the found fault, wider than env1)

Where: `v3/Part.cpp` 976 to 985 (mono and unison), 833 to 842 (poly, the same key again), `v3/Voice.cpp` 159 to 178, `v3/Envelope.h` 242 to 266.
- What jumps: the amp's gain turns from falling to rising at 2.6 times its mean slope (attack curve -0.3), over 2 ms or less; measured at -58 to -26 dBFS above 3 kHz in 25 sounds (crackle paper, group A).
- When: mono and unison notes that do not overlap, legato notes that do not overlap, a key struck again in poly (the sustain pedal's repeated piano key), every arp step in mono, every ratchet hit (the gate-off and the next hit fall on the same sample, `Arpeggiator.cpp` 809 to 856), every strike of the Kit voice (`Voice::strikeKit` calls `retrigger`).
- The same restart hits env2 and env3, whose floor is their own attack when it is under 2 ms (so none at attack 0, a one-sample segment): env2 on the cutoff climbs from its release level in its own attack, so a filter snaps open on a sounding wave (Donk); env3 on a level or the VCA does the same to a gain.
- Engine's own: the player asked for a new note, not a corner.
- Fix (queued): the raised-cosine re-attack of `Envelope::startAttack` when `restrike && value > kSilent`; extend it to env2 and env3 when they climb from a sounding level, or the filter and level corners stay.
- Renders: only notes that restart a sounding voice change.
- Proof: the crackle paper's Folded Reese and Rust Bass phrases; add a poly piano repeated under the pedal, a mono arp with ratchets, and Donk with env2 on the cutoff.

### C2. A slot switched off, or changed type, feeds the outgoing module every value at its minimum

Where: `v3/Voice.cpp` 670 and 751 build the sub-block's values with `p.slot.descriptor()`, the active type's; `v3/Module.h` 509 to 536 makes the new type active at the first `process`; from the second sub-block of the 5 ms fade the outgoing module gets the new type's values, clamped to its own ranges (`Module.h` 538 to 547).
- Switched off (WP10, D415): Off has no parameters (`v3/OffModules.h` 12 to 15, 36 to 39), so `buildSlotParams` gives 0 for all twelve, which clamp to each parameter's minimum.
- What jumps, from 0.33 ms into the 5 ms fade, with the old module still at 93 % of the mix: a Ladder's cutoff drops to 20 Hz and its mode to the first option; a Comb, Formant, Crusher, Folder or Drive goes to mix 0, so the wet sound becomes dry at once; a generator's wave choice goes to the first, its pitch and shape values to their bottoms.
- How loud: 0.93 times the difference between the old sound and the garbage: a Drive at 24 dB on a 0.5 sine about 0.4; a Comb at feedback 0.8 about the signal's own size; a VA saw changing wave and octave, up to its full swing. Loud.
- A type change (Ladder to SVF, VA to FM2) does the same with the other type's values: the SVF's character lands on the Ladder's FM depth, its curve on the Leak.
- Switching on is milder: the incoming module's first sub-block gets minimums at a gain under 0.07.
- Engine's own: the player asked for a 5 ms crossfade (the D415 promise) and gets a cut.
- Fix: the slot keeps each instance's last clamped values and replays them to the fading-out instance (or `Voice` builds two sets during a fade, one per descriptor).
- Renders: only blocks with a slot switch or a type change under a sounding note.
- Proof: a 110 Hz saw through a Comb (feedback 0.8), switch P1 off at 1 s; compare with a 5 ms linear crossfade of an "on" and an "off" render: the residual should be zero.

### C3. A generator's combine input is cut when the generator before it changes type or is switched off

Where: `v3/Module.h` 316 to 325 (`link()` is the active module's only), `v3/OffModules.h` 23, `v3/Voice.cpp` 694 to 696.
- What jumps: during G(n-1)'s 5 ms fade, G(n)'s ring, AM, FM or sync input switches in one sample to the new type's link, or to nothing.
- Ring at amount 1 losing its input: G(n) goes from x times m to x, a step up to 2.0; FM loses its phase offset at once (up to 4 rad in FM2, a jump in the wave); sync stops.
- When: the player switches G1 off or changes its type while G2 rings or FMs from it (D423 records that a generator switched off cuts its FM link: it does, at a step).
- Engine's own.
- Fix: while the slot fades, blend the old and new links with the same fade gains (a per-slot link buffer for the outgoing instance).
- Renders: only blocks with such a switch.
- Proof: G1 VA saw ring-modulating G2 VA saw at amount 1, switch G1 off mid-note; look for a step at the switch sample.

### C4. The Folder with any Symmetry thumps at every fresh note

Where: `v3/ShaperProcessors.h` 126 to 131 (reset zeroes `previousU` and the DC blocker), 173 to 190, with `v3/Voice.cpp` 98 to 109 (every fresh note resets the processors) and 771 (the amp comes after the processors).
- What jumps: at the first sample the fold of the bias (sin of pi/2 times Symmetry) leaves at once, the DC blocker having nothing to subtract; it decays with the 10 Hz blocker's 15.9 ms time constant, under an amp that opens in 0.5 to 2 ms.
- Size: from silence, Symmetry 0.5 gives 0.71, 0.2 gives 0.31, Rust Bass's 0.15 (the only factory Folder, `07-basement.csbank` line 34) about 0.23; with the wave arriving the DC of the folded wave passes the same way. A low thump, not a tick: the crackle detector, which looks above 3 kHz, could not see it.
- When: every note from silence and every stolen voice's new note; retriggers keep the state.
- Engine's own: Symmetry is not an extreme setting.
- Fix: on priming set `previousU` to the bias and the blocker's input to `fold(bias)`, so the blocker starts settled.
- Renders: Symmetry 0 bit for bit; Rust Bass and the brief takes with a Folder lose the thump in each fresh note's first 50 ms.
- Proof: Folder at Symmetry 0.5 on a sine, one note from silence; the output's mean over its first 20 ms against the same note 1 s later.

### C5. Layer level, pan, effects share, solo and mute ramp over exactly one host block

Where: `v3/SoundUnit.cpp` 491 to 493 and 558 to 580 (`step = 1 / n` from the last block's gain to this block's); solo sets the other layer to -100 dB (`src/plugin/SynthAudioProcessor.cpp` 2284 to 2285).
- What jumps: the ramp lasts one host block: 1.3 ms at 64 samples, 0.67 ms at 32, one sample at a block of 1 or in a host's few-sample slivers.
- Solo or mute of a 110 Hz saw at 0.5 within 64 samples is a near-step of about 0.5. Loud at small blocks, soft at 512.
- Solo, or one layer becoming empty, also flips `bothSound` (`SynthAudioProcessor.cpp` 2265 to 2283): balance, spread and detune drop out at once, so a layer at balance 0.9 goes from -16 dB to 0 dB in one block.
- The same block-length ramp: the effect routes (`v3/SoundUnit.cpp` 517 to 526, `between(sourcesBefore, after, t)`), and the Room's wet mix (`v3/RoomInsert.h` 104 to 121).
- Engine's own: a ramp must not depend on the host's block size.
- Fix: each part's four gains through a per-sample smoother of fixed time (10 to 20 ms), as `masterGain` already is (20 ms, `SoundUnit.cpp` 685 to 690).
- Renders: none of a static sound (the first block snaps); renders where the mix moves.
- Proof: a two-layer 55 Hz saw, toggle solo at blocks of 1, 32, 64 and 512; the energy above 5 kHz around the switch against a 20 ms fade.

### C6. Stop's 3 ms fade is cut short by the block

Where: `src/plugin/SynthAudioProcessor.cpp` 801 to 812: `fade = min(samples, 3 ms)`, the rest of the block cleared, then `panic()`.
- What jumps: at a block of 32 the fade is 0.67 ms, at a block of 1 a cut from full level; even 3 ms linear ticks on a loud bass.
- When: the player presses Stop while sound plays.
- Engine's (the app's) own.
- Fix: a fade counted across blocks in the engine, 5 to 10 ms raised cosine, then the panic.
- Renders: only Stop.
- Proof: Stop at blocks of 1, 32 and 512 on a held 55 Hz saw; the largest sample-to-sample change in the fade against the wave's own.

### C7. All Sound Off and a fourth quick preset change cut sound with no fade

Where: MIDI All Sound Off kills every voice at its sample and clears the effects (`v3/Part.cpp` 781 to 794, `v3/SoundUnit.cpp` 458 to 459) and ends earlier sounds (`EngineV3.cpp` HEAD 361 to 369); a new preset with no idle unit cuts the fading unit furthest down (`EngineV3.cpp` HEAD 222 to 236, `endUnit`).
- What jumps: the whole output to zero in one sample; at the fourth change within half a second of the third, the cut sound is still at up to its full level times its fade.
- When: a host or controller sends CC 120 (some send it at Stop; which ones was not settled); quick preset auditioning with notes ringing.
- All Sound Off may be immediate by MIDI's letter, but the engine fades Stop itself; a 3 to 5 ms fade meets both.
- Engine's own.
- Fix: one short raised-cosine fade (5 to 10 ms) before any kill, shared with C6; the cut unit fades and is handed over a block or two later.
- Renders: only All Sound Off and fast-change tests.
- Proof: four preset changes 100 ms apart, each with a held note; CC 120 mid-note; the largest step.

### C8. A layer left empty stops its insert effects dead, and they resume frozen

Where: `v3/SoundUnit.cpp` 413 to 417 and 494 to 499: a layer whose slots are all Off (`layerEmpty`, `v3/Part.cpp` 1008 to 1017) is not rendered once its voices end, and its inserts are not run at all.
- What jumps: its reverb or delay tail stops at the block its last voice ends; when the layer gets a slot again, the inserts go on from the frozen lines, so the old tail comes back at once.
- When: the player sets the last filled slot of a layer to Off (the type, not the WP10 switch) while its effects ring, or loads a one-layer sound into a layer pair; Split or Velocity mode does not trigger it.
- Size: the tail's level at that block, up to the echoes' full level. Soft to loud.
- Engine's own.
- Fix: keep running the inserts of a layer that was rendered until their output has been silent for a while (the voices' early-end rule), or clear them with a fade.
- Proof: layer B a pad into a 2 s Plate, its only generator set to Off after a key-up; the output at the block the voice ends.

### C9. Modal's ringing partials change level in one sample

Where: `v3/ModalGenerator.h` 201 (`ring[now] = sum * norm`), 258 to 265 (the norm), 271 to 276 (a partial above the top is zeroed).
- What jumps: the norm scales partials that already ring; any change of the weights (Position, Material, a partial crossing the top) steps the whole ringing sound, +10.5 % in a two-partial Tine example; a partial crossing 20 kHz or 0.45 of the rate is zeroed in one sample, not "within a millisecond" as its comment says (a step of that partial's value, about 0.38 of the Tine).
- When: Position or Material moved or modulated while a bar rings; a high note bent or vibrato'd across the top.
- Engine's own.
- Fix: apply weight and norm at the excitation, so a change reaches only the next strike; let a partial leaving the band decay over a radius of about 1 ms.
- Renders: static renders differ by rounding only (about 1e-7).
- Proof: Modal Tine on a high note, an LFO on Position; a bend up two octaves near the top.

### C10. Files arriving and leaving under a note

Sample one-shot end: `v3/SampleGenerator.h` 699 to 704 stops at the last frame with no fade (generated sources get 10 ms, slices 4 ms, 411 to 413 and 664 to 673).
- What jumps: the file's last value to 0, up to full scale for a user file that ends abruptly; factory zones mostly end near silence.
- Fix: a 4 to 10 ms end fade in source frames. Renders change in the last milliseconds of one-shots.

A user file replaced or released under a sounding note: `v3/SampleGenerator.h` 551 to 556 sets the zone to none (silence from the next sample); the wavetable and the grain slot go silent the same way (`v3/WavetableGenerator.h` 103 to 104, `v3/GrainGenerator.h` 140 to 146), and the grain slot kills every grain on a source change.
- Fix: hold the old file while it sounds and fade it through the existing `captureTail` (5 ms); grains fade over 5 ms.

A user wavetable that finishes loading during a held note appears at the current phase at full level (`v3/WavetableGenerator.h` 103 to 104, 170 to 175): a step up to 1.0.
- Fix: a 5 ms fade-in on the change from silent to loaded.

All three: engine's own; certain in the code, loud when they happen; renders change only where they happen.
- Proof: a user WAV whose last sample is 0.5 played one-shot to its end; the slot's file changed mid-note; a big user table loaded with a key held.

### C11. String's pick point jumps

Where: `v3/StringGenerator.h` 157 and 211: the tap offset is set once per sub-block and not ramped, unlike the delay (170, 182).
- What jumps: the comb read point, on a pitch jump (legato or retrigger without glide, bend, vibrato) or a Pick Position move; up to about 0.6 of the string's swing for an octave.
- Engine's own.
- Fix: ramp the tap offset per sample with the delay. Static notes stay bit for bit.
- Proof: String legato C3 to C4 without glide; a fast Pick Position sweep.

### C12. An effect reaching zero snaps instead of fading

Chorus Depth or switch at 0: `GlobalFxRack.cpp` 283 to 291 resets the chorus and sets its mix to 0 at once; at depth 0 the wet is still a 5 ms-delayed copy, so the step on a 440 Hz tone at 0.5, mix 0.5, is up to 0.29; coming back, the empty line gives a hard edge 5 ms later.
Phaser Depth at 0: `Phaser.cpp` 51 to 58, wet mix is depth times 0.5: the step is the mix left times the wet-dry difference, up to 0.3 for a jump from 0.6.
Compressor Mix at 0: `Compressor.cpp` 73 to 80, small.
Delay Mix at 0: `GlobalFxRack.cpp` 335 to 352 and `GlobalDelay.cpp` 61 to 70: at exactly 0 the delay clears and stops while its 20 ms smoother still lags; back above 0, `rearm` snaps the mix, so the dry drops by the mix at once (0.3 of the signal at mix 0.3) and the first echo starts with a hard edge. An effect route that touches 0 for part of an LFO cycle wipes the echoes each time.
Delay Mode (Tape, Ping-Pong) switched: `GlobalDelay.cpp` 75 to 80 clears both lines in one sample: mix times the echo level, 0.09 at mix 0.3 with echoes at 0.3.
- When: the player turns any of these to 0 or switches the mode while it sounds; a route or macro passing 0.
- Engine's own.
- Fix: run the mix down through its smoother to 0 first and clear only at zero; after a stop at mix 0 restart the smoother from 0, not snapped; the mode switch fades the wet out over 10 ms, then clears and switches.
- Renders: only where these values touch 0 or the mode changes.
- Proof: each effect on a held 440 Hz sine, its knob swept to 0 in 50 ms and back.

### C13. A second insert change within its 10 ms fade replays stale settings

Where: `v3/Inserts.h` 358 to 367: `heldSettings` is set only at 345 and 425, so a type change during a fade-in fades out with the settings of the type before; also 338 to 347: a change takes effect at once when the last output block was silent, though the input may be sounding (Stutter gating, a sparse Grain, a delay at mix 1 before its first echo).
- What jumps: about 0.25 of the signal for a Pitch at mix 0.5 cut halfway; a full step of the input when a silent-output effect is swapped for one that passes it.
- When: a double click on an effect's switch; scrolling through types; switching a gated effect.
- Engine's own.
- Fix: keep `heldSettings` current every block while fading in; require the input silent too before a change skips its fade.
- Proof: an insert switched on and off 5 ms apart; a Stutter in its gap replaced by Drive.

### C14. The Pump's gain has no slew

Where: `ModernFx.h` 62 to 85, with `v3/Inserts.h` 645 to 649 and `v3/SoundUnit.cpp` 468 to 479: the gain is a pure function of the beat phase.
- What jumps: on a Division change, a Depth jump, the host starting or locating or looping to a point that is not a whole division, and the free beat count restarting at a phrase start while a tail sounds; depth 0.6, release 0.5, 1/4 to 1/16 at a beat fraction of 0.27 steps the gain from 0.873 to 0.577, 0.3 of the signal.
- Engine's own (the player asked for a pump, not a step).
- Fix: slew-limit the gain at no less than the designed curve's steepest slope; the fastest designed releases would change slightly.
- Proof: a pumped pad, the host looping a 3-beat region; a division change mid-beat.

### C15. The flanger's depth, feedback and mix are not smoothed

Where: `ModernFx.h` 236 to 240, 252, 257.
- What jumps: Depth moves the read head by the change times 225 samples each block (each 32 samples under a route): +0.02 a block is a 4.5-sample head jump, about 0.03 on a 440 Hz tone at 0.5, mix 0.5 (ticks near -30 dBFS at the block rate); a Depth jump moves it up to 113 samples.
- Engine's own.
- Fix: smooth sweep, feedback and mix per sample over about 20 ms, as the chorus does, primed so static sounds stay bit for bit.
- Proof: a flanger with a macro on Depth swept over 1 s.

### C16. An envelope's sustain moved during the decay steps the envelope

Where: `v3/Envelope.h` 167 to 174 and 226 to 238: the decay segment reads `sustainLevel()` live as its target, so a new sustain moves the value at once by the change times the segment's progress; only the sustain stage follows with its 5 ms smoothing (176 to 178).
- What jumps: env1, env2, env3 and the global envelope: a sustain step of 0.6 from host automation half way through a decay steps the amp by up to 0.6 times its shape there; a 7-bit controller's step (1/127) about 0.008.
- When: sustain automated or turned during a note's decay.
- Engine's own.
- Fix: the decay segment keeps its target from its start and the sustain stage then follows; or ramp the target per sample at the sustain stage's 5 ms rate.
- Renders: only where sustain moves during a decay.
- Proof: a 55 Hz sine, decay 1 s, sustain stepped 0.2 to 0.8 at 0.3 s.

### C17. An LFO's delay and fade start again on every restart of a sounding voice, even with retrigger off

Where: `v3/Lfo.h` 118 to 135 (`sinceRestart = 0` always), 162 to 169; `v3/Voice.cpp` 169 and 526 to 531 (a retrigger restarts both voice LFOs).
- What jumps: the LFO's whole contribution drops from full depth to 0 at once (into its delay, or to the start of its fade); with retrigger on, also its phase to the start phase (a sine from 0.7 to 0, a square from -1 to +1).
- When: an LFO with delay or fade-in on a mono, unison or poly-repeated note that restarts a sounding voice; the global LFOs at the first note after silence, whose routes to the effects still sound in the tails (below, L9).
- Size: on pitch only a pitch step; on the VCA, a level or the pan, the depth itself over one sub-block (0.33 ms): a tremolo of depth 0.5 dropping out is a step of 0.5 of the signal. Loud on gain destinations.
- Engine's own for the delay and fade (the player set the LFO free); the phase reset is the player's retrigger choice, but its 0.33 ms gain ramp is the engine's (L2).
- Fix: on a restart of a sounding voice, fade the depth from where it is to the delay's 0 over about 5 ms; or keep the delay and fade for notes from silence only.
- Renders: only retriggered notes with such LFOs.
- Proof: mono, LFO1 sine to the VCA amount 0.5, delay 0.3 s, retrigger off; two non-overlapping notes 1 s apart.

### C18. A song-locked LFO or step sequencer jumps at a transport jump

Where: `v3/Lfo.h` 151 to 160 (a synced LFO with retrigger off takes its phase from the song position); `v3/GlobalModulators.h` 59 to 61 (the step sequencer likewise).
- What jumps: at a loop or locate the phase jumps to the new position; a dotted-quarter LFO over a 4-bar loop jumps by a third of a cycle at each pass, a sine by up to 1.7 times its depth.
- When: a DAW loop whose length is not a whole number of LFO cycles; a locate during play; a host's play start mid-bar.
- Size: as C17, by destination: loud on gain and pan, ramped over 0.33 ms on a cutoff, none on pitch.
- Engine's own (the player asked for a locked phase, not a step); a step sequencer's step at a loop is musically expected.
- Fix: on a jump of the locked phase, slew the LFO's output over about 5 ms (or only for gain-like destinations, see L2).
- Proof: the host looping 15 beats with a 1/4-dotted sine LFO on the VCA.

### C19. Macro and Brightness smoothing gets faster in short spans

Where: `v3/Part.cpp` 609, 631 and 636: the coefficient is for a full 32-sample frame, applied to partial frames too.
- What jumps: at a block of 1 with oversampling every span is 2 voice samples, so the 10 ms smoothing becomes 0.6 ms and Brightness loses its D261 anti-click; events splitting spans make it slightly faster at any block size.
- Engine's own; soft.
- Fix: the coefficient from each frame's own sample count.
- Renders: only where frames are partial while a macro moves (most renders with notes and a moving macro change in the last bits).
- Proof: a driven ladder, Brightness end to end, at blocks of 1 and 512.

### C20. A host's bypass cuts at once and resumes mid-wave

Where: nothing in `src/plugin` overrides `processBlockBypassed` and there is no bypass parameter; JUCE's default clears the output and drops MIDI.
- What jumps: the output to silence in one sample; on un-bypass the frozen voices and tails resume mid-wave; note-offs sent during bypass are lost, so notes hang.
- When: the player bypasses CoolSynth in a host that uses the VST3 bypass (Cubase, Reaper, Bitwig).
- Engine's (the plugin's) own.
- Fix: keep the MIDI going into the engine, fade out over about 10 ms, then panic; start clean on un-bypass.
- Proof: a hosted-plugin test that bypasses mid-note.

### C21. Room Size gates the wet sound while it moves

Where: `v3/RoomInsert.h` 97 to 100 and 178 to 196: every change above 0.004 fades the wet out over 15 ms, rebuilds the room and fades it back in over 15 ms, linearly.
- What jumps: no step, but the room chops at about 30 Hz while Size is turned or routed, and each linear fade has corners.
- When: Size turned, automated or routed (Space does not move it).
- By design (a crossfade between two rooms would double the memory); listed so the choice is seen. Soft.
- Fix if wanted: raised-cosine fades, and a rebuild only when Size has rested for 30 ms.

## Likely faults

The mechanism is in the code; whether it is heard depends on settings or needs a render.

### L1. The minimum amp release and attack are short in time and shorter in slope

Where: `v3/Voice.h` 247 to 248, `v3/Voice.cpp` 411 to 421, `v3/Envelope.h` 210 to 238.
- The 2 ms release floor on the default release curve -0.6 starts at 4.8 times its mean slope: half the level is gone in 0.29 ms, like a 0.4 ms linear fade at its start; the 0.5 ms attack floor on curve -0.3 starts at 2.6 times its mean, like a 0.19 ms ramp.
- When: key-up with a release at its bottom (Prophet-5 Sync II's 4 ms ticks at -66 to -80 dBFS, crackle paper group D); notes from silence with the shortest attack on dark sounds (group B: Basic Sine, Basic FM, DX7 BASS 1, TX81Z LatelyBass).
- The engine's floor says "never switches on or off in less than a click-free time" (`Voice.cpp` 416); with the curve it does not hold.
- Partly the sound's extreme setting (release or attack at the knob's bottom).
- Fix: make the floor a floor on slope (the segment's steepest rate no faster than a 2 ms linear ramp), or a raised-cosine shape below a few milliseconds; renders change for every sound with a release under about 10 ms or an attack under 2 ms.
- Proof: a 110 Hz sine, release 0, key-up at a wave peak; the high band of that millisecond against a 2 ms raised cosine.

### L2. Gains move in 0.33 ms when their modulator steps

Where: `v3/Voice.cpp` 604 to 618: the VCA ramps over one sub-block; a slot's level likewise (698 to 713); pan not at all (L6).
- What jumps: a square or sample-and-hold LFO, a step lane without slide, an LFO restarting (C17, C18) or a stepped macro moved by the matrix gate the gain in 0.33 ms; Riser's square LFO on the VCA ticks at -77 to -88 dBFS (crackle paper group D).
- The gate is the sound's, the 0.33 ms edge is the engine's: analogue VCAs and most soft synths slew a few milliseconds.
- Fix: a minimum slew of 1 to 2 ms on the VCA, level and pan offsets (a one-pole on the matrix offsets of gain destinations); renders change for every sound with a stepped source on a gain.
- Proof: Riser's m4 sweep with and without a 1.5 ms slew.

### L3. Combine modes and their amount switch without a ramp

Where: Ring, AM, FM and Sync switched on or off under a note change the output at once: Ring or AM at amount 1 multiplies by the modulator (a step up to 2.0); FM in FM2, FM4, Wavetable and Chip adds an absolute phase offset (`FmGenerator.h` 130 and 145 to 146, `Fm4Generator.h` HEAD 269 and 294 to 295, `WavetableGenerator.h` 153 and 161, `ChipGenerator.h` 157 and 166), up to 4 rad.
- VA's FM keeps `fmPrevious` stale while FM is off (`VaGenerator.h` 152 to 158), so switching it back on jumps the phase by 2 to 4 cycles' worth of old offset.
- The amount itself holds per sub-block: FM2's depth steps up to 0.52 rad a sub-block near the knob's top, VA's FM depth 0.26 cycle (a step of 0.52 on a saw, not band-limited).
- The mode switch is the player's, the step is not asked for.
- Fix: a per-slot combine "wet" ramped over 5 ms; `fmPrevious = fmNow` when VA's FM comes on; the amount interpolated per sample.
- Proof: G2 ring from G1 at amount 1 switched on mid-note; an LFO on the combine amount.

### L4. Lists inside a generator change at once

Each is a choice the player made, but the step is the engine's.
- VA Unison count (`VaGenerator.h` 610 to 642, phases 264 to 265 and 178 to 183): new copies enter at full gain with stale phases and the 1/sqrt(n) level changes at once, a step up to about 1.0.
- FM4 Algorithm and Wave (`Fm4Generator.h` HEAD 182 to 194, 301 to 314): the routing and carriers change at once; at `6f9527e` the wave also toggled a DC blocker that came back with stale state, which `51faac6` (D426, the blocker always on) has since removed; the average subtraction still switches with the wave.
- Wavetable table and unison (`WavetableGenerator.h` 110, 134).
- Noise Kind (stale brown and band filters), Chip output Chip or Clean (`ChipGenerator.h` 227 to 233, 773 to 793, a high-pass that vanishes and comes back stale), Kick Model (`KickGenerator.h` 237 to 272).
- Fix: run the slot's own 5 ms type crossfade for a list change (two instances of the same type), or fade the changed part in.
- Proof: VA unison 1 to 7 mid-note; FM4 algorithm stepped through on a held note.

### L5. Filters coming back from a bypass, or switching mode, with stale state

Each has a threshold or a mode where a filter stops running, and later restarts from what it held long ago.
- Noise and Kick Tone above 0.999 (`NoiseGenerator.h` 133 and 194 to 199, `KickGenerator.h` 167 and 287 to 288): back below, a step of up to (1 - c) times the stale difference, about 0.56 of it in the Kick.
- LoFi Bandwidth at 0.999 (`LoFi.h` 141 and 218 to 226), LoFi Rate's held sample at the top (227 to 232), Drive's tone at 0.999 (`v3/ShaperProcessors.h` 276 and 348 to 353), the Plate's Low Cut at 20.5 Hz (`PlateReverb.h` 179 to 184).
- Mode switches with stale or mismatched state: Ladder mode (`LadderProcessor.h` 123), SVF mode and character (`SvfProcessor.h` 123 and 132), Comb polarity (`ResonatorProcessors.h` 210, a step of twice the feedback times the state), Drive curve (`ShaperProcessors.h` 271, Tube's DC blocker stale).
- When: a macro or LFO carrying one of these values across its top; a mode switch on a held note.
- Fix: while bypassed, let the state follow its input (state = x), so it re-enters settled; mode switches through the slot crossfade as L4. Bit for bit unless the threshold is crossed.
- Proof: Noise with an LFO on Tone from 0.9 to 1.0.

### L6. Sample, Grain and the 808 mixer

Sample retriggered after its one-shot ended: `riseLength` is set only in `captureTail` (`SampleGenerator.h` 468), so a restrike of a finished sample starts with no 2 ms rise while the amp climbs from where it is; with Start above 0 the step is the sample's value there.
Sample Source switched mid-note: from generated to an instrument not loaded, silence at once; from an instrument to generated, the old position reused.
Grain on a user source wraps at the file's end (`GrainGenerator.h` 215 to 216, `UserLibrary.h` 69): a grain across it reads the step from last to first frame; frozen live input crosses the ring's seam (`GrainGenerator.h` 268, "ahead" only 4 frames), a full step at small Position.
808 instruments' `heard` mask (mute, export) and own outputs enter or leave the sum in one sample (`Tr808DrumsGenerator.h` 322 to 327, `Tr808MetalGenerator.h` 311 to 316, `Tr808SnareClapGenerator.h` 278 to 283).
- Fix: always arm the 2 ms rise on a restrike that may sound; fold the user file's end at load (as `closeLoop` does) or keep grains inside it; keep the frozen read ahead of a grain's length; ramp each 808 instrument's gain over 5 ms.

### L7. The Grain insert's cloud and freeze

Where: `v3/GrainInsert.h` 115 to 120 and 170 to 171 (cloud level falls at once, mix per block), 126 to 139 and 203 to 210 (freeze and unfreeze).
- Raising Density 20 to 25 steps the cloud level by -0.9 dB at once.
- Freeze with Position below Size: grains that started just behind the write head run past the stopped head into 4-second-old audio, a seam inside a grain up to full scale times the window and mix.
- Unfreeze: a seam at the write point between old and new audio, crossed for Position plus Size ms.
- Fix: the cloud level falls over 5 ms; on freeze fade the grains that near the write head; on unfreeze mark the seam (the existing 20 dB duck).

### L8. Reverb modulation, shimmer and the effects' per-block values

Plate Modulation is not smoothed (`PlateReverb.h` 88 to 92, used at 204 and 215): a change of 0.5 moves the tank's modulated all-pass read by 25.8 times the depth in samples, and a click there circulates in the tail. Shimmer replays a stale shifter line when switched on (95, 244, 262).
Per block without a ramp: the rack Drive amount (`GlobalFxRack.cpp` 238 to 247, small-signal gain 1.31 to 16, about +2.5 dB a block for a knob moving 0.05), LoFi Mix (`LoFi.h` 236), EQ coefficients (`ModernFx.h` 111 to 119, shelves, mild), Room Damping (`RoomInsert.h` 226 to 244).
- Fix: glide Modulation as Size (20 ms); smooth the rest per sample.

### L9. Effect routes jump at the first note after silence, and follow the block

Where: `v3/Part.cpp` 706 to 714: the first note after silence restarts the global LFOs and (with retrigger) the step sequencer, and the global envelope starts; the effect routes read those (`Part.cpp` 640 to 649) while the effects' tails from the last phrase still sound.
- What jumps: a routed effect value from the free-running LFO's value to its restart value, ramped over one host block (`SoundUnit.cpp` 517 to 526): at 512 samples a 10 ms glide, at 32 a 0.67 ms step; through the flanger (C15) or the pump (C14), which do not smooth, it is heard.
- When: a sound with a GLFO or the step lane on an effect, a new phrase while echoes ring.
- Fix: the routes' values through a fixed-time smoother (as C5); no restart of a GLFO whose routes reach an effect that still sounds (or restart only its phase into a crossfade).
- Proof: a GLFO square on a flanger's depth, a phrase, its echoes, the next phrase.

### L10. The mod wheel and pitch bend as matrix sources are not smoothed

Where: `v3/Part.cpp` 690 to 692 and 739 to 742, `v3/Voice.cpp` 558 to 560; pressure and expression get a 10 ms smoothing (569 to 584) for exactly this reason.
- What jumps: each wheel message steps its routes; the wheel to a gain at full amount gives steps of 1/127 (about -42 dBFS ticks), to a resonant cutoff 0.08 octave steps.
- Fix: smooth the wheel (and the bend as a source) per voice like pressure; only renders that move the wheel change.

### L11. Undo, redo and the layer actions change the patch under ringing notes

Where: `src/plugin/SynthAudioProcessor.cpp` 2021 to 2058 (`restoreSnapshot`, no `NewSoundScope`) and 1302 to 1380 (copy, swap, double, octave layer).
- What jumps: undoing a "Load" while a pad rings changes the sounding voices' patch: slot types crossfade (with C2's fault), mix levels step over one block (C5), envelope settings change mid-note (C16).
- Fix: `NewSoundScope` for the "Load" undo steps and the layer actions, so ringing notes keep their sound as a preset load does.

### L12. The rack's NaN guard hides NaNs from the reset that should follow

Where: `GlobalFxRack.cpp` 183 to 192 against `v3/SoundUnit.cpp` 527 to 531 and 628 to 632: the rack zeroes NaN output samples itself, so the slot is never cleared; a NaN inside a delay or reverb line then mutes the slot, dry included, until a panic.
- Rare trigger, a long dropout when it happens.
- Fix: clear the rack when it scrubs anything.

### L13. The on-screen keys and the MiniLab write one single-writer queue from two threads

Where: `src/plugin/SynthAudioProcessor.cpp` 566 to 580 (`pushLiveMidi`, "one MIDI thread only"), called from the MIDI thread (`MiniLab3Driver.cpp` 243, 248, the app only) and the message thread (`panel/Board.cpp` 64, the keys row and its bend strip).
- What jumps: a lost, repeated or mixed message: a hung note or a bend jump. Rare.
- Fix: the panel its own queue.

## To be measured

The code allows a step, but its size depends on settings or on hearing; the render named decides.

M1. Values held per sub-block with no ramp (zipper noise under fast modulation).
- Pan in every generator (VA 127 and 630, Noise 129 to 130, FM2 123 to 124, FM4 263 to 264, Wavetable 142 to 145, String 174 to 175, Modal 157 to 158, Sample 374 to 375, Chip 150 to 151, Kick 322 to 328, the 808s near 197 to 204, TB-303 471 to 477): an LFO or sample-and-hold on pan steps both gains every 0.33 ms.
- VA Shape, pulse width, mix, spread, sub level and detune (one 7-bit step is up to 0.047 on the wave; a knob jump arrives as 15 steps of up to 0.4 over 10 ms, a PW change also shifts DC by twice the change).
- Ladder drive, bass (input gain up to 6 times) and leak (`LadderProcessor.h` 126 to 128, 149); SVF drive (`SvfProcessor.h` 139 to 142); Formant resonance and mix (`ResonatorProcessors.h` 90 to 95, about 7 % Q steps under an envelope); Comb feedback and mix (211 to 214); Drive tone and mix, Folder and Crusher mix; TB-303 resonance and output gain (`Tb303Generator.h` 368, 242).
- Render: a fast LFO on each, the spectrum's lines at 3 kHz and its multiples (the sub-block rate), against a per-sample ramp.
- Fix: a linear ramp across the sub-block, as cutoff already has; bit for bit when static.

M2. The steal and overload fade: 5 ms, linear, from the old note's current level (`v3/Voice.cpp` 111 to 127, 611 to 617, 468 to 479).
- It reaches exactly 0 before the new note starts (the sub-block is cut to the fade's end); every voice busy still fades (the oldest held note is taken, `Part.cpp` 905 to 916).
- A linear 5 ms fade's corners on a loud 40 Hz bass may tick; the literature uses 5 to 15 ms.
- Render: 17 overlapping held bass notes in poly (one steal), the high band at the steal.

M3. A pitch jump with no glide.
- Legato and retrigger without glide move the pitch at once with phase-continuous oscillators (`v3/Voice.cpp` 343 to 349, 814 to 829): a corner in a sine's slope, Pure Sub's tick with overlapping keys (crackle paper group D). The player asked for a new pitch; whether a 1 to 2 ms pitch slew is wanted is a design question.
- Pitch bend reaches the voices at sub-block steps; a 7-bit bend at 12 semitones steps 0.19 semitone, a zipper in pitch rather than a click.

M4. The circuits retuned while ringing.
- 808 Kick retriggered or legato'd an octave up in its tail (`KickGenerator.h` 350 to 352, `Tr808BassDrum.h` 203 to 211, `CircuitWdf.h` 253 to 261: capacitors changed under stored waves).
- Shared circuits switched at a hit: tom and conga, rim shot and claves, clap and maracas (`Tr808DrumsGenerator.h` 222 to 232, `Tr808Tom.h` 161 to 169, `Tr808RimShot.h` 151 to 161, `Tr808Clap.h` 239 to 255).
- 808 Metal's lighter mode leaves the VCAs of resting instruments unprocessed, with stale coupling capacitors at the next hit (`Tr808MetalGenerator.h` 278 to 280).
- Render: low tom then low conga 50 ms later; a kick restruck an octave up 100 ms into its tail.

M5. The Kit voice changes for every drum at each strike.
- A strike retargets the voice's pitch, restarts its LFOs and re-attacks env1 for every instrument still ringing in it (`v3/Voice.cpp` 180 to 196, 159 to 178); the factory 808 Kit (env1 sustain 1, velocity 0) is untouched, a kit sound with a velocity-sensitive env1, sustain under 1 or an LFO is not.
- Render: a kit with env1 velocity 1, a loud open hat then a soft kick 50 ms later.

M6. Samples' own DC and loops.
- A user sample's DC is not removed (`UserLibrary.cpp` 545 to 549): it steps when the amp gates; user loops never get a crossfade (563 to 571); loop points under modulation move per sub-block and a position past the new end jumps back without the crossfade (`SampleGenerator.h` 398 to 407).
- Render: a user WAV with a 0.1 offset, short release; a loop end swept by an LFO.

M7. The voice restart without a fade under -80 dB.
- A voice whose amp is under 1e-4 is restarted with no steal fade (`v3/Voice.cpp` 12 and 119); the processors' output can exceed the generators' (Drive, resonance), so the cut can be above -80 dB at the output.
- Render: a ladder at high resonance and drive, a note restarted at the end of its release.

M8. Start values under the shortest attack.
- VA's Phase Rand (default 1) starts a saw or pulse away from zero, the pulse at +1; FM4 carriers on waves 3, 4, 7, 8 start at their negative average; all inside the 0.5 ms attack floor, so this is L1's question.

M9. The reported tail is short (`src/plugin/SynthAudioProcessor.cpp` 2213 to 2223 counts only the master slots).
- A host that stops processing a silent-looking instrument could cut releases, insert tails or an earlier sound's 5.5 s; whether any host does is untested.

M10. Grain on live input at a note's start reads unrecorded frames as 0 (`LiveBuffer.h` 97 to 100): grains with ratio above 1 or pitch spray cross from that silence into the first recorded frame.

M11. Drive's Tube curve and every DC blocker that starts from zero at a fresh note.
- The Tube's blocker is reset with the voice; the even harmonics' DC of a loud note passes for the blocker's 16 ms before it settles. Smaller than C4, the same kind.

## Checked and found sound

Voices and notes.
- The steal fade reaches 0 on its last sample and the new note starts from reset modules (`Voice.cpp` 111 to 157, 459 to 480); a start during a fade replaces the waiting note; the note starts at its event's sample, after the block's patch is read.
- Notes from silence: modules reset, values snapped, envelopes wait for the generators' latency (`Voice.cpp` 129 to 157, 536 to 541); generators that start from rest open the amp at once by design (D251).
- Release, sustain pedal, All Notes Off, arp on and off, play-mode change: through the envelopes (`Part.cpp` 358 to 363, 427 to 440, 776 to 779, 1094 to 1115).
- The early end of a released voice cuts under -100 dB after 100 ms of silence (`Voice.cpp` 483 to 492, 497 to 521).
- The arp's events stay inside the block, a note-off before a coincident note-on, gate-offs flushed when it is switched off or the host stops (`Arpeggiator.cpp` 252 to 280, 619 to 647).
- Unison voices keep their phases on a retrigger; polyphony or unison lowered lets the extra voices play out.
- Glide moves the pitch per sub-block, phase-continuous.

Envelopes and modulators.
- A release from any stage, a retrigger above the new peak (decays to it), a loop's attack from the sustain level, time and curve changes from the next segment only: no jumps (`Envelope.h` 131 to 139, 244 to 257, 284 to 295).
- Pressure and expression smoothed 10 ms with the real frame length; macros and Brightness 10 ms (but C19); host and knob values at one range per 10 ms; the global LFOs, chaos and the step sequencer given as one frame per sub-block.
- Chaos and drift are two cascaded one-poles, without corners.

Slots and processors.
- The 5 ms slot crossfade itself, both instances running, the old reset only after (but C2, C3); a retrigger keeps processor state.
- Ladder and SVF ramp cutoff and resonance per sample in the tan domain, Generator 3's FM per sample and clamped; the Ladder bounded by tanh in every stage with a -110 dB noise floor; the SVF's band limited and Q at most 40; the Comb at most 0.98 with a 2 tanh limit and a Hermite read with a ramped delay; Formant frequencies ramped; Folder and Drive gain and bias ramped with first-order antiderivative anti-aliasing.

Generators.
- VA sync and FM edges band-limited with exact timing; FM2 and FM4 index, ratios and feedback ramped, feedback bounded (1.5 rad); Wavetable position ramped, frames interpolated, factory and user tables free of DC; String strikes add without zeroing, 15 Hz DC blocker, loop gain under 1; Modal strikes add to the ringing state; Sample's 5 ms tail capture and 2 ms rise on a sounding restrike, seamless generated loops; grain windows start and end at 0; Chip's every step band-limited; the kicks' circuits solve their rest state, strikes do not zero them, exponentials clamped; the 808 kits' 5 ms fade when an instrument is shed; the TB-303's amp, release and accent through its 200 Hz de-clicker.

Effects and the mix.
- Insert type change and switch: 10 ms raised-cosine out, then in, the input faded too, memory cleared only at zero gain; so D423's "an effect switched off cuts its tail" is a 10 ms fade, heard as a cut, not a click (but C13).
- Delay time: an 80 ms slew with a Hermite read, so knob, sync and tempo changes glide like tape; feedback and mix smoothed 20 ms; feedback through tanh, flushed under 1e-7.
- Plate size and damping glide 20 ms, pre-delay 50 ms, no line resized; Chorus depth 20 ms and mix 4 ms (but C12); Compressor gain one-pole in dB, amount and mix smoothed; Pitch values smoothed, engine changes crossfade 20 ms, raised-cosine splices; Stutter 2 ms edges on every repeat; LoFi wow and flutter glide 50 ms, noise fades in 10 ms, crackle by design.
- The master gain and Master Boost smoothed 20 ms per sample; an earlier sound fades out linearly over 0.5 s per sample; the soft clip at 0.8 continuous in value and slope, nothing after it.
- Denormals: `ScopedNoDenormals` in `processBlock` (`src/plugin/SynthAudioProcessor.cpp` 594) and in each helper thread (`v3/AudioWorkers.cpp` 113); NaN and infinity scrubbed per stage, the stage then reset (a cut, after a fault already happened).

The host path and threads.
- The settings reach the audio thread through a sequence lock; slot type requests are atomic; the live tap is written by the audio thread only and never waits; a block longer than prepared is split, never grown.
- Preset load, load into one layer, the host's state restore: `BulkEdit` with `NewSoundScope`, so ringing notes keep their sound; sample-rate change and suspend go through `prepare` and `reset` while not processing.
- Latency is set in `prepare` only; the bounce only waits for samples and turns the helpers off, bit for bit.
- The D426 output DC blocker (working copy, not HEAD): made in `prepare`, reset only in `panic()` (after Stop's fade) and in the host's `reset()` (JUCE calls it from `setProcessing(false)`), run before the clip; neither steps the output.

## What the code cannot settle

- Every loudness above is computed from the code, not rendered; the sweep decides which are heard.
- Whether hosts send CC 120 or CC 123 at Stop (FL Studio's manual does not say for plugins).
- How much of the generators' list switches (L4) the player does on held notes, which decides their priority.
- The circuits' retuning steps (M4) depend on the wave-digital solver's stored waves; only a render can size them.
- Whether a 5 ms linear steal fade (M2) is enough on the bank's lowest basses.
- The design questions: a pitch slew on legato without glide (M3), a slope floor on short envelopes (L1), a gain slew on stepped modulators (L2): each changes many renders and is the user's choice.

## Proposed permanent tests: the engine never clicks on its own

Each renders through the engine at 48 kHz, blocks of 1, 32 and 512 where the block matters, and compares the event against a reference made the click-free way (a crossfade of two renders, or the same render with a slow ramp); the measure is the high band (above 3 kHz) of the millisecond at the event, against the same millisecond of the reference.
- A mono saw at 55 Hz through a 600 Hz ladder, a note restarting the voice in its release: no more than 6 dB over a fresh note from silence.
- The same in poly with a repeated key under the pedal, a mono arp with ratchets, and Donk's env2: the same limit.
- Each processor type, and each generator type, switched off and on and changed type on a held note: the residual against a 5 ms linear crossfade of the two steady renders under -80 dBFS.
- G1 switched off while G2 ring-, FM- or sync-combines from it: the same residual limit.
- A Folder at Symmetry 0.5 and a Drive Tube, a note from silence: the output's mean over the first 20 ms under 1 % of its peak.
- Solo, mute, level, pan and FX share of a layer toggled at blocks of 1, 32 and 512: the high band within 3 dB across the three block sizes and within 6 dB of a 20 ms fade.
- Stop, CC 120 and a fourth preset change within 0.5 s at blocks of 1, 32 and 512: the largest sample step no larger than the held wave's own largest step.
- A layer set empty while its insert plate rings: the output continuous (no step over the tail's own) at the block its voice ends, and when it plays again.
- Modal Tine with an LFO on Position and a two-octave bend near the top: no step over 1 % of its level.
- A user file ending at 0.5, replaced mid-note, and a user table arriving mid-note: no step over -40 dBFS.
- String legato an octave without glide, and a Pick Position sweep: no step over the wave's own.
- Chorus, phaser, compressor and delay mix and depth swept to 0 and back, and the delay mode switched with echoes ringing: no step over -60 dBFS against a smooth fade.
- An insert switched twice within 5 ms, and a gated Stutter replaced: the residual against two clean fades under -80 dBFS.
- Pump with a host loop of 15 beats and a division change: the gain's step per sample no larger than its designed curve's steepest.
- Flanger, plate modulation and rack Drive with a macro swept in 1 s: no sub-block-rate lines (3 kHz and harmonics) above -90 dBFS.
- Sustain moved during a decay: the envelope's largest step per sample no larger than its own segment's.
- An LFO with delay and fade on the VCA, a retriggered mono note, and a song-locked LFO across a host loop: the VCA's step per sample under 1/96 (1 ms full travel).
- A macro and Brightness end to end at blocks of 1 and 512: the cutoff's 10 to 90 % time within 20 % of each other.
- Key-up on a 110 Hz sine at release 0 and a note from silence at attack 0: the high band no more than 6 dB over a 2 ms raised-cosine edge.
- A square LFO and a step lane on the VCA: the gain's slope never over a 1 ms full travel.
- Every factory preset, the existing click detector with this paper's thresholds (prominence 20 dB, tail 15 dB, -90 dBFS above 3 kHz) plus a low-band check (a DC step over 1 % in the first 20 ms of a note).
