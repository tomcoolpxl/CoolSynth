# CoolSynth V3: the interface

The old panel's specification: the MiniLab 3 drawing, replaced by the new panel of D375 from WP04 on
(`docs/design/INTERFACE_ARCHITECTURE.md`, `docs/design/interface-packages/`). The MiniLab 3 itself still works as
written here, through `InterfaceModel`.

The interface designed with the user on 2026-11-14 (decisions D140 to D147), from two rounds of
clickable mock-ups (in git history before D214) and tests on the user's MiniLab 3
(`docs/minilab3-screen.md`). This file is the specification.

## 1. The idea

The panel copies the Arturia MiniLab 3 and drives the real one. A small screen and four soft
knobs whose job changes per page, never every parameter at once. A simple, modern surface on the
deep engine; an advanced editor comes much later. Two knobs navigate: the main knob (turn and
press) and knob 5.

## 2. The panel

| Control | Job |
|---|---|
| Shift | On the MiniLab (or the computer's Shift key): held, knobs turn ten times finer; nothing else, since Shift + pads 1-3 are the MiniLab's own (program, pad bank). On screen its place holds **Prefs**, CoolSynth's options (D185). |
| Hold, Oct -, Oct + | With a MiniLab: its own, greyed out on screen. Without one (D184): Hold holds the notes like a sustain pedal, or latches a running arp; Oct -/+ move the screen's five octaves up or down (D192). |
| Two touch strips (Pitch, Mod) | Pitch bend and mod wheel, as the keyboard sends them. |
| Screen | The software screen (section 4). Larger in software, in the same place. |
| Main knob | Turn: moves through the list in view. Press: opens, loads or chooses a type. Its current job is printed beside it ("turn Sound", "press Load"). The screen's knob turns with every step, whatever made it: the mouse, the wheel (one notch, one row), the arrow keys or the MiniLab (D193). |
| Knobs 1-4 | The page in view. Ringed in the colour of the open section (teal in Home, lime on Perform pages). |
| Knob 5 | Pages: of the focused slot in a section, of the live pages in Home (Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers, Amp: the layer's level, pan, pitch and velocity, where a click on the Amp card goes). A bright white ring (D202), and the current page tab outlined in white. |
| Dimmed knobs | A setting that does nothing at the moment (Balance, Detune, Spread in solo or beside an empty layer; the arp's settings while it is off; Glide on an empty layer) shows a faint ring and grey name, its card says when it acts, and it still turns (D201). |
| Layers page | Home's sixth live page (D196): knobs 1-4 Balance, Detune, the other layer's Transpose, Spread; the main knob picks an action: copy, swap, double, an octave lower or higher, solo, empty. |
| Layer screen | Above knobs 1-4, as wide as they are (D195): LAYER A (teal) and LAYER B (yellow), each with what it plays or "empty"; the layer the sections edit lit, the other dim; a click picks the layer. Under them the layer mode, the tempo, the voices sounding and the CPU. |
| Knobs 6-8 | Glide, Brightness, Space, the same everywhere; Glide ringed in the edited layer's colour, Brightness and Space light grey (the whole sound; D195). Brightness moves every Ladder and SVF cutoff of the sound together, up to 1.5 octaves either way; Space makes every reverb, delay and room up to twice or half as wet; in the middle the sound is as designed (D176). |
| Faders 1-4 | Part A, Part B, Effects, Master: volumes over the sound as designed (D184), at the top as designed, half way about -18 dB, the bottom off; they start at the top and keep their place across sounds. The MiniLab's faders are taken as they are; while it is connected the screen's follow them and do not take the mouse. |
| Pad 1 | **Home**: the sound browser from anywhere; pressed again while Home is open, it switches layer A/B (D185, D189), teal for A, yellow for B; "Layer switch" in small print inside the pad (D191). First since D184. An empty layer's Home says "Layer B is empty" and knobs 1-4 show a dash (D192). Home picks the sound of the layer it is on (D194): a single sound fills that layer, a combination ("A+B" in the list) loads whole; the categories list starts with "Empty layer A/B"; Home takes the layer's colour, teal or yellow. |
| Pads 2-4 | Sound, Shape, Motion: open the section; the lit pad pressed again moves to the next slot. |
| Pads 5-7 | ■ ▶ ●: kept for the recorder (later), dim. |
| Pad 8 | Effects: opens the section, as pads 2-4 (last since D184). |
| Keys | Five octaves, C2 to C7 (D192): white keys about 2.5 times as long as wide instead of square. With a MiniLab, a thin teal line marked "MiniLab keys" lies over its 25 keys; its Oct buttons send nothing, so the line moves, by whole octaves, when a key is played outside it. White keys white, black keys black in both themes; 2 px gaps (D191). |

All knobs are flat. Pads print their job (Sound, Shape, Motion, Effects, ■ ▶ ●, Home), centred.
Colours: Sound #f2a33a, Shape #3b8bff (was #35b8e0, D184), Motion #9b7bff, Effects #ec5fa6, Perform #a4d23f,
Home #23c4b5, Stop #c8d0d8, Play #3ccf73, Record #f0524f.

There is **no Back button** (D144). Going back is a `‹ Back` row at the top of each list; the
pads jump between places, so sections need no way back.

## 3. Navigation: one map per section (E, D143)

Two levels: **Home** (the sound browser) and **a section**.

### Home (pad 8)

- The top is the list of **categories** (the rooms). The main knob picks one, a press opens it.
- Inside a category the first row is `‹ Back to categories`, then the sounds. Turning looks,
  pressing loads; the sound playing is marked. Pressing the playing sound does nothing.
- Above the rooms, after `Empty layer`, a row switches the list (D373): `Show by kind` lists the ten kinds (Bass,
  Lead, Pad, Keys, Pluck & Bell, Strings, Brass & Winds, Drums & Hits, Arp & Sequence, Texture & FX) in the rooms'
  place, `Show by room` brings the rooms back. A kind opens its sounds as a room does. Each sound's kind is the
  `kind =` line of its bank file; `docs/sound-kinds.md` lists them all.
- The search box in the screen's header (the panel's only; Ctrl+F) lists every sound and My Sound whose name holds
  what is typed, each with its room beside it. Up and down move through the list, Enter loads. Escape, an emptied
  box, the `‹ Back` row or Home ends the search.
- Home is also the **live page** (D145): knob 5 turns the live pages, knobs 1-4 play the open one.
  - Macros: the playing sound's four, in fixed roles (1 tone, 2 character, 3 time, 4 movement),
    named per preset in the bank file ("macros = names=Blare,Thickness,Swell,Shimmer"; "-" for one
    the sound does not use, shown as a dash); role names when a preset has none. All 120 presets
    are routed and named (D177).
  - Perform: Arp (on, rate, pattern, octaves), Groove (gate, swing, chance, latch), Chord (chord,
    strum, learn), Voice (mode, polyphony, glide, bend range).

### A section (pads 1-4)

The screen draws only that section, wired as in the engine:

| Section | Slots and wiring |
|---|---|
| Sound | G1 + G2 + G3, mixed, → Shape |
| Shape | P1 → P2 → P3, in a row, → Effects |
| Motion | envelopes E1 E2 E3; LFOs L1 L2 |
| Effects | part inserts I1 → I2 → I3; master F1 → F2 → F3, F4 → F5 → F6 |

- The main knob moves between the slots; the lit pad pressed again does the same.
- Knob 5 turns the focused slot's pages; each slot remembers its page.
- A slot's pages are its card's (WP06): the card's four main knobs first, then the rest in fours as the unfolded
  card shows them, each page named after its first setting. The Mixer page of D373 is gone.
- Knobs 1-4 edit the page at once; a turned knob shows a pop-up with its name and value. On the
  software panel a turned knob (1-8, by mouse, wheel or the MiniLab) also shows its value in its own
  middle on a dark disc, held while it turns and 0.7 s after, then fading out over 0.4 s (D183).
- A press opens the **type list** for the slot (Generators: Off, VA, Noise, FM2, FM4, Wavetable,
  String, Modal, Sample, Grain; Shapers: Off, Ladder, SVF, Crusher, Folder, Drive, Formant, Comb;
  effects: the twelve effect types). Its first row is `‹ Back` (keeps the type). Motion slots have
  one type; pressing there does nothing.
- Empty slots show dashed; their knobs show "—".

A trail under the screen title says where you are, with marks for what each knob moves:
`Neon Brass › Shape › ◎ P1 Ladder › 5 Filter`.

## 4. The software screen

Header: a chip in the section's colour (or SOUNDS/CATEGORIES/the room in teal) and Part A/B or
the position. Under it the trail.

With a mouse and a computer keyboard, without a MiniLab (D181), the look unchanged: rows, slots,
page tabs and cards are clicked (a slot clicked again opens its type list); each trail item goes
where it names (Categories, the room, the sound's name to Home; the ◎ item presses the main knob;
the 5 item turns to the next page); the chip goes back one level and "Part A" switches the part;
a right click goes back; the wheel scrolls the list it is over (or turns a card's knob, or the
page tabs). Keys: up/down move through a list, Page Up/Down and Home/End jump, Enter presses,
Escape or Backspace go back, left/right turn the main knob, 1-8 are the pads. Then the list or the section map, a hint line, and four cards
for knobs 1-4 (role or "knob n", name, value, a bar) in the page's colour. In Home the live-page
tabs sit between the list and the cards.

A Sample slot's first knob turns through the instruments and, past them, the user's own files and
folders in the User folder of the sample library (D207): a press loads one, as it loads an
instrument; a folder plays as a kit, one file per key. Its fourth page, Slices, cuts a file into
pieces, one per key from First Key. With no files yet, the list's last line says where to put them.

Under the mouse (D204), whatever can be clicked or turned lights up softly (a knob's halo, a pad's
glow, a white fader thumb, a brighter button, an outlined row, tab, slot, card, layer panel or CPU
reading), the hand cursor shows, and the hint line names it and how to work it ("Knob 2: Grit ·
turn, drag or scroll"); a list whose rows go on above or below fades out at that edge.

## 5. The MiniLab's own screen and pads (D146, D147)

Bytes and tests: `docs/minilab3-screen.md`. The standalone app owns the MiniLab's port
("Minilab3 MIDI"), connects to its DAW program, and then:

- **Lists and sections use the scroll screen**: line 1 small says where you are (`Outrun`,
  `Categories`, `Type P1`, `Sound · Wave`); line 2 big is what the main knob is on, between the
  device's `<` `>`, with ` *` for the sound playing or the slot's current type; the device's marker
  shows the position. No counts.
- **Turning a knob** answers with the knob pop-up (name, value with unit, graphic); moving a fader
  with the fader pop-up. The device draws the graphic only while the control moves.
- **Pads** take the screen's colours: the open section bright, others dim, Home teal (bright in
  Home), recorder pads dim.
- **A pad press flashes** what it put you in on the full screen for a second (D186, D191): the pad's
  name big (`Sound`, `Home`), `Layer A` or `Layer B` small under it (`comes later` for the
  recorder pads); then the scroll screen comes back. A knob, a fader or any other screen change ends
  the flash at once. (Firmware 1.2.0 shows a pop-up only while a control moves, so the pad pop-up
  came through only while keys were played; the full screen always shows.)
- **Input**: knobs 1-8 are CCs 86, 87, 89, 90, 110, 111, 116, 117 (absolute; the app treats changes
  as relative steps and resets the stored value on page changes so nothing jumps); main knob CC 28
  (offset from 64), press CC 118; pads notes 36-43 on channel 10; faders CCs 14, 15, 30, 31.
- Inside a DAW, the DAW's own MiniLab script would fight the plugin for the screen; the driver
  runs in the standalone app only.

## 6. Not yet

The recorder (pads 5-7, tracks, its windows), a wizard for other controllers, the advanced
editor; the user's review of the drafted macros (D177).

Planned for the real interface (D169):
- **An Options button** in CoolSynth's own interface (built, D174; since D185 "Prefs", where the
  screen's Shift was; since D187 the window bar has none; a dialog card since D197): Save sound, Audio
  and MIDI in the app, Multi-core Auto/Off, the velocity curve, the CPU's work in detail, this computer. **The CPU reading** sits in the
  screen surround's bottom right corner, beside the main knob (D191): `CPU 7%`, the audio thread's
  share of the last second, amber from 60%, red from 90%; a click opens Prefs.
- **Engine pills in the sound browser** (built, D173; software screen only, not the MiniLab): each
  sound's row shows, right-aligned, small transparent pills with rounded corners naming what makes
  its sound, one pill per engine its generator slots use, in slot order (part A, then part B where
  the preset plays it), at most three: **VA** (virtual analog), **Sample** (a recorded instrument),
  **FM** (FM2, FM4), **WT** (wavetable), **Grain** (granular), **Physical** (the String and Modal
  models), **Noise** only when noise is the sound itself (no other engine plays), **Filter** when no
  generator plays at all and a filter rings on its own (Siren). Frozen Pluck: Physical, Grain; a
  Conservatory sound: Sample.
