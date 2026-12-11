# WP26: knobs that do nothing

The question, after an hour with 0.9.2 and a MiniLab 3: some knobs could not be turned, or could not be made active, and it was not clear why. Is that handled?

Every case below is from the code at 8a9f9cb (0.9.7 in progress), compared with the tag `v0.9.2`.
Pictures of each kind as it looks today, and of each pick's options: `docs/design/mockups/coolsynth-etched-idle-picks.html`, served at http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-idle-picks.html.
PNGs beside it: `coolsynth-etched-idle-cases.png`, `coolsynth-etched-idle-cases2.png`, `coolsynth-etched-idle-part1.png` to `-part6.png`.

## Verdict

Partly handled, and only on the screen.

Already at 0.9.2: nine reasons (layer empty, solo, slot off, built-in instrument, not assigned, layer A or B empty, arp off, rhythm straight) draw a knob pale at 40 %, still turnable, with " · idle: <reason>" at the end of the hint line.
A type's unused settings are left off its card, a refused drag says why, a lock shows a padlock.

Mended since: knobs 5 to 8 with the lid open and no card moved free macros that did nothing (0.9.6 hands them to Glide, Brightness, Space and Volume); 18 factory sounds had macros that did little or nothing (0.9.4); Remove MIDI mapping left a knob dead (0.9.3); the tempo looked like a value and could not be set in the app (0.9.5).

Planned: idle names and values readable (D483, 0.9.9). Nothing else.

Not handled:
- About 250 conditions in the engine where a lit knob does nothing (Voices under Mode Legato, Detune at Unison 1, Time with Sync on), with no word.
- On the MiniLab nothing ever says idle or "nothing here": a knob with no setting under it, an idle knob, and knob 5 with the lid closed all turn in silence.
- No reason says what to do.

What the user most likely met in that hour: the free macros on knobs 5 to 8 with the lid open (mended), factory macros that did nothing (mended), arp knobs pale while the arp was off (the reason only on hover, no step), MiniLab knobs over empty places, and lit knobs that a mode elsewhere switched off.

71 cases in all (P1 to P9, E1 to E33, N1 to N9, C1 to C20); 48 are faults, every one already there at 0.9.2.
3 of them are mended (N5, N8, C7), 1 is planned (P9), 44 are open.

## The faults, worst first

- Lit knobs that a mode or switch elsewhere makes inert, no word (E1 to E16, E18 to E23). At 0.9.2. Pick 6.
- MiniLab knobs over a place with no setting turn in silence, on both screens (C1). At 0.9.2. Pick 4.
- Idle reasons never reach the MiniLab (C8). At 0.9.2. Pick 4.
- Knob 5's pop-up is never sent; with the lid closed Glide turns in silence (C6). At 0.9.2. Repair.
- The MiniLab calls a free macro "Tone" while the panel says "Free" (C4). At 0.9.2. Repair.
- Reasons that do not say what to do: layer empty, solo, built-in instrument, not assigned, between the layers (P1, P2, P4, P5, P6), and an idle knob's menu offers nothing (N9). At 0.9.2. Picks 1 and 2.
- Idle words too faint to read (P9). At 0.9.2. Planned, 0.9.9.
- Modulators, named macros and matrix rows that nothing reads, lit (E24 to E27, C5). At 0.9.2. Pick 6.
- A plugin with the MiniLab driven silences other controllers' knobs and pads (C18). At 0.9.2. Repair.
- A Sample or Style knob never loads from a profile with no browse press (C9). At 0.9.2. Repair.
- A learned control on a setting the type no longer has: silent or "-" (C3). At 0.9.2. Repair.
- Endless knobs on switches and lists wait 10 or 6 counts in silence (C12). At 0.9.2. Repair.
- The faders with an empty layer, a solo or no effect: lit (N7). At 0.9.2. Repair.
- A second CoolSynth window loses its controls during another's learn, no word (C13). At 0.9.2. Repair.
- read_screen lacks idle words for controller knobs and lists faders a profile lacks (C19). At 0.9.2. Repair.
- Mended: free macros on knobs 5 to 8 with the lid open (C7, 0.9.6), factory macros that did nothing (N8, 0.9.4), the tempo that could not be set (N5, 0.9.5).

## How the panel shows a knob that does nothing today

