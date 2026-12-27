# CoolSynth: the panel

This describes the C++ panel, removed in 0.36.0, and is kept as history; the screen is now a web page (`docs/design/web-ui-trial.md`).

Draft of the player's manual of the panel (package 13), read from the code in `src/plugin/panel/`, `src/ui/controls/`, `src/interface/`, `src/midi/` and `src/plugin/PanelEditor.cpp` at commit e4ef539, with packages 9 to 12 built.
The panel prints most of its words in capitals; here they are written as the code spells them.

## The window

The panel has two faces: the lid closed, to play, and the lid open, to edit.

With the lid closed, from the top: the top bar, the live picture, the macros and the Always knobs, the sound list with the Arp and Chord box beside it, the hint line and the keys.

With the lid open, the window grows downward and the sound list and the Arp box give way to the editor: the tab row, the cards of a layer, the effects row, the source strip and the modulator row.

The window opens at its design size, 1280 wide, made smaller to fit the screen. The corner resizes it and keeps its shape. In the app it moves up when the lid would push it past the screen's bottom.
A DAW's project keeps the window's size, the lid and the tab; the app keeps its size and opens with the lid closed.

Two themes, Graphite and Silver, in Preferences.

Remembered on this computer: the theme, the value arcs, folded rows, compact cards, folded keys, effect cards' sizes and pins, the source shown in the modulator row. The lid, the tab and the Matrix's List or Grid last as long as CoolSynth is loaded.

## The hint line

The line above the keys says what the mouse is over and what the mouse does there: "Cutoff: 1.20 kHz · drag · Shift: fine · double-click: reset · right-click: menu".

A place on a card starts with the card's tag: "A · P2 Ladder · Cutoff: 12.0 kHz".

A knob that does nothing at the moment ends its line with the reason: "idle: arp off", "idle: layer empty", "idle: solo". A locked one adds "locked".

Notices stand on the same line for a while:
- "Loading Grand Piano…", until a library instrument is read in; the top bar's room line says it too.
- "Juno Pad uses both layers: A and B replaced."
- "Modulation added: LFO 1 → A · P2 Ladder · Cutoff: +25 %" after a drop.
- "Copied A · P2 Ladder", "Pasted A · P2 Ladder into B · P1", "Swapped …", "Reset …", "Cleared …".
- A controller found and set up, a MIDI learn's progress, a mapping removed.
- A project or sound saved with an older or newer CoolSynth, which cannot be opened. Projects and sounds from 0.8.0 and older do not open.

With nothing under the mouse it reads "Point at a control to see what it does." On the app's very first start it says where to play instead, until the first note.

A macro's line names what it moves: "Bell: 0 % · moves A · G3 VA Level 35 %, A · G1 FM2 Ratio 18 %". With the lid open, pointing at a macro outlines those knobs.

In the app, its right end holds Keys, Octave, Velocity and Hold, for the computer keys.

## The top bar

From the left:
- COOLSYNTH.
- ‹ and ›: the sound before or after this one in its room. They stop at the room's ends.
- The sound's name with a small ▾; a click opens the browser. An edited sound reads "(edited)" after its name.
- Save: opens Save sound; in the app Ctrl+S does too.
- Revert, only while the sound is edited: each layer again as it was right after its last load, without asking. Ctrl+Z takes it back.
- Its room, its kind and how the layers play: "Main Stage · Lead · Stack", "Split", "Velocity split" with the split point. A one-layer sound ends after its kind; one of your own reads "My Sounds" in the room's place.
- Arp, with a lamp lit while the arp is on: a click switches the arp the Arp and Chord box shows.
- The tempo in BPM: the host's, or the app's. In the app it is yours, kept through every sound: drag it, double-click for 120, Enter to type one, or tap it in with Tap beside it.
- The voices playing of those allowed, "3/32 voices".
- The CPU load, amber from 60 % and red from 90 %. A click opens Preferences.
- Undo and Redo, two curved arrows, as Ctrl+Z and Ctrl+Y; dim with nothing to undo or redo. Point at one to see its step.
- Panic: every sound ends at once, its tails too.
- Prefs: Preferences.

## The live picture

The dark glass under the top bar draws the sound as it plays.
- Layer A on one line, layer B under it, each block in the order the sound passes through it: the sources, the filters and shapers, the Amp, then the layer's effects.
- The master effects sit on a line between them, after the point where both layers meet, and end at "Out".
- A slot switched off is left out.

