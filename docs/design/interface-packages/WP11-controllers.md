# WP11, the controllers and the right-click menus

Built in five bundles, 3c77812 to 0f69c70 (see "Found out, by the builder"); much of what the plan lists under package 11 was built before (see "Found out by the lead").
It follows WP06 (the rack), WP07 (8 macros), WP09 (drag to modulate) and WP10 (the Play face).
It is decided in D211 (one map a computer), D216 (CLAP remote pages), D235 (the full set of menus), D375 and D390
(package 11 asks what a plain controller's page knob and pads do), D399 to D404 (Preferences, the words, the menus,
pads doing nothing), D406, D409, D411 (the setup card), D414 (one question at a time), D421 (the dialog edge), D429 and
D443 (every new part reaches the MCP).
Mac waits (D376) and so do the trials in Bitwig (D380); see "Not in this package".
Where something is not decided here or drawn there, build the plainest thing that works, mark it "GAP (WP11 question)"
and list it in the report.

## What it is for

Any controller's eight knobs follow the open card (`INTERFACE_PLAN.md`, "No controller is drawn").
- A MiniLab, a Circuit and a plain keyboard each get the open card on their knobs.
- The DAW's own controller pages (CLAP remote controls) show the same pages.
- The MiniLab's own screen and its main knob stay an extra, fed from the same model.

Every knob, slot and list row answers a right click with the menu of D235 as D402 drew it.
- The same menu opens by Shift+F10, the Menu key and a long press.

Judged by: a MiniLab, a Circuit and a plain keyboard each get the open card on their knobs; every menu row of the
drawing does what it says, and each is reached by name through the MCP.

## The measures

- `coolsynth-etched-menus.html` (D402): the knob menu, the slot menu and the row menu, look B, rows 22 high.
  - The knob menu: head `A · P2 Ladder · Cutoff`; Reset (right column `Double-click`), Enter value…; MIDI learn,
    Remove MIDI mapping (dim when none), MIDI controller setup…; Lock through sound changes, Host ›.
  - The slot menu: head `A · P2 Ladder`; Change type ›; Copy (`Ctrl+C`), Copy with modulation, Paste (`Ctrl+V`, dim
    when nothing fits), Swap with ›; Reset, Clear.
  - The row menu: built in WP10, kept.
- `coolsynth-etched-controller.html` (D411): the setup card, built; it changes only as the pick on pages decides.
- The words: `WP11-hint-words.md`, `WP11-hint-words-as-built.md` and `WP11-hint-words-packages-9-10.md`; not repeated here.
  - `WP11-hint-words-as-built.md` predates D403 for the learn menus: its `Learn for knob 7 (Brightness)` and
    `Forget <place>'s control` are not what `PanelEditor::showLearnMenu` says now (`MIDI learn: page knob 1`,
    `MIDI learn: Warmth`, `Remove mapping: …`). The code and D403 win.

## Found out by the lead (2026-12-06, from the code at 019ec5b)

Built already, though the plan still lists it under package 11:
- Preferences in the new look, two columns, the D421 edge (`plugin/panel/Prefs.cpp`; D399, D403). Plan line 65,
  "Preferences stays the old card", is stale.
- The controller setup card and its guided setup of 16 steps, each with Back, Skip and Done (`plugin/panel/Controller.cpp`;
  D411): Browse knob, Browse knob press, Page knob, Knob 1 to 4, Glide, Brightness, Space, Layer A, Layer B, Effects,
  Volume, Shift, Back. Also its ready profiles list with Load, the MiniLab 3 driver switch, one control, and Reset.
- The card the knobs follow, outlined with its 1 to 4 numbers (the card's `readKnobs` in `Rack.cpp`), and the browse
  knob stepping the filled cards with the lid open and the list with it closed (`InterfaceModel::browseKnob`; D406, D411).
- Pads do nothing, the MiniLab's included, and their lights are dark (`ControllerInput::play`, `MiniLab3Driver::apply`;
  D404, D406).
- The tab's right-click menu of layer actions (`plugin/panel/Editor.cpp`; D404).
- The sound list's and browser's row menu with Rename and Delete (WP10).
- MIDI learn of a setting, not only of a place: `SettingLink` in `midi/ControllerMap.h`, used by macros 5 to 8
  (`PlayStrip.cpp`), the Arp box's knobs (`ArpBox.cpp`, D429) and the second row of macros 1 to 4's menu.
  `OPEN-POINTS.md`'s "today a learn names a controller place, not a parameter" is stale.
- The hint words of D400 to D403 and D429, and the D421 edge on Preferences, the controller card and the menus
  (`kit::drawFloatingBox` in `Prefs.cpp`, `Controller.cpp`, `Menu.cpp`). WP09's and WP10's "neither owns them" is stale.

