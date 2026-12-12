# Distortion: what CoolSynth has, how others do it, the user's questions

The user's question, 2026-12-12: "I'm often looking when I build a sound with cool synth to add distortion at the end... electrical guitar distortion, other distortion, the usual. How do I do that? Should we add something? How do other synths do it? Or we have enough and it's just other names?"
Written from the engine and the panel as they are on `main` at 9cd3576, two research passes online (sources at the end) and the drawings in `docs/design/mockups/coolsynth-etched-distortion-picks.html`. Nothing was built, run or rendered.

The short answer.
- Round saturation, hard clipping, a tube-like even-harmonic drive, wavefolding and bit crushing are there, under Drive, Folder, Crusher and LoFi.
- An overdrive pedal's clipping, a fuzz, a guitar amp's tone stack and a speaker cabinet are not; they are not other names for anything CoolSynth has.
- The Drive effect, the one most players reach for "at the end", is the plainest of all: one symmetric round curve, two knobs, its tone tied to Amount.

## What distorts in CoolSynth today

The lead's first answer, checked against the code. Corrected:
- The Drive effect is not "at the end of the chain": it is one of 14 effect types for any of a layer's six slots (I1 to I6) or the master's six (F1 to F6), in any order; "at the end" is whichever slot one fills last.
- The shapers are per voice, not per layer: three processor slots P1 to P3 run in series on each voice's mix, before its amp envelope.
- The EQ is not three shelves: a low shelf at 150 Hz and a high shelf at 6 kHz (each ±12 dB) and a Tilt of ±6 dB made of two shelves at 1 kHz.
- The Ladder's distortion is not only its Drive knob: every stage has its own tanh, as a transistor ladder does.
- The rest was right: no amp model, no cabinet, no fuzz.

