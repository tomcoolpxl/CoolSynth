# WP06: the rack

A draft. It holds what was found out before the package can be written; the user's answers to "Open, for the user" come first.
Nothing here is built.

The measure is `docs/design/mockups/coolsynth-etched-window.html`, its states "Lid open", "A card unfolded, a knob's box" and "Compact and folded".
`docs/design/mockups/coolsynth-two-faces.html` is the measure for behaviour, and for what the etched drawing leaves out.

## What it is for

The layer tabs get their cards: three sources and the amp, three filters or shapers and the notes, the effects row.
A card has a small drawing, 4 main knobs and the rest of its settings unfolding; cards can be compact; rows fold.
A clicked card opens that slot in the model, so a controller's knobs and the MiniLab's screen follow.

## Found out: today's pages, type by type

How pages are made today (`src/interface/InterfaceModel.cpp` 511 to 565).
- A type's settings, in its own order, are cut into pages of 4; a page is named after its first setting.
- A generator gets a Mixer page first (the other generators' levels and the layer's), a Mix page last (Level, Pan, Octave, Fine) and, on G2 and G3, a Link page (Combine, Amount).
- Every generator also has Semitone and Key Track, which no page shows today.
- Layer effects (I1 to I6) and master effects (F1 to F6) share one table of 14 types.

Generators, with the first page that is the type's own.
- VA, 8 settings: Shape, Pulse Width, Unison, Detune. The drawing shows Shape, Unison, Detune, Level.
- Noise, 6: Type, Tone, Resonance, Chip Mode. Two of the four are choices.
- FM2, 6: Ratio, Fine, Index, Feedback.
- FM4, 12: Algorithm, Op 2 Ratio, Op 3 Ratio, Op 4 Ratio. A choice; the operators' levels are on the second page.
- Wavetable, 6: Table, Position, Unison, Detune. A choice and a stepped count.
- String, 6: Decay, Damping, Pick, Pick Position.
- Modal, 6: Material, Decay, Hardness, Strike Pos.
- Sample, 12: Sample, Start, Loop, Loop Start. The first is a file chooser, the third a switch.
- Grain, 8: Sample, Position, Scan, Size. The first chooses a sample.
- Chip, 12: Chip, Wave, Duty, Table. Three choices.
- Kick, 12: Model, Decay, Punch, Punch Time. A choice.
- TB-303, 7: Waveform, Cutoff, Resonance, Env Mod. Decay and Accent are on the second page.
- 808 Drums, 12: BD Level, BD Tone, BD Decay, LT/LC Level. A kit: one instrument and a part of another.
- 808 Metal, 12: CB Level, CY Level, CY Tone, CY Decay. A kit: the hats are on the second page.
- 808 Snare & Clap, 11: SD Level, SD Tone, SD Snappy, CP/MA Level. A kit.

Processors.
- Ladder, 8: Cutoff, Resonance, Drive, Key Track. The drawing shows Cutoff, Resonance, Mode, Drive.
- SVF, 8: Cutoff, Resonance, Drive, Key Track. The drawing shows Cutoff, Resonance, Mode, Drive.
- Crusher, 3: Bits, Rate, Mix.
- Folder, 3: Drive, Symmetry, Mix.
- Drive, 4: Drive, Curve, Tone, Mix. Curve is a choice.
- Formant, 4: Vowel, Size, Resonance, Mix.
- Comb, 6: Tune, Feedback, Damping, Key Track. Mix is on the second page.

Effects, the same for a layer's and the master's.
- Drive, 2: Amount, Mix.
- LoFi, 8: Wow, Flutter, Hiss, Crackle. Bits, Rate and Mix are on the second page.
- Phaser, 2: Rate, Depth.
- Flanger, 4: Rate, Depth, Feedback, Mix.
- Chorus, 3: Rate, Depth, Mix.
- Delay, 6: Time, Feedback, Mix, Sync. Sync is a switch; the drawing shows Time, Feedback, Mix, Mode.
- Reverb, 7: Size, Damping, Mix, Pre-Delay. The drawing shows Shimmer in Pre-Delay's place.
- Compressor, 2: Amount, Mix.
- EQ, 3: Low, Tilt, High.
- Pump, 3: Depth, Division, Release. Division is a choice.
- Grain, 8: Size, Density, Position, Spray. Mix is on the second page.
- Room, 4: Size, Damping, Width, Mix.
- Pitch, 11: Pitch, Fine, Spread, Mix.
- Stutter, 12: Interval, Offset, Chance, Hold. Three are choices or a switch.

Where "the type's own first page" does not give four main knobs.
- Fewer than four settings in all: Crusher, Folder, the effects Drive, Phaser, Chorus, Compressor, EQ, Pump.
- A choice or a switch among the four: Noise, FM4, Wavetable, Chip, Kick, the processor Drive, Delay, Stutter; VA's Unison is a stepped count.
- A file or sample chooser among the four: Sample, Grain.
- Plainly not the main four: FM4 (no operator level), the three 808 kits.
- The drawing itself picks other knobs than the first page for all five types it draws (VA, Ladder, SVF, Delay, Reverb), and draws a choice (Mode, Unison) as a knob.