Not built, and package 11's:
- A card knob's right click does nothing: `Rack::bindKnob` sets `knob.onMenu = nullptr` under
  "GAP (WP06 question)".
- The macro, Always and Arp box knobs have learn menus only (`PanelEditor::showLearnMenu`, `showLearnSettingMenu`):
  no Reset, Enter value, Lock or Host rows, and their head reads `<name>: CC 74 ch 1` where the drawing's names the place.
- No slot menu, no Copy, Paste, Swap, no lock anywhere; nothing in `src/` uses the system clipboard or an undo manager.
- No Shift+F10, Menu key or long press. JUCE maps neither the Menu key nor a long press to a right click (JUCE forum,
  https://forum.juce.com/t/context-menu-key-in-keypress/32012 and
  https://forum.juce.com/t/e-mods-isrightbuttondown-never-set-after-long-press-on-touch-screen/16905).
- Pages of 4, not 8. `InterfaceModel` still drives every controller with the old navigation: knobs 1 to 4 are the
  page's four settings, knob 5 the page knob, knobs 6 to 8 Glide, Brightness, Space; faders 1 to 4 Layer A, Layer B,
  Effects, Volume. `slotsOf` cuts a card's settings (`mainKnobs::settingsOf`: main four, then the rest) into fours.
- The CLAP pages (`plugin/RemoteControlPages.cpp`, `remotePages`) are the same fours plus Glide, Brightness, Space and
  Volume, for the layer in view only, with the old section names Sound, Shape, Motion, Effects.
  Its header's "Bitwig, Reaper, FL Studio, Studio One" read them has no source; Bitwig is the one confirmed
  (5.0 Beta 5 notes, "CLAP Plug-ins: Can now share their remote control banks with Bitwig",
  https://downloads.bitwig.com/5.0%20Beta%205/Release-Notes-5.0%20Beta%205.html).
- The MiniLab's screen (`InterfaceModel::deviceScreen`) uses the old section names, and `InterfaceModel::hint` still
  says `pads 2-4 and 8 open its sections`, which pads no longer do.
- No Novation Circuit ready profile (`midi/ControllerMap.cpp` has MPK mini mk3, Launchkey Mini MK3 and MK4, KeyLab
  Essential mk3, MiniLab 3 in both programs, Komplete Kontrol). Every profile puts knob 5 on the page knob and knobs 6
  to 8 on Glide, Brightness, Space; none of these keyboards has a page button for knobs.
- The MCP reaches little of it:
  - the setup card has only `controller.close` (its comment: the rest "learns from a controller and switches the
    MiniLab's driver, which a tool should not do");
  - the learn menus (`LearnMenu`) and the tab menu set no `mapName`, so they are not in the map;
  - `play`'s `controllers` sends CC on channel 1 into the app's MIDI input (`sendMidi`); no tool sends on another
    channel, presses a note-sending pad, or says which controller place a CC reached (TODO 28);
  - `panel` turns the model's knobs directly, past the map;
  - `read_screen` says which card the knobs follow only through the outline's words, not the page or the places.

Could not be found from the code without running it:
- Whether `play`'s CCs reach a learned place through `ControllerInput::handle` in the app (the path looks whole:
  the player's MIDI collector, `processBlock`, `getControllerInput().handle`).
- Whether any host follows `suggest_page` (`followRemoteControls`); the CLAP header leaves it to the host.
- Whether FL passes a Circuit's CCs on to a plugin at all (TODO 41's colleague plays FL from a Circuit).
- How the MiniLab's screen reads with new words (D409's reconnect and `docs/minilab3-screen.md`'s line lengths).

Decided since (2026-12-06):
- Every point under "Not decided" is answered: seven by the lead in D447, eight by the user in D448. The first
  option is taken each time, with these differences from what is written below.
  - A locked knob's mark is a padlock in place of the knob's value, not on the name line, where it overlaps the
    neighbour's name.
  - "Nothing in `src/` uses an undo manager" is wrong: the panel has a history of 200 steps
    (`ParameterUndoHistory.h`) with Ctrl+Z and Ctrl+Y. Paste, Swap, Reset and Clear become steps of it; no new
    history is built.
  - The MiniLab's line 2 while no knob turns reads the slot as built.
- Further open points are settled by the lead and logged (D449); the builder reports them, it does not wait.

## Found out, by the builder (2026-12-06, bundles 1 to 5)

Built as the paper says, in five commits on `main`:
- Bundle 1, 3c77812: one knob menu for every knob; Escape closes the knob's box.
- Bundle 2, c0106f5: the slot menu, the modulator row's menu, Copy layer and Paste into layer A or B.
- Bundle 3, 8c2b4a1: Lock through sound changes, kept in the plugin's state at version 21, the step D446 had
  already taken (cc1a48e); no second step.
- Bundle 4, 7449591: pages of 8 for controllers and the CLAP pages; the Circuit's ready setup; 17 guided steps.
- Bundle 5, 0f69c70: the MiniLab's screen from the card, the `controller` tool, the setup card's names,
  `read_screen`'s CONTROLLER line.

Where the build differs from this paper, or settles what it left open:
- The undo is the panel's own history of 200 steps; Paste, Swap, Reset, Clear and Change type are each one step
  of it. A lock is not a step.
- A slot's own setting stays locked only while the slot holds the type it was locked on; Reset sound and Init
  clear every lock; Clear layer empties its locked settings too, and keeps the locks for the next load.
- Swap with offers effects with the master's effects too, since both are effects.
- A card's pages are always numbered, `VA 1` even when it has one page, so a page's name never changes when a
  card grows a second.
- A layer with nothing in it gives no Amp or Notes CLAP pages. A master effect's section is `Master · F2 Reverb`.
- With the lid open while the model's place is no card (its Motion section, a Home page other than Amp and
  Notes), the knobs hold the macros.
- The Page button goes round from the last page to the first; Shift with the browse knob stops at the ends, as
  the browse knob does in the list.
- The Circuit's ready setup is matched by the port name `Circuit Tracks` only: the other Circuits' ports share
  the word "Circuit" and send other numbers (Circuit Rhythm), so the first Circuit is picked from the list. Either
  synth's channel turns knobs 1 to 8; Synth 2 does not drive layer B.
- The MiniLab's line 2 shows the setting turning for 1.5 s after the last turn, then the slot again. With the lid
  closed the screen shows the sound list, as the browse knob scrolls it.
- The setup card's `controller.single` and `controller.driver` are words a tool reads; neither is clicked, so a
  tool never takes the MiniLab from its driver.
- A tool's relative step goes the controller's way: a list setting needs 6 counts a step and a switch 10 (D200),
  so `controller` with `steps` 1 to 5 on a list knob moves nothing, as a real knob turned that little.
- The old navigation's screen and knob calls stay in `InterfaceModel` for the old parts and their tests; the
  controllers no longer use them.

Two points TODO 54 asked about, as the code has them (nothing changed):
- The window opens at the design size, 1280 wide and the state's design height, lowered to fit the screen
  (`PanelEditor::fitToDesign`), not the largest that fits. The open lid's 1082 is the drawing's 1075 with the
  source strip grown to two lines of chips (D386) and 2 less under the effects row (D406): `ViewState.h`'s
  `layerOpen`.
- Save sound opens from Preferences only (`prefs.actions.saveSound`), and from the MCP's `saveSound.*`. The old
  `PanelEditor::showOptions` menu also has it, but nothing calls that menu any more.

Not checked, for hands and hosts (`REVISIT.md`): a real MiniLab, a plain keyboard and a Circuit on the new pages;
whether Bitwig follows `suggest_page` and lists the new pages; whether FL passes a Circuit's CCs on.

## What to build, in bundles

Five bundles, each one build, one run of the tests it touches, one commit. Order and what each touches:
- Bundle 1 and 2 touch the panel only; bundle 3 touches the processor's state; bundle 4 touches the model, the CLAP
  pages, the setup card and the ready profiles; bundle 5 the MiniLab and the MCP.
- Bundle 4 waits for the answers on pages (below); bundles 1 to 3 do not.
- Bundle 1's menu kit work is reused by 2 and 3: build it first. Bundle 3's lock row lands in bundle 1's menu.
- Bundle 4 changes what a knob's "MIDI learn" row learns on macros 1 to 4: re-run bundle 1's menu tests after it.

### Bundle 1: one knob menu for every knob

- One knob menu in the kit (`coolsynth::panel::Menu::Spec`, look B, D402) for card knobs, macros, the Always knobs and
  the Arp box's knobs; `LearnMenu` and its two `show…` functions in `PanelEditor.cpp` go.
  - Head: the place as the drawing has it, unless the user picks otherwise (Not decided).
  - Reset, with `Double-click` in the right column; the same as a double-click.
  - Enter value…, which opens the knob's box (WP06's box in `Rack.cpp`) with its field ready to type.
  - MIDI learn and Remove MIDI mapping of the setting (`SettingLink`); dim Remove when none.
  - MIDI controller setup…, as now.
  - Lock through sound changes: drawn dim until bundle 3.
  - Host ›: the host's items for that parameter through `getHostContext()` and `getContextMenuForParameter`
    (JUCE, https://docs.juce.com/master/structHostProvidedContextMenu.html), which clap-juce-extensions also gives under
    CLAP. Left out where the host gives nothing, the app included.
- `Rack::bindKnob`'s GAP closes: a card knob's right click opens it.
- Shift+F10 and the Menu key open the menu of the control in question (Not decided: focused or under the pointer).
- A long press on touch opens it too.
- MCP: each knob's `.menu` (`card.A.P2.knob.1.menu`, `macro.3.menu`, `brightness.menu`, `arp.<setting>.menu`) opens
  it; its rows by their words, as the kit's menus are named; `Host` lists the host's rows when it has any.
  The tab menu gets `tab.layerA.menu` and `tab.layerB.menu` with its rows.

### Bundle 2: the slot menu, Copy, Paste and Swap

- The slot menu on a right click on a card's head, as drawn: Change type ›, Copy, Copy with modulation, Paste,
  Swap with ›, Reset, Clear.
  - Change type › lists the types of the slot's kind, the current one ticked (the same list as the card's type
    chooser).
  - Copy puts the slot on the system clipboard as text (D235); Copy with modulation adds the routings whose target is
    in the slot. Ctrl+C and Ctrl+V on a card do the same.
  - Paste is dim unless the clipboard holds a slot of the same kind.
  - Swap with › lists the slots it may swap with (Not decided).
  - Reset: the type's defaults; Clear: the slot empty.
