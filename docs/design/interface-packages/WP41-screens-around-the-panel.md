# WP41: the screens around the panel in the designer's measures

Release 0.17.0, phase B of D571. The outside designer drew no board for the browser, Preferences, Save sound, the menus, the boxes or the controller card; they take the measures of his panel (`docs/design/prototyping/prototypes/2026-12-13-simplified-layout/`, `kit/kit.css`) so that the whole app reads as one design.
- Only sizes, places and shapes change. Every row, entry, state, key, hint, screen-reader name and MCP part stays and keeps its name.
- No engine change, no change to saved sounds or settings files, no new automation parameter.
- Not in it: the panel itself, the closed lid's boxes and the Matrix (phase C), anything he has not drawn.

## His measures, as taken

The control: 28 high, his top bar's and tab row's buttons, wells and Hide pinned.

A button: 6 round, Inter 11 SemiBold, 12 each side of its words (his Layer A tab: 64 wide), sized from Inter itself.
- On a dialog or a box, the small button's fill (0.13.2, D566), no shadow.
- A square button (the × of a dialog): 28 by 28.
- His small button (Fold, the settings card's Matrix): 14 high, Inter 9 SemiBold, the small fill, 6 round.

A switch: his Own arp, Arp and Sync on: the button with a 10 dot 9 in, its words 25 in, filled in ink with the dot in the ground's colour while on; the words plus 34 wide. A choice of several (Preferences' Keyboard size, Load into) is a row of switches, the chosen one on.

The chosen tab: filled in ink (`tabOn`), lettered in `tabOnInk`; 8 between tabs.

A well: dark, 6 round, 28 high in the top bar (24 in the tab row), JetBrains Mono 11 or 12, 10 in from its left.

The gaps: 10 between the top bar's controls and between plates, 8 in the tab row, 6 inside a lane (its padding, between cards), 20 from the window's edge to his content (10 inset and 10 padding).

The corners: plates and lanes 10, cards 8, buttons, wells, menus and tiles 6 or 8, a menu row's wash 4.

Type by role, Inter and JetBrains Mono:
- A section's or card's name: Inter 12 SemiBold. A dialog's title takes it.
- Buttons and tabs: Inter 11 SemiBold.
- Small names over or beside a control (the tab row's Balance, a knob's name): Inter 10 Medium.
- Sentences (the hint line): Inter 11 Regular.
- Values and numbers: JetBrains Mono 10 or 11.

A list row: 28 high (the closed lid's list, the kit's `cs-list`), its wash 4 round.

The scroll bar: 3 wide, 1.5 round, 6 in from the list's right and ends, in the faint line colour.

