# WP15, the first minutes: a UX review of playing

A review of what a newcomer meets in 0.9.0 from the first start to playing, hearing and tweaking with the lid closed.
It changes nothing in the app: it was read from the code and the PanelSnapshot pictures, with no build and no run.
Loading sounds is WP14's and is left out; so are the known items: MIDI learn and knobs 5 to 8 (TODO 59), Save sound only in Preferences and no Undo buttons (TODO 53), Always Glide following the last card, the lid-open keys, the library's loudness spread, Narrator.
The controllers have a review of their own (`WP15-ux-review-keeping-and-controllers.md`).
Line numbers are as read on 2026-12-06; a builder was editing `SynthAudioProcessor.cpp` meanwhile, so its functions are named too.

Grades:
- blocks: stops or misleads a newcomer in the first minute
- confuses: costs time, recoverable
- polish

## The findings, most serious first

### U1, bug, blocks: a MIDI keyboard plays nothing in the app on a fresh install, and the app says it is set up

The player plugs in an Akai MPK mini, starts the app, sees "Akai MPK mini mk3 detected and mapped. Change: Prefs > MIDI controller." and plays: silence.

Why:
- The app makes JUCE's holder with `shouldAutoOpenMidiDevices` false (`CoolSynthStandaloneApp.cpp`, `createPluginHolder`, 214–220), and with no saved setup JUCE opens no MIDI input.
- Nothing else switches inputs on but the MiniLab 3 driver, for its own port (`MiniLab3Driver.cpp`, 58, 374).
- `ControllerSetup::lookForKnownController` (`ControllerSetup.cpp`, 203–231) reads every port on the computer, opened or not, and posts the notice.
- Keys and knobs both reach the panel only through the opened inputs (`processBlock`, `enqueueControllerEvent`).
- The README promises "Any MIDI keyboard plays CoolSynth" and that the known ones "set themselves up when plugged in".
- The fix is two clicks away, PREFS › AUDIO AND MIDI SETTINGS… and a tick, but nothing points there.

Why no test caught it: the MCP's `controller` tool puts its messages straight into the holder's collector (`CoolSynthStandaloneApp.cpp`, 139–143), past the closed input.
The user's own machine has a settings file from earlier versions with inputs ticked, so it does not show there either.

To prove it headless:
- Move the app's start into a function that takes the device manager and the list of ports, run it with a fake list of three ports and no saved setup, and check which are enabled: none.
- Check the notice from `lookForKnownController` is posted for a port that is not enabled.
- By hand: rename `%APPDATA%\tomcoolpxl\CoolSynth.settings`, start, play.

Fix: on a start with no saved MIDI setup, enable every input except the MiniLab's DAW port, keep the player's ticks after that, and name the inputs in use under PREFS › AUDIO AND MIDI.
- The notice then says "detected and mapped" only for an input that is open; for a closed one, "MPK mini found but not switched on: Prefs > Audio and MIDI".
- Not taken: JUCE's own auto-open, which enables every port again at each start, overrides the player's unticks and fights the MiniLab driver for its port.

### U2, bug, blocks: no sound device, or a lost one, gives silence and not a word

The player clicks a key: it lights orange, the meter stays dark, nothing is heard, and nothing says why.

Why:
- `maybeApplyPreferredAudioBackend` (`StandaloneAudioSupport.cpp`, 130–188) tries three Windows Audio modes and DirectSound, and may end with no device, silently.
- `captureAudioDeviceSnapshot` (63–128) already works out "No output device available" and "Remembered configuration unavailable", but nothing in the panel calls it.
- The only traces are "0/0 VOICES" and "CPU 0%" in the top bar, which stay at 0 because `processBlock` never runs (voices are stored at the end of it).
- The same holds when headphones are unplugged or another program takes the device in exclusive mode.
- Surge XT shows "Audio Output Unavailable" in place of its output meter; Pigments' audio settings have a Test Audio button.

To prove it headless: with the editor made and `processBlock` never called (as in the snapshot tests), read every text the board's map gives: none mentions sound output.
- And a check that `captureCurrentAudioDeviceSnapshot` has no caller under `src/plugin/` (a grep in the test, or a test-only hook).

Fix: a lasting line on the hint line and in Preferences beside AUDIO AND MIDI when no output is open ("No sound output. Prefs > Audio and MIDI"), and the same when a device drops; a "Test sound" in Preferences.
- Not taken: a dialog at start, which blocks a player who only wants to look.

