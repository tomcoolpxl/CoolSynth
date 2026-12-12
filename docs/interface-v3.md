# CoolSynth: the panel

What the player sees and does in CoolSynth's window, read from the code under `src/plugin/panel/`, `src/ui/`, `src/interface/` and `src/mcp/`.
The panel was replaced in D375; the old MiniLab drawing and its specification (D140 to D147) are in git history.
How the parts are built: `docs/design/INTERFACE_ARCHITECTURE.md`. Why each part looks as it does: `docs/design/INTERFACE_PLAN.md` and `docs/design/interface-packages/`.
Words in capitals are printed in capitals on the panel; menu rows and lists are printed as written here.

## The window

The window has two faces.
- With the lid closed: the top bar, the live picture, the macros, the sound list with the Arp and Chord box, the hint line and the keys.
- With the lid open: the same top part, then the editor of a layer or the Matrix in place of the sound list.

It is 1280 wide at its design size.
- Lid closed it is 614 high, 546 with the keys folded.
- Lid open on a layer it is 942 high; a folded effects row, a folded modulator row, a compact Sources or Filters row and folded keys each make it shorter.
- The Matrix tab is as tall as the layer tab shown last, so changing tab never changes the window's height.

The corner resizes the window and keeps its shape, from half the design size up to the screen's height.
- A window opens at the size it had when the project was saved, the design size for a new one; the app opens at its size from last time.
- In the app the window moves up when the lid would push it past the bottom of the screen.

Remembered on this computer, for every CoolSynth: the theme, the value arcs switch, folded rows, compact cards, folded keys, effect cards' sizes and pins, the source chosen in the modulator row.
Saved with a DAW's project: the lid and the tab, with the window's size. The app always opens with the lid closed.
Kept while the plugin stays loaded, not saved: List or Grid in the Matrix.

## The top bar

From left to right.
- COOLSYNTH.
- ‹ and ›: the sound before or after in its room; they stop at the room's ends.
- The sound's name with a small ▾. A click opens the browser. An edited sound reads "(edited)" after its name.
- SAVE: opens Save sound, as Ctrl+S does in the app.
- REVERT, only while the sound is edited: each layer back as it was right after its last load, from a snapshot taken then, without asking. One undo step; the faders and locked settings stay.
- The room, the kind and how the layers play, as `MAIN STAGE · LEAD · STACK`.
  - The last word is STACK, SPLIT or VELOCITY SPLIT and the split point; a one-layer sound has none. One of your own reads MY SOUNDS in the room's place.
- ARP, with a lamp lit while the arp is on: a click switches the arp the Arp and Chord box shows.
- In the app, TAP and the app's tempo in BPM: two taps set it, then the last four; the tempo drags as a knob (Shift fine, the wheel, a double-click for 120.0, Enter or Ctrl-click to type), 40 to 240, kept on this computer and through every sound. In a DAW the DAW's tempo, and no TAP.
- The voices playing, as `3/32 VOICES`.
- The CPU reading, as `CPU 7%`: amber from 60 %, red from 90 %. A click opens Preferences.
- Undo and Redo, two curved arrows: as Ctrl+Z and Ctrl+Y. Dim with nothing to undo or redo; on hover each names its step.
- PANIC: every sound stops at once, tails too.
- PREFS: Preferences.

## The live picture

A dark glass under the top bar draws the sound as it plays. A block too quiet to hear (under -60 dBFS), or a layer turned all the way down, stays flat.
- Layer A on one line, layer B under it, each block in the order the sound passes through it: the sources, the filters and shapers, the Amp, then the layer's effects.
- The master effects sit on a line between the two layers, after the point where both layers meet, and end at OUT.
- A slot switched off is left out.

A block shows its slot's tag (G1, P2, I1, F1; the Amp has none), its name and a trace of its own sound, taken from the engine while it plays.
- Ladder and SVF add their mode, as `SVF · HP` or `LADDER · LP24`.
- Where the line is full the names shorten (`DLY`, `REV`, `WT`), then show the tag alone.
- Sources are joined by `+`, the other blocks by amber arrows.

The OUT meter: two columns, green and amber up to -1 dB; red while the output clips, from -1.9 dBFS, and held 1.5 s so a short clip is seen. It catches every block's peak, and falls to rest when the host stops. Pointing at it gives the peak on the hint line.
A click on a block opens the lid on its layer and unfolds the block's card. A master effect opens on layer A's tab.

## Macros and Always

MACROS: eight knobs for the whole sound, shared by both layers, each with its own colour.
- A macro carries the sound's own name for it, as `WARMTH`. One that the sound neither names nor uses reads FREE and is drawn faint, and still turns.
- `Rename…` in a macro's menu, on its knob or its name, names it for this sound, up to 12 characters; an empty name gives the plain one back. One undo step.
- Six small dots before a macro's name show it can be dragged onto a knob to modulate it (see Drag to modulate).

