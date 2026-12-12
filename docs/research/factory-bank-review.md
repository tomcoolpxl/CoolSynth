# Factory bank review

A review of the 139 factory sounds as they stand at commit 30308ee (the bank is unchanged up to 739cefc); nothing was listened to, and every verdict comes from the record and from measurement.

Each sound was rendered offline with a private copy of `CoolSynthRender` (48 kHz) in `build/bank-review/`: its kind's preview phrase from WP10, the bank's levelling chord held 4 s, one note at velocity 30, 80 and 127, a held note at rest, each named macro swept from 0 to 1 over a held note, and each macro set to 1.

The listening page is `build/bank-review/listen/index.html`, served from the repository folder like the other pages.

Corrected later (`docs/research/factory-bank-fixes.md`, `docs/research/factory-bank-faults.md`):

- The macro test started its note before a stored macro had settled, so macros that set envelope times read as doing almost nothing. Measured again, these work and are not faults: Sunset Strings' Swell and Vibrato, Nebula Pad's Swell, Grid Keys' Decay and Autopan, Static Hit's Crunch, Deep Field's Tide, Metal Hit's Sizzle and Shudder, Pirate Radio's Drift.
- The stutter macros, Acid's Decay and 808 Kit's Tune and Decay work; a held note could not show them.
- Sea Pad and Nebula Pad are at the loudness target by the levelling tool; Trombone, Horn and Balafon are held under it by the tool's rule, on purpose.
- The Atelier takes went into the bank with D436, as a room of 62 sounds: 201 sounds in 15 rooms since then.

Terms used below:

- At target: the levelling chord's loudest 400 ms within 1.5 LU of -20 LUFS (D153).
- Held by its peaks: the chord peaks above -8.5 dBFS, so the level cannot rise without breaking the 6 dB room under the clipper.
- Almost nothing: a macro at 1 changes level by under 1 dB, brightness by under 0.1 octave, width, wobble and vibrato by less than a listener would pick out, and no envelope time by more than 30 %.
- Times only: a macro that only stretches envelope times.
- Static: nothing routed at rest, no moving effect, no arpeggio; the tone settles after the envelopes and stays.
- Below 10 Hz: the share of a phrase's energy under 10 Hz, an offset that eats headroom and shows on meters.

## The init sounds

The Workshop's seven Basic sounds are the right kind of start.

- They match what the sources describe as a good init: one oscillator, the filter open, short amplifier envelope with full sustain, no effects, every modulation depth at zero.
  - Gearnews, "The perfect init patch": https://www.gearnews.com/?p=259059
  - A KVR thread on the ideal init, a flat saw with no filter and no effects: https://www.kvraudio.com/forum/viewtopic.php?p=4262001
  - Steinberg's HALion preset guideline: unused settings off, no empty effect slots, the mod wheel always assigned: https://steinbergmedia.github.io/halion-script-api/HALion-Tutorials-Guidelines/pages/HS-Preset-Guideline.html
  - Serum 2's "- Init -": https://xferrecords.com/web-manual/serum-2/creating-a-new-sound
- All seven sit at target, mono, with nothing moving at rest.
- Velocity is loudness only (12.5 dB from 30 to 127), as an init should be.
- The filter envelope is off (`env2ToP1=0`) in all but Basic Arp; a player who closes the cutoff hears no envelope until they raise it, which is the usual init behaviour.
- Their macros were drafted (D177).
  - No init I could find documents pre-assigned macros; Surge's templates leave its eight macros blank (https://surge-synthesizer.github.io/manual-xt).
  - Here they do nothing at 0, so they cost nothing; four of them want a fix.
  - Basic Noise's Darken drops the level 17.5 dB and the brightness 4.4 octaves at full: the knob mostly turns the sound off.
  - Basic Wavetable's Grit does almost nothing.
  - Basic Arp's Decay raises the level 5.5 dB, over the bank's 4 dB rule.
  - Basic Saw's Warmth drops 3.8 dB, inside the rule but the largest of the rest.
- Two are filed under kinds that do not fit.
  - Basic FM is filed under Keys but holds like an organ.
  - Basic Wavetable is filed under Pad with a 2 ms attack.

The start sound is Reese, chosen by you (D212).

- It is a showcase, not an init: two detuned saws, drive, a filter that moves.
- The sources split on which a synth should open with.
  - Gearnews says factory presets are made to sell the synth and a plain init is what one builds from.
  - The KVR thread above argues both ways.
  - Surge lets the player choose the default patch: https://surge-synthesizer.github.io/changelog
