# CoolSynth: the panel

This describes the C++ panel, removed in 0.36.0, and is kept as history; the screen is now a web page (`docs/design/web-ui-trial.md`).

What the player sees and does in CoolSynth's window, read from the code under `src/plugin/panel/`, `src/ui/`, `src/interface/` and `src/mcp/`.
This is the panel of 0.25.0: the outside designer's newest page, "Consolidate master stuff", with the owner's picks (DECISIONS_LOG.md D604 to D606): the top bar, the top card, the bar with the view switch, the Pinned row and Play. The Editor's rows and cards are his layout of 0.14.0 to 0.16.1 (`docs/design/interface-packages/WP40-simplified-layout.md`) in his look of 0.13.0.
In 0.32.0 the panel follows the owner's direction of 22 December (`docs/design/panel-direction-2026-12-22.md`, D647): the navigation row, Layer B on demand, the strip's tiles, the card states and the full view.
In 0.33.0 (D651) the navigation moved into the top bar, the sound into the strip's bar, the card menus took Bitwig's Cut, Copy, Paste, Duplicate and Delete, and the Arp card has an enhanced view with step lanes.
In 0.34.0 (D664 to D670) a layer's own settings have one place: the Layer lane with two layers, small knobs in the top card's low row with one; the strip's bar became that low row, the panel is tighter, and the envelopes are Amp Env and Filter Env.
In 0.17.0 the screens around the panel took his shapes (`WP41-screens-around-the-panel.md`): the browser, Preferences, Save sound, the menus, the knob's box, the small boxes and the controller card.
The parts he did not draw keep their function: Play's lanes keep everything the closed lid of 0.24.0 had, and the macro handles, the master effects' cards, the Matrix and the sound list keep theirs, in his look. Older panels are in git history.
How the parts are built: `docs/design/INTERFACE_ARCHITECTURE.md`. Why each part looks as it does: `docs/design/interface-packages/`.
The panel is lettered in sentence case; words, menu rows and lists are written here as printed.

## The window

From the top: the top bar with the navigation, the top card, then the sections it shows, each 8 under the one before, the hint line and the keys.
- Controls: the Pinned row.
- Play: the Arp and Chord lanes, and with two layers the Layer lane.
- Editor: with two layers the Layer lane, then a layer's rows, its modulation section and the effects, or the Matrix over the modulation section.
- Keys: the keys with the pitch and mod wheels.

It is 1280 wide at its design size.
- Its height follows the sections shown: 987 with Controls, Editor and Keys and two layers; 912 with one layer, where the top card is 32 taller and there is no Layer lane.
- Controls adds 76.
- Everything sits 20 in from the window's sides.
- When the modulation tiles take a second line the Editor is 50 higher; the settings card hidden by the Mods eye makes it 102 shorter. Folded cards do not: a lane keeps its height.
- The Matrix tab is as tall as the layer tab shown last, so changing tab never changes the window's height.
- When a view is switched the window takes its new size in one step and what stays in view slides to its new place.

The corner resizes the window and keeps its shape, from half the design size up to the screen's height.
- Preferences' Window size sets it to 75, 100, 125, 150 or 200 %, and new windows open at it.
- A window opens at the size it had when the project was saved, at Window size for a new one; the app opens at its size from last time.
- A size taller than the screen is fitted to it; the size chosen comes back when it fits again, as when a section is hidden.
- In the app the window moves up when a section shown would push it past the bottom of the screen, only as far as needed and in the same step as it grows.

Remembered on this computer, for every CoolSynth: the look, the value arcs switch, Window size, the four views, folded lanes, folded cards, effect cards kept at their size, the pop-up hints switch, the source chosen in the modulation section.
Saved with a DAW's project: the tab, with the window's size. The app opens on Quill Tines.
Kept while the plugin stays loaded, not saved: List or Grid in the Matrix.

## The top bar

48 high, on a dark band in both looks. From left to right:
- CoolSynth, in the designer's lettering. A click on it opens the About box: CoolSynth, the version (as `Version 0.34.0`) and Close; a click outside it or Escape closes it too.
- The tempo in BPM. In the app, Tap before it: two taps set it, then the last four; the tempo drags as a knob (Shift fine, the wheel, a double-click for 120.0, Enter or Ctrl-click to type), 40 to 240, kept on this computer and through every sound. In a DAW the DAW's tempo, and no Tap.
- Undo and Redo, two curved arrows joined: as Ctrl+Z and Ctrl+Y. Dim with nothing to undo or redo; on hover each names its step.
- Arp, with a lamp lit pink while the arp is on: a click switches the sound's arp.
- Since 0.33.0 the navigation's buttons sit here too, after CoolSynth, in three sunken groups: Layer A and Layer B, Play, Synth and Matrix, Controls and Keys (see The navigation row).

At its right:
- The voices playing and the CPU reading on one line, as `3/32 voices · CPU 7%`. The reading turns amber from 60 % and red from 90 %; a click on it opens Preferences.
- Panic: every sound stops at once, tails too.
- The gear: Preferences.

## The top card

A card under the top bar with two plates side by side, the chain and the scope on the left, the faders on the right, and the low row under them.

The chain, on the left plate: layer A's row at the top, layer B's at the bottom, each row's tiles in the order the sound passes through them.
- The sources, the filters and shapers, then the Amp, with links between them; then a bracket joins both rows and the master effects follow in columns, before the scope.
- With one layer there is no B row: the tiles take the plate's full height and the master effects follow in the same row.
- Every tile has one width, the room shared evenly, never under 34 and at most 140; at the floor the links narrow from 20 to 10.
- A tile shows one of three steps: under 64 wide the short name (Ldr, Dly, Rev) and the level bar; wider the light, the name and the level bar; at full height and 76 wide or more also its small picture and its main value with its name (a source's Level, a filter's Cutoff, an effect's Mix, the Amp's Level).
- A full-height tile narrower than 76 (one layer, a long chain) shows its picture on top, its name under it, and its value where every such tile has room for it.
- With two layers the picked layer's row stands on a pale blue plate and its letter is a lit button; the other row is at half strength. A click on a row's letter picks its layer.
- Between two sources: a `+` while they are simply mixed; a pink flag with the combine mode's word (Sync, Ring, FM, AM, Live) while the mode is on and the sources play it.
- A click on the `+` or the flag goes to its block: that layer's tab, the Editor shown if it was hidden, and the combine block between the two source cards as the card in hand. Nothing in the sound changes. Its hint reads as `Link between VA 1 and VA 2: FM · click: go to its block`.
- A slot switched off is left out; a muted layer and an empty layer B are drawn faint.
- A click on a chip chooses it: the scope shows that stage, and its card is the card in hand (see Controllers); with the Editor hidden it shows the Editor on that layer.
- Each chip has a level bar along its foot, -48 to +6 dB, a peak tick held 1 s, falling as the meters do.
  - Sources and filters read the loudest single voice before the Amp ("a voice", 0 dB = 2.0); from the Amp on, the bus in dBFS.
  - Past the -6 dB mark the bar turns amber with a notch standing out of it: that stage drives the next one hard. Never red on a chip.
  - A stage under -60 dB for half a second while notes play reads `Silent` (on a crowded chip, a dotted bar); with nothing playing only the track shows.
  - Pointing at a chip gives its level, its peak, what follows it and whether that bends, as `Ladder: -9 dB a voice, peak -7 dB. Goes on to the Amp; nothing after it bends.`

The scope, at the plate's right, 180 by 94: two cycles of the chosen stage, synced to the note's pitch.
- On a source, filter or the Amp it shows the newest voice; on an effect or the output, all voices framed on the newest note.
- With nothing chosen, once the newest voice has ended while its delay or reverb is still heard, it shows the main output until the tail is silent.
- With none chosen it shows the newest voice after the Amp of the layer in view.
- A click on the scope chooses the main output.
- The hint line names the stage, the note and its frequency, as `E4 · 329.6 Hz`, and whether it is synced to its pitch; a noise or drum source is free-running.
- The padlock at its corner locks it to the module it shows, the trace still moving, with `Locked to A · Ladder` beside the padlock: a chip or a click on the scope no longer changes what it shows, until a click on the padlock again.
- A second click on the chosen chip shows the output again.

The right plate holds four faders, Layer A, Layer B, FX Mix and Volume, their caps lettered A, B, Fx and Vol, each with its meter in a window beside it.
- Each layer's Layer Volume, how much of each layer goes into the master effects (the rest joins after them), and the master volume up to +12.0 dB. Every factory sound is levelled to the same loudness with room to spare at 0 dB; past it, Volume makes it up to 12 dB louder.
- A layer fader is the layer's one volume, the same setting as Volume on the Layer lane's Output card: it belongs to the sound, so a sound sets it when it loads. FX Mix and Volume stay through sound changes.
- They work as knobs do: drag, Shift, the wheel, a double-click to reset, typing, the knob menu.
- The app saves where FX Mix and Volume stand as soon as one of them moves, Volume above 0 dB included.
- A Pinned knob holding Volume reads and turns as the Volume fader, the +12 dB above 0 dB included.
- The meters: left and right, -60 to 0 dB in a straight scale, amber above the -6 dB mark, a peak tick held 1 s.
  - Layer A and B read the layer after its fader, FX Mix the master effects' bus, Volume the output.
  - Over 0 dBFS, the hint line says so for 1.5 s; nothing clips there. While the output clips, from -1.9 dBFS, Volume's value reads `Clip`, held 1.5 s.
  - The meters catch every block's peak and fall to rest when the host stops. Pointing at one gives its peak on the hint line, ending as `· drag: Layer A fader`.
  - A press, a drag, the wheel or a double-click on a meter works its fader.

Under the plates, the low row (0.34.0). From the right:
- Init, Save and Revert as one dark block, its right edge the faders' plate's (see The navigation row).
- The sound's unit: ‹, the sound's name with its ▾, ›; its left edge the scope's.
- Left of it, with two layers, Brightness and Space as two sliders. The row is 28 high.
- With one layer the row is 60 high: two lines of eight small knobs, each with its name over its value. Line one: Brightness, Space, Glide, Pan, Transpose, Fine, Mode, Voices. Line two: Bend, Glide mode, Priority, Accent, Threshold, Slide, Unison voices (pale unless Mode is Unison) and More, which opens the layer's big screen: Output, Voices, Unison while Mode is Unison, then Glide Down, Drift and Voice Spread, with Glide Legato Only on its head line.
- A slider is dragged left or right, Shift for fine steps; a double-click resets it; the wheel, Ctrl-click or Enter to type, and the knob's right-click menu with MIDI learn and Lock work as on a knob. A locked one shows a padlock on its thumb.
- Brightness moves every filter's cutoff of the sound together and Space makes every reverb and delay wetter or drier; both read 0 % at their middle, where the sound is as designed.
- Balance, Layer Detune, Layer Spread and Glide left the strip in 0.34.0: they are on the Layer lane's Layers and Voices cards.

## The navigation row