ALWAYS: GLIDE, BRIGHTNESS, SPACE, LAYER A, LAYER B, EFFECTS and VOLUME.
- Glide is the glide of the layer in view: opening a layer's tab moves it, the card pressed last and a controller's knobs there too. While both layers play it reads GLIDE A or GLIDE B.
- Brightness moves every filter's cutoff of the sound together and Space makes every reverb and delay wetter or drier; both read 0 % at their middle, where the sound is as designed.
- LAYER A, LAYER B and EFFECTS are the volumes of the two layers and of the effects.
- VOLUME is the master volume, with a 0 dB mark at four fifths of its turn and up to +12.0 dB above it.
- A knob that does nothing at the moment, as Glide on an empty layer, is drawn pale and still turns (see Knobs).

OPEN THE LID ▾ sits at the right of these knobs; with the lid open it reads CLOSE THE LID ▴.

## The sound list

With the lid closed the sound list sits under the knobs.
- At its top: the search field (`Search sounds`, Ctrl+F), BY ROOM and BY KIND.
- A sound loads whole, both layers; a row's menu loads it into one layer. A sound marked A+B fills both layers.

The rows at the top level: `Undo: back to <sound> (edited)` while an edit can be called back, `Clear layer B` while layer B has a sound (else `Clear layer A`), `Show by kind` or `Show by room`, then the rooms or the kinds.
- Inside a room: `‹ Back`, then its sounds, each with the boxes of what makes its sound (VA, FM, WT, Sample and so on) and A+B where it fills both layers.
- A search lists every sound whose name holds the words, each with its room beside it.
- A click loads a sound; a click on a sound already loaded does nothing, so an edit stays; the second click of a double-click does nothing.
- The arrow keys move through the list and load as they go; the wheel only scrolls it, and the lit row stays on the sound playing.
- A loaded sound's row shows the layers that have it, A, B or AB, where the other rows have a lens.

A right click on a sound opens its menu: `Load into layer A`, `Load into layer B`, `Rename…`, `Delete…`, `Show in folder`, `Back`.
- Rename, Delete and Show in folder work on your own sounds only; a deleted sound goes to the Recycle Bin.
- A right click elsewhere in the list goes back one level.

## The Arp and Chord box

Beside the sound list with the lid closed: one arp and one chord.
- The box edits the sound's arp, which plays both layers (SETS BOTH LAYERS), unless the layer tab shown last has its own arp switched on; then its head reads `ARP · LAYER A`.

ARP: ON or OFF, LATCH, and the knobs RATE, PATTERN, OCTAVES, GATE and SWING.
- 10 MORE unfolds the box over the hint line with CHANCE, RATCHET, RATCH PROB, ACC EVERY, ACCENT, RHYTHM, PULSES, STEPS and ROTATION, and the switch NEW PATTERNS (random choices go on instead of repeating). LESS folds it.
- With LATCH on and a key kept down, every key pressed adds a step.

CHORD: the knobs CHORD and STRUM, and LEARN, which takes the next chord played.

## The lid open: tabs

The tabs LAYER A, LAYER B and MATRIX.
- A layer's tab shows SOLO or MUTED while a layer is soloed.
- Beside them: BALANCE, DETUNE and SPREAD for the two layers, bars dragged left or right that work as knobs do: Shift, the wheel, a double-click to reset, Ctrl-click or Enter to type, the knob's right-click menu with MIDI learn and Lock.
- At the right, on a layer's tab, a dashed box shows the other layer's blocks, as `LAYER B VA → AMP`, with CLICK TO EDIT.

A right click on a layer's tab: `Copy to layer B`, `Swap A and B`, `Double`, `Other layer: octave down`, `Other layer: octave up`, `Solo`, `Clear`.
- Then `Copy layer`, `Paste into layer A` and `Paste into layer B`: the whole layer through the clipboard, from this or another CoolSynth. The Paste rows are dim until a layer is copied.
- Each action says on the hint line what it did and to which layer; Double what it sets (WP15 bundle 7).

A layer's tab has three lanes of cards, then the source strip and the modulator row.
- Sources: the loaded G1 to G3, with the Amp card in a column of its own at the right.
- Filters: the loaded P1 to P3, with the Notes card under the Amp card.
- Effects, one lane across the width: the layer's I1 to I6, then Master effects: F1 to F6, shared by both layers.
- Only loaded modules are drawn, packed to the left; a slot keeps its place, its DAW parameters and its learned controls.
- A dashed `+` at the end of each group opens the list of types and fills its first empty slot. An empty lane shows one wide `+ Add a source`, `+ Add a filter or shaper`, `+ Add an effect`; an empty layer `+ Add a source to start Layer B`.
- A click on Sources or Filters makes the lane's cards compact or opens them again; a click on the effects label folds the lane to one line, as `Effects: Delay, Reverb`. A label lights while the pointer is on it.

## Cards