- Copying a layer between CoolSynths (D235), where the user picks it (Not decided).
- Undo, as the user picks it (Not decided).
- The modulator row's cards, as the user picks it (Not decided).
- MCP: `card.<layer>.<slot>.menu` and its rows by their words; `Change type` and `Swap with` open their lists the same
  way. A tool reads the clipboard's text through `read_screen` only if the pick on the format allows it; the tests
  read it directly.

### Bundle 3: Lock through sound changes

- A locked setting keeps its value when a sound loads into its layer, from the list, the browser, the DAW's program
  or `load_preset`.
- The knob shows that it is locked (Not decided: the mark), and its menu's row reads `Unlock` while locked.
- Where locks are kept is the user's pick (Not decided); if kept with the project, the processor's state grows a list
  of locked ids and its version steps once (state 20 to 21), read back by older states as "no locks".
- Reset and loading the Init sound clear the locks, as Serum 2's Init Preset does.
- MCP: the lock row by its words; `read_screen` lists the locked settings; `get_sound` says which are locked.

### Bundle 4: pages of 8 for CLAP and for learned controllers

Builds what the user picks on pages, the closed lid, paging and the CLAP pages (Not decided). With the recommended
picks:
- `InterfaceModel` gives each card's settings in pages of 8 (main four, then the rest, as `mainKnobs::settingsOf`
  orders them); with the lid closed the 8 macros. Knobs 1 to 8 move the page's eight; a page a card does not fill
  leaves its knobs still.