In the top bar, after CoolSynth: three groups of buttons on sunken plates: Layer A and Layer B, Play, Synth and Matrix, Controls and Keys. The picked layer's button is pale blue, the view shown light.
- Layer A and Layer B: the layer the Synth view shows. On the Matrix they pick whose routings it lists; with Play on they show the Synth view on that layer.
- Play, Synth and Matrix are one joined switch, exactly one on: the Play view, the Synth view (the Editor, a layer's cards), or the Matrix. A click on an unlit one switches; the lit one stays. Synth from the Matrix goes back to the layer it was opened from.
- Controls (the Pinned row) and Keys are on/off buttons of their own.
- The hint line says what changed, as `Play shown`; the window's height follows (see The window); the views are kept on this computer.
- With no layer B the second button reads `+ Layer B`, without a light; a click adds an empty layer B and picks it.
- A layer's button carries a Solo or Muted tag while a layer is soloed.

The sound, in the top card's low row (0.34.0):
- ‹ and ›: the sound before or after in its room; they stop at the room's ends.
- The sound's name with a small ▾, between them in one dark unit. A click opens or closes the sound list. An edited sound reads "(edited)" after its name.
- Init, Save and Revert stand joined in one dark block at the faders' right edge; the segment under the pointer lights a step.
- Init: loads the plain starting sound, one undo step.
- Save: opens Save sound, as Ctrl+S does in the app.
- Revert: each layer back as it was right after its last load, from a snapshot taken then, without asking. One undo step; FX Mix, Volume and locked settings stay.
- Save and Revert are dim and do nothing while the sound is not edited; Save's lamp lights while it is.
- A long name is shortened with an ellipsis; "(edited)" stays whole.

A right click on a layer's button: `Copy to Layer B` (on B `Copy to Layer A`), `Delete layer`, `Swap A and B`, `Double`, `Other layer: octave down`, `Other layer: octave up`, `Solo`.
- Delete layer empties it; deleting A while B exists makes B the new A, so a single layer is always A. Delete, Swap and Solo are dim with one layer.
- Then `Copy layer`, `Paste into layer A` and `Paste into layer B`: the whole layer through the clipboard, from this or another CoolSynth. The Paste rows are dim until a layer is copied.
- A second column, `Copy one card to Layer B`: a row for each card of the layer, as `VA`, `Ladder` or `Reverb`, with `over Ladder` or `as a new card` at its right. It copies the card's type, settings, on or off and file into the same place of the other layer; routes and pins stay behind.
- Each is one undo step and says on the hint line what it did and to which layer.
- Copy, Double and the octaves leave the master effects' modulation as it was: none is copied, and the other layer keeps its own.

## The Pinned row

Eight knobs for the whole sound, shared by both layers, in the Pinned row that Controls shows, under the bar.
- Eight places, each its own small plate, its knob with the place's number on its cap, then the tag, the name and the value. With Controls off the panel is 86 shorter.
- A knob is a pin, a macro or free.
- A pinned knob or a macro shows an × at its place's top right: a click unpins the pin, as `Unpin` in its menu does, or clears the macro, as `Clear` does, one undo step.
- A pin is one setting, both ways: `Pin to knob ›` in any setting's knob menu (not the eight, the Matrix's amounts or Scaled by), one undo step, one setting on one knob. Its tag says where the setting lives in short, as `A · Ldr` (Wave, Str, Smpl, Ldr, Crush, Fold, Sat, Form, Dist, Phsr, Flngr, Cho, V Cho, Dly, Rev, Comp, Stut, Src), in its section's colour; the setting's own knob wears the knob's number on its cap, white in a dark circle, its pointer showing past the circle. `Unpin from knob N` in the setting's menu or `Unpin Cutoff` in the row knob's menu lets it go.
  - Pointing at a pinned row knob or at its setting's knob outlines the row knob's place; the number on the setting's cap stays as it is. The row knob's hint names the place first, as `Knob 1 · A · Ladder · Cutoff: 1.69 kHz`.
  - When the setting is not on screen, the way to it is ringed too: its chip in the chain, the other layer's tab, and the card's › strip, or a folded card's `Open ›`.
  - A card's › strip names the pinned settings it hides on its hint, as `pinned: Fine on knob 3`; no number at the card's edge. The faders wear the numbered square.
- A macro carries the sound's own name for it, as `Warmth`, its own colour and a tag `Macro · 3 settings`.
- A free place stays empty: a dotted ring with its number. It moves nothing, on the panel, a controller's knob or the DAW's lane; Brightness, Space and Volume have their own controls in the top card, Glide on the Layer lane or, with one layer, in the low row.
  - Pointing at it lights its place. A click starts pick mode: the place stays lit, the Editor shows, every setting the knob menu's Pin to knob takes has its knob's ring cut into segments (on/off switches cannot be pinned), and the next click on one pins it. A click elsewhere, Esc or the ring again ends it, and its words leave the hint line; the layer tabs and the cards' strips still work.
  - Dragging the ring or the `+` onto a setting pins it there; a drop anywhere else does nothing.
- The host's lane for a pinned knob is the setting: its name ("1 Cutoff"), its value text, and a move of either reaches the other at the next audio block, with no automation written by CoolSynth. The DAW's reset on that lane puts the setting at its own default.
- Pins are kept as `pin1` to `pin8` in the host state, the My Sound file, undo and Revert; 0.9.7 to 0.10.2 load such a sound without them.
- A pinned knob is no modulation source: Modulate with leaves it out, the Matrix says `Knob N is a pin: unpin it first`. A slot's type change lets go of its settings' pins and says so.
- `Rename…` in a knob's menu, on its knob or its name, names it for this sound, up to 12 characters; an empty name gives the plain one back. One undo step.
- A handle beside a macro's name, a small square in its colour with a four-way arrow, drags it onto a knob to modulate it (see Drag to modulate); its name drags too. Free places have none.
- A click on a macro's knob or name selects it: every knob it moves shows the macro's span in its colour and its place is marked until a click elsewhere or Escape; the way to a setting it moves that is not on screen is ringed (its chip, the other layer's tab, a card's › strip), and the hint line says `Warmth moves 2 settings`. Turning the knob selects nothing.
- A click on the handle arms the macro (Return or Space on it too): the Editor shows, the handle fills and the tag reads Armed, every knob it can move has its ring cut into segments, and its spans show solid and uncut on the knobs it already moves. A drag on any of them then sets how much the macro moves it, from -100 to +100 %, without turning the knob; a double-click or Delete removes it, and letting go at 0 % removes it with Undo. Escape, the handle again or a click on empty ground ends it; the layer buttons, the cards' strips and the navigation row keep it.
- `Clear` in a macro's menu empties its place in one undo step: its modulations in both layers and on the master effects, the "scaled by" naming it, its name and its value. The place is Free again, with its `+`.

## The sound list

A click on the sound's name opens the sound list under it, over the sections as a menu is.
- Its head line: the room, the kind and how the layers play, as `Main Stage · Lead · Layer`. The last word is Layer, Split or Velocity split and the split point; a one-layer sound has none. One of your own reads My Sounds in the room's place. When the layers play two sounds it names each layer's room, as `A Main Stage · B Conservatory · Layer`.
- Under it: the search field (`Search sounds`, Ctrl+F) with a × that clears it, By room and By kind, then five rows in view.
- At its foot, `Browse…` opens the full browser and closes the list.
- Escape, a click outside it or a click on the name again closes it; a click on a row loads the sound and leaves the list open.
- A mark at its right shows where the rows in view are while there are more than five.
- A sound loads whole, both layers; a row's menu loads it into one layer. A sound marked A+B fills both layers.
- A load ends the sound before within 10 ms: its held notes, the pedal's, its arp and its effect tails, both layers even on a load into one. No Panic is needed; a key held through the load plays again when pressed.

At the very top, under its own heading Init, the Init row: an empty sound with one layer, at its defaults.

The rows at the top level: `Undo: back to <sound> (edited)` while an edit can be called back, `Clear layer B` while layer B has a sound (else `Clear layer A`), `Show by kind` or `Show by room`, then the rooms or the kinds.
- Inside a room: `‹ Back`, then its sounds, each with pills for what makes its sound (VA, FM, WT, Smp and so on) and A+B where it fills both layers; a sound whose instrument is not installed is greyed with a `Not installed` pill.
- A search lists every sound whose name holds the words, its room's pill first; with no hit, `No sounds found` under `‹ Back`.
- A click loads a sound; a click on a sound already loaded does nothing, so an edit stays; the second click of a double-click does nothing.
- The arrow keys move through the list and load as they go; the wheel only scrolls it, and the lit row stays on the sound playing.
- A loaded sound's row is lit and shows the layers that have it, A, B or AB, at its left.

A right click on a sound opens its menu: `Load into layer A`, `Load into layer B`, `Rename…`, `Delete…`, `Show in folder`, `Back`.
- Rename, Delete and Show in folder work on your own sounds only; a deleted sound goes to the Recycle Bin.
- A right click elsewhere in the list goes back one level.

## Play: the Arp and Chord lanes

Play shows two rows of lanes under the top card or the Pinned row, each lane with its name on a strip at its left.
- The first row: the Arp.
- The second row: the Chord.
- With two layers, the Layer lane under them (see The Layer lane). The Voices lane of 0.33.0 is gone: its settings are on the Layer lane's Voices card, or with one layer in the top card's low row.
- The Arp and the Chord are the sound's, one of each; Plays beside the Arp switch says which layers the arp plays.
- The Arp card's bottom edge has a small ⌄: the enhanced view (see below).
- The Arp and the Chord have a side column with › at their right. The Arp's opens its full view: the pattern screen large at the left, On, Hold, Euclid, Plays, Div, Pattern and Oct on the head line, the other knobs in their groups. The Chord's makes it wide, its keys (the chord on C, its notes lit, the root marked) beside its settings in the row; wide, its lower › opens its full view and its upper ‹ makes it normal again. ×, Escape or a click on the dimmed rows closes a full view.

Arp: one card, from the left:
- The Arp switch, then Plays: a three-stop switch, A, B and A+B, as the Filter Env card's Target, its name on the line of Arp and Hold. A+B by default; on A or B the other layer plays the keys as held, as a pad under an arpeggiated layer. A click on a word takes that stop.
- The Hold switch.
- The knobs Div, Pattern, Oct, Gate, Swing and Chance.
- The Euclid switch and Rotate (Offset before 0.34.0).
- The trigger loop's Length and Triggers, then the note loop's Length and Triggers, each pair after its name written upright.
- With Arp off, Plays, Hold, Euclid and the knobs go pale and still work.
- Div: 1, 1/2, 1/4, 1/8, 1/16, 1/32, the triplets 1/4T to 1/32T, the dotted 1/4D, 1/8D, 1/16D; 1/16 by default.
- Swing delays every second step.
- A value longer than eight letters is printed short under its knob (Played, Rnd walk); the hint line gives it whole.
- A click on Pattern opens its list in two columns, a small picture beside each order (0.35.0); a drag still turns it, the 0.35.0 orders last. With 4 held notes, numbered 1 to 4 from the bottom:
  - Down/Up: Up/Down turned over, 4 3 2 1 2 3.
  - Up then Down: up, then the top note again and down, 1 2 3 4 4 3 2 1.
  - Down then Up: 4 3 2 1 1 2 3 4.
  - Thumb Up: the lowest note between the others rising, 1 2 1 3 1 4.
  - Thumb Down: the lowest note between the others falling, 1 4 1 3 1 2.
  - Pinky Up: the top note between the others rising, 1 4 2 4 3 4.
  - Pinky Down: the top note between the others falling, 3 4 2 4 1 4.
  - Diverge Up: Diverge upside down, 2 3 1 4.
  - Oct runs these over the octaves as one range, as Converge does.
