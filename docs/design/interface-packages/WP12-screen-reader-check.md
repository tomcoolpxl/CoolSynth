# WP12, screen readers and the keyboard: what the new panel gives them now

A read of the new panel's code at commit 189777e: what Narrator would hear for each part through JUCE's accessibility handlers and UI Automation, what the keyboard can do there, and what is missing. Nothing was built, run or heard; `tools/uia-check.ps1` was read, not run.

Groundwork for package 12 ("everything reachable", TODO 31, `INTERFACE_PLAN.md` WP12).

## How JUCE 9 builds the tree here

Read in `external/JUCE` (9.0.5), not only in its docs.

- Every visible component is an element, named by `setTitle`; `setHelpText` goes to UI Automation's HelpText, `setDescription` to its FullDescription.
  - A component with no handler of its own gets the role `unspecified`, which UI Automation calls Custom, with no name (`juce_Component.cpp` 3359-3362, `juce_AccessibilityElement_windows.cpp` 143-147).
  - `setTitle` raises no event (`juce_Component.cpp` 3330-3333): a name that changes is not said again by itself.
- The tree is flat below each focus container.
  - A component that is not a focus container has no children in the tree (`juce_AccessibilityHandler.cpp`, `getChildren`); its parts become its siblings, in order of top, then left, depth first (`detail/juce_FocusHelpers.h`).
  - Nothing in the panel calls `setFocusContainerType`, `setExplicitFocusOrder` or `createFocusTraverser`: the whole window is one flat list of some hundreds of elements, the unnamed section components among them.
  - A card's `group` role (`Rack.cpp` 1298-1302) therefore holds nothing: its knobs are its neighbours in the list, not its children.
- A value is read through a value interface.
  - `AccessibilityTextValueInterface` (text only) gives UI Automation's Value pattern; only an interface with a valid range adds RangeValue (`juce_AccessibilityElement_windows.cpp` 253-268).
  - A checkable state gives Toggle, a selectable one SelectionItem, `press` gives Invoke (270-326).
  - `showMenu` reaches UI Automation only on an element whose state is expandable (327-331); none here is.
- There are no virtual children: a handler wraps a `Component`. A painted part needs a component of its own, even an invisible one, to be heard.
- Announcements exist: `AccessibilityHandler::postAnnouncement` (`juce_AccessibilityHandler.h` 284-296). The panel never calls it.
- The Tab key: when no control takes it, JUCE moves keyboard focus to the next component that wants it (`juce_ComponentPeer.cpp` 242-247). Only components with `setWantsKeyboardFocus(true)` are on that path.

## What Narrator needs from a control