- Faders 1 to 4 stay Layer A, Layer B, Effects, Volume.
- Paging inside a card: the learned Page button, or Shift and the browse knob; a plain keyboard with neither stays on
  a card's first page.
- `RemoteControlPages.cpp` publishes the same pages of 8, for the cards the user picks, with the section and page
  names picked; `nullptr` in the slots a page does not fill (clap-juce-extensions' `remoteControlsPageFill`).
- The setup card's guided steps and the ready profiles change with the pick (knob 5 to 8 become Knob 5 to Knob 8;
  the Page knob step becomes a Page button step, skippable); D411's card is otherwise as drawn.
- `InterfaceModel::hint` and `deviceScreen` lose the old section names and the pads' words.
- The words of the new learn targets, steps and notices: added to `WP11-hint-words.md`'s patterns by the builder,
  measured, and listed in the report.

### Bundle 5: the MiniLab from the same model, a Circuit, and the MCP for controllers

- The MiniLab: knobs 1 to 8 as bundle 4; the main knob browses as now (D411); Shift and the main knob page; the screen
  says the card and the setting in the words picked (Not decided); pads stay dark and silent (D406).
- A ready profile for the Novation Circuit and Circuit Tracks, if the user picks it (Not decided).
- An MCP `controller` tool (TODO 28): sends a CC, a note or a relative step on any channel into the app's MIDI input,
  and answers with the place or setting it reached and what moved (`ControllerInput::handle`'s outcome).
- The setup card's rows in the map: `controller.presets`, `controller.preset.<name>`, `controller.load`,
  `controller.guided`, `controller.step.back`, `controller.step.skip`, `controller.step.done`,
  `controller.single`, `controller.reset`, `controller.reset.remove`, `controller.reset.cancel`;
  `controller.driver` is read but not clicked, as the card's comment asks.
- `read_screen` adds a controller line: the controller found, which card and page its knobs follow, each knob's
  setting, and the learn listening if one is.

## Lines that must coincide (D406)

- Every new menu is a kit menu: look B, rows 22 high, the D421 edge, the right column's `Double-click`, `Ctrl+C` and
  `Ctrl+V` on one line down the menu.
- The lock's mark sits on the knob's name line, inside the knob's own patch, clear of the outline's 1 to 8 numbers.
- The outline's numbers run 1 to 8 when pages are 8, in the same corner and size as today's 1 to 4.
- "Panel: alignment" gains the lock mark and the numbers 5 to 8.

## The words

- From the three hint word papers; not repeated here.
- The drawing's menu rows are the words; the head as the user picks.
- New words this package needs and no paper has: the lock's notice and hint, `Unlock`, the Page button's step, the
  steps Knob 5 to Knob 8, the Circuit profile's name, the MiniLab screen's lines. The builder writes them in the
  patterns of `WP11-hint-words.md`, measures them at the widest case, and lists them in the report.

## Names for the MCP and the tests

- Knob menus: `<knob's name>.menu`, as `card.A.P2.knob.1.menu`, `macro.1.menu`, `glide.menu`, `volume.menu`,
  `arp.rate.menu`; rows by their words, as `card.A.P2.knob.1.menu.MIDI learn`.
- Slot menus: `card.A.P2.menu`, with `Change type` and `Swap with` opening their lists by their words.
- The tab menu: `tab.layerA.menu`, `tab.layerB.menu`.
- The setup card: the names in bundle 5.
- The `controller` tool, and `read_screen`'s controller line and locked settings.
- `McpServerTests`: each new name opens and clicks what it says; the lists of Change type and Swap with; a CC sent by
  the `controller` tool lands on the knob the open card's page says; the setup card's rows; no row of the driver
  clicked.

## Pictures and tests

- Pictures beside the test program, each with its `-silver` twin, read and compared with the drawing before reporting:
  - the knob menu on a card knob, a macro and the Arp box, with Host › open on a made-up host menu, against
    `coolsynth-etched-menus.html`;
  - the slot menu with Paste dim and lit, Change type › and Swap with › open;
  - a locked knob, whole, narrow and very narrow;
  - the card with the outline numbered 1 to 8, and a card of more than 8 settings on its second page;
  - the setup card's changed steps, against `coolsynth-etched-controller.html`.
- Tests: every row of each menu, and which are dim; Reset equals a double-click; Enter value opens the box; learn and
  remove of a setting from a card knob; Esc, a click beside, Shift+F10 and the Menu key; Copy and Paste through the
  clipboard text, a wrong kind refused, Copy with modulation bringing its routings, Paste into the other layer and
  into another processor; Swap with's list and the swap, routings following; Reset and Clear; a lock surviving a load
  from the list, the browser, the DAW's program and `load_preset`, cleared by Reset and Init, saved and read back
  where the pick keeps it; pages of 8 for every type, the last page's blanks; the closed lid's page; paging by the
  Page button and by Shift with the browse knob; `RemoteControlPageTests` for 8 a page, the sections and names picked,
  blanks as `nullptr`, `suggest_page` on a card's change; each ready profile's places, the Circuit's if picked; the
  MiniLab's screen lines inside their widths; every new name inside its section; "Panel: alignment".
- The whole suite once at the end, both programs.
- By hand, for the user (REVISIT.md): a real MiniLab with the new pages and the setup card; a plain keyboard (MPK
  mini or Launchkey); the colleague's Circuit in FL, which also answers whether FL passes its CCs on.

## Done when

- Every knob on the panel, macros, Always knobs and the Arp box's included, opens the drawn knob menu by right click,
  Shift+F10, the Menu key and a long press, and every row works.
- Every card opens the drawn slot menu, and Copy, Paste, Swap, Reset, Clear and Change type work, Copy between two
  CoolSynths through the clipboard included.
- A locked setting keeps its value through every kind of load, and its mark shows.
- A MiniLab, a Circuit (by its CCs in the tests, and by the colleague's hands if they can) and a plain keyboard each get
  the open card on their knobs, in the pages picked; the DAW's CLAP pages show the same.
- No old section name or pad word is left in the model's hint, the MiniLab's screen or the CLAP pages.
- Every new part is in the MCP map with its tests in `McpServerTests` (D443); TODO 28 and TODO 29 are closed or say
  what is left.
- `TODO.md` 42, `REVISIT.md` (the hardware trials not yet done), `docs/design/CONTROLLERS.md`, `GEMINI.md`'s line on
  the controller setup's file and the README in proportion are updated.

## By convention

Behaviours with a standard answer, proposed with their source; the lead or the user may overrule any.
- The knob menu's learn learns the setting itself, wherever its knob is, as Vital (`synth_slider.cpp`,
  https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_components/synth_slider.cpp), Serum 2
  (https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders), Surge XT and Bitwig
  (https://www.bitwig.com/userguide/latest/manual_controller_assignment/) do.
- A learn ends on the first control moved and Esc cancels it, as built and as Vital's `midi_manager.cpp` does.
- Learned mappings stay one map a computer (D211), as Vital and u-he keep theirs
  (https://u-he.com/support/faq/troubleshooting/unwanted-midi/).
- The host's items sit last, in their own submenu, and are left out when the host gives none, as Surge XT puts them
  last (`SurgeGUIEditorValueCallbacks.cpp`); the drawing already has `Host ›`. Cubase and Bitwig fill a VST3 menu
  (`IComponentHandler3`, https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.5.0/IComponentHandler3.html);
  CLAP has its own (https://raw.githubusercontent.com/free-audio/clap/main/include/clap/ext/context-menu.h).
- Enter value… opens a typing field on the setting, as Vital's "Enter Value" and Surge's "Edit Value".
- Reset sets the default, the same as a double-click (the drawing; Vital's "Set to Default Value").
- The slot menu opens on the card's head (the drawing's head names the slot); Serum 2 copies a module from its own
  menu (https://xferrecords.com/web-manual/serum-2/copying-a-module).
- Copy with modulation brings the routings that end in the slot, as Serum 2's "Copy (w/mods)" and Surge's oscillator
  "Copy with modulation".
- The clipboard holds the slot in the saved sound's own text, so a copy pastes into another CoolSynth in another host;
  Vital copies its LFO shapes to the system clipboard as JSON (`line_editor.cpp`,
  https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_components/line_editor.cpp). D235 asks for
  the system clipboard as text.
- Reset gives the type's defaults and keeps the type; Clear empties the slot, as Serum 2's Init.
- Shift+F10 and the Menu key open the menu of the control with keyboard focus; a press held on touch opens it too
  (Microsoft, https://learn.microsoft.com/en-us/windows/apps/design/controls/collection-commanding;
  `WM_CONTEXTMENU`, https://learn.microsoft.com/en-ca/windows/win32/menurc/wm-contextmenu). Surge XT opens a
  control's menu by both keys.
- A lock is not part of the saved sound, and loading Init clears every lock, as Serum 2
  (https://xferrecords.com/web-manual/serum-2/locking-a-module); u-he puts Lock on the knob's menu
  (https://www.kvraudio.com/forum/viewtopic.php?p=6100151).
- A CLAP page holds 8, a slot it does not fill is left blank, and the plugin tells the host when the pages change
  (`remote-controls.h`, https://raw.githubusercontent.com/free-audio/clap/main/include/clap/ext/remote-controls.h;
  clap-juce-extensions,
  https://raw.githubusercontent.com/free-audio/clap-juce-extensions/main/include/clap-juce-extensions/clap-juce-extensions.h).
- A card's pages keep the card's own order, main four first; a page's name says the card and the page's number.

## Not decided

The lead puts each to the user, one question at a time with a view of its options (D414). The first option is the
recommended one.

Pages: 8 of the card, or 4 and four fixed.
- 8 of the card. Knobs 1 to 8 hold the open card's settings eight at a time; faders stay Layer A, Layer B, Effects,
  Volume. Source: D375 and the plan's own line, "Any controller's 8 knobs follow the open card"; CLAP pages hold 8;
  Bitwig, NKS and Push 2 page by eight (https://www.bitwig.com/userguide/latest/midi_controllers,
  https://docs.native-instruments.com/online-guides/kontrol-s-mk3-manual/en/controlling-instruments-and-effects,
  https://www.ableton.com/en/live-manual/12/using-push-2/). Consequence: most cards fit one page (main four plus up
  to four of the rest). Side effects: D411's approved setup card changes its steps (Page knob, Glide, Brightness and
  Space become a Page button and Knob 5 to 8); every ready profile's knobs 5 to 8 change; Glide, Brightness and
  Space leave the controller's knobs, still on the panel's Always knobs.
- 4 of the card and four fixed, as built. Knobs 1 to 4 the card's four, knob 5 the page knob, 6 to 8 Glide,
  Brightness, Space. Source: D411's approved guided setup. Consequence: no setup or profile change. Side effects:
  D375's "8 knobs" is not met; a card's pages are fours; the CLAP pages keep their four fixed.
- 8 for the DAW's pages, 4 and fixed for learned controllers. Consequence: CLAP pages match Bitwig's eight; the setup
  card stays. Side effects: two page systems to explain and test, and the MiniLab differs between Bitwig's own script
  and CoolSynth's driver.

What the knobs hold with the lid closed.
- The 8 macros. Source: Analog Lab puts its macros on the MiniLab's knobs (https://www.soundonsound.com/reviews/arturia-minilab-3);
  Ableton's Rack macros and NKS's Performance view do the same. Consequence: a player who never opens the lid plays the
  macros. Side effects: Home's other pages (Arp, Groove, Chord, Voice, Layers, Amp) leave the controller; their
  settings stay on their cards.
- Home's pages as built (Macros, Macros 5-8, Arp, Groove, Chord, Voice, Layers, Amp). Consequence: nothing changes.
  Side effects: the old navigation's pages stay in the model, with names the panel no longer shows.
- The last card opened, lid closed or not. Consequence: the knobs never change on closing. Side effects: the macros
  are not on the knobs unless learned one by one.

How a controller steps the pages inside a card.
- A Page button learned in the setup card, and Shift with the browse knob on the MiniLab; with neither, the first page
  only. Source: Bitwig's MiniLab 3 script pages with Hold and the encoder
  (https://raw.githubusercontent.com/bitwig/bitwig-extensions/master/src/main/java/com/bitwig/extensions/controllers/arturia/minilab3/MiniLab3Extension.java);
  NKS's Page buttons. Consequence: all 8 knobs stay settings. Side effects: plain keyboards with no spare button
  reach only page 1 of a long card (the MPK mini mk3 and Launchkey Mini have no knob page button).
- Knob 5 as the page knob, as built. Consequence: every controller can page. Side effects: only 7 settings a page.
- The browse knob's press cycles pages. Consequence: no new button. Side effects: the press no longer does what D411
  gave it.

The DAW's pages (CLAP remote controls).
- Every filled card of both layers, then the master's effects, the Macros page first; section names the layer and card
  (`A · P2 Ladder`), pages `Ladder 1`, `Ladder 2`; the open card suggested. Source: Surge XT lists both scenes always
  (https://raw.githubusercontent.com/surge-synthesizer/surge/main/src/surge-xt/SurgeSynthProcessor.cpp); CLAP's
  sections ("main, osc, filter") name parts. Consequence: the DAW's list is whole whichever layer is in view.
  Side effects: the list changes when a slot's type or a load changes it, and the host is told each time.
- The layer in view only, as built, with new names. Consequence: shorter list. Side effects: the DAW's pages jump when
  the player switches layers.
- One page, "Open card", refilled whenever the card changes. Consequence: a DAW's controller follows the panel without
  paging. Side effects: the DAW cannot pick a card itself; hosts that cache pages may show stale ones.

The knob menu's head.
- The place, as drawn (`A · P2 Ladder · Cutoff`), with the mapping in MIDI learn's right column (`CC 74`). Source:
  D402's approved drawing; Surge XT heads its menu with the control's name. Consequence: the head says what the knob
  is everywhere. Side effects: D403's built head words change.
- The knob's name and its mapping, as built (`Cutoff: CC 74 ch 1`). Source: D403. Consequence: the mapping is seen at
  once. Side effects: differs from the approved drawing; long on card knobs.

The macro knobs' two learns.
- One learn, of the macro itself; the knob places that follow the card are set in the setup card only. Source: Vital,
  Serum 2 and Surge learn the parameter from a knob's menu. Consequence: one row, one meaning on every knob.
  Side effects: `MIDI learn: page knob N` leaves macros 1 to 4's menu (D403).
- Both, as built, renamed for pages of 8 (`MIDI learn: knob N (follows the card)` and `MIDI learn: Warmth`).
  Consequence: a place learns from the panel. Side effects: two learn rows on four knobs only.

Where locks are kept, and their mark.
- With the project (the plugin's state), a small padlock on the knob's name line. Source: Serum 2's Lock Parameter
  lives with the instance; Omnisphere's Sound Lock likewise
  (https://support.spectrasonics.net/manual/Omnisphere2/browser/sound_lock/page01.html). Consequence: a song keeps its
  locks. Side effects: the state's version steps once.
- On this computer, for every CoolSynth, beside the controller map. Consequence: a lock follows the player. Side
  effects: a song opened elsewhere loses them; one instance's lock changes all.
- Not saved: gone when the project closes. Consequence: no format change. Side effects: locks are lost on reopening.

Which slots Swap with offers.
- The slots of the same kind in both layers (sources with sources, filters with filters, effects with effects).
  Source: Surge swaps oscillators and effects by dragging within a kind. Consequence: every list is short.
  Side effects: a filter cannot become a shaper slot's by swapping.
- Same kind, the same layer only. Consequence: shortest list. Side effects: moving a slot between layers needs Copy
  and Paste.
- Any slot whose kind takes the type. Consequence: most freedom. Side effects: long lists; a swap may refuse half.

Copying a layer between CoolSynths.
- Copy layer and Paste into layer A or B in the tab's right-click menu (D404's menu). Consequence: D235's item done
  where the layer's other actions are. Side effects: three rows more in that menu.
- In a layer's slot menu. Side effects: the slot menu mixes slot and layer rows.
- Left out: Save sound and Load into A or B already do it. Consequence: no new rows. Side effects: D235's item stays
  open.

Undo for the menus' changes.
- Each Paste, Swap, Reset, Clear and Change type one step, Ctrl+Z and Ctrl+Y, in a new undo history. Source: D235
  ("each change one undo step"). Consequence: a slip in a menu is one key away. Side effects: CoolSynth has no undo
  today; knob moves stay with the host's own undo; a bigger build.
- An `Undo` in the notice after each change, as the browser's list has. Consequence: small build. Side effects: gone
  when the notice goes.
- None in this package, parked in `TODO.md`. Side effects: D235's request stays open.

The modulator row's cards (envelopes and LFOs).
- Copy, Paste and Reset only. Source: Serum 2 and Vital copy LFO shapes. Consequence: a shape moves between LFOs and
  CoolSynths. Side effects: none beyond the menu.
- The full slot menu. Side effects: Swap and Clear mean little where the row is fixed.
- No menu in this package.

Shift+F10 before WP12 gives keyboard focus.
- The control under the pointer until WP12, then the focused one. Source: Microsoft's rule is the focused control;
  nothing has focus yet. Consequence: works now. Side effects: changes meaning when WP12 lands.
- Wait for WP12. Side effects: D235's Shift+F10 stays open until then.

The MiniLab's screen.
- Line 1 the card (`A · Ladder`), line 2 the setting and value while turning (`Cutoff 1.2 kHz`), the page shown as
  `1/2` when a card has two. Source: Analog Lab shows the setting and value; `docs/minilab3-screen.md`'s widths of about
  16 and 18. Consequence: the screen says what the knob does. Side effects: the slot code leaves line 1.
- As built with the new names only (`<card> - <setting>` and the slot code with its type). Consequence: smallest
  change. Side effects: the value is not shown.

A Novation Circuit ready profile.
- Circuit and Circuit Tracks: macros 1 to 8 on CC 80 to 87, Synth 1 on channel 1 and Synth 2 on channel 2, absolute,
  picked from the setup card's list (in a host the port's name is not seen). Source: Novation's guides
  (https://fael-downloads-prod.focusrite.com/customer/prod/downloads/Circuit%20Programmer%27s%20Reference%20Guide%201.3_1.pdf;
  https://manualsnet.com/novation/circuit-tracks). Consequence: the colleague's Circuit works without a guided setup.
  Side effects: the Circuit's CC sending may have to be switched on in the Circuit; the profile is untried until the
  colleague plays it.
- None: the guided setup. Consequence: nothing to keep. Side effects: eight learns by hand.
- Wait for the colleague to say what the Circuit sends. Side effects: the plan's judge "a Circuit" waits too.

## Not in this package

- The Mac: the CLAP pages and menus in Logic or a Mac host, and the MiniLab's driver on macOS, wait for D376.
- The trials in Bitwig: whether Bitwig follows `suggest_page`, lists the new pages and its MiniLab script pages them,
  wait for D380 (TODO C5 saw the old pages on 2026-11-21).
- The guided setup's redesign wishes of TODO C7 (ask first what the controller has, a drawing with a red ring) beyond
  the steps bundle 4 changes.
- Keyboard focus and screen readers (WP12); the papers and the release (WP13).
- VST3 hosts keep the first eight parameters (`docs/design/CONTROLLERS.md`); nothing changes there.
- The row menu (WP10) and the tab menu's existing rows (D404), except their MCP names.

## Rules of the run

- Read `GEMINI.md`, `docs/design/interface-packages/README.md` and `docs/design/INTERFACE_ARCHITECTURE.md` first.
- One optimised Debug build per bundle, and only the tests it touches (`COOLSYNTH_TEST_ONLY`); the whole suite once at
  the end, both programs.
- Nothing may put a window on the user's screen: the test programs call `coolsynth::diag::keepFailuresOffTheScreen()`
  first; never a loop that waits and kills; no app, no host, no screen control.
- `CoolSynthRender.exe` may be another session's: read its command line before ending one.
- After a change to a processor header (bundle 3, bundle 4), rebuild every plugin target before believing a hosted
  test's crash; run "Hosted VST3" after.
- The tests never move a real controller or switch the MiniLab's driver; the `controller` tool and the tests feed
  `ControllerInput` directly.
- Sections are opaque with one kept image, controls paint only what moves; menus and rows are pooled and never deleted
  inside their own click.
- Other sessions work in this checkout: read each file's whole diff before staging, and stage only your own lines.
- Commit on `main` by path with a message file after each checked bundle; no heredocs; no branches. `git pull --rebase`
  before each push only when no other session has uncommitted work, else fetch and rebase your own commit alone.
- `TODO.md` items 28, 29 and 42 before and after each bundle; `REVISIT.md` with what only hardware can show.
- The report: what was built with paths and commits; what could not be checked; the questions for the user, each with
  what it blocks.