A pale knob: `Knob.h` idleOpacity 0.4 on the whole knob, name and value (unchanged since 0.9.2), drawn while `InterfaceModel::idleReason` (InterfaceModel.cpp:1091) gives a reason.
- The hint line ends " · idle: <reason>" (Knob.cpp:455); the screen reader and read_screen say "; idle: <reason>" (Rack.cpp:4196, PlayStrip.cpp:825, ArpBox.cpp:295).
- It turns, by mouse, keyboard, host and controller, and keeps its value.
- The knob's menu says nothing about it (PanelEditor.cpp:630-770).
- The MiniLab's screen never shows it: `deviceScreen` and the pop-up read the name and value only (InterfaceModel.cpp:2670-2745).

A setting the slot's type does not use (`isUsedByCurrentType` false): left off the card and its 8 more; on a controller page an em dash with no value (InterfaceModel.cpp:1028, 1055); turning it returns at once (1158, 1209); a host lists it as "A P3 (unused 7)".

A knob place with no setting (a "" name in MainKnobs.cpp): nothing drawn (Rack.cpp:1622-1652), no MCP name.

## The cases

Each line: what, where in the code, how it looks, the words, then the judgement and since when.

### Pale with a reason (InterfaceModel::idleReason)

- P1 layer empty: every setting of an empty layer.
  - Pale, turns; "idle: layer empty"; the step (choose a sound for that layer) is not said.
  - Fault (no step, not obvious); at 0.9.2.
- P2 solo: every setting of the layer the other's solo silences.
  - Pale; "idle: solo"; the Solo switch is in the lid, not said.
  - Fault (no step); at 0.9.2.
- P3 slot off: every setting of a slot whose switch is off, its type and switch excepted.
  - Pale; "idle: slot off"; the card's lamp is the switch, beside the knobs.
  - Clear; at 0.9.2.
- P4 built-in instrument: Normalize on a source playing a built-in instrument.
  - Pale; "idle: built-in instrument"; the step (load your own file) is not said.
  - Fault (no step); at 0.9.2.
- P5 not assigned: a free macro, no name and nothing reads it (D401).
  - Pale, name "Free"; "idle: not assigned"; how to assign it (drag it onto a knob) is not said.
  - Fault (no step); at 0.9.2.
- P6 Balance, Detune and Spread between the layers: "solo", "layer B empty", "layer A empty".
  - Pale; the steps not said.
  - Fault (no step); at 0.9.2.
- P7 arp off: every arp setting while that arp is off.
  - Pale; "idle: arp off"; the Arp switch is on the same box.
  - Clear; at 0.9.2.
- P8 rhythm straight: Pulses, Steps and Rotation while Rhythm is Straight.
  - Pale; "idle: rhythm straight"; Rhythm sits in the same 10 more.
  - Clear; at 0.9.2.
- P9 the pale words are too faint to read: names 3.24 to 1 on Graphite, 2.45 on Silver; values 2.34 and 1.95.
  - Fault; at 0.9.2; planned for 0.9.9 (D483: the knob at 40 %, name and value at full strength in the dim ink).

### Lit, does nothing, no word (the engine's own conditions)

Read from the engine (`external/coolsynth-engine/src/synth/v3/`, `src/synth/`); none is named by idleReason; all were so at 0.9.2.
Each group is one case; the settings in it are listed so a player can find the one they met.
Kinds: "mode" is a switch or list elsewhere (Pick 6 A); "unread" is a modulator or macro nothing reads (Pick 6 B); "amount" is another setting at zero (Pick 6 C); "nature" is how the instrument plays and needs no word.

- E1 Notes and Voice, mode (eng/Part.cpp:878, 956, 971, 991-1007, 1025-1039; Voice.cpp:979-999).
  - Voices with Mode Mono, Legato, Unison or Kit; Voice Spread with Mode not Poly.
  - Unison Voices, Unison Detune, Unison Spread with Mode not Unison.
  - Key Priority with Mode Poly or Kit; Glide, Glide Mode, Glide Down, Glide Legato Only with Mode Kit.
  - Glide Mode, Glide Down, Glide Legato Only with Glide at 0 ms.
  - Fault (lit, does nothing; card-idle.png shows Voices 16 lit under Legato).