Each block shows its tag (G1, P2, I1, F1; the Amp has none), its name and a trace of its own sound.
- Ladder and SVF add their mode: "SVF · HP", "Ladder · LP24".
- Where a line is full the names shorten ("Dly", "Rev", "WT"), then show the tag alone.
- Sources are joined by "+", the other blocks by arrows.

A click on a block opens the lid on its layer with the block's card unfolded; a master effect opens layer A's tab.

The Out meter, two columns at the right: green, then amber up to -1 dB, red above. Pointing at it gives the peak on the hint line.

## Macros and Always

Macros: the sound's 8 macro knobs, shared by both layers, each in its own colour and with the sound's own name ("Warmth", "Bite").
- A macro the sound neither names nor uses reads "Free" and is drawn faint; it still turns.
- "Rename…" in a macro's menu, on its knob or its name: up to 12 characters, kept with the sound; empty gives the plain name back.
- Six small dots before a macro's name: drag it by them onto a knob to modulate (see "Drag to modulate").
- A sound loaded into layer B brings its macros onto knobs 5 to 8. When layer A's sound already uses 5 to 8, they stay layer A's, layer B plays its own macros at their starting values, and the hint line says so: "Juno Pad's macros stay at default: Supersaw uses macros 5 to 8."

Always: seven knobs that are there whatever the sound.
- Glide: the glide of the layer in view, which opening its tab or a press on a card sets.
- Brightness: every filter cutoff of the sound together; "0 %" in the middle is the sound as designed.
- Space: every reverb and delay wetter or drier; "0 %" in the middle is the sound as designed.
- Layer A, Layer B, Effects: volumes over the sound as designed. They stay where they are when another sound loads.
- Volume: the master volume, 0 dB at the mark four fifths round, up to +12.0 dB above it.

"Open the lid ▾" at the right opens the editor; open, it reads "Close the lid ▴".

## Knobs

On every knob, here, on the cards and in the Arp box:
- Drag up or down to turn it; hold Shift to turn it finely.
- The wheel steps it; a knob of choices steps one choice a notch.
- A double-click resets it; Ctrl-click (Cmd-click on a Mac) opens a box to type a value. A typed "50" on a percentage is 50 %. A value that does not read as one is refused: the hint line says so and the box stays open.
- One drag is one undo step. Ctrl+Z undoes, Ctrl+Y redoes, 200 steps.
- A right click opens its menu (see "The menus").

The band round a knob shows its value, from the start or, for a setting with a middle (pan, pitch, Brightness, Space), from the middle. Preferences can switch the bands off.

A knob that does nothing at the moment is drawn pale and still turns: the arp's settings while the arp is off, a setting of a layer that is empty or muted by the other's Solo.

A locked knob shows a padlock on its cap, its value still under it.

## The sound list (lid closed)

Its head, from the left:
- The search box, "Search sounds" (Ctrl+F): every sound whose name holds what is typed, each with its room beside it. Up and down move through the results, Enter loads, Escape ends the search.
- By room and By kind: the rooms, or the ten kinds (Bass, Lead, Pad, Keys, Pluck & Bell, Strings, Brass & Winds, Drums & Hits, Arp & Sequence, Texture & FX).
- A click loads the whole sound, both layers; a row's menu loads it into one layer.

The list shows five rows at a time.
- Above the rooms: "Undo: back to Supersaw (edited)" while an edited sound was replaced, "Clear layer A" to empty the layer, "Show by kind" or "Show by room".
- Then My Sounds, when you have saved any, and the rooms, the Atelier first and the Workshop second; a click opens one.
- In a room, "‹ Back" first, then its sounds. Each row ends with small boxes naming what makes it (VA, WT, FM, Sample, Grain and so on), and A+B for a sound of both layers.

The mouse and keys on the list:
- A click loads a sound; a click on the sound already loaded does nothing, so an edit stays. A double-click on a room only opens it.
- Up and Down move the cursor and load the sound it lands on; Page Up and Page Down move five rows; Home and End to the ends. The wheel only moves the cursor.
- A loaded sound's row shows the layers that have it, A, B or AB, where the lens is.
- Enter loads the row or opens the room.
- Escape, Backspace, or a right click away from a sound go back one level.

A right click on a sound opens its menu, headed by its name: `Load into layer A`, `Load into layer B`, `Rename…`, `Delete…`, `Show in folder`, `Back`.
- Rename, Delete and Show in folder work on your own sounds only and are dim on the others. Rename and Delete ask in a small box; a deleted sound goes to the Recycle Bin.