A card is one slot.
- Its head: an arrow, its type's name (numbered, `VA 2`, where a group holds two), its power dot, and at the right "N more" and `x` (Clear, one undo step; a card of one or two knobs shows "+N" and no `x`).
- Under the head: a little screen drawn from the card's settings (a VA's wave, a filter's curve, a delay's taps, a reverb's tail, an envelope) and as many knobs as the lane gives it: a card is 84 wide and 52 more a knob, every card of a lane the same knob count.
- A card dragged by its head onto another card of its lane swaps the two slots, one undo step; the DAW's lanes and learned controls stay with the place.
- While a note plays, a source's screen draws the shape, frame or cycle in use, modulation included; a filter or shaper keeps its set curve and adds a thin one for the response in use.
- The power dot switches the slot on or off: filled when on, hollow when off. The Amp and Notes cards have none, nor has a compact card: its name goes pale while the slot is off.
- An off slot's knobs and screen go pale, the hint says "slot off", and the knobs still turn.
- A click on the type's name opens the list of types for that kind of slot.
  - Sources: VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip, Kick, TB-303, 808 Drums, 808 Metal, 808 Snare & Clap, Off.
  - Filters and shapers: Ladder, SVF, Crusher, Folder, Drive, Formant, Comb, Off.
  - Effects: Drive, LoFi, Phaser, Flanger, Chorus, Delay, Reverb, Compressor, EQ, Pump, Grain, Room, Pitch, Stutter, Off.

"N more" unfolds the card downward over the lanes below with all its settings, in rows of the card's own knob count; LESS or a click outside folds it. One card unfolds at a time.
- A dot by "N MORE", in the ring colour, shows a hidden setting is modulated; its hint names the hidden settings changed from the type's start.
The arrow makes a card compact: its four main settings become bars with name and value, dragged left or right. Compact cards and rows stay so until opened.

The Amp card: AMP with ENV 1, the layer's LEVEL, PAN, PITCH and the envelope's VELOCITY; its screen draws envelope 1 with a dot moving along it while a note plays.
The Notes card: NOTES with VOICES, the knobs MODE, VOICES, GLIDE and BEND (the bend range).
- 7 MORE adds the arp's RATE, PATTERN, OCTAVES, GATE and SWING and the chord's CHORD and STRUM.
- OWN ARP in its head gives the layer its own arp and chord; off, the layer plays the sound's, and those knobs' names are lettered dim with "Sound's arp, both layers" in the hint.

On a Sample or Grain card the sample's name stands in the first knob's place. A click opens the browser's Samples tab for that card.
- The Sample and Grain cards have NORMALIZE, Off or On, right after KEY TRACK (on G2 and G3 COMBINE and AMOUNT follow it). It starts On, which levels a file of your own; Off plays the file at its own level.
  - Its hint and the file's name say the gain the file was levelled by; on a library instrument it is idle, "built-in instrument". A Sample's instrument is saved by name, and copied by name too.
- A file of your own that is not there reads `Missing` in red in the name's place, its path on the hint line; its block on the glass reads MISSING. Within a second of the file coming back, its name returns.
- The card's screen draws the recording it plays, your own file or a library instrument too, once it is read; a Wavetable card playing your own table draws that table's frame.

## The effects lane

An effect card keeps its screen at every size; when the lane is too full the card with the most knobs loses one from its right, and when every card is down to one knob the card touched longest ago turns very narrow (its name upright and small knobs in a column). Twelve effects fit.
- The arrow makes a card very narrow; a click on a very narrow card opens it whole again.
- While the pointer rests on the lane, a touch from automation or a controller waits: nothing moves under it until it leaves.
- Keep this size, in the card's right-click menu, keeps a card at its size; kept cards shrink last.
- Loading a sound makes every card whole again.

## The source strip and the modulator row

The strip, labelled DRAG ONTO A KNOB, has a chip for each modulation source of the layer: ENV 1, ENV 2, ENV 3, GLOBAL ENV, LFO 1, LFO 2, GLOBAL LFO 1, GLOBAL LFO 2, STEP SEQ, CHAOS, DRIFT, VELOCITY, REL VELOCITY, KEY, RANDOM, AFTERTOUCH, MOD WHEEL, PITCH BEND, EXPRESSION.
- Each chip draws its source moving: an envelope's shape, an LFO's cycle, the steps, a line at the value. A source nothing uses is dim.
- A click on a chip shows its settings in the modulator row under the strip, and the chip is filled in its colour; a drag modulates (see Drag to modulate).

The modulator row shows the chosen source: its name, how many settings it moves in the layer, a sentence on what it does, a picture and its knobs.
- An envelope: ATTACK, DECAY, SUSTAIN, RELEASE, TIMES, then DELAY, HOLD, the three curves, VELOCITY, KEY TIME, LOOP and ONE SHOT. Envelope 1 always moves the layer's level.
- An LFO: SHAPE, RATE, DELAY, FADE, then SYNC, DIVISION, PHASE, RETRIGGER and ONE SHOT, and WHEEL on LFO 1.
- The step sequencer: DIVISION, LENGTH, GLIDE and RETRIGGER, and 16 steps: drag a step up or down, click its top to slide into it.
- CHAOS has RATE; the playing sources (VELOCITY, KEY, MOD WHEEL and the rest) have no settings.
- The row folds to one line, `MODULATOR: CLICK A SOURCE TO EDIT`; folded, a click on a chip unfolds it with that source's settings.