- The choice is yours and on record; nothing measured argues against Reese as a start sound.

What is missing:

- An init per generator type. The Basics cover VA (saw, pulse, sine), Noise, FM2 and Wavetable; nothing starts from String, Modal, Sample, Grain, FM4, Chip, TB-303, Kick or the 808 models.
  - Surge ships twelve templates, among them Karplus-Strong, FM2, Wavetable, Duophonic and Paraphonic: https://github.com/surge-synthesizer/surge/tree/main/resources/data/patches_factory/Templates
  - Moog gives Muse an initial patch per timbre: https://moogmusic-help.freshdesk.com/en/support/solutions/articles/69000876144-moog-initial-patch-for-synths-with-digital-presets
  - Gearnews suggests separate starting points for drums, pads and basses.
- A two-layer init. Six sounds use both layers and none of them is a plain start.
- A drum init: a kit-mode sound with one plain voice per key. 808 Kit is the only kit and is not a start.

Other inits worth reading:

- Pigments' New Preset loads with a sub already on, which reviewers named as a nuisance: https://www.bonedo.de/artikel/sounddesign-mit-arturia-pigments
- Massive X quick start: https://www.native-instruments.com/en/massive-x-quickstart/
- Ableton Wavetable review: https://www.soundonsound.com/node/4918672
- Korg opsix's init program: https://www.manualslib.com/manual/2053292/Korg-Opsix.html?page=28
- MusicRadar on macros named for what they do: https://www.musicradar.com/how-to/how-to-make-macro-assignments-that-matter
- MusicRadar on stripping a preset back: https://musicradar.com/how-to/how-to-strip-back-a-synth-preset-to-make-it-more-usable
- Players who make their own inits: https://kvraudio.com/forum/viewtopic.php?p=8875973 and https://elektronauts.com/t/in-general-how-do-you-create-synth-patches-for-your-tracks-presets-init-something-in-between/148043
- Init complaints: Diva's level (https://www.kvraudio.com/forum/viewtopic.php?p=4900736), Hive (https://www.kvraudio.com/forum/viewtopic.php?p=8609160), Vital (https://forum.vital.audio/t/initial-preset-problems/16085).

## How the sounds were sorted

Protected: 60 sounds, reached by your listening.

- The Museum's ten, rebuilt and chosen by you (D104 to D134).
- The Conservatory's forty, your picks (D83, D103), "39 of the 40 good" (D105), with Recorders, Harp String and Vibraphone through further rounds.
- Greenhouse Kalimba, Marimba and Harp String, corrected from recordings with your verdicts (D91, D94, D101 to D111).
- Acid (ear passed with accent and slide, 2026-11-21), Succession 808 ("amazingly good", 2026-11-21), Ladder Chords ("beautiful", Drive left as you heard it), Supersaw (the sub layer your choice after two listens).
- Bedroom Bass and Washed Poly, reshaped after your notes and passed in round 2 (D245).
- Reese, chosen as the start sound (D212).
- Their macros, the Conservatory's Loose, Linger and Vibrato among them, were drafted overnight (D177); the sound is protected, the knobs are not.

Checked against a reference: 2 sounds.

- 808 Kit, built to the service notes' page 14 with your picks of settings (D260); no record shows it heard.
- Dusty Mallet, its damping set from recordings (D91); your verdict on it is not on record.

Drafted, never listened to: 77 sounds.

- Every one was heard once in the 2026-11-20 or 2026-11-21 pass and marked "Keep as it is" or passed in a group; none was shaped by ear.
- Stutter Chords and Stepped Lead appear only in the pass's list of items done before; their listen is not otherwise recorded.
- The Night Bus sounds were written after reference artists (D206) but not measured against them.

## Protected: reached by listening

Nothing here touches character; each point is for you to confirm by ear first.

- Tuba: held notes are out of phase between left and right (correlation -0.84 on a held C4, -0.55 over the phrase). Summed to mono it loses 8.5 dB.
- DX7 E.PIANO 1: about 40 % of its phrase's energy is below 10 Hz, a slow offset that follows each note (mean 0.011 against an RMS of 0.036). It does not show in loudness but takes peak room and shows on meters.
- Ladder Chords and Prophet-5 Sync II carry the same kind of offset at about -13 and -15 dB.
- Trombone: its phrase at velocity 110 to 120 peaks at -2.2 dBFS, at the clipper's bend.
- Tubular Glock is partly out of phase (correlation -0.2 to -0.3); Tubular Bells sits near 0. Both may be the recordings' microphones.
- Levels at each instrument's own range, as the levelling tool measures them (six below the middle of the recorded notes):
  - Balafon is 6.9 LU under target and not held by its peaks at velocity 100.
  - Timpani (-4.0), Horn (-2.5), Trombone (-2.8), Tubular Glock (-2.7), Kalimba (-2.5), Old Upright (-1.7) and Didgeridoo (-1.7) are under; Timpani, Tubular Glock, Kalimba and Didgeridoo are held by their peaks.
  - Every other Conservatory instrument is at target.
  - At C4, the root I first used, Recorders read -13.9 LU and Horn +6.1; those readings were wrong, not the bank.
