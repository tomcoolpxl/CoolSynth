# CoolSynth: the panel

First draft of the replacement for `docs/interface-v3.md` (package 13), written on 2026-12-04 at commit eb3635b.
Read from the code in `src/plugin/panel/`, `src/interface/` and `src/midi/`, and from the pictures beside the test program.
Packages 9 (drag to modulate) and 10 (the Play face) are not built yet: each place they change says "Not built yet".

## The window

The panel has two faces: the lid closed, to play, and the lid open, to edit.

With the lid closed, from the top: the top bar, the live picture, the macros and the Always knobs, the sound list, the hint line and the keys.

With the lid open, the window grows downward and the sound list gives way to the editor: the tab row, the cards of a layer, the effects row, the source strip and the modulator row.

The window resizes from its bottom right corner and keeps its shape. It never grows taller than the screen: the panel is drawn smaller instead.

Two themes, graphite and silver, in Preferences.

Folded rows and compact cards are remembered on this computer. The lid and the tab last as long as CoolSynth is loaded.

## The hint line

The line above the keys says what the mouse is over and what the mouse does there: "Warmth: 42 % · drag · Shift: fine · double-click: reset · right-click: MIDI learn".

A place on a card starts with the card's tag: "A · P2 Ladder · Cutoff: 12.0 kHz".

A knob that does nothing at the moment ends its line with the reason: "idle: arp off", "layer empty", "solo".

Notices stand on the same line for a while:
- "Loading Grand Piano…", until a sampled instrument is read in; the keys play once it is ready.
- "Juno Pad uses both layers: A and B replaced."
- A controller found and set up, a MIDI learn's progress, a mapping removed.
- A saved sound from an older or newer CoolSynth: "Saved with an older CoolSynth version: can't be loaded." Projects and sounds from 0.8.0 and older do not open.

With nothing under the mouse it reads "Point at a control to see what it does."

## The top bar

From the left:
- The logo.
- ‹ and ›: the sound before or after this one in its room, or in its kind when the list shows kinds. They stop at the first and last sound.
- The sound's name.
  - Not built yet: a click opens the sound browser over the window (package 10).
- Its room, its kind and the layer mode: "Main Stage · Lead · Stack", "Split", "Velocity split 64". A one-layer sound ends after its kind.
- Not built yet: the Arp button, which switches the sound's arp on and off (package 10). Its place before the tempo is empty.
- The tempo, "120.0 BPM": the host's, or the app's.
- The voices sounding of those allowed, "12/32 voices".
- The CPU load of the last second, yellow from 60 % and red from 90 %. A click opens Preferences.
- Panic: every sound ends at once, its tails too.
- Prefs: Preferences.

## The live picture

The dark glass under the top bar prints the sound's blocks as they are wired.
- Layer A on the upper line, layer B on the lower: each filled source and filter or shaper, then the Amp, with arrows between them.
- Both layers join and run through the master effects to "Out".

The Out meter at the right shows what leaves CoolSynth, tails of earlier notes included. Its ten cells rise at once and fall slowly; the two red cells light while the output's soft clip is working.

As built, a line shows at most four blocks and the master effects at most two; a layer's own effects are not printed, and the arrows run between sources as if they were in a row.

Not built yet (package 10):
- Every block of the sound, a layer's own effects among them, each with its waveform as it plays.
- A layer's sources side by side with a + between them on a shared ground.
- A long name shortened ("Rev", "Dly"), else the tag alone.
- A click on a block opens the lid on its card.

## Macros and Always

Macros: the sound's 8 macro knobs, shared by both layers, each in its own colour and with the sound's own name ("Warmth", "Bite").
- A macro the sound does not use is drawn faint and reads "Free".
- A sound loaded into layer B brings its macros onto knobs 5 to 8.

Always: seven knobs that are there whatever the sound.
- Glide: the glide of the layer being edited.
- Brightness: every Ladder and SVF cutoff of the sound together, up to 1.5 octaves either way; "0 %" in the middle is the sound as designed.
- Space: every reverb, delay and room, up to twice or half as wet; "0 %" in the middle is the sound as designed.
- Layer A, Layer B, Effects: volumes over the sound as designed, "0.0 dB" at the top. They stay where they are when another sound loads.
- Volume: the master volume, 0 dB at the mark four fifths round, up to +12 dB above it.

Right-click a macro or an Always knob for MIDI learn (see "MIDI learn").

"Open the lid ▾" at the right opens the editor; open, it reads "Close the lid ▴".

## Knobs

