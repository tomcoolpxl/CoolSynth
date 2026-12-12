# Engine click fixes

Not built. It follows the review of D430 and D432, and the fixes already in the engine: env1's re-attack over a raised cosine (f772e7c), limited to climbs steeper than a 2 ms ramp (05465dc); the output's 5 Hz DC blocker (7830345); All Sound Off clearing it (3031e0e); FM4's blocker on every carrier (51faac6).
Decided in D430 (the rule: the engine never clicks or crackles on its own; a click may come only from a sound's own extreme settings) and D432 (the review measured, the user's picks, the lead's calls). They outrank everything here.
It rests on four papers in `docs/research/`: `engine-click-audit.md` (the audit, ids C, L and M), `engine-click-sweep.md` (the sweep), `engine-click-trial.md` (the trial) and `crackle-investigation.md`.
Read at engine 05465dc and CoolSynth df860c3. Paths are inside `external/coolsynth-engine/src/synth/` unless they start with `src/`, `tests/` or `build/`; line numbers are the engine's at 05465dc.
No parameter is added and no saved format changes.
Where something is not decided here, build the plainest thing that keeps the rule, mark it "GAP (click fixes)" and list it in the report.

## What it is for

A player never hears a click the sound did not ask for.
- A key struck again, a legato line, a slot switched, an effect turned to 0, a layer soloed, Stop pressed: each moves smoothly, at any host block size.
- What a sound's own extreme settings do (an attack of 0, a stepped source at full depth, an effect jumped across its range) stays the sound's.

Judged by: the permanent test "the engine never clicks on its own" passes at blocks of 1, 32 and 512; the sweep run again on the fixed engine finds no engine fault; every render that changed is listed with how much.

## What is settled

In, the user's pick (D432): the filter envelope and the third envelope climb back smoothly when a sounding note is struck again, only where the climb is steeper than a 2 ms ramp.
- The trial saw more detector flags with it in Rust Bass (9 to 10) and Euclid Pulse (16 to 20): traced before it lands (chunk "Envelope restarts").

In, the lead's call (D432): the pitch of a legato note without glide moves over 2 ms instead of in one sub-block.

Out (D432): any floor on the shortest attack and release (the user: "As it is"), and with it the audit's L1 and M8; a slew on gains driven by stepped modulators (L2).

By design, left alone (the sweep's lists and D432):
- Full-range jumps of effect settings, stepped sources at full depth, the stepped delay time, the reverb mix stepped from 0 (its empty tank), the soft clip, the Stutter's 2 ms edges and its repeated silence, the shortest envelope, LoFi's crackle and 4-bit dropouts, the Pump's corner at each beat.
- The Room's 15 ms fades while Size moves (C21, by design in the audit itself; see "Not decided").

Built already: the env1 re-attack and its limit (f772e7c, 05465dc; the builder's limit is done and committed), the output DC blocker, All Sound Off clearing it, FM4's blocker.

The rule for the rest (D432): every other engine fault of the audit and the sweep is fixed, the certain and the measured ones first.
- A "likely" or "to be measured" finding gets its test first; the fix goes in only if the test shows a step. A test that shows nothing stays as a permanent guard.

## Found out by the lead (2026-12-04, at engine 05465dc)

Every finding was opened at HEAD. Moved lines only: `Voice.cpp` one line down after line 44 (f772e7c's `setSmoothReattack`), `Envelope.h` by 4 to 16 lines, `Fm4Generator.h` one line up from 188 (51faac6), `EngineV3.cpp` by 2. Every other file the papers name is unchanged since 6f9527e.

No longer holds, or differs from the papers:
- C1: env1's part is built (f772e7c, 05465dc). The env2 and env3 part holds: `Envelope.h` 272 to 274 floor their restart at min(attack, 2 ms), so an attack of 0 restarts in one sample, and the raised cosine at 281 is env1's only (`Voice.cpp` 45).
- L4, FM4: the stale DC blocker that toggled with the wave is gone (51faac6). The average subtraction still switches with the wave (`Fm4Generator.h` 192, 304); the always-on blocker now drains that step over about 30 ms.
- M8: the VA pulse does not start at +1 at Phase Rand 1; it starts at +2(1-w) or -2w by its random phase (`VaGenerator.h` 314); +1 only at Rand 0 and width 50 %. The comment at 331 ("All four waves start at zero") is wrong for the pulse. Out with L1 anyway.
- C7: All Sound Off now resets the output blocker at its sample (3031e0e) but still cuts to exactly 0 in one sample. New at HEAD: the voices die at the event's sample, but the effects are cleared (`SoundUnit.cpp` 458 to 459) and the earlier sounds ended (`EngineV3.cpp` 363 to 371) at the block's first sample, before it.
- C6: the 3 ms fade is JUCE's `applyGainRamp`, whose last faded sample is still at 1/fade, so at a block of 1 the one sample passes at full gain; it runs after the engine's DC blocker and clip. Only the panel's Stop does this; the host's transport stop sends nothing at all (`src/plugin/SynthAudioProcessor.cpp` 786 to 788).
- C8: WP10's slot switches did not change it: `layerEmpty` (`Part.cpp` 1008 to 1017) reads only the types, so a layer with every slot switched off still renders and runs its inserts; C8 happens only when every slot's type is Off.
- C5: there is no mute of its own; "Muted" on the panel is the other layer's solo, -100 dB, which `gainsFor` (`SoundUnit.cpp` 224 to 232) turns into 0 at -60 dB and under.
- C13 is worse than the audit says: a change during a fade-in fades out the old type itself, not only its settings (`Inserts.h` 367, 474), and Grain, Room, Pitch and Stutter clear the incoming type at once (488 to 489, 513 to 514, 534 to 535, 550 to 551).
- L10: besides the wheel, aftertouch and expression also reach the effects raw (`Part.cpp` 648 to 649), and the pitch bend reaches the voices raw (`Voice.cpp` 596).
- M2: `Voice.h` 63 to 64 still says the steal fade is 1.5 ms; the constant is 5 ms (246).
- New at HEAD: a key struck again more softly, on an envelope already above the new peak, goes to the decay (`Envelope.h` 254 to 258), which has no floor; with decay 0 and velocity sensitivity the amp drops to the new level in one sample. In chunk "Envelope restarts" as a test first.

Where the papers disagree:
- C15, the flanger: the audit computes ticks near -30 dBFS at the block rate for a Depth sweep; the sweep found slow sweeps of every flanger setting clean (and a full-range Depth jump -66 dBFS, by design). Here it is a test first.
- C17, the LFO's delay restarting: the audit calls it loud on gain destinations; the sweep's "mono restart under an LFO's delay or fade" was clean (its destination is not given). The code is certain; the fix goes in, and its test uses the VCA.
- L3, L4, L8, L9: the sweep measured the combine amounts, the list settings, the plate's modulation and a global LFO restarting under a flanger clean, the first two only through an 800 Hz ladder. Each stays a test first, on an open sound.
- The DC limit at a note start: the audit asks the first 20 ms' mean under 1 % of the peak, the sweep under 2 %. The sweep measured a plain sine at under 2 % (the first 20 ms are not whole cycles), so 1 % would fail a sound with no fault; the test takes 2 %.
- The Tube sounds: the sweep names five takes; the bank text names seven with `curve=tube` (Tide Engine and Worn Sunset too).
- The Folder sounds: the sweep counts Folded Reese among them, but its committed Folder has Symmetry 0, so the note-start fix leaves it alone.
- The trial ran at engine 51faac6, before the output blocker and before env1's raised cosine. Its figures for env2 and env3 and for the pitch move will move a little on today's engine; each chunk measures again.
- The sweep's lines and the audit's for the Delay at mix 0 are the same code (`GlobalFxRack.cpp` 336 to 354); the audit's second cause, the mix snapping back (`GlobalDelay.cpp` 61 to 70), is real.

## Measuring what a chunk changes

Before the first chunk, build a renderer at the starting HEAD and keep it as the reference (`CoolSynthRender`, optimised Debug, rebuilt by target).
- Copy the trial's tools (`build/click-trial/tools/`: `sounds.py`, `render.py`, `measure.py`, `rank.py`, `summary.py`) to a folder of this batch, `build/click-fixes/`, and point `render.py` at two renderers, the reference and the chunk's, instead of the trial's bits.
- The sounds: the trial's 201 (`sounds.py`: the 139 factory sounds and the 62 kept Atelier takes) and Folded Reese (D428, D432), each in its own bank file.
- The phrase: `render.py`'s (four staccato notes, one key six times in sixteenths, six legato notes, one held note; 7 s and a 1 s tail, 48 kHz, blocks of 256, raw float), in each sound's register.
- The measure: `measure.py`'s change (the loudest 50 ms of the K-weighted third-octave difference against the sound's loudest 400 ms, in dB), with its low (below 150 Hz, for thumps), dc, balance and the click detector (`build/crackle/detect.py`) on both; `rank.py` takes the smaller of the figure with and without effects, as the trial did.
- Rough reading, the trial's: about -20 dB is a 1 dB change of that moment, near what a listener hears in a direct comparison; under -30 dB not expected to be heard.

For each chunk that changes renders: render all 202 with the chunk's renderer, measure against the previous chunk's renders, and write into the commit message every sound over -30 dB, the largest, and the detector's flags before and after.
- A chunk that should change no render proves it: all 202 renders the same bytes as before it.
- Keep every chunk's renders; the batch's measure at the end is against the reference.

## The chunks, in order

Each chunk is one build, its tests and one commit (an engine chunk: the engine's commit pushed first, then the pointer here with the docs).

Why this order, and what influences what:
- "Envelope restarts", "Pitch moves" and "LFO restarts" all act on a key that restarts a sounding voice (`Voice::retrigger`, `Voice.cpp` 160 to 179) and change the same notes of the same sounds (Slap String, Chip Bounce, Donk, Rust Bass among them). One at a time, each measured on top of the last, so each change has its own figure. The envelopes go first: their rule is the user's pick, and the two extra flags must be traced on a base that has nothing else new.
- "Controller smoothing" works in the same part of `Voice::renderSubBlock` (527 to 587) as the LFO restart, so it follows it.
- "Note-start DC" and "Bypass points" share `ShaperProcessors.h`; the one that changes renders goes first, the bit-for-bit one is checked against its renders.
- "Sample restrikes" and "Files arriving and leaving" share the Sample generator's strike, rise and tail (`SampleGenerator.h`); the measured, audible one goes first.
- "Slot switches" before "Lists and modes": a list or mode change is fixed by running the slot's crossfade between two instances of one type, which needs each instance to keep its own values.
- "Effects reaching zero", "Effect values without a ramp" and "Insert switching" before "Layer tails": an emptied layer's inserts must run on into silence and come to rest by fading, then clear; that needs the fade-to-zero pattern and a correct quiet test first.
- "Layer mix" before "Layer tails": both edit the same loop (`SoundUnit.cpp` 488 to 580).
- "Kill fades" after every effect and mix chunk: it wraps the whole output, replaces 3031e0e's reset point, and its test should see the final mix.
- "Unison phases" waits for a decision (see "Not decided") and may go anywhere once settled; "Modal" and "App and host" stand alone.
- "The bank-wide guard" and "The sweep again" come last.

### Envelope restarts

Built: engine 566bc8e and its pointer commit here; any restart of a sounding voice, not only an envelope above 1e-6 (the trial's rule left env2 at 0 under the pedal 7 dB over a fresh start).

The fault: a sounding voice restarted (mono and legato keys that do not overlap, the same key again in poly, arp steps and ratchets, Kit strikes) restarts env2 and env3 from where they are, over their own attack, so at attack 0 a filter or a level moves in one sample under a sounding wave (audit C1, the env2 and env3 half).

The place.
- `Part.cpp` 979 to 985 (mono, unison, legato over a gap) and 833 to 842 (poly, the same key again) call `Voice::retrigger` (`Voice.cpp` 160 to 179), whose `startEnvelopes` (225 to 230) calls `Envelope::noteOn` (`Envelope.h` 116 to 134), `startAttack(true)` at 133.
- `startAttack`, 252 to 282: the restrike floor min(attack, 2 ms) at 272 to 274, the raised cosine at 281 for env1 only (`smoothReattack`, set at `Voice.cpp` 45).
- `Voice::strikeKit` (181 to 197) goes through the same `retrigger`.

The smallest fix, the trial's bit 8 (`build/click-trial/src/external/coolsynth-engine/src/synth/v3/Envelope.h`, `applySlopeFloor`, marked TRIAL).
- For env2 and env3, a restart from a sounding level (`restrike && value > kSilent`) whose curve over the climb is steeper at its steepest than a straight 2 ms ramp over the same climb (`climbsSteeperThanFloor`, 286 to 295) becomes a raised cosine (`segmentRaisedCosine`, 236 to 237) of its own length or 2 ms, whichever is longer.
- A slower climb keeps its curve, sample for sample. Notes from silence, loops (`endDecay` calls `startAttack()` without restrike) and the global envelope are untouched.
- env1 keeps 05465dc's rule, the raised cosine at its own length: its 0.5 ms attack floor (`Voice.cpp` 419 to 421) already keeps a restart above one sample, and lengthening it would be the attack floor the user turned down.
- Set the env2 and env3 flag beside env1's at `Voice.cpp` 45.

A second fault in the same file, certain (C16): a sustain moved during the decay steps the envelope.
- `Envelope.h` 172 to 178: the decay steps toward `sustainLevel()` read live, so a new sustain moves the value at once by the change times the segment's progress; the sustain stage follows with its 5 ms one-pole (181 to 182, coefficient at 53).
- Fix: the decay keeps the target it started with (taken in `startDecay`, 310); at the decay's end the sustain stage's 5 ms one-pole follows any new value. All four envelopes share the class.

Tests first in this chunk (the restart path), each fixed only if its test shows a step.
- A softer key struck again (found at HEAD): env1 at velocity sensitivity 1, decay 0, sustain 1; a key at 127 then the same key at 40 while it sounds. If the drop steps, it takes the same floor rule as the climb.
- M5, the Kit voice: a strike retargets the pitch, restarts the LFOs and re-attacks env1 for every instrument still ringing in the voice (`Voice.cpp` 181 to 197, 160 to 179). A kit with env1 velocity 1 and sustain 0.5: a loud open hat, then a soft kick 50 ms later; the hat's level step at the kick. The factory 808 Kit (env1 sustain 1, velocity 0) cannot show it. If it steps, the fix is a design question (see "Not decided").
- M7: a voice under 1e-4 is restarted with no steal fade (`Voice.cpp` 12, 120), though the processors can make its output louder than its amp. A ladder at full resonance and drive 24, a note restarted at the very end of its release: the output step at the restart under -80 dBFS. Over it, the test for "sounding" reads the voice's output, not env1.

Before it lands: trace the extra flags.
- The trial's renderer is still there (`build/click-trial/render_trial.exe`, `COOLSYNTH_CLICK_TRIAL=0` and `8`); render Rust Bass and Euclid Pulse's phrases both ways, run `detect.py` and `build/crackle/label.py`, and name for each added flag the note and envelope it follows and its loudness above 3 kHz.
- Then the same with this chunk's renderer.
- It lands when every added flag is the sound's own transient moved in time (an opened filter now meeting a saw edge a little later, the fold's drive meeting a peak), no louder above 3 kHz than the loudest flag the sound had before. Otherwise the lead decides before it lands.

What it changes in renders: only notes that restart a sounding voice, in sounds with an env2 or env3 climb shorter than about 5 ms (the default curve -0.3 starts at 2.6 times its mean slope).
- The trial: 48 sounds, 6 over -20 dB. Comb Clav -13.2 dB (the repeated key's band-pass sweep), Ember Clav -14.0, Donk -14.4, Rust Bass -17.0 (env3 on the fold's drive), Basic Arp -17.9, Spiral FM -18.2 (-3.6 with its pitch-shift effect, which answers any change).
- The bank text has 54 env2 or env3 attacks under 2 ms in 46 sounds; the measure names the ones that change.
- C16, the softer key and M7: no bank render (no route reaches a sustain; the phrase's keys alternate 100 and 80 on env1s that are mostly velocity 0).

The test (see the permanent test for measures and limits): the restart cases with env2 on a cutoff and env3 on a level; sustain moved during a decay; the softer key; the Kit hat and kick; the restarted ringing ladder.

### Pitch moves

Built: engine d103e0a and its pointer commit here; the sound's own glide still steps once a 32-sample sub-block at host blocks of 32 and over (TODO 48).

The fault: a legato note without glide, and a mono restart without glide, move the pitch in one sub-block; the oscillators keep their phase, so a sine's slope turns a corner (M3; Pure Sub's tick; the sweep: -60 dBFS above 3 kHz at a two-octave jump on a -27 dBFS sine, FM2 -50, the Folder -44, String with its click excitation -42, Modal -72).

The place.
- Legato: `Part.cpp` 982 to 983 call `Voice::legato` (`Voice.cpp` 232 to 251), `retarget` at 248. A mono restart: `retrigger`, `retarget` at 177.
- `retarget`, 344 to 350: `if (! glide) currentPitch = targetPitch;`. `advancePitch` (815 to 830) also snaps when glide is 0.
- The pitch is read once per sub-block (596 to 598, 680), 32 voice samples (`Voice.h` 245), 0.33 ms at a 48 kHz host (voices at twice the rate below 70 kHz, `Part.h` 121).

The smallest fix, the trial's bit 1 (`Voice.cpp` and `Voice.h` of the trial copy, marked TRIAL).
- A pitch jump on a sounding voice with no glide slides linearly in semitones over 2 ms.
- While it slides, the sub-block is cut to 4 voice samples, so the pitch steps every 4 samples instead of every 32; the cut ends with the slide.
- A note from silence starts at its pitch, as now (`beginNote` clears the slide).
- The 2 ms: no synth sets a minimum for this; it follows the envelope rule and the JUCE forum's 64-sample crossfade for note-change pops (the trial's sources).
- Scope: the trial slid every pitch jump on a sounding voice, legato and mono restarts both, and its figures are for that; D432 names legato. The paper keeps the trial's scope (see "Not decided").

String's pick point, certain (C11), in this chunk because both change Slap String's legato notes.
- `StringGenerator.h` 157 sets the pick tap's offset once per sub-block, read at 211; the delay beside it is ramped per sample (170, 182).
- Fix: ramp the tap offset per sample with the delay's own step. Static notes stay bit for bit.

What it changes in renders: legato and mono notes without glide that land on a sounding voice.
- The trial: 16 sounds, 3 over -20 dB. Slap String -12.9 dB (each legato note re-plucks; the slide changes the pluck a little), Chip Bounce -18.4, Boss Bass -18.9, Donk and FM Knock -20.2; Pure Sub's legato ticks go (3 flags fewer, at -39 dB).
- The tap ramp adds the String sounds under a pitch move, a bend or a vibrato: Frozen Pluck, Harp String (factory); Tremolo Garden, Dulcimer Rain, Comb Clav, Hollow Bloom, Slap String, Wire Hymn, Tape Bloom (Atelier).

The test: legato two octaves without glide on a sine; String legato an octave and a fast Pick Position sweep.

### LFO restarts

Built: engine a949aa4 and its pointer commit here; C17 and C18 stepped and are fixed, L9 showed nothing and stays a guard; the test loops 4 beats, as 15 beats are 10 whole cycles of a dotted quarter.

The fault (C17, certain): an LFO's delay and fade start again whenever a sounding voice restarts, with retrigger off too, so the LFO's whole contribution drops to 0 at once; with retrigger on its phase also jumps to the start phase.

The place.
- `Lfo.h` 118 to 135: `sinceRestart = 0.0` at 120 on every restart; the phase reset at 123 only with retrigger or one-shot; the depth is 0 in the delay and ramps through the fade (162 to 169).
- `Voice.cpp` 170 sets `lfoRestartPending` in `retrigger`; 527 to 532 restart both voice LFOs.

The smallest fix, the audit's.
- Retrigger off: a restart of a sounding voice leaves the delay, the fade and the phase where they are.
- Retrigger on: the phase and the delay restart as the sound sets them, but the LFO's contribution falls from where it is to 0 over 5 ms instead of at once.
- A note from silence: as now.
- The reading of retrigger on is the lead's to confirm (see "Not decided").

A song-locked phase at a transport jump (C18, certain), in the same file.
- `Lfo.h` 151 to 160: a synced LFO with retrigger off takes its phase from the song position, so a loop or a locate jumps it (a dotted-quarter LFO over a 4-bar loop by a third of a cycle each pass).
- Fix: when the locked phase is not where the last block's advance put it, the LFO's output slews from its old value to the new one over 5 ms.
- The step sequencer locked the same way (`GlobalModulators.h` 59 to 61) keeps its step at a loop: musically expected (the audit).

A test first (L9): the first note after silence restarts the global LFOs and, with retrigger, the step sequencer (`Part.cpp` 706 to 714) while the last phrase's effect tails still sound, and the effect routes follow them over one host block (`SoundUnit.cpp` 517 to 526).
- A global LFO square on a flanger's depth, a phrase, its echoes, the next phrase; the sweep found this clean. If it steps, a global LFO whose routes reach an effect that still sounds restarts into the same 5 ms fall as C17.
- The routes' block-long ramp itself stays (see "Layer mix" for why).

What it changes in renders: the 19 sounds with an LFO delay or fade, at keys that restart a sounding voice.
- Coin Pulse and SCC Lead (factory); Hollow Bloom, Glass Throat, Table Singer, Two Mouths, Folded Voice, Chip Choir Lead, Arcade Choir, Game Boy Halo, Pressure Sync, FM Scream, Vowel Scream, Comb Whistle, Vowel Whistle, Cello Undertow, Growl Undertow, Vowel Brass, Quill Tines (Atelier).
- Every one has retrigger on and the LFO on pitch, a delayed vibrato: its depth now leaves over 5 ms at a restart instead of in one step. Expected small; measured.
- C18: none (the renderer has no transport).

The test: an LFO with delay and fade on the VCA, retrigger off and on, a mono restart; a song-locked sine on the VCA across a host loop of 15 beats.

### Controller smoothing

Built: engine 24aa5aa and its pointer commit here; the bend showed nothing (7-bit as smooth as 14-bit) and stays raw, aftertouch and the pedal to the effects stepped and go through the part's one-pole with the wheel.

The fault (the sweep, L10): the mod wheel reaches the voices and the effects as its raw 7-bit value, while the expression pedal and pressure are smoothed over 10 ms; the wheel on a level or a pan steps 127 times in a sweep and flags at a jump (-68 dBFS on level, -59 on pan, where the pedal gives -98 and -79).

The place.
- `Part.cpp` 690 to 692 and 739 to 742 put the raw wheel into `globals.sources`; `Voice.cpp` 559 to 561 reads it raw for LFO 1's depth and the matrix reads it raw (547); it is not one of `trackedGlobalSources` (`Voice.h` 141 to 145).
- The effects: `Part.cpp` 646, raw, with only the routes' block ramp.
- The pressure smoother to reuse: `Voice.cpp` 570 to 587 (the one-pole at 582 to 584), its time `Voice.h` 294 (10 ms), its state 396 to 398, primed at `Voice.cpp` 90 and 135 to 136.

The smallest fix: the wheel joins the tracked sources through the same 10 ms one-pole in each voice, primed at a note's start like pressure; for the effects, through a part-level 10 ms one-pole beside the macros' (`Part.cpp` 609, 628 to 633).

A second fault, certain (C19): the macros' and Brightness's 10 ms smoothing is computed for a full 32-sample frame (`Part.cpp` 609) and applied to every frame (631, 636), though a frame can be shorter (617); at a block of 1 it becomes 0.6 ms and Brightness loses its D261 anti-click.
- Fix: the coefficient from each frame's own length, as `Voice.cpp` 582 does.

Tests first here.
- The pitch bend (L10, M3's second half): raw in the voices (`Voice.cpp` 596) and as a source; a 7-bit bend at 12 semitones steps 0.19 semitone a message. A bend in 7-bit and in 14-bit steps on a held sine. If the 7-bit bend is louder above 3 kHz, the bend through the same 10 ms one-pole.
- Aftertouch and expression to the effects (`Part.cpp` 648 to 649), raw: each jumped on an effect route. If they step, the same part-level one-pole.

What it changes in renders: only where the wheel moves (43 sounds route it: Neuro Growl, Wobble, Square Grit, Wheel Stutter in the factory bank, 39 Atelier takes), and in the last bits where a macro moves across a short frame. A static render stays bit for bit (the smoother is primed).

The test: the wheel jumped and swept on a level route against the pedal; a macro and Brightness end to end at blocks of 1 and 512; the bend; pressure stepped 0 to 127 on a level route.

### Note-start DC

The fault (the sweep, C4, M11): a Folder with any Symmetry, or a Drive on the Tube curve, puts its DC into the first 20 ms of every fresh note, a low thump: on a 220 Hz sine the first 20 ms' mean is 11 % of the peak through Folder drive 6, Symmetry 0.5, and -12 % through Tube drive 24; a plain sine under 2 %. The output's 5 Hz blocker passes it.

The place.
- Every fresh note resets the processors (`Voice.cpp` `restartModules`, 99 to 110, from 132); the amp comes after them (772).
- The Folder: `ShaperProcessors.h` `reset` 126 to 131 zeroes `previousU` and its DC blocker; the first block primes gain and bias (140 to 145); the fold and the blocker 173 to 190 (186); 10 Hz, 15.9 ms (122).
- The Tube: its blocker 341 to 347, the same 10 Hz (233), zeroed in `reset` (237 to 242). Its DC depends on the signal's level (`shape(tube, 0) = 0`, 253), so no priming can settle it.

The smallest fix.
- The Folder: in the `if (! primed)` block, set `previousU` to the bias and the blocker's input memory to the fold of the bias (its output memory 0), both channels, so the blocker starts settled on the bias. Exact for the bias alone; the folded wave's own DC passes as the Tube's does, so if the test still fails, the Folder takes the Tube's fix too.
- The Tube: at a fresh note its blocker starts at a higher corner and glides down to 10 Hz, so it settles fast while the amp opens and then leaves the low end as now (a smaller coefficient at start-up, a larger one once most of the DC is out: Knowles' application note AN19, which warns that switching between the two can glitch; hence a glide, not a switch). Proposed: 50 Hz (3.2 ms) gliding exponentially to 10 Hz over 20 ms; a one-pole of 3.2 ms leaves about 12 % times 3.2/20, 1.9 %, of the sweep's DC as the first 20 ms' mean. The builder takes the lowest start corner that passes.
- Only at a fresh note: a key struck again keeps the state, as now.

What it changes in renders: the first 20 to 50 ms of every fresh note, in these sounds (from the bank text):
- Folder with Symmetry above 0: Rust Bass (factory, 0.15); Reed Bark, Folded Voice, Growl Undertow, Folded Wood (Atelier, 0.1). Folded Reese, in the sweep's list, has Symmetry 0 in its committed text (`briefs-takes-2026-12-04.csbank` 1898 and after) and does not change.
- Tube: Neuro Growl, Buzz Drop (factory); Tide Engine, Tine Weather, Taped Grand, Table Reese, Pressure Sync, FM Scream, Worn Sunset (Atelier).
- The Tube's fast settle also thins the lowest notes' first few milliseconds a little; the measure's low column shows how much.
- A Folder at Symmetry 0 and every Drive curve but Tube: bit for bit.

The test: a 220 Hz sine from silence through Folder drive 6, Symmetry 0.5, and through Tube drive 24.

Built: engine bfbe1af and its pointer commit here; the 50 Hz glide on the output left -6.4 % (Tube) and -7.7 % (Folder) and thinned a 55 Hz note's start, so the fast corner (100 Hz, held 10 ms, 40 ms down) follows only the curve's even part, the odd part's DC at 10 Hz as before; the test holds them within 2 % of a fold with no DC through the same blocker, whose own start is -1.7 % (TODO 48).

Built again (TODO 49, engine 07cafa6): a hard-driven Folder began with a pulse up to 5.4 times the note's body; the Folder's blocker now takes out a running mean of the even part over the fresh note's first 20 ms, each sample weighted by the cube of its age, then runs as the plain 10 Hz blocker (the Tube as built). Over drive 0 to 30, every Symmetry, three sources alone and into a ladder: the worst mean 53.4 to 13.5 %, the worst pulse 5.39 to 1.66 times; drive 18 and 24 at Symmetry 1 into the ladder rose from 4.4 and 9.6 % to 13.3 and 13.5 % as their pulses fell from 1.47 and 2.93 to 1.12 and 1.16, the best trade found.

### Bypass points

The fault (the sweep, L5): LoFi Bandwidth and the Drive processor's Tone switch their low-pass out at 0.999 and bring it back from the state it had when it stopped: -47 to -56 dBFS (LoFi) and -68 dBFS (Drive) above 3 kHz at each crossing.

The place.
- `LoFi.h` 141 (`filtering = bandwidth < 0.999f`), its state frozen while off (218 to 226).
- `ShaperProcessors.h` 276 (`toneOn = toneAmount < 0.999f`), `ch.tone` frozen (348 to 353).

The smallest fix: while bypassed, the filter's state follows its input, as a settled low-pass at its top would, so it comes back settled. Bit for bit until the point is crossed.

Tests first, the same kind (L5), fixed the same way where they step:
- Noise Tone (`NoiseGenerator.h` 133, 194 to 199). Its default is 1.0, so a default Noise runs bypassed: the tracking must leave its output untouched.
- Kick Tone (`KickGenerator.h` 167, 287 to 288).
- LoFi Rate's held sample at the top (`LoFi.h` 151, 227 to 232).
- The plate's Low Cut at 20.5 Hz (`PlateReverb.h` 179 to 184).

What it changes in renders: Metal Hit at Macro 1's very top (Drive Tone 0.8 plus 0.2), where the step goes. Buzz Drop also routes to a Drive Tone; the sweep found only Metal Hit reaching the top. Every other render bit for bit.

The test: LoFi Bandwidth and Drive Tone moved by a 2 Hz sine across 0.999; Noise Tone from 0.9 to 1.0.

Built: engine f0466de and its pointer commit here; the state following took the crossing from -42 to -71 dBFS (Drive) and -38 to -76 (LoFi), the 20 kHz low-pass against none was a step of its own, so the low-pass also fades over 2 ms at the point (-102 and -107, as held); the Kick's Tone (Modern, 909) stepped and takes the same; Noise Tone, LoFi Rate and the plate's Low Cut showed none.

### Sample restrikes

The fault (the sweep): a Sample voice struck again while it sounds keeps its first note's velocity, for its level and for its velocity layer: velocity 30 then 127 on the same key comes back at -48.8 dBFS on the grand, where a fresh 127 is -23.5.

The place.
- `Voice.cpp` 173 to 176 strike every generator with the new velocity; `Module.h` 441 to 450 fall back at 447 to 448 to a `strike()` without one.
- `SampleGenerator.h` 245: only `strike()`; `noteVelocity` is set only in `noteOn` (233) and read at 508 (kits and slices), 542 (the zone's velocity layer, `SampleLibrary.cpp` 162 to 189) and 543 (the gain).
- Only Sample is affected: String, Modal and Chip ignore velocity; Kick, TB-303 and the three 808s take `strike(velocity)`.

The smallest fix: `strike(float velocity)` in the Sample generator sets `noteVelocity`, so the next start picks that velocity's zone and gain.

A test first (L6): a finished one-shot struck again starts with no 2 ms rise, because `riseLength` is set only in `captureTail` (468; cleared at 226) and a finished sample skips it (364, 495); with Start above 0 the step is the sample's value there.
- A one-shot sample, Start 0.3, played to its end, then the key again while env1 still releases. If it steps, arm the rise (`riseSeconds`, 186) on every restrike that may sound.

What it changes in renders: every Sample sound on a key struck again while it sounds (a repeated key in its release or under the pedal, any new key in mono, legato over gaps); the note now plays at its own velocity and from its own velocity layer.
- 50 sounds: Granular Sky, Steinway Grand, Yamaha Upright, Old Upright, Flemish Harpsichord, Italian Harpsichord, FM Keys, Violins, Violas, Cellos, Double Bass, Solo Violin, Folk Harp, Dan Tranh, Kalimba, Horn, Trumpet, Tuba, Trombone, Old Trombone, Flute, Clarinet, Bassoon, Saxello, Tenor Sax, Recorders, Ocarina, Harmonica, Didgeridoo, Pipe Organ, Renaissance Organ, Marimba, Vibraphone, Xylophone, Balafon, Glockenspiel, Tubular Bells, Tubular Glock, Hand Chimes, Wine Glasses, Timpani, Bowed Haze (factory); Mandola Haze, Taped Grand, Mallet Clocks, Cello Undertow, Growl Undertow, Sympathetic Ghost, Cartridge Balafon (Atelier).
- The trial's phrase alternates velocities 100 and 80 on the repeated key, so the measure sees it. Expected the largest level change of the batch on repeated keys.
- CoolSynth's "repeated key on a sampled instrument" click test (`tests/ClickDetectorTests.cpp` 546 and after) plays struck-again keys: run it; a level it reads may move.

The test: velocity 30, then the same key at 127 in its release; the finished one-shot struck again.

Built: engine 6819fc1 and its pointer commit here; struck again at 127 after 30 comes at -18.1 dBFS as a fresh 127 (-24.1 before); the finished one-shot stepped (0.064 against the wave's own 0.0043) and now rises over 2 ms; 45 sounds change, the phrase's velocity-80 restrikes 2 to 6 dB softer, as the paper expected; of its list, Flemish and Italian Harpsichord, Granular Sky, Pipe Organ and Renaissance Organ render the same bytes, and Fizz Melody (a Sample slot of violins, not on the list) changes.

### Files arriving and leaving

The faults (C10, certain).
- A one-shot recording stops at its last frame with no fade (`SampleGenerator.h` 699 to 704), where the generated sources fade 10 ms (`endFadeFrames`, 73; 411 to 413) and slices 4 ms (663 to 673).
- A user file replaced or released under a sounding note: the zone goes to none at once (551 to 556).
- A user wavetable that finishes loading during a held note appears at full level, and one that leaves goes silent at once (`WavetableGenerator.h` 103 to 104, 170 to 175).
- The Grain slot kills every grain on a source change (`GrainGenerator.h` 140 to 146; the live and sample switch likewise, 129 to 135 and 242 to 248).

The smallest fixes.
- A one-shot ending while it sounds fades over the generated sources' 10 ms, in source frames.
- A file replaced or released keeps the old file while it sounds and fades it through `captureTail` (426 to 470, 5 ms); the builder checks that the old file's memory is not freed under it.
- A wavetable fades in over 5 ms from silent to loaded, and out over 5 ms when it leaves.
- Grains fade over 5 ms on a source change instead of stopping.

Tests first (L6, M6, M10).
- Grain on a user source wraps at the file's end (`GrainGenerator.h` 215 to 216, `UserLibrary.h` 69): a grain across the end.
- Frozen live input crosses the ring's seam (`GrainGenerator.h` 268, only 4 frames ahead): freeze at a small Position.
- The Sample Source switched mid-note (259, 272, 563).
- Loop points under modulation (356 to 357, 398 to 407): a loop end swept by an LFO.
- Grain on live input at a note's start reads unrecorded frames as 0 (`LiveBuffer.h` 97 to 100).
- A user sample's DC (`UserLibrary.cpp` 545 to 549) and user loops with no crossfade (563 to 571, `loopFade` 0 in `SampleLibrary.h` 58): tested, but their fixes change how a user's own file plays (see "Not decided").

What it changes in renders: the last 10 ms of factory one-shot zones that end above silence (the audit says most end near it; the builder lists those that do not, from the zones' last 10 ms over -60 dBFS); the rest happens in no bank render.

The test: a user file ending at 0.5 played one-shot to its end; the slot's file changed mid-note; a large user table loaded with a key held; a Grain source changed mid-note.

Built: engine 9a4e3c9 and its pointer commit here; the four faults stepped 8 to 25 times the sound's own and now stay within it (a table's arrival tested as the slot naming a loaded table over a missing one, which the generator sees the same way); of the tests first, all but the user's offset and loop stepped and are fixed (the grain form's ends fade 10 ms, frozen grains start no nearer than they read, the live recording rises 2 ms, a Source change fades the old out, loop points hold through their crossfade); in the bank 9 sounds change: 7 live clouds (Vocal Mask -24.5 dB the most), the one-shot end only Xylophone and Kalimba (-113, -140); 90 of 1324 factory one-shot zones end above -60 dBFS, the loudest -47.3.

### Modal

The fault (C9, certain): Modal's ringing partials change level in one sample.
- The weights are applied at the excitation (`ModalGenerator.h` 178), but the norm is applied to the ringing output (201, `ring[now] = sum * norm`) and recomputed whenever material, damping, position or pitch changes (258 to 264), so any such change re-levels the whole ringing bar at once (+10.5 % in the audit's two-partial Tine).
- A partial crossing 20 kHz or 0.45 of the rate is zeroed on the next sample (271 to 276; the comment says within a millisecond) and leaves the energy sum (260 to 262), so the norm steps for the others too.

The smallest fix: the norm applied at the excitation with the weights, so a change reaches only the next strike; a partial leaving the band decays with a 1 ms time constant (its radius) instead of being zeroed.

What it changes in renders: static notes by rounding only (about 1e-7, the audit). A ringing bar whose position, material, damping or pitch moves no longer jumps in level.
- 14 sounds route to a Modal value: Dusty Mallet, Kalimba, Marimba (factory); Tremolo Garden, Dulcimer Rain, Bending Bowls, Rolling Tines, Tine Weather, Melting Carillon, Folded Wood, Tin Lantern, Bells Over Reeds, Choir Bellows, Octave Wake (Atelier); and any Modal note under a vibrato, bend or glide.

The test: Modal Tine on a high note with an LFO on Position; a bend up two octaves near the top.

Built: engine ae986ce and its pointer commit here; the claims held at engine HEAD (the lines now 201, 253 to 264 and 270 to 276); tested as a step rather than an LFO, the worst case: Position 0.3 to 0.45 on a ringing C6 re-levelled it -1.10 dB, a partial leaving the band 0.87 dB, both 0.00 after; in the bank 15 sounds change, the 14 above and Chip Bounce (its bar bends with a pitch envelope); not by rounding only: Rolling Tines and Melting Carillon slide their material while the bar rings and now keep the strike's level instead of following the slide, Rolling Tines 0.2 dB louder over its phrase, Melting Carillon's loudest 400 ms 0.12 dB louder dry and 0.63 through its echo.

### Slot switches

The fault (C2, certain): during a slot's 5 ms type crossfade, the module fading out is given the new type's values.
- `Voice.cpp` 671 and 752 build the sub-block's values with the active type's descriptor; `Module.h` 452 to 484 run both instances with the same values (467 to 468); `applyPendingType` (509 to 536) makes the new type active at 534; `run` clamps to each module's own ranges (538 to 547).
- Off has no parameters (`OffModules.h` 14, 38), so `buildSlotParams` writes 0 for all twelve (`Modulation.h` 239 to 242): switching a slot off (WP10's lamp, D415) feeds the old module every value at its minimum for 5 ms. A Drive at 24 dB on a 0.5 sine: about 0.4 of a step.
- Also at HEAD: the values are built before `applyPendingType`, so the new module's first sub-block gets the old type's mapping; and the slot's values are not snapped on a type change (`Voice.cpp` 361 to 369 snap only choices), so they glide 10 ms from the old type's.

The fault (C3, certain): a generator's combine input is cut when the generator before it changes type or is switched off.
- `Module.h` 316 to 325: `link()` is the active instance's only; Off's link is empty (`OffModules.h` 23); `Voice.cpp` 695 to 697 take it as the next slot's input, and 759 as the processors' modulator.

The smallest fixes.
- The slot keeps the last values it gave each instance and replays them to the instance fading out; the incoming instance gets values built with its own type's descriptor from its first sub-block (`descriptorFor`, `Module.h` 254, already used for a switched-off slot's tap at `Voice.cpp` 675 to 676 and 756 to 757).
- While a generator slot fades, its link is both instances' links weighted by their fade gains (a link buffer for the outgoing instance).

In the same code, VA's FM (L3, certain in the code): `fmPrevious` stays stale while FM is off (`VaGenerator.h` 152 to 158; reset only in `drawPhases`, 650), so switching FM back on jumps the phase. Fix: `fmPrevious = fmNow` when FM comes on.

Tests first (L3): the combine mode switched on a held note (`Voice.cpp` 681, 695; the mode is not smoothed) and the combine amount under a square LFO on an open sound (held per sub-block: `Modulation.h` 150, 181, 255; VA 129, FM2 126, FM4 264). If they step: a per-slot combine wet ramped over 5 ms, the amount interpolated per sample.

What it changes in renders: none of the bank (a switch or a type change comes only from the panel or the host); bit for bit.

The test: every generator and processor type switched off, on and to another type on a held note; G1 switched off while G2 ring-, AM-, FM- or sync-combines from it; the combine mode switched mid-note.

Built: engine 5ef9dfc and its pointer commit here; a slot switched off now gives exactly the slot's crossfade of the two steady sounds (the residual was -16 to -79 dBFS in 19 types, now none); a type change, 11 to 34 dB over the crossfade above 3 kHz before, is within 1 dB of it, Ladder to SVF aside (a fresh SVF from rest, -96.9 dBFS, under the crackle paper's -90 floor); G1 cut under a ring or AM link (-18.5 and -24.5 dBFS) is exact; a combine mode switched (41.7 dB over) fades its amount out and in over 5 ms; the amount ramps per sample in every generator (the line under a 20 Hz LFO -70.6 dBFS, now -114.0), from where it is when the mode has just changed; the slot's crossfade is now a raised cosine, the inserts' (D171): the linear one's corner let a fresh filter's start through; a change to Modal strikes its bar and is measured against that strike; no bank sound changes.

### Lists and modes

Tests first (L4, L5's mode switches): each on an open sound, since the sweep measured them only through an 800 Hz ladder.
- VA unison count (`VaGenerator.h` 610 to 642; phases 264 to 265, 178 to 183; norm 634): new copies enter at full gain with stale phases.
- FM4 algorithm and wave (`Fm4Generator.h` 183 to 184, 187 to 193, 289, 300 to 307).
- Wavetable table and unison (`WavetableGenerator.h` 101, 108, 110, 118, 134).
- Noise Kind (`NoiseGenerator.h` 122, 157 to 181: brown, pink and band state stale).
- Chip's output, Chip or Clean (`ChipGenerator.h` 227 to 233, 773 to 793; its filters cleared only in `reset`, 110).
- Kick Model (`KickGenerator.h` 143, 186 to 191, 237 to 272).
- Ladder mode (`LadderProcessor.h` 123), SVF mode and character (`SvfProcessor.h` 123, 132; the path switch at 156 and 179), Comb polarity (`ResonatorProcessors.h` 210 to 211), the Drive's curve switched to Tube with a stale blocker (`ShaperProcessors.h` 271, 341 to 347).

The fix where one steps: the slot's own 5 ms type crossfade run for the change, between two instances of the same type, the old settings fading out and the new in (it needs "Slot switches"' per-instance values).

What it changes in renders: only where one of these moves under a note; the builder checks the bank for a route to any of them and lists it.

Built: in the same commits; VA and Wavetable unison, FM4's waves, Ladder mode, SVF mode and character and the Drive's curve stepped (9 to 45 dB over the crossfade above 3 kHz) and now crossfade, FM4 and SVF going on from the old instance's state (`continueFrom`); the Kick's model fades the ringing kick out, the new model from the next strike; Comb polarity glides through 0 in the comb over 5 ms, as a crossfade into a flipped loop still stepped; FM4's algorithm, Wavetable's table, Noise's kind and Chip's output showed no step and change at once; FM4's wave leaves the new wave's DC to its 5 Hz blocker (D426), 17 dB under the sound below 150 Hz, as at a note start (D437); none of them takes a route, so no bank sound changes.

### Values held per sub-block

Tests first (M1): values each generator and processor holds for a whole sub-block (0.33 ms), with no ramp.
- Pan in every generator (VA 127 and 630, Sample 374 to 375, FM2 123 to 124, FM4 262 to 263, the 808s near 197 to 206, the rest as the audit lists); VA shape and width (111), unison (112), detune, spread and mix (615 to 617), sub (126); TB-303 resonance (`Tb303Generator.h` 368, 230 to 233).
- Ladder bass, drive and leak (`LadderProcessor.h` 126 to 128, 149); SVF drive (`SvfProcessor.h` 139 to 142); Formant resonance and mix (`ResonatorProcessors.h` 90 to 95); Comb feedback, damping and mix (211 to 214); Drive tone and mix (`ShaperProcessors.h` 274 to 279); Folder mix (139); Crusher mix (69).
- The sweep found smooth sources at full depth clean on cutoff, level, pan and pitch, and VA shape and width clean through the ladder.

The test: a 20 Hz sine LFO at full depth on each, an open sound; no line at the sub-block rate (3 kHz at a 96 kHz voice rate) and its multiples above -90 dBFS, against the same render with that value ramped per sample.

The fix where one shows: a linear ramp across the sub-block, primed, as the Ladder's cutoff (`LadderProcessor.h` 122, 130 to 139, 159 to 176). Bit for bit when static.

Built: engine a31238f and its pointer commit here; tested on every modulatable value of every generator and processor and the pan, under a 20 Hz LFO, the band above 3 kHz at a host block of 64 against a block of 1 (within 3 dB, or under -90 dBFS); the pan stepped in every generator (VA -57.1 dBFS, now -101.0; the voice's pan the same) and ramps per sample, the VA's copies and sub with it; VA Sub -55.9 to -80.2, the Kick's Tone -86.1 to -107.7 (the 808's VR5 every 8 samples, its circuit analysing again at each change), the 808 drums' BD Level -55.6 to -76.1 (VR4 every 2 samples: every 8 still stepped 8 dB over a block of 1), Ladder Bass and Leak, SVF Drive, Folder Mix, Drive Tone and Mix, Formant Resonance and Mix, Comb Feedback, Damping and Mix (Comb Mix -49.3 to -65.5, at a block of 1 -65.6), Crusher Bits -23.7 to -27.0 (-29.0 at 1); VA shape, width, unison, detune, spread and mix and TB-303 resonance showed none; the sound's own glide (TODO 48) cuts the sub-block to at most 0.02 semitones a sub-block, at least 4 samples: a 2 ms glide two octaves up -66.6 to -79.9, as at a block of 1. The bank against bundle 1: 40 of 202 sounds change without their effects, no click detector flag added. 30 are sounds with a glide, around each glided note's start only: while the glide runs, the values read once a sub-block (in Laser Lead an envelope sweeping a synced oscillator's pitch) are read every 4 samples instead of every 32; the largest, Laser Lead, has its loudest 50 ms of band-level difference 23.9 dB under its loudest 400 ms, at a glided note's start; with its glide at 0 it is the same to the bit as before, and over its held notes its band levels are unchanged (0.0 dB). Such a start now moves more with the host's block (Laser Lead at a block of 17 against 256, -32.5 dB in a 10 ms frame, before -58.5; TODO 49). The other 10 are the values that now ramp (pan routes, the comb's, the formant's, the crusher's and the ladder's), at most -67.2 dB (Suitcase Circuit, its pan under a global LFO).

Built again (TODO 49, engine 07cafa6): the sound's glide stepped its cells from each host block's start (Laser Lead at a block of 17 against 256, -32.5 dB in a 10 ms frame); the cells now count from the glide's start and are powers of two, which divide the 32-sample grid: Laser Lead at a block of 16 -71.0 dB, at 100 -59.4; at 17 its notes' starts stay at -32.2, as before the click fixes (-30.5), the grid restarting at each host block of 34 voice samples (TODO 50). The pan and the values here were measured at blocks of 64 against 1 and are not bound to the host's block beyond that grid.

### Unison phases

Waits for the decision in "Not decided".

The fault (the sweep): in Unison play mode all voices of a note start at one phase, so an 8-voice stack starts with one edge eight voices strong (a saw's first millisecond 13 dB brighter than the held note).
- `VaGenerator.h` `prepare` (74 to 81) never reads the slot's seed; 671 to 672 start every VA's random numbers from one constant (`randomStart`); `reseed` (85) returns to it; the phases are drawn at 644 to 659.
- `Voice.cpp` 30 to 36 hand each slot its own seed (`Module.h` 269, read at 143). Wavetable (68), Noise (75) and Grain (81) use it; Chip seeds only its noise from it (92); FM2 and FM4 start at phase 0 by design.
- No factory sound or kept take uses Unison play mode; two layers on one key with the same VA, and a chord's fresh voices, start at one phase too (not flagged).

Two fixes; the user picks.
- A: VA draws from its slot's seed, as Wavetable does. Every VA note starts at new phases: 89 of the trial's 201 sounds (and Folded Reese) render differently from their first sample, though they sound alike (Phase Rand already promised random phases); a chord's notes and two layers stop starting their edges together.
- B: only Unison play mode offsets the seed by the unison index. No bank render changes; chords still share a phase.

The test (either): Unison play mode at 8 voices, detune 0.

Built: engine 7ee0817 and its pointer commit here; way B (D433): in Unison play mode each voice of the stack draws its starting phases from the slot's numbers offset by its place in the stack, the first voice as before; an 8-voice saw stack at detune 0 with Phase Rand at 100 % stepped 2.256 times its level from one sample to the next, as with every voice at phase 0 (2.255), and now 0.799; no bank sound changes.

### Effects reaching zero

The fault (the sweep, C12): an effect taken to exactly 0 cuts instead of fading, and comes back from an emptied or stale state.
- Chorus Depth (`GlobalFxRack.cpp` 283 to 291): the raw depth tested at 0 resets the chorus and snaps its mix to 0. -42 to -54 dBFS.
- Phaser Depth (`Phaser.cpp` 51 to 58), the same pattern. -55.5 dBFS jumped.
- Compressor Mix (`Compressor.cpp` 73 to 80), the mix snapped. Small.
- Delay Mix (`GlobalFxRack.cpp` 336 to 354): `hasAudibleDelayTail` (30 to 33) reads the raw mix, the lines are cleared (343 to 344) while the 20 ms smoother (`GlobalDelay.h` 41) still lags, and `rearm` (350 to 351) makes `GlobalDelay.cpp` 61 to 70 snap the mix back. -50 to -70 dBFS, repeated in every echo.
- Delay Mode switched (`GlobalDelay.cpp` 75 to 80): both lines cleared in one sample.
- Drive Mix (`GlobalFxRack.cpp` 234 to 236): skipped once the smoothed mix rests at 0, while dry and wet both run through the 2x oversampler (264 to 275, `HalfBand2x.h`, an IIR half-band of a few samples' frequency-dependent delay), so reaching or leaving 0 shifts the signal and restarts stale filters. -32.8 dBFS jumped, the loudest effect fault.

The smallest fix: the reverb's own pattern (`GlobalFxRack.cpp` 369 to 379).
- Set the target; the effect runs while the smoothed mix is above 0 or still moving; it is reset only at rest; after a rest the smoother restarts from 0, not snapped.
- Chorus and Phaser: test the smoothed wet, not the raw depth.
- Drive: keep running while the effect is on, mix 0 included (it cannot be skipped without a step, the oversampled path's delay being frequency-dependent); skipped only when switched off, through the insert's own 10 ms fade. It costs the Drive's time at mix 0.
- Delay Mode: the wet fades out over 10 ms, then the lines clear, the mode switches and the wet fades back.

In the same file (L12): the rack zeroes non-finite samples itself (`GlobalFxRack.cpp` 183 to 192), so the slot's own guard (`SoundUnit.cpp` 527 to 531, 628 to 632) never clears the effect, and a NaN caught in a delay or reverb line mutes it until a panic. Fix: the rack clears the effect that made it. Test: one NaN into a delay's input; its slot sounds again within a block.

What it changes in renders: none of the bank (no route reaches exactly 0, `build/click-sweep/touch.py` and the sweep's macro pass). Bit for bit.

The test: Chorus Depth, Phaser Depth, Drive Mix, Delay Mix and Compressor Mix taken to exactly 0 and back slowly and in one block; the Delay Mode switched with echoes ringing.

Built: in the same commits; to 0 and back, against 0.01 and back, above 3 kHz: Chorus Depth -42.5 dBFS (now -106.7, against -107.4), Phaser Depth -71.0 and -48.6 (-104.3, -79.2), Drive Mix -25.9 (-61.1, against -61.2), Delay Mix -38.6 (-90.2), Compressor Mix -76.4 (-105.0); the Chorus at a depth of 0 fades out over 20 ms, a raised cosine, as its depth glides there, and runs on underneath (a linear 4 ms fade of its 5 ms delay against the dry sound was still 27 dB over); the Delay's Mode switched -47.7 dBFS around the switch, now -91.6 against the steady echoes' -91.9, both fades raised cosines; the paper's measure for it ("the largest step no larger than the echoes' own") cannot hold for any fade, as the echoes partly cancel the held sine and the fade passes through the dry sine, so the test takes the band above 3 kHz; a NaN into a delay muted it (300 ms on -240 dBFS), now -28.5 as before it. The app's test that effects at a mix of 0 leave the dry sound bit for bit leaves the Drive out, as it now runs at 0 through its 2x filters, and holds that dry path to the dry sound's level (0.01 dB). No bank sound takes an effect to 0 in the phrase: none changed by this.

### Effect values without a ramp

The fault (C14, certain): the Pump's gain is a pure function of the beat phase (`ModernFx.h` 62 to 85, no state), so a division change, a depth jump, a host loop or locate, or the free beat count restarting at a phrase start (`SoundUnit.cpp` 468 to 479, `freeBeats = 0` at 475 to 476; `Inserts.h` 645 to 649) steps it: 0.873 to 0.577 in the audit's example.
- Fix: the gain keeps its last value and moves toward the designed gain by at most the designed curve's steepest step per sample (the 2 ms attack's depth over its samples, or the recovery's start, 2 times depth over release times the period, whichever is larger), a hair above it so the designed curve passes sample for sample.
- Renders: bit for bit; Main Stage's Pump (`09-main-stage.csbank` 193) and Night Bus's (`14-night-bus.csbank` 175) render as before.

Tests first, the rest of the effects' values held per block (C15, L7, L8); each fixed where it shows.
- The flanger's depth, feedback and mix (`ModernFx.h` 238 to 240, 252, 257). Fix: a per-sample one-pole of 20 ms, primed like LoFi's (`LoFi.h` 63, 131 to 136, 188 to 189), not the chorus's (`StereoChorus.h` 34 starts from 0).
- The plate's Modulation (`PlateReverb.h` 88 to 92, used at 204 and 215): a glide of 20 ms, as Size.
- The plate's shimmer switched on replays a stale shifter line (244, 262): clear the shifter and its filters when shimmer comes up from 0.
- The rack Drive's amount (`GlobalFxRack.cpp` 238 to 247), LoFi Mix (`LoFi.h` 161, 236), the EQ's coefficients (`ModernFx.h` 111 to 119), the Room's Damping (`RoomInsert.h` 101 to 102, 226 to 244, stepping its wet gain too): per-sample smoothing.
- The Grain insert (`GrainInsert.h` 112, 115 to 120, 170 to 171; freeze 126 to 139, 203 to 210): the cloud level falls over 5 ms; on freeze, grains near the write head fade; on unfreeze, the seam is marked (its existing 20 dB duck).

The test: the Pump under a host loop of 3 and of 15 beats and a division change mid-beat; the flanger, the plate's modulation and the rack Drive under a macro swept over 1 s; shimmer switched on mid-tail; the Grain insert's Density 20 to 25 and freeze with Position under Size.

Built: in the same commits; every value a route can move in every insert type, under a global 20 Hz sine, the band above 3 kHz at a block of 64 against a block of 1: the Pump keeps its gain and moves at most its curve's steepest step (a division change mid-beat 0.182 to 0.00833, its curve's own; loops of 3 and 15 beats showed none); the flanger's, LoFi's, the EQ's, the Pump's and the Grain insert's values move linearly across each 32-sample piece from the last one's (`BlockRamp.h`) instead of the paper's 20 ms one-pole for the flanger, which would cut a fast route's depth (about 8 dB at 20 Hz) and change the bank's routes: Flanger Mix -60.8 to -102.0, EQ High -48.2 to -90.9, LoFi Mix -63.0 to -91.4, Pump Release -59.6 to -104.2, Grain Mix -57.0 to -83.1; the rack Drive's amount is smoothed per sample (-39.2 to -55.8, -56.0 at 1); the plate's Modulation glides (-80.3 to -93.6); the Room's Damping moves its filters and level across the block (-79.0 to -100.2); the Pitch insert's anti-alias filter follows the ratio every sample instead of every 32nd sample of the block (-56.0 to -70.4, -61.6 at 1); a moving EQ keeps its shelves through 0 dB (a still one takes a plain wire there, and a wire for one sample stepped 10 dB); shimmer switched on mid-tail -28.2 to -138.5; the Grain insert's Density 20 to 25 -56.1 to -98.3, freeze with Position under Size -40.7 to -104.9 (grains reaching the stopped head fade over 5 ms, a raised cosine), unfreeze -62.8 to -99.0. The bank: 2 sounds change, with effects only: Tide Engine -77.2 dB (its Phaser Depth under the global envelope) and Pirate Radio -101.4 dB (its Pitch insert's Fine under an LFO).

Built again (TODO 49, engine 07cafa6): a value or Space the host moves glides over a fixed 20 ms, carried across blocks, as JUCE's SmoothedValue does, and the routes ride on it with their whole depth; the guard's knob test at a block of 1: Flanger Depth -50.2 to -104.0 dBFS, Room Mix -50.0 to -104.3, Grain Mix -51.7 to -102.5, LoFi Mix -47.8 to -102.6, EQ High -48.7 to -97.0. 5.3, 10 and 20 ms were measured; 20 ms agreed best.

### Insert switching

The fault (C13, certain): a second change within an insert's 10 ms fade replays the wrong instance, and a change after a silent output skips its fade.
- `Inserts.h`: `heldSettings` is set only at 345 and 425; 367 plays `heldSettings` while fading out and the type from `settings` (474), so a change during a fade-in fades out the old type and its settings, not the type that was coming in; Grain, Room, Pitch and Stutter clear the incoming type at once (488 to 489, 513 to 514, 534 to 535, 550 to 551).
- 338 to 347: a change takes effect at once when the slot's last output was quiet (346 to 347), though its input may sound (a Stutter in its gap, a sparse Grain, a delay before its first echo).

The smallest fix: `heldSettings` follows the sounding instance every block while it fades in; a change skips its fade only when the input and the output were both silent.

What it changes in renders: none of the bank.

The test: an insert switched on and off 5 ms apart; a Stutter in its gap replaced by a Drive.

Built: in the same commits; the gated Stutter replaced in its gap stepped 0.0707 against the Drive's own 0.0095 and now steps 0.0095; a type changed again while it comes in goes out with its own settings (Drive, Phaser and Chorus switched on and off 5 ms apart: no step over the steady sounds'); no bank sound changes.

### Shimmer ceiling

The fault (the sweep, D432): at Size 1 and Damping 0 with Shimmer 0.75 or more, the plate's loop gain reaches one and the tail grows to full scale and stays, against the code's own promise (`PlateReverb.h` 22 to 25, 244).

The place.
- The feed: 244, shimmer times 0.7 (`kShimmerGain`, 294) times the shifted output; added to the input at 185, through the bandwidth filter (188) and four diffusers (190 to 193) into both tank halves (203, 214).
- The tank: each half's decay (208, 219), `decayOf(size)` = 0.25 + 0.70 times size (299), 0.95 at Size 1; the damping one-pole (207, 218; 0.05 + 0.80 times damping, 139), which passes the highs at Damping 0.
- The shifter's `tanh` (286) caps its level, with a slope of 1 for small signals: it does not keep the loop under unity.

The smallest fix: a ceiling on the shimmer feed that depends on the smoothed decay and damping (154 to 155): 1 wherever the loop already decays, falling only where shimmer, gain and tank would hold the tail.
- Eventide's staff describe their shimmer the same way: the shifter moves energy out of the audio range, so the loop dies out, and only freeze sets the loop's gain to one; a shimmer that is not frozen must not reach it.
- The form and its numbers come from the sweep's own grid (`build/click-sweep/shimmer.py grid`): the tail decays at Size 1, Damping 0, Shimmer 1, and every bank setting is left alone.

What it changes in renders: none expected. 13 sounds use shimmer (Shimmer Drone, Rain Chime, Glockenspiel, Tubular Bells, Tubular Glock, Hand Chimes, Trance Glass; Tremolo Garden, Mandola Haze, Sympathetic Ghost, Choir Bellows, Octave Wake, Velour Stack); `shimmer.py sounds` run again gives the sweep's T60s within 1 s: Shimmer Drone 19 and 46 s, Sympathetic Ghost 14 and 18, Choir Bellows 10 and 21, Octave Wake 13 and 49, Velour Stack 12 and 34 (macros at 0 and full).

The test: Size 1, Damping 0, Shimmer 1, a tone for 3 s.

Built: in the same commits; the ceiling is (1 - decay) times 9 to 12 by damping, from the sweep's grid; a plain plate at Size 1 rings for about 45 s, so "40 dB down 10 s after the key-up" cannot be met: the test asks the tail 10 s after the key-up under its level while held and falling at least a third as fast as the plain plate's (a lone sine, the hardest case measured): before, it grew (0.7 dBFS held, 8.8 ten seconds on); now -10.1 and -12.8, falling 0.60 dB a second against the plain plate's 1.41. The four bank sounds with shimmer on (Choir Bellows, Octave Wake, Shimmer Drone, Trance Glass) are the same to the bit: the ceiling lies above where they play; the sweep's five (`shimmer.py sounds`, every macro at 0 and at full) keep their tails within 0.01 dB, held and 2, 6 and 10 s after the key-up.

### Layer mix

The fault (C5, certain): a layer's level, pan, effects share and solo ramp over exactly one host block (`SoundUnit.cpp` 491 to 493, 558 to 580, `step = 1 / n`): 1.3 ms at 64 samples, one sample at a block of 1.
- Solo sets the other layer to -100 dB (`src/plugin/SynthAudioProcessor.cpp` 2284 to 2285) and flips `bothSound` (2265 to 2283), so balance, spread and detune drop out at once; detune reaches the voices with no ramp (`SoundUnit.cpp` 425).

The smallest fix: each layer's gains (level, both sides of pan, effects share) through a per-sample linear smoother of 20 ms, the master gain's own (`SoundUnit.cpp` 148, 685 to 690; `SoundUnit.h` 89, 215); the first block snaps, so a static sound renders as before. Balance and spread then move through it when solo flips `bothSound`.
- Detune at a solo: a test first; if it steps, it glides over the pitch move's 2 ms.
- The effect routes' block-long ramp (`SoundUnit.cpp` 517 to 526, 606 to 627, the audit's C5 aside) stays: a fixed-time smoother there would also slow a fast global LFO's movement of an effect, changing those sounds; their one jump is the LFO restart's (chunk "LFO restarts").

What it changes in renders: none of the bank.

The test: two layers of a 55 Hz saw; solo, level, pan and effects share toggled at blocks of 1, 32, 64 and 512. The engine test drives `settings.mix[p]` directly; solo, being the app's, is tested through the processor in CoolSynth's tests.

Built: in the same commits; level, both sides of pan and the effects share each through a 20 ms linear ramp, the first block snapped; on two layers of a 110 Hz sine (a sine leaves the band above 3 kHz to the move), Solo's -100 dB was -35.7 dBFS above 3 kHz at a block of 1, -60.3 at 32, -67.1 at 64 and -85.2 at 512 against -124.5 steady, and is now -90.7 at each; 12 dB down -38.2 to -93.2, panned hard -41.7 to -96.7, the effects share to 0 past a chorus -41.7 to -96.7 (at a block of 1); Detune's 7 cents showed nothing (-115.5 before and after) and stays a guard, with no glide; through the app, Solo A on Blanket Pad and Nebula Pad and its release stay within 3 dB of the steady sound; no bank sound changes.

### Layer tails

The fault (C8, certain): a layer whose slots are all Off stops rendering once its voices end, and its insert effects with it (`SoundUnit.cpp` 413 to 417, 494 to 499; `layerEmpty`, `Part.cpp` 1008 to 1017): its reverb or delay tail stops at that block, and when the layer gets a slot again the inserts go on from the frozen lines.
- Only a layer whose every type is Off; WP10's switches do not make a layer empty.

The smallest fix: a layer that was rendered keeps running its inserts on silence until their output has stayed under -100 dB for 100 ms (the voices' early-end rule, `Voice.cpp` 484 to 493), then rests; it rests by fading, as "Effects reaching zero" built, and no frozen line comes back.

What it changes in renders: none of the bank.

The test: layer B a pad into a 2 s plate, its only generator set to Off after a key-up; the block its voice ends, and the layer played again.

Built: in the same commits; a layer that rendered runs its inserts on silence until they have stayed under -100 dB for 100 ms, then clears them; layer B alone, a 220 Hz sine into a large plate, its generator Off after the key-up: the plate stopped dead (-201.7 dBFS 0.65 to 0.95 s after the key-up, its stop -39.9 dBFS above 3 kHz against -88.7) and played again from its frozen lines (-40.1 against -68.7); it now rings on (-17.5 dBFS there) and both moments match the layer that never went Off; no bank sound changes.

### Kill fades

The faults (C6, C7, C20, certain).
- Stop: `src/plugin/SynthAudioProcessor.cpp` 801 to 812 fade the host's buffer linearly over 3 ms or the block, whichever is shorter (`applyGainRamp`), clear the rest and call `panic()`; at a block of 32 that is 0.67 ms, at a block of 1 a cut. It runs after the engine's DC blocker and soft clip, and the block's MIDI is dropped (607 to 609). Stop is the panel's (`panel/PlayStrip.cpp` 215, `requestPanic` 2208 to 2211).
- All Sound Off: `EngineV3.cpp` 363 to 373 end every earlier sound (`endUnit`, 136 to 149, a `panic`) and reset the output blocker at the event's sample; `Part.cpp` 781 to 794 kill the voices at that sample; `SoundUnit.cpp` 458 to 459 clear the effects. The output drops to 0 in one sample (the sweep: -35.9 dBFS above 3 kHz on a dry 110 Hz sine), and the effects and earlier sounds already at the block's start.
- A fourth quick preset change: with no idle unit (4 units, `EngineV3.h` 67), the fading unit furthest down is cut (`EngineV3.cpp` 224 to 238), at up to its level times its 0.5 s fade.
- The host's bypass: nothing in `src` overrides `processBlockBypassed` or offers a bypass parameter; JUCE's default clears the output and drops the MIDI, so notes hang and voices resume mid-wave.

The smallest fix: one kill fade in the engine, used by all four.
- 10 ms, a raised cosine, at the host rate, counted across blocks, on the engine's whole output before its DC blocker; at its end the panic (or All Sound Off's work).
- All Sound Off fades from its event's sample; the effects and earlier sounds fade with it instead of going at the block's start.
- Stop asks the engine for the fade instead of fading the buffer itself; the app's 3 ms ramp goes.
- The unit cut at a fourth change fades over the same 10 ms through the unit fade it already has (`fadeFrom` and `fadeTo`, `EngineV3.h` 254, `SoundUnit.cpp` 691 to 734), and the new sound takes it when the fade ends, at most 10 ms late.
- 3031e0e's blocker reset moves to the fade's end, where the output is already 0; CoolSynth's "Processor silence and timing" test (`tests/MidiLearnTests.cpp` 46) then reads silence 10 ms after the event instead of at it; that change of the test is the lead's to approve.
- The bypass: `processBlockBypassed` keeps the MIDI going into the engine, fades out over the kill fade and outputs silence; un-bypassed, the engine starts from its panic, clean.
- Why 10 ms: the audit's sources fade a taken voice over 5 to 15 ms and a soft bypass over about 10 ms (beamer-core, x42's xfade); MIDI's All Sound Off asks for silence at once, and 10 ms is close enough while taking the click off.

What it changes in renders: only Stop, CC 120, a fourth quick change and the bypass; Stop is now 10 ms long at every block size. The engine commit goes first, then the app's in the pointer commit.

The test: a held 55 Hz saw stopped at blocks of 1, 32 and 512; CC 120 mid-note on a held 110 Hz sine at -18 dBFS; four preset changes 100 ms apart, each with a held note; a hosted bypass mid-note.

Built: in the same commits; one 10 ms raised cosine in the engine for Stop, All Sound Off and the host's bypass, and a 10 ms raised cosine on the unit cut at a fourth quick change. Two points of the paper did not hold: the fade runs after the output DC blocker, not before it (before it, the blocker's own low tail went on past the fade and its reset there stepped, -81.0 dBFS above 3 kHz on the -18 dBFS sine), and the blocker forgets on every silent sample after; the unit fade is linear, whose corners over 10 ms were -86.1 dBFS against -104.6, so the cut runs its own raised cosine down from the level the unit had. A held 55 Hz saw stopped at blocks of 1, 32 and 512 was cut in one sample (-35.6 dBFS against -27.6; the app's own 3 ms ramp was a cut at a block of 1) and now fades at -28.7, 9.98 ms long at each; All Sound Off mid-block on a -18 dBFS 110 Hz sine under a plate was -40.9 against -98.5, still sounding 10 ms on, and is now -109.9 and silent; the fourth change was -42.1 against -104.6 and is now -103.9; a host's bypass on a ringing Supersaw fades at -36.6 against -33.5, is silent from 10 ms on with a key played in it, and comes back from silence. Two app tests moved with it: "Processor silence and timing" reads silence 10 ms after All Sound Off, and Stop's legato test reads the fade's end in the next block before its silence. No bank sound changes.

### App and host

CoolSynth only, one commit.

Tests first (L11): undo, redo and the layer actions change the patch under ringing notes.
- `restoreSnapshot` (`src/plugin/SynthAudioProcessor.cpp` 2021 to 2058; undo 2087, redo 2096) and copy, swap, double and octave layer (1302 to 1380, through `performUndoableEdit`, 2060 to 2076) use `BulkEdit` only, not `NewSoundScope` (`SynthAudioProcessor.h` 423 to 441, used at 1022, 1092, 1403, 1616, 1706).
- Undo a Load while a pad rings; each layer action while it rings. If a step shows, `NewSoundScope` around them, so ringing notes go on as an earlier sound, as a load does.

The panel's keys (L13, certain in the code): `pushLiveMidi` (566 to 580, "one MIDI thread only" at `SynthAudioProcessor.h` 305 to 307) is written from the MIDI thread (`src/interface/MiniLab3Driver.cpp` 243, 248, the app only) and the message thread (`src/plugin/panel/Board.cpp` 64, the keys row and its strips, `KeysRow.cpp` 292 to 294).
- Fix: the panel gets its own queue, read on the audio thread beside the MIDI one.
- Test: two threads pushing 10,000 messages each; every one arrives once, in its thread's order.

What it changes in renders: none.

Built: in CoolSynth's commit with the engine's pointer; L11 showed nothing: Undo and Redo of a Load under a ringing chord (Nebula Pad over Blanket Pad) were -45.9 and -44.1 dBFS above 3 kHz against -45.6 and -42.0 steady, and every layer action stays within 3 dB of the steady sound, so no NewSoundScope was added and the test stays a guard; the panel's keys have their own queue beside the MIDI thread's, and two threads pushing 10,000 messages each lose none and keep their order.

Since 0.10.4 (D517): an undo or redo step that brings back another sound in a layer is a `NewSoundScope`, and every sound change ends the sound before with the 10 ms kill fade, not only a fourth quick one.

### The bank-wide guard

The permanent test's last parts, after every fix is in.
- Every factory preset through CoolSynth's click detector (`tests/ClickDetectorTests.cpp`) with the crackle paper's thresholds (prominence 20 dB, tail 15 dB, -90 dBFS above 3 kHz), plus a low-band check (the first 20 ms' mean under 2 % of a note's peak).
- The four sounds the crackle paper found ticking at a near-zero attack (Basic FM, Basic Sine, DX7 BASS 1, TX81Z LatelyBass) get a longer attack in the sound itself (D432), which is the bank's work, not this paper's: until it is done, the guard names them as their own.
- A single knob moved as a host parameter, for every setting the sweep moved through a route, at blocks of 1, 32 and 512; host blocks under 16 samples and of uneven lengths.
- A tempo change while an arp, a synced delay and a synced LFO run.

Built: in CoolSynth's tests, a group of its own ("Click detector: the bank-wide guard"), with the sweep's detector ported from `detect.py` (its step and click parts; the clip, dropout and burst parts are not in it), the processor played as a host plays it, its transport running so every random number starts from its seed. Three points of the paper did not hold. The bank is not clean: 60 of 201 sounds flag on the bank pass's line, as the sweep's rerun found (fast attacks on bright sources, pure tones' starts, LoFi crackle, and the test program's stand-in recordings at -79 to -89 dBFS), and 54 read over 2 % in the low band, where a plain 110 Hz sine reads about 2 % on its own; each sound's own count, loudest click and low band are written into the test from its first run, the four tick sounds among them, and a click more, one 3 dB louder or the low band a point further off fails. A knob the host moves is not block-free: the effects' values ramp across the host's block (`BlockRamp`, bundle 2), so at a block of 1 a jump is a step, Flanger Depth -50.2 dBFS above 3 kHz against -92.7 at 256, Room Mix -50.0 against -96.5, eighteen settings in all, bounded at their measured worst and left for a decision (TODO 49); the other 38 of 56 settings flag nothing more at blocks of 1, 7, 32, 512 and of uneven lengths, nor are they 3 dB louder above -90 dBFS. A tempo change from 120 to 150 under an arp, a synced delay and a synced LFO flags nothing, as neither fixed tempo does. The stand-in recordings rise over 2 ms (TODO 48), so the Time macro's check judges the sampled sounds too. No bank sound changes.

Built again (TODO 49): the knob test bounds 3 settings, not 18: the rack Drive's Amount and Mix and the Pitch insert's Mix keep one flag at some blocks (-85.5 to -88.9 dBFS, and the Pitch insert's -76.9 at a block of 1, -78.1 at 512); the Folder sounds' own figures follow the Folder's new start (Folded Wood's low band 3.0 to 4.4 %%, Reed Bark's 17.3 to 15.5).

### The sweep again

The last chunk: the sweep and the batch's measure on the fixed engine.
- Build `CoolSynthRender` from the final engine, put it at `build/click-sweep/CoolSynthRender.exe`, move the old results aside (`results.jsonl`, `bank.jsonl`, `shimmer.jsonl` and the `run_*.txt` logs to a `before/` folder, as `results_v0.jsonl` was kept), clear `renders/`, and run every group the sweep ran (`run2.sh` and the earlier runs: `matrix.py` with `groups2.py`'s `mod_sources`, `gens`, `procs`, `audit`, `dc_check` and `groups.py`'s; `confirm.py`'s seven; `blocks.py sizes` and `tempo`; `shimmer.py grid` and `sounds`; `bankpass.py factory` and `takes`). The renders are cached by bank text, so only the renderer decides.
- Each confirmed engine fault of the sweep is gone; no new flag that the old run lacks; every remaining flag sorted as the sweep sorted them (a sound's own, by design).
- The batch's measure: every sound's phrase rendered with the final engine against the reference made before the first chunk (`measure.py`, `rank.py`). The user hears at most four (D432): Folded Reese and the three the whole batch changes most, on one page made as the trial's (`build/click-trial/tools/make_page.py`, `listen/four.html`), each as it was and as it is now.
- Write the rerun into `engine-click-sweep.md` as its own section, and commit that.

Built: the rerun is "The sweep again on the fixed engine" in `engine-click-sweep.md`, measured and written in words, with no listening page (D435). Every confirmed fault is gone but FM2's legato jump, the high note's own sidebands; nothing new came out of the bank; the batch changed 148 of 202 sounds against the reference, the sampled instruments' repeated notes most (Kalimba -6.4 dB at its loudest moment), Folded Reese -32.0. Two points of the paper no longer held: the dropout test cannot fire now that the output's DC blocker leaves gaps just off zero, and the arp's first step plays at the key, which moved 64 flags; the Folder's note-start pulse at high drive and Symmetry is a finding of its own (TODO 49).

Built again (TODO 49): the arp's first step was moved by D416 (engine 080ef00), before the click fixes, and stays; detect.py's dropout test has a near-zero rule again (a still run under -40 dBFS, 18 dB under the sound before, alone within 50 ms), which finds a 3 ms cut as exact zeros and through the output's blocker and stays quiet on a fade, a kick's tail and a held low sine; on the bank it flags Basic Pulse once, two equal pulses cancelling, there since the reference.

## Fixes that change a sound the user chose

Each is measured over the bank as "Measuring what a chunk changes" says; the four the user hears come from the batch's measure.

- Envelope restarts: a key struck again while it sounds, in sounds with a fast env2 or env3: a softer snap of the filter or the fold. 48 sounds in the trial; Comb Clav, Ember Clav, Donk, Rust Bass, Basic Arp, Spiral FM over -20 dB.
- The pitch move: legato and mono notes without glide slide over 2 ms. 16 sounds; Slap String (with String's tap ramp), Chip Bounce, Boss Bass over -20 dB; Donk and FM Knock near it.
- LFO restarts: the delayed vibrato of 19 sounds leaves over 5 ms at a restarted key instead of in one step; more if retrigger on is read the other way (see "Not decided").
- The Folder and Tube at note starts: the thump in each fresh note's first 20 to 50 ms goes, in 14 sounds (5 with a Folder, 9 with the Tube); the Tube's fast settle also thins its lowest notes' first milliseconds. The measure's low and dc columns.
- A sampled key struck again: plays at its new velocity and from its velocity layer, up to 25 dB louder than now on the grand. 50 sounds. Likely the largest change of the batch.
- Modal: a ringing bar no longer jumps in level when its position, material, damping or pitch moves. 14 sounds route to those, more under a vibrato.
- The wheel: smoothed over 10 ms in 43 sounds, only while it moves.
- Unison phases, if the user picks A: 89 sounds' renders change from their first sample, a chord's start a little softer; with B none.
- A one-shot recording's end: its last 10 ms fade, where a factory zone ends above silence.
- The Drive's Tone and LoFi's Bandwidth at their top: Metal Hit at Macro 1's very top.
- Stop: 10 ms long at any block size (it was up to 3 ms).

## The permanent test: the engine never clicks on its own

One suite, built up chunk by chunk: the engine's own cases in a new file of its test program (`external/coolsynth-engine/tests`, registered in `cmake/CoolSynthEngine.cmake`), the app's in CoolSynth's tests. The audit's 21 tests, the sweep's eight stimuli and its "needs a test" list, merged.
- Helpers to reuse: the band above 3 kHz and the loudest millisecond (`V3PartTests.cpp` 293 to 330), `worstStep` and its rig (`V3LiveTapTests.cpp` 693 to 712, 778), `maxStep` (`V3VoiceTests.cpp` 129), `largestStep` (`V3SampleTests.cpp` 138); in CoolSynth, `Recorder` and `roughness` (`tests/ClickDetectorTests.cpp` 31 to 96).
- "The high band" below is the loudest millisecond above 3 kHz; "the wave's own step" is the largest sample step of the same held sound away from the event.
- Every case at blocks of 1, 32 and 512 where the block matters.

From "Envelope restarts".
- A mono saw at 55 Hz through a 600 Hz ladder, a note restarting the voice in its release; the same in poly with the same key under the pedal, a mono arp with ratchets, a Kit strike, env2 on the cutoff (Donk) and env3 on the level, each at attack 0: the high band at the restart no more than 6 dB over a fresh note from silence. Kept: the built test "a key that restarts a sounding voice brings no tick" and "a slow climb back keeps the attack's own curve".
- A 55 Hz sine, decay 1 s, sustain stepped 0.2 to 0.8 at 0.3 s: the envelope's largest step per sample no larger than its own segment's.
- A softer key struck again (127 then 40, decay 0): the same limit.
- A kit, env1 velocity 1, sustain 0.5, a loud open hat then a soft kick 50 ms later: the hat's largest step no larger than the wave's own.
- A ladder at full resonance and drive 24, a note restarted at the very end of its release: the output's step at the restart under -80 dBFS.

From "Pitch moves".
- A sine legato two octaves without glide, and a mono restart the same: the high band at the jump no more than 6 dB over the held note's own.
- String legato an octave without glide, and a fast Pick Position sweep: no step over the wave's own.

From "LFO restarts".
- Mono, LFO 1 sine to the VCA at 0.5 with delay 0.3 s and a fade, retrigger off and on, two notes that restart the voice: the VCA's step per sample under 1/96 (a full travel in 1 ms).
- A song-locked dotted-quarter sine on the VCA, the host looping 15 beats; a locate during play: the same limit.
- A global LFO square on a flanger's depth, a phrase, its echoes, the next phrase: no detector flag at the second phrase's start that the first lacks.

From "Controller smoothing".
- The wheel jumped 0 to 127 on a route to the level of a held 220 Hz sine, and on pan: no louder above 3 kHz than the expression pedal on the same route.
- A macro and Brightness end to end on a driven ladder at blocks of 1 and 512: the cutoff's 10 to 90 % time within 20 % of each other.
- A bend in 7-bit and in 14-bit steps on a held sine: the 7-bit bend's high band within 6 dB of the 14-bit one's.
- Pressure, channel and polyphonic, stepped 0 to 127 on a route to the level; expression and aftertouch jumped on an effect route: no louder above 3 kHz than the smoothed pedal.

From "Note-start DC".
- A 220 Hz sine from silence through Folder drive 6, Symmetry 0.5, and through Drive Tube 24: the mean of the first 20 ms under 2 % of the note's peak.

From "Bypass points".
- LoFi Bandwidth and Drive Tone moved by a 2 Hz sine across 0.999 on a held 220 Hz sine, and Noise Tone and Kick Tone from 0.9 to 1.0: no millisecond above 3 kHz more than 20 dB over the same render held at 0.98.

From "Sample restrikes".
- A Sample voice at velocity 30, then the same key at 127 in its release: the second note's peak within 1 dB of a 127 on a fresh voice.
- A one-shot, Start 0.3, played to its end and struck again while env1 releases: no step over the wave's own.

From "Files arriving and leaving".
- A user file ending at 0.5 played one-shot to its end; the slot's file changed mid-note; a large user table loaded with a key held; a Grain source changed mid-note: no step over -40 dBFS.
- Grain across a user file's end, frozen live input at a small Position, a live grain at a note's start, a loop end swept by an LFO, the Sample Source switched mid-note: no step over the wave's own.

From "Modal".
- Modal Tine on a high note with an LFO on Position, and a bend up two octaves near the top: no step over 1 % of its level.

From "Slot switches" and "Lists and modes".
- Every generator and processor type switched off, on and to another type on a held note: the residual against a 5 ms linear crossfade of the two steady renders under -80 dBFS.
- G1 switched off while G2 ring-, AM-, FM- or sync-combines from it; the combine mode switched on mid-note; VA's FM switched off and on: the same residual limit.
- The combine amount under a square LFO, on an open sound: no line at the sub-block rate above -90 dBFS.
- Each list and mode of "Lists and modes" changed on a held note, an open sound: the same residual limit as a type change.

From "Values held per sub-block".
- A 20 Hz sine LFO at full depth on each value listed there: no sub-block-rate line (3 kHz and its multiples) above -90 dBFS.

From "Unison phases".
- Unison play mode at 8 voices, detune 0: the output not equal to eight times one voice; the first 10 ms no brighter above 3 kHz than the next 100 ms.

From "Effects reaching zero".
- Chorus Depth, Phaser Depth, Drive Mix, Delay Mix and Compressor Mix taken to exactly 0 and back by a route on a held 220 Hz sine, slowly and in one block: no millisecond above 3 kHz more than 20 dB over the same render stopping at 0.01.
- The Delay Mode switched with echoes ringing: no step over -60 dBFS against a smooth 10 ms fade.
- One NaN into a delay's input: its slot sounds again within one block.

From "Effect values without a ramp".
- The Pump under a host loop of 3 and of 15 beats, a division change mid-beat: the gain's step per sample no larger than its designed curve's steepest.
- The flanger, the plate's modulation and the rack Drive with a macro swept over 1 s, LoFi Mix, the EQ and the Room's Damping likewise: no sub-block-rate line above -90 dBFS.
- Shimmer switched on mid-tail; the Grain insert's Density 20 to 25, freeze with Position under Size, and unfreeze: no step over the wave's own.

From "Insert switching".
- An insert switched on and off 5 ms apart, and a gated Stutter replaced by a Drive in its gap: the residual against two clean fades under -80 dBFS.

From "Shimmer ceiling".
- Reverb at Size 1, Damping 0, Shimmer 1, a tone for 3 s: the peak 10 s after the key-up at least 40 dB under the peak while held.

From "Layer mix".
- Solo, level, pan and effects share of a layer toggled at blocks of 1, 32, 64 and 512: the energy above 5 kHz around the switch within 3 dB across the block sizes and within 6 dB of a 20 ms fade.

From "Layer tails".
- A layer emptied while its insert plate rings: no step over the tail's own at the block its voice ends, and none when it plays again.

From "Kill fades".
- Stop on a held 55 Hz saw, CC 120 on a held 110 Hz sine at -18 dBFS, and a fourth preset change within 0.5 s, each at blocks of 1, 32 and 512: the largest sample step no larger than the held wave's own.
- The host's bypass mid-note (a hosted-plugin test, `tests/HostedPluginTests.cpp`): the same limit, and no note left hanging after un-bypass.

From "App and host".
- Undo of a Load, and each layer action, while a pad rings: no step over the ringing note's own.
- Two threads pushing to the panel's and the MIDI's queues: every message once, in order.

From "The bank-wide guard".
- Every factory preset through the click detector with the thresholds above and the low-band check.
- A single knob moved as a host parameter for every setting the sweep moved through a route, at blocks of 1, 32 and 512, and at blocks under 16 samples and of uneven lengths: the same flags within 3 dB as the route's render at 256.
- A tempo change while an arp, a synced delay and a synced LFO run: no flag the same render at a fixed tempo lacks.

Left out on purpose: the audit's tests for a key-up at release 0 and a note at attack 0 (L1), and for a square LFO and step lane on the VCA (L2): out by D432.

## What stays open

Findings the builder cannot settle, each with what would.
- Whether hosts send CC 120 or CC 123 at Stop: the kill fade covers both, so it decides only how often the fade is heard. Settled by a MIDI monitor plugin on a track in each host the user plays (FL Studio first, then Ableton, Bitwig, Reaper), pressing Stop with notes held.
- The 808 circuits retuned while ringing (M4): `KickGenerator.h` 350 to 352, `Tr808BassDrum.h` 203 to 211, `CircuitWdf.h` 253 to 261; tom and conga, rim shot and claves, clap and maracas sharing a circuit (`Tr808DrumsGenerator.h` 222 to 232 and the instruments'); Metal's lighter mode (`Tr808MetalGenerator.h` 278 to 280). Settled by renders the renderer can drive: a low tom then a low conga 50 ms later, a kick struck again an octave up 100 ms into its tail, against the same notes on fresh voices; with the 808 session, since CoolSynth 808 shares these circuits.
- The steal fade on the lowest basses (M2): 5 ms linear (`Voice.h` 246, `Voice.cpp` 612 to 618); the sweep found 17 held 40 Hz notes clean. Settled by each of the bank's lowest basses (808 Boom, Pure Sub, Succession 808, Minimoog Fat Bass, Moog Bass, Bedroom Bass) with one note more than its voices at its lowest keys: the high and the low band at the steal against the same with a 10 ms raised-cosine fade.
- The reported tail (M9, `src/plugin/SynthAudioProcessor.cpp` 2213 to 2223, the master slots only): a host that suspends a silent-looking plugin could cut releases and insert tails. Settled in a host that does (Reaper's silent-track bypass, FL Studio's Smart Disable): a long release and a 2 s insert plate, rendered with it on.
- The sweep's own "Left": Kit play mode on its own, two layers beyond the bank's sounds, Sample instruments other than the violins and the grand, user files, wavetables other than classic, digital and vocal; the size of effect jump where each starts to flag.

## Not decided

Only what D430 and D432 leave; the lead settles each or asks the user, one question at a time with a view of its options.

- Unison phases: A (every VA from its slot's seed; 89 sounds' renders change) or B (Unison play mode only; none). Blocks "Unison phases" only.
- The LFO delay with retrigger on: here the delay restarts as set and only the drop is faded; the other reading (a sounding voice's restart never restarts the delay) changes the 19 sounds' vibrato more. D432's task named "the LFO delay no longer restarting" as a sound change, which fits the other reading. Blocks nothing; the chunk builds this paper's reading unless told.
- The pitch move's scope: D432 says legato; the trial, and its figures, slid mono restarts without glide too. Blocks nothing; built as the trial.
- The Kit voice (M5), if its test shows a step: a strike that leaves a ringing instrument's env1 alone changes how a kit sound with a velocity-sensitive env1 plays. Blocks only that fix.
- A user's own file (M6): removing its DC at load and crossfading its loop change how a file the user chose plays at rest. Blocks only those fixes; the tests go in.
- The Room's chop while Size moves (C21): by design in the audit, "fix if wanted" (raised-cosine fades and a rebuild only after Size rests 30 ms). Not built.
- "Processor silence and timing" reading silence 10 ms after All Sound Off instead of at it (chunk "Kill fades"). Blocks that chunk's landing.

## Not in this paper

- A floor on short attacks and releases, a gain slew on stepped modulators (D432).
- The four sounds' longer attacks (Basic FM, Basic Sine, DX7 BASS 1, TX81Z LatelyBass, D432), SID Squelch's env2 line (D430), Prophet-5 Sync II's release and Riser's gate (`crackle-investigation.md`): bank work.
- CoolSynth 303 and 808 rebuilt against the new engine: their own sessions, in their own checkouts; `TODO.md` says they need it.

## Rules of the run

- Read `GEMINI.md` first.
- One optimised Debug build per chunk, and only the tests the chunk touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at the end, both programs; then the click detector on every preset (`COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"`).
- `CoolSynthRender` is not in the build preset: rebuild it by target after every engine change. A running `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()` first; never a loop that waits and kills; no app, no host, no screen control.
- After a change to an engine header, rebuild every plugin target before believing a hosted test's crash: a stale object in the shared build folder is the first suspect (TODO 45); run "Hosted VST3" after.
- An engine change is committed and pushed in the submodule first (its `main`), then the pointer here; `docs/architecture.md` and the engine map with any engine change (`python tools/site/build_engine_map.py --png`), the README in proportion.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines. Commit on `main` by path with a message file; no heredocs; no branches. `git pull --rebase` before each push.
- `TODO.md`: an item for this batch before the first chunk, kept current after each.
- The report: what was built with paths and commits; each chunk's measure over the bank; what could not be checked; the questions for the user, each with what it blocks.

## Sources

- The audit's, the sweep's, the trial's and the crackle paper's, as each lists them.
- A smaller DC-blocking coefficient at start-up for fast settling, then the larger once most DC is out: [Knowles, application note AN19, DC blocking filters](https://www.knowles.com/docs/default-source/default-document-library/dc-blocking-filter.pdf?sfvrsn=6). Asymmetric shaping puts out DC that varies with level: [KVR, DC in a waveshaper](https://www.kvraudio.com/forum/viewtopic.php?p=8671329), [VCV community, AC coupler](https://community.vcvrack.com/t/ac-coupler/7926).
- A shimmer's loop dies out because its shifter moves energy out of the audio range; freeze sets the loop's gain to one: [Eventide forum, H9 Shimmer pitch decay](https://www.eventideaudio.com/?p=142189).
- A soft bypass and a taken voice's fade of about 10 ms: [beamer-core, soft bypass](https://docs.rs/beamer-core/0.2.0/src/beamer_core/bypass.rs.html), [x42 xfade.lv2](https://github.com/x42/xfade.lv2), [Cycling '74, poly~ stealing without clicks](https://cycling74.com/forums/poly~-voice-stealing-without-clicks).

## Settled after this paper was written (D433)

These outrank the text above where they differ.
- Unison phases: only Unison play mode changes (way B). No VA generator in another play mode takes a new seed; no bank sound's render changes.
- LFO delay and fade-in at a restart: a test first. A fix only if the test shows a step, and then the delay restarts as now and only the drop is faded.
- The 2 ms pitch move covers every pitch jump on a sounding voice without glide, mono restarts included.
- The Kit voice: a test first; if it shows a step, fix it and count kit sounds in the batch's measure.
- The user's own sample files are played as they are: no DC removal at load, no crossfade added to their loops.
- Room Size stays as it is.
- The test "Processor silence and timing" reads silence after the 10 ms fade of All Sound Off.
- The DC limit of the permanent test is 2 %.
- No listening page (D435): the user accepts the fixes. The last chunk measures the batch's change over the bank and reports the largest ones in words; it makes no page and no renders for the user. Wherever this paper says the user hears sounds after the build, that is dropped.