- With Hold on and a key kept down, every key pressed adds a step, up to 64.

The enhanced Arp card (0.33.0, D655 and D658): the ⌄ grows the card down to two rows and their gap, in its own row; the Chord row moves down and the window grows.
- At its left every setting in two rows: Arp, Plays, Hold, Div, Pattern, Oct and Steps; under a hair line Gate, Swing, Chance, then Euclid, Rotate and both loops, each loop's name over its two knobs.
- Steps: the pattern's length, 1 to 16 steps; the steps past it are faint.
- At its right the step grid, 16 steps in a dark well, lit where the arp plays now: Notes, the note each step last played, by pitch, with the pattern's name; Steps, a mark a step, filled on, an outline off; Velocity, a bar a step; Length, a bar as long as the note.
- The mouse draws Steps, Velocity and Length: a click on a mark switches the step and a drag sets every step it crosses alike; in Velocity a click or drag sets the bars to the pointer's height; in Length a click or drag across a step sets its length. Each gesture is one undo step.
- The Notes lane edits which note a step plays (0.35.0): drag a step's block up or down to pick a held note, 1st, 2nd and so on from the bottom, and an octave shift over two octaves; a read-out names it while you drag, Ctrl is finer. An edited step has a pale fill, the order's own note a faint outline. A double-click gives the step back to the order; Clear edits in the lane's menu gives all back. Each is one undo step.
- An edit stays when Pattern changes. A step asking for a note above those held wraps round to the lowest, in the same octave. The edits are saved with the sound; they are no DAW parameters.
- An off step is a rest; the pattern still moves on through it, as with Chance. A step's velocity scales the key's; Gate scales the drawn lengths, 100 % plays them as drawn.
- With Euclid on, a step plays only where both the trigger loop and its mark allow it.
- The ⌃ on the bottom edge goes back to the normal card; › opens the full view; `‹ Fold` folds the card to its Arp switch, and `Open ›` brings it back as it was left.
- The card's state is saved with the sound; a sound saved before 0.33.0, a factory sound and Init show it normal. Such sounds play every step at full velocity and length, as before.

Euclid: two loops on the arp's steps.
- On each step the trigger loop says whether a note starts, and the note loop whether the arp moves on to the next note in Pattern order.
- Length is a loop's steps, Triggers how many of them fire, spread evenly (a Euclidean rhythm).
- A note keeps its pitch through its gate, even when the note loop moves on under it.
- With both loops alike (8 steps and 4 triggers each, the default), every note played is the next one.
- With different loops the rhythm and the melody drift apart: a trigger loop of 7 with 4 triggers against a note loop of 5 with 3 repeat together after 35 steps.
- Rotate moves both loops by whole steps, −8 earlier to +8 later.
- Euclid off: a plain arp, every step plays and moves on; Rotate and both loops are pale.
- Chance drops a note at random; the note loop still moves on.
- On the arp's own clock the loops start at the first key; with a DAW playing they count from the song's start, so any playback point plays the same.

Chord: the Chord switch, Learn, and the knobs Chord and Strum.
- Chord: Octave, Fifth, Major, Minor, Sus2, Sus4, Major 7, Minor 7, Dominant 7 (Dom 7), Major 9, Minor 9, Minor 11, Custom 1, Custom 2, Custom 3.
- The switch turns the chord on and off; the knob keeps its chord either way, pale while the switch is off.
- Strum's value is in whole ms from 100 ms, as `-200 ms`.

Learn: the round button with a lamp, joined by a line to the Chord knob.
- Set Chord to Custom 1, 2 or 3, click Learn and play a chord: the lamp blinks blue until the chord is in that slot, then Learn goes off.
- A learned chord is one Undo step; a second click on Learn cancels.
- Learn is dimmed on a built-in chord and with Chord off.
- An empty custom slot plays the key alone.

## The Layer lane

With two layers (0.34.0, D665), a fifth lane at the top of the Editor, and in the Play view under the Arp and Chord lanes: the settings of the layer picked in the navigation row.
- Its name strip reads `Layer A` or `Layer B`, in the pale blue of the picked layer's row on the strip.
- Its cards have no on/off dot, no × and no slot menu, and never fold; the › widens a card in its lane, else opens its big screen, its knobs in captioned groups.
- With one layer there is no Layer lane: the layer's settings are small knobs in the top card's low row, and More opens them all (see The top card).

Output: Volume, Pan, Transpose, Fine. Its picture draws the level as a bar and the pan as a line with a dot.
- Volume is the layer's fader, the same setting.

Range: Low key, High key, Low vel, High vel. Its picture lights the layer's keys on a small keyboard and its velocities on a bar.

Voices: Mode, Voices, Glide, Bend; behind the ›, Accent, Threshold, Slide, Glide Mode and Priority. While Mode is Unison, Unison's Voices, Detune and Spread come first behind the ›, in a group of their own on the big screen.
- A click on Mode also opens its list: Poly, Mono, Legato, Unison. A sound saved in the Kit mode still plays in it and shows Kit.
- A note at or over the Threshold velocity is accented: louder, more of Env Amount, a shorter Filter Env decay; accents close together build up.
- Slide is a fixed glide into a note played over a held one; Glide rules the others.
- Threshold is pale while Accent is 0, Slide in Kit mode.

Layers, at the lane's end, for both layers: Mode, an upright switch of three (Layer, Split, Vel), then Split, Balance and Fade; behind the ›, Detune and Spread between the layers (Layer Detune and Layer Spread in the DAW). Its picture draws both layers' keys, the split between them.
- In Split, Split is the split note: it moves layer B's Low key and layer A's High key, one under it, in one undo step. In Velocity it is the velocity split.

## The lanes

A layer's tab has lanes of cards, each 109 high with its name upright in a strip 22 wide at its left, joined to the lane; the cards 97 high, 6 in and 6 apart.
- The strip is in the lane's colour, a filled strip with a small shadow to its left. It turns grey when nothing in the lane is on: no source or filter on, or none of the layer's effects on. Master effects' own tab goes grey when none of them is on.
- Mods' strip is yellow, Amp Env's and Filter Env's purple; these three never go grey.
- The strips read Sources, Filters, Mods, Fx and Master fx: the layer tab says which layer.
- The lanes have corners 10 round, the cards 8.
- Sources: the layer's loaded sources, in a lane 882 wide; beside them at the right, the Amp Env lane, 358 wide, with the Amp Env card.
- Filters: the loaded filters and shapers, 8 under Sources; beside them, the Filter Env lane with the Filter Env card.
- Then the modulation section, the whole width.
- Effects last: the layer's own effects in the Fx lane under Sources and Filters, and beside it the Master fx lane, shared by both layers.
- Only loaded slots are drawn, packed to the left; a slot keeps its place, its DAW parameters and its learned controls.
- A dashed `+` ends each group and opens the list of types; it fills the group's first empty slot. An empty lane shows one wide `+ Add a source`, `+ Add a filter or shaper` or `+ Add an effect`; an empty layer `+ Add a source to start Layer B`.
- A click on a lane's name strip folds every card in it, or unfolds them all when all are folded. The lane keeps its height. Amp Env and Filter Env never fold. A strip lights while the pointer is on it.

## Cards

A card is one slot.
- Its head: its on/off dot first, over the screen's left edge, then its type's name in the lane's colour (numbered, `VA 2`, where a group holds two), and at the right ×, which clears it (one undo step).
- The × shows only while the pointer is on the card or the card has the keys, near the card's top right corner; its room stays, so the name never moves. A card of one or two knobs has it where its name leaves room; Amp Env, Filter Env, the Layer lane's and folded cards have none.
- At its right edge, a strip 20 wide with one arrow, ›: a click opens All settings. Where nothing is hidden it is dimmed and does nothing. Under the arrow, a dot in the ring colour when a hidden setting is modulated.
- The strip's hint says `All settings · 5 more` and names the hidden settings modulated, changed from the type's start or pinned.
- Under the head: a little screen 52 by 44, a dark glass with rounded corners, drawn from the card's settings (a VA's wave, a filter's curve, a delay's taps, a reverb's tail, an envelope), with `‹ Fold` under it; then its knobs: a card is 101 wide and 54 more a knob, its strip included.
- A VA card shows Shape, Semitone, Fine and Octave first, then Level, Pan, Unison and Detune; a controller's pages and the DAW's remote pages follow the same order.
- A card dragged by its head moves within its lane (0.35.0): a line shows where it goes in, dropped on a card's middle it takes that card's place, Escape cancels; one undo step. A source moves with its combine block, and the first source's Combine goes Off. Matrix routes go with the card; the DAW's lanes and learned controls stay with the place, and the hint line says so.
- While a note plays, a source's screen draws the shape, frame or cycle in use, modulation included; a filter or shaper keeps its set curve and adds a thin one for the response in use.
- The on/off dot switches the slot on or off: a 12 dot with a dark ring, filled in the lane's colour when on and the card's when off. The Amp Env and Filter Env cards have none. A folded card has it at its top left; its name goes pale while the slot is off.
- An off slot's knobs and screen go pale, the hint says "slot off", and the knobs still turn.
- A click on the type's name opens the list of types for that kind of slot.
  - Sources: VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip, Off.
  - Filters and shapers: Ladder, SVF, Crusher, Folder, Saturator, Formant, Comb, Diode, Off.
  - Effects: Distortion, LoFi, Phaser, Flanger, Chorus, Delay, Reverb, Compressor, EQ, Pump, Grain, Room, Pitch, Stutter, Vintage Chorus, Tremolo, Off.
  - Tremolo (0.33.0): Rate, free or synced to the tempo with Sync and Division, Depth, Shape from sine to square, Phase 0 to 180° (the right side's swell later than the left's), Mix. Its screen draws the loudness over two cycles, a second line for the right side.