- Macros that do almost nothing in protected sounds, all drafted (D177):
  - DX7 E.PIANO 1 Tine, Prophet-5 Brass Bite, Minimoog Fat Bass Growl.
  - Greenhouse Marimba's Mallet and Knock; Succession 808's Boom; Acid's Decay on a held note.
  - In the Conservatory, Loose is almost nothing in 11 instruments and only stretches times in 4; Linger only stretches times in 16; Detune is almost nothing in 6, Sway in 3, Ring, Shimmer and Vibrato in 2 each.
  - Bedroom Bass's Bright and Growl only stretch times.
- Prophet-5 Brass is static at rest; that is how it was rebuilt and chosen.

## Checked against a reference

- 808 Kit
  - 3.8 LU under target, held by its peaks.
  - Velocity brightens the snare (0.8 octave) and adds 4.7 dB.
  - Tone only stretches times; Tune and Decay showed nothing on the snare test note (they may act on other voices).
  - The only sound that stores macro positions (all four at 0.5).
- Dusty Mallet
  - 1.5 LU under target, held by its peaks.
  - Velocity is routed to the mallet's hardness but on the test note adds 4.4 dB and no measurable brightness.

## Drafted, never listened to

Of the 77: 39 are fine as they are, 28 are alive but have macros or velocity that do little, 6 are static, 4 are weak or redundant.

Fine as they are (39):

- Workshop: Basic Saw, Basic Pulse, Basic Sine, Basic FM.
- Bedroom: Blanket Pad.
- Arcade: Coin Pulse, Boss Bass, Chip Chord. Chip sounds are still by their genre; their vibrato and arpeggio are enough.
- Outrun: Neon Brass, Gated Pad, Night Drive.
- Observatory: Solar Wind, Satellite Ping, Live Shimmer, Frozen Pluck.
- Greenhouse: Glass Bell, Rain Chime, Crystal Pluck. All three brighten with velocity (0.4 to 0.55 octave).
- Basement: Rust Bass, Furnace Drone, Siren.
  - Rust Bass measures darker the harder it is played (-0.5 octave), the reverse of usual; worth a look.
  - Siren starts 460 ms late, by design.
- Studio 1982: Juno Pad (no velocity at all, as on a Juno), OB Strings.
- Main Stage: Riser, Pluck Drop, Hyper Lead, Future Chord.
  - Riser reads 4.7 LU under on this test; its level is set at its top (D20).
  - Future Chord's phrase peaks at -6.6 dBFS.
- Engine Room: 808 Boom, Wobble.
- Clock Tower: Ratchet Run, Step Filter, Polyrhythm Pad. Step Filter carries an offset below 10 Hz at -14 dB.
- Night Bus: Tine Clav, Whisper Air, Stutter Chords, Spiral FM, Stepped Lead, Sea Pad, Glitch Pad.
  - Stutter Chords' phrase peaks at -6.1 dBFS, the highest of the drafted sounds; Steady raises the level 4.3 dB.
  - Sea Pad is 3.8 LU under target with peak room left.
  - Whisper Air's Breath drops 4 dB at full, at the rule's edge.

Alive, but macros or velocity do little (28):