- E2 Key Track off on every source of a layer, mode: Bend Range, Layer Fine, Glide, Unison Detune and Drift do nothing in pitch (eng/Voice.cpp:678, 713). Fault.
- E3 VA, mode: Pulse Width at Shape Saw or below; Detune, Spread and Mix at Unison 1; Mix at Unison 2 (eng/VaGenerator.h:416-435, 719-740). Fault.
- E4 Wavetable, mode: Detune and Spread at Unison 1; Table while the player's own table plays; Position with a one-frame own table (WavetableGenerator.h:117-194). Fault.
- E5 Noise, mode: Resonance unless Type Band; Chip Mode and Clock unless Type Chip; Width at Type Chip; Octave, Semitone, Fine and Key Track at White, Pink or Brown (NoiseGenerator.h:125-173). Fault.
- E6 FM2, mode: Index, Carrier and Combine FM at Mix 100 % (FmGenerator.h:146-155). Fault.
- E7 Sample, mode (SampleGenerator.h:148-157, 273-300, 373-470, 554-605, 724-762).
  - Sample while the player's own file plays; Style unless a catalogue instrument.
  - Loop Start, End, Fade with Loop Off, on a catalogue instrument or a user file, or while slices or a kit play; Loop Fade at 0 % to 100 %.
  - Reverse on a catalogue instrument, or a user file with Slices Off.
  - Slices, Count, Sensitivity, First Key on a generated sample or a catalogue instrument, or with Slices Off; Count at Slices Attacks; Sensitivity at Slices Equal; all on a kit folder.
  - Fault.