A card has these states, in the Sources, Filters and both effects lanes (0.32.0, D647): folded, normal (four knobs; only a row's first card may show fewer, on a load), wide (after its ›, more of its own knobs in the row) and the full view.
- When a sound loads each row is laid out once: every card at four knobs; where four do not fit the last cards fold, from the right; then from the left each card takes one more knob in turn while there is room.
- The first card of a row never folds on a load while one knob fits: it drops to fewer knobs instead, so a master lane with Delay and Reverb shows Delay at two knobs.
- After that only your clicks change a card. When one opens or widens and the row has no room, the others step down: the card touched longest ago first, a wide card back to four knobs before a card at four knobs folds.
- The › widens a card by four of its own knobs; where its row has no room, or on Amp Env and Filter Env, it opens the full view.
- After a row's last card, a small plain `+` on the cards' middle adds one.
- Folded: 68 wide, its on/off dot and its name short where the designer gave one (Rev, Dly, V Cho 2), its screen full size and `Open ›` under it, no knobs and no strip. `Open ›`, or a click on the card, gives the normal card with its whole name. A small dark dot inside its on/off dot says a macro or a modulator moves one of its settings.
  - With five or six master effects, Fx and Master fx each take half the effects row. An effect opened or added where its half is full opens, and the others of that half fold.
- Normal: its head, its screen and the knobs its lane has room for.
- The full view: opened large over the rows, which dim; nothing in them moves. Its head line has its light and name, then all its switches and stepped choices (Amp Env: Loop, One Shot; VA: Shape), × at the right and a hair line under it; below, its picture large at the left and all its knobs. ×, Escape or a click on the dimmed rows closes it. One card opens at a time.
- `‹ Fold` under its screen, or a click on the screen, folds a normal card; on the Sample and EQ cards a click on the screen opens the big screen. Amp Env and Filter Env never fold and have no Fold.
- The big screen (0.33.0, D661): the full view of Amp Env, Filter Env and every filter with a cutoff (Ladder, SVF, Diode) is 1040 by 316, its picture 592 by 250 at the left with handles on it, its knobs in captioned groups at the right.
- Since 0.35.0 every card opens a big screen: its picture large and its knobs under group headings, in more rows where it has many; the modulators' too, from their settings card. The Sample card, the EQ and the step sequencer have their own (below).
- Delete or Backspace clears the card in hand, as its ×: one undo step, with the notice and Undo. Not while a macro is armed, a menu or a text box is open.
The card the controller's knobs follow wears a 2 px dark outline inside its edge, and its knobs their numbers in small rounded squares at their top right, the opened card's too. A click on a card makes it the card in hand, Amp Env and Filter Env included.

The Amp Env card: Env 1, the amp envelope, which always moves the layer's level. Attack, Decay, Sustain and Release show; opened, Velocity and the rest of the envelope: Times, Delay, Hold, the three curves, Key time, Loop and One shot. Since 0.34.0 the card is the envelope alone: the layer's Volume, Pan and Transpose are on the Layer lane's Output card.
- Its screen draws envelope 1 with a dot moving along it while a note plays. A click on it opens the big screen, as on Filter Env's.
- The big screen draws the envelope on a time ruler and a level ruler, with the note-off line. Three points edit it: the attack's top moves Attack sideways, the decay's end Decay sideways and Sustain up and down, the release's end Release sideways. The handle in the middle of each curve sets its Curve, so the three Curve knobs are not on the big screen. The groups: Stages, Scaling, and on Filter Env also Filter (Env Amount).
The Filter Env card: Env 2, the filter envelope. Attack, Decay, Env Amount and Target show; opened, Sustain, Release, Velocity and the rest of the envelope.

Editing on a picture (0.33.0, D661):
- Handles show while the pointer is on a card's picture, and always on a big screen.
- While you drag, the value reads out at the pointer and the knob of the setting you drag is outlined. The knob, the DAW's parameter and the picture move together.
- Ctrl drags ten times finer. Each drag is one undo step.
- A filter with a cutoff has one handle on its curve, on the card and on the big screen: sideways Cutoff, up and down Resonance. The big screen draws the response on a frequency ruler (20 Hz to 20 kHz) and a level ruler, without the Cutoff and Resonance knobs.
- Env Amount: how far Env 2 moves what Target names, -100 to +100 %. It is the Matrix's fixed Env 2 row, and since 0.34.0 it is on the Filter Env card alone (the first filter's card had it second before).
- Target is an upright switch of three stops: Cutoff (every Ladder, SVF and Diode of the layer), Pitch (every source of the layer) or Cutoff + Pitch (both at once; printed `C + P` on the switch and under it, whole in the hint). Env Amount then moves that, 100 % being 4 octaves; towards pitch on a square curve, as the minilogue xd's, so half way is an octave. A click anywhere on it, its name included, steps to the next.
- Its screen, as the Amp Env card's, draws Loop as a thin line at the sustain and One shot dashed.
- Opened, both say under their screen what the envelope moves, as `1 destination`.

Between two source cards sits the combine block, a pink block 60 wide and the card's height: how the second source plays with the one before. The chain's link between the two sources leads to it.
- Its dot switches Combine on or off; on, it goes back to the mode last set.
- The mode in its dark foot, as `FM →`: a click or the wheel steps through the modes the type has (VA and Chip: Sync, Ring, FM, AM; FM2, FM4 and Wavetable: Ring, FM, AM; Grain: Ring, AM, Live; the rest: Ring, AM); a right click lists them with Off.
- Amount, a knob as any other: it can be pinned and modulated. It is pale while the mode takes no amount (Off, Sync, Live) or the type lacks the mode, and the hint says what to choose.
- The word goes pale, and the chain shows "+", wherever the mode does nothing: Sync after a source other than VA, Chip, FM2, FM4 or Wavetable, FM at Amount 0, a second Grain on Live, or the source before it empty or off. The hint says why.
- The first source has none; neither has a third source after an empty second.

The Diode card has Mode after Resonance, LP, BP or HP (a 12 dB high-pass); its screen draws the curve of the mode. Key track sits behind the arrow, as on the Ladder.

On a Sample or Grain card the sample's name stands in the first knob's place. A click opens the browser's Samples tab for that card.
- The Sample card shows Sample, Start, End and Loop. End, 0 to 100 % and 100 % by default, is where a note stops: a note that does not loop fades out over 10 ms as it reaches End. With Loop on, Loop End stops at End at the latest; an instrument's own loop plays only when it ends before End, else the note stops at End. With Reverse on, End counts from the sample's end as Start does. End at or below Start still plays a short piece, 1 % of the sample and at least 10 ms. End can be modulated (the Matrix's G1 End, G2 End, G3 End) and the screen marks it like Start. It rests on a slice and on a folder playing Kit, where each piece plays to its own end.
- The Sample and Grain cards have Normalize, Off or On, right after Key track. It starts On, which levels a file of your own; Off plays the file at its own level.
  - Its hint and the file's name say the gain the file was levelled by; on a library instrument it is idle, "built-in instrument". A Sample's instrument is saved by name, and copied by name too.
- The Sample and Grain cards have Tune, Off or Auto, after Normalize. A file you load turns it to Auto: the note found in the file, or the note its name names, plays on its own key, so the file is in tune on every key. Its hint says the note, as `found A3 +12 cents`, `A3 from its name` or `no clear pitch: plays at C4`.
- The Sample card's Files says how a folder plays: Kit, one file a key from First Key; Keymap, each file on the key its name names (C3, F#2, Bb4: middle C is C4); Round Robin, the next file each note; Random, a file by chance, never the same twice running. A folder you load is set to Keymap when every file names a note, else Kit.
- Drop a WAV, AIFF or FLAC file, or a folder of them, on a Sample or Grain card. The card lights while it hovers and the hint line says what it will load.
  - It is copied into your files first, then loaded as one undo step. A Sample card takes one file, a folder (up to 64 files, its subfolders left out) or several files, which become a new folder named after the first; a Grain card takes the first file.
  - A file already there with the same name and contents is the one loaded (`Already in your files`); another with the same name is saved as `Voice (2).wav`.
- A file of your own that is not there reads `Missing` in red in the name's place, its path on the hint line; its chip in the chain reads `! Missing`. Within a second of the file coming back, its name returns.
- The Sample card's Slices cuts a sample across the keys, in equal pieces or at its hits.
- The card's screen draws the recording it plays, your own file or a library instrument too, once it is read; a Wavetable card playing your own table draws that table's frame.

The Sample's big screen (0.35.0, D667), opened by a click on the card's screen:
- The recording across the width, both sides in one lane, over a time ruler; the play line runs while a note plays.
- Start and End are flags on top, the loop's start and end flags below, the loop tinted, with a handle for its crossfade. Drag a flag or the handle, Ctrl finer; each drag is one undo step.
- Snap to zero, on at first, puts a flag on the nearest zero crossing. Fit shows the whole recording.
- The overview strip under it shows the whole recording with the view as a box: drag the box, or turn the wheel over the recording to zoom.
- A drag across the recording selects a piece; its bar offers Set start and end, Set loop and Zoom to selection. A click elsewhere drops it.
- A sliced sample shows its slices as lines with their keys.
- The card's knobs stand under the recording in groups. Nothing here changes the recording itself.
- The loop flags and Set loop work on the library's samples; your own recording keeps its own loop.

## The effects lane

The EQ (0.35.0) has four bands, each with Type, Freq, Gain and Width, and Output.
- Types: Low cut, Low shelf, Bell, Notch, High shelf, High cut. At first a low shelf at 100 Hz, bells at 1.2 and 2.4 kHz and a high shelf at 8 kHz, all at 0 dB.
- Gain is -18 to +18 dB; Width is the band's Q, 0.1 to 18.
- A click on its screen opens its big screen: the curve on a frequency and a level ruler, a point a band. Drag a point sideways for Freq and up or down for Gain; the wheel on it, or the two handles at its sides, set Width. A read-out names the values while you drag and the band's own curve is tinted. Double-click sets a band back to 0 dB. Type and Width per band and Output are knobs beside it.
- A sound saved before 0.35.0 with the old EQ (Low, Tilt, High) loads on bands that play it the same.

The Compressor's screen draws its curve, input across and output up; while sound passes, a dot rides the curve at the input's peak. Pointing at it gives the input peak and how far it turns the sound down.

An effect card keeps its screen at every size; when the lane is too full the card with the most knobs loses one from its right, and when every card is down to one knob the card touched longest ago folds. Room left over goes back as knobs, to the card with the most settings hidden first.
- read_screen says such a card is `folded by the lane`, one folded by its arrow or the strip `folded`.
- While the pointer rests on the lane, a touch from automation or a controller waits: nothing moves under it until it leaves.
- Keep this size, in the card's right-click menu, keeps a card at its size; kept cards shrink last.
- Loading a sound makes every card whole again.

## The modulation section

The section labelled `Mods`, 158 high under Filters (56 with its card hidden), has a tile for each modulation source the layer uses. Env 1 and Env 2 have none: they are the Amp Env and Filter Env cards, and a knob's Modulate with still picks them.
- A tile is 104 by 44 and draws its source moving over its name: an envelope's shape, an LFO's cycle, the steps, a line at the value.
- The tiles narrow as more are shown; past a line's room they take a second line, and the window grows by 50.
- A tile whose last modulation goes stays until the next load.
- The section starts on the first source in use; a source not in use (Env 3, Layer Env) has no tile until `+ Add modulator` adds it.
- `+ Add modulator` opens a menu of the sources not shown, in four groups: Envelopes, LFOs, Sequencers and random, and Performance. A pick shows its tile and chooses it.
- A click on a tile chooses it, filled in its colour with an edge; a drag modulates (see Drag to modulate).

Layer LFO 1 and Layer LFO 2 are the layer's own two LFOs, one for the whole layer. Voice LFO 1 and Voice LFO 2 run in each voice. Layer Env is the layer's own envelope in the same way. The DAW lists them by the same names.

Under the tiles, one settings card for the chosen tile, 96 high and as wide as what it holds: its name in its colour, its picture 104 by 44 with `Matrix` under it, the amount bar, then its knobs.
- The amount bar shows one of the source's Matrix connections or effect routes in the layer, its target's name and amount under it. It is the same amount as that row's slider in the Matrix: drag it, Shift for finer, double-click to reset, Ctrl-click to type, one undo step each.
- With several, a click on the target's name opens a menu to choose the one the bar shows, and `1 of 3` under the amount says which. A connection set to 0 % counts. The choice belongs to the window, not to the sound.
- With none, there is no bar: its place reads `Not used.` and `Drag onto a knob.` (on Velocity and Mod wheel, `No Matrix use.`, as their fixed amounts are knobs on the card).
- Pitch bend's card has no bar, only Range, the bend range in semitones.
- Velocity's card has Loudness and Cutoff, and Mod wheel's Voice LFO and Layer LFO: the amounts of the connections the engine always makes, the same settings as on the Amp Env card and the LFOs. Velocity's Cutoff opens every Ladder, SVF and Diode of the layer, in any slot (since 0.34.0; before, only the first filter slot's first setting).
- `Matrix` opens the Matrix tab at the modulation the bar shows. With none on the bar, its first modulation in the layer is selected, one you made before one the engine always makes; with none at all, the tab alone. On the step sequencer's card, whose steps stand in the picture's place, it sits on the head line after the name.
- While the Matrix tab is open the same button is lit and reads `‹ Back to Layer A` (or B, the layer tab open last); a click goes back to that tab, whether the Matrix was opened from the card or by its tab.
- An envelope: Attack, Decay, Sustain, Release, Times, then Delay, Hold, the three curves, Velocity, Key time, Loop and One shot.
- An LFO: Shape, Rate, Delay, Fade, then Sync, Division, Phase, Retrigger and One shot, and Wheel on Voice LFO 1 and on Layer LFO 1. Its Smooth Random shape reads `Rnd glide` under the knob.
- An LFO's Shape has Drawn (0.33.0): up to 17 points across one cycle, each line between two points bent or held as a step. A click on the card's picture opens the LFO editor. With Drawn and every two handles 8 px or more apart, the card's picture edits as the editor does and a single click off the handles opens it.
- The LFO editor, 1040 by 316 over the rows: the grid typed on the head line (1 to 16 steps a cycle), the starting shapes Sine, Triangle, Saw, Square and Random steps, the picture with every point and bend handle, then Sync, Rate, Division, Phase, Smooth, Delay, Fade, Retrigger and One shot.
  - Double-click adds a point, or removes the one under the pointer. Drag a point to move it; near a grid line it snaps to it, except with Ctrl. Drag the handle in a line's middle to bend it.
  - Shift-drag draws steps on the grid. A right click on a point: Delete, or Type a value for its level.
  - Smooth rounds the corners of what plays, up to a half-cycle average; the editor draws what plays as a thin line beside the drawn one.
  - ×, Escape or a click on the dimmed rows closes it. Editing it sets the Shape to Drawn.
