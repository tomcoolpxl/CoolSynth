# Crackle in the renders: Folded Reese, a detector, a sweep

The user heard crackle in the brief take Folded Reese (its Phrase player on `build/sound-study/listen/briefs-3.html`) and said small crackles turn up now and then.
This paper finds the cause in Folded Reese, builds a detector for the general kinds, and runs it over every render there is.
The tools and every variant render are in `build/crackle/` (not committed); the renderer is a copy of `build/sound-study/CoolSynthRender.exe` (same file, MD5 b12a2964...).
No engine, app, bank or sound was changed.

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

The same cause explains the other agent's Rust Bass lead (factory, mono, env1 attack 1 ms, release 90 ms, a note every 0.25 s): one click per note change, -58 to -79 dBFS above 3 kHz, 31 to 52 dB over the sound; without its Folder the same; legato with overlapping keys none; poly only on the repeated keys (0.25 s, 1.25 s); attack 10 ms about 17 dB less.

## Sources

- Retriggering from the current level and the click of a fast amplifier move, worst on low sounds: [Moog forum, Minitaur retrigger](https://forum.moogmusic.com/t/minitaur-make-attack-reset-on-every-key-press/13217), [KVR, Mini V3 envelopes](https://www.kvraudio.com/forum/viewtopic.php?p=8744690), [Logic Pro, mono envelope triggering](https://help.apple.com/logicpro/mac/10.4/en.lproj/lgsi05e6c72a.html).
- Click detection by thresholding the residual of an autoregressive (linear) predictor: [Oudre, IPOL 2015](https://www.ipol.im/pub/art/2015/64/), [Özdoğru, AR click detectors compared](https://mmtg.fel.cvut.cz/wp-content/uploads/2022/07/NS_047_Ozdogru.pdf).
- The Folder's first-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bivic, DAFx 2016) and its use on wavefolders: [Esqueda et al., Lockhart and Serge wavefolders](https://acris.aalto.fi/ws/portalfiles/portal/16820117/esqueda_et_al_applsci_07_01328_v2_1.pdf), [Chowdhury, ADAA notebook](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html).

The detector and the sweep follow in the next version of this paper.