## Knobs

Every knob on the panel works the same.
- Drag up or down; with Shift held, finer.
- The wheel moves it a step.
- A double-click anywhere on it puts it back to its start.
- Ctrl-click (Cmd-click on a Mac), Enter on a knob that has the keyboard, or `Enter value…` in its menu types a value; Enter sets it, Escape leaves it.
- A typed value that is not one is refused: the hint line says so, as `Cutoff: "abc" is not a value`, and the box stays open.
- Its number follows while it moves, and the hint line names it with its value.
- One drag is one undo step: Ctrl+Z undoes, Ctrl+Y redoes.

A knob that does nothing at the moment is drawn at 40 %, its name and value in the dim ink, and still turns.
- Its hint says why and what wakes it, right after the value, as `Arp · Rate: 1/16 · idle: arp off, turn on Arp`.
- Where one action wakes it, its menu's first row does that, as `Turn on Arp`, `Set Mode to Poly` or `Unsolo B`.

A knob's value: a pale line round the knob and a bright band up to its pointer, from the start, or from the middle for a setting with a middle (pan, pitch, Brightness, Space).
- The band is orange on a card and in the macro's colour on a macro. KNOB VALUE ARCS in Preferences switches band and line off.

## What a modulated knob shows

A knob moved by modulation draws a ring outside its band for each of its two largest modulations.
- A ring runs from the value up, or both ways for a source that swings both ways (the LFOs, STEP SEQ, CHAOS, DRIFT, KEY, RANDOM, PITCH BEND).
- Its colour is the source's: each macro its own, the envelopes theirs, the LFO-like sources theirs, the playing sources the lettering's.
- More than two: "+N" after the knob's name, as `+2`; pointing at it lists them, a click opens the knob's box.
- A ring can be dragged up or down to set that modulation's amount; Shift is finer, a double-click removes it, Shift with a double-click sets it to 0, and a connection the engine always makes does not move. A ring takes the press only where it is drawn; elsewhere on the rim the knob turns.

While a note plays, the value in use shows as a moving arc from the set value to where the sound is now, with a dot at its tip.
On a very narrow effect card the small knob shows its band, one ring (its largest modulation), the moving arc and the dot; a second modulation shows only in its box and the Matrix.
A knob whose setting is locked shows a padlock on its cap, every size, its value lettered under it as unlocked; BALANCE, DETUNE and SPREAD show it inside their bar, left of the value; and the hint line adds `locked` (see Right-click menus). A slot's setting locked on another type shows no padlock; its hint adds `locked on Ladder`.

## The knob's box

A click on a knob's name, its "+N" or a compact bar's name opens the knob's box beside the knob, a small tail pointing at it, or at its left near the window's edge; the knob keeps a ring while the box stands.
- The head: the setting's name, its place, as `A · P2 LADDER`, and ×.
- Its value.
- One row per modulation: the source's colour and name, an amount bar (drag left or right, Shift for finer, a double-click for 0, the wheel a step) and × to remove it.
- A connection the engine always makes reads `fixed` and cannot be removed.
- With nothing on it: `No modulation. Drag an envelope, LFO or macro here.`, or `Can't be modulated.` for a setting that takes none.
- At its foot: SHOW IN THE MATRIX ›, which opens the Matrix on that modulation, REMOVE ALL with two or more modulations, and RESET VALUE, which puts the setting back to its start and keeps its modulation.
- A click outside or Escape closes it.

## Drag to modulate

Drag a chip from the source strip, or a macro's name by its dots, onto a knob.
- A press that moves 5 pixels starts a drag; one that does not is a click.
- A copy of the chip follows the pointer on a dotted line from where it started.
- Every knob that can take the source lights with a full ring in the source's colour; so does the edge of a compact bar. A very narrow card lights its outline when all its small knobs can take it; when only some can, those knobs light, each with a ring.
- The hint line says what a drop would do, or why it cannot: the layer's 24 modulation slots are full, or the source cannot reach that setting (a voice's envelope or LFO never reaches an effect).

A drop adds the modulation at +25 %, or -25 % when less than a quarter of the travel is left above the value, as one undo step, and opens the knob's box beside the knob to set the amount.

Hovering a chip, a macro's name or the modulator row outlines every knob that source moves, in its colour; the modulator row's hint line names them.
- A drop on a knob the source already moves opens its box.
- A drop on nothing adds nothing; Escape cancels the drag.
- The Amp's LEVEL and PAN take a drop too: it modulates the layer's loudness or pan, and the knob itself stays where it is.
- The Always knobs, the macros' own knobs and BALANCE, DETUNE and SPREAD take none.

## The Matrix

The Matrix tab lists every modulation of the sound.
- GRID and LIST at its top, the grid first and shown at first, and `NEW MODULATION: DRAG A SOURCE ONTO A KNOB` at the right.