On every knob, here and on the cards:
- Drag up or down to turn it; hold Shift to turn it finely.
- The wheel steps it; a knob of choices steps one choice a notch.
- A double-click on the knob resets it; a double-click on its value opens a box to type one. A typed "50" on a percentage is 50 %.
- One drag is one undo step. Ctrl+Z undoes, Ctrl+Y redoes.

The band round a knob shows its value; Preferences can switch the bands off.

A knob that does nothing at the moment is drawn pale and still turns: the arp's settings while the arp is off, a setting of a layer that is empty or muted by the other's Solo.

## The sound list (lid closed)

Its head, from the left:
- The search box, "Search sounds" (Ctrl+F): every sound whose name holds what is typed, your own sounds first, each with its room beside it. Up and down move through the results, Enter loads, Escape ends the search.
- By room and By kind: the rooms, or the ten kinds (Bass, Lead, Pad, Keys, Pluck & Bell, Strings, Brass & Winds, Drums & Hits, Arp & Sequence, Texture & FX).
- Into A and B: the layer a one-layer sound loads into, lit. It follows the layer tab last opened, layer A at first; a click sets it.

The list shows five rows at a time and scrolls with its cursor.
- Above the rooms: "Undo: back to Supersaw (edited)" while an edited sound was replaced, "Clear layer A" to empty the layer, "Show by kind" or "Show by room".
- Then My Sounds, when you have saved any, and the rooms; a click opens one.
- In a room, "‹ Back" first, then its sounds. A click loads one into the Into layer; the sound playing has its lens lit.
- Each sound's row ends with small boxes naming what makes it (VA, WT, FM, Sample, Grain, Physical, Noise, Filter), and A+B for a sound of both layers.

The mouse and keys on the list:
- The wheel, up and down move the lit row; Page Up and Page Down five rows; Home and End to the ends.
- Enter loads the lit row or opens the lit room.
- Escape, Backspace or a right click go back one level.

As built, the lit row is the list's cursor and the lens is the sound playing; moving the cursor does not load.

Not built yet (package 10):
- Moving the cursor loads the sound, so the lit row is always the sound playing.
- A right click on a row: Load into layer A, Load into layer B, Rename…, Delete…, Show in folder, Back.
- The sound browser over the window, with Sounds, My sounds and Samples, the columns Name, Kind, Room, Made with and Rating, a play button that previews a phrase of the sound's kind, and stars.
- The Arp and Chord box beside the list: the arp's on switch, Latch, Rate, Pattern, Octaves, Gate, Swing, "10 more", the chord, Strum and Learn. Until then the sound's arp is switched on from a controller's Arp page or a host.

## The keys and the strips

Five octaves of keys, C2 to B6. A click plays a key; a held key is filled orange, from the mouse or from MIDI in, and the key under the mouse has an orange line at its foot.

With Prefs > Keyboard size set, a teal line over the keys marks your keyboard's range, and moves by octaves when you play outside it. With a MiniLab 3 the keys move to keep its 25 in sight.

Pitch and Mod, left of the keys, are a bend wheel and a mod wheel for the mouse.
- Drag either up or down. Pitch springs back to the middle when let go; Mod stays.
- The hint line reads "Pitch bend: +1.5 st", by the bend range of the layer in view, and "Mod wheel: 35 %".

"▾ Hide the keys" at the hint line's right folds the keys and the strips away; "▸ Show the keys" brings them back.

## The tab row (lid open)

Layer A, Layer B and Matrix. Switching tabs never resizes the window.

Right-click Layer A or Layer B for the layer's menu:
- Copy to layer B (or A).
- Swap A and B.
- Double.
- Other layer: octave down, Other layer: octave up.
- Solo, lit while on.
- Clear.

A soloed layer's tab carries a small Solo tag, the other layer's a Muted tag.

Balance, Detune and Spread, on every tab: the mix between the layers ("A = B" in the middle), the cents between them, and how far apart they stand, A left and B right. Each is its name and its value in a small well, with a line at the well's foot showing where it stands.
- Drag left or right; Shift for fine; a double-click resets; the wheel steps.

On a layer's tab, the box at the row's end names the other layer and its blocks, "Layer B VA → Amp"; a click shows that layer.

## A layer's tab

Two rows of four cards, with an upright label at the left of each row:
- Sources: G1, G2 and G3, then the Amp card.
- Filters: P1, P2 and P3, filters or shapers in a row, then the Notes card.

An empty slot is a dashed box, "+ Add a source" or "+ Add a filter or shaper"; a click opens the list of types.

A click on a row's label makes every filled card of the row compact, and a second click opens them again.

Under them the effects row, the source strip and the modulator row.

## A card

