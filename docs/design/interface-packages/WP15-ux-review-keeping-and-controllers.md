# WP15, keeping work, hosts and controllers: a review of 0.9.0

A review of saving, hosts and controllers in 0.9.0, after the user's first try.
It changes nothing in the app; nothing here was built or run.
Loading itself is WP14's and is not repeated.
Line numbers are from `68d35fa`; `SynthAudioProcessor.cpp` is being changed in the working copy, so its numbers will drift.

The user's words on the controller (TODO 59), in short:
- "The first four buttons were loaded. It's not always clear to what they're mapped."
- "The 5 fixed buttons which were not mapped, and MIDI learn didn't work."
- "The tutorial wizard asked me to turn the selector knob, and that didn't work either."
- Most likely an Arturia MiniLab 3, in the app (`build\try\CoolSynth.exe`).

## MIDI learn first

### The path as built

A knob's right-click menu has MIDI learn, Remove MIDI mapping and MIDI controller setup… (`PanelEditor.cpp` 508–510).
- MIDI learn calls `PanelEditor::learn` (692), which puts "MIDI learn Cutoff: turn a knob right, then left · Esc: cancel" on the hint line with no time-out (702) and calls `ControllerSetup::learn` with this instance's `ControllerInput` as the owner (706).
- `ControllerSetup::learn` (`ControllerSetup.cpp` 294) sets `learningNow`, so the audio thread hands every non-reserved CC and note to the panel (`wanted`, 282; `takesFromSound`, 272).
- The processor's `take` (`SynthAudioProcessor.cpp` 811–840) queues them; `dispatchPendingControllerEvents` gives them to `ControllerInput::handle` (`ControllerInput.cpp` 16), which, while learning, passes them to `ControllerSetup::hear` (331) and nothing else.
- `hear` keeps the control and its values; `finishLearning` (358) waits until the control rests for 0.9 s with four values or more, guesses absolute or relative (`guessEncoding`, `ControllerMap.cpp` 282), and calls back.
- The callback links the setting to the control in the computer-wide map (`ControllerMap::link`, 181), saves `%APPDATA%\CoolSynth\controller.json`, and says "Cutoff: CC 74 ch 1" for 6 s (729).
- Afterwards a turned control goes `take` → `wanted` (it is linked) → `ControllerInput::handle` → `settingFor` → `moveSettingFromController` or `turnSettingFromController` (`InterfaceModel.cpp` 1432, 1456).

Two things feed `take`:
- In the app, the inputs ticked in JUCE's Audio and MIDI settings (the holder's `MidiMessageCollector`).
- The MiniLab 3 driver's own port, but only for what it does not decode (`MiniLab3Driver.cpp` 216–249, `pushLiveMidi`).
- In a host, what the host routes to the track.

### Every way it can look as if it does not work

The MiniLab 3 driver takes the MiniLab's knobs, faders, browse knob, its press and Shift before the learn can hear them (K8).
- The driver opens the MiniLab's DAW port itself, switches that port off in the app's own MIDI inputs (`MiniLab3Driver.cpp` 121–122), decodes each control (`MiniLab3Protocol.h` `decode`, 164) and calls the panel's actions directly (`apply`, 255–313).
- Only keys, bend, mod wheel and pressure reach `take` (249).
- So a learn waits for ever while the MiniLab's knob moves whatever knob 1 to 8 holds now; a key pressed meanwhile ends the learn with "Cutoff needs a knob, not a button" (720).
- In a host the same: `take` drops the MiniLab's controls the host passes on while the driver drives (821–826), before `wanted`.
- The driver is On by default (`ControllerSetup.h` 144) and the setup card says "MiniLab 3: handled by its driver, no setup needed" (`Controller.cpp` 297–298), beside "Single control: Right-click a knob on the panel and choose MIDI learn" (315).