- Sync, Retrigger, One shot, and an envelope's Loop and Trigger are upright switches in a knob's place: a click or Space flips one, one undo step; a drag and the arrow keys work too. Rate stays a knob.
- The step sequencer: Division, Length, Glide and Retrigger, and 16 steps: drag a step up or down, click its top to slide into it, its foot to accent it (or Accent in its menu).
- Its › opens its big screen (0.35.0): drag a bar, or drag across bars to draw them; Shift draws a straight line; a double-click sets a bar back. The tab at the lane's end drags Length. The playing step is lit. Each gesture is one undo step.
- Env follower follows how loud a layer plays, its tile with the envelopes: Input (This layer or Other layer), Attack, Release and Gain. On layer B with Input Other layer it follows A, so B can duck under A.
- Chaos has Rate; the other playing sources (Key, Aftertouch and the rest) have no settings and say `No settings.`
- The eye button at the start of the tiles, as high as a tile, hides the card and leaves the tiles: an open eye with an arrow up while the card shows, struck through with an arrow down while hidden. A click on a tile while it is hidden chooses that source and keeps the card hidden.

## Knobs

Every knob on the panel works the same.
- Drag up or down; with Shift held, finer.
- The wheel moves it a step.
- A double-click anywhere on it puts it back to its start.
- Ctrl-click (Cmd-click on a Mac), Enter on a knob that has the keyboard, or `Enter value…` in its menu types a value; Enter sets it, Escape leaves it.
- A typed value that is not one is refused: the hint line says so, as `Cutoff: "abc" is not a value`, and the box stays open.
- Its number follows while it moves, and the hint line names it with its value.
- One drag is one undo step: Ctrl+Z undoes, Ctrl+Y redoes.

On a card, an opened card and the Pinned row, Octave is lettered Oct and Resonance Res; the hint line, the knob's box, the Matrix, the DAW and the MCP keep the whole word, and read_screen says `Resonance (printed Res)`.

A knob that does nothing at the moment is drawn at 40 %, its name and value as pale, and still turns.
- Its hint says why and what wakes it, right after the value, as `Arp · Rate: 1/16 · idle: arp off, turn on Arp`.
- Where one action wakes it, its menu's first row does that, as `Turn on Arp`, `Set Mode to Poly` or `Unsolo B`.

A knob is a pale cap (Fresh: a dark one) in a ring; the Pinned knobs and the modulators' knobs stand raised, with soft shadows: a dark track round it, 270 degrees, and the value as an arc in its place up to its pointer, from the start, or from the middle for a setting with a middle (pan, pitch, Brightness, Space). A card's knob ring is 38.7 across; knobs stand 54 apart on cards, in the modulator row and the Arp lane.
- The faders and the low row's two sliders are knobs too, drawn as faders: a drag up or down, or left or right.
- The arc is in the lane's colour on a card and in the macro's colour on a macro. Knob value arcs in Preferences switches the arcs off.

While MIDI learn waits for a control, the knob shows an amber Learn tag in its value line; a slider shows it beside its value.
With the keyboard's focus, a rounded box goes round the knob, its name and its value.

## What a modulated knob shows

A knob has one ring, and modulation never adds another.
- A knob moved by modulation shows a small dot under its ring, in the gap at 6 o'clock: in the source's colour for one source, in ink (Fresh: pale) for several. A modulation that is bypassed or at 0 % does not count. A click on the dot opens the knob's box, which lists them all.
- While a note plays, a white dot on the ring shows the value in use.
- Pointing at the knob, or giving it the keyboard, shows the reach of all its modulations on its ring: in the source's colour on the empty track, a pixel of the track showing on each side, and a thin line along the value arc where it lies over it.
- Selecting a source (a click on a macro, pointing at a tile, a macro's name or the settings card) shows its span on every knob it moves, the same way. A drag on that span sets the source's amount on that knob: one undo step, Shift for finer, let go at 0 % to remove it (with a notice and Undo); a connection the engine always makes does not move.
- While something can be dropped or set on a knob (a source dragged, a macro armed, pick mode), the whole ring of every knob that can take it is cut into segments, the value arc too, so a knob at full value shows it.

A knob whose setting is locked shows a padlock on its cap, every size, its value lettered under it as unlocked; a slider on its thumb; and the hint line adds `locked` (see Right-click menus). A slot's setting locked on another type shows no padlock; its hint adds `locked on Ladder`.

## The knob's box

A click on a knob's name or its modulation dot opens the knob's box: a floating plate 320 wide beside the knob, its top a little above the knob's middle, with a tail pointing at the knob.
- It opens right of the knob, or left of it where it would reach the window's right edge.
- The head: the setting's name, its place, as `A · Ladder`, and ×.
- Its value.
- One row per modulation: the source's colour and name, an amount in a dark well filled from the middle in the source's colour (drag left or right, Shift for finer, a double-click for 0, the wheel a step) and × to remove it.
- A connection the engine always makes reads `fixed` and cannot be removed.
- With nothing on it: `No modulation. Drag an envelope, LFO or macro here.`, or `Can't be modulated.` for a setting that takes none.
- At its foot, from the left, three small buttons: "Show in the Matrix ›", which opens the Matrix on that modulation; "Remove all", with two or more modulations; "Reset value", which puts the setting back to its start and keeps its modulation.
- A click outside or Escape closes it.

## Drag to modulate

Drag a tile from the modulation section, or a macro's handle or name, onto a knob. A drag from a handle with the Editor hidden shows the Editor. To give a macro several knobs one after the other, click its handle to arm it instead (see The Pinned row).
- A press that moves 5 pixels starts a drag; one that does not is a click.
- A copy of the tile follows the pointer on a dotted line from where it started.
- Every knob that can take the source has its ring cut into segments.
- The hint line says what a drop would do, or why it cannot: the layer's 24 modulation slots are full, or the source cannot reach that setting (a voice's envelope or LFO never reaches an effect).

A drop adds the modulation at +25 %, or -25 % when less than a quarter of the travel is left above the value, as one undo step, and opens the knob's box beside the knob to set the amount.

Hovering a tile, a macro's name or the settings card shows that source's span on every knob it moves, in its colour; the settings card's hint line names them.
- A drop on a knob the source already moves opens its box.
- A drop on nothing adds nothing; Escape cancels the drag.
- The Layer lane's Volume and Pan take a drop too: it modulates the layer's loudness or pan per voice, and the knob itself stays where it is.
- Brightness, Space, the faders and the Pinned knobs themselves take none.

## The Matrix

The Matrix tab lists every modulation of the sound, in the Matrix lane: its name on a blue strip at the left, a card holding the list or the grid, down to the modulation section.
- Under it, since 0.22.0, the modulation section of the layer opened last, at the editor's foot as the effects lane on a layer tab: its tiles and settings card. The Matrix takes the height that is left and scrolls; a tile dragged onto a Pinned knob makes a connection there.
- With a line selected, Delete removes it. read_screen's MODULATION line names the section's layer and tiles.
- At the card's foot `New modulation: drag a source onto a knob.` at the left, the Grid | List switch at the right, the grid first and shown at first.

With a busy sound (more routes than the list shows at once, on both layers) the list stands in two columns, Layer A and its effects at the left, Layer B and its effects at the right, the master effects under the shorter one; each half row has its own Scaled by column (0.35.0), a dash where nothing scales the route, a click to choose.

As a list: the head line Source, Amount, Moves and Scaled by, and the count of the layer shown last at its right (`3 of 24`); groups for layer A (`01 Layer A 3 of 24`), layer B, each layer's own effects (`Layer A effects`, `Layer B effects`) and the master effects. An effects group without routes has no heading.
- A row: its source in a dark well in the source's colour, the amount as a slider with its value in a well, `→` and what it moves, Scaled by, the curve, and × at the end.
- A row's source and its Scaled by source are chosen from menus; its amount is a slider to drag (Shift for finer, a double-click for none, a double-click on the value to type, the wheel a step); × removes the row.
- Moves names the target as its card and setting, as `→ VA 2 · Detune`; a target that is no card names its part, as `→ Env 1 · Times` or `→ Amp · Pitch`.
- Curves: Linear, Unipolar, Exponential, Logarithmic, S-Curve, Quantized.
- Under each layer, `▸ 6 fixed` unfolds the connections the engine always makes; they cannot be removed. Mod wheel to Layer LFO 1 is listed at 0 % too.
- The fixed Env 2 line's target is a menu, Cutoff, Pitch or Cutoff + Pitch: the Filter Env card's Target, one undo step.
- A row can move the layer's Accent and Slide (0.23.0), named `→ Voices · Accent` and `→ Voices · Slide`: more accent on the note, a longer slide.