## The Arp and Chord box (lid closed)

Beside the sound list: one arp and one chord.
- It edits the sound's arp, which plays both layers ("sets both layers"), unless the layer tab last opened has its own arp on; then its head reads "Arp · Layer A".
- Arp: On or Off, Latch, and the knobs Rate, Pattern, Octaves, Gate and Swing.
- "10 more" unfolds the box over the hint line: Chance, Ratchet, Ratch Prob, Acc Every, Accent, Rhythm, Pulses, Steps, Rotation, and New Patterns (random choices go on instead of repeating). "Less" folds it.
- With Latch on and a key held, every key pressed adds a step.
- Chord: the knobs Chord and Strum, and Learn, which takes the next chord played; Chord then reads "Learned".

## The browser

A click on the sound's name opens the browser over the whole window.
- Tabs: Sounds, My sounds and Samples; a search field; two lines naming each layer's sound and room, "A  Reese · Main Stage" and "B  empty", with "(edited)" on an edited layer; Load into Whole, A and B; Close.
- Load into: Whole replaces both layers; A or B loads into that layer and keeps the other. It goes back to Whole each time the browser closes.
- A sound whose library instrument is not installed is greyed, and its hint names the instrument; your saved sounds in My sounds as well.
- The foot names the locked settings, which a load keeps.
- On Samples, opened from the sound's name, the head names the slot a click fills, as "For A · G2 (empty)"; the sample is an edit of the sound.
- Filter columns: Room, Kind and Made with on Sounds (My sounds has no Room); Source and Family on Samples.
- The table: Name, Kind, Room, Made with and Rating, each row with a play button and five stars; a loaded sound's row shows A, B or AB where the lens is.
- A click loads a sound, a double-click loads it and closes the browser; a click on the loaded sound does nothing; Up and Down load the row above or below; the wheel only scrolls.
- The play button auditions a sound with a short phrase that suits its kind, while every name and mark stays on your sound.
- The audition ends on a second click of its play button, another play button, Escape, a click on a row (which loads it) or closing, not when the pointer moves away.
- The line above the foot shows the panel's notices and "Loading Grand Piano…" too.
- A click on a star rates the sound; a click on its own star again clears it.
- A right click on a sound: the sound list's menu without Back.
- At its foot: the sound loaded with its play button and stars, the Undo row and "Clear layer A".
- Escape, Close or a click on the dimmed panel closes it; during an audition, Escape ends the audition first.