The app opens no MIDI input on a first start (K9).
- `createPluginHolder` passes `false` for opening MIDI devices (`CoolSynthStandaloneApp.cpp` 220), JUCE's default off mobile (`juce_StandaloneFilterWindow.h` 78–88, 125).
- Until the player ticks the input in Prefs › Audio and MIDI settings…, a plain keyboard sends nothing: no notes, no learn.
- The MiniLab escapes this only because its driver opens its port itself.

The control is a reserved one.
- Bank select, mod wheel, data entry, NRPN and RPN, sustain and 120 to 127 are never learned (`ControllerMap.cpp` 253–267); `hear` drops them without a word (334).
- A controller whose first knob sends CC 1 waits for ever.

A key or a pad arrives first.
- `hear` takes any note-on as a button at once (336–345); the setting's callback then refuses it ("needs a knob, not a button", 718–722) and the learn is over.

Another CoolSynth gets the MIDI.
- `hear` takes only the owner's input (334): in a host, a learn started in a window whose track is not armed waits while the armed track's CoolSynth hears the knob.

The host does not pass MIDI to the plugin.
- Nothing on the panel shows a CC arriving; the on-screen keys light for notes only.
- In FL Studio the keyboard needs a numbered MIDI port (README 141).

The learn worked, but the knob was the controller's knob 1 to 8 (K5).
- `link` lets go of the place that control had (`letGo`, 148–160): the hardware knob stops following the card or the macros, and the panel still draws its number on the card.

Not causes, checked:
- The lid: learn has no lid condition.
- The channel: learn hears every channel.
- Relative or absolute: both are learned; an endless knob is also caught later (`ControllerInput.cpp` 40–52).
- A ready profile swallowing the CC: while learning, `handle` gives everything to `hear` before the map is read (19–23).

### The user's four points, each by name

"MIDI learn didn't work."
- The MiniLab driver (On by default) never lets the learn hear the MiniLab's knobs; the hint line says "turn a knob" until Esc (K8).

"The tutorial wizard asked me to turn the selector knob, and that didn't work either."
- Step 1 of 17, Browse knob, listens through the same `ControllerSetup::learn` (`Controller.cpp` 594–613) and the same `hear`.
- The MiniLab's browse knob sends CC 28 in its DAW program (65 one click right, 62 one left; `MiniLab3Protocol.h` 148) and CC 114 in its Arturia program (Arturia's support chart).
- In the DAW program, where the driver keeps it, the driver decodes CC 28 as `mainTurn` and calls `browseKnob` (`MiniLab3Driver.cpp` 297–299): the closed list's cursor moves under the dimmed card, and the step keeps "Waiting for input…" (`Controller.cpp` 527).
- The way out is Skip, Back, Done, × or Esc; a click beside the card is ignored while stepping (832).
- Step 2's press goes the same way and calls `pressMain`, which loads the row the cursor moved to: the sound changes under the setup.

"The 5 fixed buttons which were not mapped."
- With the lid closed, which is how the app starts (`ViewState.h` 55), the eight knobs hold the eight macros (D448; `InterfaceModel.cpp` 1709–1714, 1773–1785).
- 147 of the 209 factory sounds name only four macros or none, and none of those 147 routes macros 5 to 8 (counted in `resources/presets/*.csbank`): knobs 5 to 8 move a macro labelled FREE that moves nothing.
- Glide, Brightness and Space, which knobs 6 to 8 held until today, are still drawn beside the macros in the Always row (`panel-play.png`), so the panel itself suggests they are the fixed ones.
- With the lid open, knobs 5 to 8 hold the card's settings 5 to 8, which a folded card hides under "N MORE"; nothing on the panel moves when they turn, and the value goes only to the MiniLab's screen (`raisePopup` has no reader on the panel).
- A card with four settings or fewer leaves them empty.
- Not the cause: no CC list still names the old three (`ControllerMap.cpp` 403–411, `MiniLab3Protocol.h` 146), and an old `controller.json` keeps its places by the same keys (`knob5` to `knob8`), only their meaning changed.
- Most likely: the lid closed and a four-macro sound.

