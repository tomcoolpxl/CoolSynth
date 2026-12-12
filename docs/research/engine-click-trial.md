# Engine click trial: the fixes that change how sounds sound

The audit (`engine-click-audit.md`) left four fixes whose effect is not only a click going away: a pitch slew on legato without glide (M3), a slope floor on the shortest amp attack and release (L1), a gain slew on stepped modulators (L2), and a floor on env2 and env3 when a sounding voice restarts (C1).
This paper builds all four as trials, renders them on 201 sounds, measures how much each one changes each sound, and picks the four biggest changes for the user's ears.
The listening page is `build/click-trial/listen/four.html` (on the preview server, `http://localhost:47650/CoolSynth/build/click-trial/listen/four.html`).
Nothing in the engine, the app or the bank was changed.

Since then: what was built of these four fixes is in `docs/design/interface-packages/ENGINE-CLICK-FIXES.md`.

## The trial copy

A plain source copy of CoolSynth at `c07269d` and the engine at `51faac6` (`git archive`, no worktree), with JUCE and clap-juce-extensions at their pinned commits, in `build/click-trial/src`; its own CMake folder `build/click-trial/bld`, optimised Debug, only `CoolSynthRender` built.
- Configure 54 s; the first build 194 s; each rebuild after a trial change 77 to 90 s.
- Since then `main` moved on (the D426 output DC blocker, engine `7830345`, and Rust Bass at drive 16): the trial does not have them.

Every fix is switched at run time by a bit of `COOLSYNTH_CLICK_TRIAL`, read once (`src/synth/v3/ClickTrial.h` in the copy's engine).
- 1, pitch slew; 2, amp attack and release floor; 4, gain slew; 8, env2 and env3 re-attack; 16, the env1 re-attack being built elsewhere, as the crackle paper describes it, kept only as a reference.
- The code is in `Envelope.h`, `Voice.cpp` and `Voice.h` of the copy, each place marked TRIAL.
- With every bit off the trial renderer gives the same bytes as a renderer built from the untouched copy, on all 201 phrases.

## What each fix does and its values

### Amp attack and release floor (bit 2)

An env1 attack or release whose steepest point is faster than a 2 ms ramp becomes a raised cosine (zero slope at both ends) of its own length or 2 ms, whichever is longer.
- With the default curves that is every attack under 5.3 ms (curve -0.3 starts at 2.6 times its mean slope) and every release under 9.6 ms (curve -0.6, 4.8 times).
- It applies to notes from silence, restarts of a sounding voice and key-ups; generators that start from rest (the kicks, D251) keep their attack at once.
- Why 2 ms: Waldorf's Pulse sets its shortest attack at 1.9 ms, and Waldorf's own rule puts a level change of t ms at about 1000/t Hz, so 2 ms keeps a click's energy near 500 Hz; the Matrix-12's 20 ms never clicks but is far longer than a pluck allows; Apple's Retro Synth syncs its oscillators below a 0.5 ms attack instead.
- Vital's users report that an attack of 0 clicks on low sines and needed 13 ms and more there, so 2 ms is the shortest that is defensible, not a cure for every low sine.

### Env2 and env3 re-attack (bit 8)

When a sounding voice restarts, env2 and env3 climb back from where they are; under the same rule as bit 2, a climb steeper than a 2 ms ramp becomes a raised cosine of at least 2 ms.
- Today an attack of 0 restarts them in one sample, so a filter or a level snaps under a sounding wave (audit C1).
- Longer climbs keep their curve: a first version that rounded every restart changed pads' filter swells by up to -2.4 dB on this measure (Folded Dusk) and was dropped.

### Pitch slew (bit 1)

A pitch jump on a sounding voice (legato or a restart without glide) slides linearly over 2 ms instead of moving in one step; the pitch steps every 4 voice samples during the slide instead of every 32.
- No synth or forum found sets a minimum for this; the value follows the envelope floor and the JUCE forum's answer to note-change pops, a crossfade of 64 samples (1.5 ms at 44.1 kHz).
- A slide leaves a lasting phase offset (a third of a cycle on an octave at 65 Hz), which is inaudible but makes a plain difference signal look large; the measure below is built to ignore it.

### Gain slew (bit 4)

The VCA and each generator's level follow their modulation through two one-pole smoothers of 0.45 ms each (10 to 90 % in 1.5 ms, no corner at the start), instead of a 0.33 ms straight ramp.
- 1.5 ms is the middle of the audit's 1 to 2 ms; smoothing libraries use 5 to 20 ms for knobs (beamer's gain example 5 ms), too slow for a gate that is meant to chop.
- Pan is held inside each generator per sub-block and was left out.

### The env1 re-attack (bit 16, reference only)

A sounding env1 restarted climbs over a raised cosine of the time it has now, as `crackle-investigation.md` proposes.
- It touches 192 of the 201 sounds, because a key repeated in poly restarts its voice in almost every sound.
- On pads with long attacks it changes the swell itself, not only the click: Tide Engine and Drawbar Drift by a change as loud as the sound (+1.0 dB), 43 sounds by more than -20 dB, against 14 sounds whose detector clicks drop from 121 to 59.
- Limited to restarts steeper than a 2 ms ramp, as bit 8 is, it would keep the pads and still take the clicks; this was not rendered.

