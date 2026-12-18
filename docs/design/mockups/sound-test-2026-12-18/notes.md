# Sound test, 2026-12-18 (D586)

Acid and Succession 808 rebuilt from CoolSynth's ordinary parts, beside today's machine sounds.
The page is index.html; the sounds are in sound-test.csbank, rendered with today's Debug CoolSynthRender (0.19.0 tree).
Each pair was rendered on the same notes, measured and tuned in about six rounds; the factory bank is untouched.

## What each replacement is made of

Acid (own parts)
- VA saw an octave down, into the Ladder on LP24: cutoff 500 Hz, resonance 0.75, drive 0, key track 0, Bass 0.7.
- Env 2 (attack 0, decay 910 ms straight, release 380 ms) on the cutoff through EG int 0.11.
- Legato with glide 40 ms and Glide Legato on: overlapping notes slide, separate notes do not.
- Velocity is the accent, all through the Matrix: velocity (exponential) times Env 2 on the cutoff (0.2), velocity on Env 2's time (-0.594, so 380 ms at velocity 90 and 200 ms at 120), on resonance (0.12), and on G1's level (1, through velocity again); Env 1 velocity 1.
- The same Drive insert (0.3, mix 0.7); mix level -13.2 dB.
- Macros keep their jobs: Cutoff on the ladder's cutoff (0.088, the 303's 0.9 octave), Squelch on resonance and on Env 2 to cutoff, Decay on Env 2's time, Wobble as today.

Succession 808, Kick Modern
- Kick source on Modern: decay 1300 ms, punch 5 semitones, punch time 65 ms, sigh 0, click 0.2, tone 0.17, drive 6 dB, one shot, two octaves down; mono.
- Through the Matrix the key moves G1's level (2 x 1.0), punch time (0.8) and decay (0.105): today's circuit rings longer, sags longer and plays louder on higher notes.
- Same Drive insert and macros as today; mix level -6.2 dB.

Succession 808, VA sine
- VA sine two octaves down; Ladder LP12 at 600 Hz, no resonance, as the Tone filter, its drive for Grit.
- Env 2 on Pitch (EG Target Pitch, EG int 0.25 = 12 semitones, 8 ms): the punch; velocity adds a little through the Matrix.
- Env 3 through the Matrix on pitch (0.085 = 4.1 semitones, 520 ms, curve -1): the circuit's slow sag.
- One-shot amp envelope, decay 1450 ms, curve -1; mono; key on level (2 x 1.0), on Env 3's time (2 x 0.67) and Env 1's time (0.2); mix level -7.6 dB.

## What was measured, old against new

Loudness by BS.1770 integrated loudness on the phrases, matched within 0.5 dB.
- Acid phrase 0.0 dB, with the Cutoff macro at 0.7 0.2 dB under; 808 line 0.2 dB under for both candidates.

Acid: the resonance peak and the cutoff from the saw's harmonics, per note and over single notes.
- On plain notes the peak falls from 2.0 kHz to 0.8 kHz in 250 ms, the same Hz as today's at 5, 15, 40, 80, 150 and 250 ms.
- Brightness over the phrase (median spectral centroid) within 0.03 octave with the macro at 0.7; slides arrive within about 10 ms of today's.
- Accents: 8 dB over a plain note (today 10); their filter opens to about 5 kHz (today 6); resonance peak +8 to +13 dB over the fundamental (today +14 to +17).

Succession 808: the pitch per period (zero crossings), the level and the decay time on an E1 and an E2 note.
- Pitch 25 ms in: today +2.9 semitones, Kick Modern +2.3, VA sine +2.7; on the note by 150 ms on E1 for all three.
- E2 at 100 ms: today +1.7, Kick +1.5, VA +1.2; decay to -60 dB 1.40 s, 1.38, 1.32 (E1: 1.26, 1.24, 1.18).

Clicks, the project's detector (build/crackle/detect.py) on every render and every page file.
- Acid, old and new, every file: clean.
- 808 line today: 9 clicks, one at each restrike and the start (-45 dBFS above 3 kHz).
- 808 line Kick Modern: 1 to 2 at restrikes where today has one (-54 to -55 dBFS); VA sine: 7 to 9 at restrikes and the start, all where today has one (-59 to -60 dBFS); single notes clean, except one faint corner 4 ms into the VA sine's E1 (-78 dBFS), where today's E1 has its onset click (-53 dBFS).
- No click where today's has none, so nothing was repaired.