As a list: groups for layer A (`01 LAYER A 3 OF 24`), layer B and the master effects; the columns SOURCE, AMOUNT, MOVES, SCALED BY and CURVE.
- A row's source and its SCALED BY source are chosen from menus; its amount is a bar to drag (Shift for finer, a double-click for none, a double-click on the number to type, the wheel a step); × removes the row.
- MOVES names the target as its card and setting.
- Curves: Linear, Unipolar, Exponential, Logarithmic, S-Curve, Quantized. Where the column is narrow Exponential and Logarithmic read EXP and LOG.
- Under each layer, `▸ 6 FIXED` unfolds the connections the engine always makes; they cannot be removed.

As a grid (WP16): the sources in use across the top, the settings they move down the side in the list's groups; a card knob in each modulation's cell, its band from the top in the source's colour and its amount under it.
- The knob turns as a card's does; a click rings it and opens its box beside the grid: the amount, SCALED BY, CURVE, BYPASS, SHOW IN THE LIST › and REMOVE.
- An empty cell is a socket; a double-click adds a modulation there at +25 %. A layer with all 24 in use fades its sockets.
- A routing bypassed stays but moves nothing; its knob is pale. Saved with the sound; older sounds load with none bypassed. In a host each is a switch, "A Mod 1 Bypass", at the end of the list.
- `▸ 6 FIXED` at a group's head shows the fixed connections as rings; a second modulation of the same source and setting gets a second row.

## The browser

A click on the sound's name opens the browser over the whole window.
- Tabs: SOUNDS, MY SOUNDS and SAMPLES; a search field; two lines naming each layer's sound and room, as `A  REESE · MAIN STAGE` and `B  EMPTY`, with (EDITED) on an edited layer; LOAD INTO with WHOLE, A and B; CLOSE.
- LOAD INTO: WHOLE replaces both layers; A or B loads into that layer and keeps the other. It goes back to WHOLE each time the browser closes.
- Filters in columns: ROOM, KIND and MADE WITH on Sounds (My sounds has no Room); SOURCE and FAMILY on Samples.
- The table: NAME, KIND, ROOM, MADE WITH and RATING, each row with a play button and five stars; a loaded sound's row shows A, B or AB where the lens is.
- A sound whose library instrument is not installed has its name greyed; its hint says which instrument and to run the installer again. Saved sounds in My sounds too, and the closed window's sound list.
- A click loads a sound and a double-click loads it and closes the browser; a click on the loaded sound does nothing; the arrow keys load the row above or below; the wheel only scrolls.
- The play button auditions a sound with a short phrase that suits its kind; the names and the marks stay on the sound loaded.
- The audition ends on a second click of its play button, another play button, Escape, a click on a row (which loads it) or closing; moving the pointer away does not end it.
- The line above the foot shows the panel's notices too, as `Supersaw uses both layers: A and B replaced.` and `Loading <instrument>…`.
- A click on a star rates the sound; a click on its own star again clears the rating.
- A right click on a sound gives the sound list's menu without Back.
- At its foot: the sound loaded with its play button and stars, `LOCKED: <SETTINGS>` while settings are locked, `UNDO: BACK TO <SOUND> (EDITED)` and `CLEAR LAYER A` (the LOAD INTO layer, or on WHOLE layer B while it has a sound).
- Escape, CLOSE or a click on the dimmed panel closes it; during an audition, Escape ends the audition first.