A menu, as his Copy to B and add menus (`cs-menu`):
- The plate: 6 round, the float ground, its 1 px edge, the soft shadow 0 8 24; 4 inside it all round; at least 180 wide.
- The head line: Inter 10 Medium in the dim ink, 5 above and 6 under, 12 in from the plate (21 high); no rule under it.
- A row: 22 high, 4 in from the plate's sides, its words 8 further in (12 from the plate), Inter 11 SemiBold; the row under the pointer washed, 4 round.
- A group's head inside the menu: a row's place, Inter 10 Medium dim.
- A dim row: its words at 45 %.
- The words at the right (a key, "over Ladder", the sub-menu's "›"): Inter 11 Medium dim, 14 after the words.
- A separator: 1 px in the hair colour, 4 above and under, 2 in from the rows' sides.
- The tick: a ✓ before the chosen row's words, 14 before them; every row of a choice menu with a ticked row keeps that place so the words share one line (a list of picks with none ticked, as the add menus, keeps its words 8 in); an on-off row in another menu (Solo, Keep this size) moves its words only while ticked, as his chosen row does. It replaces the lens.
- In Fresh the same structure in the dark look's colours.

A dialog's plate (he drew none; taken from his plates): 10 round, the float ground, the dialogs' edge and shadow as today; 20 at the sides, 16 above and under; the head line 28 high (the title, the × as a 28 square at the right); a hair rule over the foot.

## The screens, what changes

The sound browser (16 in from the window, its ground the panel's):
- Inventory: the tabs Sounds, My sounds, Samples; "For A · G1 Sample" from a card or on Samples; the search; the two layer lines; Load into (Into on Samples) Whole, A, B; Close; the columns Room (not on My sounds), Kind, Made with, Source and Family on Samples, each with its All row (Source none); the table Name, Kind, Room, Made with, Style and Family on Samples, Rating, a row's lens or layer letters, play button, pills, stars, a greyed row for an instrument not installed; My sounds empty (its two lines and Show in folder); the hint line with the notices and Loading; the foot's name, play or stop, stars, the locked settings, Undo and Clear layer (from a card only Undo); the row menu (Load into layer A, Load into layer B, a separator, Rename…, Delete…, Show in folder, the last three dim off My sounds; none on a sample's row); the Rename box under its row with Name already in use and the Replace step; the Delete box in the middle.
- Changes: the plate 10 round; the head's and foot's buttons and the search 28 high on the 50 high head and foot; buttons sized from Inter; the tabs 8 apart; Load into's Whole, A and B as switches 8 apart; the search well 6 round; the filter lists and the table on 8 round plates; the layer lines 14 high each; the scroll bars as his list's; a row's play button the small button's fill. Rows stay 28 high, so the rows in view stay 13 in the closed window.

The closed lid's small sound list:
- Inventory: the search well with its × while searched, By room and By kind, Back on a room's rows, the rooms, the sounds with their marks and pills, "No sounds found", the scroll mark, the row menu as the browser's with Back.
- Changes: the search, By room and By kind 28 high, sized from Inter, 4 above the list, which keeps its place and its rows.

Preferences (one page; Audio and MIDI settings… opens JUCE's own window, which the panel does not draw):
- Inventory: the title, the version, ×; Sound (Save sound…); Audio and MIDI (its button and the device line, or why nothing plays; standalone only); MIDI controller (Set up… and the controller line); Keyboard size (Off, 25, 37, 49, 61, 88 and its line, or MiniLab 3 detected); Reset (Reset sound…, or its question with Reset and Cancel); Multicore (Auto, Off, its line); Velocity curve (Soft, Normal, Hard, its line); Theme (Ice, Fresh); Knob value arcs (On, Off); Window size (75 to 200, two lines); MCP server (Off, On, its status; standalone only); the CPU foot's two lines, in the head with three columns.
- Changes: the plate 10 round; the title Inter 12 SemiBold; × 28 square; every button 28 high, sized from Inter; the choices as switches; the lines Inter 11 Regular. The plate grows by the taller rows; it still turns to three columns where two do not fit.

Save sound:
- Inventory: the title, ×; Sound name and its well; Name already in use under it while the name is taken; Kind and its menu's well (No kind before a pick) with the Kind menu; the foot's Save and Cancel, or the Replace step's question with Replace and Cancel.
- Changes: the dialog's rules; the name and kind wells 28 high and 6 round; the question Inter 12 SemiBold. The box grows by 6.

The menus (every popup of the app goes through one `Menu`: a knob's, a card's, the layer tab's, Copy to B, the add menus, the Pinned menu, the sound name's, the type lists, the Matrix's, the combine block's, the kind menu, the controller presets, the browser's and the list's row menus): his menu as measured above, with columns side by side kept for long lists (a line between them) and the sub-menus on a plate of their own beside their row.

The knob's box (320 wide, its tail toward the knob):
- Inventory: the name, its place, ×; the value; a row per modulation (dot, source, amount, ×) or "fixed" for a built-in one; "No modulation…" or "Can't be modulated."; the foot's Show in the Matrix ›, Remove all (two or more to take off), Reset value.
- Changes: the foot's links become his small buttons (14 high, Inter 9 SemiBold, 6 each side of the words), 6 apart, on the same line; the box keeps its size.

The small boxes (Rename, Replace, Delete, and the type-in boxes that use them): the well and buttons 28 high, sized from Inter.

The controller card:
- Inventory: Status; Controller presets (the list well, its menu, Load); Guided setup (Start…); MiniLab 3 driver (On, Off); Single control; Reset (Remove all mappings…, or Remove and Cancel); the guided setup's step, place, what to do, current, heard, Back, Skip, the dots, Cancel and Done.
- Changes: the dialog's rules, as Preferences.

The hint line's notice: its Undo button his top bar button (6 round, the top bar's fill, no edge), 20 high in the 26 high line, sized from Inter.

## Window sizes

Preferences, Save sound and the controller card grow by their taller rows; the browser and the boxes keep their sizes.