- Basic Arp: Decay +5.5 dB at full. Cap the level change.
- Basic Noise: Darken -17.5 dB at full. Halve its cutoff depth.
- Basic Wavetable: Grit almost nothing. Raise its drive depth.
- Vinyl Choir: Wander +5.6 dB at full. Trim the level it adds.
- Cassette Keys: velocity +3.4 dB and no tone. Route velocity to the cutoff, as an electric piano brightens.
- Power-Up: Buzz and Warble almost nothing; Length +6.4 dB.
- SCC Lead: Grit almost nothing; Smooth only slows the attack.
- Grid Keys: Decay and Autopan almost nothing (Autopan pans by a global LFO and adds only 1 dB of width).
- Nebula Pad: Shine and Swell almost nothing; 1.3 LU under; 3.1 s attack.
- Deep Field: Swell and Tide almost nothing.
- Granular Sky: Air almost nothing.
- Metal Hit: Sizzle and Shudder almost nothing.
- Concrete Pad: Crush almost nothing.
- Neuro Growl: velocity is loudness only. Route velocity to the formant's vowel.
- Pure Sub: Edge almost nothing; the second knob has no name. A sub should stay static; one real knob is enough.
- FM Knock: Bright almost nothing.
- Donk: Ring almost nothing.
- Fat Analog: velocity +2.7 dB and no tone. Put velocity on the filter envelope's depth.
- Random Walk: Bright almost nothing.
- Chord Trigger: Sweep almost nothing.
- Buzz Drop: Glide is named and routes nothing.
- Square Grit: Grit almost nothing.
- Fizz Melody: Strings almost nothing; Fizz +4.1 dB.
- Pirate Radio: Drift almost nothing; Push +4.1 dB.
- Vocal Mask: Vowel -9.3 dB at full.
- Trance Glass: Shimmer almost nothing.
- Cut-Up Chords: Chance showed nothing on a held note.
- Wheel Stutter: Roll and Drop showed nothing on a held note.

Static (6), each with one move from the study's techniques:

- Laser Lead: a pitch blip at the attack, then nothing; Bite and Sweep only stretch times. Put velocity on the filter envelope's depth.
- Shimmer Drone: a drone with nothing routed at rest; Waver almost nothing. Put Chaos on the cutoff.
- Prophet Brass: still after the filter envelope. Put velocity on the filter envelope's depth, so loud notes blare.
- Clav Keys: nothing moves after the attack (no brightness change at all over a held note). Put pressure on the cutoff, the clavinet's wah.
- Sync Lead: the sync sweep happens only at the attack. Put an LFO or a looping envelope on the synced oscillator's pitch at rest; the Museum's Prophet-5 Sync II already moves.
- Bowed Haze: a sampled string with nothing moving at rest; Grit +4.8 dB. Put pressure on vibrato depth.

Weak or redundant (4):

- Static Hit: Crunch and Vary almost nothing, a quarter of its energy below 10 Hz, 9 LU under (held by its peaks).
- Sunset Strings: Swell and Vibrato almost nothing; measures like OB Strings (same VA, ladder, phaser and reverb; brightness 835 against 853 Hz; similar movement).
- Moog Bass: Growl almost nothing; a mono saw into the ladder with no effects, like Minimoog Fat Bass and Fat Analog.
- Euclid Pulse: Sweep almost nothing; measures like Night Drive (saw pluck through the ladder into a delay, mono, 80 against 100 ms decay).

Pairs that share a recipe but measure apart, so not redundant:

- Prophet Brass and Prophet-5 Brass: the first moves, the second is static.
- Sync Lead and Prophet-5 Sync II: the reverse.
- Pure Sub and 808 Boom: a held sine against a falling one.
- Greenhouse and Conservatory Kalimba, Greenhouse and Conservatory Marimba: modal against sampled. The same names in two rooms may confuse a search.
- Contact and Contact Opening II measure alike by design: Contact is the gritty twin.

## By room

- Workshop: inits only; see the first section.
- Bedroom: five sounds, all alive; only Cassette Keys wants velocity.
- Arcade: Power-Up, Static Hit and SCC Lead carry five macros that do almost nothing between them.
- Outrun: one sound of each kind; Sunset Strings repeats Studio 1982's OB Strings.
- Observatory: four pads out of eight, three of them with dead Swell-type macros; Shimmer Drone is the room's only static sound.
- Greenhouse: six plucks and bells, all fine.
- Basement: two dead macros (Metal Hit, Concrete Pad); otherwise alive.
- Studio 1982: three of the six static sounds live here (Prophet Brass, Clav Keys, Sync Lead), plus Moog Bass.
- Main Stage: the strongest drafted room; only Neuro Growl's velocity wants work.
- Engine Room: six basses and Succession 808; three bass macros almost nothing (Pure Sub, FM Knock, Donk).
- Clock Tower: five arps and a pad; Euclid Pulse and Chord Trigger share a dead Sweep (a global LFO at about 0.1 on the cutoff).
- Conservatory: protected; levels right at their own ranges apart from Balafon; Tuba's phase.
- Museum: protected; offsets below 10 Hz in DX7 E.PIANO 1 and Prophet-5 Sync II.
- Night Bus: the most knobs that do little (eight sounds), half of them effect-route macros.

## By kind