## The sounds and the phrase

The 139 factory sounds as committed and the 62 kept takes of Atelier (48 from `briefs-takes-2026-12-04.csbank` named in `brief-picks.md`, 14 from `takes-2026-12-04.csbank` named in D421), each from its own bank file, as committed (SID Squelch without its picked env2 line, Growl Undertow without its raised growl).
- No sound was left out by its settings: every fix was rendered on all 201, and a fix that cannot touch a sound gives the same bytes (gain slew left 183 identical, pitch slew 185).

One phrase per sound, 7 s and a 1 s tail, in the kind's register (C2 for basses, C4 for leads and keys, C3 for pads and the rest), 48 kHz, 256-sample blocks, raw float.
- Four staccato notes from silence (attacks and key-ups), one key repeated six times in sixteenths (a sounding voice restarted, the arp's and ratchets' case), six overlapping legato notes (a pitch jump on a sounding voice), one held note of 2.4 s (stepped modulators step).
- Renders one at a time with `COOLSYNTH_SAMPLE_MEMORY_MB=4096`; a silent or hung render was rendered again (one hung at exit and was retried).

## The measure

The change is the loudest 50 ms of the difference between the two versions' third-octave band amplitudes, K-weighted (ITU-R BS.1770's ear curve), against the sound's own loudest 400 ms, in dB.
- Band amplitudes are compared, not waveforms, so a lasting phase shift counts nothing, and a change inside a band the sound fills counts less than the same energy in an empty band, roughly as masking does.
- Bands below 300 Hz from 16384-point spectra, to 2 kHz from 2048, above from 256 (5 ms), so a click is caught in time and a low note is resolved.
- Rough reading: about -20 dB is a 1 dB change of that moment's level, near what a listener hears in a direct comparison; under -30 dB not expected to be heard; the figure is against the loudest part, so a change in a quiet passage reads lower than it sounds.