- A name, a role, a value where it has one, its state (on, chosen, open, unavailable), and a place in a sensible order; changes said by an event (Microsoft's slider control type and RangeValue pattern pages).
- A slider: the focus on the slider itself, its name from a label or set by the program, RangeValue where the value lies in a range.
- Help text is not read by default the way a name is: Narrator reads it on Narrator+0 ("read item advanced") or with the setting "Hear advanced detail, like help text". The panel puts most of its useful words (the WP11 hint words) in help text only.
- Narrator's scan mode reaches every element of the tree and presses a button through Invoke, without keyboard focus; changing a slider takes keyboard focus and the arrow keys (the JUCE forum thread on REAPER, below).

## The window

- The editor (`PanelEditor.cpp` 72-114) has no title: Narrator gets the plugin's or app's name (`getElementName`, `juce_AccessibilityElement_windows.cpp` 647-656).
- The board and every section (`Parts.h` 364-379; `Board.cpp` 75-82) are unnamed Custom elements in the list, between the controls.
- Keys at the editor (`PanelEditor.cpp` 265-304): Escape closes a card or goes back, Ctrl+F the search, Ctrl+Z and Ctrl+Y, and Up, Down, Page Up, Page Down, Home, End, Enter, Backspace for the sound list (with the lid open they turn the hidden MiniLab model's main knob, `model.turnMain`).
  - These keys reach the editor from any focused control that does not use them: Up on a focused knob moves the sound list's cursor.
- A mouse click anywhere but a knob, amount or text field gives the keys back to the editor (`Board.cpp` 354-364).

## Top bar

- Previous and Next (`PlayStrip.cpp` 154-155): buttons named "‹" and "›", the glyphs; help "Previous sound · click", "Next sound · click" (206-207).
  - Narrator would read the glyph's name or nothing useful.
- The sound's name, its room line, the tempo, the voices (159-182): read-outs, static text named by their text (`Parts.h` 330, 345-351).
  - The tempo is named "120.0" with no word "BPM"; the room line "Main Stage · Lead · Stack".
  - A new sound's name is not said: the title changes with no event.
- CPU (183-190, 216): a button named "CPU 12%", press opens Preferences.
- Panic, Prefs (156-157): buttons "Panic", "Prefs"; fine.
- The keyboard: none of them takes focus (`CapButton`, `Parts.h` 191-282, no `setWantsKeyboardFocus`).
- Missing: real names for Previous and Next, "BPM" in the tempo's name, the new sound said when it loads.

## The glass and the meter

- The live picture of the layers' chains and the effects to Out is painted in the strip's kept image (`PlayStrip.cpp` 461-481): nothing.
  - Its words already exist for the MCP: `PlayStrip::pictureSays` (501-517).
- The Out meter (102-150, 302-304) is an unnamed Custom element with no value; its clip lamp is painted.

## Macros and Always

- The 8 macro knobs and the 7 Always knobs (233-268): sliders named by their label ("Warmth", "Glide", "Volume"), value as text ("42%", "-6.0 dB"), from the shared `Knob` (`Knob.cpp` 430-443).
  - Help text is the hint line's words (386-390, 544).
  - A free macro is a read-only slider named "Free" with no value (369-371).
  - The volumes of the layers are named "Layer A" and "Layer B", the same names as the two tabs.
  - An idle knob (D404) is only pale and in the help text.
  - Value changes raise an event (`Knob.cpp` 171-172), from a drag, the host, a controller or automation alike.
- The keyboard: Tab reaches each knob (`Knob.cpp` 50), and Enter opens the typing box (341-349, 351-402), an unnamed text field holding the number.
  - The arrow keys, Page keys, Home and End do nothing to the knob; they fall through to the editor and move the sound list.
  - A value can also be set through UI Automation's Value pattern as text (`setValueAsString`, 438).
  - There is no range, so no RangeValue pattern.
- The right-click learn menu (242-249, 265) has no key and no `showMenu` action.
- The lid button (158, 331-339): a button named "Open the lid ▾" or "Close the lid ▴", with the triangle; its lens (open or not) is not a state.

## Sound list

- The search field (`SoundList.cpp` 137-176): an edit named "Search every sound", help "Search sounds · Ctrl+F"; Tab and Ctrl+F reach it, Up and Down move the cursor, Enter loads, Escape ends the search (112-130, 153-173). Fine.
- By room, By kind, Into A, Into B (134-135, 178-197): buttons named "By room", "By kind", "A", "B".
  - Which is lit is not a state; "A" and "B" lose the painted word "INTO" (416).
- A row (24-108): a list item named by its text, help "Supersaw · click: load", press loads it (100-104, 282-283).
  - The cursor's row and the playing row are painted only (70-85): no selected state.
  - The engines' small boxes at a row's right (88-96) are painted only.
  - Only the rows in view are elements; the others are hidden (295-316).
  - The rows' parent is an unnamed section, not a list: no count, no position ("3 of 12").
  - The cursor moved by the keys raises nothing: Narrator says nothing as Up and Down walk the list.
- A right click on a row goes back one level (47-56): Backspace and Escape do the same from the editor.
- Missing: a list role round the rows, the cursor as the selected row with an event (or the focus on it), the engines in the row's description, the lit state of By room and By kind and Into A and B.

## Tabs and the layer row

- The tabs (`Editor.cpp` 47-123): buttons named "Layer A", "Layer B", "Matrix", press shows the tab.
  - The chosen tab is not a state (`chosen`, 59); Solo and Muted are painted tags (74-95), not in the name.
  - The layer menu is a `showMenu` action (112-117), which UI Automation does not offer without an expandable state; right click only.
  - No keyboard focus (53).
- Balance, Detune, Spread (129-276): sliders with a full value interface and a range of 0 to 1 by 0.02 (252-267), so RangeValue: the best handled controls in the panel.
  - No keyboard focus (135) and no key handling: only Narrator or UI Automation set them.
- The other layer's box (280-309): a button named "Layer B, VA → Ladder → Amp" (450); fine.

## A layer's rack: cards and their knobs

- A card (`Rack.cpp` 743-1430): a group named "A · P2 Ladder", or "G2, empty", help the WP11 words, press selects it or opens the type list (878-880, 1265-1302).
  - Being flat, the group says its name once and holds nothing; its knobs follow it in the list.
- A card's knob (`Rack::bindKnob`, 2721-2725): a slider named by the setting alone ("Cutoff", "Level"), value as text.
  - No card in its name: across two layers and eight cards, many knobs are named "Level" or "Cutoff".
  - No help text on the knob itself: what modulates it (`describe`, 2747) reaches only the hint line.
  - The rings (what moves it), the idle state and the controller's knob numbers (825-848) are painted only.
  - No right-click menu on a card knob (2723).
  - Tab reaches it, Enter types a value; arrows fall through to the editor.
- The card's small parts are nameless buttons (`RackSpot`, 217-257): the compact arrow, the type's name, "N more", Own arp, the pin, each knob's and bar's name (757-782, 870-877).
  - They have help text but no title: Narrator says "button".
  - Own arp and the pin are switches with no toggle state.
- A compact card's bar (`RackBar`, 262-453): a slider named by its setting, its value as read-only text (423-435): it cannot be set by Narrator or UI Automation, and takes no focus (267).
  - A file's bar (`place.setting.chooser`) opens its list on a mouse click only (398-399).
- A file or sample chooser (`RackChooser`, 677-737): a button named by its setting, press opens the list; the chosen file's name is painted (713-719) and only in help text.
- The card's little screen (`RackScreen`, 460-463): an unnamed Custom element.
- Row labels (1434-1465): nameless buttons, help "Sources · click: collapse all" (1506-1534).
- The unfolded card (`Unfolded`, 1800-1870): its knobs and name spots as a card's; its head's arrow, type and "Less" nameless buttons (1841-1850).
- Missing: titles on every small part, the card in each knob's name (or the card as a focus container), the modulation in the knob's description, bars that can be set, toggle states.

## Effects row

- Its cards, small knobs (18 px, `Knob.cpp` 15-16) and pins as the rack's above; a small knob has no typing box (343).
- A very narrow card opens whole on its press (1269-1273).
- "Master effects" (`masterLabel`, 1481-1483, `Rack.h` 129) is a plain component with help text and no name: an unnamed Custom element.
- The folded line "Effects: Delay, Reverb" is only in the label's help text (1531-1534).

## The knob's box

- Opened from a knob's name spot (`KnobBox`, 2143-2280); the keyboard cannot open it.
  - Close, "Show in the matrix", Reset (2117-2141, 2157-2158, 2200): nameless buttons with help text.
  - The value (2161-2173): static text.
  - Each routing's amount (`BoxAmount`, 1960-2096): no handler, so an unnamed Custom element with no value; drag, wheel and double-click only.
  - Remove: a nameless button (2112-2113, 2275).
  - The sources' names, "built in", the empty sentence and the header are painted (2322-2380).
- The focus does not move into the box, and nothing says it opened.

## Source strip

- A chip (`Sources.cpp` 464-555): a button named by the source ("LFO 1"), help "LFO 1 · click: edit · drag onto a knob: modulate", press chooses it.
  - Used or not, and the chosen one's outline (655-664), are painted only.
  - The strip's label "Drag onto a knob" is painted (652).
- Making a routing is a drag of a chip onto a knob: no keyboard or screen reader path exists.

## Modulator row

- The fold arrow and the folded line (`ModulatorRow::Spot`, 682-706): nameless buttons, help only (956-963).
- The source's picture (710-774): an unnamed Custom element.
- The knobs (1143-1169): as a card's, named by setting only ("Rate").
- The step bars (781-905): sliders with no name, no value interface and no focus (897-900): Narrator hears "slider" sixteen times.
  - Slide, on a click at a bar's top (829-838, 892-893), has no action or state.
- Painted only: the source's name, its sentence ("One per note…"), "Moves 1 setting of layer A" (1238 on).

## Matrix

- List and Grid (`Matrix.cpp` 607-618): buttons "List" and "Grid"; which is lit is not a state.
- A row (178-217): a list item named "Warmth → A · P2 Ladder · Cutoff" (846), help with its amount; press selects it. Selected is not a state.
  - Its amount (`AmountBar`, 401-601): a slider with the same name and the amount as text (589-601); Tab reaches it (403) and brings its row into view (529); Enter types a value (519-527); arrows fall through to the editor.
  - Source, Scaled by, Curve (`MenuCell`, 148-174): nameless buttons whose words are painted; help "Source: Warmth · click: change" (866-869).
  - Remove: a button named "×" (182).
- The fold of the fixed rows (222-247): a button "3 fixed" (895); open or not is not a state.
- Rows out of view are hidden (about 1016), so neither Tab nor Narrator reaches them; scrolling is the mouse wheel.
- The rows' holders (`listArea`, `gridArea`, 619-625) are unnamed Custom elements.
- The grid's lens (252-397): a button named by its routing, press selects; its amount is not a value and cannot be set but by dragging.
- Painted only: group heads ("Layer A · 5 of 24 routings"), the grid's source and destination labels, the legend (1642-1649).
- An empty grid square adds a routing on a double click (1272): no element, no key.

## Hint line and keys

- The hint line (`KeysRow.cpp` 137-146): static text named by what it says, changing with the mouse.
  - Notices (learned controls, "Loading Grand Piano…", a sound of both layers, a refused project; 181-214) change its name with no event and no announcement: Narrator says none of them.
- Hide the keys, Show the keys (92-133, 150-151, 169-170): a button with the right name; expanded is not a state.
- Pitch and Mod (276-283, 354-369): sliders "Pitch" and "Mod" with a range (-1 to 1, 0 to 1), value "Pitch bend: +1.5 st", "Mod wheel: 40 %"; settable through RangeValue; no keyboard focus or keys.
- The keys (409-421): JUCE's `MidiKeyboardComponent`, no handler of its own, so a Custom element named "Keys"; focus switched off (410), so the computer keyboard does not play them; no element per key.
- The line over the player's keyboard range (501-513) is painted.

## Menus

- The panel's own menu (`Menu.cpp`, D402) is one component with no handler: an unnamed Custom element covering the board (27-59).
- Its head, rows, ticks, separators, right-hand words and column heads are painted (214-296): nothing at all.
- The keys work (392-410): it takes the focus when shown (57), Up and Down light a row, Left and Right change column, Enter or Space picks, Escape closes. Narrator says none of it.
- Every list goes through it: a card's type list (`Rack.cpp` 2827-2843), a file's list (2986-2999), the learn menus (`PanelEditor.cpp` 29-36), a tab's layer menu (`Editor.cpp` 395-436), the Matrix's Source, Scaled by and Curve (`Matrix.cpp` 1285), the controller presets (`Controller.cpp` 421-440).
- JUCE's own `PopupMenu`, which the panel left for this look, has a popup menu role and a menu item per row (`juce_PopupMenu.cpp` 238, 1427).

## Preferences

- Not a dialog and not modal (`Prefs.cpp` 377-445): its plate is an unnamed Custom element; the panel's elements stay in the tree beside it, and the Play strip's come first in the order (same top).
- The focus does not move into it; none of its buttons takes keyboard focus. Escape closes it.
- Its buttons are named by their caps' words alone (98-127): "Off" three times, "On" twice, "25", "Auto", "Soft", "Graphite"; "×" for close (58).
  - The row labels ("Keyboard size", "Multicore", "Theme", "Knob value arcs", "MCP server") are painted (302): the context is lost.
  - Which choice is lit is not a state.
- The lines under the rows and the CPU lines (129-153, 65-68): static text; fine.
- The title "Preferences", the version and "CPU" are painted (295-312).

## The controller card

- As Preferences: no dialog role, no focus moved in, buttons named by their words ("Load", "Start…", "On", "Off", "Remove all mappings…", "×"); On and Off without the row label or a state (`Controller.cpp` 155-200).
- The controller list (`ControllerDrop`, 139-149): no handler, so a Custom element named "Controller presets" with no press action: Narrator cannot open it (196-197).
- Painted only: the title, the row labels, the status, each controller's note (334-379).
- The guided setup is painted only (381-419): "Step 3 of 16", the control to move, how, "Current: CC 21 ch 1", "Waiting for input…" and what was heard. Back, Skip and Done are buttons. A blind player hears the buttons and none of the instructions.

## Parts with nothing at all

- Painted into a kept image, with no element:
  - The glass's picture of the chains and effects to Out; the meter's clip lamp and its level.
  - The sound list's cursor and playing marks, its rows' engine boxes, the word "INTO".
  - Solo and Muted on the tabs.
  - A card's type name and slot code as words, "N more", Own arp's words, the pin's state, the controller's knob numbers and outline, the rings of what moves a knob, the idle look.
  - The modulator row's source name, its sentence and what it moves; the step bars' numbers and slide marks.
  - The knob's box: its header, its sources' names, "built in", its empty sentence.
  - The source strip's label and its chosen and used marks.
  - The Matrix's group heads, the words in its Source, Scaled by and Curve cells, the grid's labels, its legend, its empty squares.
  - Every menu's rows, ticks and heads.
  - Preferences' title, row labels and "CPU"; the controller card's title, labels, status, notes and every guided-setup line.
  - The line over the player's keyboard range on the keys.
- Elements with no name and no value (unnamed Custom): the board and every section, the meter, a card's little screen, the modulator's picture, the knob's box amounts, the Matrix's list and grid holders, "Master effects", the open menu.
- Nameless buttons (help text only): a card's arrow, type, "N more", Own arp, pin, knob and bar names; the unfolded card's head; the box's Close, "Show in the matrix", Reset and Remove; the row labels; the modulator's fold and line; the Matrix's Source, Scaled by and Curve.
- Nameless sliders with no value: the sixteen step bars.

## What the keyboard cannot reach

- Tab reaches only: the editor itself, the 15 Play strip knobs, the search field (lid closed), the knobs of the rack, the effects row, the unfolded card and the modulator row (lid open), the Matrix amounts in view, a typing box, an open menu.
- Not on the Tab path: every button (Previous, Next, Prefs, Panic, the lid, the tabs, By room, By kind, Into A and B, the list rows, the keys' fold, the row labels, every card part, the chips, List and Grid, the Matrix's cells, folds and lenses), Balance, Detune and Spread, the compact bars, the step bars, Pitch and Mod, the keys, the choosers, the knob's box, everything in Preferences and the controller card.
- No control answers the arrow keys, Page keys, Home, End or Delete; they go to the sound list instead.
- No key opens a context menu: no Shift+F10 or Menu key for MIDI learn or the layer menu.
- Mouse only, with no other way: making a routing (a chip dragged onto a knob, a double click on an empty grid square), a step's slide, the keys, scrolling the Matrix, opening the knob's box.
- No key moves between the panel's parts (the Play strip, the list, the tabs, the rows, the Matrix).

## What to build

Ordered by how much it gives a blind player, with what each takes in JUCE.

- The menu heard and worked.
  - Every type, file, learn, layer, Matrix and controller choice goes through it.
  - JUCE: give `Menu` the `popupMenu` role and a child component per row with the `menuItem` role, a `press` action and a checkable, checked state for ticks; move accessibility focus to the lit row (`getAccessibilityHandler()->grabFocus()`) as the keys move; name the menu by its head.
  - Or JUCE's own `PopupMenu` with the panel's look, which is accessible as it stands; a pick for the user, since D402 chose the panel's own.
- Every control on the keyboard.
  - JUCE: `setWantsKeyboardFocus(true)` on the buttons, tabs, rows, chips, bars, step bars, settings, strips and links; Space and Enter press (a shared key handler in `CapButton` and the spots); `setFocusContainerType(keyboardFocusContainer)` on each section so Tab walks one part and a key moves between parts (Surge XT uses Alt+comma and Alt+period).
  - Knobs, bars, amounts, settings and strips: Up and Down by a step, Shift for fine, Page keys by a tenth, Home and End to the ends, Delete to reset, Enter to type (Surge XT's set); keys a control uses must not fall through to the sound list.
  - Shift+F10 and the Menu key for the learn menu and the layer menu, and the `showMenu` action with an expandable state so UI Automation offers it.
- A name on every element, and the context with it.
  - JUCE: `setTitle` on every `RackSpot`, link, menu cell, row label, fold, step bar ("Step 5") and the box's amounts and Remove; real names for "‹", "›" and "×"; Prefs' and the controller card's buttons named with their row ("Multicore: Auto").
  - Context: each card, row and section a focus container with a title ("A · P2 Ladder"), so Narrator says the card when the focus enters it; or the place in the knob's title.
  - The unnamed holders and pictures `setAccessible(false)`, or named; the glass and the modulator's picture named by the words the MCP already has (`PlayStrip::pictureSays`, the sections' `says()`).
- States and values.
  - Lit choices (By room and By kind, Into A and B, List and Grid, Prefs' choices, the driver's On and Off): the `radioButton` role, or `toggleButton`, with a checked state.
  - Tabs: selected; Own arp, the pin, a step's slide: checkable; the lid, the folds, the keys' fold: expanded or collapsed.
  - Values with a range (`AccessibilityValueInterface` with `getRange`) on the knobs, bars, amounts, step bars and lenses, so RangeValue is there; compact bars settable; the meter as a progress bar with its level.
  - A list item's selected state on the cursor's row and the Matrix's selected row; the rows inside an element with the `list` role.
- Things said when they happen.
  - JUCE: `AccessibilityHandler::postAnnouncement` for the hint line's notices, a sound loaded (its name), a learn's progress, the guided setup's steps and what it heard, a routing made or removed, undo and redo.
  - The sound list's cursor: the focus on the cursor's row, or an announcement of its name.
- Preferences and the controller card as dialogs.
  - JUCE: the `dialogWindow` role, named; the focus moved to the first control on opening and back on closing; the panel behind out of the tree while they show (`setAccessible(false)` on the sections, or a modal state).
  - The controller list given a press action; the guided setup's lines given elements.
- A way to make a routing without dragging.
  - An item in a knob's context menu ("Modulate with…", the sources), or an "Add routing" in the Matrix with source and destination chosen from menus.
- A check that sees the gaps.
  - `tools/uia-check.ps1` lists only Slider, Button, ListItem and Edit with a name (18): it hides every Custom and every nameless element. Extend it to count unnamed elements and list every control type, and give it a pass or fail for package 12.

## What only a run with Narrator can tell

- How Narrator walks a flat list of some hundreds of elements with unnamed Custom ones between them, and whether it skips them.
- Whether Narrator's own setting reads the help text here, and how it sounds at the default verbosity.
- Whether a name changed without an event (the sound's name, the hint line) is said again when the focus comes back.
- Whether the knobs' value events, raised by automation and controllers too, make Narrator talk over the music, or only for the focused knob.
- Whether UI Automation's highlight rectangles match the board as scaled by its transform, at 100 % to 200 %.
- Which hosts let the keys reach the panel: Ableton Live 12 (it lists some third-party plug-ins as not working with screen readers), REAPER with OSARA (F6 into the plugin window, the keyboard passed through), Bitwig, FL Studio, Cubase; and VoiceOver on the Mac, where `showMenu` does reach the reader.
- What `tools/uia-check.ps1` prints today; it must not be run while another session uses the app's window.

## Sources

- JUCE's accessibility page: https://raw.githubusercontent.com/juce-framework/JUCE/master/docs/Accessibility.md
- JUCE 9.0.5's source in `external/JUCE/modules/juce_gui_basics`: `components/juce_Component.cpp` (3330-3399), `accessibility/juce_AccessibilityHandler.cpp` (`getChildren`), `native/accessibility/juce_AccessibilityElement_windows.cpp` (106-147, 231-348, 360-420, 647-656), `detail/juce_FocusHelpers.h`, `windows/juce_ComponentPeer.cpp` (242-247), `menus/juce_PopupMenu.cpp` (238, 1427).
- JUCE forum, a JUCE plugin silent in REAPER (keyboard focus, arrow keys on sliders, F6 in REAPER, scan mode): https://forum.juce.com/t/accessibility-functionality-not-working-in-repear/51066
- JUCE forum, custom-painted controls as components, the table cells as components: https://forum.juce.com/t/simple-way-to-set-a-custom-components-accessibility-so-that-it-can-be-navigated-to-with-tab-key/58502 and https://forum.juce.com/t/juce-accessibility-on-develop/45142?page=10
- Microsoft, the slider control type: https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportslidercontroltype
- Microsoft, the RangeValue pattern: https://learn.microsoft.com/en-gb/windows/win32/winauto/uiauto-implementingrangevalue
- Microsoft, Narrator's settings (advanced detail like help text): https://support.microsoft.com/en-us/help/22818/windows-10-narrator-customizing
- Microsoft, Narrator reading commands (read item advanced): https://support.microsoft.com/en-us/help/22799
- Surge XT's accessibility page, a JUCE synth made for screen readers (keys for sliders, Shift+F10, groups, announcements, REAPER): https://surge-synthesizer.github.io/accessibility
- Ableton Live 12, accessibility and keyboard navigation (some third-party plug-ins not supported): https://www.ableton.com/en/live-manual/12/accessibility-and-keyboard-navigation and https://help.ableton.com/hc/en-us/articles/11762577169948
- OSARA, REAPER's screen reader extension: https://osara.reaperaccessibility.com/
- KVR, the proposed Music Accessibility Standard (a screen reader user does what a mouse user does; Surge XT and OSARA's parameter list as examples): https://www.kvraudio.com/forum/viewtopic.php?p=8533830
- MIDI Association forum, a blind user on plugins without keyboard navigation: https://midi.org/community/midi-specifications/accessibile-audio-plugins-vst-auaxx