The Samples tab picks what a Sample or Grain card plays; from the card it opens with its head naming the card, "For A · G1 Sample".
- Source: Instruments (the built-in samples and the installed library instruments), Your files (WAV, AIFF and FLAC files and folders in the library's User folder, `C:\ProgramData\CoolSynth\Library\User`; a folder plays as a kit, one file per key) and Recent.
- Family: Keys, Strings, Brass, Winds, Mallets and Bells, Organs, Plucked. Instruments that are not installed are not listed.
- Choosing a sample is one undo step.

## The keys and the strips

Five octaves of keys, C2 to B6. A click plays a key; a held key is filled orange, from the mouse or from MIDI in.

With Prefs > Keyboard size set, an orange line over the keys marks your keyboard's range, and moves by octaves when you play outside it. With a MiniLab 3 the keys move to keep its 25 in sight.

Pitch and Mod, left of the keys, are a bend wheel and a mod wheel for the mouse.
- Drag either up or down. Pitch springs back to the middle when let go; Mod stays.
- The hint line reads "Pitch bend: +1.5 st", by the bend range of the layer in view, and "Mod wheel: 35 %".
- Both follow your keyboard's bend and mod wheel.

In the app the computer keys play, as in Ableton Live: A S D F G H J K L ; ' from C4, W E T Y U O P the black keys, Z and X the octave, C and V the velocity, Space Hold. They go by the key's place, so AZERTY plays the same shape, and each key's letter is printed on the piano key it plays.

"▾ Hide the keys" at the hint line's right folds the keys and the strips away; "▸ Show the keys" brings them back.

## The tab row (lid open)

Layer A, Layer B and Matrix. Switching tabs never resizes the window. Ctrl+Tab and Ctrl+Shift+Tab step through them.

Right-click Layer A or Layer B for the layer's menu:
- `Copy to layer B` (or A), `Swap A and B`, `Double`, `Other layer: octave down`, `Other layer: octave up`.
  - Each says on the hint line what it did and to which layer; Double sets Detune 14 ct, Spread 50 % and both levels 3 dB down.
- `Solo`, lit while on; `Clear`.
- `Copy layer`, `Paste into layer A`, `Paste into layer B`: the whole layer through the clipboard, into this CoolSynth or another. The Paste rows are dim until a layer is copied.

A soloed layer's tab carries a small Solo tag, the other layer's a Muted tag.

Balance, Detune and Spread, on every tab: the mix between the layers ("A = B" in the middle), the cents between them, and how far apart they stand, A left and B right.
- Drag left or right; Shift for fine; a double-click resets; the wheel steps; Ctrl-click types a value, as "A 20" or "B 35" on Balance.
- A right click opens the knob's menu, with MIDI learn and Lock through sound changes.

On a layer's tab, the box at the row's end names the other layer and its blocks, "Layer B VA → Amp"; a click shows that layer.

## A layer's tab

Two rows of four cards, with an upright label at the left of each row:
- Sources: G1, G2 and G3, then the Amp card.
- Filters: P1, P2 and P3, filters or shapers in a row, then the Notes card.

An empty slot is a dashed box, "+ Add a source" or "+ Add a filter or shaper"; a click opens the list of types.

A click on a row's label makes every filled card of the row compact, and a second click opens them again. The label lights while the pointer is on it.

Under them the effects row, the source strip and the modulator row.

## A card

Its head, from the left:
- ▾: makes the card compact (▸ while compact: opens it).
- Its tag in the kind's colour (G1, P2, I3, F1) and its type's name. A click on the name opens the list of types, Off last.
- Its lamp: a click switches the slot off and on, keeping its settings. Off, a source is silent and a filter or effect is passed by. The Amp and Notes cards have no lamp.
  - While off, its knobs and screen go pale and the hint says "slot off"; the knobs still turn.
- "N more" at the right: unfolds the card. A dot by it, in the ring colour, means a hidden setting is modulated; pointing at it names the hidden settings changed from the start.

A right click on the head opens the slot menu (see "The menus").

Under the head, a little screen drawn from the slot's settings (the wave, the filter's curve, the envelope), and the four main knobs with their names and values.

The Amp card: the layer's Level, Pan, Pitch and envelope 1's Velocity, with envelope 1's shape on its screen and a dot along it while a note plays.

The Notes card: Mode, Voices, Glide and Bend.
- "Own arp" in its head: off, the layer plays the sound's arp and chord, those knobs' names lettered dim ("Sound's arp, both layers" on the hint line); on, its own.
- Its "7 more": Rate, Pattern, Octaves, Gate, Swing, Chord and Strum, of the arp the layer plays.

A press anywhere on a card puts a set-up controller's knobs on it (see "A MIDI controller").

A Sample or Grain card shows its sample's name in the first knob's place; a click opens the browser's Samples tab for that card. A file of your own shows its own name.
- Normalize, Off or On, under "N more" after Key Track: On, as it starts, levels a file of your own to sit with the library's instruments; Off plays it at its own level.
  - Its hint names the gain your file was levelled by, as "gain +3.3 dB"; on a library instrument it is pale, "built-in instrument".
- A Sample card keeps its instrument by name in saved sounds and projects.

### The knob's box

A click on a knob's name, its "+N" or a compact bar's name opens its box beside the knob:
- The setting's name, its place, its value, and ×.
- A row for each modulation that moves it: the source, an amount bar (drag left or right, Shift for fine, a double-click for none, the wheel in steps) and × to remove it. The engine's own connections read "fixed".
- With nothing on it: "No modulation. Drag an envelope, LFO or macro here.", or "Can't be modulated."
- "Show in the Matrix ›": the Matrix, with that modulation chosen. Reset: the setting back to its start.
- Escape or a click outside closes it.

### What a modulated knob shows

A ring outside the knob's band for each of its two largest modulations, in the source's colour, from the value up, or both ways for a source that swings both ways.
- More than two: "+2" after the knob's name; pointing lists them, a click opens the box.
- Drag a ring up or down to set that modulation's amount; Shift for fine, a double-click removes it, Shift with a double-click sets 0. A fixed connection's ring does not move. Off the drawn ring, the rim turns the knob.
- Hover a chip, a macro's name or the modulator row: the knobs that source moves are outlined in its colour.
- While a note plays, an arc and a dot show the value in use.