As a grid: the sources in use across the top, the settings they move down the side in the list's groups; a card knob in each modulation's cell, its arc from the top in the source's colour and its amount under it.
- The knob turns as a card's does; a click rings it and opens its box beside the grid: the amount, Scaled by, Curve, Bypass, "Show in the list ›" and Remove.
- An empty cell is a socket; a double-click adds a modulation there at +25 %, a drag up or down adds and sets it, and a single click only says so on the hint line. A layer with all 24 in use fades its sockets.
- A routing bypassed stays but moves nothing; its knob is pale. Saved with the sound; older sounds load with none bypassed. In a host each is a switch, "A Mod 1 Bypass", at the end of the list.
- `▸ 6 fixed` at a group's head shows the fixed connections as rings; a second modulation of the same source and setting gets a second row.

## The browser

A click on the sound's name opens the browser over the whole window.
- Tabs: Sounds, My sounds and Samples; a search field; two lines naming each layer's sound and room, as `A  Reese · Main Stage` and `B  Empty`, with (edited) on an edited layer; Load into with Whole, A and B, three switches whose dot fills on the one chosen; Close.
- A plate with corners 10 round; its buttons 28 high, its filter columns and table on plates 8 round, each row's wash 4 round.
- Load into: Whole replaces both layers; A or B loads into that layer and keeps the other. It goes back to Whole each time the browser closes.
- Filters in columns: Room, Kind and Made with on Sounds (My sounds has no Room); Source and Family on Samples.
- The table: Name, Kind, Room, Made with and Rating, each row with a play button and five stars; a loaded sound's row shows A, B or AB where the lens is.
- A sound whose library instrument is not installed has its name greyed; its hint says which instrument and to run the installer again. Saved sounds in My sounds too, and the closed window's sound list.
- A click loads a sound and a double-click loads it and closes the browser; a click on the loaded sound does nothing; the arrow keys load the row above or below; the wheel only scrolls.
- The play button auditions a sound with a short phrase that suits its kind; the names and the marks stay on the sound loaded.
- The audition ends on a second click of its play button, another play button, Escape, a click on a row (which loads it) or closing; moving the pointer away does not end it.
- The line above the foot shows the panel's notices too, as `Supersaw uses both layers: A and B replaced.` and `Loading <instrument>…`.
- A click on a star rates the sound; a click on its own star again clears the rating.
- A right click on a sound gives the sound list's menu without Back; on a saved sound, Kind › sets its kind, one of the ten or None, in its file.
- At its foot: the sound loaded with its play button and stars, `Locked: <settings>` while settings are locked, `Undo: back to <sound> (edited)` and `Clear layer A` (the Load into layer, or on Whole layer B while it has a sound).
- Escape, Close or a click on the dimmed panel closes it; during an audition, Escape ends the audition first.