## Found out: what the drawing shows

An open card.
- 292 wide in a slot 114 high; a header 26 high (the compact arrow, the tag, the name, a lamp, "N more" at the right); under it the little screen, 68 by 70, and 4 knobs of 44.
- No type menu is drawn: the name is plain text. The two-faces mock-up shows the name with an arrow opening a type list (without 808 Metal and 808 Snare & Clap, Off last).
- The little screens are fixed paths, one each for VA (a saw), SVF (a high-pass), Ladder (a low-pass), Delay (taps), Reverb (a decay), the Amp (an envelope) and Notes (eight dashes). The two-faces mock-up draws the filter from its mode and VA from its shape.
- No drawing exists for any other type: 14 generators, 5 processors and 12 effects have no little screen in any mock-up, and the kit draws only a screen's glass.

An unfolded card.
- It lies over its slot with a crisp shadow, its header reads "Less", and under a line the rest of the settings stand in rows of 4 knobs, indented to sit under the main four.
- VA unfolded shows its 8 own settings and Pan, Octave, Fine: no Mixer page, no Semitone, Key Track or Link.
- A knob's box: 320 wide, the setting's name with its slot, the value, one row per routing (source, amount bar, remove; "built in" for an engine connection), "Show in the matrix" and "Reset".

A compact card.
- 54 high: the arrow, tag and name at the left, a grid of 2 by 2 bars at the right, each with its name, its value and a thin line for a routing. The bars fill from the left even for Pan and Pitch.

An empty slot.
- In the rack rows a dashed box with the tag and "+ Add a source" or "+ Add a filter or shaper"; in the effects row a tile 44 wide with the tag and "+".

The Amp and Notes cards.
- Amp: named "Env 1", knobs Level, Pan, Pitch, Velocity. The drawing does not say which settings these are; the layer's level, pan and transpose and the envelope's velocity are the candidates.
- Notes: named "Voices", knobs Mode, Voices, Glide, Bend (today's Voice page), "7 more" (the arp's Rate, Pattern, Octaves, Gate, Swing, and Chord, Strum), with "Own arp" in the header in the two-faces mock-up only.

## Found out: colours for sources

- The engine's sources in order: Off, Velocity, Release Velocity, Key, Note Random, Aftertouch, MPE Pressure, MPE Slide, Drift, Env 1 to 3, LFO 1, LFO 2, GLFO 1, GLFO 2, Global Env, Step, Macro 1 to 4, Mod Wheel, Pitch Bend, Expression, Chaos.
- With a colour in the drawing and the kit: macros 1 to 3, macro 4 (a stand-in), the envelopes' one colour, the LFOs' one colour (Step and Chaos take it too).
- In the lettering's colour in the drawing: Velocity, Key, "Pressure", "Random", Mod Wheel. "Pressure" and "Random" do not say which engine source they are.
- Without a chip in the drawing at all: Release Velocity, MPE Slide, Drift, Pitch Bend, Expression. Macros 5 to 8 come with WP07.

## Found out: what a card calls

- `InterfaceModel::openSlot(layer, section, slot)` puts the model on a slot. A second call on the slot already open opens the type list on the MiniLab's screen.
- `InterfaceModel::setSlotType(layer, section, slot, typeIndex)` sets a type with its defaults as one undo step and resets the slot's page.
- A controller's knobs 1 to 4 show the slot's remembered page, which starts at the Mixer page for a generator, not at the card's four main knobs.
- The MCP's `set_slot_type` sets the parameters itself and does not go through the model; the structure epoch still moves.
- `ViewState::rowCards` counts empty slots as cards, so a row is compact only when its empty slots are marked too; the drawing lowers empty slots with the filled ones. This package tells `ViewState` which slots are filled.

## Picked by the user on 2026-11-29

- The 4 main knobs: the lead proposes a four for every type on one page and the user corrects it: `WP06-main-knobs.md`.
- The little screens: this package builds the seven the mock-ups draw and leaves the others as plain dark glass; the lead draws a proposal for each of the 31 on a mock-up page, and they are built after the user has approved them.

## Open, for the user

- The 4 main knobs of each type, where the first page does not give them (the list above), and whether a choice may be one of the four, as the drawing has Mode.
- The little screen of the 31 types no mock-up draws.
- Whether a card's name opens the type list, as in the two-faces mock-up, and where Off and the two missing 808 types stand in it.
- Which settings the Amp card's Level, Pan, Pitch and Velocity are.
- Whether Semitone, Key Track and the Link settings appear on an unfolded source card.
- What a controller's knobs 1 to 4 show when a card is clicked: the card's four, or today's pages.
- Which engine sources "Pressure" and "Random" are, and the colours of the sources without one (with WP08).