- Thin:
  - Drums & Hits: five sounds, one of them a timpani; one kit, the 808. No kit to start from and nothing acoustic or 909-like.
  - Synth Strings: three, two of which measure alike.
  - Synth Brass & Winds: three; the other fourteen are the Conservatory's recordings.
  - Two-layer sounds: six.
  - Engines barely used: String in 3 sounds, Modal in 3, Grain in 5, FM4 in 5, Chip in 5 (all in Arcade).
  - Nothing uses pressure, Chaos, a looping envelope, the expression pedal, release velocity or macros 5 to 8 (the study's count, unchanged).
- Crowded:
  - Bass: eighteen, six in the Engine Room; three mono saw-into-ladder basses measure alike (Moog Bass, Fat Analog, Minimoog Fat Bass).
  - Pads with slow attacks: Nebula Pad 3.1 s, Deep Field 1.9 s, Granular Sky 1.8 s, Sunset Strings 1.6 s, Gated Pad 1.5 s.
  - Arp saw plucks through the ladder: Night Drive, Euclid Pulse, Ratchet Run, Basic Arp.
  - Pluck & Bell: twenty-two, twelve in the Conservatory.
- The fourteen Atelier takes you kept (D421) are not in the bank yet; the takes use pressure, Chaos, the step source, a looping global envelope and all eight macros, which fills much of what is thin in technique, not in drums.

## What to do first

In order; the first five only need your ear to confirm a fault, then a small fix.

- Tuba: confirm the phase by ear in mono, then flip one channel of its recording or of its voice.
- DX7 E.PIANO 1: confirm the offset, then find where it comes from (an operator's DC, or the envelope route to level) and block it without touching the tone.
- Ladder Chords, Prophet-5 Sync II, Step Filter, Static Hit: the same check for their offsets.
- Trombone: confirm the -2.2 dBFS phrase peak against the clipper; trim only if the clipper is heard.
- Balafon: run the levelling tool's range check; if it is not held at velocity 127, raise it to target.
- Buzz Drop: route Glide or rename it to "-".
- Pure Sub: name or remove the second knob and make Edge audible.
- Cap the macro level jumps at the 4 dB rule: Vocal Mask Vowel (-9.3), Power-Up Length (+6.4), Vinyl Choir Wander (+5.6), Basic Arp Decay (+5.5), Bowed Haze Grit (+4.8), Basic Noise Darken (-17.5).
- Basic Wavetable: make Grit audible; refile Basic FM and Basic Wavetable under fitting kinds or leave a word in their comments.
- Add inits for String, Modal, Sample, Grain, FM4 and Chip, a two-layer init and a kit init, each as plain as the Basics.
- Static Hit: rebuild it or drop it.
- Euclid Pulse: move it away from Night Drive (a different source or rhythm) or drop it.
- Moog Bass: give it a reason to stay beside Minimoog Fat Bass (velocity on the filter envelope, a real Growl) or drop it.
- Sunset Strings: pressure on the cutoff and vibrato, and fix Swell and Vibrato, so it stops repeating OB Strings.
- Clav Keys: pressure on the cutoff.
- Shimmer Drone: Chaos on the cutoff.
- Sync Lead: an LFO on the synced pitch at rest.
- Laser Lead, Prophet Brass, Fat Analog: velocity on the filter envelope's depth.
- Cassette Keys: velocity to the cutoff; Neuro Growl: velocity to the vowel.
- The remaining macros that do almost nothing in drafted sounds: raise their depths or point them at something audible, one sound at a time with a render before and after.

## Could not settle from the record

- Whether the offsets below 10 Hz are audible on speakers, and whether the output path blocks DC at all; I did not read the engine's output stage.
- Whether Horn, Trombone, Kalimba (Conservatory), Old Upright, Balafon, Sea Pad and Nebula Pad are held under target by the levelling tool's range check at velocity 127; I measured only the chord at velocity 100 and did not run the tool.
- Cut-Up Chords' Chance and Wheel Stutter's Roll and Drop move the stutter effect; a held note may not show what they do in a phrase.
- 808 Kit's Tune and Decay were measured on the snare only.
- Acid's Decay acts on the 303's envelope; a held note does not show it.
- Which drafted sounds you heard more than once; the pass records one mark per card.
- Stutter Chords' and Stepped Lead's listen, recorded only in the pass's list of items done before.
- Why Rust Bass gets darker with velocity.
- Whether you count the Conservatory's drafted macros (Loose, Linger) as yours to keep; I treated them as drafted inside protected sounds.
- One Cellos render reported its instrument as not installed and played silent, then rendered normally on a retry; a load race in the render tool or a change in the checkout while I worked.
- How the Night Bus sounds compare with the artists they were written after (D206).