"It's not always clear to what they're mapped."
- With the lid closed nothing marks the macros as the controller's, and 5 to 8 read FREE.
- With the lid open the followed card has an outline and the numbers 1 to 4 on its four knobs; 5 to 8 show only when the card is unfolded (`Rack.cpp` 1282–1312, 2574–2593).
- A learned setting has no mark at all; only its menu row shows "CC 74".
- The numbers come from the page, not the map, so a knob taken by a learn still shows its number (K5).
- The MiniLab's screen names the card with the lid open; with it closed it shows the sound list, and a turned free macro pops up as "Macro 5" where the panel says FREE.

One cause for all four?
- It holds for three: the learn, the selector step and the step after it all fail because the driver takes the MiniLab's controls before the learn's path.
- It does not hold for knobs 5 to 8: those reach the panel through the driver like 1 to 4 and are dead because of what they hold (D448 and the free macros).

### Most likely on a first try

With a MiniLab 3 in the app: the driver (K8), then the free macros (K10).
With any other keyboard in the app: no MIDI input ticked (K9); a known one is even announced "detected and mapped" while nothing arrives.

### What a headless test can prove

The MCP's `controller` tool (`CoolSynthTools.cpp` 530–603) builds a `ControllerEvent` and calls `ControllerInput::handle` directly (592).
- It covers the map, the places, the pages, the encodings and the learn's judging once a message has arrived.
- It does not cover the MIDI input being open, the processor's `take` with its `wanted`, `takesFromSound` and the MiniLab filter, or the MiniLab driver, which never calls `handle`.
- Its answer "A learn was listening: it heard it" is printed even when `hear` refused the message (reserved, other owner).
- So every test through it passes while the MiniLab fails; no test touches `MiniLab3Driver` at all.

What would prove each:
- K8: a test seam on the driver that feeds a DAW-program CC 86 into `handleIncomingMidiMessage` and `apply` while a learn listens, and asserts `hear` got it; and through `processBlock` with the plugin's driving flag set, that CC 86 from the host reaches a learn.
- K9: a check that the holder is made with MIDI inputs opened, or a first-start helper with its own test; the real proof needs a keyboard.
- K10: a model test, lid closed, Reese loaded, knob 5 turned: no parameter but `macro5` moves and no routing reads it.
- K5: a map test, a ready profile's knob 1 learned to Cutoff, then the rack's number for knob 1 and the place link compared; then Remove, and knob 1 turned.
- Reserved CCs and keys during a learn: `hear` with CC 1 and with a note, and the notice text read back.

## The findings, most serious first

Grades: loses the player's work or shows something untrue; blocks a common task; confuses but recoverable; polish.

### K1, bug, loses work: a refused project is overwritten by the next save, and the next version will refuse every 0.9.0 project

The player opens an older project: the hint line says "Project from an older CoolSynth version: sound not loaded." for 9 s, once, and Reese plays.
- `setStateInformation` returns on any version but 21 (2209–2215); `getStateInformation` has no guard (2181–2185), so the host's next save, or autosave, writes Reese over the project's sound.
- A wrong state type, a missing parameter or a failed apply returns with no word at all (2204–2205, 2218–2223).
- The notice goes to the hint line, under the browser (WP14 F8), and only once a window opens.
- The version rises with every parameter change (D375, no migration): the first 0.9.x that adds a parameter refuses every project made with 0.9.0, and then overwrites it.
- Test: a state of version 20 into a processor, then `getStateInformation`, and compare with the input.
- Fix: keep a refused state as it came and hand it back in `getStateInformation` until the player loads something on purpose; show a lasting line on the panel ("This project's sound needs CoolSynth 0.x; nothing was changed"); and from now on migrate state versions (new parameters at their defaults) instead of refusing.
- Not taken: refusing as now and warning only (the next save still destroys it).

### K2, bug, loses work: closing the window during a ▶ preview keeps the previewed sound

