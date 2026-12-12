# Crackle in the renders: Folded Reese, a detector, a sweep

The user heard crackle in the brief take Folded Reese (its Phrase player on `build/sound-study/listen/briefs-3.html`) and said small crackles turn up now and then.
This paper finds the cause in Folded Reese, builds a detector for the general kinds, and runs it over every render there is.
The tools and every variant render are in `build/crackle/` (not committed); the renderer is a copy of `build/sound-study/CoolSynthRender.exe` (same file, MD5 b12a2964...).
No engine, app, bank or sound was changed.

Since then: the raised-cosine re-attack was built in the engine (f772e7c, limited in 05465dc), and the further click fixes are in `docs/design/interface-packages/ENGINE-CLICK-FIXES.md`.

## Folded Reese

### What and where

The phrase is three notes in legato play mode, F1 (0 to 2.6 s), G#1 (2.8 to 4.1 s), D#1 (4.2 to 6.8 s), rendered at 48 kHz in 256-sample blocks and levelled by -2.4 dB to -20 LUFS.
- The page's file is `build/sound-study/listen/briefs/reese-folded-reese.wav`; a fresh raw float render from the same bank text matches it to 1 LSB.
- The crackle is a click at each note that starts while the previous note is still in its release: 2.8 s and 4.2 s, and a weaker one at the very start.
- 2.8 s is the loudest: at sample 134400 (the note-on) the output's slope jumps from 0.0001 to 0.0027 per sample within 3 samples, a corner in a smooth, dark wave.
- Above 3 kHz that millisecond reaches -67.7 dBFS in the raw render, 48 dB over the sound's own high band (-116 dBFS); a 16th-order linear predictor's residual there is -61.6 dBFS, 72 times its surroundings.
- 4.2 s: -76.9 dBFS above 3 kHz, residual 52 times its surroundings; the start at 0 s: -82 dBFS.
- In the levelled 16-bit file the 2.8 s click is -70 dBFS above 3 kHz, 34 dB over the sound's own (the 16-bit noise floor caps it), and gone 2 to 8 ms later.
- Everything else in the file is clean: the peak is -8.5 dBFS raw (0.285 in the file), no sample near full scale, no zero runs, no burst above 15 kHz apart from the 2.8 s click, the steepest steps elsewhere are the wave's own zero crossings.
- The note-offs (2.6, 4.1, 6.8 s) leave corners at -99 to -104 dBFS above 3 kHz, and the Folder leaves specks near -110 to -120 dBFS: far below hearing.

### Cause

A mono or legato note that does not overlap the last one restarts the same voice while its amplifier is still releasing, and the amplifier climbs back to full in 2 ms over a waveform already at full swing.
- `external/coolsynth-engine/src/synth/v3/Part.cpp` lines 976 to 982: a voice still active and a key that does not overlap gets `retrigger`.
- `Voice.cpp` lines 159 to 178 (`Voice::retrigger`): the oscillators and the filter run on ("oscillators run on"), only the envelopes start again.
- `Envelope.h` lines 242 and 258 to 266 (`startAttack`): the restrike climbs from where the release is (3 % at 2.8 s) over its share of the attack, floored at `reattackFloorSeconds` (2 ms) or the attack if shorter.
- The take keeps env1 at the default 2 ms attack, curve -0.3 (`src/parameters/v3/PartParameters.cpp` line 93): that curve starts at 2.6 times its mean slope, so the gain turns a sharp corner at the first sample.
- The amplifier sits after the processors (`Voice.cpp`, the processors at about line 758, the gain after them), so the 600 Hz ladder cannot round the corner off: it is broadband, and in a sound with nothing above 1.5 kHz it stands out as a tick.
- A new voice from silence ticks far less (-82 to -88 dBFS) because its filter's own rise from rest rounds the start.

### Evidence from variants

