# WP12, the keyboard and screen readers

Nothing in this paper is built yet.
It follows WP11 (the right-click menus, locks, pages of 8, the setup card) and starts once package 11 is committed.
It builds on `WP12-screen-reader-check.md` (the panel read at 189777e: what Narrator hears and what is missing), which
is not repeated here, and covers what packages 9 and 10 added since.
It is decided in D375 (the plan, WP12 "everything reachable"), D376 (the Mac waits), D402 (the panel's own menus),
D443 (every new part reaches the MCP), D447 and D448 (package 11) and D449 (no questions: the writer decides, and lists
each call under "Decided by the writer" with what was not taken).
Where something is not decided here, build the plainest thing that works, mark it "GAP (WP12 question)" and list it in
the report.

## What it is for

A player who uses no mouse, or who cannot see the screen, plays and edits CoolSynth.
- Every control is reached by the keys, in an order that follows the panel, and works from the keys.
- Narrator (Windows) hears a name, a role, a value and a state on every control, through JUCE's accessibility
  handlers and UI Automation; nothing chosen here shuts VoiceOver out when the Mac comes back (D376).
- What the panel shows a player on purpose (a notice, a sound loaded, a learn's progress) is said once; what only
  moves (meters, rings, live dots, hover hints) is not.
- A routing is made and its amount set without dragging.

Judged by: from the window's first key press, Tab, F6 and the keys reach and work every control of every face, menu
and card; the handlers' tests find no element without a name or role; a scripted session's announcements are exactly
the list below.

## The measures

- The focus mark, taken from the kit's own outline of the card a controller's knobs follow (D406, `Rack.cpp` 73-75 and
  1169-1180: 2 wide, 1 outside the edge):
  - a line 2 px wide, its inner edge 1 px outside the control's own outline, corner radius the outline's own plus 3;
  - in the skin's `number` colour (the amber of the values: #e8a15c on graphite, #9a4a06 on silver), so it is never
    taken for D406's outline, which is in the lettering's ink;
  - measured contrast of `number` against every ground it lies on (WCAG's 3:1 for a focus mark, SC 1.4.11 and 2.4.13):
    graphite panel 6.89, plate 7.86, strip 7.51, screen 8.90, cap top 4.92; silver panel 3.65, plate 4.91, strip 4.37,
    screen and glass 3.08, cap top 6.05;
  - where the next control is nearer than 4 px (rows of a list or menu, the step bars, the Matrix's cells), the same
    line inside the control's area, inset 1 px, so it never covers a neighbour;
  - a knob's outline is its dial box with the tick marks (`Knob::box()`), not its name and value; a cap's is its body;
    a chip's, a bar's, a row's their plate.
- The mark shows only when the focus came by a key (Tab, F6, an arrow, a menu or box closing back to its opener); any
  mouse press hides it until the next key. A knob still takes the focus on a click, as built, without the mark.
- Key steps, from the plan's own "wheel or key steps" (`INTERFACE_PLAN.md`, defaults) and `Knob::wheelStep`:
  - an arrow moves a setting by 1/50 of its travel (the wheel's notch), Shift by 1/500;
  - Page Up and Page Down by 1/10; Home and End to the minimum and maximum;
  - a choice (a setting with stops) moves one stop per arrow, Shift alike, a tenth of its stops per Page key (at
    least one);
  - an amount (the knob's box, the Matrix) moves 1 % per arrow, 0.1 % with Shift, 10 % per Page key, -100 % and
    +100 % on Home and End;
  - steps within 300 ms on one setting are one undo step (`InterfaceModel::nudge`, as the wheel).
- The words a player also sees, measured against their room:
  - `Modulate with ›`, the knob menu's one new row: 13 characters in the row's own font, shorter than the menu's
    `Lock through sound changes` (26) and `MIDI controller setup…` (22), so D448's 234 wide knob menu keeps its width;
  - its submenu holds the source strip's names; the longest, `Global LFO 2` and `Rel Velocity` (12), are shorter
    than the knob menu's rows; the macros by their own names, as the strip and the macro row print them; the
    submenu sizes itself as every kit menu does;
  - `Slide`, the step bar's one-row menu;
  - the hint line shows nothing new: it follows the keys' focus with the words it already shows for the mouse.
  - Everything else this paper words is heard, not shown, and has no room to keep.

## Found out by the writer (2026-12-06, from the code at a5e22e9 and JUCE 9.0.5's source)

What packages 9 and 10 added, as Narrator and the keys find it now:
- The browser (`Browser.cpp`) is an unnamed layer over the window (1948) with an unnamed plate (521); its rows
  (`TableRow` 419), filter rows (308) and columns (334) have no handler; the cursor, the stars lit, the engine pills,
  every column head and label are painted (1330-1371, 1745-1791); only the rows in view exist (1802-1808).
  - Its spots (255) are nameless buttons: a row's ▶ or ■, its five stars, its menu spot, the foot's play and stars.
  - It opens with the focus on itself (2002), takes Escape, Return, Up, Down and Ctrl+F (2078-2105), no other key.
  - Its row menu (1084-1150) is the panel's `Menu`: "Load into layer A", "Load into layer B", "Rename…", "Delete…",
    "Show in folder"; no key opens it.
- Save sound (`SaveSound.cpp`): an unnamed layer and plate; the Kind drop is a combo box with no name and no value
  (157-161); "SAVE SOUND", "SOUND NAME", "KIND" and the Replace question are painted (276-302).
- The small boxes (`SmallBox.cpp`): Rename, Replace, Delete; the box unnamed; "NAME ALREADY IN USE", the sound's name
  and the question painted (373-393).
- The Arp and Chord box (`ArpBox.cpp`): the switch is titled only "On" or "Off" (183, 368), Latch, New Patterns and
  Learn carry no "Arp" or "Chord"; "more" is a nameless button; the 16 knobs are titled by their whole names (347);
  the heads "ARP" and "CHORD" are painted (485, 493).
- The glass (`PlayStrip.cpp`): up to 32 `BlockView` buttons titled "A G1 VA", "Master F2 Reverb" (1156), no focus;
  `LetterSpot` and the meter nameless; `pictureSays()` (1220-1256) words the picture for the MCP only.
- The new caps: "Arp" and "Revert"; the sound's name is now a button that opens the browser (525).
- `MacroName` (423-439), a macro's drag grip: no handler, no title, mouse only.
- The drag (`Drag.h`, `Rack.cpp` 4186-4331): a routing is made by `ModRoutings::add` at 25 % (4310) and the knob's
  box opens beside the knob (4327); only the MCP's `drag` tool (`PanelEditor::dragForMcp`) does it without a mouse.
  - A ring's amount is set by dragging the ring (`Knob.cpp` 374-388) or through the MCP; no key reaches it.
  - The ring parts (`KnobMark`, `Rack.cpp` 3527) are nameless children of the knob.
- The knob's box (`Rack.cpp` 2471-2895): `BoxAmount` has no handler and no value; the links and Remove are nameless
  buttons; Escape does not close it (`closeCards` has no branch for it); opening it moves no focus.

Still true from the check at 189777e, nothing having changed it:
- No class sets an accessible state (checkable, checked, selected, expandable); nothing calls `setFocusContainerType`,
  `setExplicitFocusOrder` or `postAnnouncement`; nothing paints a focus mark; every text field's focused outline is
  transparent.
- Only knobs, text fields, the Matrix's amounts, the open menu and the boxes take keyboard focus; the knob takes
  Return only (`Knob.cpp` 460-468); its value is text only, so there is no RangeValue.
- The editor's list keys (`PanelEditor.cpp` 340-350) act whatever holds the focus: Up on a focused knob moves the
  sound list.
- No key opens a context menu; package 11 adds Shift+F10 and the Menu key on the control under the pointer (D447).

From JUCE 9.0.5's source (`external/JUCE/modules/juce_gui_basics`), which shapes the choices below:
- `AccessibilityHandler::postAnnouncement` on Windows speaks through its own SAPI voice (`ISpVoice`,
  `native/accessibility/juce_Accessibility_windows.cpp` 298-341), not through Narrator: a second voice, its own rate,
  over Narrator's. On the Mac it posts VoiceOver's own announcement request (`juce_Accessibility_mac.mm` 913-940).
- `Component::getAccessibilityHandler()` returns nothing without a window (`juce_Component.cpp` 3377), and no test
  here puts the editor on the desktop; but `createAccessibilityHandler()` is public (`juce_Component.h` 2652) and
  works without one: a test reads every handler's title, role, state, value and actions directly.
- Tab: a key no component takes goes up the parents, and Tab then moves to the next component that wants the focus
  (`windows/juce_ComponentPeer.cpp` 219-248); the order is explicit order, then top, then left, depth first
  (`detail/juce_FocusHelpers.h` 42-89). Only a `keyboardFocusContainer` stops Tab
  (`keyboard/juce_KeyboardFocusTraverser.cpp` 50, 89); a plain `focusContainer` groups for the screen reader only
  (`components/juce_FocusTraverser.cpp` 51).
- The accessibility tree is flat down to the next focus container (`accessibility/juce_AccessibilityHandler.cpp`
  198-274); a hidden component and its children are left out; an `ignored` container shows only its first child.
- There is no tab role and no position in a set ("3 of 12") anywhere in JUCE's accessibility code
  (`enums/juce_AccessibilityRole.h`; `native/accessibility/juce_AccessibilityElement_windows.cpp` 106-148).
- A radio button gets SelectionItem from its checked state; a checkable state with a press gets Toggle; an expandable
  state with `showMenu` gets ExpandCollapse, but Expand and Collapse both call `showMenu` and no ExpandCollapse change
  is ever raised (`juce_UIAExpandCollapseProvider_windows.h` 46-86).
- `valueChanged` raises RangeValue's value for a slider and Value's text for every other role, focused or not
  (`juce_Accessibility_windows.cpp` 252-276); `setTitle` raises nothing by itself (`juce_Component.cpp` 3330).
- A component's enabled state is UI Automation's IsEnabled and VoiceOver's enabled (`juce_AccessibilityElement_windows.cpp`
  395, `juce_Accessibility_mac.mm` 75-78).
- JUCE's own `FocusOutline` adds an extra component that is not taken out of the tree (`misc/juce_FocusOutline.cpp`
  39-60): the panel draws its own mark instead.
- JUCE's `PopupMenu` is the model for a heard menu: one component per row, role `menuItem`, ticks checkable and
  checked, the lit row given the accessibility focus with `grabFocus()` as the keys move while the keyboard focus
  stays on the menu (`menus/juce_PopupMenu.cpp` 197-304, 655-751, 1324-1440).

Could not be found without Narrator, a host or a screen: see "Left for a run with Narrator" under "Not in this
package".

## Found out, by the builder

Bundle 1, the focus and its mark:
- `AccessTree` and `KeyRouter` live in `src/plugin/panel/`, not `tests/support/`: the MCP's `keys` tool and `FOCUS:` line
  use them, and the MCP is part of the app.
- Tab and F6 are the editor's own keys over `Board::regions()`, the paper's order kept as lists, not JUCE's traverser:
  with no window `grabKeyboardFocus` does nothing, and one path for the app and the tests keeps them alike.
  - Tab and Shift+Tab wrap round the whole panel; JUCE's `KeyboardFocusTraverser` does not wrap.
- The mark on a small knob (18 px, 2 px from the next) sits inside its dial box, as the paper's "nearer than 4 px" says;
  on every other kind it is outside. Pictures: `panel-focus-{cap,macro,glass,card-knob,small-knob}[-silver].png`.
- A press on a knob still gives it the focus without the mark; the next key shows it.
- The focus after its control goes (`nearestAfterLoss`) comes with the regions, in bundle 3.

Bundle 2, every setting from the keys:
- `SettingValue.h` holds the steps (`keyStep`), the one value interface and the value event rule; every setting kind
  uses them: the knob, the compact bar, the box's and the Matrix's amounts, a step bar, Balance, Detune, Spread,
  Pitch and Mod.
- A value event is raised once, after a change the player made (keys, mouse, typing, UI Automation, the MCP's
  click); a host, a controller, a sound load or an undo raises none. Counted on each control for the tests.
- A turn of its own (Volume) steps through its own travel; its arrows are not joined into one undo step, each is one.
- Pitch stays where the keys put it until Delete or the focus leaves it, then springs back, as on letting go.
- A step bar's mark is inside its plate (the next bar 3 px away); a compact bar's outside (4 px apart).
- The arrows on a focused knob no longer move the sound list: the list's keys act from the editor only (bundle 1).

Bundle 3, regions, names, roles and states:
- The Play strip is one section, so the screen reader hears it as one group, `Play strip`; the keys' regions split it
  into Top bar, Picture, Macros and Global by the controls' names in the map. Narrator's own region keys therefore see
  one region where F6 sees four.
- `Focus.h` holds the state handlers: `switchHandler`, `foldHandler`, `radioHandler`, each a `StateHandler` whose
  checked or expanded state is read when asked, so nothing has to raise a state event.
- `CapButton` has a kind (button, switch, fold, choice) and `speakAs` for a name its lettering cannot give (`‹`, the
  On/Off cap heard as `Arp`); a card's spots have the same kinds and a chooser for Type.
- The tabs and the chips are roving radio groups: only the chosen one takes Tab, the arrows choose and move the focus.
  Sort, Load into, Show and the Preferences rows come with their dialogs in bundle 5.
- The sound list's row menu spots, the play keys, the drag layer, the lettering spots and a card's little screen are
  left out of the tree; the arp plate's ground and the Matrix's two holders are ignored, their children kept.
- When the focused control goes (its card compact, its row folded, its tab changed), the focus moves to the control now
  in its place in the same region, or that region's last; with the region gone it stays where JUCE leaves it.
- The knob's description holds the idle reason and `Locked`; `Modulated by…` and the controller's number came after
  the package (below).
- MCP: `read_access` prints the tree of the panel or of one named part.

Bundle 4, menus and lists:
- The menu's MCP spots became its screen reader parts: the plate a `popupMenu` named by its head, each row a
  `menuItem` inside it, a submenu a popup menu of its own named by its row. They are pooled, so a row is never deleted
  inside its own click.
- JUCE 9.0.5's `FocusTraverser` keeps disabled components (`SkipDisabledComponents::no` by default), so a dim row is a
  disabled item that Narrator still finds and reads as unavailable.
- The keys reach dim rows; a dim row lit by the keys gets the wash, which the mouse never gave it.
  Home, End, a typed letter and Tab are new; Tab closes the menu with nothing picked.
- A menu takes the keys' focus when it opens and gives it back to where it was before the pick acts, so what the pick
  opens can take it on. It does not take it back when the window has lost the keys to another.
- Opened by the keys, a menu lights the current choice or the first row at once; opened by the mouse, nothing is lit.
- Shift+F10 and the Menu key open the focused control's menu: its own `showMenu` (a knob, a sound row, a step), else
  a right click at its middle (a card's head, a tab). A list row without a menu has none: the right click there goes
  back a level. With the editor's own focus, the pointer's rule of package 11 stays.
- The sound list's rows sit in a `list` named with its count (`Main Stage, 14 sounds`). Only the cursor's row takes
  Tab; the list's keys work on it and the focus follows the cursor as the rows are made anew. Page keys move by the 5
  rows in view (the editor's own Page keys still move by 5).
- A step has a menu with Slide (`modrow.step.N.menu`); the controller list is a chooser on the keys.
- Not done here: the Matrix's list and grid as lists, the browser's list and filter columns (with the dialogs, bundle 5),
  each menu column as a group named by its head.

Bundle 5, dialogs, the knob's box, modulation from the keys, what is said:
- JUCE's `postAnnouncement` speaks through SAPI on Windows (`juce_Accessibility_windows.cpp`), not through Narrator, so
  `panel::Announcer` raises its own UI Automation notification on a hidden 1 by 1 child window, as Microsoft's WinForms
  example does. JUCE's call stays for the Mac. Every line is kept, the last 32; read_screen prints the last eight.
- No `Announcer::Recorder`: the announcer keeps its lines in every case, and the tests read those.
- A sound loaded is said only when a key or a click came in the last 2 s, so the host's program change, a project and
  the window opening say nothing; the focused row's own name stops it too.
- The board watches the dialogs on each frame: a new one gets the focus unless it took it itself (Save sound's field,
  the browser), the sections leave the screen reader's tree while it shows, and closing hands the focus back to what
  held it before, a dialog under it included.
- The browser keeps the keys itself, as built: its list is painted, not rows of components, so its cursor row is not
  an element yet (TODO 56).
- The knob's box is a `dialogWindow` and a keyboard focus container; Tab stays inside while the focus is in it, F6
  still leaves. A click on a knob's name opens it without moving the focus; from the keys it takes the focus.
- `Rack::modulateWith` is the drop's path from the target on; the drop and the menu both call it.
- `Modulate with ›` groups the sources with rules between, not columns with heads: a submenu has no columns. With the
  layer's slots full, a dim first row carries the notice's words above the dim sources.
- Preferences' choices are radio buttons, each with its row's name as its description; the rows are not groups yet.
- Not done here: the painted lines of the dialogs as text elements (the guided setup's step, `Current:`, `Waiting for
  input…`, Save sound's warning), the search count, the controller's page line and the guided setup's lines as
  announcements, `Layer B: Supersaw` for a sound loaded into one layer.

After package 12, the lists (TODO 56):
- The browser's rows are its list items: the pooled row components that already take the clicks got the handlers,
  so nothing new lies over them and the row-click path (D358) is the same. The table is a `list` named with its count
  (`138 sounds`, `No sounds found`); only the cursor's row takes Tab, the arrows, Page keys, Home, End and typed letters
  move it and the focus follows. The browser opens with the focus on that row.
- Each filter column is a `list` named by its head; its chosen row is its one stop and moving chooses. Each column's
  `All` row is now lit from the start, as the drawing has it, not only after a click.
- The Matrix's list is a `list` named `N routings`, each row a list item named `Warmth → A · P2 Ladder · Cutoff`,
  described `Layer A, 5 of 24`. Only the selected row takes Tab, then its Source, amount, Scaled by, Curve, Remove;
  the arrows select and move. The grid is a `group`, its lenses named with their amounts; one lens takes Tab and
  the arrows go to the nearest lens that way.
- A knob's description adds `Modulated by LFO 1 25 %, Env 2 -10 %` (three named, the rest counted) and
  `Controller knob 3`.
- Said now: a search's count when the typing rests (600 ms), `Knobs: A · P2 Ladder, page 2 of 3` when a controller's
  knobs move, `Layer B: Basic Saw` for a sound loaded into one layer beside the other's.

After package 12, the dialogs and the folds (TODO 56):
- Preferences' and the controller card's rows are `group`s named by their labels (`Velocity curve`, `Status`), each
  holding its choices and its words. A group for the screen reader only: Tab and the clicks go as before.
- The painted lines are text elements: the guided setup's step, place, what to move, `Current:` and what was heard;
  Save sound's `Name already in use` and Replace's question; the Delete box's sound name and the Replace box's
  question.
- Said: the guided setup's step (`Step 4 of 17. Knob 1: Turn the knob…`) and what it heard; a fold the player opened
  or closed (`Keys hidden`, `Effects row open`, `Modulators closed`, `A · P2 Ladder more settings open`), never one a
  sound or a project restored; a refused paste as important.
- A menu's columns with heads are `group`s named by them (the Matrix's Source menu: `Macros`, `Envelopes`, `LFOs and
  random`, `Playing`); a menu without heads keeps its rows on the plate.
- The scripted session above is one test ("Panel: the scripted session"). A sound the list's cursor loads is not
  said, its notice included (`Supersaw uses both layers`): its focused row says it, and the notice still shows.
- With the lid open, Up, Down, the Page keys, Home, End, Enter, Escape and Backspace at the editor itself do nothing
  now; they turned the old screen's hidden main knob (TODO 55, "Panel: the open lid's list keys").

## The focus order and the regions

Tab and Shift+Tab walk every control in reading order, across regions; F6 and Shift+F6 jump to the next and the
previous region's first control; Ctrl+Tab and Ctrl+Shift+Tab step the lid's tabs. A dialog keeps Tab inside it.
- A region is a component set to `focusContainer` (the screen reader's group, which does not stop Tab), role `group`,
  titled with the region's name, given an explicit focus order (`setExplicitFocusOrder`) in the order below.
- A dialog, a menu and the knob's box are `keyboardFocusContainer`s: Tab wraps inside them.
- A composite (a radio group, a list, the tabs, a menu, the Matrix's grid) is one Tab stop: Tab lands on its chosen
  item, the arrows move inside it (APG's roving focus).
- A mouse click gives the focus as built: to a knob, a text field, an amount; anything else hands the keys to the
  editor (`Board::mouseDown`, `keepsKeys`). Only the keys put the focus on a button, a row or a chip.
- From the editor itself (the focus after a click on the ground), Tab goes to the first control of the first region.

The regions, lid closed:
- `Top bar`: Previous sound, the sound's name, Next sound, Revert (while shown), CPU, Arp, Panic, Preferences, Lid.
- `Picture`: the glass's blocks, left to right, layer A's row, then layer B's, then the master's.
- `Macros`: macros 1 to 8.
- `Global`: Glide, Brightness, Space, Layer A volume, Layer B volume, Effects volume, Volume.
- `Sound list`: the search field, the `Sort` radio group (By room, By kind), the `Load into` radio group (Layer A,
  Layer B), the list.
- `Arp` and, inside it, `Chord`: the switch, Latch, New Patterns, more, the arp's knobs; then Chord's knobs and Learn.
- `Keys`: the keys' fold, Pitch, Mod.

Lid open, a layer's tab:
- `Top bar`, `Picture`, `Macros`, `Global` as above.
- `Tabs`: the tabs (one stop), Balance, Detune, Spread, the other layer's box.
- `Sources` and `Filters`: the row's label (Compact all), then each card left to right.
- Each card a region of its own, titled by its place (`A · P2 Ladder`; an empty one `A · G2, empty`): its type, its
  compact switch, Own arp, the pin, its knobs or bars or choosers in reading order, "N more".
- `Effects`, then `Master effects`: the row's fold, then each card as above.
- `Modulation sources`: the chips (one stop, a radio group: the chosen chip is the one the modulator row shows).
- The modulator row, titled by its source (`LFO 1`): its fold, its knobs, its step bars.
- `Keys`.
- F6 steps: Top bar, Picture, Macros, Global, Tabs, Sources, Filters, Effects, Master effects, Modulation sources, the
  modulator row, Keys; a card is reached by Tab inside its row.

Lid open, the Matrix: `Top bar`, `Picture`, `Macros`, `Global`, `Tabs`, `Matrix` (the `View` radio group of List and
Grid, the list or the grid, the fixed rows' fold), `Keys`.

Over the panel, each a dialog that takes the focus when it opens and gives it back to its opener when it closes:
- `Preferences` (opener: the Preferences cap), first: its first row's chosen button.
- `MIDI controller setup` (opener: Preferences' row), first: the controller list.
- `Sound browser` (opener: the sound's name; for a card's sample, `Samples for A · G1`, opener: the card's sample),
  first: the list's cursor row; then the search field, the `Show` radio group (Sounds, My sounds, Samples), the
  filter columns (each a list), the `Load into` group, the foot.
- `Save sound`, first: the name field, as built.
- The small boxes `Rename sound`, `Replace sound`, `Delete sound`, first: the field (Rename) or the main button, as
  built.
- The knob's box, titled by the knob's place (`A · P2 Ladder · Cutoff`), not modal (a click outside closes it, as
  built), Tab kept inside while the focus is in it; first: the first routing's amount, or Close when it has none.
- A menu, titled by its head; the focus stays on the menu, the lit row is heard.
- While a modal dialog shows (all of them but the knob's box and a menu), the board's sections are
  `setAccessible(false)` and given back on closing, so Narrator's scan mode finds only the dialog.

When the focused control goes (a card folds, a tab changes, a row scrolls away, a card's type changes), the focus goes
to the nearest control that stays in its region, else the region's first, never to the window's first: through
`panel::focus::moveTo`, not JUCE's fallback (`juce_Component.cpp` 3052-3058, which picks the container's first).

## Keys, by kind of control

Keys a focused control does not use go up to the editor, which acts only on Ctrl+Z, Ctrl+Y, Ctrl+F, F6, Ctrl+Tab and
Escape from a control; the sound list's keys (Up, Down, Page keys, Home, End, Return, Backspace) act from the editor
itself only, so a key is never taken from one control by another. Every other key goes back to the host (Space for
the DAW's transport among them).

- A knob, a compact bar, Balance, Detune, Spread, Pitch, Mod, a step bar:
  - Up and Right raise, Down and Left lower, by the steps under "The measures"; Shift for fine; Page Up and Page Down;
    Home the minimum, End the maximum;
  - Delete resets to the default (the same as a double-click; Pitch and Mod to their rest);
  - Return opens the typing box where the knob has one (as built; a small knob has none); in the box Return sets,
    Escape closes, both give the focus back to the knob;
  - Shift+F10 and the Menu key open its menu (package 11's knob menu; a step bar's `Slide`).
- An amount (the knob's box, the Matrix's list): the same keys with the amount's steps; Delete sets 0 % (the ring's
  double-click); Return types a value where it has a box (the Matrix's, as built).
- A button: Return and Space press it.
- A switch (Arp, Latch, New Patterns, Chord's Learn, Own arp, the pin, Compact): Return and Space switch it.
- A fold or "more" (the lid, N more, the rows' folds, the keys' fold, the Matrix's fixed rows, the Arp box's more):
  Return and Space open or close it; the focus stays on it.
- A chooser (a card's type, a file or sample, Save sound's Kind, the controller list): Return, Space and Alt+Down open
  its menu with the current row lit.
- A radio group (the tabs, Sort, Load into, View, Show, Preferences' rows, the MiniLab driver, the chips): Left and Up
  to the one before, Right and Down to the one after, wrapping; Home and End to the ends; moving chooses (automatic, as
  the APG's tabs and radio groups: every choice here shows at once). Tab leaves the group.
- A list (the sound list, the browser's list and filter columns, the Matrix's list):
  - Up and Down move the cursor one row, Page Up and Page Down by the rows in view, Home and End to the ends;
    a printable character jumps to the next row starting with it (several typed within 500 ms make one search);
  - the sound list and the browser's list load on moving, as built (D389); Return presses the row (a room opens, a
    sound loads and the browser closes); Backspace goes up one level in the sound list, as built;
  - Shift+F10 and the Menu key open the row's menu (WP10's row menu, the Matrix row's own when it has one);
  - in the Matrix's list, Tab from the row goes into its controls (amount, Source, Scaled by, Curve, Remove), then on.
- The Matrix's grid: the arrows move to the next lens in that direction; Return selects it, as a click.
- A text field: its own keys; in a search field Up and Down move the list's cursor (as built) and the row's name is
  said; Escape ends the search, as built.
- A menu: Up and Down to the row before and after, wrapping, dim rows included (they say "unavailable" and do
  nothing); Home and End; Left and Right to the next column, or, on a row with a submenu, Right opens it with its first
  row lit and Left closes it back to its row; Return and Space pick; a printable character to the next row starting
  with it; Escape closes, Tab closes and moves on. Closing gives the focus back to the menu's opener.
- A dialog: Tab and Shift+Tab wrap inside; Escape cancels and closes, as built (`closeCards`), the focus back to the
  opener; Return takes the main action where the dialog has one (Save, Rename, Delete, Replace), as built.
- Anywhere: F6 and Shift+F6, Ctrl+Tab and Ctrl+Shift+Tab (the tabs, with the lid open), Ctrl+F (the search), Ctrl+Z
  and Ctrl+Y.
- Shift+F10 and the Menu key open the menu of the control with the keyboard focus, beside it; when the editor itself
  holds the focus, the control under the pointer, as package 11 built it (D447).
- Package 11's Ctrl+C and Ctrl+V on a card act on the card that holds the focus (the focus is inside its region),
  else on the card under the pointer.

## What each kind of control is to a screen reader

The name is the setting's or button's own words, whole (`MainKnobs`' `name`, never the printed `lettered`
short name); the region around it carries the place, which Narrator reads when the focus enters it (its default
context level, "Immediate context"). Where no region carries the place (the knob's box, the Matrix's rows, a menu's
head, an announcement), the name says it as package 11's menu head does: `A · P2 Ladder · Cutoff`.
The help text stays the hint line's words (WP11). The description holds what is otherwise only painted.

- A knob (macro, Global, card, small, Arp box, modulator row):
  - role `slider`; name `Cutoff`, `Ratchet Chance`, `Warmth`; a free macro `Macro 6, free`; Global's
    `Glide`, `Brightness`, `Space`, `Layer A volume`, `Layer B volume`, `Effects volume`, `Volume`;
  - value: a full `AccessibilityValueInterface`: the text as shown (`1.20 kHz`, `42%`, `Saw`), the number its
    normalised place (0 to 1), the range 0 to 1 with the arrow's step as its interval, so UI Automation gets both
    Value and RangeValue and VoiceOver steps it as the keys do; read-only while unbound;
  - states: focusable; its menu as the `showMenu` action (VoiceOver's "show menu"; Narrator's by Shift+F10);
  - description, each part only when it applies, in this order: the idle reason (D404, `InterfaceModel::idleReason`'s
    words), `Locked` (package 11), what moves it (`Modulated by LFO 1 25 %, Warmth -10 %`; past three, `and 2 more`),
    the controller's knob on it (`Controller knob 3`, D406's number);
  - its rings, name spot, count spot and `KnobMark`s are left out of the tree: the knob says their words.
- A compact bar (`RackBar`): as a knob, now settable and focusable; a file's bar is a chooser.
- An amount (`BoxAmount`, the Matrix's `AmountBar`): role `slider`; in the box `LFO 1 amount`, in the Matrix the
  row's name; value `25 %` (D450's box words), range -1 to 1.
- Balance, Detune, Spread, Pitch, Mod: as built (ranged), with the keys and focus added.
- A step bar: role `slider`, name `Step 5`, value its words with `, slide` when on; its menu holds `Slide`, ticked.
- A button: role `button`, `press`; names fixed where the glyph stood: `Previous sound`, `Next sound`, `Close`, the
  sound's name as `Sound: Supersaw` (edited: `Sound: Supersaw, edited`), `Remove routing`, `Remove LFO 1` (the box),
  `Show in the Matrix`, `Reset Cutoff`, `CPU 12%`, `Preview` or `Stop preview`, `Rate 3 stars`.
- A switch: role `toggleButton`, checkable, checked when on; `Arp`, `Latch`, `New Patterns`, `Chord learn`,
  `Own arp`, `Compact`, `Compact all` (a row's label), the pin by its hint's words.
- A fold or "more": role `button`, expandable, expanded or collapsed, `showMenu` doing what `press` does, so UI
  Automation offers ExpandCollapse; `Lid`, `4 more settings`, `More arp settings`, `Effects row`, `Modulator row`,
  `Keyboard`, `3 fixed routings`.
- A radio group: role `group`, `focusContainer`, named (`Tabs`, `Sort`, `Load into`, `View`, `Show`, a Preferences
  row's label such as `Multicore`, `MiniLab 3 driver`, `Modulation sources`); each choice role `radioButton`, checked
  when chosen and not checkable (JUCE would add Toggle, which UI Automation forbids on a radio button), named by its
  words (`Layer A`, `Matrix`, `By room`, `Auto`, `LFO 1`); a tab's description `Solo`, `Muted` when they apply;
  a chip's `Used` or `Not used`.
- A chooser: role `comboBox`, expandable and collapsed, `press` and `showMenu` open its menu, a read-only text value
  (`Type`, value `Ladder`; `Sample`, value `Grand Piano`; `Kind`, value `Lead` or `No kind`; `Controller`, value the
  ready profile's name).
- A text field: JUCE's `editableText`, named as built (`Search every sound`, `Search by name`, `Sound name`), the
  typing box `Cutoff value`.
- A list: role `list`, `focusContainer`, named with its count (`Main Stage, 14 sounds`; `214 sounds`; `13 routings`;
  a filter column by its head, `Room`); its rows `listItem`, selectable, the cursor's row selected (the Matrix's:
  the selected routing), `press` as Return.
  - A sound row: name the sound's name; description its kind, room, what it is made with, its rating and `Playing`
    when it is (`Lead, Main Stage, VA and Wavetable, 3 stars`); the stars and the preview are buttons inside the row,
    reached by Narrator's scan mode, not by Tab.
  - A Matrix row: name `Warmth → A · P2 Ladder · Cutoff`; Source, Scaled by and Curve as choosers
    (`Source`, value `Warmth`).
  - A filter row: name its words, selected when chosen.
- A menu: the outer `Menu` (the board-wide catcher) role `ignored` with one child, the plate, role `popupMenu`,
  named by its head (`A · P2 Ladder · Cutoff`); one component per row, role `menuItem`, `press`; a tick or a lit lens
  checkable and checked; a row with a submenu expandable; a dim row disabled (`setEnabled(false)`, UI Automation's
  IsEnabled, read "unavailable"); the right column's words (`Double-click`, `Ctrl+C`) its description; separators,
  heads and column heads not in the tree but each column a `group` named by its head.
- A dialog: role `dialogWindow` (UI Automation's IsDialog), named as under "The focus order"; its painted lines become
  static text elements where they carry meaning: Preferences' and the controller card's row labels as their groups'
  names, the guided setup's `Step 3 of 17`, what to move and how, `Current: CC 21 ch 1`, `Waiting for input…` and what
  was heard, Save sound's `Name already in use` and Replace's question, the small boxes' questions.
- A read-out (room, tempo, voices, the hint line): role `staticText`; the tempo `120 BPM`; the hint line named `Hint`
  with its words as value text, raising nothing as it changes.
- The meter: role `progressBar`, name `Out`, a text value `-6.0 dB peak` (with `, clipped` while the lamp is lit),
  read when asked, raising no event.
- The glass: the `Picture` region's description is `PlayStrip::pictureSays`' words; each block a button named by its
  place and type (`A · G1 VA`, `Master · F2 Reverb`), `press` opening its card as built; the letters left out.
- Left out of the tree (`setAccessible(false)`): every section's own ground, the board, `DragLayer` and its spots,
  `MacroName`, `LetterSpot`, a card's little screen, the modulator's picture, the keyboard's keys (a blind player plays
  from a controller or the DAW), the focus mark, the menu's MCP spots once the rows are real components.
- Painted parts with no component are heard through the control they belong to:
  - rings, live dots, the lock's padlock, the controller's numbers and outline: the knob's description;
  - lamps and lenses: the checked state of their switch or choice;
  - the list's cursor and playing mark: the row's selected state and description;
  - the scopes on the chips and the modulator's picture: not heard (they only move);
  - steps' numbers and slide marks: the step bar's value;
  - the Matrix's group heads: the list's groups (`Layer A, 5 of 24 routings`), the grid's labels as each lens's name
    (`Warmth → Cutoff, 25 %`), its legend and empty squares not heard (a routing is made from the knob's menu).

## Making a routing without a mouse

- The knob menu (package 11) gains `Modulate with ›` after `Enter value…`, on every knob a source can reach.
  - Its submenu lists the sources in the source strip's groups and words, the macros by their names, each column
    headed by its group; a source already on the knob is ticked; a source that cannot reach it is left out.
  - Picking one does what a drop does (`Rack::dropDrag`'s path from `ModRoutings::add` on, 25 %, one undo step "Add
    modulation"), opens the knob's box with the focus on the new routing's amount, and says the drop's own notice
    (`Modulation added: LFO 1 → Cutoff: +25 %`).
  - Picking a ticked one opens the box on its routing. With the layer's 24 slots in use the rows are dim and the
    submenu's head says the notice's words (`Layer A: all 24 mod slots in use`).
- The knob's box from the keys: package 11's `Enter value…`, or the new row; its amounts take the keys; Remove, Show in
  the Matrix, Reset and Close are buttons; Escape closes it (the gap in `closeCards` closed) and gives the focus back to
  the knob.
- The Matrix: a row's amount, Source, Scaled by and Curve from the keys; adding stays with the knob's menu (the grid's
  empty squares stay mouse only).
- Already there and kept: the MCP's `drag` tool and ring amounts.
- Missing until this package, all of it above: no key, menu row or accessibility action made a routing, no amount took
  a key, the box could not be closed by Escape.

## What is said (announcements)

A small `panel::Announcer` says a line through the screen reader:
- on Windows a UI Automation notification event (`UiaRaiseNotificationEvent`, Windows 10 1709 and later) from a
  provider of its own on a 1 by 1 hidden child window of the editor, kind Other, activity `panel.notice`; processing
  MostRecent (a newer line replaces one not yet said), ImportantMostRecent for a refusal or an error; nothing when no
  screen reader listens (`UiaClientsAreListening`);
- on the Mac and elsewhere JUCE's `postAnnouncement` (VoiceOver's own request on the Mac);
- in the tests, a recorder in its place (`Announcer::Recorder`), which every test of this package reads;
- the same text said twice within 1.5 s is said once.

Said:
- every notice the hint line shows (`Board::setNotice`): learned controls, `Loading Grand Piano…`, a sound of both
  layers, a refused project, a routing added or not, the mod slots full, package 11's lock, Copy, Paste, Swap, Reset and
  Clear notices;
- a sound loaded, unless the focus is on its row (which says it): its name, `Supersaw`; into one layer
  `Layer B: Supersaw`; from Previous and Next, the browse knob, a search field's Return, the browser's Return;
- a search's count, 600 ms after the last key: `12 sounds`, `No sounds found`;
- a cursor moved from a search field (the focus stays in the field): the row's name;
- a fold, the lid or "more" pressed: `Lid open`, `Lid closed`, `Effects row open`, `Effects row closed` (JUCE raises
  no ExpandCollapse change);
- undo and redo: `Undo: <the step's name>`, `Redo: <the step's name>`, `Nothing to undo`;
- the controller's knobs moving to another card or page (package 11's pages of 8): `Knobs: A · P2 Ladder, page 2 of 3`;
- the guided setup: each step's lines in one (`Step 3 of 17. Knob 1: turn it. Waiting for input.`), then what was
  heard (`Heard CC 21 ch 1`).

Not said:
- a value change: the focused control's own event says it; a value event is raised only by the focused control and
  only for a change made by the keys, typing, the mouse or UI Automation, never by automation, a controller, a sound
  load or modulation (Microsoft: Narrator speaks only for the element it is on, and an event per step talks over
  everything);
- hover hints, the drag's words while dragging, the hint line's ordinary words;
- the meter, the live dots, rings, scopes, the glass's traces;
- a cursor or a menu row moved with the focus on it (the focus says it);
- a dialog or menu opening (the focus moving in says its name);
- the sound loaded when the window opens, by the host's program change or a project's state.

## What to build, in bundles

Five bundles, each one build, one run of the tests it touches, one commit. Order and what each touches:
- Bundle 1 lays the ground every other bundle uses: the focus helper, the mark, the test helpers.
- Bundles 2 and 3 touch the controls and the regions; bundle 4 the menus and lists, after package 11's menus are in;
  bundle 5 the dialogs, the box and the announcements, which read bundle 3's names.
- Bundle 3's names change what the MCP's `read_screen` prints nowhere (the map is separate), but bundle 4 makes the
  menu's rows real components: re-run `McpServerTests`' menu tests then.
- No bundle touches the processor's state, the engine or a saved format.

### Bundle 1: the focus, its mark, buttons on the keys, the test helpers

- `src/plugin/panel/Focus.h/.cpp`, `coolsynth::panel::focus`:
  - `moveTo(juce::Component&, How)`: `grabKeyboardFocus()` when the component is showing, and in every case records it
    as the focus asked for, so tests (no window, no peer) see where the focus went;
  - `current()`: JUCE's focused component when the editor shows, else the one recorded;
  - `cameByKeys()`: true after a key moved the focus, false after a mouse press;
  - `nearestAfterLoss(region)`: the rule under "The focus order" for a control that goes.
- The focus mark: one component on the board, over the sections and under the menus, `setAccessible(false)`, taking no
  mouse, painted from the focused control's outline (a small `FocusOutline` interface on the controls, default its
  bounds), as "The measures" say; it repaints two rectangles a move.
- Buttons, switches, folds, spots that act, links, the knob box's links: `setWantsKeyboardFocus(true)` with
  `setMouseClickGrabsKeyboardFocus(false)` kept; Return and Space press them, in one shared key handler on
  `CapButton`, `Readout` (with a click), `RackSpot`, `KnobBox::Link`, the browser's, the small box's and the Arp box's
  spots.
- The editor's keys: the sound list's keys act only while the editor itself holds the focus; the hint line follows the
  keys' focus as it follows the mouse (the same words).
- Test helpers in `tests/support/`:
  - `AccessTree`: walks the board as JUCE's `getChildren` does (focus containers through `juce::FocusTraverser`'s
    `getAllComponents`; a candidate's handler from `createAccessibilityHandler()`; dropped when its state is not
    focusable, an ignored or hidden one replaced by its first unignored child: `juce_AccessibilityHandler.cpp` 198-274)
    and prints each element as one line: depth, role, name, value text, range, states, actions, description;
  - `KeyRouter`: sends a key to `focus::current()` and up its parents, Tab and Shift+Tab through
    `KeyboardFocusTraverser` as `ComponentPeer::handleKeyPress` does (219-248), and follows `focus::moveTo`;
  - both used by this package's tests and by the MCP's tools below.
- MCP: `read_screen` gains a `FOCUS:` line (the focused part's map name and its element line); the mark is pictured as
  `focus.mark`; a `keys` tool sends a list of key presses (`["Tab", "Shift+Tab", "F6", "Return", "Shift+F10"]`) through
  `KeyRouter` to the panel, never to the system, optionally starting from a named part (`from`), and answers with the
  focus after each key.
- Tests, group "Panel: keys and focus": every button kind presses on Return and Space and not on other keys; the list's
  keys act from the editor and not from a focused button; the mark's place for each kind; the mark hidden after a mouse
  press; Tab from the editor lands on Previous sound.

### Bundle 2: every setting from the keys

- `Knob`: the keys under "Keys, by kind" (`keyPressed`), Delete to the default, the steps of "The measures" through
  `InterfaceModel::nudge` (one undo step per 300 ms), Return as built; Pitch and Mod and Balance, Detune, Spread the
  same keys, with focus.
- One value interface for every setting (`coolsynth::controls::SettingValue`, an `AccessibilityValueInterface`): text,
  normalised number, range 0 to 1 by the arrow's step, `setValue` and `setValueAsString`; used by the knob, `RackBar`,
  `BoxAmount` (range -1 to 1), the Matrix's `AmountBar`, the step bars, Balance, Detune, Spread, Pitch, Mod.
- `RackBar`, `BoxAmount` and the step bars take the focus and the keys; the typing box is named `<setting> value`.
- The value event rule under "Not said": `Knob::refresh` and the others raise `valueChanged` only for the focused
  control and only after a change by the keys, typing, the mouse or UI Automation (a flag set by those paths, read
  once).
- MCP: no new part; `keys` works them; the tests read values through `AccessTree`.
- Tests, group "Panel: keys and focus" again: each kind's keys and steps (a 0 to 1 knob, a choice of 5 stops, a dB
  knob, an amount, a step bar), Shift's fine step, Home and End, Delete, one undo step for ten quick arrows, the range
  and text through the handler, `setValue` from the handler, no value event from a host's change, one from a key.

### Bundle 3: regions, names, roles and states

- The regions of "The focus order" as `focusContainer`s with titles and explicit orders; the cards as regions titled by
  their place, titles following a type change (`notifyAccessibilityEvent(titleChanged)`).
- F6 and Shift+F6 (to a region's first control through `focus::moveTo`), Ctrl+Tab and Ctrl+Shift+Tab (the tabs).
- Every name, role and state of "What each kind of control is": the nameless spots titled; Previous, Next, `×` and the
  glyphs named; the radio groups, switches, folds and choosers given their roles and states; descriptions for the
  knobs, tabs, chips and glass; the parts listed as left out set `setAccessible(false)`.
- The radio groups take the arrows (one Tab stop each, moving chooses); the chips become a radio group.
- MCP: a `read_access` tool prints `AccessTree`'s lines for the face shown, or for one named part and its children.
- Tests, group "Panel: names for screen readers":
  - for each face (lid closed; Layer A with every slot filled, a compact row, the effects row folded; the Matrix as
    list and as grid; Layer B empty), `AccessTree` finds no element with role `unspecified`, no unnamed element but
    static text with no words, no slider without a range and a text, no button whose name is a glyph;
  - every region named, in the order listed; every name in each card unique within it;
  - Tab and Shift+Tab walk the face's controls in the listed order and back, each control once, nothing left out that
    the map holds as clickable (`UiMap::all` against the walk);
  - F6 visits the regions in order and wraps; Ctrl+Tab steps the tabs;
  - a radio group's checked choice follows the model; a switch's checked state, a fold's expanded state, a tab's
    selected one;
  - a focused card knob whose card folds hands the focus to its row's next control.

### Bundle 4: menus and lists

- `Menu`: the outer catcher `ignored`, the plate a `popupMenu` named by the head; a row component per row (pooled,
  never deleted inside its own click, the MCP spots folded into them), `menuItem`, checked ticks and lenses, dim rows
  disabled and reached by the keys; submenus as package 11 builds them, with Right and Left; typing a letter; on
  opening, the lit row (else the first) given the accessibility focus with `grabFocus()` as JUCE's `PopupMenu` does,
  and again on every move; on closing, the focus back to the opener (the `near` component of `show`, or the row whose
  menu it was).
- Shift+F10 and the Menu key on the focused control (package 11's pointer rule stays for the editor's own focus); the
  menu opens beside the focused control; every control with a menu has the `showMenu` action; the choosers open by
  Return, Space and Alt+Down; the controller list (`ControllerDrop`) gets a handler with `press`; a step bar's menu
  with `Slide`.
- The lists: the sound list, the browser's list and filter columns, the Matrix's list and grid, each a `list` (the
  grid a `group` of lens buttons) named with its count, its rows `listItem`s with the cursor's selected; the keyboard
  focus on the cursor's row (`focus::moveTo` as the cursor moves; a pooled row rebound under the focus raises
  `titleChanged`); the keys of "Keys, by kind"; typing to jump.
  - The rows are direct child components of the `list` component: JUCE's Selection pattern looks only there
    (`juce_UIASelectionProvider_windows.h` 236-246).
- MCP: submenu rows as `<menu>.<row>.<its row>` (`card.A.P2.knob.1.menu.Modulate with.LFO 1` lands in bundle 5); the
  step's `mod.step.5.menu`; the `keys` tool's answers name the lit row.
- Tests, group "Panel: menus and lists by keys": every package 11 menu walked by the keys, its rows' elements,
  checked and dim states, submenu in and out, Escape and Tab back to the opener; Shift+F10 and the Menu key on a
  focused knob, card head, row and tab; a list's cursor moved by each key loads as built and moves the focus; typing a
  letter; Backspace up a level; Page keys by the rows in view; the Matrix's Tab into a row's controls.

### Bundle 5: dialogs, the knob's box, modulation from the keys, what is said

- The dialogs of "The focus order": role, title, `keyboardFocusContainer`, the focus in on opening and back on closing,
  the sections out of the tree while a modal one shows; the guided setup's lines and the painted questions as static
  text elements; the browser opening on its cursor row.
- The knob's box: a non-modal `dialogWindow`, Tab inside, the focus to its first amount or Close, Escape closes it.
- `Modulate with ›` in the knob menu, as "Making a routing without a mouse" says.
- `panel::Announcer` (`src/plugin/panel/Announcer.h/.cpp`, the Windows part in `AnnouncerWindows.cpp` behind
  `JUCE_WINDOWS`) and every line of "What is said", each from the place that already shows its words.
- `tools/uia-check.ps1`: every control type listed, unnamed elements counted, a pass or a fail by this paper's rules;
  for a run by hand only (see "The check at the end").
- MCP: `read_screen` gains a `SAID:` block (the last eight lines with their time); `<knob>.menu.Modulate with` and its
  rows; the dialogs' names as built.
- Tests, group "Panel: dialogs and announcements": each dialog's role, title, first focus, Tab wrap, Escape and the
  focus back; the sections out of the tree and back; the box from the keys, its amount by the keys, Escape; Modulate
  with: a routing at 25 %, one undo step, the box open on its amount, the notice said, the full-slots case, a source
  that cannot reach left out; the scripted session below.

## The check at the end

No person, no Narrator, no window: the handlers' tests are the proof.
- No free tool reads the UI Automation tree of a window that is not shown: .NET's UI Automation client skips any
  window that fails `IsWindowVisible` (`HwndProxyElementProvider.cs` in dotnet/wpf); Accessibility Insights for Windows,
  Axe.Windows' `AxeWindowsCLI.exe`, FlaUI and Inspect all read a shown window of a running process; and JUCE gives no
  handler without a window. A visible window off the screen would be read, but it is still a window on the user's
  desktop, which the rules forbid.
- So the last run of the package is the suite plus these, every one through `AccessTree` and `KeyRouter`:
  - every face and every dialog and menu: no `unspecified` role, no unnamed element but empty text, every slider with a
    range and a text, every control in the map reachable by Tab, every region by F6;
  - every key of "Keys, by kind" on one control of each kind;
  - a scripted session against `Announcer::Recorder`: open with a sound loaded (nothing said); ten Down presses in the
    sound list with the focus on its rows (nothing said, ten focus moves); Next sound (its name said once); twenty
    arrows on a focused knob (no announcement, twenty value events from that knob only); eight parameters moved by
    the host for 120 frames (nothing said, no value event); a search typed (one count); Modulate with (one notice);
    the lid opened and closed (two lines); Ctrl+Z (one line); a refused paste (one important line). The recorder's
    lines equal the list exactly.
- `tools/uia-check.ps1` stays for a run by hand with the app already open (Windows PowerShell 5.1, `-Press` left out);
  the end check does not run it.

## The words

- Heard, not shown: the region names, the names and descriptions above, the announcements. Standard terms, short; the
  place in the menu head's form (`A · P2 Ladder · Cutoff`); amounts as the box says them (`25 %`); no role word in a
  name (Microsoft: the name never says "button").
- Shown: `Modulate with ›` and `Slide`, measured under "The measures"; every announcement that is a notice uses the
  notice's own words, already measured for the hint line.
- New words the builder finds it needs (a name this paper did not foresee): in the patterns above, listed in the
  report.

## Names for the MCP and the tests

- `read_screen`: `FOCUS:` (bundle 1) and `SAID:` (bundle 5).
- Tools: `keys` (bundle 1), `read_access` (bundle 3).
- Pictures: `focus.mark` (bundle 1).
- Menus: `<menu>.<row>.<its row>` for submenus; `<knob>.menu.Modulate with.<source>`; `mod.step.N.menu`.
- `McpServerTests`: `keys` walks Tab from `macro.1` to `macro.2` and F6 to the next region; `keys` with Shift+F10 opens
  `macro.1.menu`; `read_access` of `card.A.P2` lists its knobs with ranges; `SAID:` after `sound.next`; `focus.mark`
  pictured after a Tab; Modulate with picked by name makes a routing.
- Test groups: "Panel: keys and focus", "Panel: names for screen readers", "Panel: menus and lists by keys",
  "Panel: dialogs and announcements" (`COOLSYNTH_TEST_ONLY` takes a part of the name, such as "keys and focus").

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin, read before reporting: the mark on a cap, a macro
  knob, a card knob, a small knob, a compact bar, a chip, a list row, a step bar, a Matrix amount, a glass block, a
  dialog's button; the knob menu with `Modulate with ›` open.
- "Panel: alignment" gains the mark (`kit::noteDrawn("focus", …)`): it covers no other control's lettering.
- "PanelSnapshot"'s pictures are unchanged with no key pressed.
- The whole suite once at the end, both programs.
- By hand, later (REVISIT.md), not for this package's end: Narrator on the app and in Live, FL and REAPER; VoiceOver
  when the Mac comes back.

## Done when

- Every control of every face, dialog, box and menu is reached by Tab, F6 or the arrows and works from the keys, as
  "Keys, by kind" says.
- `AccessTree` finds every element named, with its role, value and state, on every face.
- A routing is made and its amount set from the keys alone.
- The scripted session's announcements are exactly the list.
- The mark shows in both looks as measured, and only after a key.
- Every new part is reachable through the MCP with its test (D443).
- TODO 31 closed or says what is left; `REVISIT.md` holds the runs with Narrator, the hosts and VoiceOver;
  `docs/interface-v3.md` and the README gain the keys (a short list) and one line for REAPER ("send all keyboard input
  to the plug-in"); `INTERFACE_ARCHITECTURE.md` a line on the focus helper, the announcer and `AccessTree`.

## By convention

Behaviours with a standard answer, built as written; the lead may overrule any.
- A slider: Up and Right raise, Down and Left lower, Page keys more, Home the minimum, End the maximum (W3C APG slider,
  https://www.w3.org/WAI/ARIA/apg/patterns/slider/; Microsoft's slider control type,
  https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportslidercontroltype).
- Delete resets, Return types a value, Shift is fine, Shift+F10 and the Menu key open the menu (Surge XT,
  https://surge-synthesizer.github.io/accessibility).
- A button presses on Return and Space; a menu as APG's menu (https://www.w3.org/WAI/ARIA/apg/patterns/menubar/); a
  list as APG's listbox, with typing to jump for lists over seven
  (https://www.w3.org/WAI/ARIA/apg/patterns/listbox/); tabs and radio groups one Tab stop with the arrows, wrapping
  (https://www.w3.org/WAI/ARIA/apg/patterns/tabs/, https://www.w3.org/WAI/ARIA/apg/patterns/radio/).
- A modal dialog takes the focus in, keeps Tab inside, closes on Escape and gives the focus back to its opener
  (https://www.w3.org/WAI/ARIA/apg/patterns/dialog-modal/).
- F6 between regions, Ctrl+Tab between tabs, Shift+F10 for the focused control's menu (Microsoft,
  https://learn.microsoft.com/en-us/windows/apps/design/accessibility/keyboard-accessibility and
  https://learn.microsoft.com/en-us/windows/win32/uxguide/inter-keyboard).
- A name never holds the role's word; a radio button has SelectionItem and never Toggle; a list item SelectionItem
  (Microsoft, https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-automation-element-propids and
  https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-controlpatternmapping).
- The focus mark at least 2 px, 3:1 against its ground (WCAG 2.2, 2.4.7, 2.4.13 and 1.4.11,
  https://www.w3.org/TR/WCAG22/); a 2 px outer line with a 1 px gap, as Windows' own focus visual
  (https://learn.microsoft.com/en-us/windows/apps/design/input/guidelines-for-visualfeedback).
- Notifications are few: Microsoft warns that raising them "too often" irritates
  (https://learn.microsoft.com/en-us/archive/blogs/winuiautomation/can-your-desktop-app-leverage-the-new-uia-notification-event-in-order-to-have-narrator-say-exactly-what-your-customers-need),
  and Narrator speaks changes only for the element it is on
  (https://learn.microsoft.com/en-us/archive/blogs/winuiautomation/how-to-have-important-changes-in-your-win32-ui-announced-by-narrator).
- A sound loaded is said by its name, not on the first load (Surge XT's `SurgeGUIEditor.cpp`,
  https://github.com/surge-synthesizer/surge/blob/main/src/surge-xt/gui/SurgeGUIEditor.cpp); a modulation is added from
  the control's menu (Surge XT's "Add Modulation from",
  https://github.com/surge-synthesizer/surge/blob/main/src/surge-xt/gui/SurgeGUIEditorValueCallbacks.cpp).

## Decided by the writer

Each by D449: the option taken first, then those not taken, with the source. The lead or the user may overrule any.

How the keys move between parts.
- Taken: Tab walks every control across regions, F6 jumps regions, Ctrl+Tab steps tabs; composites one stop each.
  Source: Microsoft's F6 for regions and one stop per composite
  (https://learn.microsoft.com/en-us/windows/apps/design/accessibility/keyboard-accessibility); Surge XT tabs through
  every control and jumps groups by a key.
- Not taken: each region one Tab stop, the arrows inside it (APG's composite for a toolbar): a card's knobs already
  use the arrows.
- Not taken: Surge XT's Alt+comma and Alt+period for groups: a second key for the same move, and Alt reaches some
  hosts' menus first.

Where the place goes in a name.
- Taken: the setting alone, inside a region named by its place, the place in the name only where no region carries
  it. Source: Narrator's default context level, "Immediate context", reads the container's name as the focus enters
  it (https://support.microsoft.com/en-US/accessibility/windows/narrator/chapter-7-customizing-narrator,
  https://winaero.com/change-narrator-context-level-for-buttons-and-controls-in-windows-10); APG asks for names
  without a shared prefix (listbox).
- Not taken: the whole place in every knob's name (`A · P2 Ladder · Cutoff` eight times in a card).

How a setting's value is given.
- Taken: one value interface with the text as shown and a 0 to 1 range by the arrow's step. Source: JUCE gives
  RangeValue only with a range (`juce_AccessibilityElement_windows.cpp` 260-268), Narrator reads the Value text
  before RangeValue's percentage
  (https://learn.microsoft.com/en-us/archive/blogs/winuiautomation/customizing-the-accessibility-of-my-xaml-and-winjs-windows-8-apps-part-2-the-xaml-app);
  VoiceOver steps by the interval (`juce_AccessibilitySharedCode_mac.mm` 146-186).
- Not taken: text only, as built (no RangeValue, VoiceOver cannot step it).
- Not taken: the range in the setting's own units (Hz, dB): one rule for every setting is simpler and the text says
  the unit.

Home and End.
- Taken: Home the minimum, End the maximum (APG, Microsoft).
- Not taken: Surge XT's Home the maximum.

Tabs and lit choices.
- Taken: radio buttons in a named group, checked and not checkable. Source: UI Automation's pattern mapping (a radio
  button has SelectionItem, never Toggle); JUCE has no tab role and its own `TabbedButtonBar` is a group of buttons.
- Not taken: buttons with a selected state (Narrator hears "button, selected", no group of choices).
- Not taken: toggle buttons (Toggle on a one-of-many choice).

Where the keys' focus sits in a list.
- Taken: on the cursor's row itself, moved as the cursor moves (roving focus). Source: APG's roving tabindex
  (https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/); the keyboard and the screen reader agree.
- Not taken: the keyboard on the list and only the screen reader's focus on the row, as JUCE's `PopupMenu` does:
  kept for the menus, where JUCE proves it, but in a list it leaves Narrator and the keys on different elements.

Dim menu rows.
- Taken: reached by the arrows, heard as unavailable. Source: APG ("disabled menu items … focusable"); Windows' own
  menus land on grey items.
- Not taken: skipped, as built and as JUCE's `PopupMenu` (a blind player never learns the row exists).

How a line is said.
- Taken: a UI Automation notification event of our own on Windows, JUCE's announcement elsewhere, on whenever a screen
  reader listens. Source: Surge XT moved from JUCE's SAPI voice to `UiaRaiseNotificationEvent` from a hidden child
  window (https://github.com/surge-synthesizer/surge/blob/main/src/surge-xt/gui/AccessibleAnnouncementWin.cpp);
  Microsoft's API (https://learn.microsoft.com/en-us/windows/win32/api/uiautomationcoreapi/nf-uiautomationcoreapi-uiaraisenotificationevent).
- Not taken: JUCE's `postAnnouncement` on Windows (a second SAPI voice over Narrator's).
- Not taken: a switch in Preferences, off by default, as Surge XT has: a blind player must first find it; the list
  here is short instead.
- Not taken: no announcements, only titles (`setTitle` raises nothing; a load would go unheard).

What raises a value event.
- Taken: the focused control, for a change by the keys, typing, the mouse or UI Automation. Source: Microsoft (Narrator
  speaks only for the element it is on; a value event per step floods).
- Not taken: every change, as built (`Knob.cpp` 248-249): automation and modulation raise events on every knob each
  frame for nothing.
- Not taken: a controller's turn said as Komplete Kontrol does (https://www.native-instruments.com/pages/komplete-kontrol-accessibility-video-transcript):
  parked in `REVISIT.md` for a run with a controller.

The panel behind a modal dialog.
- Taken: its sections `setAccessible(false)` while the dialog shows. Source: APG's modal dialog (the outside is not
  reachable).
- Not taken: JUCE's modal state (`enterModalState`), which also blocks the mouse in ways the built cards do not
  (a click beside the Delete box cancels it).
- Not taken: leave it in the tree (scan mode wanders behind the dialog).

The focus mark's colour.
- Taken: the skin's `number` amber, measured 3.08 or more on every ground in both looks.
- Not taken: the lettering's ink (D406's outline is in it; 1.08 on silver's screen).
- Not taken: the lit lens's amber #ffb067 (1.05 to 1.74 on silver).
- Not taken: JUCE's yellow focus outline (1.04 to 1.60 on silver, and an extra element in the tree).
- Not taken: Windows' accent blue (2.36 on graphite's cap top, 2.64 on silver's panel).

Making a routing without a mouse.
- Taken: `Modulate with ›` in the knob's menu, the box opening on the new amount. Source: Surge XT's "Add Modulation
  from" in a slider's menu, which opens the depth.
- Not taken: a keyboard drag (pick a chip, then a knob): no standard pattern (ARIA's grab states are deprecated).
- Not taken: an Add row in the Matrix with two choosers: a new part to draw; the knob's menu reaches every target.

A step's slide.
- Taken: the step bar's menu, one row `Slide`, ticked; the mouse's right click opens it too.
- Not taken: Space switches it (a key a slider does not normally take).

The proof without a screen.
- Taken: `AccessTree` and `KeyRouter` over the handlers made directly. Source: `createAccessibilityHandler()` is public
  and needs no window (`juce_Component.h` 2652, `juce_Accessibility_windows.cpp` 124-138); JUCE's own focus tests run
  without a window (`juce_KeyboardFocusTraverser.cpp` 106 on).
- Not taken: the editor on a hidden desktop window, so `getAccessibilityHandler()` works: a window on the user's
  desktop, and no UI Automation client reads a hidden one anyway.
- Not taken: Axe.Windows or Accessibility Insights in the run: both need the app's window shown.

Position in a list.
- Taken: the count in the list's name; no "3 of 12" per row. Source: JUCE has no PositionInSet or SizeOfSet.
- Not taken: patching JUCE (`external/JUCE` stays as released).
- Not taken: the position in each row's name (a long prefix on every row).

The browser's first focus.
- Taken: the list's cursor row (APG listbox: the focus on the selected option; Narrator reads the sound at once).
- Not taken: the search field (typing searches at once, but Narrator hears an empty field first).
- Not taken: the browser itself, as built (an unnamed element).

The keyboard's keys.
- Taken: left out of the tree and off the Tab path; the computer's keys never play notes.
- Not taken: a key per note on the keys (a DAW's own typing keyboard would fight it).

## What package 11's paper should change before this one is built

- Its menus' submenus (`Host ›`, `Change type ›`, `Swap with ›`): built as rows holding their own items in
  `Menu::Item`, opened beside the row, not as a second menu that replaces the first; bundle 4 hangs Right, Left and the
  expandable state on that.
- Its Ctrl+C and Ctrl+V "on a card": the card that holds the focus first, the card under the pointer else.
- Its lock: the padlock replaces the value on screen only; the knob's value text (`binding.text`) stays the value, so
  the handler still reads it; `Locked` goes into the description here.
- Its guided setup's step lines: kept as words in a function (as `Controller.cpp`'s painter reads them), so bundle 5
  titles static text with them rather than painting only.
- Its menus remember their opener (`show`'s `near`), which bundle 4 gives the focus back to.
- Its Shift+F10 rule: as D447 says; nothing to change, bundle 4 moves it.

## Not in this package

- The Mac: VoiceOver's run, the announcement in a host's window (`[NSApp mainWindow]` may be the host's), AU; when the
  Mac comes back (D376). The roles, actions and value interfaces chosen here map there (`juce_Accessibility_mac.mm`
  175-220).
- The hosts' own keyboard handling: Live, FL, Bitwig, Cubase and REAPER (with OSARA's F6 into a plug-in and its
  "send all keyboard input to plug-in") are tried by hand, later.
- A screen reader's verbosity setting in Preferences; a computer keyboard that plays notes; Undo and Redo buttons
  (TODO 53).
- Left for a run with Narrator, in `REVISIT.md`:
  - whether Narrator reads the middle dot in `A · P2 Ladder` as a pause, a word or nothing;
  - whether it reads the description at its default verbosity, or only on Narrator+0;
  - whether it counts a pooled list's rows wrongly ("3 of 9" where 214 sounds are listed) without PositionInSet;
  - whether it reads JUCE's `popupMenu` role (a UI Automation Window) as a menu;
  - whether the notification events are heard inside each host;
  - whether its highlight rectangles follow the board's scale at 100 % to 200 %;
  - what `tools/uia-check.ps1` prints against the built package.

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md`, `docs/design/INTERFACE_ARCHITECTURE.md`,
  `WP12-screen-reader-check.md` and `WP11-controllers.md` first.
- One optimised Debug build per bundle, and only the tests it touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at
  the end, both programs.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()`
  first; no test calls `addToDesktop`; no app, no host, no Narrator, no screen control; `tools/uia-check.ps1` is not
  run.
- `external/JUCE` is not changed.
- Sections are opaque with one kept image, controls paint only what moves; the mark is one component on the board;
  menus and rows are pooled and never deleted inside their own click.
- `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- Commit on `main` by path with a message file after each checked bundle; no heredocs; no branches. `git pull --rebase`
  before each push only when no other session has uncommitted work, else fetch and rebase your own commit alone.
- `TODO.md` item 31 before and after each bundle; `REVISIT.md` with what only Narrator, a host or the Mac can show.
- The report: what was built with paths and commits; what could not be checked; the builder's own calls under D449,
  each with the options not taken.