### U3, design gap, blocks: the computer keyboard does not play, and the keys a player tries do other things

A player without a MIDI keyboard can play one note at a time with the mouse.
- No chord can be held: there is no Hold on the panel and no typing keyboard.
- Chord LEARN cannot hear a chord; the arp gets one note; LATCH cannot add a second.
- Letters do nothing.
- Up, Down, Page Up and Down, Home and End load sounds; Enter loads the list's cursor; Backspace and Escape go back a level (`PanelEditor::keyPressed`, 382–404).
- So a player who tries the arrows to "go up an octave" changes the sound.

Why:
- The computer keyboard as piano keys is TODO 34, parked since 2026-11-21 and never built.
- JUCE's keyboard would do it out of the box; it is switched off (`KeysRow.cpp`, `FlatKeyboard`, `setWantsKeyboardFocus(false)`, 440).
- Hold and octave exist in the model, `InterfaceModel::toggleHold` (484) and `shiftOctave` (491), and nothing calls either: they are left from the old panel. The keys always show C2 to B6.
- Surge XT has typing on by default in its app; Vital and Pigments play A to ; with Z and X for the octave; Pigments' first-start text tells the player to use the computer keyboard.

To prove it headless: an editor with the lid closed, `keyPressed('a')`, then the processor's clicked-key queue: empty; `keyPressed(downKey)`: the patch name has changed.

Fix: TODO 34 as researched: the A row white keys, the row above black, Z and X octave, C and V velocity; on in the app, off in a plugin where the host has its own; an octave shown on the keys (C labels).
- The list's arrow keys only while the list has the focus (a click on it gives it), so typing never loads a sound.
- A HOLD cap by the keys for mouse players, wired to the existing `toggleHold`; or the dead code removed.
- Not taken: mouse only and a line saying so; it leaves the arp, Chord learn and chords out of reach.

### U4, bug, confuses: after the lid has been open on a smaller screen, the closed window comes back smaller; open, its foot is under the taskbar

On a 1920 × 1080 laptop at 150 % (1280 × 720 for the app), opening the lid scales the window to fit; closing it keeps that scale, so the closed window is about 64 % of its design size, about 815 × 391, its 9 px labels drawn at about 6.
- On a 1080p screen at 100 % the same happens at 95 %.
- With the lid open, the window's own title bar is not counted, so its last 26 px or so, the keys, sit under the taskbar.

Why:
- `PanelEditor::fitToDesign` (140–173) takes the scale from the height shown now over the old design height; the scale the screen forced on the open lid becomes the player's scale.
- `screenHeight` (131–138) is the display's work area, while the editor sits in a window with a title bar; `keepOnScreen` (175–187) then puts the window's top at the screen's top and its foot past the work area.
- The size the player chooses is not kept between starts either (`docs/interface-v3.md`, "the size chosen is not kept").

To prove it headless: a test-only screen height (as `hostMenuForTesting` is a test seam), 700; open the lid, close it; the editor's height should be 614 and is about 398.
- The title bar: the same seam with a frame of 26, and the window's bottom checked against the work area.

Fix: keep the player's chosen scale apart from the scale shown; the screen only lowers what is shown, and the closed face goes back to the chosen scale; count the window's frame in the room; remember the chosen scale on the computer, as the theme is.
- Not taken now: fixed zoom sizes in a menu (Serum 2, Pigments, Hive, Massive X do it); they can come later on the same kept scale.

### U5, design, confuses: the same keys work a knob or the sound list, by a focus the player cannot see

After a mouse click on a knob, the arrows, Page keys, Home, End and Delete work that knob: End puts VOLUME at +12 dB, Home at its bottom.
After a click on anything else (a cap, a piano key, the panel) the same keys move the sound list and load sounds.
The focus mark hides after a mouse click, so nothing shows which.

Where: `Knob` takes the focus on a click (`Knob.cpp`, 51), `Board::keepsKeys` keeps it there (902–913), `focus::noteMouse` hides the mark (`Board::mouseDown`, 919), the key steps are `SettingValue.h` 56–64.

To prove it headless: a mouse-down on `volume` through the board, then End: VOLUME reads +12.0 dB, and the focus mark is not shown; a mouse-down on the keyboard, then Down: the patch name changed.

Fix: a knob clicked with the mouse does not take the keys until a key is pressed while it shows the mark (show the mark on that key first, act on the second); with U3's fix, the list takes its keys only when focused.
- Not taken: no keys on knobs at all; WP12 needs them for keyboard and screen-reader players.