### Unfolded

"N more" grows the card downward over what is below it, with every further setting in rows of four. "Less" or a click outside folds it. One card is unfolded at a time.

### Compact

A compact card is one line: its tag, its name, and its four main settings as bars with name and value.
- Drag a bar left or right; Shift for fine; a double-click resets.
- A name too long for its bar ends in "…"; the hint line has it whole.
- A bar's largest modulation shows as a line along its foot.
- A compact card has no lamp: its name goes pale while the slot is off.

## The effects row

The layer's six effects (I1 to I6, labelled "Layer A effects"), then the six master effects (F1 to F6, "Master effects") shared by both layers. An empty effect slot is a narrow tile with a "+".

An effect's card comes in three sizes:
- Whole, as any card.
- Narrow: without its little screen.
- Very narrow: its tag, lamp and pin on top, its name upright and its four knobs small, one under the other, still turnable.

While the row is too wide, the card touched longest ago steps down one size. A mouse press, a controller's knob or a host's automation on a card touches it.

In an effect's head:
- The arrow steps the card down one size.
- The pin holds the card at its size; pinned cards step down only when nothing else can.
- A click on a very narrow card opens it whole.

Loading a sound makes every card whole again.

A click on a row's label folds the whole effects row to one line, "Effects: Delay, Reverb"; a click on that line opens it.

## The source strip and the modulator row

The source strip, labelled "Drag onto a knob", holds the layer's nineteen modulation sources in two lines: Env 1, Env 2, Env 3, Global Env, LFO 1, LFO 2, Global LFO 1, Global LFO 2, Step Seq, Chaos; Drift, Velocity, Rel Velocity, Key, Random, Aftertouch, Mod Wheel, Pitch Bend, Expression.
- A chip draws its source as it moves: an envelope's shape with a mark where it is, an LFO's wave, the step sequencer's steps, other sources as a line at their value.
- A source the layer does not use is drawn pale.
- A click chooses a chip: its settings fill the modulator row. A drag modulates.

The modulator row, under the strip, shows the chosen source:
- Its name, what it moves ("1 destination in layer A") and a line on what it is.
- Its picture, then every one of its settings in one line.
- The step sequencer: sixteen bars. Drag a step up or down; click its top: it slides.
- A source with nothing to set says so and lists what it moves.
- A right click on the row: `Copy`, `Paste`, `Reset` of the source it shows.

Its arrow folds it to one line, "Modulator: click a source to edit". Folded, a click on a chip unfolds it with that source's settings.

### Drag to modulate

Drag a chip, or a macro's name by its dots, onto a knob.
- A press that moves 5 pixels starts the drag; a copy of the chip follows the pointer on a dotted line.
- Every knob that can take the source lights with a full ring in its colour; a compact bar lights its edge, a very narrow card its outline.
- The hint line says what a drop would do, or why it cannot: "LFO 1 can't modulate Brightness.", "Layer A: all 24 mod slots in use."
- A voice's own sources (the envelopes, LFO 1 and 2, Velocity, Key, Random, Drift) never reach an effect; the global ones, the macros and the wheels do.

A drop adds the modulation at +25 %, or -25 % near the top of the knob's travel, as one undo step, and opens the knob's box beside the knob. The box's RESET VALUE resets the setting and keeps its modulation; REMOVE ALL takes the modulation off.
- A drop on a knob the source already moves opens its box.
- A drop on nothing adds nothing; Escape cancels the drag.
- The Amp's Level and Pan take a drop: the layer's loudness or pan moves, the knob stays.
- The Always knobs, the macros' own knobs and Balance, Detune and Spread take none.

## The Matrix

The third tab lists every modulation of the sound. It is as tall as the layer tabs and scrolls.

Grid and List, at the top left, switch its two views; it opens on the grid. "New modulation: drag a source onto a knob" at the right.

The list, in three groups, "Layer A 5 of 24", "Layer B" and "Master effects". Each row:
- The source, its colour's dot and name. A click opens the source menu in four groups: Macros, Envelopes, LFOs and random, Playing.
- The amount bar, from the middle: drag left or right, Shift for fine, a double-click for none, the wheel in steps.
- What it moves, with the slot's tag: "P2 Ladder · Cutoff".
- Scaled by: a second source that scales the amount, chosen from the same groups with None above them.
- Curve: Linear, Unipolar, Exponential, Logarithmic, S-Curve or Quantized ("Exp" and "Log" where the column is narrow).
- ×: removes it.