The signal path.
- Each voice: generators G1 to G3, then P1 to P3 in series, then the amp envelope. The voices run near 96 kHz (twice the host's rate up to 48 kHz; `Part.h` oversampleFor), then a half-band decimator.
- Each layer: its voices summed, then I1 to I6 at the host's rate.
- The master: both layers mixed, then F1 to F6, then the master gain.
- So a shaper in P1 to P3 distorts each note alone (a chord does not intermodulate); an effect in I or F distorts the chord as one signal, as a guitar amp does.

Every part that distorts, with its settings.
- Drive effect (`GlobalFxRack.cpp` processDrive; the panel's main knobs Amount, Mix).
  - Amount 0 to 100 % sets a pre-gain of 1 to 16 (0 to +24 dB); the curve is tanh(g x) / tanh(g), symmetric, odd harmonics only.
  - Peak-normalised, not loudness-matched: a full-scale peak leaves at full scale, but quiet parts come up by as much as the gain, +14.8 dB at the default 30 %, +24.1 dB at 100 %. It squashes as much as it distorts.
  - Tone is not a knob: a one-pole low-pass after the curve closes from 20 kHz at Amount 0 to 8 kHz at 100 %.
  - 2x oversampled with half-band filters, no antiderivative anti-aliasing; Mix blends at the 2x rate so dry and wet share the filters.
  - Used in 20 factory sounds (Amount 0.05 to 0.6, most at 0.2 to 0.3).
- Drive shaper (`ShaperProcessors.h` DriveProcessor; Drive, Curve, Tone, Mix), per voice.
  - Drive 0 to 36 dB into a gain of 0.25 x 10^(dB / 20), so 0 dB is nearly clean; peak-normalised as the effect.
  - Curve: Soft (tanh), Hard (a clipper), Tube (tanh with a fixed bias of 0.35, even harmonics, its DC taken out by a 10 Hz blocker that starts at 100 Hz on a fresh note).
  - Tone: a one-pole low-pass after the curve, open down to 1 kHz. Mix with the clean signal delayed to match.
  - First-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bivic, DAFx 2016) at the voice's 96 kHz.
  - In 17 factory sounds.
- Folder (Drive 0 to 30 dB, Symmetry -1 to 1, Mix), per voice: a sine folder sin(πu / 2) with antiderivative anti-aliasing and a DC blocker. In 5 sounds.
- Crusher (Bits 1 to 16, Rate 1 to 48 kHz, Mix), per voice: sample-and-hold and rounding, aliasing on purpose. In 8 sounds.
- Ladder (`LadderProcessor.h`): Drive 0 to 24 dB into a peak-normalised tanh before the filter; a tanh in each of the four stages and at the input pair (Huovilainen); self-oscillation limited by them.
- SVF (`SvfProcessor.h`): Drive 0 to 24 dB, the same stage before the filter; a soft limit on the band state; its SID 6581 character adds the chip's uneven clipping of its stages.
- LoFi effect: Wow, Flutter, Hiss, Crackle, Bandwidth (a 2-pole Butterworth low-pass, 20 kHz down to 1.5 kHz), Bits, Rate, Mix; 6 ms of delay on both paths.
- Kick generator: Drive 0 to 24 dB, a cubic soft clip with antiderivative anti-aliasing.
- TB-303 generator (Open303's model): its square is the saw through a tanh with an offset; no drive knob.
- Not distortion but in the chain: Compressor (Amount: threshold 0 to -24 dB, ratio 1 to 6, knee 6 dB; Mix) and EQ (above).
- No effect is a filter: after a layer's or the master's distortion the only tone controls are the EQ's shelves, LoFi's Bandwidth and the Drive effect's fixed tone.

What the shared engine holds that CoolSynth does not use for distortion yet.
- `CircuitWdf.h`: a wave digital filter solver for whole circuits with an R-type root (Werner's thesis), Newton's method at the root, SPICE's junction limiting. Its parts: resistors, capacitors, sources, ideal and finite op-amps with rail clamps (`addOpAmp`), diodes (`addDiode`, Shockley), back-to-back diode pairs as one port (`addDiodePair`, "a soft clipper"), NPN and PNP transistors (`addTransistor`, `addPnpTransistor`, Ebers-Moll with Early effect and base recombination), a JFET channel.
  - Every part of a Tube Screamer's clipping stage, a DS-1 or RAT diode clipper and a Fuzz Face is there. Missing: germanium leakage (a germanium Fuzz Face's bias drift) and any tube.
  - Its cost on record: the TB-303 filter's loop, the heaviest circuit, some 2.2 µs a sample at 192 kHz (`Tb303Filter.h`). A pedal's few parts were not measured.
- `Tb303Output.h`: the 303's output mixer, which clips on one side at high VOLUME, as real units do; used by the CoolSynth 303 app, not by CoolSynth's TB-303 generator.
- `Tb303Vca.h`, `Tb303Filter.h`, `Tb303Voice.h`: the 303 as its circuit, in the 303 app only.
- `Tr909BassDrum.h`: the 909 body's triangle rounded by a diode pair (used by the Kick generator).
- No tube (triode or pentode) model, no tone stack, no convolution or cabinet anywhere in the engine.

## Recipes with what exists

Each as cards on the panel, in slot order. "Per voice" recipes suit a lead or bass line (with Notes on Mono one voice is the whole layer); chords want the effect slots.

A warm overdrive (keys, pads, bass).
- Per voice: P1 Drive, Curve Tube, Drive 12 to 18 dB, Tone 60 to 70 %, Mix 100 %; the filter after it (P2 Ladder) so the filter tames the new harmonics.
- On the layer: I1 Drive, Amount 25 to 35 %, Mix 100 %; I2 EQ High -3 dB.
- How close: close for saturation. Missing: a Bias to set how much even harmonic (Tube's is fixed), a Tone before the curve, level matching (the effect brings quiet parts up 15 dB).

A hard modern distortion.
- Per voice: P1 SVF, HP, Cutoff 150 Hz, Resonance 0 % (tightens the low end before the clipper); P2 Drive, Curve Hard, Drive 30 to 36 dB, Tone 55 %; P3 Ladder LP24, Cutoff 6 kHz, Resonance 0 %, Key Track 0 %.
- On the layer: I1 Drive, Amount 80 to 100 %, then I2 EQ Tilt -3, High -6 dB.
- How close: per voice, clean and hard, no audible aliasing. On the layer only the round curve exists, so chords get a squashed, round distortion, never a hard one, and no tighten before it.

A fuzz.
- Per voice: P1 Drive, Curve Tube, Drive 36 dB, Tone 100 %; P2 SVF, LP>HP, Cutoff 1 kHz, Resonance 0 %, Morph 30 % (a mid scoop, the Big Muff's tone stack's blend of a low-pass and a high-pass: about -11 dB at 1 kHz, worked out from the filter's equations, not measured); P3 Ladder LP24, Cutoff 3 kHz.
- How close: halfway. The square, uneven wave and the scoop are there. Missing: a fuzz's sputter and gating at the end of a note, its cleanup when played softer, its octave colour; the Tube bias is fixed.

A guitar-amp-like lead.
- Layer on Mono. G1 VA saw (or a pulse at 30 %).
- P1 SVF, HP, Cutoff 100 Hz, Resonance 0 % (an amp's input coupling; tight low end).
- P2 Drive, Curve Tube, Drive 30 dB, Tone 100 %, Mix 100 %.
- P3 Ladder LP24, Cutoff 4.5 kHz, Resonance 25 %, Bass 100 %, Key Track 0 % (the speaker's fall of 24 dB an octave above 4.5 kHz with a small peak under it; Bass at 100 % keeps the low end the resonance would take).
- I1 EQ Low -2 dB, Tilt 0, High -6 dB; I2 Room, Size small, Mix 10 to 15 % (the microphone's room); I3 Delay.
- How close: the broad shape of a mic'd cabinet (Yeh 2008: a 16th-order fit gives only that much too). Missing: the tone stack's mid notch and how Bass, Mid and Treble move together; the cabinet's peaks and dips between 1 and 5 kHz, which are its character; an amp's sag and the power stage; and on chords, the intermodulation of one amp (per voice it never happens).
- For chords on the layer: I1 Drive Amount 70 %, I2 LoFi Wow 0, Flutter 0, Bandwidth 46 % (5 kHz), Bits 16, Mix 100 %, I3 EQ High -12 dB. The top then falls about as a cabinet's does by 10 kHz (-26 against -24 dB), but at 2.5 kHz it is -3.5 dB where a cabinet peaks near +5; no low resonance. LoFi's 6 ms delay is on both its paths, harmless here.

A bit-crushed one.
- Per voice: P2 Crusher, Bits 6 to 8, Rate 8 to 12 kHz, Mix 60 to 100 %, after the filter.
- On the layer: I1 LoFi, Wow 0 %, Flutter 0 %, Bandwidth 100 %, Bits 8, Rate 11 kHz, Mix 100 %.
- How close: complete; this is what Hive's Corrode and Phase Plant's Bitcrush do.

Can three shelves stand in for a cabinet? No.
- A speaker falls 18 to 24 dB an octave and more above about 5 kHz (Celestion's Vintage 30 data sheet: 70 Hz to 5 kHz, some 25 dB down between 4.5 and 8 kHz) and has a resonance near 70 to 100 Hz and peaks and dips from 1 to 5 kHz (Yeh, Bank, Karjalainen 2008; Valve Wizard).
- A shelf stops falling at its gain (-12 dB at most here) and makes no peak. With LoFi's 12 dB an octave the top comes near; the peak and the low resonance stay missing (the drawing's Part 4 C, from the EQ's and LoFi's own responses).
- Per voice, the Ladder's LP24 with a little resonance is the nearest stand-in today.

## How others do it

The core five.
- Serum 2 (Xfer): one Distortion module in an effects rack after the voices (Tube, the default, Downsample, X-Shaper, X-Shaper Asym and others, 13 or 14 modes; Serum 2 adds Overdrive and a DC bias), a filter Off, Pre or Post with F, Q and a morph, Drive and Mix; per voice, warp modes and a filter Drive with a Clean mode. No amp or cabinet.
  - Sources: s3.amazonaws.com/decembercymatics/Serum_Manual.pdf p.22 and 24; static.xferrecords.com/Serum%202%20What's%20New.pdf pp.7-13; musicradar.com/how-to/a-quick-guide-to-xfer-records-serums-effects ("a powerful beast in the right hands"). The other mode names (SoftClip, HardClip, Diode 1 and 2, Fold, Rectify) rest on third-party pages only.
- Phase Plant with Kilohearts snapins: Distortion (overdrive, saturate, foldback, sine, hard clip, quantize; Drive, Bias, Spread, Dynamics, Mix), Faturator (Drive, Fuzz, Color before the distortion, Mix), Bitcrush, a Ladder filter with transistor or diode topology and Saturate, Drive, Bias. A per-voice distortion in the generator chain; effect lanes on the mix or per voice with Poly. No amp or cabinet.
  - Sources: kilohearts.com/docs/snapins, kilohearts.com/products/distortion, kilohearts.com/docs/faturator, kilohearts.com/docs/phase_plant. Opinions mixed: Attack praises distortion at the generator, a KVR user finds the Distortion plain (both search text only).
- Pigments (Arturia): since 3.5 a Distortion of 16 algorithms with a multimode filter before or after the clipper, a Dark switch and automatic level compensation (only "Soft Clip" confirmed by name); Pigments 7's Rage filter distorts inside its feedback, per voice (Diode, Distortion, SoftClip, Tape, Transistor); 2 insert busses and a send, 3 slots each. No amp or cabinet.
  - Sources: delamar.de/test/arturia-pigments-3-5-test/; gearnews.com (Pigments 3.5); soundonsound.com/reviews/arturia-pigments-7 (the Rage modes "all very musical"); attackmagazine.com (Pigments 7 review); arturia.com Pigments overview.
- u-he Hive 2 and Diva: Hive's Distortion has Soft Clip, Hard Clip, Foldback and Corrode (a crusher), with Amount, Tone (a tilt before the curve) and Mix, in one global, reorderable chain. Diva has no distortion effect: its grit is per voice, five filter models driven by their circuits and the mixer's Feedback. No amp or cabinet.
  - Sources: dl.u-he.com/manuals/plugins/hive/Hive-user-guide.pdf pp.9, 53-54; dl.u-he.com/manuals/plugins/diva/Diva-user-guide.pdf pp.24, 31-32; u-he.com/products/diva.
- FabFilter Twin 3: a one-knob Drive (saturation in its lower half, amp-like distortion in its upper half), switched before all effects or after them, before the compressor; most of its drive lives in 11 filter styles (Smooth, Raw, Hard, Tube, Metal and so on). No amp or cabinet.
  - Sources: fabfilter.com/help/twin/using/fxsection; fabfilter.com/help/twin/using/filters; soundonsound.com/reviews/fabfilter-twin-3 (no verdict on the drive's sound).

The best regarded for distortion itself.
- Soundtoys Decapitator: five styles after real preamps (A Ampex 350, E Chandler/EMI TG, N Neve 1057, T and P a Culture Vulture's triode and pentode), Drive and Punish before, Low Cut with Thump and a Tone tilt before, High Cut after with Steep (6 or 30 dB an octave; the manual suggests 4 to 5 kHz with Steep as a cabinet), Auto gain, Mix. No cabinet.
  - Sources: soundtoys.com/wp-content/uploads/Decapitator-Manual.pdf pp.5-10; tapeop.com/reviews/gear/105/decapitator-saturation-plug-in (a reviewer's favourite on nearly every mix); musicradar.com/news/best-saturation-plugins (first).
- FabFilter Saturn 2: families Tube, Tape, Amplifier, Transformer, Saturation and the effects Smudge, Breakdown, Foldback, Rectify, Destroy (28 styles by retailers' count), up to six bands each with Drive and auto level, Tone after the curve (bass, mid, treble, presence), Feedback, Dynamics, Mix. Amp styles are characters, not amp models; no cabinet.
  - Sources: fabfilter.com/help/ffsaturn2-manual.pdf pp.3, 11; fabfilter.com/help/saturn/using/bandcontrols; tapeop.com/reviews/gear/139/saturn-2-saturation-and-distortion-plug-in; attackmagazine.com/reviews/gear-software/fabfilter-saturn-2/ ("sounds gorgeous"); MusicRadar's guide, second.
- Ableton Live 12: Roar (12 shapers: Soft Sine, Digital Clip, Bit Crusher, Diode Clipper, Tube Preamp, Half and Full Wave Rectifier, Polynomial, Fractal, Tri Fold, Noise Injection, Shards; per stage Amount, Bias and a filter with a Pre switch; a global Tone tilt with Color Compensation mirrored after the curve; serial, parallel, multiband, mid-side and feedback routings), Pedal (Overdrive, Distortion, Fuzz with Bass, Mid, Treble, Sub), Amp (Clean, Boost, Blues, Rock, Lead, Heavy, Bass) and Cabinet (5 cabinets, three mic positions, dynamic or condenser), to be placed after Amp.
  - Sources: ableton.com/en/manual/live-audio-effect-reference/; ableton.com/en/packs/roar/; musicradar.com/news/ultimate-guide-to-ableton-live-12-roar (perhaps Live 12's best addition); soundonsound.com/techniques/ableton-live-12-roar ("genuinely different and deceptively powerful").
- Also read: Arturia Dist Coldfire (two engines of Tape, Tube, Transistor, Transformer, Rectifier, Germanium, Force, Bit Crusher, Bit Inverter, Wavefolder, Waveshaper; pre filter and post EQ; soundonsound.com/reviews/arturia-dist-coldfire, "one of the most comprehensive"); Logic's Amp Designer (20+ amps with their cabinets and seven mics) and Pedalboard (Candy Fuzz, Fuzz Machine, Happy Face Fuzz, Hi-Drive, Rawk! Distortion, Tube Burner, Vintage Drive and more; help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcef14a41e5.html).

What they share.
- The effect is called Distortion (Serum, Hive, Pigments, Phase Plant, Coldfire) and has a type list; the types run from round (Soft, Tube) through hard (Hard Clip, Diode) to fold, rectify and crush.
- Nearly all put a tone or filter before the curve and a cut or tone after it; several mirror the tone after the curve (Roar's Color Compensation, Pigments' level compensation, Decapitator's Auto).
- A Bias or asymmetry control is common (Phase Plant, Roar, Serum 2, Saturn's Tube styles).
- Amps and cabinets live in the DAWs and guitar tools (Ableton, Logic), never in the synths; where they exist the cabinet is its own device after the amp.

## The standard technique

- A distortion that sounds good is a filter, a memoryless curve, a filter, run oversampled (Yeh's thesis, Figure 1.2 and section 1.3; Blue Cat Destructor's manual on pre- and post-filters).
- Aliasing: first-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bivic, DAFx-16) lets a hard clipper reach about 46.5 dB SNR at 4x instead of 12x; with 4x oversampling aliasing is "practically a non-issue even for a hard clipper" (Vicanek 2024). Without it, 8x to 10x is usual (Yeh; the Line 6 patent's 8x). CoolSynth's shapers already use first-order ADAA at 96 kHz; the Drive effect has 2x and none.
- Pre- and de-emphasis: a tilt or band boost before the curve decides which frequencies clip; the mirror after it restores the balance. Lows cut before the clipper keep bass from eating the headroom and muddying the top (the Tube Screamer's own 720 Hz pre-emphasis, eCircuitCenter).
- Even harmonics come from asymmetry: a bias into the curve, then a DC blocker (Pakarinen and Yeh 2009; Julius Smith's DC blocker, R = 0.995 at 44.1 kHz, about 35 Hz; keep it near 5 to 20 Hz for bass). A bias that follows the envelope gives a tube's sag and "blocking".
- Level: a post-gain to keep the loudness (Yeh's g); a fixed 1 / drive overcorrects at high drive, so a per-curve calibration or RMS matching.
- Guitar amps: input high-pass, two or three triode stages with coupling high-passes, the tone stack (Yeh and Smith's exact third-order Bassman stack; at Bass, Mid and Treble 0.5 its notch is 726 Hz, 10.8 dB under its top, as computed for the drawing, matching the paper's Figure 2), a push-pull power stage with sag, the output transformer, the cabinet.
- Cabinets: an impulse response of 20 to 43 ms (Sound On Sound, Colin Cartmell; 2048 samples at 48 kHz), or a filter model whose broad shape needs a resonant high-pass near 70 to 100 Hz, peaks between 1 and 4 kHz and a low-pass of 24 dB an octave or steeper near 4.5 to 6 kHz (Yeh, Bank, Karjalainen 2008; valvewizard.co.uk/cabsim.html).
- Circuits as wave digital filters: chowdsp_wdf runs a diode clipper at 2.04 s per 1000 s of 48 kHz audio (Chowdhury, arXiv 2210.12554); implicit solvers stay stable at 8x where explicit ones need 30x and more (Yeh, Abel, Smith, DAFx-07).

## No engine work: what names, hints and factory sounds can solve

- Hint lines on the type pickers and the cards: the Drive effect "round saturation on the layer's mix; Tone closes as Amount rises"; the Drive shaper "per note: Soft, Hard or Tube; put a filter after it"; the Folder and Crusher likewise.
- A short section for the player in `docs/interface-v3.md` or the README: the recipes above, in two lines each.
- Factory sounds that teach it, built from the recipes: a crunch keys sound (Tube shaper, Drive effect at 30 %), a fuzz lead (the fuzz recipe), an amp lead (the amp recipe) and a crushed one. None of the 209 sounds today is a guitar-like distortion; the heaviest Drive effect is Amount 0.6.
- Found on the way: a knob's value line is 48 px; "Ping-Pong" (the Delay's Mode, a main knob) measures 54 px at the value's 10 px PlexMono and is cut on the panel (Knob.cpp numberArea, shapedText without ellipses). Not checked on the running app.

## Curves or circuits in the references

Asked for Q2: is each reference's distortion a static curve (a waveshaper, with filters and oversampling around it), a dynamic model (its behaviour moves with the level: a bias shift, sag, an envelope) or a modelled circuit (the maker names components or circuit modelling)?
Only the makers' own words decide the class; where they say nothing, it is "not stated".

The core five.
- Serum 2: one Distortion module of "13 types of distortion, including two dual-waveshaper modes" (Serum 2 User Guide p.167, xferrecords.com/manual/serum-2).
  - X-Shaper and X-Shaper Asym are drawn curves that Drive morphs between: static curves. Downsample lowers the sample rate.
  - Tube, the default, and the other modes: not stated. The guide does not list them.
  - Serum 2 adds an Overdrive mode and a fixed DC bias (static.xferrecords.com/Serum%202%20What's%20New.pdf). Its new filters are "virtual analog"; circuit modelling not stated.
- Phase Plant: the Distortion snapin's six types: not stated (kilohearts.com/docs/snapins).
  - Its Bias is a fixed "DC offset" before the curve. Its Dynamics restores the input's level contour ("preserve the dynamics of the input"); the curve itself does not move.
  - Faturator "preserves the dynamics of your sound"; how is not stated (kilohearts.com/docs/faturator).
  - The nearest to a circuit is a filter: the Ladder snapin "Simulates saturation of electronic components".
- Pigments 7: the Distortion effect has "Sixteen distortion types" from "soft clipping to analog tape", drawn as a transfer curve. The class is not stated, and the manual names none of the 16 (Pigments manual 7.0 p.195, downloads.arturia.net/products/pigments/manual/pigments_Manual_7_0_0_EN.pdf).
  - The Rage filter puts a clipper inside "a feedback loop designed to feed the resonance" (p.164).
  - Its five modes: Diode "sharp, asymmetric clipping", Distortion, Softclip, Tape and Transistor. Circuit modelling not stated.
  - Rage changes with level because of the loop, not because of a modelled part.
- Hive 2: Soft Clip "Smoothly compresses peaks", Hard Clip "chops off the top and bottom", Foldback reflects the peaks: static curves by the maker's description. Corrode is a crusher (Hive user guide p.54, dl.u-he.com/manuals/plugins/hive/Hive-user-guide.pdf).
  - The circuit wording is in its filters: the Dirty engine's "Sallen-Key diode ring", whose resonance "depends on the Input gain" (pp.9, 28).
- Diva: no distortion effect.
  - Its filters are modelled circuits, "methods from industrial circuit simulators (e.g. PSpice)" (Diva user guide p.6, dl.u-he.com/manuals/plugins/diva/Diva-user-guide.pdf).
  - They depend on level: the Bite filter's tone "is highly dependent on input signal levels" (p.35).
- Twin 3: Drive runs from "subtle to modest saturation" to "screaming amp distortion"; class not stated (fabfilter.com/help/twin/using/fxsection).
  - The filters have "internal saturation", Raw "lots of overdrive", Tube "nice overdrive"; circuit modelling not stated (fabfilter.com/help/twin/using/filters).

The distortion products.
- Decapitator: each style is "Modeled after" one unit (Ampex 350, Chandler TG, Neve 1057, the Culture Vulture's triode and pentode), made by analysing the hardware "in our lab" (soundtoys.com/wp-content/uploads/Decapitator-Manual.pdf).
  - The maker calls them "changing, responsive models", not a static snapshot.
  - So: dynamic models. Circuit modelling, bias and sag: not stated.
- Saturn 2: Tube, Tape, Amp and Transformer are "distortion models, inspired by" the hardware (fabfilter.com/help/saturn/). Circuit or curve: not stated.
  - The FX styles are described as processes (Foldback "very digital sounding").
  - Oversampling up to 32x.
  - The per-band Dynamics knob, compression or gating, is a stage beside the curve, not part of it (fabfilter.com/help/saturn/using/bandcontrols).
- Ableton Live 12 (ableton.com/en/manual/live-audio-effect-reference/):
  - Amp and Cabinet use "physical modelling technology" with Softube: modelled circuits.
  - Pedal's Overdrive, Distortion and Fuzz: modelling not stated.
  - Roar's Soft Sine "uses a sinusoidal curve"; its Diode Clipper is "a virtual analog clipping circuit emulation"; its Tube Preamp "preserves a signal's transients and dynamics".
  - Saturator is a stated curve.
- Dist Coldfire has Analog types (Tape, Tube, Transistor, Transformer, Germanium, Force) and Digital ones (Rectifier, Bit Crusher, Bit Inverter, Wavefolder, Waveshaper). Circuit modelling: not stated on Arturia's pages (arturia.com/products/software-effects/dist-coldfire/overview). Its praise is sourced:
  - Sound On Sound calls it "one of the most comprehensive distortion plug-ins around", with analogue types that "behave more like overdriven circuitry" (soundonsound.com/reviews/arturia-dist-coldfire).
  - Engadget hears "digital harshness" at the highest levels of Transistor and Germanium (engadget.com/arturia-dist-coldfire-distortion-plugin-204028687.html).

What it adds up to.
- No core synth's distortion effect is said to be a circuit. Where the class is stated, it is a curve (Serum's X-Shapers, Hive's three, Pigments' curve screen).
- The circuits in the synths are filters: Diva's, Hive's Dirty, Phase Plant's Ladder.
- Among the products, only Ableton calls a distortion a circuit (Amp, Roar's Diode Clipper). Only Soundtoys says its models move with the level.
- Cleans up when played softer, or sputters like a fuzz: no maker of the five synths or four products says so. The nearest:
  - Diva's Bite and Hive's filters change with the input level.
  - Decapitator saturates more "the harder the signal is pushed".
  - Roar's Shaper Bias at extremes makes the signal "go completely quiet".
  - Hive's Corrode turns quiet signals into "clicks or even silence".
- So Crunch, Diode and Fuzz as circuits would go beyond what every reference synth does.

What players and reviewers say.
- About the synths' own distortion: useful, and rarely praised for itself.
  - Phase Plant, a KVR user review: "the distortion wasn't insanely good" (kvraudio.com/product/phase-plant-by-kilohearts/reviews).
  - Serum, KVR: "basic distortion effects" (kvraudio.com/forum/viewtopic.php?p=8100080).
  - Pigments, KVR: it "might sound lame" until its own saturation, EQ and compressor are added (kvraudio.com/forum/viewtopic.php?p=7914633). Sound On Sound in 2019: its effects "sound better than your average built-in synth effects" (soundonsound.com/reviews/arturia-pigments).
  - Pigments 7's Rage, Sound On Sound: "all very musical", Transistor "straight into 303 territory" (soundonsound.com/reviews/arturia-pigments-7).
  - Twin 3: Sound On Sound and MusicRadar praise its effects and its lack of aliasing, but do not judge the Drive (soundonsound.com/reviews/fabfilter-twin-3, musicradar.com/reviews/fabfilter-twin-3).
  - Hive 2 and Diva: no opinion found on their distortion.
- Against dedicated products:
  - In a KVR thread on aliasing in built-in distortion, users say "Just use distortion on mixer channel" and "oversample the hell out of it" (kvraudio.com/forum/viewtopic.php?p=7465339).
  - In another, the advice is to use the synth's effect while arranging, then "swap it out for a higher quality third party effect" (kvraudio.com/forum/viewtopic.php?p=7467962).
  - KVR, 2024: "The days of 'digital can't do saturation' are long over" (kvraudio.com/forum/viewtopic.php?p=8840234).
  - KVR: Saturn 2 "arguably the best overall multiband saturator"; Roar "truly a step up from Saturator" (kvraudio.com/forum/viewtopic.php?p=8885691).
  - Search text only: a Gearspace post, "External FX can offer a lot higher quality and variety than your typical built in FX"; Diva's effects called "vanilla" on KVR.
- The complaints are aliasing and plainness, not thinness. The praise in synths goes to drive inside filters (Rage, Diva).

## The user's questions

Six questions. Part 6 depends on Part 1 (6 A and B need 1 A or B); Part 4 is what Part 3 A expects after it; Part 2 only matters with Part 1 A or B.
The pictures: `http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-distortion-picks.html` (`?part=1` to 6), and `coolsynth-etched-distortion-part1.png` to `part6.png` beside it.

### Q1. Should the Drive effect become a distortion with Types and a Tone?

Today: one round, symmetric curve with Amount and Mix, its tone closing by itself, 2x oversampled, on a layer's or the master's slots.

A, recommended: the Drive effect becomes Distortion; sounds that use Drive load as its Soft Type.
- On the panel: Drive, Type, Tone, Mix; unfolded Low Cut (before the curve), High Cut (after it), Bias and Output.
  - Types: Soft (today's curve), Tube, Crunch (the overdrive pedal's clipping), Diode (the hard diode clipper), Fuzz, Rectify (full wave, an octave up).
  - Tone a tilt before the curve with its mirror after it (Roar's Color Compensation); the loudness matched per Type, Output a trim.
  - Every Type name fits the knob's 48 px (Rectify 42 px); "Overdrive" (54) and "Distortion" (60) would be cut, so the pedal types are named for their clipping, as Roar's Diode Clipper is.
- Context: Serum, Hive, Pigments, Phase Plant and Coldfire call this effect Distortion with a type list; Roar, Decapitator and Hive put a tone before the curve.
- Consequence for the sound: overdrive, hard distortion, fuzz and rectified tones on a layer's mix or the master, clean at 4x with antiderivative anti-aliasing.
- Existing sounds and saved files: the 20 factory sounds and every saved sound with Drive play bit for bit as before (Soft keeps today's law, tone and 2x path); a load migration turns the type, so a saved-format raise.
- CPU: Soft as today; the curve Types at 4x an estimated two to three times today's Drive, not measured; the circuit Types per Q2.
- Side effects: large. Engine work in the shared rack (a new effect beside `GlobalFxRack`'s drive), which the 303 and 808 sessions also use but do not call; a migration; a screen per Type. Proved locally by `V3InsertTests` and a new engine test file (aliasing at 4x, DC, level per Type), `DeterminismTests` (every preset bit for bit), `PanelRackTests` and `McpServerTests` for the card; on GitHub by "Sound runs" at the sound release.

B: Distortion is added beside the Drive effect, which stays as it is.
- On the panel: the Effects list gains Distortion, the same card as A; Drive keeps Amount and Mix.
- Consequence: the same new sound as A; nothing saved changes, no migration; two entries that distort side by side.
- Side effects: large, as A less the migration; the new type at the end of the list grows each slot's Type choice that a host sees (as Stutter's did).

C: keep the two knobs; add the hint lines and factory sounds only.
- Consequence: no overdrive, fuzz or diode clipping on a layer's mix; the recipes are what there is.
- Side effects: small, no engine work, nothing saved changes.

### Q2. Should Crunch, Diode and Fuzz be their circuits, curves that follow the playing, or fixed curves?

Today: no such Types. The engine's `CircuitWdf.h` already solves the 303's and 808's circuits and has every part these pedals need.
Restated after the reference check (see "Curves or circuits in the references").
The Distortion effect sits in a layer's slots after the amp envelope, so a softer note reaches it quieter and all of a chord reaches it at once.

A, recommended: Crunch, Diode and Fuzz as their circuits from the shared solver; Soft, Tube and Rectify as curves.
- What they are:
  - Crunch: the Tube Screamer's clipping stage, an op-amp with a diode pair in its feedback, its clean signal added and its 720 Hz pre-emphasis.
  - Diode: the DS-1's or RAT's diode pair to ground behind an RC.
  - Fuzz: the Fuzz Face's two transistors, silicon. The bias trimmer is on Bias, and the source's impedance is on a fourth unfolded knob, Input (a guitar's volume knob).
- Context:
  - This goes beyond every reference synth: none says its distortion effect is a circuit. Their circuits are filters (Diva, Hive's Dirty, Phase Plant's Ladder).
  - Among the products, only Ableton models distortion circuits (Amp, Roar's Diode Clipper). Decapitator, the best-regarded saturator here, says its models move with the level.
  - Yeh, Abel and Smith (DAFx-07) model exactly these stages.
- Why it comes first: it is the only option where the cleanup, the sputter and the way a pedal clips highs and lows differently come from the circuit itself rather than from constants tuned by hand.
- Consequence for the sound: the clipping follows the playing as the pedals do.
  - A softer note plays cleaner and a low note clips squarer.
  - The Fuzz sputters at a note's end and cleans up with Input or a softer note.
  - A chord's notes intermodulate as they do in a pedal.
- Strength or risk:
  - A strength for the sound: it is the touch no reference synth offers, and the drive players praise in synths is circuit-like drive inside filters (Diva, Rage).
  - A risk, because no synth proves it in use. A synth layer is hotter and steadier than a pickup, so each circuit needs its input scaled to a guitar's level, or the cleanup never shows. And the cost is not measured.
- Existing sounds and files: none change (new Types).
- CPU: not measured.
  - For scale, the 303's filter loop takes about 2.2 µs a sample at 192 kHz. A pedal has far fewer parts, run at 4x per layer slot in stereo.
  - If the measured cost is too high for six slots, B is the fallback under the same names.
- Side effects: large.
  - New circuit files beside the 303's and 808's in the engine; the solver itself is untouched. A cost test in `V3ModuleCostReport`.
  - Germanium's leakage is not in the solver, so the Fuzz is the silicon Fuzz Face.
  - Proved by an engine test per circuit against its SPICE netlist (as `tools/tb303` and `tools/tr808` do), `DeterminismTests` and "Sound runs".

B: curves that follow the playing (a dynamic model).
- What it is: each Type is a curve whose bias moves with the level, through an envelope with its own times per Type. Tube gets its sag and blocking. The Fuzz gets a bias that starves on quiet tails, so it sputters and gates.
- Context: Decapitator's "changing, responsive models"; Roar's Tube Preamp, which keeps the dynamics, and its Bias, which can "go completely quiet". In the technique section: a bias that follows the envelope gives a tube's sag (Pakarinen and Yeh).
- Consequence for the sound: cleanup and sputter are designed in, not emergent.
  - Close at moderate settings.
  - Less exact at the extremes and in chords.
  - It lacks the circuit's frequency-dependent clipping (the Tube Screamer's feedback loop clips highs differently from lows).
- CPU: small to medium, the curves' cost plus an envelope per Type.
- Side effects: medium to large. No circuit files; the envelope constants are set per Type against SPICE plots of the pedals, which still have to be made.

C: every Type a fixed curve with filters around it.
- Context: this is what Serum, Hive, Pigments and Phase Plant say where they say anything. Yeh calls it "a cheap and effective approximation" of the pedals.
- Consequence for the sound: one curve at every level, so no cleanup and no sputter. It matches the reference synths, not the pedals.
- CPU small; no circuit files.

D: no Fuzz; Diode is the hardest Type (goes with A, B or C).
- Context: Serum, Hive and Phase Plant have no fuzz type. Ableton's Pedal and Coldfire's Germanium do.
- Consequence: one Type fewer; the fuzz recipe stays the way to a fuzz.

### Q3. Should CoolSynth get a guitar amp?

Today: no gain stages, no tone stack, no power amp; the nearest is the amp recipe per voice.

A, recommended: an Amp effect (preamp, tone stack, power amp); the cabinet a separate effect.
- On the panel: Gain, Bass, Mid, Treble; unfolded Model (Clean, Crunch, Lead, Bass), Presence, Sag, Output; its screen the tone stack's response.
- How: triode stages as curves with grid-conduction asymmetry, coupling high-passes and a bias that follows the playing; the stack exact from Yeh and Smith (Fender values for Clean, Marshall values in the same circuit for Crunch and Lead); a push-pull power stage with sag; 4x.
- Context: Ableton's Amp and Cabinet are two devices; Logic splits the pedals from the amp.
- Consequence for the sound: a guitar's chain on any layer or the master; chords clip together as through one amp.
- Existing sounds and files: none change; a new type at the end of the list.
- Side effects: large, engine work in the shared rack. Proved by an engine test (the stack against the paper's equations, the levels), `DeterminismTests`, `McpServerTests`, "Sound runs".

B: an Amp with its own cabinet inside.
- On the panel: the same card, Cabinet and Mic among its unfolded knobs.
- Context: Logic's Amp Designer.
- Consequence: one card plays a whole rig; its cabinet cannot follow Distortion or a synth's own drive.
- Side effects: large, the cabinet's work moved into it.

C: no amp; today's cards make the chain per voice.
- Consequence: the broad shape for a lead line; no tone stack, no sag, chords never clip together. No cost.

### Q4. Should there be a Cabinet effect, and how is it made?

Today: nothing; the EQ's shelves stop falling at -12 dB and make no peak, LoFi's Bandwidth falls 12 dB an octave.

A, recommended: a Cabinet effect that plays impulse responses.
- On the panel: Cabinet (1x12, 2x12, 4x12, 4x10), Mic (Near, Off-Axis, Far), Mix, Output; the screen the loaded response. Off-Axis is the widest value at 48 px, exactly the room.
- How: about 2048 samples (43 ms at 48 kHz) a response, mono per channel, JUCE's convolution without latency.
- Context: Ableton's Cabinet, Logic's Amp Designer and every guitar modeller play measured cabinets.
- Consequence for the sound: the real cabinet's peaks and dips between 1 and 5 kHz, after Amp, Distortion or any synth.
- Existing sounds and files: none change.
- CPU: an estimate of 1 to 2 % of a core per stereo slot, not measured.
- Side effects: medium. The responses must come from a free set whose licence lets CoolSynth ship them; none is chosen yet (see what I could not check). Proved by a test of the convolution against a direct one, `DeterminismTests`, "Sound runs".

B: a Cabinet effect made of filters.
- On the panel: Cabinet, Low (the resonance), Peak, High Cut.
- Context: the Valve Wizard's analogue cabinet simulator; Yeh's 16th-order fit.
- Consequence: the broad shape only; the detail between 1 and 5 kHz, which is most of a cabinet's character, is missing.
- Side effects: small to medium, no licence question, tiny CPU.

C: no cabinet; the recipes with EQ, LoFi and the Ladder.
- Consequence: as the drawing's Part 4 C: the top falls nearly right with LoFi, the peak and the low resonance are missing. No cost.

### Q5. Should distortion also get a fixed place at the end?

Today: any of a layer's or the master's six slots, any order.

A, recommended: the slots as now.
- Context: Serum's rack, Phase Plant's lanes, Hive's chain are all reorderable slots.
- Consequence: one rule for every effect; "at the end" is the last slot one fills. No cost.

B: a fixed Distortion stage after the master's six slots, with a Place knob (Pre FX, Post FX).
- Context: FabFilter Twin 3's Drive switch.
- Consequence: one more place that does what a slot does.
- Side effects: medium; new parameters, so a saved-format raise; a seventh master card for the panel and controllers.

### Q6. Which names should the three Drives have?

Today: the effect, the per-note shaper card and the Ladder's and SVF's knob are all "Drive".

A, recommended: the effect is Distortion; the shaper card and the filters' knob stay Drive.
- Context: Serum, Hive, Pigments and Phase Plant call the effect Distortion; Twin 3 and Diva call a filter's input gain Drive.
- Consequence: the Effects list says Distortion, the Filters and shapers list Drive; the hints say "per note" and "on the layer's mix". Needs Q1 A or B.
- Side effects: small; a saved sound keeps its type by number; the factory files' text reader takes both names.

B: the effect is Distortion and the shaper card Saturator.
- Context: Saturator is Ableton's name for its shaper.
- Consequence: no two lists share a name; the 17 factory sounds with the shaper keep working.
- Side effects: small, as A.

C: all keep Drive, with hint lines.
- Consequence: the names as today; the only choice with Q1 C. No cost.

## What the builder settles alone

- The oversampling of each Type: 4x with first-order antiderivative anti-aliasing for the curves; for the circuits the lowest rate (4x or 8x) that keeps aliases of a full-drive 5 kHz sine under -80 dB, measured.
- Each curve's constants (Tube's grid-conduction shape and its moving bias, Rectify's DC), the DC blocker (10 Hz with the shapers' fresh-note start), the level match per Type (RMS of a reference sine), the ranges of Drive, Tone, Low Cut, High Cut, Bias and Output.
- The circuits' part values from their service drawings and netlists, as `tools/tb303` holds the 303's.
- The screens: a curve Type draws its curve; a circuit Type its curve at the playing level from the live record; the Amp its stack's response; the Cabinet the loaded response.
- The MCP names of every new card and knob, with their `McpServerTests`; the main knobs' line in WP06; hint lines; the factory text reader's alias for a renamed type.
- The recipes' factory sounds' levels at -20 LUFS (D153) and their crackle scan.

## What I could not check

- Pigments' 16 Distortion algorithms by name: the Pigments 7 manual opened in a browser (p.195), but it does not list them. Only the plug-in's own menu shows them.
- Serum 2's full list of distortion modes: the Serum 2 User Guide opened in a browser (pp.167-168), but it does not list them either.
- Pages that would not open for the reference check, for the user to open:
  - kilohearts.com/docs/distortion (404)
  - support.arturia.com/hc/en-us/articles/23729034214940-Pigments-New-in-Pigments-7 (403)
  - The Dist Coldfire manual, arturia.com/api/download/products/dist-coldfire/manual/dist-coldfire_Manual_1_0_0_EN.pdf (36 MB, a download, not opened)
  - admiralbumblebee.com/music/2019/07/13/Kilohearts-Phase-Plant-Review.html (403)
  - gearspace.com/threads/another-synth-distortion-thread.821425/ (403)
  - soundonsound.com/reviews/arturia-pigments-7 (paywalled after the opening)
  - xferrecords.com/web-manual/serum-2/distortion (404)
- Saturn 2's 28 style names (only the families are confirmed); the FabFilter help page for styles was not found. A helper finds it from the help's index.
- Logic's Amp Designer model list. A helper reads Apple's current Logic Pro guide.
- The ElectroSmash circuit pages (Fuzz Face, Big Muff, Tube Screamer) answered 404 to the fetcher; the Fuzz Face points rest on search text. The user opens them in a browser.
- Bilbao, Esqueda, Parker, Välimäki 2017 (higher-order ADAA): refused at every copy. Not needed for the recommendation.
- A free set of cabinet impulse responses whose licence allows shipping them in CoolSynth. A helper searches and reads each licence; the user decides. Until one is found, Q4 A cannot be built and B is the fallback.
- The cost of a Fuzz Face, a diode clipper and a Tube Screamer stage in `CircuitWdf.h`. The builder measures with the engine's bench (`tools/bench`) and `V3ModuleCostReport` before Q2 A is built.
- How growing the Type choice list moves a host's automation of a slot's Type. The builder checks with the hosted VST3 test and a DAW.
- The recipes were worked out from the code, not rendered or heard; the SVF scoop's -11 dB and the EQ and LoFi figures are calculations. The builder renders each with the renderer and measures its spectrum; the user gives one quick sanity listen.
- Whether "Ping-Pong" is really cut on the running panel. The builder checks it with the MCP `screenshot`.

## Sources

- Code: `external/coolsynth-engine/src/synth/GlobalFxRack.cpp`, `LoFi.h`, `ModernFx.h`, `v3/Inserts.h`, `v3/ShaperProcessors.h`, `v3/LadderProcessor.h`, `v3/SvfProcessor.h`, `v3/KickGenerator.h`, `v3/Tb303Generator.h`, `v3/Voice.h`, `v3/Part.h`, `v3/CircuitWdf.h`, `v3/Tb303Output.h`, `v3/Tr909BassDrum.h`; `src/plugin/panel/MainKnobs.cpp`, `Screens.cpp`; `resources/presets/*.csbank`.
- Makers: the Serum 1 manual, Serum 2 What's New and the Serum 2 User Guide (xferrecords.com); kilohearts.com docs; arturia.com and the Pigments 7.0 manual (downloads.arturia.net); dl.u-he.com Hive and Diva user guides; fabfilter.com help for Twin 3 and Saturn 2; the Decapitator manual (soundtoys.com); ableton.com Live 12 audio effect reference and Roar pack page; help.apple.com Logic Pro 10.4.5 (Amp Designer, Pedalboard); celestion.com Vintage 30 data sheet.
- Reviews: soundonsound.com (Pigments 7, Twin 3, Dist Coldfire, Live 12's Roar, Colin Cartmell on cabinet IRs); musicradar.com (Serum's effects, best saturation plugins, Roar); tapeop.com (Decapitator, Saturn 2); attackmagazine.com (Saturn 2, Pigments 7); delamar.de and gearnews.com (Pigments 3.5); engadget.com (Dist Coldfire); the KVR Audio forum threads named in "Curves or circuits in the references".
- Technique: Parker, Zavalishin, Le Bivic, DAFx-16 (dafx16.vut.cz); Chowdhury, "Practical Considerations for Antiderivative Anti-Aliasing" (ccrma.stanford.edu/~jatin/Notebooks/adaa.html) and chowdsp_wdf (arxiv.org/pdf/2210.12554); Vicanek, "Note on Alias Suppression in Digital Distortion" (vicanek.de/articles/AADistortion.pdf); Yeh's thesis 2009, Yeh and Smith DAFx-06 (the Bassman stack), Yeh, Abel, Smith DAFx-07 (pedals; the diode limiter), Yeh, Bank, Karjalainen DAFx-08 (cabinet), all at ccrma.stanford.edu/~dtyeh; Pakarinen and Yeh 2009, Computer Music Journal; Julius Smith, DC Blocker (ccrma.stanford.edu/~jos/filters/DC_Blocker.html); ampbooks.com/mobile/dsp/preamp; valvewizard.co.uk/cabsim.html; eCircuitCenter's Tube Screamer stage; coda-effects.com (the Big Muff tone stack); Blue Cat Destructor's manual; Wright, Damskägg, Välimäki DAFx-19 (black-box models, a note only).
