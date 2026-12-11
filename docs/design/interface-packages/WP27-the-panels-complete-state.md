# WP27: the panel's complete state

A check of everything the panel can be in, and whether a player can always tell where they are, what is selected, what is on and what a click or a key will act on.
Read from the code at 8a9f9cb (the 0.9.7 builder's unfinished `Screens.cpp` read at HEAD), the MCP server's `read_screen` text and the PanelSnapshot pictures of 2026-12-11 and 12; no build, no run.
The knobs that do nothing are WP26's; they are named here only where they touch a mark.
The pictures: `docs/design/mockups/coolsynth-etched-state-picks.html`, served at http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-state-picks.html, and its PNGs `coolsynth-etched-state-map.png`, `-marks.png`, `-part1.png` to `-part4.png`.

## The verdict

Mostly yes: most states have a sign that shows without pointing at anything, in both looks, and `read_screen` says nearly all of them.
The weak spots are selection, not state: four signs carry two or more meanings each, and three commands act on something nothing marks.
Main and lesser are partly upside down: the tabs are the size and grey of PANIC, the section heads are fainter than the CPU reading, and the modulation rows outweigh the cards they modulate.

71 states, 20 findings: 12 new, 4 partly known, 4 known or planned.
4 forks for the user, 9 repairs with one sensible answer.

## The findings, worst first

Ranked by how likely a player meets them in the first hour.

### 1. The sound list's lit row is not always the sound playing (new)

The wheel moves the list's orange row without loading (`SoundList.cpp` 685–706, D181 and WP14), and so does a controller's browse knob with the lid closed.
The sound playing is then marked only by a small A, B or AB in the value colour, 4.20 to 1 on the wash on Graphite.
Seen as built: `panel-controller.png` and `panel-noaudio.png` light Cassette Keys and Chip Bounce while Supersaw and Init play.
The code's own comment says the drawing marks one row "which both plays and has the cursor" (`SoundList.cpp` 141); the wheel breaks that.
The browser's list does the other thing: its wheel only scrolls (`interface-v3.md`, The browser).
Every Windows list scrolls with the wheel and keeps its selection (Microsoft, "Rotating the mouse wheel scrolls the object vertically", https://learn.microsoft.com/en-us/windows/win32/uxguide/inter-mouse).
A fork: Pick 1.

### 2. Three or four identical ink frames with the lid open (new as a look-alike)

The chosen source chip has a 2 px ink outline, radius 8, 2 out (`Sources.cpp` 768–773).
A used playing source (VELOCITY, PITCH BEND, MOD WHEEL and the rest) has a 1 px edge in ink, because the playing sources' colour is the lettering's (`Draw.cpp` drawChip; `interface-v3.md`, What a modulated knob shows).
The card a controller follows has the same 2 px ink outline, radius 8 (`Rack.cpp` 1504–1520), on purpose: "outlined as the chosen chip is" (D406, TODO item under 0.9.2).
So `panel-readme-lid.png` shows ENV 1, VELOCITY and PITCH BEND framed in white; with a controller set up the followed card is a fourth.
Bitwig keeps the two apart: the selected device has a "slightly brightened device header", and focus is a separate frame, "the outer rounded rectangle being tinted silver" (https://www.bitwig.com/userguide/latest/midi_controllers, https://www.bitwig.com/userguide/latest/user_interfacing).
A fork: Pick 2.

### 3. The knob's box hides the knob it sets (new; 0.9.8's growing card touches it)

A click on a knob's name, its "+N" or a compact bar's name opens the box 85 left of the knob's middle and 89.42 above its top (`Rack.cpp` 2932, 3365–3367).
With one routing its foot falls 20 px into the knob, each more routing 26 px more; it covers the card's head and the knob's rings while their amount is set.
It has no tail, and the knob it opened from gets no mark; its owner is told only by its head's words, as `CUTOFF  A · P2 LADDER`.
It can stand at the same time as an unfolded card, two floating plates over three rows (`panel-knob-box.png`).
After a drop the same box opens 8 px beside the knob (`Rack.cpp` 3370–3379), so the panel already has the better place.
FabFilter Twin 3: the slot panel opens next to its target (https://www.fabfilter.com/help/twin/using/modulationslots).
A fork: Pick 4.

### 4. Ctrl+C and Ctrl+V act on a card nothing marks (new)

They take the slot of the control with the keyboard focus first, then the one under the pointer (`PanelEditor.cpp` 543–559).
A knob takes the focus on a mouse click, and the mouse hides the focus mark (`Board.cpp` 1032).
So: turn a knob on G1, point at P2, Ctrl+V: G1 is pasted into, with no mark on it; the notice names it afterwards.
Space already has the right rule: it presses a focused control only while its mark shows (`Focus.h` 48–54).
A repair.

### 5. GLIDE does not say which layer it turns (partly known)

ALWAYS' GLIDE is bound to the model's layer (`PlayStrip.cpp` 1079–1080), which follows the layer tab (WP15 E10, `InterfaceModel::followTab`); with the lid closed it is the tab shown last.
Its name reads GLIDE and its hint `Glide: 40 ms · drag …` (`Knob.cpp` 440–457): no layer, in either face.
Known: REVISIT.md (its line still says "the layer whose card was pressed last", stale since E10) and WP15.
The label is new: a repair.

### 6. Main parts read as lesser, lesser as main (new, by measure)

Measured from the code; the full list under Main and lesser.
- The tabs LAYER A, LAYER B and MATRIX, the only way between the layers and the Matrix, are 70 by 26 grey caps, 0.13 % of the open window each: the same cap, lettering and size as PANIC, PREFS and BY ROOM.
- The other layer's dashed box beside them is 637 by 26, nine times a tab, its name in ink.
- MACROS and ALWAYS are headed in 9.5 px dim, as VOICES and the room line; the Arp box's ARP and CHORD heads are ink; the CPU reading is 9.5 px ink, brighter than every section head.
- BALANCE, DETUNE and SPREAD are named in ink, the rack rows' SOURCES, FILTERS and EFFECTS in dim.
- With the lid open the source strip and the modulator row take 20.4 % of the window, twice the SOURCES row (10.3 %).
- With the lid closed the glass is 17.8 %, the sound's name and its arrows 0.9 %; the ‹ › are the smallest buttons on the top bar, as small as Undo.
Repairs for the heads; the tab row and the modulation rows' share would need a redesign (medium, after 0.9.9).

### 7. A MIDI learn waiting has no mark on the knob (mark new; U15 planned)

`PanelEditor::learn` (1019–1065) puts `MIDI learn Cutoff: turn a knob right, then left · Esc: cancel` on the hint line with no time-out; nothing marks the knob, and the words are lettered as any notice.
0.9.9's U15 (WP22, settled) lets the words under the pointer win over a notice while it moves: the learn's only sign would then go whenever the mouse moves.
FabFilter Twin 3 marks the chosen parameter, "A red square will mark the chosen parameter" (https://www.fabfilter.com/help/twin/using/midilearn); Ableton lights every mappable control blue (https://www.ableton.com/live-manual/12/midi-and-key-remote-control/).
A fork, Pick 3, and a repair that holds the words.

### 8. On Silver the tab in view is hard to tell from the others (new)

The chosen tab's orange cap is 2.28 to 1 against a grey cap on Silver (4.68 on Graphite) and 1.62 against the panel; WCAG 1.4.11 asks 3 to 1 for what shows a state.
A repair.

### 9. One orange wash, four meanings (new)

The selection wash (`#e8742a` at 20 %, 28 % on Silver) marks the list's cursor, a loaded row (with the cursor), a lit menu row, the Matrix list's chosen row (with a 3 px bar) and a chosen filter row in the browser; at 30 % it fills a compact card's bars.
Finding 1 is where it misleads; elsewhere the place tells the meaning.
The loaded row's AB on the wash is 4.20 to 1 on Graphite: a repair.

### 10. Lens and lamp: one disc, two colours, the same when off (known, WP22 pick 2, 0.9.9)

Lit amber means on or chosen, lit red means a slot plays; unlit both are `#5a2a20` (`#8b6f66` Silver); lit they are 1.97 to 1 apart.
Every sound list row carries an unlit lens, the same as an off lamp; WP22 settles that the rows lose it.
Serum 2: an oscillator's enable button "turns green" and an off oscillator's "entire panel is dimmed" (https://xferrecords.com/web-manual/serum-2/enabling-an-oscillator-or-filter-7b4f0de4-5686-44f7-8d8e-0b926ce77fe8).

### 11. One pale sign, many meanings (known, WP26 and WP22 pick 3, 0.9.9)

40 % stands for slot off, layer empty, solo, arp off, built-in instrument, not assigned, a FREE macro, a bypassed routing and nothing to undo.
The hint line's `idle: <reason>` tells them apart, only on pointing; WP26 has the rest.

### 12. A notice hides every hint for its seconds (known, U15, 0.9.9)

`HintLine::says` (`KeysRow.cpp` 469–476) puts a notice before the hover's words; pointing at a control after a load or a drop shows the notice, not the control.

### 13. "Moves it" and "could take it" look the same during a drag (new, low)

Hovering a chip rings every knob the source moves; a drag rings every knob that could take it; both are the same 270° ring in the source's colour (`Drag.cpp` 168–209).
During a drag a knob the source already moves is not told apart; a drop on it opens its box instead of adding.
Phase Plant gives every possible target its own small knob in target mode (https://kilohearts.com/docs/modulation).
Parked: look again with Pick 2's answer.

### 14. The card pressed last has no mark without a controller (known, D406 and WP15 E10)

It decides GLIDE's layer, the MiniLab's screen, the browse knob, the CLAP's suggested page and the controller's knobs; it is outlined only while a controller is set up.
WP15 did not take an outline for it ("a second outline to learn"); `read_screen` says "nothing on this panel shows it yet" for the second names.
Left as decided; finding 5's label covers what a player without a controller meets.

### 15. The Matrix grid's chosen cell is ringed in the ticks' colour (new, low)

A 2 px arc, open at the foot, in `#b9ad94` on Graphite, the knob ticks' own colour (`Matrix.cpp` 2956–2964, `Skin.cpp` cellRing); its box stands at the grid's right, several columns away (`panel-matrix-grid-selected.png`).
A repair for the colour.

### 16. Choices behind a right-click only (Solo new; the rest known)

Solo and Mute: only in a layer tab's right-click menu (`Editor.cpp` 644); once on, SOLO, MUTED, the room line's `Solo B` and the glass's MUTED row show it well.
MIDI learn: only in a knob's right-click menu, which the controller card says in words.
Load into one layer: a row's right-click menu, or the browser's LOAD INTO, which is visible.
The window's size: only the corner (WP22 pick 1, 0.9.9).
Microsoft: right-click "shouldn't be required to perform basic tasks" (the mouse guideline above); none of these is a first-hour task, so no repair now.

### 17. One filled ink box, three meanings (new, low)

A controller badge (11 high), SOLO on a tab (12) and the AMP and NOTES tags (16) are the same ink box with panel-coloured letters; place and size tell them apart. No repair.

### 18. One dashed edge, four meanings (new, low)

An empty slot, the other layer's box, the MUTED tag and a sound's engine pills share the dash colour; each says its meaning in words. No repair.

### 19. The orange cap means "tab in view" and "playing" (new, low)

The browser's play button while its phrase plays wears the chosen tab's cap (`Browser.cpp` 2312–2313). No repair.

### 20. `read_screen` leaves some states out (new)

SOLO and MUTED are missing from the EDITOR line (only in the glass's names); the RACK lines do not say which card is outlined (`Rack::outlinedCard` exists, `Rack.cpp` 2537); whether the hint line shows a notice or a hover; GLIDE's layer; the knob a box was opened from; the CPU's colour band; a pending "first key only shows the mark". A repair.

## The state list

71 states a player can change or meet, from `ViewState.h`, `InterfaceModel.*`, the panel's parts and the processor.
For each: its sign, in both looks unless said; whether it shows without pointing; the way in and out; `read_screen`.

### The window

- Lid closed or open: OPEN THE LID ▾ or CLOSE THE LID ▴ with a lens; the window's height (614 or 1082). In: the button, a glass block, a controller's knob page. Out: the button. `read_screen` says it.
- The tab, LAYER A, LAYER B or MATRIX: the orange cap (finding 8). In and out: a click, Ctrl+Tab. Said.
- The layer in view (the model's layer: GLIDE, the Arp box's head, the bend range, the strip): the tab with the lid open; nothing with it closed (finding 5).
- Keys folded or shown: the keys gone, `▸ SHOW THE KEYS`. Said.
- Effects row folded, modulator row folded, Sources or Filters row compact: one line with its words, a ▸ arrow. Said per card.
- Window scale, half the design size up to the screen: everything smaller; at half size the 9.5 px labels are 4.75 px (WP22 pick 1). Said as design pixels only.
- Theme, Graphite or Silver; value arcs on or off: the look itself. Said.
- App or host: TAP and the computer keys' group only in the app; Ctrl+Z goes to the host with nothing to undo. Said (COMPUTER KEYS line only in the app).

### Choosing and loading a sound

- The sound loaded, per layer: its name in the top bar's well, A, B or AB in the list and the browser, the room line. Said.
- Edited: `(edited)` after the name, REVERT shown, `(EDITED)` in the browser. Said.
- The list's level (the rooms, a room, the kinds, a search): `‹ Back` and the rows. Said.
- The list's cursor: the orange wash (finding 1). Said with `>`.
- The list holding the arrow keys (after a click on it): no sign. Not said.
- A sound not installed: its name greyed. Said.
- A missing file: `Missing` in red on the card, MISSING on the glass. Said.
- Loading a library instrument: `Loading …` in ink on the hint line and the room line. Said.
- The browser open, its tab, LOAD INTO WHOLE, A or B, an audition playing: over the whole window; the orange cap on the tab and on the playing button; the lit lens on LOAD INTO. Said.
- A sound file of the project gone: `<name> (file missing)` as its name. Said.

### Playing

- Notes held: the keys turn orange. Said.
- The opening line before the first note (the app's first start): amber words on the glass's empty row and the hint line. Said.
- Computer keys on or off: the KEYS lens, letters printed on the keys. Said.
- Octave and velocity of the computer keys: `OCTAVE ‹ C4 ›`, `VELOCITY 100`. Said.
- Hold: the HOLD lens. Said.
- Arp on: the ARP lens in the top bar and the Arp box's switch. Said.
- Latch, chord learn waiting, own arp on a layer: their lenses; `ARP · LAYER A` in the Arp box's head. Said.
- The Arp box's 10 MORE open: the plate grows down over the hint line. Said.
- Solo or mute of a layer: SOLO and MUTED on the tabs, `Solo B` on the room line, the glass's muted row darkened with MUTED (finding 20 for `read_screen`).
- Layer mode Stack, Split or Velocity split: the room line's last word. Said.
- PITCH and MOD positions, the player's keyboard range: the strips' levels, an orange line over the keys. Said.
- The OUT meter, clipping: green, amber and red cells. Said.
- NO AUDIO: red in the CPU's place and the hint line's resting words. Said.
- CPU band: ink, amber from 60 %, red from 90 %. The number said, the band not.
- Voices playing: `3/32 VOICES`. Said.
- Tempo in the app, TAP: the amber well. Said.

### Shaping a layer

- A slot filled or empty: a card, or a dashed slot with `+ ADD …`. Said.
- A slot on or off: the lamp; the type name, screen and knobs pale when off. Said.
- A card unfolded ("N MORE" against LESS): a floating plate over the rows below. Said.
- A card compact: bars, no lamp, ▸. Said.
- An effect card whole, narrow or very narrow, and pinned: its size, the pin filled. Said.
- A hidden setting modulated: a dot by N MORE. Said.
- The card pressed last: no mark without a controller (finding 14). Said on the CONTROLLER line.
- A knob locked through sound changes: a padlock. Said.
- A knob idle: pale (WP26). Said as `idle: <reason>`.
- A macro FREE or named: the word FREE, faint. Said.
- A knob's typing box open, a refused value: the box, the refusal in ink on the hint line. Said.
- The type list open: a menu headed by the slot. Said through FOCUS.
- A knob held (a drag): its number follows; Ctrl+Z waits with `Let go of the mouse first`. Not said as a state.

### Modulation

- The chosen source in the modulator row: the 2 px ink outline on its chip, its name in its colour in the row (finding 2). Said.
- A source used or not: its chip's edge in its colour and its name in ink, or dim. Said.
- Hovering a source: its targets ringed in its colour. Said as OUTLINE.
- A drag in progress: the chip's copy on a dotted line, every target ringed. Said as DRAG.
- The knob's box open: a floating box over the knob (finding 3). Said by its names.
- A layer's 24 slots full: the sockets faded, the menu's rows dim under a line. Said.
- The Matrix as a grid or a list: the GRID or LIST lens. Said.
- A routing chosen in the Matrix: the arc in the grid (finding 15), the wash and bar in the list. Said.
- A routing bypassed: its knob pale, BYPASS lit in its box. Said.
- The fixed connections folded or open: `▸ 6 FIXED`. Said.
- A grid knob taken by Enter: no sign. Said as `(keys: taken)`.

### Setup and help

- Preferences open: a centred card over a 50 % scrim. Said.
- Save sound open, a name in use: centred card, `NAME ALREADY IN USE`. Said.
- The controller card open: centred card. Said.
- The guided setup's step: 17 dots, the current one amber. Said.
- A controller set up or none: the card's outline and badges, or nothing. Said as CONTROLLER MARKS.
- The MiniLab 3 on its driver: its own screen; nothing on the panel but the badges. Said.
- MIDI learn waiting: the hint line only (finding 7). Said as "a learn is listening".
- A menu open: the menu over the control, its head naming it. Said through FOCUS.
- A Rename or Delete box: a small box on the list or the browser's row. Said.
- A notice: ink on the hint line for a few seconds (finding 12). Said as text, not as a notice.
- Undo and Redo available: the arrows lit or at 40 %. Said.
- Keyboard focus and its mark: the 2 px outline in the value colour, shown after a key only. Said with "the mark round it" or "no mark".
- "The first key only shows the mark" pending after a click on a knob: no sign. Not said.

### What stacks and what excludes

- The lid closed excludes the tabs, the rack, the strip, the modulator row and the Matrix; the lid open excludes the sound list and the Arp box.
- The browser, Preferences, Save sound and the controller card each cover the panel; the controller card can open from Preferences; Escape closes the last first.
- A knob's box and an unfolded card stack (`panel-knob-box.png`); a drag closes neither; a menu opens over anything.
- A learn, a notice, a loading line and the hover's words share the one hint line; the first of them wins (`KeysRow.cpp` 469–476).
- Solo stacks with every tab; the soloed layer's tab reads SOLO, the other MUTED.
- A controller's outline and the chosen chip stack, drawn alike (finding 2).

## Selection and focus

What can be selected or focused, and its mark.
- The keyboard focus: any control; the 2 px outline in the value colour (`#e8a15c`, `#7a3a04` on Silver), 1 px out; a knob's square; a list row's inside the row (`Focus.cpp` 154–162).
- The tab in view: the orange cap.
- The chosen source: the 2 px ink outline on its chip.
- The card a controller follows: the 2 px ink outline and badges 1 to 8; else no mark.
- The list's cursor and a loaded sound: the wash, and A, B or AB.
- The browser's cursor, LOAD INTO and its tab: the wash, a lit lens, the orange cap.
- The Matrix's chosen routing: an arc in the grid; the wash and a 3 px bar in the list.
- A menu's lit row: the wash.
- The guided setup's step: an amber dot with a halo.

Marks that can be mistaken for each other (the sheet `coolsynth-etched-state-marks.png`).
- The chosen chip, a used playing source's edge and the controller's card (finding 2).
- The orange wash for four meanings (finding 9).
- The lens and the lamp (finding 10).
- The chosen tab and the browser's playing button (finding 19).
- The ink tags (finding 17); the dashed edges (finding 18).
- The focus mark's colour is every value's, the padlock's and the A, B, AB marks'; its shape is its own, so it stays clear.

Selections with no mark.
- The card pressed last without a controller (finding 14).
- GLIDE's layer (finding 5).
- The knob a box was opened from (finding 3).
- The control a learn waits for (finding 7).
- The focused control after a mouse click, which Ctrl+C and Ctrl+V still use (finding 4).
- The list holding the arrow keys; a hovered chip or row (the hint line only).

Marks with no selection, or left behind.
- The list's wash on a row not loaded (finding 1).
- The chosen chip is never cleared and is kept per computer (`ViewState.h` 61, 187): on layer B it chooses B's source of the same name, so it always means something; not a finding.
- The controller's outline after a controller is unplugged: not checked (below).

What "the current thing" is for each command.
- Ctrl+C, Ctrl+V: the focused control's slot, else the pointer's (finding 4).
- A slot's menu: the right-clicked card, or the focused one by Shift+F10 or the Menu key; its head names it.
- Ctrl+Z, Ctrl+Y: the last step; the hint line names it with its layer, and `(in layer B)` when out of view.
- A controller's knobs 1 to 8: the card pressed last with the lid open, the macros with it closed; marked only with a controller.
- The browse knob: the list's cursor, lid closed; the card, lid open.
- The arrow keys: the focused control; the list, lid closed, once clicked.
- The mouse wheel: the knob or list under the pointer, unmarked; in the sound list it moves the cursor (finding 1).
- Delete: resets the focused knob. Escape: the last thing open, then the focused control, then the list's Back.
- Space: a focused control while its mark shows, else Hold.
- GLIDE: the layer in view (finding 5).

## Main and lesser

The order a player needs them: playing and choosing a sound, then shaping a layer, then modulation, then setup and status.
The map: `coolsynth-etched-state-map.png`. Shares of the window, lid closed (1280 by 614) and open on a layer (1280 by 1082).

Playing and choosing.
- The sound's name with ‹ ›: 0.9 % and 0.5 %; a 230 by 26 well, 13 px; the arrows 22 by 26, 0.07 % each.
- The sound list with its search and buttons: 10.0 %, rows 28 high, 12 px ink.
- The keys with PITCH and MOD: 8.6 % and 4.9 %; PITCH and MOD lettered 8 px dim, the smallest type on the panel.
- MACROS: 8.5 % and 4.8 %; the heading 9.5 px dim; knobs 36 across, names 9.25 px.
- The Arp and Chord box: 11.6 % closed; heads ink.
- ARP: a 60 by 26 cap.

Shaping.
- The tabs: 0.4 % together, grey caps as PANIC; the chosen one orange.
- The rack rows: 10.3 % each; the row labels 9.5 px dim, upright; a card 292 by 114, its type 12 px ink, its knobs 44.
- The glass: 17.8 % and 10.1 %, the largest part with the lid closed; names 9 px.
- ALWAYS: 5.3 % and 3.0 %; heading dim; knobs 22 across.
- OPEN THE LID: 148 by 40, 11.5 px, the largest button.

Modulation.
- The source strip: 11.0 %; chips 114 by 58, names 10 px.
- The modulator row: 9.9 %; its name 12 px in the source's colour.

Setup and status.
- The hint line: 4.2 % and 2.4 %; 12 px, larger than every label but the sound's name and the tempo.
- PANIC and PREFS: 57 and 59 by 26, 2.6 times an arrow.
- CPU: 9.5 px ink; VOICES and the room line 9.5 px dim.
- The tempo: a black well and 13 px, as the sound's name.
- BALANCE, DETUNE, SPREAD: names ink, values 11 px, larger than a card knob's 10.
- The other layer's box: 1.2 %, nine times a tab, its name in ink, its dashed edge stronger (2.81 to 1) than a card's plate edge (1.24).

Contrast of the plates: a plate against the panel is 1.14 to 1 on Graphite and 1.35 on Silver, so plates hardly separate; the wells, the glass and the orange tab carry the weight on Graphite, the black masses on Silver.

Where a lesser part outweighs a main one: the other layer's box over the tabs; the CPU over MACROS and ALWAYS; BALANCE, DETUNE and SPREAD over the rack row labels; the source strip and modulator row over the SOURCES row; PANIC and PREFS over ‹ ›.
Where a main control is as small as a setting: the tabs as PANIC; ‹ › as Undo; a card knob's name (9.25 px) smaller than the CPU reading.

The small panels and their owners.
- The knob's box: its head's words; over its knob, no tail (finding 3).
- The Matrix's box: its head names the routing; beside the grid, far from the cell.
- An unfolded card: from its card's corner, its head repeated; clear.
- The modulator row: its name in the source's colour and the chip's outline; clear but see finding 2.
- The Arp box's 10 MORE: the same plate grows; clear.
- A menu: a dim head naming its control, opened by it; clear.
- Preferences, Save sound, the controller card: centred with a title; the controller card names nothing of the row that opened it, which is enough for a setup card.

## What one can select from where

- A sound: a click on a list row (1 click); ‹ › (1); the name, then a row in the browser (2); the arrows after a click on the list; a controller's browse knob and press; the DAW's preset list.
- A sound into one layer: a row's right-click menu (2, hidden); the browser's LOAD INTO A or B (3, shown).
- A layer to edit: its tab (1, lid open); a glass block (1, opens the lid there); Ctrl+Tab.
- A slot's type: the type's name on the card (2); `+ ADD …` on an empty slot (2); the card head's right-click, Change type (3, hidden); a glass block opens the card (1 more).
- A modulation: drag a chip or a macro's name onto a knob (1 drag, labelled DRAG ONTO A KNOB); a knob's right-click, Modulate with (3, hidden); a double-click on a Matrix socket (2, hidden; WP22 adds a drag up).
- A modulation's amount: its ring on the knob (a drag), the knob's box, the Matrix.
- A source's settings: its chip (1).
- An instrument or sample: the card's sample name, then the Samples tab (2); the browser's SAMPLES tab from the sound's name (3).
- A controller mapping: a knob's right-click, MIDI learn (2, hidden); PREFS, SET UP…, a preset and LOAD (4) or the guided setup (17 steps); a known controller sets itself up.
- Solo: a tab's right-click, Solo (2, hidden; finding 16).
- The arp: ARP in the top bar (1) or the Arp box's switch (1); a layer's own arp, OWN ARP on its Notes card (1, lid open).
- The look: PREFS, THEME (2). The value arcs: PREFS (2).
- The window's size: the corner only (WP22 pick 1).

## The repairs

One line each, with its size; the builder takes them as a bundle (one build, one test run).
- Ctrl+C and Ctrl+V take the focused control only while its mark shows, else the one under the pointer, as Space does (`PanelEditor.cpp` 552): small.
- GLIDE names its layer while both layers play, `GLIDE A` on the knob and `A · Glide` on the hint line and in `read_screen`: small.
- MACROS and ALWAYS headed in ink, as ARP and CHORD: tiny.
- On Silver the chosen tab's cap darkened until it stands 3 to 1 from a grey cap (as D465 darkened the number colour): tiny.
- The A, B, AB mark on a washed row lettered so it reaches 4.5 to 1 (4.20 today on Graphite): tiny.
- The learn's words stay on the hint line while it listens, whatever U15 lets the pointer do; to build with U15 in 0.9.9: tiny.
- The Matrix grid's chosen cell ringed in ink on Graphite, not the ticks' colour: tiny.
- `read_screen`: SOLO and MUTED on the EDITOR line, the outlined card in the RACK lines, notice or hover on the HINT LINE, GLIDE's layer, the knob a box belongs to, the CPU's band: small.
- REVISIT.md's GLIDE line updated to "follows the layer tab (E10)", for the lead: tiny.

Plan with WP22's polish (0.9.9): the U15 and learn line go together; Pick 2 and finding 13 are looked at together; nothing here moves a measure the 0.9.7 or 0.9.8 builders depend on, except Pick 4, which shares the knob's box with 0.9.8's growing card (WP25).

## The pick lists

Each has its picture with only its options: `coolsynth-etched-state-part1.png` to `-part4.png`.

### Pick 1: what the wheel does in the sound list

Today the wheel moves the list's orange row without loading, so the lit row is no longer the sound playing; only a small AB tells which is.

A, recommended: the wheel scrolls the list; the lit row stays on the sound playing.
- Context: the browser's list already scrolls; every Windows list does (Microsoft's mouse guideline, above).
- Consequence: the wash means one thing, the sound playing (with the arrows' cursor, which loads, they are the same row again).
- Side effects: a controller's browse knob keeps its cursor and its press loads; with the lid closed it moves the wash as today, since its press needs a row. Small build.

B: the wheel moves a cursor drawn apart, an outline in the value colour; the wash stays on the sound playing.
- Context: keeps D181's reading of a room by the wheel.
- Consequence: two marks in the list; Enter or a click loads the outlined row.
- Side effects: the list and the browser still differ. Small build.

C: as today.
- Consequence: the wash means loaded after a click or an arrow, cursor after the wheel.

### Pick 2: how the chosen source is marked

Today the chosen chip, a used playing source and the card a controller follows are all framed in ink.

A, recommended: the chosen chip is lit, filled in its own colour; the 2 px outline is left to the controller's card.
- Context: Bitwig marks the selected device with a brightened header and keeps a frame for focus (https://www.bitwig.com/userguide/latest/midi_controllers, https://www.bitwig.com/userguide/latest/user_interfacing).
- Consequence: three meanings, three looks: filled is chosen, a thin edge is used, a 2 px frame is the controller's card.
- Side effects: the fill sits under the chip's moving picture; its colour at 26 % keeps the picture readable (to check in the app). Small build.

B: the outline stays; only the playing sources' used edge goes dim.
- Consequence: the chosen chip stands alone in the strip.
- Side effects: the chip and the controller's card still share one drawing; a used playing source shows less. Tiny build.

C: as today.

### Pick 3: how a MIDI learn shows while it waits

Today only the hint line's words show it, and U15 will let the pointer's words replace them while the mouse moves.

A, recommended: an amber ring and a LEARN tag on the waiting knob until a control is heard or Escape; the words held on the hint line.
- Context: the learn starts from one knob's menu, so its target is known; Twin 3 marks the chosen parameter ("A red square will mark the chosen parameter", https://www.fabfilter.com/help/twin/using/midilearn).
- Consequence: the knob and the words both say it, without pointing.
- Side effects: the knob may be scrolled or folded out of sight (an unfolded card's knob); the words cover that. Small build.

B: a learn mode: the panel dims, every learnable knob lights, the waiting one red.
- Context: Twin 3 and Ableton's MIDI Map Mode ("highlighted in blue", https://www.ableton.com/live-manual/12/midi-and-key-remote-control/), both for choosing the target after.
- Consequence: the strongest sign.
- Side effects: here the target is chosen first, so the lit others invite clicks that mean nothing; a new mode to build. Medium build.

C: as today.

### Pick 4: where the knob's box opens

Today it opens over the knob, covering it and its card's head, with no tail and no mark on the knob.

A, recommended: beside the knob, as after a drop (8 px), to its left at the right edge; a small tail points at it; the knob keeps a ring while the box is open.
- Context: Twin 3's slot panel "pops up next to" its target (https://www.fabfilter.com/help/twin/using/modulationslots); the panel's own drop already places it so.
- Consequence: the knob's rings stay in sight while their amount is set; the owner shows without reading.
- Side effects: beside a card's last knob the box covers the next card; it must fit with 0.9.8's growing card (WP25). Small build.

B: over the knob as today, with a tail and a ring.
- Consequence: the owner is shown; the knob stays hidden while it is set.
- Side effects: tiny build.

C: as today.

## What I could not check

- The states as they behave in the app: read from code and the PanelSnapshot pictures only. The builder or the lead can walk the state list through the MCP server (read_screen, screenshot, click) in one pass after 0.9.7.
- Whether unplugging a controller removes the card's outline (`ControllerSetup::setOpenInputs`, `Board.cpp` 354–366): a builder's test that closes the inputs and reads CONTROLLER MARKS.
- Whether a card hidden by closing the lid can stay Ctrl+V's target through `focus::current`'s recorded fallback (`Focus.cpp` 40–45): a headless test, focus a card knob, close the lid, Ctrl+V with the pointer elsewhere.
- Whether the Matrix's chosen routing survives a change of layer: the same kind of test.
- How a hover ring and a modulation ring differ at true size (finding 13): a screenshot at 100 % with both, by the lead.
- The window at its smallest size: arithmetic only (labels at 4.75 px); WP22 pick 1's builder measures it.
- Silver as built: most pictures read were Graphite; the `-silver` twins can be compared by the lead.
- The first-hour order of the findings: an estimate; the user's next hand try (WP18) is the test.
- Text widths: within about 1 px of JUCE's shaping.
- The manuals not opened: Serum 2's user guide (a PDF, https://xferrecords.com/manual/serum-2), Pigments 6's manual (PDF, https://www.arturia.com/pigments/resources), Hive's and Diva's guides (PDF); a Pigments manual mirror (https://mans.io/files/viewer/2161698/193, refused) and a Studio One focus-mapping page (https://support.presonus.com/hc/en-us/articles/210050323-Studio-One-3-Global-and-Focus-MIDI-Mapping, refused). The user can open these; the claims here rest on the pages named, none on them.
- Claims resting on search results only, not used above: Serum's modulation arc icon on a forum post, a Diva user's learn highlight, Ableton's "blue hand" as a community term, Studio One's focus mapping.
