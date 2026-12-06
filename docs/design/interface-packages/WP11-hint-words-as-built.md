# WP11, the hint line's words as built

Every line the new panel can put on its hint line, and every notice it shows a player, read from the code at commit `f7cb4a0` (package 11's words added at the end, from 0f69c70) (the uncommitted change in `Rack.cpp` then adds timing lines only; the `Rack.cpp` line numbers here are the commit's).
Read only, nothing run: each line is written out as a player reads it, with a real example where the code makes one.

The separator is the constant `dot`, a middle dot with a space each side (` · `): `KeysRow.cpp:16`, `PlayStrip.cpp:23`, `Editor.cpp:16`, `SoundList.cpp:19`, `Rack.cpp:31`, `Matrix.cpp:28`, `Knob.cpp:147`, and `ModRoutings.cpp:28` for a routing's target.
The arrow in a routing's name is ` → ` (`Matrix.cpp:29`, `Editor.cpp:17`).

How a line is chosen: a notice, while one stands, else the words of what the mouse is over, else the line for nothing (`KeysRow.cpp:172-177`).
- What the mouse is over: the first of it and its parents with words; a knob gives its own `hint()` (`Board.cpp:268-284`).
- A notice is lettered in the lettering's own colour, the rest in the dim one: GAP (WP04 question) at `KeysRow.cpp:127`.

Paths below are under `src/` unless they say otherwise.

Left out, and why.
- `plugin/AuditionEditor.cpp` and `.h`: the old throwaway panel, still built but never made; `createEditor` makes the new one (`plugin/SynthAudioProcessor.cpp:1464-1467`). Its one tooltip (`AuditionEditor.cpp:91`) is left out.
- The Prefs card and the controller card in `plugin/PanelEditor.cpp`: dialog cards in the old panel's colours that cover the whole board, hint line included; their words are on the cards, not on the hint line.
- Everything given to `map.add`, every `says()`, and the `said` replies of a choice or a value set by name: these are for the MCP server only.
- Log lines (`trace`), test names, the MCP tool descriptions.

## The hint line and the keys

- `Point at a control to see what it does.`
  - Pointing at anything without words: the panel's ground, the hint line's own words, and the places listed under "Seen while reading".
  - `plugin/panel/KeysRow.cpp:176`

- `Hide the keys · click`, or with the keys folded `Show the keys · click`
  - Pointing at the fold at the hint line's right end.
  - `plugin/panel/KeysRow.cpp:94`, `:135` and `:154` after each click. GAP (WP04 question) at `:98`, about its look only.

- `The keys · click to play`
  - Pointing at the keys.
  - `plugin/panel/KeysRow.cpp:201`

## The Play strip

- `The sound before this one · click`
  - Pointing at ‹ beside the sound's name.
  - `plugin/panel/PlayStrip.cpp:98`, GAP (WP04 question) at `:97` for all the words in this group.

- `The sound after this one · click`
  - Pointing at ›.
  - `plugin/panel/PlayStrip.cpp:99`

- `Preferences · click`
  - Pointing at Prefs.
  - `plugin/panel/PlayStrip.cpp:100`

- `The sound playing`
  - Pointing at the sound's name, with its small arrow.
  - `plugin/panel/PlayStrip.cpp:101`

- `Its room, its kind and its layers`
  - Pointing at the words after ›, as `MAIN STAGE · LEAD · 2 LAYERS`.
  - `plugin/panel/PlayStrip.cpp:102`

- `The tempo`
  - Pointing at the BPM display.
  - `plugin/panel/PlayStrip.cpp:103`

- `How busy the processor was in the last second`
  - Pointing at `CPU 12%`.
  - `plugin/panel/PlayStrip.cpp:104`