The Samples tab picks what a Sample or Grain card plays; it opens from the card, its head naming the card, as `FOR A · G1 SAMPLE`.
- Opened from the sound's name, its head names the slot a click fills, as `FOR A · G2 (EMPTY)`, with INTO A and B: a sample chosen there edits the sound, and Revert takes it out.
- SOURCE: Instruments (the built-in samples and the installed library instruments, each style its own row), Your files (WAV, AIFF and FLAC files and folders in the library's User folder; a folder plays as a kit, one file per key) and Recent.
- FAMILY: Keys, Strings, Brass, Winds, Mallets and Bells, Organs, Plucked; a family with nothing installed is left out.
- Library instruments, and styles of them, that are not installed are not listed.
- A Grain card lists the built-in samples and your files.
- Choosing a sample is one undo step.

## Save sound

PREFS › SAVE SOUND… opens the Save sound box over the panel.
- SOUND NAME, and KIND, one of the ten kinds (No kind until one is picked).
- SAVE and CANCEL; Enter saves, Escape cancels.
- A name in use shows `NAME ALREADY IN USE`, and Save asks `Replace "<name>"?`; the old one goes to the Recycle Bin.
- Your sounds are kept in `Documents\CoolSynth\My Sounds` and appear in the browser's My sounds and in the list as the room My Sounds.
- A project whose saved sound's file is gone names it `<name> (file missing)` and keeps the file's path; with the file back, the project finds it again.

## The hint line and the keys

Under the panel, the hint line says what the control under the pointer is, its value and how to work it, as `A · P2 Ladder · Cutoff: 12.0 kHz · drag · Shift: fine · double-click: reset`.
- With nothing under the pointer: `Point at a control to see what it does.` On the app's first start, until the first note, it says where to play, and so does the glass's empty layer B row.
- A macro's hint names what it moves, largest first, as `Bell: 0 % · moves A · G3 VA Level 35 %, A · G1 FM2 Ratio 18 %`; with the lid open, pointing at a macro outlines those knobs.
- In the app, KEYS, OCTAVE ‹ C4 ›, VELOCITY and HOLD at the line's right: the computer keys switched, their octave, velocity and Hold.
- A notice stands in its place for a few seconds after something happened, as `Modulation added: Env 2 → A · P2 Ladder · Cutoff: +25 %` or a project from another CoolSynth version that cannot be opened.
- While a library instrument loads: `Loading <instrument>…`, which the top bar's room line shows too.
- The room line names each layer's room when the layers play two sounds, as `A MAIN STAGE · B CONSERVATORY · STACK`.

The keys: five octaves from C2, played with the mouse; held keys turn orange.
- PITCH springs back when let go, MOD stays where it is left; both follow a keyboard's bend and mod wheel.
- In the app, each computer key's letter is printed on the piano key it plays.
- An orange line over the keys marks the range of your keyboard, from Preferences' KEYBOARD SIZE. With a MiniLab 3 the keys move by whole octaves to keep its 25 keys in sight.
- `▾ HIDE THE KEYS` folds them, `▸ SHOW THE KEYS` brings them back.

## Right-click menus

Every knob, on a card, a macro, an Always knob, in the Arp and Chord box, and BALANCE, DETUNE and SPREAD, has one menu, headed by the knob's place, as `A · P2 Ladder · Cutoff`.
- `Reset`, with `Double-click` at its right: the same as a double-click.
- `Enter value…`, with `Ctrl-click` at its right, which opens the typing box on the knob's number; dim on a small knob, which has no number.
- `Modulate with ›`, on a knob of the open lid's cards: the sources that can reach the setting, the envelopes, the LFOs, the other sources, then the macros by their names; one that moves it already is ticked. A screen reader hears the four groups by name.
  - Picking one adds it at +25 %, as a drop does, and opens the knob's box; picking a ticked one opens the box.
- Under it, each modulation of the knob as `Remove LFO 1` with its amount at the right, and `Remove all modulation` with two or more.
  - With the layer's 24 modulation slots in use, the rows are dim under a line that says so.
- `MIDI learn`, with the control already learned, as `CC 74`, at its right; `Remove MIDI mapping`; `MIDI controller setup…`.
- `Lock through sound changes`, which reads `Unlock` while the setting is locked.
- `Host ›`, the DAW's own items for the setting, where the DAW gives any, under two dim lines: the name the DAW lists and what its lane follows.
- A macro's menu learns the macro itself.

A locked setting keeps its value when a sound loads into its layer, from the list, the browser or the DAW.
- Locks are kept with the project. RESET SOUND… and loading the Init sound clear them.

A right click on a card's head opens its slot menu; the Amp and Notes cards have none.
- `Change type ›`, `Copy` (Ctrl+C), `Copy with modulation`, `Paste` (Ctrl+V; only when the clipboard holds a slot of the same kind), `Swap with ›` (the slots of the same kind in both layers), `Reset` (the type's defaults) and `Clear` (the slot empty).
- A copied slot pastes into another CoolSynth too, in this or another DAW.
- The modulator row's cards have `Copy`, `Paste` and `Reset`.
- Each Paste, Swap, Reset and Clear is one undo step.

Shift+F10 and the Menu key open the menu of the control with the keyboard focus, else of the control under the pointer.
The sound list's and the layer tab's menus are under their parts above.

## Keys on the computer keyboard

- Ctrl+Z and Ctrl+Y: undo and redo, 200 steps. Every load, Clear layer and the list's Undo row is a step; only a project opened by the host starts the steps afresh.
  - The hint line names the step with its layer and slot, as "Undo: B · P1 Ladder · Cutoff", and adds "(in layer B)" when that layer is not in view; "Nothing to undo" with none. A learned chord is a step of its own.
  - While a knob is held, Ctrl+Z, Ctrl+Y and Ctrl+V wait: "Let go of the mouse first". A held drag is one step.
  - In a DAW, Ctrl+Z and Ctrl+Y with nothing to undo or redo go to the DAW's own undo.
- In the app, the computer keys play: A S D F G H J K L ; ' are C4 to F5, W E T Y U O P the black keys, Z and X the octave, C and V the velocity (1, 20, 40 … 120, 127), Space Hold. They go by the key's place, so AZERTY plays Q S D F … M Ù with W and X for the octave. Ctrl and Alt shortcuts, text fields, menus and boxes keep their keys; a key held while the window loses the focus is let go.
- Ctrl+S, in the app: Save sound. In a DAW it stays the DAW's.
- Ctrl+F: the search field, or the browser's while it is open.
- Ctrl+C and Ctrl+V: copy and paste the slot or modulator with the focus while its focus mark shows, else the one under the pointer.
- Tab and Shift+Tab: the next or previous control. F6 and Shift+F6: the next or previous region.
- Ctrl+Tab and Ctrl+Shift+Tab: the next or previous tab, with the lid open.
- On a focused knob or amount: the arrows (Shift for fine steps), Page Up and Page Down, Home and End move it; Delete resets it; Return opens the typing box. After a click with the mouse, the first key only shows the focus mark.
- Return and Space press a focused button; while the computer keys play, Space presses it only while its mark shows, else Space is Hold.
- Shift+F10 or the Menu key: the focused control's menu.
- Escape: closes what is open, the last first (a learn, a drag, a menu, a Rename or Delete box, the knob's box, Save sound, the browser, the controller card, Preferences), and the focus goes back where it was; with nothing open and the lid closed, back one level in the sound list.
- In the sound list, with the lid closed: Up and Down, Page Up and Page Down, Home and End, Enter to load, Backspace back. Only after a click on the list, in the app as in a DAW; else the keys go to the computer keys or the DAW.
- In the browser's list, its filter columns and the Matrix's list: Up and Down, Page Up and Page Down, Home and End, a letter; the row follows. In the Matrix's grid the arrows go cell to cell, empty sockets too; Enter takes a knob, then Up and Down turn it (Shift fine) and Escape lets it go.
- In a menu: the arrows, Home and End, a letter for the next row starting with it, Enter or Space to choose; Right opens a `›` row, Left goes back; Escape or Tab closes it.

Narrator and other screen readers hear each control's name and value, and the notices; a knob also says what modulates it and which controller knob is on it. They also hear the guided setup's steps, a fold opened or closed, and the rows of Preferences and the menus by their labels.

Some DAWs keep Ctrl+Z for themselves.
In REAPER a plug-in window gets the keys only with "Send all keyboard input to plug-in" on: right-click the plug-in window's title bar.

## Preferences

PREFS or a click on the CPU reading opens Preferences, two columns with CoolSynth's version in the head.
- SOUND: SAVE SOUND….
- AUDIO AND MIDI: AUDIO AND MIDI SETTINGS…, in the app only.
- MIDI CONTROLLER: SET UP…, with the controller found under it, as `None`, `<name> (detected)` or `MiniLab 3 (driver)`.
- KEYBOARD SIZE: OFF, 25, 37, 49, 61, 88.
- RESET: RESET SOUND…, which loads the default sound and clears layer B after asking.
- MULTICORE: AUTO or OFF (voices on several CPU cores, or everything on the audio thread).
- VELOCITY CURVE: SOFT, NORMAL, HARD.
- THEME: GRAPHITE, SILVER.
- KNOB VALUE ARCS: ON, OFF.
- MCP SERVER: OFF, ON, in the app only.
- At its foot, the CPU's load and peak and the cores and threads in use.

## Themes

GRAPHITE, dark, and SILVER, light.
- The theme changes the panel, the plates, the lettering and the knobs. On SILVER the dark lettering is drawn a little heavier, so it reads as heavy as on GRAPHITE; nothing moves.
- The glass, the little screens, the amber displays and the keys look the same in both.
- Colour is kept for meaning: a slot's tag and the line on its screen (sources orange, filters ochre, effects brick red), the modulation rings, and what moves.

## Controllers

Any MIDI keyboard plays CoolSynth; its bend, mod wheel, pressure, sustain and expression reach the sound.
In the app, a MIDI input not seen before opens by itself, on a fresh install too; one switched off in AUDIO AND MIDI SETTINGS… stays off.

The controller setup card opens from PREFS › MIDI CONTROLLER › SET UP… or a knob's `MIDI controller setup…`.
- STATUS: what is set up, as `None`, `<name> (detected)`, `Custom mapping: 12 controls` or, for the MiniLab 3 on its driver, `MiniLab 3 on its driver: knobs, faders and browse knob mapped; MIDI learn hears it too.`
- CONTROLLER PRESETS: a list of ready setups with LOAD: Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3, Arturia MiniLab 3, NI Komplete Kontrol M32 and A series, Novation Circuit and Circuit Tracks. A known controller sets itself up when it is plugged in (of the two Circuits, the Circuit Tracks) while no setup of your own is saved, and the hint line says so once.
- The Circuit's knobs send only once CC out is switched on in its Setup view.
- GUIDED SETUP: START… runs it: 17 steps, each with BACK, SKIP, CANCEL and DONE: knobs 1 to 8, the browse knob and its press, a Page button, the faders Layer A, Layer B, Effects and Volume, Shift and Back. Skip what your keyboard lacks.
- MINILAB 3 DRIVER: On lets CoolSynth drive the MiniLab's screen and knobs; Off makes it a keyboard like any other.
- RESET: REMOVE ALL MAPPINGS…, then REMOVE or CANCEL.
- The setup is the computer's, shared by the app and the plugin in every project.

What a set-up controller does.
- With the lid open its knobs 1 to 8 hold the open card's settings, eight at a time, the main four first; the card has an outline numbered 1 to 8.
- A learned Page button, or Shift with the browse knob, steps through a card's pages of eight; without either, its first page.
- The browse knob steps from card to card with the lid open and through the sound list with it closed.
- With the lid closed the knobs hold the 8 macros. Of macros 5 to 8, one that moves nothing (FREE) hands its knob on: knob 5 to Glide, 6 to Brightness, 7 to Space, 8 to Volume, and the macro's value line reads `→ GLIDE`.
- Faders 1 to 4: Layer A, Layer B, Effects and Volume; fader 4 reaches +12 dB at the top.
- Pads do nothing.
- Small badges name what each control holds now: 1 to 8 on the knobs, F1 to F4 on Layer A, Layer B, Effects and Volume, and a learned setting's own, as `CC74`. They follow the lid and the open card, and hide with no controller set up.

A single setting is learned from its knob's menu: `MIDI learn`, then move a control a little right, then left. Escape cancels. While it listens, the knob has an amber ring and a LEARN tag.

A controller's knob that moves nothing says so on the hint line for 2 s, as `Knob 3: nothing on Phaser, it has 2 settings`; turned on an idle setting, the hint line gives its value and what wakes it.

## The MiniLab 3

CoolSynth drives the MiniLab's screen and knobs in the app and in a DAW; the window opened last has it.
- MIDI learn and the guided setup hear it with its driver on.
- Its knobs and faders work as any set-up controller's, its main knob browses and its press loads, Shift with the main knob turns the pages, Shift with a knob turns it in fine steps.
- Its screen names the card on its first line, as `A - Ladder`, with `1/2` when the card has two pages; for a moment after a knob turns, its second line shows the setting and value, as `Cutoff 1.20 kHz`, and else the slot, as `P2 Ladder`.
- A knob with nothing on it shows `Knob 3` and `Nothing here`; an idle setting shows its value and why, short.
- In the sound list its screen shows where you are and the sound under the main knob, with ` *` after the one playing.
- Its pads do nothing and stay dark.
- The protocol: `docs/minilab3-screen.md`.

## In a DAW

The DAW's own mapping comes first (`docs/design/CONTROLLERS.md`).
- The DAW's preset field names the factory sound loaded, or `My sounds: <name>` for a saved sound; that last entry of the list loads nothing when picked there.
- The first parameters are the 8 macros, named as the sound names them, then layer A's Glide, Brightness, Space and the master volume.
- Every other setting is listed with its place first, as `A P2 Cutoff`, `A Env 1 Attack` or `F1 Size`, an unused one as `A P3 (unused 7)`; where the DAW has under 12 characters of room, the setting alone. The names follow a slot's type. The parameters' IDs and order are those of 0.9.5, so automation keeps its setting.
- The CLAP gives the DAW pages of 8: Macros first, then every filled card of both layers with the Amp and Notes cards, then the master effects. A card's pages are named after its place, as `A · P2 Ladder`, and numbered, as `Ladder 1`, `Ladder 2`; the open card is suggested to the DAW.

## The MCP server

In the app, PREFS › MCP SERVER › ON lets Claude Code read and work the running app on `http://127.0.0.1:47613/mcp`. Only this computer can reach it.
- `read_screen` gives the panel as text with the name of every part; `click` works a part by that name, with a value or a choice; `screenshot` pictures the window or one part, enlarged.
- `drag` drags a chip or a macro's name onto a knob, or a knob's ring to an amount.
- `read_screen` also says each idle knob's reason and step, SOLO and MUTED, the card the controller's knobs follow, which words the hint line shows and the CPU's band.
- `get_sound`, `list_parameters`, `set_values` (values as the screen writes them), `set_slot_type`, `list_presets`, `load_preset`, `list_files`, `set_file`.
- `play` plays notes or a timed sequence, tells the loudest output and the voices, and with `file` writes what it played as a WAV.
- `panel` turns the MiniLab's knobs and main knob and presses its Page button; `read_log` reads the flight log.
- `controller` sends a CC, a note or an endless knob's step as a controller would, and says what it reached and moved; `read_screen`'s CONTROLLER line says which card and page the knobs follow, its CONTROLLER MARKS line which badges show where.

Names follow the panel: `macro.3`, `macro.3.name`, `macro.3.menu`, `glass.A.G1`, `play.arp`, `list.row.2.menu`, `tab.matrix`, `tab.layerA.menu`, `card.A.P2.knob.1`, `card.A.P2.knob.1.menu`, `card.A.P2.knob.1.ring.1`, `card.A.P2.menu`, `card.A.G1.lamp`, `source.env2`, `box.reset`, `matrix.row.3.amount`, `matrix.cell.Warmth.A.P2.Ladder.Cutoff` (a knob, or an empty socket's button), `matrix.box.bypass`, `controller.*`, `browser.*`, `saveSound.*`, `prefs.*`, and `escape` for the Escape key.
Out of its reach: AUDIO AND MIDI SETTINGS…, RESET SOUND…, the server's own switch, and the MiniLab 3 driver's switch, which it reads only.