Its head, from the left:
- ▾: makes the card compact (▸ while compact: opens it).
- Its tag in the kind's colour (G1, P2, I3, F1) and its type's name. A click on the name opens the list of types, Off last.
- Its lamp.
  - Not built yet: a click switches the slot off and on, keeping its settings (package 10).
- "N more" at the right: unfolds the card.

Under the head, a little screen drawn from the slot's settings (the wave, the filter's curve, the envelope), and the four main knobs with their names and values.

The Amp card: the layer's Level, Pan, Pitch and envelope 1's Velocity, with envelope 1's shape on its screen.

The Notes card: Mode, Voices, Glide and Bend.
- "Own arp: off" in its head: the layer plays the sound's arp and chord; a click turns its own on.
- Its "7 more": Rate, Pattern, Octaves, Gate, Swing, Chord and Strum, of the arp the layer plays.

A press anywhere on a card puts a learned controller's knobs on it (see "A MIDI controller").

A click on a knob's name opens its box:
- The setting's name, its place and value.
- A row for each modulation that moves it: the source, an amount bar to drag left or right (Shift for fine, a double-click for none), × to remove it. The engine's own connections read "fixed", with no amount.
- "Show in the Matrix ›": the Matrix, with that modulation chosen.
- Reset: the setting back to its start.

A modulation shows on the knob as a coloured ring from its value to where the source takes it. A small dot runs where the value really is while something moves it.

Not built yet (package 9):
- A knob draws two rings, the two largest modulations, and counts the rest by its name.
- A ring dragged sets its amount.
- The box opens after a drop.

Not built yet: a right click on a card's knob (Reset, Enter value, MIDI learn; TODO 29). Today it does nothing.

### Unfolded

"N more" grows the card downward over what is below it, with every further setting in rows of four. "Less" folds it. One card is unfolded at a time.

### Compact

A compact card is one line: its tag, its name, and its four main settings as bars with name and value.
- Drag a bar left or right; Shift for fine; a double-click resets.
- A name too long for its bar ends in "…"; the hint line has it whole.
- A bar's first modulation shows as a line along its foot.