## What still differs, and why

- The accents: plain notes and accents go through one ladder, so a louder accent drives it harder and its resonance flattens; today's 303 adds accent after its filter and sweeps the filter further.
- An accent on a slid-into note: legato does not restart the voice, so the new note's velocity changes nothing; on the 303 accent is per step.
- Single plain Acid notes come out 2 to 3 dB louder than today's, because the phrase is matched and accents add less.
- The ladder's resonance stays strong as the filter closes (+17 dB at 250 ms, today +10): the 303's diode ladder loses resonance at low cutoff, the Moog-style ladder does not.
- Succession 808: a note struck into a ringing one sags less than today's (+0.5 against +1.6 semitones at 150 ms): the circuit's sag depends on the charge left in it, the envelopes restart the same way each time.
- Kick Modern has one pitch sweep, so today's very fast first jump (6 ms) and its slower sag become one 65 ms fall; the VA sine has both.

## What the synth lacks, as parts every sound could use

- A diode ladder filter type (18 dB, resonance that thins as the cutoff falls): the Acid's resonance would fade from +17 to about +10 dB as today's, and accents would keep their peak.
- Accent as a voice setting (a velocity threshold that adds level after the filter, more envelope and a shorter decay, per note even when legato): accents 10 dB over plain notes instead of 8, the slid-into accent heard, the single notes level with today's.
- Slide as a per-note voice setting (a note marked to glide, apart from playing legato): the same slides as now, without needing overlapping notes in a sequence or arpeggio.
- A matrix destination for EG int: Squelch and accent could move the envelope amount itself rather than a second envelope route; the sound would not change, the patch would be simpler.

## Own parts, 0.20.0 (D588): the Acid on the Diode, Accent and Slide

A third Acid, on the parts 0.20.0 adds, beside the first replacement; rendered with the 0.20.0 Debug CoolSynthRender.

What it is made of
- VA saw an octave down into the Diode: cutoff 450 Hz (the resonant peak), resonance 1.0, drive 0, key track 0.
- Env 2 (attack 0, decay 400 ms straight) on the cutoff through EG int 0.25.
- Accent 25 % from velocity 100: louder by 1.25, EG int x 1.5 (up to x 1.75 over close accents), Env 2's decay towards 200 ms.
- Slide 60 ms into overlapping notes, Glide 0, legato; separate notes jump.
- One Matrix row: velocity (exponential, through velocity again) on G1's level, as the first replacement had; Accent alone at 25 % adds 2 dB.
- The same Drive insert (0.3, mix 0.7) and macros; mix level -9.6 dB; Env 1 release 20 ms (12 ms left a -73 dBFS corner at the note-off of the low note).

What was measured against today's
- Loudness (BS.1770): phrase 0.0 dB, Cutoff macro at 0.7 0.4 dB under, the single A1 1.8 dB over, A2 0.6 dB over (the first replacement: 0.0, 0.2 under, 2.3 and 2.8 over).
- The resonance peak over a single note, 5 to 250 ms: A1 2.4 kHz to 0.83 kHz (today 2.2 to 0.83), A2 2.3 to 0.77 (today 2.1 to 0.77); its height +12 falling to +11 dB on A1 (today +15 to +12), +17 to +12 on A2 (today +18 to +10). The first replacement held +17 dB at 250 ms.
- Brightness over the phrase (median spectral centroid): 0.13 octave under today's; 0.32 under with the macro at 0.7 (the first replacement: within 0.03).
- Accents: about 8 dB over a plain note (today 10, the first replacement 8); the filter opens further than today's at first (about 8 kHz against 6) and its peak keeps +11 to +17 dB (today +13 to +18, the first replacement +8 to +13).
- Slides: into the next note in about 60 ms, the same for a whole tone and a fifth; the unslid step jumps, as today.
- Clicks, the project's detector on the four renders and the four page files: clean.

What still differs
- A slid-into accent is less than 1 dB louder (today 7): legato keeps the velocity row's level of the note before; Accent's own 25 % does arrive.
- The accent's level and its envelope dose move together (one Accent amount); today's 303 sets them apart, so a louder accent here also opens the filter further.
- Brightness with the macro at 0.7 is 0.3 octave under today's: the Diode's Cutoff macro range was kept as the Ladder's.