### U6, bug, confuses: a soloed layer stays soloed with the lid closed, and the closed window shows nothing of it

Solo is set in the layer tab's menu (lid open) and is cleared only by RESET SOUND… (`SynthAudioProcessor::resetSound`, the only `setSoloLayer(-1)`).
- It stays through loads and through closing the lid.
- The closed window has no SOLO or MUTED anywhere: the tags are on the lid's tabs only (`Editor.cpp`, 419–425).
- The glass still draws the silent layer's row as playing (`PlayStrip::pictureNow` reads empty layers, not solo), and LAYER A and LAYER B look the same.
- The engine drops the other layer to -100 dB (`SynthAudioProcessor.cpp`, `settings.mix ... levelDb = -100.0f`, about 3340).
- A player who soloed B, closed the lid and loaded a sound into A hears nothing of it.

To prove it headless: solo layer B, close the lid, load Reese into A; the board's map: no word "solo" or "muted" on the closed window, and the glass's text lists A's blocks.

Fix: on the closed window, the muted layer's glass row dimmed with MUTED at its letter, and SOLO B on the room line; a whole-sound load ends solo.
- Not taken: Solo kept as now and shown only with the lid open.

### U7, design gap, confuses: the tempo cannot be set in the app, and sounds change it

The tempo well, "120.0 BPM", looks like the sound's name well beside it, which opens the browser; it takes no click, drag, wheel or typing.
- In the app the tempo is the sound's `arpInternalTempoBpm` (`processBlock`, `tempoNow`, about 1047).
- A sound with its arp on brings its own tempo (`loadIntoLayer`, `id == ids::arpInternalTempoBpm && newArpOn`, about 1821), which then drives the arp, synced LFOs and delays of the sounds after it.
- The player cannot set the arp's speed to a song or a drum machine.
- D235 decided a tap tempo, the tempo the app's and kept through sound changes (TODO 25); it was never built.

To prove it headless: load a sound with the arp on and another tempo: the reading changes; then a click, a wheel notch and a double-click on `tempo`: the value stays.

Fix: D235 as decided: the well is a value (drag, wheel, double-click to type, right-click for Tap), kept through sound loads; a sound marked to bring its own tempo is the exception. In a DAW the host's still wins.
- Not taken: leaving it display-only.

### U8, design, confuses: a macro does not say what it moves

WARMTH, THICKNESS, TAIL and VIBRATO have a name and a value; the hint line says "Warmth: 42 % · drag · Shift: fine · double-click: reset · right-click: menu" (`Knob::hint`, 341).
- Nothing on the closed window shows what turns, and no knob there takes modulation, so nothing moves but the sound and the glass's traces.
- With the lid open, rings show on the moved knobs, two at most each and only on the shown layer's tab.
- Pigments rings a source's targets on hover, Massive X marks them red, Surge XT highlights them, Serum 2 lists a knob's sources in its tooltip.

To prove it headless: the hint of `macro.1` on Supersaw names no target.

Fix: the macro's hint lists its targets from the routings ("Warmth moves A · P2 Ladder Cutoff +40 %, B · Amp Level −10 %", cut as the "mod:" list is); with the lid open, pointing at or turning a macro lights its rings at full strength.
- Not taken: a macro page with a list of targets: more room and one more place to look.

### Polish

U9: the mouse plays louder at a key's foot and softer at its top.
- JUCE's keyboard takes the velocity from the click's height (`KeyboardComponentBase::remappedXYToNote`, 250 and 268); a click in the top third of a black key is velocity 40 or less.
- Pigments does the same and says so; here the hint is "Keys · click: play" and the docs say "played with the mouse". The MCP plays at a set velocity, so no test hears it.
- Fix: say it on the hint line, "Keys · click: play, lower is louder". Not taken: one fixed velocity, which loses the expression.

U10: help is the hint line alone.
- No manual, no link to it, nothing on the first start, no About beyond the version in Preferences.
- Surge XT opens a control's manual entry with F1; Pigments has Help and tutorials in its menu.
- Fix: MANUAL in Preferences' head opening `docs/interface-v3.md`'s page online, and F1 on a pointed control opening its section. Not taken: a first-run tour.