The player previews a sound in the browser and closes the window, or quits the app.
- `Browser::hide` ends the preview (`Browser.cpp` 2335–2340); `~Browser` and `~Board` do not (2285–2289, `Board.cpp` 199–210).
- The previewed sound stays loaded; the app saves it on quit and the project saves it; the sound in work lives only in `previewState` and is gone with the process.
- In a host the stale `previewState` stays (`keepSoundForPreview` keeps an old one, 1705–1706); the next preview's end brings back the sound from before the first, dropping everything done in between.
- Test: `keepSoundForPreview`, load another sound, destroy the editor, then `getStateInformation` and `previewKeeps()`.
- Fix: end the preview in the editor's destructor and before any state save.
- Not taken: saving the sound in work instead of the preview while one plays (two truths at once).

### K3, bug, shows something untrue: a host's restore writes the settings in id order, WP14's F9 again

Fixed by WP14 bundle 1 (a61983d), which landed while this was written: `applyParameterStateXml` now writes each slot's type first. Kept here for its test.

`setStateInformation` goes through `applyParameterStateXml` and JUCE's `replaceState` (2543–2553), which writes each child in the tree's order, built from a `std::map` by id (`juce_AudioProcessorValueTreeState.cpp` 421–436).
- `pA.g1.p1` is written before `pA.g1.type`; while the slot is still a Kick, its P1 snaps to 0 or 1 (`SlotParameters.cpp` 212–216).
- Paths: a host's undo or preset into an instance playing Succession 808; leaving a ▶ preview of Succession 808 (`endPreview`, 1717–1724); the list's Undo row (1698); a whole saved sound (`loadMySound`, 2412).
- A fresh project is safe: it starts on Reese.
- WP14's F9 fix names `loadIntoLayer` and `copyLayerValues` only.
- Test: Succession 808 loaded, then a state of Steinway Grand restored through `setStateInformation`: G1 must play Steinway.
- Fix: in `applyParameterStateXml`, write every slot's Type first, then the rest, as the F9 fix does for loads.
- Not taken: a special case for the Kick (the next type-dependent snap would come back).

### K4, bug, loses work: a saved sound named "Init" reopens as Reese

"Init" is what many players call a sound they start from scratch.
- `isUntouchedDefault` takes any unedited sound named "Init" for the old built-in default (`SynthAudioProcessor.h` 83) and `setStateInformation` loads Reese over it (2278–2280); the app does the same on its next start.
- `MySounds::cleanName` allows the name (`MySounds.cpp` 44–47).
- Test: save "Init", `getStateInformation`, a new processor, `setStateInformation`: the name must be "Init".
- Fix: only a state with no `layerA` attribute and no saved-sound path is the old default.

### K5, bug, shows something untrue: learning a setting on the controller's knob 1 takes it from the panel, and Remove leaves it dead

The player learns Cutoff, or Macro 1, by turning hardware knob 1 of a ready profile (Launchkey, MPK, the MiniLab with its driver Off).
- `ControllerMap::link` lets go of the place that control held (181–188, `letGo` 148–160).
- Knob 1 now moves Cutoff whatever card is open, while the panel still draws "1" on the card's first knob (`Rack.cpp` 1295–1300 reads the page, not the map).
- Remove MIDI mapping (`PanelEditor.cpp` 551–556) forgets the setting and leaves the control linked to nothing: knob 1 is dead until the profile is loaded again, which also drops every other own link.
- The map turns from "detected" into a saved custom one, so a later profile update never reaches it.
- Learning Macro 1 on knob 1, the most natural first learn, does exactly this.
- Test: in the map tests, as described above.
- Fix: a setting learned on a place's control overrides it while the setting's card or macro is in view and gives it back on Remove; or refuse with "Knob 1 already follows the card. Use another control or remove it in the setup card."
- Not taken: silent stealing as now.

### K6, bug, shows something untrue: after a host restore the list's Undo row offers the edit from before

- `setStateInformation` clears the undo history (2276) but not `editRecall` or `previewState`.
- "Undo: back to X (edited)" then offers a sound from before the restore, and applies it through K3's order.
- Test: an edit, a load (the row appears), `setStateInformation` of another state: the row must be gone.
- Fix: clear both in `setStateInformation`, except when `endPreview` calls it (it sets them itself).