- The pattern for the eight macros and the four Always knobs: `<name>: <value> · drag up or down, Shift for fine · double-click: back to its start · right-click: learn`
  - `Tone: 50 % · drag up or down, Shift for fine · double-click: back to its start · right-click: learn`
  - `Volume: 0.0 dB · drag up or down, Shift for fine · double-click: back to its start · right-click: learn`
  - Since D400 every knob says `<name>: <value> · drag · Shift: fine · double-click: reset · right-click: menu` (`ui/controls/Knob.cpp`, `Knob::hint`); see "Package 11's words" at the end.
  - Pointing at a knob; its value follows the knob while the mouse rests there.
  - A macro's name is the sound's own, else Tone, Character, Time, Movement on 1 to 4, else `Macro 5` to `Macro 8` (`plugin/panel/PlayStrip.cpp:222`, `interface/InterfaceModel.cpp:23` and `:677`); the Always knobs are Glide, Brightness, Space, Volume (`PlayStrip.cpp:138`).
  - `ui/controls/Knob.cpp:152-153`, GAP (WP04 question) at `:146`: "the old panel's style (D204) until the user picks".

- `Free · no setting yet`
  - Pointing at a macro the sound neither names nor routes (the faint knob).
  - `ui/controls/Knob.cpp:151`; its name `Free` from `plugin/panel/PlayStrip.cpp:222`.

## The sound list (lid closed)

- `Search every sound by name · Ctrl+F`
  - Pointing at the search field (its empty text reads `Search every sound`).
  - `plugin/panel/SoundList.cpp:151`

- `The sounds by room · click`
  - Pointing at By room.
  - `plugin/panel/SoundList.cpp:181`, GAP (WP04 question) at `:180`.

- `The sounds by kind · click`
  - Pointing at By kind.
  - `plugin/panel/SoundList.cpp:182`

- The pattern for a row: `<the row's words> · click`
  - `Show by kind · click`
  - `‹ Back to categories · click`
  - Also `Empty layer A · click`, `↺ Back to your edit: <name> · click`, a room's name, a sound's name; with the MiniLab on its Layers page `Copy A to B · click`, `Solo A: on · click` and the rest (`interface/InterfaceModel.cpp:633-635`); with a slot's type list open `‹ Back · click`, `Empty · click`, a type's name.
  - The small boxes at a row's right (A+B, a room after a search) are not in its line.
  - `plugin/panel/SoundList.cpp:249`, GAP (WP04 question) at `:248`; the rows' words from `interface/InterfaceModel.cpp:1796-1836`.

## The lid and its tabs

- `Open the lid: the sound's layers and the Matrix · click`
  - Pointing at the lid's button with the lid closed.
  - `plugin/panel/PlayStrip.cpp:188-189`, GAP (WP05 question) at `:187`.

- `Close the lid: the sound list again · click`
  - The same button with the lid open.
  - `plugin/panel/PlayStrip.cpp:188-189`

- `Layer A · click`, `Layer B · click`
  - Pointing at a layer's tab.
  - `plugin/panel/Editor.cpp:37`, GAP (WP05 question) at `:36`.

- `Matrix: every routing of the sound · click`
  - Pointing at the Matrix tab.
  - `plugin/panel/Editor.cpp:37`

- The other layer's box: `<layer>: <its blocks> · click to edit`
  - `Layer B: VA → Ladder → Amp · click to edit`
  - `Layer B: empty · click to edit`
  - Pointing at the dashed box right of the tabs, on a layer's tab.
  - `plugin/panel/Editor.cpp:159`, GAP (WP05 question) at `:158`; the blocks from `:142`, GAP (WP05 question) at `:131` for "empty".

## A card and its knobs

The place in front of a card's lines is the card's `where()`: `<A or B> · <code> <type>`, `Master · <code> <type>` for a master effect, `A · Amp` and `A · Notes` for the two fixed cards.
- `plugin/panel/Rack.cpp:138-147`, GAP (WP06 question) at `:140`: the Notes card's place, which the two-faces mock-up calls "Play".