A click on a row chooses it: a wash and an orange bar at its left edge.

At each layer's end, "6 fixed" opens the connections the engine always makes, such as envelope 1 on the Amp's level.

The grid: the sources in use across the top, the settings they move down the side.
- A knob for each modulation, its amount under it. Turn it as any knob: drag, Shift for fine, the wheel, a double-click for none, right-click for its menu.
- A click on a knob opens its box: Scaled by, Curve, Bypass, "Show in the list ›" and Remove.
- Bypass keeps a modulation but stops it; its knob turns pale.
- A double-click on an empty socket adds a modulation at +25 %.
- The arrow keys go from cell to cell; Enter takes a knob, Up and Down turn it, Escape lets it go.

## Preferences

Prefs in the top bar, or a click on the CPU reading. ×, Escape or a click beside it closes it.

Left column:
- Sound: Save sound… opens the Save sound box: a Sound name and a Kind; Save or Enter, Cancel or Escape. A name in use shows "Name already in use" and Save asks before replacing; the old one goes to the Recycle Bin. Your sounds are kept in `Documents\CoolSynth\My Sounds`. A DAW project keeps a saved sound's path even while its file is gone, and the DAW's preset field reads "My sounds: <name>" while one plays.
- Audio and MIDI (the app only): Audio and MIDI settings…, see "The app".
- MIDI controller: Set up…, the controller setup card, with the current setup under it ("None", "Akai MPK mini mk3 (detected)", "Custom mapping", "MiniLab 3 (driver)").
- Keyboard size: Off, 25, 37, 49, 61, 88, for the line over the keys.
- Reset: Reset sound… asks "Loads the default sound and clears layer B. Continue?", with Reset and Cancel. It also clears every lock.

Right column:
- Multicore: Auto, voices on several CPU cores; Off, everything on the audio thread.
- Velocity curve: Soft, Normal, Hard.
- Theme: Graphite, Silver.
- Knob value arcs: On, Off.
- MCP server (the app only): Off or On, with its address or why it could not start.

At its foot, the CPU: the load and peak of the last second, the cores and threads in use. Its head shows CoolSynth's version.

## The app

Prefs > Audio and MIDI settings… chooses the sound card, its buffer size and the MIDI inputs.

On a first start, with no audio setup saved, the app takes "Windows Audio (Low Latency Mode)", else "Windows Audio (Exclusive Mode)", else "Windows Audio", each asked for 128 samples; a device that refuses that size keeps its own. A choice made in the settings is kept.

"Windows Audio" is the shared mode: it runs at the device's own period whatever buffer size is chosen. There is no ASIO.

## A MIDI controller

Any MIDI keyboard plays CoolSynth; its bend, mod wheel, pressure, sustain and expression reach the sound. Its knobs and faders do something once they are set up; the setup is kept on this computer, shared by the app and the plugins, in every project.
In the app a keyboard plugged in plays at once: every MIDI input not seen before opens by itself, and one switched off stays off.

A known controller sets itself up when plugged in, while no setup of your own is saved: Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3, Native Instruments Komplete Kontrol M32 and A series, Novation Circuit Tracks. The hint line says so once: "Akai MPK mini mk3 detected and mapped. Change: Prefs > MIDI controller."

The controller setup card, from Prefs > MIDI controller > Set up…, or "MIDI controller setup…" in a knob's menu:
- Status: what is set up now, "None. Keys play notes; knobs and faders are not mapped.", "<name> (detected).", "Custom mapping: 12 controls.", "MiniLab 3 on its driver: knobs, faders and browse knob mapped; MIDI learn hears it too."
- Controller presets: choose a controller, then Load. Each has a note on what to do on the keyboard itself. The list adds the Arturia MiniLab 3 (for its driver switched off) and "Novation Circuit / Circuit Tracks", which a first Circuit takes from here.
- Guided setup: Start… maps the controls one by one.
- MiniLab 3 driver: On, CoolSynth drives the MiniLab's screen and knobs; Off, the MiniLab is a keyboard like any other.
- Single control: right-click a knob on the panel and choose MIDI learn.
- Reset: Remove all mappings…, then Remove or Cancel.
- ×, Escape or a click beside it closes it.