### K7, bug, shows something untrue: a saved sound whose file is gone is taken for the factory sound of the same name

- A project keeps a saved sound by its full path (2498–2506); when the path is not there (another computer, a rename in Explorer), `restorePlayingSound` and the per-layer lookup fall back to a factory sound by name (2470–2487, 2250–2253).
- Save sound fills the name field with the sound's own name (`SaveSound.cpp` 353), so an edited Supersaw is saved as "Supersaw" unless the player types over it, and later reopens as Main Stage's Supersaw: the room line, the browser's mark and ‹ › follow the factory sound, and Revert silently did nothing (1432–1434; a61983d changed Revert, not the lookup by name for a saved sound).
- Same family as WP14 F1; fix with it: a saved sound is never matched to a factory one, it is named as saved with "(file missing)"; Save sound proposes "Supersaw 2" when the name is a factory sound's.

### K8, bug, blocks a common task: the MiniLab 3 cannot be learned or set up while its driver is On

See the path above.
- Fix: while a learn listens, the driver hands each control to `ControllerSetup::hear` as a `ControllerEvent` instead of applying it, and it reads `map.settingFor` before its own place, so learned settings act; the card stops saying "no setup needed" next to a Start… that cannot work.
- Not taken: greying Learn and the guided setup while the driver drives (the user wants to learn the MiniLab's knobs).

### K9, bug, blocks a common task: the app plays nothing from a plain keyboard until an input is ticked, and a known one is announced as mapped

- No input open on a first start (see above); README says Prefs › Audio and MIDI settings… "chooses the MIDI inputs" (151), nothing on the panel says none is ticked.
- `lookForKnownController` reads the port list, not what is open, and says "Akai MPK mini mk3 detected and mapped" (`ControllerSetup.cpp` 210–229) while no message from it arrives.
- The setup card's status says "Keys play notes" (`Controller.cpp` 294) either way.
- Fix: open every MIDI input on the first start and each newly plugged one (JUCE's own timer does this when its flag is true), keep the player's later choice; a known controller is announced only when its port is open.
- Not taken: a first-start dialog asking for the input (one more thing between the player and a note).

### K10, design that blocks a common task: with the lid closed, knobs 5 to 8 are dead in most sounds

- See "The 5 fixed buttons" above: 147 of 209 sounds.
- For a plain 8-knob controller without faders, the Volume is nowhere on it either.
- Fix: with the lid closed, a knob whose macro the sound does not name or route takes the Always knob drawn next to the macros, 5 Glide, 6 Brightness, 7 Space, 8 Volume, and the macro row says it in that knob's place ("5 · Glide").
- Not taken: the 8 macros only, as built; four fixed knobs always (D448's option not picked, and it would take layer B's macros 5 to 8 from the 62 sounds that have them).

### K11, design that confuses: nothing on the panel says what each hardware knob holds now

The user asked for "a better visual view of what is now mapped".
- What there is: the outline and 1 to 4 on a folded card; 1 to 8 on an unfolded one; nothing with the lid closed; nothing for a learned setting; no list of mappings (the card counts them: "Custom mapping: 15 controls", `Controller.cpp` 292).
- Others: Bitwig's Remote Controls pane shows the eight current controls, each coloured as its hardware control; Komplete Kontrol's keyboard shows each knob's name and value and the page as current/total; Live's MIDI Map mode tints every mapped control and its Mapping Browser lists them with a delete key; Diva and Hive list them in a MIDI table.
- Fix: a "Knobs" strip under the top bar while a controller is set up, eight names and values, the page as 1/3, in the controller's place colour, lit for a moment when a knob turns; numbers on the macros with the lid closed; a small CC mark on every learned knob; a list of all mappings in the setup card, each with Remove.
- Not taken: the MiniLab's screen as the only view (only MiniLab owners have it).

### K12, design that confuses: Save sound is found only in Preferences

- The only entry is Prefs › Sound › Save sound… (`Prefs.cpp` 197, `PanelEditor.cpp` 89); no Ctrl+S, nothing near the name, the browser's My sounds says "Save sounds with Prefs › Save sound…" (`Browser.cpp` 1596).
- "(edited)" on the name is a good dirty mark, but it leads nowhere.
- Others: Serum 2 has a disk button left of the preset name; Massive X a Save button in the header; Surge XT a Save button, Ctrl+S and an asterisk on the name.
- Fix: a Save button beside Revert in the top bar and Ctrl+S, opening the same box.

### K13, design that confuses: a learn that hears nothing never says why

- The notice stays until Esc (`PanelEditor.cpp` 702, time-out 0); reserved CCs, another instance's input or a closed input all look the same.
- Fix: after 5 s of nothing, say the likeliest reason in plain words: "Nothing received. In the app: Prefs › Audio and MIDI settings…" or "The MiniLab's driver has its knobs", and name a reserved CC when one arrives ("CC 1 is the mod wheel; it stays the sound's").

### K14, design that confuses: the guided setup takes a key as a button for good

- Steps Browse knob press, Page button, Shift and Back accept any note (`hear`, 336–345); a player without such buttons who presses a key links that key, and `takesFromSound` keeps it from the sound in every project of the computer.
- Seventeen steps, the hardest first (Browse knob), and leaving half way keeps what was learned with no way to drop only that (Remove all mappings… drops everything).
- Fix: refuse notes on the channel the keys just played and say "That was a key"; put Knob 1 first and the browse knob after the knobs; Cancel puts back the map as it was before Start.

### K15, design that confuses: a missing sample file looks loaded, and a project carries no samples

- The card shows the file's name (`InterfaceModel.cpp` 926–932) and the slot is silent; the "not found" status exists (`UserLibrary.cpp` 514) but only the MCP reads it.
- A project and a saved sound keep the file's path inside the User folder, not the audio: a project given to someone plays silence where the files were.
- Others: Vital always writes wavetables and samples into the preset; Serum 2 embeds them on request.
- Fix: "missing" on the card in place of the name, with the path on hover; an "Include my samples" choice in Save sound.

### K16, design that confuses: host parameters are named by slot type and repeat

- Generic settings take the current type's name and "P1" to "P12" when unused (`SlotParameters.cpp` 253–258); Type, Level, Pan, Octave carry no layer or slot (293–327).
- A flat host list shows many "Type", "Level" and "Cutoff"; an automation lane of "Cutoff" follows `pA.p2.p1`, and after a sound with another filter type it drives that type's first setting under a new name.
- The macros, Glide, Brightness, Space and Volume come first (README 139): automate those for anything that must survive a sound change.
- Fix: prefix every slot parameter with its place ("A P2 Cutoff", as "A G1 On" already is, D391); say in the knob's Host › menu when the lane will follow the slot, not the meaning.

### K17, latent bug, shows something untrue: the Revert record and the host's program numbers are factory indices

- The record keeps `program` (1391–1398) and the host's programs are the bank's order (1181–1190); the state version does not rise when sounds are added.
- The first release that adds a factory sound makes old projects' Revert and stored program numbers pick other sounds.
- WP14 bundle 1 (a61983d) replaced the record with snapshots, which removes the first; the second needs the room and name in place of the index.

### Polish

- Ctrl+Z and Ctrl+Y are always taken, even with nothing to undo (`PanelEditor.cpp` 363–381): with focus on the panel, the host's undo is unreachable; mapping changes are no undo step either (TODO 53 makes this worse in hosts that keep Ctrl+Z, as Live does on Windows).
- With the lid closed the arrow keys load sounds as they move (393–400): an arrow meant for the host changes the sound.
- The window always opens at scale 1 (116–120); the lid, the tab and Into are not kept with the project.
- Prefs says "MIDI controller: None" while the MiniLab driver drives it (`Prefs.cpp` 354).
- "MiniLab 3 is in use by another app: notes only." (`MiniLab3Driver.cpp` 136) is untrue in the app, where nothing then arrives.
- The MiniLab's browse knob learned with the driver Off is guessed as binary offset; its DAW program sends 62 for one step left, so left turns go two steps.
- The host's preset field is not told about a load (no `withProgramChanged`; `currentProgram` stale after saved sounds).

## What works well, leave it

- "(edited)" on the name, per layer, kept in the project.
- The app keeps the sound in work across quits by itself.
- Save sound's Replace asks first and moves the old file to the Recycle Bin; Delete does too; Rename follows the playing sound and Revert's record.
- Locks, macro names, held macros and each layer's own files come back with the project.
- One controller map for the computer, as Vital and u-he keep theirs.
- The learn's own words while it hears ("CC 74 ch 1 received. Turn the other way, then release") and its encoder guessing.
- The page numbers on the followed card, and D448's MiniLab screen with the lid open.
- Parameter ids are stable across versions; renames are told to the host (VST3 from the timer, as Live needs).

## What other synths and hosts do

- Surge XT: MIDI Learn and Abort MIDI Learn in the knob's menu; the learned CC beside "Clear Learned MIDI"; mappings saved as named profiles; an asterisk on a changed patch, Save and Ctrl+S. surge-synthesizer.github.io/manual-xt.
- Vital: "Learn MIDI Assignment" and "Clear MIDI Assignment"; mappings global in its config; presets carry their wavetables and samples. github.com/mtytel/vital (`midi_manager.cpp`, `load_save.cpp`).
- Serum 2: MIDI Learn in the knob's menu, the map saved with the session; a disk button beside the preset name; embedding user files is a choice. xferrecords.com/web-manual/serum-2 (using-knobs-and-sliders, saving-changes, embedding-content-when-saving-a-preset).
- u-he Diva and Hive: MidiLearn and MidiUnLearn in the knob's menu, a MIDI table listing every mapping, one global file. u-he.com Diva and Hive user guides; kvraudio.com forum, Urs Heckmann.
- Pigments: Learn mode colours learnable controls purple and mapped ones red; named MIDI configs; Arturia keyboards map themselves. forum.arturia.com; Pigments manual 3.5.
- Massive X: Save in the header, a replace prompt, factory presets read-only. docs.native-instruments.com, Massive X manual.
- Bitwig: the Remote Controls pane, eight slots coloured as the hardware, pages by name. bitwig.com/userguide/latest/midi_controllers.
- Ableton Live: MIDI Map mode tints mappable controls blue; the Mapping Browser lists and deletes mappings; on Windows Live keeps Ctrl+Z, arrows and Escape from plug-ins unless an Options.txt flag is set. ableton.com/en/manual/midi-and-key-remote-control; help.ableton.com 6003224107292.
- Komplete Kontrol S MK3: each of the 8 knobs' name and value on the keyboard, pages as current/total. docs.native-instruments.com, Kontrol S MK3 manual.
- Reaper: "Send all keyboard input to plug-in" per plug-in; FL Studio: "Typing keyboard priority" in its wrapper.
- VST3: a plug-in may rename parameters but not change their number or ids (Steinberg, VST3 developer portal FAQ, Communication).
- MiniLab 3: knobs CC 74, 71, 76, 77, 93, 18, 19, 16 and the browse knob CC 114 in the Arturia program; knobs 86, 87, 89, 90, 110, 111, 116, 117 and the browse knob CC 28 in the DAW program; Shift + pad 3 changes program. support.arturia.com MiniLab 3 General Questions and DAW Integration (read from search excerpts, the pages refuse fetching); Ableton's MiniLab_3 script, github.com/matttturnbull/minilab3.
- Windows: without Windows MIDI Services one program owns a MIDI port. microsoft.github.io/MIDI/overview.

## What could not be judged without a person, a device or a host

- Which program the user's MiniLab was in, whether its driver was On, and whether the lid was open; the code makes the driver and the closed lid the likeliest.
- Whether the user's machine had a `controller.json` from before today.
- What the MiniLab 3 does out of the box (Arturia's pages do not say which program it starts in).
- What happens when an audio or MIDI device is unplugged and plugged back in the app; JUCE reopens the inputs it read from the saved setup, and CoolSynth says nothing either way.
- How Live, Cubase, FL, Bitwig and Reaper handle the renamed parameters, the keys and the window size.
- Whether a host re-sends the program number after restoring a project (with the stale `currentProgram` it would load a factory sound over it).
- Narrator in the setup card and Save sound.
- Every finding here is from the code; none was tried on a device or in a host.

## Found out, by the builder

- K8, the true cause: the learn and the setup's steps hear only what reaches `ControllerSetup::hear` through `ControllerInput::handle`, which only the MIDI input feeds.
  - The MiniLab 3 driver holds the DAW port and calls the model's actions itself; in a plugin `take` drops its controls while the driver drives it.
  - So nothing the MiniLab sent on its driver ever reached a learn or the setup; the driver now hands a learn, and a learned setting, each message first.
- U1 and K9: the app opens every MIDI input it has not seen before, as Vital's app and Logic do; one switched off stays off, the MiniLab's DAW port with the driver on and Mackie or HUI ports are left alone.
  - The setup learns which inputs are open, so a known controller switched off is no longer "detected and mapped".
- The browse knob guess: 62 seen with no 63 is offset-gap, the DAW program's own code; one left step is one step now.
- In a host, Ctrl+Z and Ctrl+Y with nothing to undo or redo go to the host, and the closed lid's list takes the arrows only after a click on it; the app keeps both as they were.
- The lid, the tab and the window's scale go with the project as three optional attributes; the format stays 23 and 0.9.0's projects open as before. The app keeps the scale, never the lid (D375).
- The preset field: a timer tells the host when the program moved (JUCE's `withProgramChanged`); a saved sound has no place in a VST3 program list and still shows the last factory one.
- Tests: "Controller: the MiniLab 3 driver, MIDI learn and the guided setup (K8)", "Controller: MIDI inputs on a fresh install (U1, K9)", "Loading (0.9.2): the window kept, keys a host gets, its preset field"; each was seen failing first.
- Still not tried on a MiniLab or in a host: the list in `docs/try-checklist.md`, "With a MiniLab 3".

## Found out, by the 0.9.3 builder

- K5: a link's place was dropped by the learn (`ControllerMap::link` removed every setting and place on the control). Now the setting is read before the place, the place waits under it, and Remove gives it back; the card's number hides while the setting holds the knob. As Live's manual mappings over a controller's own.
- K13: the learn heard everything it was given but said nothing when nothing came. After 5 s it says why, by what the app knows: no input on, the inputs on by name, or in a plugin the track's arming and MIDI input. A reserved control (CC 0 and 32, 1, 6 and 38, 64, 98 to 101, 120 and up) is named and stays with the sound.
- K14: the setup took a note on the keys' own channel as a button. A note on the channel the keys last played on is refused: "That was a key". Not built: Knob 1 first, and Cancel putting the old mapping back.
- A learn and a Remove are one undo step each: the step carries the whole mapping as JSON and its undo puts it back (`ParameterUndoHistory::Snapshot::controllers`).
- TODO 60: a saved sound's Sample slots are read by the instrument's name saved beside its fraction, and greyed as a factory sound is; a project keeps a missing saved sound's path in `mySound` and `layerXFile`, and drops the "(file missing)" mark when the file is back.
- The preset field: a VST3 program list must not change (Steinberg's "Presets & Program Lists"), so the factory's 209 keep their numbers (K17) and one entry after them, "My sounds: <name>", is the host's program while a saved sound plays. JUCE's wrapper reads its name through `getProgramName`; picking it in the host loads nothing.
- Tests: "Controller (0.9.3)", "Keeping (0.9.3)" and "MCP server (0.9.3)"; each was seen failing first.
- Still not tried in a host: whether each host reads the entry's new name when a second saved sound loads after the first (the program number does not move).