Each variant changes one thing from the bank text; the numbers are the loudest millisecond above 3 kHz at 2.8 s and 4.2 s (base: -67.7 and -76.9 dBFS).
- Not the render: blocks of 64 and 480 give the same samples' clicks to the decimal; 44.1 kHz -68.7 and -79.2; 96 kHz -65.4 and -74.7.
- Not the Folder: without it -71.8 and -71.9; at drive 6 and 16 (the other agent's Rust Bass) the same counts.
- Not the effects, the modulation, the glide or one layer: no effects -73.1 and -82.4; no Drive, no Room, no routings, no env2 to the Folder, no glide, either pulse alone all keep both clicks.
- Velocity 60 and 127 keep them (-75.9 and -74.0; -64.1 and -80.0).
- One held note: no click after the start; the Folder, the chaos and the LFO sweeping for 6.8 s leave nothing above -112 dBFS.
- Overlapping the keys so legato glides instead of restarting: both clicks gone (nothing above -111 dBFS after the start).
- Poly mode (a fresh voice per key): -84.9 and -84.9.
- A release of 100 ms, so 2.8 s starts nearly from silence: -88.4.
- Longer attacks: 5 ms -75.3 and -83.0; 10 ms -81.3 and -89.0; 20 ms -87.3 and -94.9.
- A linear 2 ms attack: -73.4 at 2.8 s, so the fast-start curve adds about 6 dB.
- Raw float against the levelled 16-bit file: the same events; the levelling (-2.4 dB, no trim) clips nothing.

### Fix

Smallest right fix in the engine: a re-attack of a sounding amplifier starts with zero slope.
- In `Envelope::startAttack`'s restrike branch (`Envelope.h` lines 258 to 266), give env1's segment a raised-cosine shape when `restrike && value > kSilent`, with the time it has now; env2 and env3 and attacks from silence stay as they are.
- Simulated offline on a held Folded Reese (gain curves applied as the engine would, twelve phases of the wave): today's 2 ms re-attack averages -82 dBFS above 3 kHz (worst -69.5), 28 dB over the sound; a 2 ms raised cosine -107 dBFS (worst -98), 3 dB over; a 5 ms raised cosine is below the sound's own; even a 20 ms attack on today's curve stays at -102 (worst -89). (`build/crackle/reattack_sim.py`)
- What it changes elsewhere: only renders where a key restarts a voice that still sounds, mono or legato notes that do not overlap and a repeated key in poly; every other render stays bit for bit. Those sounds lose the tick and keep their 2 ms re-attack.
- It touches the user's 2026-11-21 piano fix (the 2 ms floor itself, in the comment there); the floor stays, only its shape changes.
- Without an engine change the take can be fixed in its bank text: env1 attack 10 ms takes about 14 dB off (-81.3 at 2.8 s), 20 ms about 20 dB; factory sounds stay bit for bit.
- The fix was simulated, not built: no build was allowed during this work.
- Built on 2026-12-04 for env1 on every restart path (mono, legato, a key again in poly, arp steps and ratchets, Kit strikes): in the engine's test the band above 3 kHz at a restart went from 18.5 dB over the held note's own to 0.3 under. Of the bank's 278 phrase and chord renders 73 changed, each from a key that restarts a sounding voice; 205 stayed bit for bit.
- Limited the same day to climbs steeper than a straight 2 ms ramp over the climb (the click trial's rule, `engine-click-trial.md`): Tide Engine and Drawbar Drift with repeated keys render bit for bit as before the fix; Folded Reese's trial phrase stays clean (10 clicks before, none now).

The same cause explains the other agent's Rust Bass lead (factory, mono, env1 attack 1 ms, release 90 ms, a note every 0.25 s): one click per note change, -58 to -79 dBFS above 3 kHz, 31 to 52 dB over the sound; without its Folder the same; legato with overlapping keys none; poly only on the repeated keys (0.25 s, 1.25 s); attack 10 ms about 17 dB less.

## The detector

`build/crackle/detect.py` reads WAV, raw float or decoded MP3 and reports four kinds of event; `sweep.py` runs it over lists of files in six workers.

### What it flags

Steps (clicks): the residual of a 16th-order linear predictor, fitted per 256-sample hop over a 1024-sample frame.
- A sample is a candidate when the residual is over 12 times the residual's RMS on both sides (1 to 20 ms away) and over 3 times its maximum on both sides (1 to 65 ms away); candidates within 2 ms merge.
- Each candidate is measured above 3 kHz: its loudest millisecond (hf), how far that stands over the sound's own high band around it (prominence), and how far the high band has fallen 2 to 8 ms later (tail).
- It counts as a click when prominence is at least 20 dB, tail at least 15 dB and hf at least -90 dBFS.
- The tail is what tells a click from a bright attack: a click is gone within milliseconds, a pluck or mallet keeps its high band for longer.
- A step whose 5 ms before is below 1e-4 RMS is an onset from silence; others are a jump or a corner.

Full-scale runs: 3 samples in a row at 0.999 or more.

Dropouts: a run of exact zeros of 0.3 ms or more that starts abruptly from sound above 3e-3 RMS and lasts at most 0.1 s.

Bursts: energy above 15 kHz, under 2 ms long, 20 dB over the frames around it and 10 dB over the loudest of them.
- A burst counts only at -70 dBFS or louder and only when no click sits within 3 ms (that click already covers it).

`label.py` places each event against the phrase's notes: start (0 to 10 ms after a note-on), end (at a note-off), mid (anything else).

### How it was tuned

Folded Reese must be flagged and clean takes must stay quiet.
- Folded Reese: the page file gives clicks at 2.8 s (-70 dBFS, 34 dB over, tail 31 dB) and 4.2 s; the sweep and third players give 4.2 s (-76 dBFS, 28 dB over); the start at 0 s (-82) is below the thresholds in the levelled file and found only in the raw render.
- Rust Bass: every note change in the phrase is flagged (-58 to -87 dBFS, 23 to 52 dB over).
- The first version, with the residual test alone, flagged 219 of 324 files and thousands of bursts; the maximum-of-neighbours test, the burst's 10 dB over its loudest neighbour, the abrupt-only dropouts and the prominence, tail and level tests brought that down to the list below.
- The 65 ms side window keeps low saw edges quiet (Acid and Wobble notes at 30 to 60 Hz have an edge every 17 to 33 ms; a shorter window read each edge as a click).

### Marimba, Ladder Chords, the threshold

The other agent's Marimba events sit on its mallet onsets: prominence 11 to 21 dB and a tail of 1 to 2 dB, so none passes; the high band stays up for tens of milliseconds, a sharp attack and not a fault.
Ladder Chords' two events at the chord onset near -70 dBFS have a prominence of 5 to 10 dB: the chord's own attack, not a fault.
The threshold should sit at prominence 20 dB, tail 15 dB and -90 dBFS above 3 kHz, together; any one of them alone flags plucks and mallets.

### Misses and false positives

False positives it still gives:
- Low saw edges brightened by a filter sweep: Wobble's LFO opens its ladder and each edge reads as a click inside the note; with the LFO off they go.
- Designed crackle: the LoFi insert's crackle in Dusty Mallet (0.45) and Washed Poly (0.15).
- Kit, drum and arp notes: an 808 kit hit or a kick generator's click is a designed transient; they are kept in their own group below.
- Bright attacks above 15 kHz in plucks and mallets, mostly near -60 to -70 dBFS.

What it misses:
- The very first note of a levelled 16-bit file: the 16-bit noise floor caps the prominence, so ticks below about -85 dBFS go unseen.
- Bursts quieter than -70 dBFS (Gated Pad's gate edges sit there).
- The end of a file: the detector does not treat the last sample as an event; that check was made apart, below.
- Slow faults: zipper noise, aliasing and DC steps spread over more than a few milliseconds are not its kind.

## The sweep

Files scanned and flagged:
- `build/sound-study/listen/briefs/*.wav`: 300 scanned (100 takes, each Phrase, Sweep and Third), 66 flagged; the temporary `-raw.wav` files were left out.
- `build/sound-study/listen/*.wav`: 48 scanned (24 study takes, Phrase and Sweep), none flagged.
- `build/bank-review/listen/audio/`: 417 MP3s (139 factory sounds, three each), 121 flagged; the 791 WAV renders they are made from (`build/bank-review/renders/*/phrase.wav`, `vel.wav`, `m1-sweep.wav` to `m4-sweep.wav`) were scanned too, 103 flagged.
- No file the brief named was missing.
- 169 WAV files flagged in all; by likely cause from each sound's bank text they fall into six groups.

### A: a click at a note start in mono or legato play (the Folded Reese cause)

70 files, 25 sounds; every one is a mono or legato sound with an amp attack of 4 ms or less.
- Factory, 12: Bedroom Bass (7 clicks, worst -62 dBFS), Rust Bass (9, -58), Moog Bass (3, -31), Reese (5, -74), 808 Boom (8, -55), Donk (7, -29), Fat Analog (1, -59), FM Knock (8, -57), Pure Sub (8, -66), Wobble (8, -70), Buzz Drop (4, -66), Square Grit (9, -58); the figures are each phrase's, worst above 3 kHz.
- Brief takes, 13: FM Acid (up to 21, -48), Looping Squelch (up to 11, -26), SID Squelch (up to 10, -26), Chaos Reese (1, -59), Folded Reese (2, -70), Rubber Ladder (up to 32, -38), Slap String (up to 43, -41), Wooden Rubber (up to 43, -44), FM Scream (up to 4, -56), Comb Kick Bass (up to 3, -68), Drop Growl (up to 8, -44), FM Thump (up to 16, -41), Thump Line (up to 3, -48).
- The sweeps of Rust Bass, FM Knock, Pure Sub and Square Grit flag only the first note (one -68 to -86 dBFS tick at 0 s), so the macro sweeps are clean apart from that.
- Confirmed by variants beside Folded Reese and Rust Bass: Donk in poly keeps only the repeated keys and an attack of 10 ms takes about 14 dB off; Moog Bass with overlapping keys has none.
- The loudest ones (Donk, Moog Bass, Looping Squelch, SID Squelch, Wooden Rubber, Slap String) also carry a designed transient at each note: Donk's env2 on the cutoff, Wooden Rubber's modal knock, Slap String's pluck; how much of each is the re-attack and how much the design cannot be split without the fix built.
- Chip Bounce and FM Thump's bursts at mono note starts (group E) belong here too.

### B: a click at a note start from silence in poly play

14 files, 4 sounds: Basic FM (worst -72 dBFS), Basic Sine (-73), DX7 BASS 1 (-73), TX81Z LatelyBass (-64).
- Pure or dark tones with a 1 to 2 ms attack: the same fast-start curve on a sine has nothing above 3 kHz to hide it.
- Basic Sine with a 10 ms attack: -88 dBFS.
- The fix is the same zero-slope shape for every short amp attack, which changes every render, or longer attacks in those four sounds.
- Done in the bank (D432, 2026-12-04), the shortest attack the detector passes on the phrase and single notes: Basic FM 2 to 7 ms, Basic Sine 2 to 14, TX81Z LatelyBass 1 to 2. DX7 BASS 1 is clean at its 1 ms on the engine with the re-attack fix (its flag was a key struck again), so it keeps it. Basic Sine's four-note chord from silence still ticks once (-79 dBFS above 3 kHz): 40 ms is still flagged, 50 is clean.

### C: arp, kit and drum notes

40 files, 14 sounds, mostly by design.
- Basic Arp (worst -25 dBFS above 3 kHz) and Euclid Pulse (bursts to -39): saw edges at arp notes and bright arp attacks.
- Night Drive and Ratchet Run: bursts at arp notes.
- 808 Kit (10, -39) and the 808 ghost takes (808 Ghost Machine, Bent Machine, Octave Ghosts, Tuned Ghosts): kit hits.
- Succession 808 (9, -60): poly gives the same clicks, so it is the Kick generator's own designed click.
- Dulcimer Rain (13 bursts to -58 dB), Mallet Clocks (4 to -39), Two Clocks (12, -38), Bending Bowls (1 burst at 1.0 s): bright mallet and pluck attacks at arp notes.

### D: a click inside a note or at its end

33 files, 11 sounds.
- Wobble (up to 10 inside a note, -30 dBFS): saw edges opened by the LFO on the ladder; with the LFO off they go, a detector false positive.
- Dusty Mallet (-44) and Washed Poly (-48): the LoFi insert's crackle, by design.
- Riser m4 sweep (29, -77): the square LFO gating the amplifier, ramped over one 32-sample sub-block, ticks at each gate edge at -77 to -88 dBFS.
- Prophet-5 Sync II (-66 to -80, at key-up): its 4 ms release.
- Moog Bass, Fat Analog and Pure Sub: one end tick near -89 dBFS in some sweeps.
- FM Acid: one at -81 dBFS.
- Looping Squelch (up to 15, -26) and SID Squelch (up to 4, -23) inside notes: a filter envelope's fast fall and the delay's echoes of it (see The kept takes).
- Pure Sub with overlapping keys still clicks at 0.5 and 1.5 s: a legato pitch step on a sine without glide.

### E: bursts above 15 kHz

27 files, 13 sounds, mostly bright attacks.
- Kalimba's burst at 0.027 s is in its sample.
- Tine Clav: one per file inside notes near -60 dBFS.
- Crystal Pluck and Ember Clav (sweep, -30 dB): a bright first attack.
- Chip Bounce (up to 8) and FM Thump: at mono note starts, the group A cause.
- Looping Plectrum (up to 2, -63 dB), Tine Weather (1, -69), Moog Bass, Donk, Washed Poly: one or two each near -63 to -69.

### Not block edges

The events fall on block and sub-block edges no more often than chance, in all the WAV sweeps.

### Cut file ends and the MP3 joins

The sweep showed a second, page-side fault: files that stop while the sound still plays.
- A player that stops on a sample far from zero clicks; so does a join that cuts a tail and goes to silence.
- The factory page's macros MP3 joins the four sweep renders with 0.6 s of silence; each render ends at 7.5 s with the tail still sounding. 102 of the macros MP3s' 174 faults sit at those joins, in 55 sounds: 01-blanket-pad, 01-vinyl-choir, 03-gated-pad, 03-grid-keys, 03-neon-brass, 03-night-drive, 03-sunset-strings, 04-deep-field, 04-frozen-pluck, 04-granular-sky, 04-live-shimmer, 04-nebula-pad, 04-satellite-ping, 04-shimmer-drone, 04-solar-wind, 05-rain-chime, 06-concrete-pad, 06-furnace-drone, 06-siren, 07-juno-pad, 07-ob-strings, 08-future-chord, 08-riser, 08-supersaw, 10-chord-trigger, 10-euclid-pulse, 10-polyrhythm-pad, 10-step-filter, 11-bassoon, 11-cellos, 11-didgeridoo, 11-double-bass, 11-hand-chimes, 11-horn, 11-old-trombone, 11-pipe-organ, 11-recorders, 11-renaissance-organ, 11-solo-violin, 11-tenor-sax, 11-trombone, 11-trumpet, 11-tubular-glock, 11-violas, 11-violins, 11-wine-glasses, 13-fizz-melody, 13-glitch-pad, 13-sea-pad, 13-spiral-fm, 13-stutter-chords, 13-vocal-mask, 13-washed-poly, 13-wheel-stutter, 13-whisper-air.
- Files whose last millisecond is above -40 dBFS: briefs 45 of 100 phrases, 48 of 100 sweeps, 49 of 100 thirds (up to -20 dBFS); study 13 of 24 phrases and 13 of 24 sweeps; factory 8 phrases, 19 velocity files and 73 sweeps (28 sounds).
- The brief phrases cut that way: Melting Carillon, Bending Bowls, Bowl and Voice, Tin Monastery, Brass Engine, Trombone Cartridge, Trumpet to FM, Vowel Brass, Cello Undertow, Choir Undertow, Comb Undertow, Growl Undertow, Arcade Choir, Gate Clocks, Mallet Clocks, Triplet Tremor, Two Clocks, Backward Ghost, Ghost Piano, Hollow Bloom, Bit Choir, Lantern Choir, Paper Lungs, Throat Singers, Foundry Drone, Iron Choir, Rust Cathedral, Wind Organ Ruin, Chopped Speech, SID Talk, Table Talk, Talking Chords, Two Mouths, Moon Wavetables, Organ Tides, Three Currents, Tide Engine, Dulcimer Rain, Looping Plectrum, Mandola Haze, Tremolo Garden, Comb Whistle, Ocarina Steam, Steam Whistle, Vowel Whistle.
- The other MP3-only flags (53 sounds) are mostly these joins and codec effects around bright attacks.
- These are not the engine: the renders are cut at the length the page scripts ask for.
- Since this sweep the page scripts end every file with a 40 ms fade (`build/sound-study/audio.py`, `fade_end`), so the cut ends are gone.

## Fixes, by how many sounds each one cleans

A fade at every file end and before every join, in the page scripts: the most sounds.
- 10 to 50 ms at the end of each render before it is written or joined (`build/sound-study/audio.py`'s `write_wav`, `build/bank-review/make_page.py`'s join), or renders long enough for the tail to die.
- About 55 factory sounds' macros MP3s, 28 factory sounds' sweeps, about 50 brief takes and 13 study takes.
- No sound changes; only the page files.

A zero-slope (raised-cosine) re-attack of a sounding amplifier, in the engine: 25 sounds.
- 12 factory sounds and 13 brief takes in group A, plus the start bursts of Chip Bounce and FM Thump.
- Only renders with a retrigger of a sounding voice change; the rest stay bit for bit.
- Without the engine change: env1 attack 10 to 20 ms in each sound's bank text, which changes those sounds' attack.

A zero-slope shape for short amp attacks from silence: 4 sounds.
- Basic FM, Basic Sine, DX7 BASS 1, TX81Z LatelyBass.
- It changes every render with an attack under a few milliseconds, so it needs its own decision; longer attacks in those four sounds' bank text are the narrow alternative.

Small bank fixes: 2 sounds.
- Prophet-5 Sync II: a release longer than 4 ms.
- Riser: a smoother gate on its square LFO (a sine-ish shape or a short smoothing on the VCA amount), or the engine ramping gate changes over more than 32 samples.

## The kept takes

From `docs/research/sound-study/brief-picks.md` pages 1 to 4 and D421 (the study takes).
- Flagged for the group A cause: SID Squelch (3 to 10 clicks a file, worst -26 dBFS in the sweep), Slap String (22 to 43, worst -41), FM Scream (1 to 4, -56), Chip Bounce (5 to 8 bursts at mono note starts, -65 to -68 dB).
- Flagged as arp or mallet attacks, likely by design: Dulcimer Rain (13 bursts a file, worst -58 dB), Mallet Clocks (4 bursts, -39 to -43), Bending Bowls (one burst at 1.0 s in the phrase, -67).
- Flagged with one burst at a note start: Tine Weather (phrase and sweep, -69 to -70), Ember Clav (sweep only, -30, a bright first attack).
- Flagged with a burst inside a note: Looping Plectrum (sweep and third, -63 to -69).
- Folded Reese is still open in the picks.
- All 14 study takes in D421 are clean.
- Cut ends among the kept takes (last millisecond above -40 dBFS in one or more players): Paper Lungs, Throat Singers, Bit Choir, Tide Engine, Organ Tides, Three Currents, Tremolo Garden, Mandola Haze, Looping Plectrum, Dulcimer Rain, Iron Choir, Bending Bowls, Melting Carillon, Two Mouths, Chip Choir Lead, Arcade Choir, Game Boy Halo, Pressure Sync, Table Singer, Rolling Tines, Comb Whistle, Vowel Whistle, Mallet Clocks; study takes Glass Stops, Choir Bellows, Octave Wake, Velour Stack, Comb Fog, Folded Dusk, Step Halo, Drawbar Drift.

A second round of variant renders settled each flagged take; they are raw float renders of the page's own players (phrase, macro 1 sweep, third), one at a time, in `build/crackle/r2/` (`r2.py`, `r2_*.json`). Levels below are raw unless marked as the page's (the page adds the take's levelling gain: SID Squelch 8.2 dB, Chip Bounce 6.1, Slap String 5.2, Ember Clav 9.2, Looping Plectrum 4.9, Mallet Clocks 14.1).

### SID Squelch

The loudest flag of the sweep is a saw edge through a filter that its envelope has just opened wide and shuts again within one cycle: a tick where the sound should squelch. It is the take's settings, not an engine fault.
- At 3.0013 s (sample 144061) the output falls by 0.20 in 4 samples, 61 samples after the note-on of C3 at velocity 110; that is the residual of -16 dBFS on the page (-25 raw), -34 dBFS above 3 kHz raw.
- It is the note's first saw edge: the edge before it (143341) was rounded off by the closed filter; the next ones at 3.0147 s and 3.0256 s drop 0.128 and 0.038, their high band 6 and 27 dB lower. The low note (65 Hz gliding to 131 Hz) has an edge only every 8 to 15 ms, so one bright edge stands alone.
- Why the filter shuts so fast: env2 (attack 0.5 ms, decay 180 ms) falls on the default decay curve -0.6 (`Envelope.h` line 35; the segment at lines 210 to 238, curve times 8), which starts at nearly 5 times its mean slope, and the cutoff moves in octaves, so most of the opening is gone within 25 ms.
- The setting that brings it out is macro 1 (Cutoff, `mod = src=macro1 dst=p1.cutoff amount=0.35`): held at 0 and 0.125, only the retrigger ticks of group A remain (0.96, 1.68, 4.92, 5.52 s, -71 to -78 dBFS above 3 kHz); at 0.25 the 3.0 s note ticks (-42); at 0.375, 9 flags; at 0.5, 14; at 0.75, 23.
- The loudest ticks are the C3 notes on step-lane value 1 with velocity 110 (0.12, 1.08, 3.0 s), where env2 opens the filter furthest.
- Not the macro moving: the macro held at 0.52 gives the same ticks on the same samples as the sweep.
- Not the SID filter character (plain SVF: -30 at 3.0 s), the chip generator (a VA saw: the same kind of ticks), the step lane (a fixed depth: still 18 flags), the Drive, the glide, env2's attack (3 ms: the same), the resonance (0.3: the same) or the bit depth (the raw float render has the page's events).
- The clicks inside notes are the delay's echoes of these ticks, a dotted eighth (0.36 s at 125 BPM) later: 3.3613 s is 3.0013 s plus 0.36; without effects the high band at 3.36 s falls from -58 to -89 dBFS.
- Fix in the take's bank text, one line: `env2 = attack=0.5 decay=180 sustain=0 release=60 decayCurve=0.3`.
- With it, the sweep and the third keep only the two retrigger ticks (0.96 and 1.68 s, the queued re-attack fix); with `decayCurve=0` the sweep keeps 4 (two at -40 dBFS above 3 kHz) and the third 6; -0.3 hardly changes it (14 in the sweep, the 3.0 s tick kept).
- What it changes: the filter falls more slowly at first, so every note's squelch is longer and brighter in its first 50 ms; nothing outside the take.

### Looping Squelch

It shares the cause, through its looping env3 (attack 1 ms, decay 140 ms, the default -0.6 decay curve) on the ladder's cutoff: every loop restart opens the filter and shuts it within a cycle of the low note, one lone edge each time, in the phrase too.
- The phrase: 16 flags raw, -37 to -39 dBFS above 3 kHz at worst; the sweep 31.
- `env3 = attack=1 decay=140 sustain=0 release=50 loop=on decayCurve=0`: the phrase has none left and the sweep 3.
- Without the step lane on the cutoff 11 remain, with the loop off 12: the lane and the loop add to it, the curve is the cause.

### Ember Clav

Not a fault: the flag is the clav's bright attack on its highest note.
- The burst at 2.251 s (page -30 dB above 15 kHz) is G4 at velocity 108; with macro 1 held at 0.47 the same note at 4.65 s has it too.
- env2 sweeps the band-pass ladder (900 Hz, key tracking 0.5) towards its ceiling of 0.45 times the sample rate (`LadderProcessor.h` line 93) for about a millisecond, so the pulse wave's first edges reach above 15 kHz.
- With macro 1 at 0.6 to 1 the top end is as bright (-39 to -45 dB raw per 0.5 ms) but runs on into the next pulse edges 2.5 ms later; at 0.47 a dip follows the first edge, so the detector reads a lone burst. The sweep has 5 such places at -40 dB raw.
- Without the Drive insert the same ringing is there, below the floor; with macro 1 at 0 or 0.3 none is flagged.
- No fix; nothing changes.

### Looping Plectrum

Not a fault: the flags are the top end of the tremolo's own re-plucks at the detector's floor.
- The bursts (page -63 to -69 dB above 15 kHz) sit inside held chords, where env3 re-opens the ladder about 13 times a second.
- In the sweep without effects 196 separate places reach -70 dB above 15 kHz; the flagged ones stand 10 dB over their neighbours by chance and move with any change (a fresh render of the sweep flags none, without effects one, env3 attack 2 ms three).
- They lie more than 50 dB under the sound's peak. No fix; nothing changes.

### Mallet Clocks

Design: the burst at 7.1 s is in the kalimba's recording, not an arp step restarting a voice.
- The kalimba layer alone has it (-57 dB above 15 kHz raw, -43 on the page); the marimba layer alone is clean; without effects it is the same.
- A single A4 on the kalimba with its arp off has it at the same place, 4.5 ms after the note-on, so neither the arp, the stack nor the stutter of two clocks causes it.
- A4 plays the library zone `C:/ProgramData/CoolSynth/Library/plucked/kalimba/plucked/012.flac` (root 70, keys 69 to 71); the file itself has its tine strike at 4 ms at -38 dB above 15 kHz per 0.5 ms, after a small pre-strike at 2 ms.
- The manifest gives that zone +9.9 dB, the most of any kalimba zone, which is why A4 to B4 stand out over their neighbours.
- No fix in the take; the zone's gain is the library's matter.

### Slap String

Most of its click is the designed knock; the re-attack adds about 4 dB on the notes that restrike.
- Of the 21 notes after the first, 11 restrike a voice still sounding and 10 start a fresh one (the 60 ms release ends in the longer gaps).
- The fresh notes carry the knock alone (`g1 = String excite=click`, the amplifier opens at once on a generator that starts from rest): -69.2 dBFS above 3 kHz on average, 41 dB over the sound, all flagged.
- The restruck notes: -65.0 on average (worst -60.4), 45 dB over, all flagged.
- The raised-cosine re-attack (the queued fix, simulated at today's 0.5 ms): -69.4 (worst -64.4), 41 dB over, the same as the fresh notes; the click that is left is the knock and stays flagged, by design.
- Over 2 ms: -77.7 (worst -73.3), which also softens the knock.
- Simulation: two renders without effects, the take and the take with env1 held at 1 and the same release (so the voice ends and restarts on the same notes), the amplifier put back offline as `Envelope.h` computes it; the model matches the real render to 56 dB (`build/crackle/sim_knock.py`).

### Chip Bounce

Its bursts are the re-attack; its knock (the wooden bar) is design and not flagged.
- The 11 restruck notes have -78.0 dB above 15 kHz on average (worst -73.6) raw without effects; the 10 fresh notes -86.3: the re-attack adds about 8 dB there, and the page's bursts (-65 to -69) are all on restruck notes.
- Above 3 kHz the knock is the same on both (-51 dBFS, 14 dB over the sound on a restrike) and the detector does not flag it.
- The raised-cosine re-attack at today's 0.5 ms: -82.3 above 15 kHz (worst -78.8), 5 dB off; over 2 ms -84.0 (worst -79.9). On the page that puts them near -70 to -73 dB, at or under the detector's floor.
- The model matches the real render to 58 dB.

## What is not settled

- The engine fix was simulated, not built; a build and a full render compare are needed to confirm the bit-for-bit claim and the Slap String and Chip Bounce figures.
- Pure Sub's legato pitch step without glide: a click on a sine at a jump in frequency; whether a tiny glide or a phase-continuous jump is wanted is a design question.
- How much of Donk's and Wooden Rubber's start click is designed knock: not simulated (the same method as Slap String would answer it).
- Gated Pad's gate edges sit below the -70 dBFS burst floor; not checked by ear.
- Codec effects in the MP3s were not separated one by one from real clicks.
- Whether the SID Squelch and Looping Squelch fixes keep what the user liked: they change the squelch, so they are the user's to hear.

## Sources

- Retriggering from the current level and the click of a fast amplifier move, worst on low sounds: [Moog forum, Minitaur retrigger](https://forum.moogmusic.com/t/minitaur-make-attack-reset-on-every-key-press/13217), [KVR, Mini V3 envelopes](https://www.kvraudio.com/forum/viewtopic.php?p=8744690), [Logic Pro, mono envelope triggering](https://help.apple.com/logicpro/mac/10.4/en.lproj/lgsi05e6c72a.html).
- Click detection by thresholding the residual of an autoregressive (linear) predictor: [Oudre, IPOL 2015](https://www.ipol.im/pub/art/2015/64/), [Özdoğru, AR click detectors compared](https://mmtg.fel.cvut.cz/wp-content/uploads/2022/07/NS_047_Ozdogru.pdf).
- The Folder's first-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bivic, DAFx 2016) and its use on wavefolders: [Esqueda et al., Lockhart and Serge wavefolders](https://acris.aalto.fi/ws/portalfiles/portal/16820117/esqueda_et_al_applsci_07_01328_v2_1.pdf), [Chowdhury, ADAA notebook](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html).