The guided setup has 17 steps: Browse knob, Browse knob press, Page button, Knob 1 to 8, Layer A, Layer B, Effects, Volume, Shift, Back.
- Each step reads "Step 3 of 17", names the control, says what to do ("Turn the knob a little right, then left, and release."), shows "Current: CC 21 ch 1" or "Current: not mapped", then "Waiting for input…" or what was heard.
- A control moved: "Got it: CC 21 ch 1." and the next step a moment later.
- Back, Skip and Done; Escape goes back to the card. Skip what your keyboard lacks.
- A button at the Browse knob's step: two buttons step left and right instead.
- No pads: they do nothing in CoolSynth.

What a set-up controller does:
- With the lid closed: knobs 1 to 8 hold the 8 macros, and of macros 5 to 8 one reading FREE hands its knob on, 5 to Glide, 6 to Brightness, 7 to Space, 8 to Volume, its value line reading "→ GLIDE"; the browse knob scrolls the sound list and its press loads the row or opens a room; Back goes up one level.
- With the lid open: knobs 1 to 8 hold the settings of the card a press or the browse knob chose, eight at a time, the main four first. That card is outlined and its knobs numbered 1 to 8. The browse knob steps from card to card.
- The Page button steps through the card's pages of eight, round from the last to the first; Shift with the browse knob does too and stops at the ends. Without either, the first page only.
- Faders 1 to 4: Layer A, Layer B, Effects and Volume; Volume's top fifth is the boost up to +12 dB.
- Shift, held: the knobs turn finely.
- Pads: nothing.
- Small badges on the panel show what each control holds now: 1 to 8 on knobs, F1 to F4 on the four volumes, "CC74" on a learned setting. They hide with no controller set up.

A Novation Circuit's knobs send only once MIDI CC out is on in its Setup view (Shift + Save); either synth's eight macro knobs turn knobs 1 to 8.

## The MiniLab 3

With its driver on, CoolSynth drives the MiniLab's screen and knobs in the app and in a DAW; the window opened last has it.
- Its knobs and faders work as any set-up controller's; its main knob browses and its press loads; Shift with the main knob turns the pages; Shift with a knob turns it finely.
- With the lid open its screen names the card on its first line, "A - Ladder", with "1/2" when the card has two pages; for 1.5 s after a knob turns, its second line shows the setting and value, "Cutoff 1.20 kHz", and else the slot, "P2 Ladder".
- With the lid closed it shows the sound list, " *" after the sound playing.
- Its pads do nothing and stay dark.
- MIDI learn and the guided setup hear it with its driver on.

## MIDI learn

Every knob's menu has "MIDI learn", with the control already learned at its right, "CC 74".
- A macro's learns the macro itself; Layer A, Layer B, Effects and Volume learn the fader's place.
- "Remove MIDI mapping" once mapped; "MIDI controller setup…" opens the setup card.

Learning, on the hint line:
- "MIDI learn Cutoff: turn a knob right, then left · Esc: cancel".
- "CC 74 ch 1 received. Turn the other way, then release".
- Done: "Cutoff: CC 74 ch 1", "(relative)" for an endless knob.
- A button pressed for a knob: "Cutoff needs a knob, not a button. Right-click to retry."

## The menus

Every menu has the panel's look: a head, rows, the current choice lit; a dim row does nothing. Escape or a click beside it closes it.

A knob's menu, headed by its place, "A · P2 Ladder · Cutoff":
- `Reset`, with `Double-click` at its right.
- `Enter value…`, with `Ctrl-click` at its right, which opens the typing box; dim on a small knob.
- `Modulate with ›`, on a card's knob: the sources that can reach the setting, the envelopes, the LFOs, the other sources, then the macros by their names, a rule between each group. One that moves it already is ticked. Picking one adds it at +25 %, as a drop does, and opens the knob's box; picking a ticked one opens the box. With the layer's 24 slots in use, a dim first row says so and the sources are dim.
- Then each modulation of the knob, `Remove LFO 1` with its amount, and `Remove all modulation` with two or more; each is one undo step.
- `MIDI learn`, `Remove MIDI mapping`, `MIDI controller setup…`.
- `Lock through sound changes`, which reads `Unlock` while the setting is locked.
- `Host ›`, in a DAW: the DAW's own items for the setting, where it gives any.

A locked setting keeps its value when a sound loads into its layer, from the list, the browser or the DAW.
- A slot's setting stays locked only while the slot holds the type it was locked on. With another type there, the knob shows no padlock and its hint says where the lock waits, "locked on Ladder"; locking it there replaces the waiting lock.
- Locks are kept with the project. Reset sound… and loading the Init sound clear them; Clear on a layer keeps them.