The Samples tab picks what a Sample or Grain card plays; it opens from the card, its head naming the card, as `For A · Sample`.
- Opened from the sound's name, its head names the slot a click fills, as `For A · G2 (empty)`, with Into A and B: a sample chosen there edits the sound, and Revert takes it out.
- Source: Instruments (the built-in samples and the installed library instruments, each style its own row), Your files (WAV, AIFF and FLAC files and folders in `Documents\CoolSynth\My Samples`, then in the older `C:\ProgramData\CoolSynth\Library\User`; a folder plays by the card's Files) and Recent.
- Your files has Add files under its list: it opens the system's file window and copies the files you choose into My Samples, by the same rules as a drop. Nothing is loaded; a click on a file in the list tries it, one undo step.
- Family: Keys, Strings, Brass, Winds, Mallets and Bells, Organs, Plucked; a family with nothing installed is left out.
- Library instruments, and styles of them, that are not installed are not listed.
- A Grain card lists the built-in samples and your files.
- Choosing a sample is one undo step.

## Save sound

Prefs › Save sound… opens the Save sound box over the panel.
- A plate 10 round with its fields and buttons 28 high.
- Sound name, and Kind, one of the ten kinds (No kind until one is picked).
- Own tempo, a switch at the right of the Kind row: the sound keeps the tempo in use and brings it when it loads in the app.
- Save and Cancel; Enter saves, Escape cancels.
- A name in use shows `Name already in use`, and Save asks `Replace "<name>"?`; the old one goes to the Recycle Bin.
- Your sounds are kept in `Documents\CoolSynth\My Sounds` and appear in the browser's My sounds and in the list as the room My Sounds.
- A project whose saved sound's file is gone names it `<name> (file missing)` and keeps the file's path; with the file back, the project finds it again.

## The hint line and the keys

Under the panel, the hint line says what the control under the pointer is, its value and how to work it, as `A · Ladder · Cutoff: 12.0 kHz · drag · Shift: fine · double-click: reset`.
- A part is named as its card names it, numbered only where its group holds two of that type, as `A · VA 2` or `Master · Reverb 2`. A Grain effect beside a Grain source is `Grain FX`. The DAW's names name a slot by its place, as `A Filter 2 Cutoff`, and the MiniLab's screen as the card does.
- With nothing under the pointer: `Point at a control to see what it does.` On the app's first start, until the first note, it says where to play.
- A macro's hint names what it moves, largest first, as `Bell: 0 % · moves A · VA Level 35 %, A · FM2 Ratio 18 %`; with the Editor shown, pointing at a macro outlines those knobs.
- In the app, the computer keys' switch, their octave, velocity and Hold at the line's right.
- At the line's right end, `?` with a lamp switches the pop-up hints on and off; on at first, kept on this computer.

Pop-up hints (0.35.0): a hint at the pointer, with the control's name, its place, what it does, its value and range, what modulates it and how to work it, a shortcut where one exists.
- The first comes when the pointer has rested 500 ms on a control; moving on to the next control shows its hint at once, until the pointer has rested 1 s on nothing.
- It stands right of and below the pointer and the control, never over the control, flipped at the panel's edges, 8 px in from them.
- A press, a drag, the wheel, Escape, any key or leaving the control ends it.
- Unison's and the filter's Mode hints carry a small picture.
- A notice stands in its place for a few seconds after something happened, as `Modulation added: Env 2 → A · Ladder · Cutoff: +25 %` or a project from another CoolSynth version that cannot be opened.
- While a library instrument loads: `Loading <instrument>…`, which the sound list's head line shows too.

The keys, shown by Keys in the navigation row: 48 white keys from C0 to A6, an octave further with the octave buttons, played with the mouse, louder the lower on a key the click lands (their hint says so); held keys light.
- The pitch and mod wheels stand left of the keys and hide with them. Pitch springs back when let go, Mod stays where it is left; both follow a keyboard's bend and mod wheel.
- In the app, each computer key's letter is printed on the piano key it plays.
- A line over the keys marks the range of your keyboard, from Preferences' Keyboard size. With a MiniLab 3 the keys move by whole octaves to keep its 25 keys in sight.
- While the layers are split, lines under the keys lettered A and B mark each layer's keys.

## Right-click menus

Every menu has one shape: a plate 6 round with a soft shadow, a dim head line, rows 22 high whose wash under the pointer is 4 round, hair lines between groups, a ✓ before a chosen row, the keys and amounts dim at the right and `›` on a row that opens more. Rows that do nothing now are dim. Fresh draws the same in its dark colours.

Every knob, on a card, in the Pinned row, a fader or slider of the top card, in the Arp and Chord lanes, has one menu, headed by the knob's place, as `A · Ladder · Cutoff`.
- `Reset`, with `Double-click` at its right: the same as a double-click.
- `Enter value…`, with `Ctrl-click` at its right, which opens the typing box on the knob's number; dim on a small knob, which has no number.
- `Modulate with ›`, on a knob of the Editor's cards: the sources that can reach the setting, the envelopes, the LFOs, the other sources, then the macros by their names; one that moves it already is ticked. A screen reader hears the four groups by name.
  - Picking one adds it at +25 %, as a drop does, and opens the knob's box; picking a ticked one opens the box.
  - With the layer's 24 modulation slots in use, the rows are dim under a line that says so.
- `Remove modulation` right under it: with one modulation on the knob it removes that one, its source and amount at the right; with several, `Remove modulation ›` lists each source with its amount, then `All`; dim with none. Each is one undo step.
- `MIDI learn`, with the control already learned, as `CC 74`, at its right; `Remove MIDI mapping`; `MIDI controller setup…`.
- `Lock through sound changes`, which reads `Unlock` while the setting is locked.
- `Pin to knob ›`, with the eight knobs and what each holds now, and `Unpin from knob N` while the setting is pinned (see The Pinned row).
- `Host ›`, the DAW's own items for the setting, where the DAW gives any, under two dim lines: the name the DAW lists and what its lane follows.
- A Pinned knob's menu learns the knob itself, and has `Rename…` and, on a pin, `Unpin Cutoff`.

A locked setting keeps its value when a sound loads into its layer, from the list, the browser or the DAW.
- Locks are kept with the project. Reset sound… and loading the Init sound clear them.

A right click on a card's head opens its slot menu; the Amp Env and Filter Env cards have none.
- Since 0.33.0 Bitwig's five first: `Cut` (Ctrl+X), `Copy` (Ctrl+C), `Paste` (Ctrl+V; dim where the copied card does not fit, its reason at the right, as `a filter copied`), `Duplicate` (Ctrl+D: into the next empty slot of its kind in the layer, else the one before; dim with `no empty slot`), `Delete` (the slot empty).
- Then `Copy with modulation`, `Copy to layer B` (`Copy to layer A` on Layer B, none on a master effect; the same copy as the layer menu's `Copy one card to Layer B`), `Change type ›`, `Swap with ›` (the slots of the same kind in both layers), `Reset` (the type's defaults), and on an effect `Keep this size`.
- A modulator card's menu: `Cut`, `Copy`, `Paste`, `Duplicate` (into the next free modulator of its kind), `Delete` (its routes in the layer go and it is reset; its tile leaves the strip), `Reset`.
- A copied slot pastes into another CoolSynth too, in this or another DAW.
- The settings card has `Copy`, `Paste` and `Reset`.
- Each Cut, Paste, Duplicate, Swap, Reset and Delete is one undo step.

Shift+F10 and the Menu key open the menu of the control with the keyboard focus, else of the control under the pointer.
The sound list's and the layer tab's menus are under their parts above.

## Keys on the computer keyboard

- Ctrl+Z and Ctrl+Y: undo and redo, 200 steps. Every load, Clear layer and the list's Undo row is a step; only a project opened by the host starts the steps afresh. A step that brings back another sound ends the sound playing as a load does.
  - The hint line names the step with its layer and part, as "Undo: B · Ladder · Cutoff" or "Undo: Sample into A · Sample", and adds "(in layer B)" when that layer is not in view; "Nothing to undo" with none. A learned chord is a step of its own.
  - A step that takes something away (a card's ×, Clear, a modulation's Remove, Remove modulation, the Matrix's Remove, an unpin) says what went, with an Undo button after it on the hint line. It stays about 8 seconds, or until the next click, key or change, a controller's or the DAW's automation included; pointing at it keeps it, and Tab reaches it. A long notice is cut, never the button.
  - While a knob is held, Ctrl+Z, Ctrl+Y and Ctrl+V wait: "Let go of the mouse first". A held drag is one step.
  - In a DAW, Ctrl+Z and Ctrl+Y with nothing to undo or redo go to the DAW's own undo.
- In the app, the computer keys play: A S D F G H J K L ; ' are C4 to F5, W E T Y U O P the black keys, Z and X the octave, C and V the velocity (1, 20, 40 … 120, 127), Space Hold. They go by the key's place, so AZERTY plays Q S D F … M Ù with W and X for the octave. Ctrl and Alt shortcuts, text fields, menus and boxes keep their keys; a key held while the window loses the focus is let go.
- Ctrl+S, in the app: Save sound. In a DAW it stays the DAW's.
- Ctrl+F: the search field, or the browser's while it is open.
- Ctrl+C and Ctrl+V: copy and paste the slot or modulator with the focus while its focus mark shows, else the one under the pointer.
- Tab and Shift+Tab: the next or previous control. F6 and Shift+F6: the next or previous region.
- Ctrl+Tab and Ctrl+Shift+Tab: the next or previous tab, with the Editor shown.
- On a focused knob or amount: the arrows (Shift for fine steps), Page Up and Page Down, Home and End move it; Delete resets it; Return opens the typing box.
- With the Editor shown and no knob focused: Delete or Backspace clears the card in hand, one undo step. After a click with the mouse, the first key only shows the focus mark.
- Return and Space press a focused button; while the computer keys play, Space presses it only while its mark shows, else Space is Hold.
- Shift+F10 or the Menu key: the focused control's menu.
- Escape: closes what is open, the last first (a learn, a drag, a menu, a Rename or Delete box, the knob's box, Save sound, the sound list, the browser, the controller card, Preferences), and the focus goes back where it was.
- In the sound list: Up and Down, Page Up and Page Down, Home and End, Enter to load, Backspace back. Only after a click on the list, in the app as in a DAW; else the keys go to the computer keys or the DAW.
- In the browser's list, its filter columns and the Matrix's list: Up and Down, Page Up and Page Down, Home and End, a letter; the row follows. In the Matrix's grid the arrows go cell to cell, empty sockets too; Enter takes a knob, then Up and Down turn it (Shift fine) and Escape lets it go.
- In a menu: the arrows, Home and End, a letter for the next row starting with it, Enter or Space to choose; Right opens a `›` row, Left goes back; Escape or Tab closes it.

Narrator and other screen readers hear each control's name and value, and the notices; a knob also says what modulates it and which controller knob is on it. They also hear the guided setup's steps, a fold opened or closed, and the rows of Preferences and the menus by their labels.

Some DAWs keep Ctrl+Z for themselves.
In REAPER a plug-in window gets the keys only with "Send all keyboard input to plug-in" on: right-click the plug-in window's title bar.

## Preferences

Prefs or a click on the CPU reading opens Preferences, two columns on a plate 10 round, the version (as `Version 0.34.0`, the About box's words) at the foot's right; three, the CPU lines and the version in the head, where two do not fit the window's height.
- Its choices are switches 28 high, the chosen one's dot filled; its buttons are 28 high too.
- Sound: Save sound….
- Audio and MIDI: Audio and MIDI settings…, in the app only: the sound card, its buffer size and the MIDI inputs.
  - On its first start the app takes Windows Audio's low-latency mode at 128 samples where the sound card allows it, else its exclusive mode, else the shared mode, where the buffer size has no effect. What you choose is kept.
- MIDI controller: Set up…, with the controller found under it, as `None`, `<name> (detected)` or `MiniLab 3 (driver)`.
- Keyboard size: Off, 25, 37, 49, 61, 88.
- MIDI clock in, in the app only: Off, Tempo (follows a clock's tempo and keeps it when the clock stops), Tempo + Start/Stop. A line under it shows the tempo followed.
- Reset: Reset sound…, which loads the default sound and clears layer B after asking.
- Multicore: Auto or Off (voices on several CPU cores, or everything on the audio thread).
- Quality: Standard or High, for this computer, playing and bouncing alike. High runs the voices at twice the rate and the Drive effect at 4x, for cleaner highs at more CPU; the DAW is told the new latency.
- Velocity curve: Soft, Normal, Hard.
- Theme: Ice, Fresh.
- Knob value arcs: On, Off.
- Window size: 75, 100, 125, 150, 200, the one in use lit; under it the sizes too large for this screen, as `Too large here: 150, 200. The window is fitted.`
- MCP server: Off, On, in the app only.
- At its foot, the CPU's load and peak and the cores and threads in use, and the version at the right.

## Looks

Ice, light, and Fresh, dark, both by an outside designer (0.13.0). Ice is the default where no look was ever chosen; a look once chosen is kept. A project or computer that chose Graphite opens in Fresh, one that chose Silver in Ice.
- Both are cool greys: plates and wells with no bevels, a fine grain on the lanes and the Pinned row, buttons 6 round, the top bar on a dark band.
- Labels and text are in Inter, values and numbers in JetBrains Mono; the title is the designer's own picture, the same in both looks.
- Colour is kept for meaning: each lane's colour (sources pink, filters orange, effects green, the Amp white, Mods yellow and the step sequencer lime, the Arp and the Chord light blue, the envelope lanes purple; an LFO's or envelope's name over the modulator's knobs in its colour, darker on Ice's pale card), the modulation rings and chips, the amber of MIDI learn, the red of a clip, and what moves.

## Controllers

Any MIDI keyboard plays CoolSynth; its bend, mod wheel, pressure, sustain and expression reach the sound.
In the app, a program change loads that factory sound, numbered as a DAW's program list numbers them; in a DAW the DAW handles program changes.
In the app, a MIDI input not seen before opens by itself, on a fresh install too; one switched off in Audio and MIDI settings… stays off.

The controller setup card opens from Prefs › MIDI controller › Set up… or a knob's `MIDI controller setup…`, on a plate as Preferences', its On and Off switches as Preferences' choices.
- Status: what is set up, as `None`, `<name> (detected)`, `Custom mapping: 12 controls` or, for the MiniLab 3 on its driver, `MiniLab 3 on its driver: knobs, faders and browse knob mapped; MIDI learn hears it too.`
- Controller presets: a list of ready setups with Load: Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3, Arturia MiniLab 3, NI Komplete Kontrol M32 and A series, Novation Circuit and Circuit Tracks. A known controller sets itself up when it is plugged in (of the two Circuits, the Circuit Tracks) while no setup of your own is saved, and the hint line says so once.
- The Circuit's knobs send only once CC out is switched on in its Setup view.
- Guided setup: Start… runs it: 17 steps, each with Back, Skip, Cancel and Done: knobs 1 to 8, the browse knob and its press, a Page button, the faders Layer A, Layer B, FX Mix and Volume, Shift and Back. Skip what your keyboard lacks.
- MiniLab 3 driver: On lets CoolSynth drive the MiniLab's screen and knobs; Off makes it a keyboard like any other.
- Reset: Remove all mappings…, then Remove or Cancel.
- The setup is the computer's, shared by the app and the plugin in every project.

What a set-up controller does.
- With the Editor shown its knobs 1 to 8 hold the card in hand, eight settings at a time, the main four first. The card in hand is the only card framed in ink, and its knobs carry round badges 1 to 8 at their top right.
- The card in hand is the one last pressed or chosen in the chain.
- A learned Page button, or Shift with the browse knob, steps through a card's pages of eight; without either, its first page.
- The browse knob steps from card to card with the Editor shown and through the sound list with it hidden.
- On each layer the browse knob also stops on Voices, after Filter Env: Mode, Voices, Glide, Bend, Accent, Threshold, Slide, then the arp and chord. The MiniLab's screen reads `A · Voices`; the panel outlines no card, as these are the Layer lane's Voices card (with one layer, the low row's knobs).
- With the Editor hidden the knobs hold the Pinned row's eight knobs: a pin moves its setting, a macro its settings, a free knob nothing.
- Faders 1 to 4: Layer A, Layer B, FX Mix and Volume, badged F1 to F4; fader 4 reaches +12 dB at the top.
- Pads do nothing.
- A learned setting shows its own small tag, as `CC74`, at the knob's top left; a pinned setting's too, its pin number being on the cap.
- The frame and the badges follow the Editor and the card in hand, and go with no controller set up or plugged in.

In FL Studio a controller needs a numbered MIDI port, the same in FL's MIDI settings and in the plugin wrapper's Settings tab.

A single setting is learned from its knob's menu: `MIDI learn`, then move a control a little right, then left. Escape cancels. While it listens, the knob has a Learn tag.

The setup card lists every learned control (0.35.0), a row each: the controller, what it moves, its range, Learn and ×.
- The range's two fields set where the control's bottom and top land on the setting, a bar between them; drag a field, Ctrl finer, double-click for the whole range. Low above high turns the control round.
- Learn listens again for that row and keeps its range; × removes it, one undo step.
- Remove all asks first and removes the learned controls only; the guided setup's stay.
- With none learned it says how to learn one; many rows scroll.
- The ranges are kept with the mappings, on this computer.

A controller's knob that moves nothing says so on the hint line for 2 s, as `Knob 3: nothing on Phaser, it has 2 settings`; turned on an idle setting, the hint line gives its value and what wakes it.

## The MiniLab 3

CoolSynth drives the MiniLab's screen and knobs in the app and in a DAW; the window opened last has it. In a DAW this needs Windows 11 24H2 or later.
- The installer adds a MiniLab script to Ableton Live, Bitwig Studio and FL Studio, so its pads play no notes there.
- MIDI learn and the guided setup hear it with its driver on.
- Its knobs and faders work as any set-up controller's, its main knob browses and its press loads, Shift with the main knob turns the pages, Shift with a knob turns it in fine steps.
- Its screen names the card on its first line, as `A - Ladder`, with `1/2` when the card has two pages; for a moment after a knob turns, its second line shows the setting and value, as `Cutoff 1.20 kHz`, and else the slot, as `P2 Ladder`.
- A knob with nothing on it shows `Knob 3` and `Nothing here`; an idle setting shows its value and why, short.
- In the sound list its screen shows where you are and the sound under the main knob, with ` *` after the one playing.
- Its pads do nothing and stay dark.
- Its Tap button (CC 109 in its DAW program) taps the app's tempo, as TAP on the top bar does; in a plugin the host's tempo is the one.
- The protocol: `docs/minilab3-screen.md`.

## In a DAW

The DAW's own mapping comes first (`docs/design/CONTROLLERS.md`): MIDI Map in Live, Link to controller in FL Studio, Quick Controls in Cubase, learn in Bitwig or REAPER.
- The DAW's preset field names the factory sound loaded, or `My sounds: <name>` for a saved sound; that last entry of the list loads nothing when picked there. Choosing a sound there is one undo step, as every load.
- The first parameters are the eight knobs, each named after what it moves, as `1 Warmth` or `1 Cutoff`, then layer A's Glide, Brightness, Space and the master volume.
- Every other setting is listed with its place first, in the panel's words: `A Filter 2 Cutoff`, `A Amp Env Attack`, `A Voice LFO 1 Rate`, `A Layer Env Times`, `Master Effect 1 Size`; an unused one as `A Filter 3 (unused 7)`. Where the DAW has less room than the whole name, the setting alone; a switch keeps its owner, as `Arp On` or `Filter 2 On`.
- The Matrix routes' Source and Target choices use the same words, as `Voice LFO 1`, `Layer LFO 1`, `Filter 2 Cutoff` or `Source 1 Level`.
- A slot is named by its place, Source, Filter or Effect and its number, so its settings keep their place when its type changes; the setting's own name follows the type. The parameters' IDs and order are those of 0.9.5, less the settings removed since: 0.29.0's arp settings, and in 0.34.0 Layer A Volume and Layer B Volume (the layer faders move each layer's Layer Volume). Automation of a removed setting is lost.
- 0.34.0 renamed: Amp Env, Filter Env (Amp EG and EG), Env Amount (EG Int), Filter Env Target, Layer Env, Layer Volume, Layer Pan, Layer Transpose (Amp Level, Amp Pan, Amp Pitch), FX Mix (FX Send), Arp Rotate (Arp Offset), FM2's Ratio Fine (Fine), and the Layer mode's first choice Layer (Stack).
- The CLAP gives the DAW pages of 8: Macros first, then every filled card of both layers with the Amp Env, Filter Env and Voices pages, then the master effects. A card's pages are named after the card, as `A · Ladder`, and numbered, as `Ladder 1`, `Ladder 2`; the open card is suggested to the DAW.
- In a CLAP host, the host's modulators can move every continuous setting without moving the setting itself: the knob and its automation stay, and the sound comes back when the modulation stops. Switches, choices and whole-number settings cannot be modulated.
- A voice's own settings can be modulated per note, as with Bitwig's polyphonic modulators: each source's values, Level, Pan, Fine, mix amount and End, each filter's and shaper's values, the envelopes' Times, the Voice LFOs' Rate and Accent. Every other setting is modulated for the whole sound.
- Random parts (LFOs, arpeggios, chance) start again with the transport, so an exported bounce sounds as you heard it. A bounce waits up to a minute for an instrument still loading.
- A project from a CoolSynth version that cannot read it is not loaded and kept untouched: saving the project writes it back as it came, until you load or edit a sound.

In FL Studio your keys play the channel selected in the Channel Rack, and FL moves that selection itself when a hardware synth sends a program change or when you click a clip in the Playlist. If your keys start playing another instrument:
- right-click CoolSynth's channel button, choose Receive notes from and your keyboard
- or switch off program-change sending on the hardware (on a Circuit Tracks: Setup view, the Program Change Tx pad)
- or switch off Auto select linked modules in FL's General settings and Select from playlist/channel rack in the Playlist menu's Picker panel.

## The MCP server

In the app, Prefs › MCP server › On lets Claude Code read and work the running app on `http://127.0.0.1:47613/mcp`. Only this computer can reach it.
- `read_screen` gives the panel as text with the name of every part; `click` works a part by that name, with a value or a choice; `screenshot` pictures the window or one part, enlarged.
- `read_screen` gives each card's size: folded, folded by the lane, normal or all settings. A dimmed arrow clicked says why it does nothing.
- `drag` drags a modulation tile or a macro's handle or name onto a knob, or a knob's span (`card.A.P1.knob.1.span`, the selected or armed source's) to an amount; from a free knob (`macro.3`) onto a setting it pins it.
- `macro.3.pick` is a free place's ring (its `+`): a click starts pick mode, and `read_screen` says `pick mode:` with every setting it can take (their tracks dashed).
- `macro.1.handle` clicked arms the macro and names what is ringed; `read_screen` says `armed macro:`. While armed, a ringed knob clicked with a value sets the amount (0.5 is none), the choice `remove` removes it, `escape` ends it.
- `read_screen` also says each idle knob's reason and step, a knob waiting for MIDI learn ("learning"), Solo and Muted, the card the controller's knobs follow, which words the hint line shows and the CPU's band; while the pointer rings a pin and its setting, its `hover ring:` line names both.
- `get_sound`, `list_parameters`, `set_values` (values as the screen writes them), `set_slot_type`, `list_presets`, `load_preset`, `list_files`, `set_file`.
- `play` plays notes or a timed sequence, tells the loudest output and the voices, and with `file` writes what it played as a WAV.
- `panel` turns the MiniLab's knobs and main knob and presses its Page button; `read_log` reads the flight log.
- `keys` presses keys on the panel as the computer keyboard does (Tab, F6, Return, Space, the arrows, Delete, Escape...), and says where the focus is after each; `computer_keys` holds the computer keyboard's piano keys in the app.
- `controller` sends a CC, a note, a program change (in the app) or an endless knob's step as a controller would, and says what it reached and moved; `read_screen`'s CONTROLLER line says which card and page the knobs follow, its CONTROLLER MARKS line which badges show where.

Names follow the panel: `macro.3` (the Pinned knob 3, whatever it holds), `macro.3.name`, `macro.3.handle`, `macro.3.menu`, `macro.3.menu.unpin`, `macro.4.menu.clear`, `card.A.P2.knob.1.menu.pin.3`, `view.controls`, `view.play`, `view.editor` and `view.keys` (the navigation row; `pinned`, `macros` and `lid` answer too), `tab.layerB` (`+ Layer B` while there is none; `layer.add` too), `picture.A` and `picture.B` (a row's letter on the strip: picks the layer), `list.init`, `card.A.AMPEG.opened` (a full view) with `.opened.close`, `.opened.dim` and `.opened.head.<name>`, `card.A.AMPEG.picture` (opens its big screen), `card.A.AMPEG.opened.picture` with `.point.attack`, `.point.decay`, `.point.release`, `.bend.attack`, `.bend.decay` and `.bend.release` (a choice `x y`, 0 to 1 of the picture, or a value), `card.A.P1.picture` and `card.A.P1.opened.picture` with `.handle` (a filter's handle), `modrow.picture` (an LFO's picture: a click opens its editor), `lfo` (the LFO editor) with `lfo.picture` and its `.point.3`, `.point.3.delete`, `.bend.2`, `.add` and `.step` (a choice `phase level`), `lfo.grid` (a value 1 to 16), `lfo.shape.Sine` to `lfo.shape.Randomsteps`, `lfo.smooth` and its other knobs, `lfo.close`, `arp.more`, `arp.full`, `arp.edge` (the Arp card's ⌄ or ⌃), `arp.fold`, `arp.open`, `arp.stepCount` (Steps), `arp.grid` (the step grid; read_screen gives every step), `chord.more`, `chord.less`, `chord.keys`, `chord.full`, `sound.name`, `sound.list` (the sound list), `list.browse`, `sound.save` and `sound.revert` (also `play.save` and `play.revert`), `scope.lock`, `chain.A.G1`, `scope`, `fader.layerA`, `fader.volume`, `play.arp`, `list.row.2.menu`, `tab.matrix`, `tab.layerA.menu` (the keys tool's `menu` on `tab.layerA` opens it) and its rows as `tab.layerA.menu.Delete layer`, `tab.balance`, `glide` (the top card's sliders), `arp.layers.a`, `arp.layers.b` and `arp.layers.ab` (the Plays switch's stops), `chord.learn`, `card.A.P2.knob.1`, `card.A.P2.knob.1.menu`, `card.A.P2.knob.1.ring.1`, `card.A.P2.menu`, `card.A.P2.keep`, `card.A.P2.clear`, `card.A.G1.lamp`, `add.A.sources`, `card.A.AMPEG`, `card.A.G2.grow` (the › strip; `.arrow` and `.more` too), `card.A.G2.fold` (`.shrink` and `.open` too: Open on a folded card), `card.A.G2.dot` (a folded card's dot), `macro.4.unpin` (the place's ×, `macro.4.x` too), `mods.eye` (`modrow.fold` too), `rack.A.sources` and `rack.M.effects` (the lanes' name strips), `card.A.G2.combine` (with `.power`, `.mode`, `.amount`), `chain.A.G2.join` (the link: a click goes to its block), `source.env3`, `source.glfo1` (Layer LFO 1's tile), `modrow.matrix` (the settings card's Matrix button), `modrow.amount` (its amount bar) and `modrow.amount.name` (the target's name, a menu with several; its rows `modrow.amount.menu.<target>`), `source.add`, `box.reset`, `matrix.row.3.amount`, `matrix.row.7.target` (the fixed Env 2 line's target, with a choice), `matrix.cell.Warmth.A.P2.Ladder.Cutoff` (a knob, or an empty socket: a click says how to add, the choice `double-click` adds), `hint.undo`, `matrix.box.bypass`, `controller.*`, `browser.*`, `saveSound.*`, `prefs.*`, and `escape` for the Escape key.
- 0.34.0's names: `layer.output`, `layer.range`, `layer.voices` and `layer.layers` (the Layer lane's cards, each with `.knob.N`, `.grow` and `.picture`), `lane.layer`; the one-layer low row's `row.brightness` to `row.slide`, `row.unison` and `row.more` (the layer's big screen, `layer.more.opened.*`); `sound.init`; the logo's `about.box` with `about.version` and `about.close`; `prefs.version`. The old `tab.balance`, `tab.detune`, `tab.spread`, `glide` and `closed.voices.*` lead to the Layer lane's knobs.
- 0.35.0's names: `arp.pattern.list` with `arp.patterns.<order>`, `arp.note.N` (a step's note block), `arp.notes.menu.clear`; a card's `.opened.picture` on the Sample's big screen with its flags and handle, `.overview`, `.selection`, `.setstartend`, `.setloop`, `.zoom`, `.snap` and `.fit`; the EQ's big screen's `.point.N`, `.width.N.left` and `.right`, `.wheel.N`, `.band.N`; `modrow.step.open` and `step.picture`; `controller.learned.N` with `.low`, `.high`, `.learn` and `.remove`, `controller.learned.removeAll`; `hint.popups` (the `?`) and `hint.popup`; `drag.insert`, and the `drag` tool takes `card.A.G1.before` or `.after` to move a card.
- The faders still answer to their names before 0.10.0: `volumeFx` and `volume`.
- Since 0.10.2 `read_screen` gives levels as numbers: a chip's bar (state, level, peak), `scope` (stage, who, note, frequency, synced or free), each fader's meter (level, peak, over or clip), and a Compressor card's input peak and reduction (the arp's pattern screen, with its notes held and step playing, left the panel in 0.29.0); a click on `scope` chooses the output for it.
Out of its reach: Audio and MIDI settings…, Reset sound…, the server's own switch, and the MiniLab 3 driver's switch, which it reads only.