A Sample or Grain card's sample is chosen from a list, on the knob or the bar: a click opens it.
- Not built yet: your own files in that list (package 10, the browser's Samples tab). Today they are reached only by a controller's knob.

## The effects row

The layer's six effects (I1 to I6, labelled "Layer A effects"), then the six master effects (F1 to F6, "Master effects") shared by both layers.

An effect's card comes in three sizes:
- Whole, as any card.
- Narrow: without its little screen.
- Very narrow: its tag, lamp and pin on top, its name upright and its four knobs small, one under the other, still turnable.

While the row is too wide, the card touched longest ago steps down one size. A mouse press, a controller's knob or a host's automation on a card touches it.

In an effect's head:
- The arrow steps the card down one size.
- The pin holds the card at its size; pinned cards step down only when nothing else can.
- A click on a very narrow card opens it whole.

A click on a row's label folds the whole effects row to one line, "Effects: Delay, Reverb"; a click on that line opens it.

## The source strip and the modulator row

The source strip, labelled "Drag onto a knob", holds the layer's nineteen modulation sources in two lines: Env 1, Env 2, Env 3, Global Env, LFO 1, LFO 2, Global LFO 1, Global LFO 2, Step Seq, Chaos; Drift, Velocity, Rel Velocity, Key, Random, Aftertouch, Mod Wheel, Pitch Bend, Expression.
- A chip draws its source as it moves: an envelope's shape with a mark where it is, an LFO's wave with a mark at its phase, the step sequencer's steps with the playing one lit, other sources as a line at their value.
- A source the layer does not use is drawn pale.
- A click chooses a chip: its settings fill the modulator row.

Not built yet: dragging a chip, or a macro's name, onto a knob or a bar to add a modulation at 25 % (package 9). Today a modulation is added in the Matrix's grid.

The modulator row, under the strip, shows the chosen source:
- Its name, what it moves ("1 destination in layer A") and a line on what it is.
- Its picture, then every one of its settings in one line.
- The step sequencer: sixteen bars. Drag a step up or down; click its top: it slides.
- A source with nothing to set says so and lists what it moves.

Its arrow folds it to one line, "Modulator: click a source to edit". Folded, a click on a chip shows that source's settings in the effects row's place; the row's arrow, or a second click on the chip, gives the effects back.

Not built yet: the mark moving through an envelope's delay, hold and sustain, and a mark on the global envelope (package 10). Today it stands at the stage's start.

## The Matrix

The third tab lists every modulation of the sound. It is as tall as the layer tabs and scrolls.

List and Grid, at the top left, switch its two views.

The list, in three groups, "Layer A 5 of 24", "Layer B" and "Master effects". Each row:
- The source, its colour's dot and name. A click opens the source menu in four groups: Macros, Envelopes, LFOs and random, Playing.
- The amount bar, from the middle: drag left or right, Shift for fine, a double-click for none, the wheel in steps.
- What it moves, with the slot's tag: "P2 Ladder · Cutoff".
- Scaled by: a second source that scales the amount, chosen from the same groups with None above them.
- Curve: Linear, Unipolar, Exponential, Logarithmic, S-Curve or Quantized.
- ×: removes it.

A click on a row chooses it: a wash and an orange bar at its left edge.

At each layer's end, "6 fixed" opens the connections the engine always makes, such as envelope 1 on the Amp's level.

The grid: the sources in use down the side, the settings they move across the top.
- A lit lens for each modulation, larger for a larger amount, its amount beside it; a ring for a fixed one.
- A click chooses a lens; drag up or down on it to change the amount, one undo step.
- A double-click on an empty square adds a modulation at 50 %.
- Remove stays with the list's ×.

Not built yet: "New modulation: drag a source onto a knob", printed at the top right (package 9).

## Preferences

Prefs in the top bar, or a click on the CPU reading. × , Escape or a click beside it closes it.

Left column:
- Sound: Save sound…, a name for the sound in My Sounds (`Documents\CoolSynth\My Sounds`); a name in use asks before replacing.
- Audio and MIDI (the app only): Audio and MIDI settings…, see "The app".
- MIDI controller: Set up…, the controller setup card, with the current setup under it ("None", "Akai MPK mini mk3 (detected)", "Custom mapping").
- Keyboard size: Off, 25, 37, 49, 61, 88, for the line over the keys.
- Reset: Reset sound… asks first, then loads the start sound on layer A, empties layer B and puts the volumes at the top.

Right column:
- Multicore: Auto, voices on several CPU cores; Off, everything on the audio thread.
- Velocity curve: Soft, Normal, Hard.
- Theme: Graphite, Silver.
- Knob value arcs: On, Off.
- MCP server (the app only): Off or On, with its address or why it could not start.

At its foot, the CPU: the load, the slowest block and the worker threads of the last second; the cores and threads of this computer. Its head shows CoolSynth's version.

## The app

Prefs > Audio and MIDI settings… chooses the sound card, its buffer size and the MIDI inputs.

On Windows, "Windows Audio" is the shared mode: the buffer size chosen there has no effect, and about 20 ms come on top. "Windows Audio (Low Latency Mode)" or "Windows Audio (Exclusive Mode)" at 128 samples sound within about 10 ms.

Not built yet: the app starting in the low-latency mode at 128 samples, and ASIO (D416).

## A MIDI controller

Any MIDI keyboard plays CoolSynth. Its knobs and faders do something once they are set up; the setup is kept on this computer, shared by the app and the plugins, in every project.

A known controller sets itself up when plugged in, while no setup of your own is saved: Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3, Native Instruments Komplete Kontrol M32 and A series. The hint line says so.

The controller setup card, from Prefs > MIDI controller > Set up…, or "MIDI controller setup…" in a learn menu:
- Status: what is set up now.
- Controller presets: choose a controller, then Load. Each has a note on what to do on the keyboard itself.
- Guided setup: Start… maps the controls one by one.
- MiniLab 3 driver: On, CoolSynth drives the MiniLab's screen and knobs; Off, the MiniLab is a keyboard like any other.
- Single control: right-click a knob on the panel and choose MIDI learn.
- Reset: Remove all mappings…, then Remove or Cancel.
- × , Escape or a click beside it closes it.

The guided setup has 16 steps: Browse knob, Browse knob press, Page knob, Knob 1 to 4, Glide, Brightness, Space, Layer A, Layer B, Effects, Volume, Shift, Back.
- Each step names the control, says what to do ("Turn the knob a little right, then left, and release."), shows its current mapping and what was heard.
- Back, Skip and Done; Escape goes back to the card.
- Without a spare knob for browsing, two buttons can step left and right instead.
- No pads: they do nothing in CoolSynth.

What a set-up controller does:
- Browse knob: with the lid closed it scrolls the sound list; with the lid open it steps through the layer's cards, sources, filters and effects in order.
- Browse knob press: loads the list's row or opens a room.
- Back: one level up in the list.
- Knobs 1 to 4: the four main knobs of the card a press or the browse knob chose. That card is outlined, and its knobs carry a small 1 to 4. With the lid closed and no card chosen, macros 1 to 4.
- Page knob: on a card, the further settings in fours; with no card chosen, Home's pages of the old panel: Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers, Amp. Nothing on the panel shows the page.
- Glide, Brightness, Space: the Always knobs.
- Faders: Layer A, Layer B, Effects and Volume; Volume's top fifth is the boost up to +12 dB.
- Shift, held: the knobs turn finely.
- Pads: nothing.

## MIDI learn

On a macro or an Always knob, a right click opens its learn menu, headed with its name and its control ("Warmth: CC 21 ch 1", "Warmth: not mapped").
- Macros 1 to 4: "MIDI learn: page knob 1" learns the controller's knob 1, which follows the card; "MIDI learn: Warmth" learns a control for that macro alone. "Remove mapping: …" for each that is mapped.
- Macros 5 to 8 and the Always knobs: MIDI learn, and Remove MIDI mapping once mapped.
- MIDI controller setup… opens the setup card.

Learning, on the hint line:
- "MIDI learn Brightness: turn a knob right, then left · Esc: cancel".
- "CC 74 ch 1 received. Turn the other way, then release · Esc: cancel".
- Done: "Brightness: CC 74 ch 1", "(relative)" for an endless knob.
- A button pressed for a knob: "Brightness needs a knob, not a button. Right-click to retry."

Not built yet: MIDI learn on a card's knobs (TODO 29).

## The menus

Every menu has the panel's look: a head, rows, the current choice's lens lit. Up, down and Enter work it; Escape or a click beside it closes it.
- A layer tab's right click: the layer's actions (see "The tab row").
- A card's type: the types of its kind, Off last.
- A Sample or Grain card's sample: the instruments, in columns of 20 rows.
- The Matrix: a modulation's source, its Scaled by, its curve.
- A macro's or an Always knob's right click: MIDI learn.

## The computer's keys

- Ctrl+F: the search box.
- Ctrl+Z and Ctrl+Y: undo and redo.
- With the lid closed: up, down, Page Up, Page Down, Home, End, Enter, Escape and Backspace work the sound list.
- Escape closes Preferences, the setup card, a menu, or stops a MIDI learn.

## To check before this replaces the old paper

Not sure, read and not tried:
- Glide in Always: bound to the layer the model is on, which a card click or the browse knob sets, not the tab in view (`PlayStrip.cpp` 376). "The layer being edited" may not match what a player sees.
- A controller's knobs 1 to 4 after the lid closes: whether they return to macros 1 to 4 or stay on the card chosen last.
- The page knob's pages and the browse knob's press on a card (it opens the type list in the old model, shown on the MiniLab's screen); nothing on the panel shows either.
- Up, down, Enter and Escape with the lid open: they turn the old model's main knob, with nothing shown; left out above.
- Your own files from a controller's knob 1 on a Sample card, pressed in by the browse knob's press: in the code, not tried.
- Which loads clear the undo history: a saved sound, a project and Reset do (`SynthAudioProcessor.cpp` 1370, 1621, 1698); a factory sound into one layer was not checked.
- "a key sounds within about 10 ms" and "about 20 ms on top": estimates from `docs/design/LATENCY.md`, not measured. The device type names are JUCE's (`juce_WASAPI_windows.cpp` 2047 to 2049).
- The setup card's "Single control" line says "a knob on the panel", but only the macros and the Always knobs have MIDI learn.
- Package 11's state: the hint words and the setup card are built; whether pages of 8 for learned controllers and the CLAP's remote pages from the same model are, was not checked.
- The MiniLab 3's own screen, pop-ups and lights: carried over from `docs/interface-v3.md` section 5 and not described here; whether the manual keeps them, or `docs/minilab3-screen.md` does.
- The file's name: this replaces `docs/interface-v3.md`; whether it keeps that path.

Packages 9 and 10 change:
- Package 9: the source strip's drag, the macro's name dragged, the two rings and the count, a ring dragged, the box after a drop, the Matrix's "New modulation" line. "A card", "The source strip" and "The Matrix" get rewritten where they say "Not built yet", and the Matrix's grid is no longer the only way to add a modulation.
- Package 10: the live picture (every block, traces, the + and shared ground, short names, a click opens the lid), the Arp button and the Arp and Chord box, the browser and its preview and stars, the list's cursor loading, the row menu, a card's lamp, the envelope marks, your own files in the Samples tab, and a sound in layer B keeping its own macros while knobs 5 to 8 stay layer A's (D390). "The top bar", "The live picture", "The sound list", "A card" and "Macros and Always" change.