- E8 Grain, mode: Sample while a user file plays or Combine Live; Key Track at Combine Live; a second Grain slot's Live (GrainGenerator.h:131-307; Voice.cpp:690-693). Fault.
- E9 Chip, mode: Duty on Triangle, Saw, Noise and the Buzz waves, and on AY or YM; Table unless Wave Table; Speed and Depth with Sequence Off; Frame with nothing stepping; Output on SCC (ChipGenerator.h:212-827). Fault.
- E10 Kick, mode: Shape at Model Modern; Punch Time with Modern at Punch 0 (KickGenerator.h:150-248). Fault.
- E11 TB-303, mode: Slide unless the layer's Mode is Legato (Tb303Generator.h:341, 386-389). Fault.
- E12 808 Drums, Metal, Snare & Clap, mode: Octave, Semitone, Fine, Key Track and every pitch modulation (Tr808*Generator.h:30-37). Fault.
- E13 Combine and Amount on every source, mode (Voice.cpp:428, 691-693, 843-873; each type's combine line).
  - Amount with Combine Off; Combine and Amount on G1 (the card hides them; a host lists them).
  - Combine Live on every type but Grain; Sync, FM or Live on the types that read only Ring and AM (Noise, String, Modal, Sample, Kick, TB-303, the 808s), Sync or Live on FM2, FM4, Wavetable.
  - Any Combine while the slot before is Off, empty or switched off; Sync after a source with no wrap track (Noise, String, Modal, Sample, Grain, Kick, TB-303, the 808s).
  - Amount at Combine Sync.
  - Fault.
- E14 Filters and shapers, mode: Ladder Bass at Mode BP or HP12; Ladder G3 To Cutoff with G3 Off; SVF Morph unless Mode LP>HP; SVF Curve at Character Clean; Env 2 to P1 and Velocity to P1 with P1 Off (LadderProcessor.h:125; SvfProcessor.h:139-187; Voice.cpp:746, 907). Fault.
- E15 Brightness with no Ladder or SVF on in either layer; Space with no Delay, Reverb or Room on (Voice.cpp:750; SoundUnit.cpp:42-55). Mode. Fault.
- E16 Effects, mode: Delay Time with Sync on, Division with Sync off; Pitch Delay and Division the same; Stutter Interval, Offset, Chance and Gate with Hold On (Inserts.h:223, 620-623; StutterInsert.h:114-157). Fault.
- E17 Every master effect setting while both layers' Layer Effects are at 0 %, or the FX fader is at 0 (SoundUnit.cpp:273, 667-677). Amount. Clear by convention.
- E18 Layer page, mode: Layer Mode with a layer empty; Velocity Split and Fade unless Layer Mode Velocity; Key Low and High unless Split; Velocity Low and High with the other layer empty (SoundUnit.cpp:341-348). Fault.
- E19 Arp, mode (Arpeggiator.cpp:397-461, 740; EuclideanRhythm.h:57-66; SAP:4228-4230).
  - A layer's own arp and chord with Own arp off; the sound's arp and chord with both layers on Own arp.
  - Ratchet Chance with Ratchet Off; Accent Amount with Accent Every Off; New Patterns unless Pattern Random or Random Walk.
  - Rotation, and Rhythm itself, with Pulses at or above Steps.
  - Gate at Mode Kit.
  - Fault.
- E20 Chord, mode: Learned Notes unless Chord Learned; Strum with Chord Off (ChordMemory.h:89, 294-324). Fault.
- E21 Envelopes, mode: Hold, Decay and Decay Curve at Sustain 100 % without Loop or One Shot; Loop at Sustain 100 % or with One Shot; Release with Sustain 0 % once the decay ended (Envelope.h:262-368). Fault.
- E22 LFOs, mode: Rate with Sync on, Division with Sync off; Phase with neither Retrigger nor One Shot; Retrigger with One Shot (Lfo.h:138-172). Fault.
- E23 Step: Step n and its Slide past Length; Step Glide with no Slide on (GlobalModulators.h:78-86). Mode. Fault.
- E24 Modulators nothing reads, unread: Env 2 (no routing and Env 2 to P1 at 0), Env 3, LFO 1 and 2, the global LFOs and envelope, Step, Chaos, Wheel to LFO 1 with LFO 1 unrouted (Voice.cpp:617-672; Part.cpp:630-635). Fault.
- E25 A macro with a name that moves nothing, or a layer's held macro, unread (SAP:2718-2729, 4217). Fault; not P5, because a named macro is not "free".
- E26 Matrix rows and effect routes, unread: a row with Source Off, Amount 0, Destination Off or Bypass; an effect route with a per-voice source or via, which reads 0 (EffectRoutes.h:77-81). Fault, except Amount 0, which is clear.
- E27 MPE Pressure and Slide as a row's source: never fed; the Matrix hides them, a host or a bank can set them (Voice.cpp:621-672). Fault, small.
- E28 A row to a setting the type does not use or an Off slot: drawn stale; since 0.9.6 "idle: slot empty" for a switched-off slot (ModRoutings.cpp:82). Clear.
- E29 Amounts at zero, amount: an effect's settings at Mix 0 (Drive, LoFi, Flanger, Chorus, Delay, Reverb, Compressor, Grain, Room, Pitch; the shapers Crusher, Folder, Drive, Formant, Comb); Phaser, Flanger and Chorus Rate at Depth 0; Pump Division and Release at Depth 0; Comb's settings at Feedback 0; Compressor Mix at Amount 0; a source's Pan and Spread at Level 0; FM2 and FM4 operator settings at Index or Level 0; 808 tunings and decays at their instrument's Level 0; Stutter at Chance 0 and Hold Off; every arp setting at Chance 0 %; Layer Level at -60 dB; the Master at 0. Clear by convention: the silencing knob is on the same card and at its stop.
- E30 Nature of the instrument: String and Modal Release Damp while the key is held; Pick, Excitation, Hardness and Strike Position between strikes; Decay at accented 303 notes and Accent below velocity 100; Release while a one-shot or slice plays out; velocity at Accent 0; feedback and index near the top of the keyboard. Clear: the knob does its job when the note does.
- E31 Range ends: Crusher and LoFi Rate at 47.9 kHz and above, LoFi Bits at 16, Drive Tone and LoFi Bandwidth at their top. Clear: the stop is "off".
- E32 Kick Model's middle position (909) snaps to 808 or Modern (SlotParameters.cpp:243-250, D365). Clear: by decision.
- E33 Internal BPM: the app's tempo replaces it, and a host's tempo does; it is not on the panel, only in a host's list (SAP:2785). Since 0.9.5. Clear.

### Places, locks, refusals, host and app

- N1 A knob place with no setting: Crusher and Folder 4; Drive, Phaser, Compressor 3 and 4; Chorus, EQ, Pump 4. Nothing drawn. Clear on the panel; at 0.9.2. See C1 for the controller.
- N2 A setting the type does not use: off the card; a host lists it "unused". Clear; at 0.9.2.
- N3 Locked: a padlock on the cap, the hint says "locked"; it still turns (a lock keeps it through sound changes). Clear; at 0.9.2.
- N4 A drag onto a knob no source reaches: "LFO 1 can't modulate Balance."; with every slot in use "Layer A: all 24 mod slots in use."; reachable knobs are lit while dragging (Rack.cpp:5150-5184). The mod box says "Can't be modulated." (3503). Clear; at 0.9.2.
- N5 The tempo: at 0.9.2 a readout that looked like a value and could not be set, no word. Since 0.9.5 the app's tempo is a value with TAP; in a host "Tempo: 120.0 BPM, the host's", and a click says it can only be read (PanelEditor.cpp:1581). Fault at 0.9.2, mended.
- N6 TAP shows in the app only; in a host it is not drawn. Clear; new in 0.9.5.
- N7 The faders Layer A and Layer B with that layer empty or the other soloed, and the FX fader with no effect on: no idle reason, because `volumeA` has no "pA." prefix (SAP:4205, 4275-4278). Fault; at 0.9.2.
- N8 Factory macros that did little or nothing in 18 sounds (Buzz Drop's Glide among them). Fault at 0.9.2, mended in 0.9.4.
- N9 The knob menu of an idle knob is a lit knob's: no reason, no step. Fault (see Pick 2); at 0.9.2.

### On the controllers

The MiniLab's knobs run through `turnKnobFromDevice`, `turnControllerKnob` and `turnParameter` (InterfaceModel.cpp:1196-1237), eight knobs per page of the card they follow; the panel shows no words when a hardware knob turns, only the number badges on the knobs a control holds (Rack.cpp:1464-1498).

- C1 A card with fewer settings than knobs: knobs 3 to 8 on Drive, Phaser, Compressor effects; 4 to 8 on Chorus, EQ, Pump; 5 to 8 on four-setting effects and the Amp card; 4 to 8 on Notes' page 2.
  - Nothing moves; no pop-up; the MiniLab keeps "A · Phaser" over "I1 Phaser"; the panel has no badge with that number.
  - read_screen says "knob 3 nothing"; the MCP panel tool still answers "Done: knob 3 turn 1." (CoolSynthTools.cpp:534).
  - Fault (dead, no word); at 0.9.2.
- C2 A setting the type does not use reached by a card knob: hardly reachable, since the pages list only used settings. Clear.
- C3 A learned control on a setting the slot's new type does not use: an absolute knob does nothing (InterfaceModel.cpp:1611); an endless one pops up the bare name with "-" (1636). read_screen still lists the mark. Fault; at 0.9.2.
- C4 A free macro on knobs 1 to 4: it turns and moves nothing; the panel says "Free" and "idle: not assigned"; the MiniLab names it by its role, "Tone", "Character", "Time", "Movement" (InterfaceModel.cpp:2130). Fault (the two screens disagree); at 0.9.2.
- C5 A named macro nothing routes: as E25, lit on both. Fault; at 0.9.2.
- C6 Knob 5's pop-up is never sent (MiniLab3Driver.cpp:380, a filter left from 0.8.0, when knob 5 turned pages). With the lid closed knob 5 (Glide, or macro 5) turns with nothing on the MiniLab's screen; with the lid open line 2 shows it. read_screen cannot see pop-ups. Fault; at 0.9.2; written down nowhere until now.
- C7 Knobs 5 to 8 with no card open: at 0.9.2 they handed off to Glide, Brightness, Space and Volume only with the lid closed; with it open they moved free macros that did nothing, the panel saying "Free" and the MiniLab "Macro 5". Fault at 0.9.2, mended in 0.9.6 (44a9441).
- C8 Idle knobs: the value moves, the sound does not; pale with the reason on the panel; on the MiniLab the plain name and value. Fault (no word on the MiniLab); at 0.9.2.
- C9 A Sample or Style knob on a controller only browses; a press of the browse knob loads. The profiles of MPK mini, Launchkey MK3 and MK4, Komplete Kontrol, Circuit, KeyLab Essential and the MiniLab in its Arturia program map no such press, so the instrument never loads from them (ControllerMap.cpp:415-473). The MiniLab says "Press to load"; the panel shows nothing. Fault; at 0.9.2.
- C10 Absolute knobs: no pickup; Value Scaling (D211) instead, so nothing jumps and nothing waits to pass the value. The first message of each control after a start or a setup change is dropped (ControllerInput.cpp:155). Clear by design (Value Scaling needs a starting value), small.
- C11 The MiniLab's first click of each knob after it connects, or after a return from the Arturia program, gives no step (MiniLab3Driver.cpp:177, 294, 327-333). Clear by design, small: the knob sends a count, the first count has nothing to compare with.
- C12 An endless knob on a switch or list needs 10 or 6 counts before it steps; until then no move, no pop-up (InterfaceModel.h:148-149; 1247-1266). Fault; at 0.9.2; TODO 55.
- C13 While a MIDI learn listens, every mapped control is dead and the keys are silent (ControllerInput.cpp:19-23; ControllerSetup.cpp:335); the panel says "MIDI learn X: turn a knob right, then left · Esc: cancel", and after 5 s "Nothing received…" (0.9.3). Clear in that window; a second CoolSynth in the same host loses its controls with no word in its own window. Fault for the second window; at 0.9.2.
- C14 A CC mapped to nothing is ignored; the sound reads only CC 1 and 64. Reserved CCs cannot be learned, and the learn says why ("CC 1 is the mod wheel and stays with the sound: use another control."). Clear.
- C15 A learn on a control another setting holds takes it silently; the notice names the new one only (ControllerMap.cpp:188-190). Clear enough (the old badge goes); at 0.9.2. The K5 fault (Remove left the knob dead) mended in 0.9.3.
- C16 Mappings belong to the computer, not the sound: a sound change keeps them, but a learned setting can come to mean nothing (C3). Clear.
- C17 In a host, a plain controller is dead unless the DAW routes MIDI to the track; the only word comes during a learn ("arm or select this track…"). The MiniLab's driver opens its own port and needs no arming. If another program holds the MiniLab's port: "MiniLab 3 is in use by another app…" for 9 s, retried every 2 s (MiniLab3Driver.cpp:152-165). Clear as far as a plugin can know.
- C18 In a plugin with the MiniLab driven, every CoolSynth drops MiniLab-shaped messages from any device: CC 14, 15, 27-31, 86, 87, 89, 90, 110, 111, 116-118 on channel 1 and notes 36-43 on channel 10 (SynthAudioProcessor.cpp:1031-1036). Komplete Kontrol's knobs 1 and 2 and the MPK's and KeyLab's pads go dead, no word. Fault; at 0.9.2.
- C19 The faders are Layer A, Layer B, Effects and Master in every state; with B empty or no effect on, a fader moves a volume that plays nothing (N7). read_screen always lists the four faders, even on a profile with none (PanelEditor.cpp:1192). Fault (MCP words); at 0.9.2.
- C20 The pads do nothing by design (D404, D406), their LEDs dark. No plain profile maps Page, so pages 2 on are out of reach there. A full event queue drops moves silently. Clear (by design) for the pads; the Page gap is parked with WP17.

## Repairs with one answer

For the builder, each one line, with its size.

- Send knob 5's pop-up: mark the page change's own pop-up and filter that, not control 5 (MiniLab3Driver.cpp:380, InterfaceModel.cpp:2223). Tiny.
- Name a free macro "Free" on the MiniLab, as the panel does (InterfaceModel.cpp:2130). Tiny.
- Give the faders Layer A and Layer B the reasons "layer empty" and "solo", and the FX fader "no effects on" (idleReason, with Pick 1's words). Small.
- read_screen: put each controller knob's idle reason on the CONTROLLER line, and list faders only for a profile that has them (PanelEditor.cpp:1174-1192). Small.
- A learned control on a setting the type does not use: absolute and endless alike, no move and the pop-up Pick 4 picks (InterfaceModel.cpp:1611, 1636). Small.
- A Sample or Style knob on a profile with no browse press: load what the knob shows, as the panel's knob does, and draw the browsed name on the panel while it waits. Small to medium.
- An endless knob on a switch or list: the pop-up from the first count, the step at 10 or 6 counts as now (TODO 55). Small.
- In a plugin with the MiniLab driven, drop a MiniLab-shaped message only when the driver had the same one from its own port within a few milliseconds, so other controllers' knobs and pads pass (SynthAudioProcessor.cpp:1031). Medium.
- The other CoolSynth windows' hint line while one learns: "A MIDI learn in another CoolSynth window is listening." Small.
- Keep D483 for 0.9.9 as picked: the idle knob at 40 %, its name and value at full strength in the dim ink.

## Pick lists

The pictures for each are parts 1 to 6 of the page, and `coolsynth-etched-idle-part1.png` to `-part6.png`.
The picks' idle knobs are drawn in D483's look, due in 0.9.9.

### Pick 1: what the hint line says for an idle knob

Today the line ends with the reason only, after the mouse words: "Rate: 1/16 · drag · Shift: fine · double-click: reset · right-click: menu · idle: arp off".

A, recommended: the reason and the step, right after the value.
- "Rate: 1/16 · idle: arp off, turn on Arp · drag · Shift: fine · double-click: reset · right-click: menu".
- Context: the builder words a step per reason in the panel's control names; Ableton's manual words such cases as a condition ("only active when the Poly/Mono switch is set to Poly").
- Consequence: read first; the mouse words stay the same tail on every knob (WP11's grammar, D400).
- Side effects: the screen reader and read_screen take the same words. Build: small.

B: the reason and the step at the end, where the reason is now.
- "… · right-click: menu · idle: arp off · turn on Arp".
- Consequence: the least move; the words a player looks for come last in a line of about 90 characters.
- Build: small.

C: as today, the reason only.
- Consequence: "layer B empty" or "not assigned" leave the player to find where to act.
- Build: none.

### Pick 2: whether the panel offers the step

Today an idle knob's menu is a lit knob's, and nothing points at what would wake it.

A, recommended: the knob's menu starts with the step.
- A right-click on an idle knob: "Turn on Arp" first, then the menu as now; "Switch on the slot", "Set Rhythm to Euclidean", "Unsolo A"; "Choose a sound for B…" opens the sound list for B.
- Context: Serum 2 switches an oscillator on with a click on its label; Logic loads a dimmed plug-in when its track is selected; the panel has one knob menu for every knob (D402).
- Consequence: reachable by keyboard and screen reader.
- Side effects: one more row on idle knobs only. Build: small.

B: pointing at an idle knob lights what wakes it.
- The Arp switch gets a ring in the knobs' amber, as 0.9.5 lights the knobs a macro moves.
- Side effects: nothing to light when the waking control is off screen (Rhythm under 10 more, layer B, Solo in the lid); no keyboard way. Build: small.

C: as today, the words only.
- Build: none.

### Pick 3: how a knob place with no setting looks

Today an effect with two or three settings leaves its other places empty.

A, recommended: nothing, as today.
- Context: Phase Plant and Komplete Kontrol's pages leave or reuse such places; the MiniLab's words come from Pick 4.
- Consequence: the knobs stay on the columns every card and the 8 more rows share.
- Build: none.

B: a faint empty socket, the knob's ring only, dashed.
- Side effects: reads as a place, and also as a knob that failed to draw; looks like a drop target while dragging a source. Build: small.

C: the knobs spread over the row.
- Side effects: off the shared columns; the MiniLab's knobs 1 and 2 no longer sit under the first two places. Build: small.

### Pick 4: what a controller knob that does nothing shows

Today a MiniLab knob with no setting under it shows nothing on the MiniLab or the panel, and an idle knob's pop-up has no idle word; the same goes for a plain controller's learned knob on a setting the type no longer has.

A, recommended: the MiniLab's pop-up says it, the hint line repeats it.
- "Knob 3" over "Nothing here"; an idle knob's value followed by its reason, "1/16 arp off", cut to 18 characters; the hint line says it for 2 s, as it says a refusal: "Knob 3: nothing on Phaser, it has 2 settings".
- Context: Bitwig marks a remote-control place that holds nothing; Push greys a switched-off device's parameters on its display.
- Side effects: a turn that moves nothing answers, so a player stops turning. Build: small.

B: the MiniLab only.
- Side effects: a plain controller has no screen, so its player gets no word. Build: small.

C: as today.
- Build: none.

### Pick 5: whether an idle knob still turns

Today it turns and keeps its value, so an arp can be set before it is switched on.

A, recommended: it turns and keeps the value, as today.
- Context: no manual of Serum 2, Pigments, Live or Logic says a dimmed control stops turning.
- Side effects: a player can turn a knob and hear nothing; Pick 1's words answer that. Build: none.

B: it does not turn; the hint line says what to do first.
- Side effects: nothing can be set ahead; a host's automation still moves it, so the panel and the host disagree. Build: small.

C: a turn wakes it.
- Turning an arp knob switches the arp on; turning an off slot's knob switches the slot on.
- Side effects: a turn starts the arp playing or a slot sounding; a solo or an empty layer has no one switch to throw. Build: medium.

### Pick 6: which knobs that do nothing get a reason

Today 9 reasons cover empty layers, off slots, free macros and the arp; the cases E1 to E33 leave a knob lit that does nothing.
Each option adds to the one before it.

A: where a switch or a mode elsewhere decides (the "mode" cases: E1 to E16, E18 to E23).
- Unison 1, Mode Mono or Legato, Mode not Unison, Sync, Loop Off, Chord Off, Ratchet Off, Own arp, a source type's own modes, Key Track off; about 90 conditions.
- Words: "idle: Legato plays one voice, set Mode to Poly".
- Build: medium, one table of conditions in idleReason with tests.

B, recommended: and modulators nothing reads (E24 to E27).
- LFO 1 and 2, Env 2 and 3, the global LFOs and envelope, Step and Chaos while no routing reads them, a named macro that moves nothing, a matrix row with its source or destination Off.
- Context: the free macro's "not assigned" (D401) already does this for macros.
- Side effects: a fresh sound shows its unused modulators pale, which is true. Build: medium, a walk over the routings the Play strip already makes.
- Words: "idle: not routed, drag LFO 2 onto a knob".

C: and amounts at zero (E29).
- An effect's settings at Mix 0, a source's Pan at Level 0, an FM operator at Level 0, the arp at Chance 0 %.
- Side effects: a delay is often set with Mix at 0 and raised last, so its knobs would flick between pale and lit while it is set up; many cards pale on a fresh sound. Build: medium.

## How others show it

A short search, sources free; "(snippet)" marks what rests on a search result's text only.

- Serum 2: a switched-off oscillator's panel dims; clicking its label switches it on; hover tooltips explain any control (xferrecords.com/web-manual/serum-2/enabling-an-oscillator-or-filter…, …/displaying-help-tooltips). Serum 1's manual: detune "only applicable when unison is enabled" (snippet).
- Phase Plant: a mode reuses a knob place rather than leaving it blank (the unison Bias knob becomes Range, Center or Balance); a red arrow marks an effect with no input (kilohearts.com/docs/phase_plant).
- Pigments: tooltips in a status bar at the bottom (snippet, manual); sequencer pitch greyed while the arp is chosen (snippet). With the MiniLab 3, users fix jumps by choosing Pickup (forum.arturia.com/t/knobs-jumping-in-pigments-not-in-analog-lab/2322).
- u-he Hive and Diva: nothing found; Zebra 3 beta users ask for greyed-out muted columns (kvraudio.com/forum/viewtopic.php?p=9168810).
- FabFilter Twin 3: the manual names conditions ("only available when the Square or Square Pure wave form is selected") but not how they are drawn (fabfilter.com/help/twin/using/oscillators).
- Ableton Live and Push: "only active when", "disabled when", or hidden until switched on (Analog's unison settings); the Info View names what is under the mouse; Push 2 shows a disabled device's parameters grey; takeover None, Pick-Up or Value Scaling (ableton.com/en/live-manual/12/…, ableton.com/en/manual/using-push-2/).
- Logic Pro: help tags on hover (snippet); Pickup mode, and on some surfaces arrows that show which way to turn (support.apple.com/guide/logicpro-css/ctls7308ff54/mac).
- Bitwig: unassigned remote-control places marked with an icon, a click assigns them; one Takeover setting (bitwig.com/userguide/latest/midi_controllers).
- Komplete Kontrol: Pickup with both positions drawn, the software's and the knob's (docs.native-instruments.com/online-guides/komplete-kontrol-manual/en/automation-and-midi-control).

Common practice: an inert control is dimmed and left in place; whether it still turns is in no manual; the reason is rarely given beyond general hover text; offering the step is rare (Serum's label click, Logic's track select); controllers mark empty places and use pickup.

## What I could not check

- Which cases the user met in that hour: only the user can say; the cases page shows each kind.
- Knob 5's silence on the MiniLab with the lid closed, read from the code: the user, two minutes with the MiniLab, turning knob 5 with no card open and the lid closed.
- Every engine "does nothing" is read from the code, not heard or measured: a sound-track worker can render each condition with the setting at two values (CoolSynthRender) and compare the files.
- The plugin's MiniLab filter swallowing another controller's CC 14 and 15: the user, in a DAW with the MiniLab and a second controller, or a hosted test feeding both.
- The computer keys and the sound list's keys in a host (Board.h:114-118): a try in a DAW by the user.
- Whether Serum 2, Pigments and Live let a dimmed control turn: their free trials, by the user; the manuals do not say.
- Manuals not opened: the Serum 2 PDF (a download), the Pigments, Diva and MiniLab 3 PDFs, Sweetwater's Pigments page (refused), ableton.com/pushmanual (not found); u-he had no page on this.
- The app's MCP server was not running, so nothing was read live; the screens come from the code and the test picture `card-idle.png`.
- Pick 6 A's "about 90" is my sort of the engine list into kinds; the builder's table will give the true count.