- `Make the row's cards compact · click`, or with the row compact `Open the row's cards · click`
  - Pointing at the upright Sources or Filters label at a row's left.
  - `plugin/panel/Rack.cpp:1322`, GAP (WP06 question) at `:1313`.

- A card's own line: its place alone
  - `A · G1 VA`
  - `A · P2 Ladder`
  - Pointing at a card's plate, its little screen, its lamp, a compact card's ground; on the Amp card also its head (`ENV 1` has no click of its own).
  - `plugin/panel/Rack.cpp:754`

- `+ Add a source · click: the list of types`, and in the Filters row `+ Add a filter or shaper · click: the list of types`
  - Pointing at an empty slot.
  - `plugin/panel/Rack.cpp:754`, the words from `:764`.

- `Make the card compact · click`, or `Open the card · click`
  - Pointing at the small arrow at a card's top left.
  - `plugin/panel/Rack.cpp:748`, GAP (WP06 question) at `:747` for the words of a card's parts.

- The pattern for the type's name: `<type>: the list of types · click`
  - `Ladder: the list of types · click`
  - `VA: the list of types · click`
  - Pointing at the type's name in a card's head, or the name on a compact card.
  - `plugin/panel/Rack.cpp:749`

- The pattern for "N more": `<n> more settings · click`
  - `7 more settings · click`
  - Pointing at `7 MORE` in a card's head.
  - `plugin/panel/Rack.cpp:750`

- `This layer plays the sound's arp and chord · click`, or with it on `This layer plays its own arp and chord · click`
  - Pointing at `OWN ARP: OFF` or `OWN ARP: ON` in the Notes card's head.
  - `plugin/panel/Rack.cpp:752-753`, GAP (WP07 question) at `:751`.