A card's slot menu, from a right click on its head; the Amp and Notes cards have none:
- `Change type ›`: the types of its kind, Off last. A source's own file goes with its old type, except between Sample and Grain; the modulations that end in the slot go too, as with Paste of another type and Clear; the notice counts them and Undo brings them back.
- `Copy` (Ctrl+C) and `Copy with modulation`; `Paste` (Ctrl+V), dim unless the clipboard holds a slot of the same kind.
- `Swap with ›`: the slots of the same kind in both layers, each with what it holds; an effect swaps with the master's effects too. Modulations follow their slot; into the other layer only those whose source means the same there (a macro, the playing sources), the rest counted in the notice.
- `Reset`: the type's own start. `Clear`: the slot empty.
- A copied slot pastes into another CoolSynth too, in this or another DAW. Each Paste, Swap, Reset and Clear is one undo step.

The other menus:
- A layer tab's right click: see "The tab row".
- A sound's right click: see "The sound list".
- The modulator row's: `Copy`, `Paste`, `Reset`.
- A step of the step sequencer: `Slide`, ticked while on, the same as a click on its top.
- A card's type, a Sample's or Grain's sample, the Matrix's source, Scaled by and curve.

## The computer's keys

- Ctrl+Z and Ctrl+Y: undo and redo. Some DAWs keep Ctrl+Z for themselves; with nothing to undo or redo, CoolSynth hands the key to the DAW.
  - The hint line says what was undone and where, "Undo: B · P1 Ladder · Cutoff (in layer B)".
  - While you hold a knob, they wait until you let go.
- Ctrl+S, in the app: Save sound. In a DAW it is the DAW's.
- Ctrl+F: the search box, or the browser's while it is open.
- Ctrl+C and Ctrl+V: copy and paste the slot or modulator with the keys, else the one under the pointer.
- Tab and Shift+Tab: the next or previous control, round the whole panel. F6 and Shift+F6: the next or previous region (Top bar, Picture, Macros, Global, then the sound list and the Arp box, or the tabs, the rows of cards, the effects, the sources and the modulator row, then the keys).
- Ctrl+Tab and Ctrl+Shift+Tab: the next or previous tab, with the lid open.
- On a knob, a bar or an amount with the keys: the arrows (Shift for fine), Page Up and Page Down, Home the minimum, End the maximum; Delete resets; Return opens the typing box.
- Return and Space press a button or a switch; the arrows move through tabs and other choices.
- Shift+F10 or the Menu key: the menu of the control with the keys, else of the one under the pointer.
- In a menu: the arrows, Home and End, a letter for the next row starting with it, Enter or Space to choose; Right opens a "›" row, Left goes back; Escape or Tab closes it.
- In the sound list: Up and Down, Page Up and Page Down, Home and End move the cursor and load; Enter opens a room; Backspace goes back. In a DAW only after a click on the list; else the keys are the DAW's.
- Escape: closes what is open, the last first (a learn, a drag, a menu, a Rename or Delete box, the knob's box, Save sound, the browser, the controller card, Preferences), and the keys go back where they were.

An amber mark shows the control with the keys, after a key only, never after a click.

Narrator and other screen readers hear each control's name and value, and the notices.

In REAPER a plug-in window gets the keys only with "Send all keyboard input to plug-in" on: right-click the plug-in window's title bar.

## To check before this replaces the old paper

Not sure, read and not tried:
- Glide in Always follows the layer the model is on, set by a press on a card or the browse knob (`PlayStrip.cpp` 843), not the tab in view, which sets Into. `docs/interface-v3.md` says "the layer in view".
- Up, down, Enter and Escape with the lid open, while the editor itself has the keys: they turn the old model's main knob, with nothing shown (`PanelEditor.cpp` 392); left out above.
- Which loads clear the undo history: a saved sound, a project and Reset do (`SynthAudioProcessor.cpp`); a factory sound into one layer was not checked.
- "The shared mode runs at the device's own period": from `docs/design/LATENCY.md`, not measured on a real device. The device type names are JUCE's.
- Narrator: nothing has run with it. The browser's rows, the Matrix's rows and the guided setup's lines are not heard yet (TODO 56); whether this manual names that before the release.
- The MiniLab section against `docs/minilab3-screen.md`: whether the manual keeps both.
- The file's name: this replaces `docs/interface-v3.md`; whether it keeps that path.