Alongside it, per pair: the same over the bands under 150 Hz (thumps), the largest octave-band level change over the phrase (spectral balance), the largest value under 20 Hz in each version (a DC step), and the click detector (`build/crackle/detect.py`, the crackle paper's rule, above 3 kHz) on both versions.

Effects can answer a tiny change with a different but equal-sounding output (a spectral pitch shifter, a grain cloud): Stepped Lead's pitch slew measured -8.9 dB with its effects and -23.9 dB without.
- Every pair over -45 dB was rendered again with all effects off, and the ranking uses the smaller of the two figures.

## The ranking

The top twenty pairs, the env1 reference left out:
- -8.6 dB, Static Hit, amp floor, the held hit at 4.6 s: the noise hit's first edge rounded.
- -12.2 dB, Slap String, amp floor, at 0.76 s: its slap softened, the detector's 17 clicks all gone.
- -12.6 dB, Ratchet Run, amp floor, at 3.27 s: the ratchet repeats' attacks and ends.
- -12.9 dB, Slap String, pitch slew, at 3.13 s: each legato note re-plucks the string, and the slide changes the pluck a little.
- -13.2 dB, Comb Clav, env2 re-attack, at 2.02 s: the repeated key's band-pass sweep.
- -13.3 dB, Basic Arp, amp floor, at 3.27 s.
- -13.8 dB, Metal Hit, amp floor, at 2.13 s.
- -14.0 dB, Ember Clav, env2 re-attack, at 1.89 s.
- -14.4 dB, Donk, env2 re-attack, at 1.76 s.
- -14.4 dB, Comb Clav, amp floor, at the first note.
- -15.0 dB, Tremolo Garden, amp floor, at 2.79 s.
- -15.2 dB, Satellite Ping, amp floor, at 1.51 s: a sine ping's attack splatter gone (18 dB less in the 1 kHz octave over the phrase).
- -16.1 dB, Hollow Bloom, amp floor, at the first note.
- -16.4 dB, Euclid Pulse, amp floor, at 4.96 s.
- -17.0 dB, Rust Bass, env3 re-attack, at 1.99 s: the fold's drive envelope on the repeated key.
- -17.0 dB, Chip Bounce, amp floor, at the first note.
- -17.4 dB, Clav Keys, amp floor, at 4.00 s.
- -17.9 dB, Basic Arp, env2 re-attack, at 3.27 s.
- -17.9 dB, Rain Chime, amp floor, at 6.25 s.
- -18.2 dB, Spiral FM, env2 re-attack, at 5.63 s (-3.6 dB with its pitch-shift effect, which answers any change).

The page takes the top four sounds, each with its own largest change: Static Hit, Slap String and Ratchet Run with the amp floor, Comb Clav with the env2 re-attack.
- The pitch slew's largest (Slap String, -12.9 dB) lost its place to the same sound's amp floor (-12.2 dB); the gain slew's largest is -23.8 dB.

## What each fix changes at most

Amp attack and release floor: 154 sounds touched, 16 over -20 dB, 78 over -30 dB, half under -30 dB; largest -8.6 dB (Static Hit).
- It is heard on hits, plucks, arps and ratchets: their first millisecond is rounder.
- It takes most of the detector's clicks where it applies: 157 down to 35 in 18 sounds (Basic Sine 16 to 0 and Basic FM 4 to 0, both at a change under -32 dB; Slap String 17 to 0; Rust Bass 9 to 1; Donk 10 to 4); three sounds gain one flag each (Dusty Mallet, Tine Clav, Looping Plectrum).
- DX7 BASS 1 and TX81Z LatelyBass, the crackle paper's other two, change by -26 and -22 dB with no flag before or after.
- Not below noticing across the bank: a player comparing the percussive sounds would hear it.

Env2 and env3 re-attack: 48 sounds, 6 over -20 dB, 25 over -30 dB; largest -13.2 dB (Comb Clav).
- Heard only on keys struck again while sounding, as a softer snap of the filter or the fold: clavs, Donk, Rust Bass, the arps.
- The detector flags one fewer in Donk but one more in Rust Bass (9 to 10) and four more in Euclid Pulse (16 to 20); not looked into.
- Not below noticing on those few sounds; on the rest under -30 dB.

Pitch slew: 16 sounds (the mono and legato ones), 3 over -20 dB, median -24 dB; largest -12.9 dB (Slap String), then Chip Bounce -18.4, Boss Bass -18.9, Donk and FM Knock -20.2.
- Pure Sub's legato ticks (crackle paper group D) go, 3 flags fewer, at a change of -39 dB.
- Below noticing as a slide; heard only where a generator re-strikes at the jump (String's re-pluck, Chip Bounce's bar).

Gain slew: 18 sounds, none over -20 dB, two over -30 dB; largest -23.8 dB (Gated Pad, its gate's edges), then Stutter Chords -24.5 dB without effects; everything else -38 dB and under.
- No detector flag changes; Riser's gated sweep (crackle paper group D) is in its macro 4 sweep, which this phrase does not play: at rest it changes by -69 dB.
- Below what an ear would notice across the bank, except perhaps the two gated pads in a direct comparison.

No fix adds a thump: the largest rise under 20 Hz is 8 dB at levels far below one (Cartridge Balafon -60 to -52 dBFS with the amp floor, Vowel Scream -70 to -61 dBFS with the env3 fix), and the largest changes under 150 Hz (-17 to -24 dB) are on the sounds whose effects scramble any change (Spiral FM, Stutter Chords).

## The page and what it shows

Four rows, each the measured phrase rendered to 12 s, cut 0.1 s after the tail falls 60 dB under the file's peak, a 50 ms raised-cosine fade, 24-bit WAV, at the engine's level; the first 8 s are the measured renders, sample for sample.
- The click detector finds nothing in Static Hit, Ratchet Run and Comb Clav, as they are or with the fix: what changes there is the attack's shape, not a detected fault.
- Slap String as it is has 17 detector clicks (its knock at each note, -60 to -73 dBFS above 3 kHz); with the fix none.

## Not settled

- The env1 re-attack as proposed changes pads; whether to limit it to short restarts is the builder's.
- The extra detector flags of the env2 and env3 fix in Rust Bass and Euclid Pulse were not traced.
- The measure's reading of "heard" is a rough guide; the four rows are for the ears.

## Sources

- Waldorf's FAQ on clicks, quoted on KVR (Pulse's 1.9 ms shortest attack, the Matrix-12's about 20 ms, a change of t ms at about 1000/t Hz): [KVR, static-phase sine clicks](https://www.kvraudio.com/forum/viewtopic.php?p=8488138).
- Retro Synth's oscillators sync below a 0.50 ms attack: [Logic Pro, Retro Synth envelope](https://help.apple.com/logicpro-instruments/mac/10.1/en.lproj/lgsi05e6c72a.html).
- An attack of 0 is expected to click; low sines needed 13 ms and more: [Vital forum, click at the start of the envelope](https://forum.vital.audio/t/click-at-start-of-envelope/8251).
- Note-change pops on a single voice, a 64-sample crossfade: [JUCE forum, pops when switching notes](https://forum.juce.com/t/synth-with-single-voice-has-pops-when-switching-notes/59476).
- A 10 ms fade before a stolen voice's new note: [Cycling '74, poly~ stealing without clicks](https://cycling74.com/forums/poly~-voice-stealing-without-clicks).
- Smoothing times for gains: [beamer-core smoothing](https://docs.rs/beamer-core/0.2.0/src/beamer_core/smoothing.rs.html) (5 ms in its gain example), [Steinberg forum, zipper noise on faders](https://forums.steinberg.net/t/zipper-noise-on-channel-and-master-faders/753010), [JUCE forum, SmoothedValue still zipping](https://forum.juce.com/t/still-glitchy-zipping-noises-after-using-smoothedvalue/59589).
- The K-weighting curve: ITU-R BS.1770, the loudness meters' standard.