- The pattern for a card's knob, a compact card's bar and an unfolded card's knob: `<place> · <setting>: <value>`, and when something moves it ` · moved by <source> <amount>, ...`
  - `A · P2 Ladder · Cutoff: 12.0 kHz · moved by Warmth -35%, Env 2` (the code's own example; a connection the engine always makes is named without an amount)
  - `A · Notes · Glide: 0.0 ms`
  - Pointing at the knob or the bar; the whole name of the setting, also where the card letters a short one.
  - `plugin/panel/Rack.cpp:2376-2387`; the amount from `:123-126`; a knob takes it at `:2350`, a bar at `:249`.

- The pattern for a knob's or a bar's name: `<setting> · click: what moves it`
  - `Cutoff · click: what moves it`
  - `Resonance · click: what moves it`
  - Pointing at the name under a knob or on a bar; a click opens the knob's box.
  - `plugin/panel/Rack.cpp:743-744` and `:1586`, GAP (WP06 question) at `:743`.
  - Under a knob these words are replaced by the knob's own line once the values are read (`Rack.cpp:1067`, and `:1637` for the unfolded card, which reads its values as it opens); a bar's name and the name of a setting chosen from a list keep them.

- The pattern for a setting chosen from a list (a Sample's or Grain's sample, a Sample's style): `<place> · <setting>: <choice> · click: the list`
  - `A · G1 Sample · Sample: Glass · click: the list`
  - Pointing at the choice's name in the knob's place.
  - `plugin/panel/Rack.cpp:634`

- The unfolded card's head: `Make the card compact · click` on its arrow, `Fold the card again · click` on `LESS`, and the type's name as above
  - `plugin/panel/Rack.cpp:1482-1483` and `:1603`, GAP (WP06 question) at `:1481`.

- The knob's box
  - `Close the box · click` on ×; `The Matrix, on this routing · click` on `SHOW IN THE MATRIX ›`; `Back to its start · click` on `RESET`.
  - `Remove this routing · click` on a routing's × in the box.
  - `plugin/panel/Rack.cpp:1879-1881`, GAP (WP06 question) at `:1878`; the × at `:1997`.

## The effects row

- `Fold the effects to one line · click`, or folded `Show the effects · click`
  - Pointing at the upright `LAYER A EFFECTS` label, or at the folded line `EFFECTS: DELAY, REVERB`.
  - `plugin/panel/Rack.cpp:1317`, GAP (WP06 question) at `:1313`.

- An effect's card: its place alone, as any card's
  - `A · I1 Delay`
  - `Master · F1 Reverb`
  - `plugin/panel/Rack.cpp:852`

- `Master · F2 Reverb · click: open it`
  - Pointing at a very narrow card.
  - `plugin/panel/Rack.cpp:852`, GAP (effects row question) at `:851`.

- `Make the card narrower · click`
  - Pointing at the arrow of a whole or narrow effect card.
  - `plugin/panel/Rack.cpp:848` and `:860`, GAP (effects row question) at `:859`.

- `Pin: keep this card at its size · click`, or pinned `Pinned: it keeps its size · click`
  - Pointing at the pin.
  - `plugin/panel/Rack.cpp:850` ("the page's own words for the pin").

- `+  · click: the list of types`
  - Pointing at an empty effect slot (the narrow tile with `+`): the words for it are empty, so `+` is followed by two spaces.
  - `plugin/panel/Rack.cpp:754`, from `:764`.

- A very narrow card's small knobs, and an effect card's knobs: the card knob's pattern, the value as the slot's type writes it
  - `Master · F2 Reverb · Size: <value>`
  - `A · I1 Delay · Feedback: <value> · moved by LFO 1 20%`
  - `plugin/panel/Rack.cpp:738` (the small knobs bound as the card's), `:2350`.

## The Matrix

- `The routings as a list · click`, `The routings as a grid · click`
  - Pointing at List or Grid.
  - `plugin/panel/Matrix.cpp:610-611`, GAP (WP05 question) at `:609`.

- The pattern for a row of the list: `<source> → <target>: <amount> · click to select`
  - `Warmth → A · P2 Ladder · Cutoff: -35 % · click to select`
  - `Env 1 → A · Amp · Pitch: 0.6 % · click to select`
  - Pointing at a row outside its parts.
  - `plugin/panel/Matrix.cpp:837-838`, GAP (WP05 question) at `:836` for a row and its parts.

- A connection the engine always makes: `<source> → <target>: always made by the engine · click to select`
  - `Env 2 → A · P1 Ladder · Cutoff: always made by the engine · click to select`
  - Pointing at such a row with its fold open.
  - `plugin/panel/Matrix.cpp:837-838`

- The pattern for a row's source: `Source: <source> · click to choose`
  - `Source: Warmth · click to choose`
  - `plugin/panel/Matrix.cpp:857`

- The pattern for a row's amount: `<source> → <target>: <amount> · drag left or right, Shift for fine · double-click: none · the wheel: a step`
  - `Warmth → A · P2 Ladder · Cutoff: -35 % · drag left or right, Shift for fine · double-click: none · the wheel: a step`
  - `LFO 1 → A · G1 VA · Pulse Width: 12 % · drag left or right, Shift for fine · double-click: none · the wheel: a step`
  - `plugin/panel/Matrix.cpp:415-416`, GAP (WP05 question) at `:414`.

- `Remove this routing · click`
  - Pointing at a row's ×; the same words as in the knob's box.
  - `plugin/panel/Matrix.cpp:858`

- The pattern for Scaled by: `Scaled by: <source or nothing> · click to choose`
  - `Scaled by: nothing · click to choose`
  - `Scaled by: Mod Wheel · click to choose`
  - `plugin/panel/Matrix.cpp:859`

- The pattern for Curve: `Curve: <curve> · click to choose`
  - `Curve: Linear · click to choose`
  - `Curve: S-Curve · click to choose`
  - `plugin/panel/Matrix.cpp:860`

- The fold of a layer's fixed rows: `<n> connections the engine always makes · click to show them`, or open `· click to fold them`
  - `3 connections the engine always makes · click to show them`
  - Pointing at the dashed line under a layer's rows (its own lettering reads `3 always made by the engine`).
  - `plugin/panel/Matrix.cpp:888`, GAP (WP05 question) at `:886`.

- The pattern for a lens in the grid: `<source> → <target>: <amount> · drag up or down, Shift for fine · click to select`
  - `Warmth → A · P2 Ladder · Cutoff: -35 % · drag up or down, Shift for fine · click to select`
  - `plugin/panel/Matrix.cpp:941-942`, GAP (WP05 question) at `:940`.

- A ring in the grid: `<source> → <target>: always made by the engine · click to select`
  - `Env 2 → A · P1 Ladder · Cutoff: always made by the engine · click to select`
  - `plugin/panel/Matrix.cpp:941-942`

A source is named as the sound names its macro, else as the engine's list has it: `Velocity`, `Env 1`, `LFO 1`, `GLFO 1`, `Global Env`, `Mod Wheel`, `Macro 5` (`parameters/v3/PartParameters.cpp:405-408`, `interface/ModRoutings.cpp:185-194`).
A target is `<layer or Master> · <code> <type> · <setting>`, or `A · Amp · Level`, `A · LFO 1 · Rate`, `A · Env 1 · Times` (`interface/ModRoutings.cpp:55-136`).

## Notices

Each stands in place of the hover words for the time given, then goes.

- `<sound> is an A+B sound: it replaced both layers.`
  - After a click on a sound of both layers; the sound's own name in front. 6 seconds.
  - `interface/InterfaceModel.cpp:350`, shown at `plugin/panel/Board.cpp:191`.

- `This project was saved by an older CoolSynth: its sound cannot be opened.`, or `by a newer CoolSynth`
  - After a host or the app hands CoolSynth a state of another version; once. 9 seconds.
  - `plugin/SynthAudioProcessor.cpp:1570-1571`, GAP (WP07 question) at `:1566`; shown at `plugin/panel/Board.cpp:194-195`.

- `<controller> is set up for CoolSynth. To change it: Prefs > Controller setup.`
  - `Akai MPK mini mk3 is set up for CoolSynth. To change it: Prefs > Controller setup.`
  - When a controller with a ready setup is found; once in the program, not while a learn listens. 9 seconds.
  - `midi/ControllerSetup.cpp:227`; the names from `midi/ControllerMap.cpp:378-393`; shown at `plugin/PanelEditor.cpp:1156-1160`.

- The MiniLab's three, by the same path and for the same 9 seconds
  - `The MiniLab 3 is in use by another program: it plays as a plain keyboard here.` (`interface/MiniLab3Driver.cpp:135-136`)
  - `In Live, set this track's MIDI input to channel 1, so the MiniLab's pads don't play notes.` (`interface/MiniLab3Driver.cpp:198`, in Live only)
  - `MiniLab 3 connected to CoolSynth.` (`interface/MiniLab3Driver.cpp:201`, in a host other than Live)

The learn notices below are from f7cb4a0 and gone since D403 and D448; the words now are under "Package 11's words" at the end.

- The pattern for a learn starting: `Learning <what>: turn a knob a little right, then left · Esc cancels`
  - `Learning Knob 7 (Brightness): turn a knob a little right, then left · Esc cancels`
  - `Learning Tone: turn a knob a little right, then left · Esc cancels`
  - After Learn in a knob's right-click menu; it stays until something is heard, Esc, or another window takes the learn.
  - `<what>` is the controller place's name (`Knob 1` to `Knob 4`, `Knob 6 (Glide)`, `Knob 7 (Brightness)`, `Knob 8 (Space)`, `Fader 4 (master)` for Volume) or the setting's name (`midi/ControllerMap.cpp:16-41`).
  - `plugin/PanelEditor.cpp:1342-1343`; its other half `press a pad or button on your keyboard` is there too, for a button's place.

- The pattern while it listens: `Heard <control>. Now the other way, then let go. · Esc cancels`, and `Heard <control>. Turn it a little more, right then left. · Esc cancels`
  - `Heard CC 74, channel 1. Now the other way, then let go. · Esc cancels`
  - `midi/ControllerSetup.cpp:355` and `:390`, with ` · Esc cancels` added at `plugin/PanelEditor.cpp:1374`; a control's words from `midi/ControllerMap.cpp:85-89`.
  - A third, `That was a knob or fader: press a button or pad. · Esc cancels`, is at `midi/ControllerSetup.cpp:378`.

- The pattern for a learn done: `<what> is now <control>, <kind>.`
  - `Knob 7 (Brightness) is now CC 74, channel 1, knob or fader.`
  - `Tone is now CC 21, channel 1, endless knob.`
  - 6 seconds. `plugin/PanelEditor.cpp:1368-1369`; the kind from `midi/ControllerMap.cpp:319-330`.

- `That was a button, but <what> needs a knob. Right-click it to try again.`
  - `That was a button, but Knob 7 (Brightness) needs a knob. Right-click it to try again.`
  - 6 seconds. `plugin/PanelEditor.cpp:1360`

- `Forgotten.`
  - After Forget in a knob's right-click menu. 2.5 seconds.
  - `plugin/PanelEditor.cpp:1294` and `:1329`

- When a double-click on an empty square of the Matrix's grid cannot make a routing, 5 seconds each (`plugin/panel/Board.cpp:35`), GAP (WP05 question) at `plugin/panel/Matrix.cpp:1205`
  - `No routing can be made here: A · Amp · Pitch is not one setting` (`Matrix.cpp:1208`)
  - `Layer A has no free row of its 24 left` (`Matrix.cpp:1214-1215`)
  - `Layer A has no free effect route left` (`Matrix.cpp:1214-1215`)
  - `No routing can be made from Warmth to A · P2 Ladder · Cutoff` (`Matrix.cpp:1220`)

## Seen while reading

Places with no words, beside ones that have them.
- The Play strip's live picture (the glass and its meter), the logo, the words `MACROS` and `ALWAYS`: the line for nothing, while the name and the room above have words.
- In the knob's box: a routing's amount bar has none while the × beside it has; nor do the box's head, its value, the sources' names, the `built in` rows.
- The unfolded card's plate and little screen: none, while the card under it says its place.
- The upright `MASTER EFFECTS` label in the effects row: none, while the row's own label has words.
- In the Matrix: the column heads, the group heads, the grid's source and target names, and an empty square of the grid, where a double-click makes a routing (`Matrix.cpp:1227-1241`).

Two wordings for one act.
- A drag: `drag up or down, Shift for fine` (a knob, a lens) and `drag left or right, Shift for fine` (a Matrix amount); a card's knob and bar say nothing of a drag.
- Back to the start: `double-click: back to its start` on a Play strip knob, `Back to its start · click` on the box's Reset, `double-click: none` on a Matrix amount.
- The click's end: `click`, `click to select`, `click to choose`, `click to edit`, `click to play`, `click: the list`, `click: the list of types`, `click: what moves it`, `click: open it`.
- The same arrow: `Make the card compact` on a card and on an unfolded card, effect cards included, and `Make the card narrower` on an effect card in the row.
- Folding: `Fold the card again` (Less), `Fold the effects to one line`, and the fold of fixed rows; `compact` for cards and rows.
- An amount: `-35%` on a card's line (`Rack.cpp:123-126`), `-35 %` in the Matrix (`parameters/v3/PartParameters.cpp:491-502`).
- The fixed routings: `connections the engine always makes` on the fold's line, `always made by the engine` on a row, a ring and the fold's own lettering.
- The Matrix: `the sound's layers and the Matrix` on the lid's button, `every routing of the sound` on its tab, `The Matrix, on this routing` in the box (lettered `SHOW IN THE MATRIX ›`).
- Only the search field names a key (`Ctrl+F`); Enter, the wheel, a right click on the list (back one level) and a double-click on a knob's number (typing a value) are said nowhere.

The hint line's room.
- 1128 design pixels at 12 px (`KeysRow.cpp:138`, `Parts.h:37`); a longer line is cut at its end without an ellipsis (`ui/kit/Text.h:52-60`, called with no ellipsis).
- No line as built is near it by its count of letters; a card knob's `moved by` list grows with each routing and has no limit in the code. I did not measure any line's width.

Words that may stay behind what they name, read from the code only.
- A Matrix row's and a lens's line carry the amount from when the list was last made anew; a drag on the amount changes only the amount bar's own line (`Matrix.cpp:761-767` against `:837` and `:941`).
- A card's arrow: its words are chosen in `Card::show` from the compact state before `layOut` sets it (`Rack.cpp:748` and `:781`), and `show` returns early while the card's view is unchanged (`:728`); a card made compact may keep `Make the card compact · click`.
- A knob's name says `click: what moves it` until the values are first read, then the knob's own line, which says nothing of the click that opens the box.

As a musician might not say it (the words only).
- `no setting yet` for the free macro; `How busy the processor was in the last second`; `Its room, its kind and its layers`; `double-click: none`; `the wheel: a step`; `+  · click: the list of types` with nothing after the `+`.
- At f7cb4a0 a learn named the MiniLab's places, as `Knob 7 (Brightness)`; since D403 and D448 a knob's learn names the setting (`MIDI learn Cutoff`), and the places are learned in the setup card only.
- A routing's place is written as the code has it, `A · P2 Ladder · Cutoff`, and a learn's control as `CC 74, channel 1`.

Words that never reach a player.
- A refused saved sound: `Saved by an older CoolSynth: it cannot be opened.` and `Saved by a newer CoolSynth: it cannot be opened.` (`presets/PatchState.cpp:26-28`, GAP (WP07 question) at `:22`). Loading returns false (`plugin/SynthAudioProcessor.cpp:1235-1237`) and the list's click does not look at it (`interface/InterfaceModel.cpp:343`): the click does nothing, with no notice.
- `press a pad or button on your keyboard` and `That was a knob or fader: press a button or pad.`: the panel's menus learn only knobs and the Volume fader, never a button's place.
- No notice for a missing file was found: no code that says a sample, a saved sound or a project's file is missing.

Words near these, not on the hint line.
- In the knob's box with nothing routed: `Nothing moves this yet. Drag an envelope, an LFO or a macro's name onto it.` or `This one is set by hand only.` (`Rack.cpp:2081-2082`, GAP (WP06 question) at `:2079`); the drag it asks for comes with the source strip in WP08 (`:2080`).
- A knob's right-click menus at f7cb4a0: `Learn for knob 7 (Brightness)`, `Learn for <setting> (on every page)`, `Forget <place>'s control`, `Controller setup…`. Replaced by one knob menu in WP11 bundle 1 (below).
- The Save sound windows: `A name for this sound in My Sounds:`, `My Sounds already has "<name>". Replace it?`, `"<name>" could not be saved in <folder>.` (`plugin/PanelEditor.cpp:1667-1693`).

## Package 11's words (WP11 bundles 1 to 5, read from the code at 0f69c70)

Written by package 11's builder in the patterns above. Counted in characters, not measured in pixels: the hint line's room is 1128 design pixels at 12 px, about 170 characters, and the longest line here is about 110.

Every knob's hint line (`ui/controls/Knob.cpp`, `Knob::hint`).
- `<name>: <value> · drag · Shift: fine · double-click: reset · right-click: menu`; over the number `double-click: type a value` in place of `reset`.
- Locked: ` · locked` after the value.
  - `A · P2 Ladder · Cutoff: 12.0 kHz · locked · drag · Shift: fine · double-click: type a value · right-click: menu`
- A locked knob's description for a screen reader is `Locked`; its value stays its value (WP12).

The knob menu (`plugin/PanelEditor.cpp`, `showKnobMenu`).
- Head: the place, `A · P2 Ladder · Cutoff`; a macro's `Macro 3 · Tone`.
- Rows: `Reset` (`Double-click` at its right), `Enter value…`, `MIDI learn` (the control, as `CC 74`, at its right), `Remove MIDI mapping`, `MIDI controller setup…`, `Lock through sound changes` or `Unlock`, `Host ›`.
- Notices:
  - `MIDI learn <setting>: turn a knob right, then left · Esc: cancel`, held until something is heard.
  - `CC 74 received. Turn the other way, then release · Esc: cancel`, and `CC 74 received. Turn a bit more, right then left · Esc: cancel`.
  - `<setting>: CC 74`, with ` (relative)` for an endless knob, ` ch 2` on another channel. 6 seconds.
  - `<setting> needs a knob, not a button. Right-click to retry.` 6 seconds.
  - `MIDI mapping removed.` 2.5 seconds.
  - `A · P2 Ladder · Cutoff: locked, it keeps its value when a sound loads`, and `…: unlocked`. 4 seconds.

The slot menu (`plugin/panel/Rack.cpp`).
- Head: the card's place, `A · P2 Ladder`.
- Rows: `Change type ›`, `Copy` (`Ctrl+C`), `Copy with modulation`, `Paste` (`Ctrl+V`), `Swap with ›`, `Reset`, `Clear`; on a modulator's card `Copy`, `Paste`, `Reset`.
- Swap with's rows: each slot of the same kind with what it holds, `B · P1 SVF`.
- Notices (`interface/SlotClipboard.cpp`, `Rack.cpp`):
  - `Copied A · P2 Ladder`, `Copied A · P2 Ladder with 3 modulations`, `with no modulation`.
  - `Pasted A · P2 Ladder into B · P1`, with `; 2 modulations left out: no free row` when the layer is full.
  - `Paste: the clipboard holds no CoolSynth copy`; `Paste: the clipboard holds an effect, not a filter`; `Paste: B · P1 takes no Comb`.
  - `Swapped A · P2 Ladder and B · P1 SVF`; `Swap: B · G1 takes no 808 Metal`.
  - `Reset A · P2 Ladder`, `Cleared A · P2 Ladder`.

The tab menu (`plugin/panel/Editor.cpp`): `Copy layer`, `Paste into layer A`, `Paste into layer B`; notices `Copied layer A`, `Pasted Reese into layer B`, `Paste: the clipboard holds no layer`.

The controller setup card's guided steps (`plugin/panel/Controller.cpp`, `guidedStepLines`), 17 of them.
- `Page button`: `Press the button for the next page of a card's settings. None spare? Press Skip: Shift with the browse knob changes pages too.` (131 characters, wrapped on the card).
- `Knob 1` to `Knob 8`: `Turn the knob a little right, then left, and release.`
- The Circuit's ready setup: `Novation Circuit / Circuit Tracks`, its note `Turn on MIDI CC out in the Circuit's Setup view (Shift + Save). For a browse knob, use Guided setup.`; found, `Novation Circuit / Circuit Tracks is set up for CoolSynth. To change it: Prefs > Controller setup.` (98 characters).

The model's hint for the MiniLab's main knob press (`interface/InterfaceModel.cpp`, `hint`): `Press to load` or `Playing now`; no pad words (D404).

The MiniLab's screen with the lid open (`InterfaceModel::deviceScreen`, `docs/minilab3-screen.md`), cut at 18 and 16 characters.
- Line 1: `A · Ladder 1/2`, `A · Amp`, `Master · Reverb`, `Macros`; `Press to load` or `Loading...` first.
- Line 2: for 1.5 s after a knob turns `Cutoff 1.20 kHz` (the name cut so the value stays whole), else the slot, `P2 Ladder`, `Amp`, `Notes`, `8 macros`.
- `screenText` in `midi/MiniLab3Protocol.h` sends `·` as `-`, so the MiniLab reads `A - Ladder 1/2`.