U11: small type, and the size is chosen again at every start.
- Labels are 9 to 9.5 px (`Parts.h`, 29–43; capitals about 6.5 px), the glass's tags and PITCH and MOD 8 px; values 10 px.
- At design size on a 100 % screen they are at the edge of easy reading, and U4 makes them smaller.
- Fix: U4's kept scale; a zoom row in Preferences (100, 125, 150, 200 %). Not taken: a larger type in the drawing (a new layout).

U12: lit and unlit say different things in two colours.
- A cap's orange lens means on (ARP, LATCH), chosen (BY ROOM, INTO A) or open (the lid's button); a card's lamp is red when its slot plays; unlit, both are the same dark red (`Skin.cpp` 27, 82–83; `Draw.cpp` `drawLamp`, `drawLens`).
- Every row of the sound list carries an unlit lamp, as if each sound could be switched (`panel-play.png`).
- The arp box's switch reads OFF while off, the word a newcomer may read as an action.
- Fix: one "on" colour; the list's rows without lamps but for the loaded sound's mark (WP14's A and B marks); the arp switch reads ARP with its lens, as the top bar's. Not taken: keep and explain on the hint line.

U13: things that look like controls and do nothing, and clicks that act far away.
- The tempo well (U7), the room line and the voices take no click; a FREE macro looks like a knob and turns nothing.
- The CPU reading opens Preferences.
- A click on a glass block opens the lid, unfolds a card and grows the window by about 466 px (`Board::openCard`).
- Fix: FREE drawn without a pointer, as an empty socket; the glass's click opens the card only after a first click shows "click again: edit" on the hint line, or stays as is with the hint line saying the window will grow. Not taken: no click on the glass.

U14: idle knobs are drawn at 40 % and still turn.
- The arp's five knobs while the arp is off, Pulses to Rotation while Rhythm is Straight (`Knob.h` `idleOpacity`, 173).
- On SILVER their names come to about 2.5 to 1 against the plate, under the 4.5 to 1 asked of text that is not disabled.
- Fix: the knob pale, its name at full ink with "idle" on the hint line as now. Not taken: disable them, which stops presetting an arp before switching it on.

U15: notices hide the hint line's help, and 10 MORE covers it.
- A notice beats the hover words for its 2.5 to 9 s (`HintLine::says`, 213); the controller's notice at start lasts 9 s.
- The Arp box opened by 10 MORE floats over the hint line's middle (`ArpBox.cpp`, 201), where long notices run.
- Fix: the hover words win while the pointer moves, the notice comes back when it stops; the open Arp box ends above the hint line. Not taken: notices in a box of their own.

## Walking the tasks

Play a note with the mouse: works; the key lights and the hint says "Keys · click: play". The height of the click sets the velocity (U9). With no device, the same and silence (U2).

Play from the computer keyboard: not possible; the arrows change the sound (U3, U5).

Make it louder: VOLUME in ALWAYS, 0 dB at four fifths with a mark, +12 dB above; the meter and its red cells; volumes do not mark the sound edited. Works.

Change the character with the macros: the knobs turn and the sound changes; what each one does is a guess (U8); FREE ones do nothing (U13).

Hold a chord and change octave: no Hold and no octave on the panel, and the mouse plays one key (U3).

Start the arp and change its pattern: ARP in the top bar or the box's switch, PATTERN is a stepped knob with its word under it; the speed is the sound's tempo and cannot be set (U7).

Find out what lit and unlit mean: two colours, three meanings (U12).

Open and close the lid: works; on a smaller screen the closed window comes back smaller (U4).

Change the look: PREFS › THEME, at once, both looks complete. Works.

Get back to where they started: Ctrl+Z (no buttons, TODO 53), REVERT (WP14), PREFS › RESET SOUND…, which loads Reese and also ends locks and solo. There is no Init in the top bar; the window size is not kept (U4, U11).

Find help: the hint line only (U10).

## What other synths do

- Typing to play in the app: Surge XT on by default in its app; Vital and Pigments A to ; with Z and X for the octave; JUCE's keyboard has it built in.
- A missing device: Surge XT says "Audio Output Unavailable" where its meter is; Pigments' audio settings play a test sound.
- Macros: Pigments rings the targets on hover; Massive X names a macro after its target and marks targets red; Surge XT highlights them; Phase Plant keeps the names in the preset.
- Knobs: drag, Shift fine, double-click reset, wheel, a value on hover, typing; CoolSynth matches.
- Size: Serum 2 "Set x% as Default", Pigments 50 to 200 %, Hive a default size, Massive X eight sizes, Surge XT a default zoom.
- Help: Pigments' bottom line and Help menu; Surge XT F1 per control.
- Init and undo: Serum 2 and Hive have Init in their menus; Undo and Redo arrows in the top bar in Serum 2, Pigments, Surge XT.
- Arp: TAL-U-NO-LX has ON, HOLD and the sustain pedal as hold on its arp.

Sources:
- surge-synthesizer.github.io/manual-xt and surge-synthesizer.github.io/changelog (1.0.0 to 1.3.0).
- dl.arturia.net/products/pigments/manual/pigments_Manual_7_0_1_EN.pdf, pages 20–29, 37, 47–48, 68.
- forum.vital.audio, "How to use computer keyboard to play notes on free version" and the scaling and skin threads.
- xferrecords.com/web-manual/serum-2: using-knobs-and-sliders, resizing-the-ui, displaying-help-tooltips, undo-and-redo, creating-a-new-sound.
- u-he.com/downloads/manuals/plugins/hive/Hive-user-guide.pdf.
- docs.native-instruments.com/online-guides/massive-x-manual/en: macros, control-elements, massivex-overview.
- kilohearts.com/docs/phase_plant and /host_plugins.
- tal-software.com/downloads/docs/TAL-U-NO-LX-UserManual.pdf.
- JUCE 9, `juce_StandaloneFilterWindow.h` (MIDI inputs not opened on the desktop) and docs.juce.com, MidiKeyboardComponent.
- Nothing found on Diva or a V Collection instrument beyond Pigments' note that Arturia's instruments share their controls.

## What works well, keep it

- The hint line names every control with its value and its gestures, in one grammar, and the Free macro and idle knobs say why.
- Knob gestures are the ones players know from Serum, Surge and Pigments, with typing on the number and one menu everywhere.
- VOLUME with its 0 dB mark and boost, the faders not marking a sound edited, the OUT meter with its red cells.
- PANIC; Pitch springing back and Mod staying; the keys lighting for any keyboard.
- The glass: the sound's chain at a glance, live.
- Two looks complete and switched at once; Escape closing the topmost thing.
- One Preferences for everything, the app's audio and MIDI included.

## What could not be judged without a person or the running app

- Whether Windows Audio's low-latency mode opens on common laptops; when it falls to exclusive mode, other programs lose their sound while the app runs.
- How loud and how even the first notes feel with the mouse (U9), and whether Reese is a good first sound.
- How small the type reads on the user's screens and scales, the real frame height (U4), and whether the 1280 wide window fits a 1280 wide work area.
- Whether the glass's traces still move for a soloed-out layer (U6); the code mutes after the voices.
- Whether a newcomer reads the glass as clickable, the lamps as states, the macros as the main controls.
- U1 on a clean profile with real keyboards, and whether it explains any part of TODO 59 (the user's knobs did move, so not their case).
- Narrator.

## Found out, by the 0.9.3 builder

U2, U4 and U6 are built as the paper's fixes say; "First minutes (0.9.3)" and "MCP server (0.9.3)" hold them, each seen failing first.

U2:
- The app asks its device manager each frame: none open, stopped, or no output channel on. The CPU reading then says NO AUDIO in a red of its own (4.7 to 1 on silver, 5.3 on graphite), its click opens Preferences.
- The hint line rests on "No audio output: choose a device in Prefs, Audio and MIDI settings.", said once to a screen reader.
- Preferences names the device under Audio and MIDI, rate and buffer first so a long device name is the part cut.
- Not built: a "Test sound" in Preferences.
- The words follow Windows' own "No audio output device is installed" (https://support.microsoft.com/topic/5504aed3-2c01-4214-89d1-9e8dbe6828e8); Surge XT's "Audio Output Unavailable" could not be found online and stays as the paper cites it.

U4:
- The player's scale is the one kept with the project and the app's state; a size the screen forced is never written over it.
- The frame is the system's (`getFrameSizeIfPresent`), counted in the room; the window is placed with its foot and frame above the taskbar and its title bar in view.
- Kept per project and in the app's last state, as before; not kept per computer.

U6:
- Any whole load ends solo: a factory sound, a host's program change, a saved sound.
- With the lid closed, SOLO A or SOLO B stands in the room line in the layer mode's place; the muted row is dimmed, its traces at 35 %, MUTED under its letter. The letters are `picture.A` and `picture.B` in the map.
