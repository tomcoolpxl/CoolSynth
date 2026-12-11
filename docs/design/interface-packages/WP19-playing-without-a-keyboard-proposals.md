# WP19: playing without a MIDI keyboard, the tempo, the opening (proposals for 0.9.4)

The three picks of 0.9.4 in WP18's plan (D473): the computer keyboard as piano keys (U3, U5, TODO 34), where the tempo sits with Tap (U7, TODO 25, D235), and what the very first start shows (TODO 63, D212).

Three options each, A to C, with one recommended.
Nothing is decided here; the user picks.

The pictures: `docs/design/mockups/coolsynth-etched-094-picks.html`, served at http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-094-picks.html.
One part in one look: `?part=1`, `2` or `3`, and `&look=silver`.
Rendered: `coolsynth-etched-094-part1.png`, `-part2.png`, `-part3.png` in the same folder (Graphite).

## What others do

The computer keyboard as piano keys:

- Ableton Live: the A row plays white keys from C (A S D F G H J K L ;), the W row black keys; Z and X shift the octave, C and V the velocity by 20. Off by default, a switch in the control bar.
  - https://www.ableton.com/en/live-manual/12/routing-and-i-o/
  - The French and German pages name the same keys by position (Q S D F…, W X C V on AZERTY).
- Logic Pro, Musical Typing: the same A row, Z and X octave, C and V velocity; 1 and 2 bend, 3 to 8 set modulation, Tab sustains.
  - https://help.apple.com/logicpro/mac/10.4/en.lproj/lgcpb19cbd34.html
- Bitwig: Caps Lock switches the computer keyboard to notes.
  - https://www.bitwig.com/userguide/latest/user_interfacing
- FL Studio: Ctrl+T turns the typing keyboard into piano keys; its own key rows were not confirmed from Image-Line's manual.
  - https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_shortcuts.htm
- Vital: always on, "awsedftgyhujkolp;'" with Z and X for the octave, read by character.
  - github.com/mtytel/vital, src/common/synth_constants.h and synth_computer_keyboard.cpp
  - Vital's forum has AZERTY players asking for it to follow their layout (threads 6942 and 12826).
- Surge XT: a typing keyboard in the standalone, on by default there and off in the plugin; it ships its own AZERTY table and lets go of held keys when the window loses the focus.
  - SurgeSynthEditor.cpp and SurgeSynthEditor.h in surge-synthesizer/surge
  - https://surge-synthesizer.github.io/changelog/
- VCV Rack: two rows, Z S X D C V from C3 and Q 2 W 3 E from C4, the key left of 1 and the 1 key for the octave, velocity fixed; read by scan code so every layout gets the same shape.
  - https://vcvrack.com/manual/Core and Rack v2 src/keyboard.cpp
  - https://community.vcvrack.com/t/25268
- Arturia Pigments: a computer keyboard in the standalone since 1.1.
  - synthtopia.com, the Pigments 1.1 news item
- JUCE: KeyPress gives characters, not positions; on Windows it goes through VkKeyScan, so it follows the layout's letters. MidiKeyboardComponent's default keys are "awsedftgyhujkolp;".
  - https://docs.juce.com/master/classKeyPress.html, juce_Windowing_windows.cpp, JUCE forum threads 51879 and 10847
- Windows: a scan code is a key's position and stays the same across QWERTY, AZERTY and QWERTZ; MapVirtualKeyEx turns one into the other for the layout in use.
  - https://learn.microsoft.com/en-us/windows/win32/inputdev/about-keyboard-input
  - MDN's KeyboardEvent.code describes the same idea for the web.
- Ghosting: most computer keyboards report only three to six keys at once in some combinations.
  - Microsoft's Applied Sciences page "AntiGhostingExplained", HP's support note on ghosting

The tempo:

- Live: Tap left of the tempo field in the control bar.
  - https://www.ableton.com/en/live-manual/12/live-concepts/
- Kontakt: the master editor has a tempo field and Tap, averaged, and Ext to follow the host.
  - https://www.native-instruments.com/ni-tech-manuals/kontakt-manual/en/the-master-editor
- Surge XT: the BPM sits left of the on-screen keyboard at the bottom of the standalone; it is typed, there is no Tap (issue 7598). Since 1.3.2 the tempo is saved with the patch.
  - https://surge-synthesizer.github.io/manual-xt/
- Arturia: the standalone keeps one tempo for the app, in Audio MIDI Settings.
  - https://www.sweetwater.com/sweetcare/articles/arturia-pigments-3-quickstart-guide/
  - https://forum.arturia.com/t/setting-bpm-in-al-standalone/3620
- Vital: a standalone tempo setting under its menu; players ask for it to be easier to find (forum 2996, 6851).
- Serum 2 and u-he's synths are plug-ins only; no standalone tempo.

The opening:

- Nielsen Norman Group: tutorials shown at the start do not make people do better; help shown in context, brief and easy to skip, works.
  - https://www.nngroup.com/articles/onboarding-tutorials/
  - https://www.nngroup.com/articles/mobile-app-onboarding/
- Surge XT has "Playing Your First Note" in its manual and no welcome screen.
- Vital asks for a sign-in on its first start (forum 7468) and opens on a default sound players ask to change (forum 15103).
- Serum 2 opens on a plain init sound.

## Today's keys

Read from the code; none of them is a plain letter, digit or Space as a shortcut.

- The whole panel (PanelEditor.cpp keyPressed and keyStateChanged):
  - Escape closes cards and boxes.
  - Tab and Shift+Tab walk the controls; F6 and Shift+F6 jump between regions; Ctrl+Tab and Ctrl+Shift+Tab switch the lid's tabs.
  - Shift+F10 and the Menu key open the focused control's menu.
  - Ctrl+F the search field; Ctrl+C and Ctrl+V copy and paste a slot or modulator; Ctrl+Z and Ctrl+Y undo and redo, handed to the host when there is nothing to undo.
  - A small box, Save sound and the browser take the keys while open.
- The sound list, lid closed (in a DAW only after a click on it):
  - Up and Down, Page Up and Down, Home and End move and load.
  - Enter loads; Escape or Backspace go back.
  - A letter or digit jumps to the next row starting with it (SoundList.cpp, 500 ms).
- The browser's lists: letters and digits jump the same way (Browser.cpp TypeAhead).
- The Matrix (Matrix.cpp):
  - The list: arrows, Page Up and Down, Home and End, letters and digits.
  - The grid: arrows, Ctrl+Home and Ctrl+End, Enter takes a knob, Escape lets go.
  - Alt+Down opens a drop list (also Controller.cpp).
- Menus (Menu.cpp): arrows, Home and End, a letter, Enter or Space, Right and Left, Escape or Tab.
- Save sound and small boxes: Enter and Escape.
- A knob or setting (Knob.cpp, SettingValue.h):
  - Arrows, Shift for fine; Page Up and Down; Home and End; Delete resets.
  - Return opens the typing box; Escape closes it.
- A focused button: Return and Space (Focus.h).
- The editor's tabs and the source chips: arrows, Home and End.
- PITCH and MOD strips: arrows.

## Part 1: the computer keyboard

In all three:

- The app only; in a DAW the keys stay the DAW's and nothing of this shows.
- Letters with Ctrl or Alt never play, so every Ctrl shortcut stays.
- A text field keeps every key while it has the focus, and so do an open menu, the browser and the Save box.
- A key held while the window loses the focus is let go.
- Hold is the model's toggleHold, the octave its shiftOctave; both exist and are unused today, and both drop when a MiniLab is connected.
- The arrows load sounds only while the sound list has the focus (U5).
- Keys are read by position (MapVirtualKeyEx and the key state, as Vital polls it), and the panel prints the player's own letters on its keys.

A, on by default in the app, Live's layout (recommended):

- Keys: A S D F G H J K L ; ' white from C4 to F5, W E T Y U O P black; Z and X octave, C and V velocity by 20 from 100, Space Hold.
- Switched on at the first start; KEYS on the hint line switches it off, kept on this computer.
- Shown at the hint line's right before "Hide the keys": KEYS lit, OCTAVE ‹ C4 ›, VELOCITY 100, HOLD; the letters on the keys.
- Before: the letters jumped through the sound list and the Matrix's list with the focus there; they play there now. Space pressed the focused button; it still does while the focus mark shows.
- AZERTY by position: Q S D F G H J K L M Ù and Z E T Y U O P, W and X octave, C and V velocity, as Live's French manual names them.
- Consequence: a newcomer plays at once, on the layout most synths and DAWs teach.
- Side effects:
  - The hint line's words get 842 px instead of 1128; the worst knob hint (474 px) still fits.
  - Typing at the panel plays notes; big chords can drop a note on some keyboards.
  - Build: medium, the key reader, the group, the letters, the saved switch, the MCP's key names, model tests.
- Why: Live, Logic, Vital and JUCE share the layout; Surge XT puts typing on by default in its standalone, and with no MIDI keyboard a default-off switch is a wall.

B, a KEYS switch in the top bar, off by default, with Logic's extra keys:

- Keys: as A, plus 1 and 2 bend, 3 to 8 set the mod wheel.
- Switched by KEYS, a cap with a lens 67 wide, 8 left of ARP.
- Shown: while off nothing; while on, OCTAVE, VELOCITY and HOLD on the hint line.
- Consequence: nothing changes until the player finds KEYS, as in Live and Bitwig.
- Side effects:
  - The top bar's room line drops from 252 to 177 px with Revert; the worst room line (287 px) is cut.
  - The opening must point at KEYS.
  - On AZERTY the number row only works by position.

C, on by default, the two-row tracker layout:

- Keys: Z X C V B N M white and S D G H J black from C3; Q W E R T Y U I O P white and 2 3 5 6 7 9 0 black from C4 to E5; the key left of 1 and 1 for the octave; velocity fixed at 100; Space Hold.
- Switched by KEYS on the hint line or Ctrl+T, as FL Studio.
- Consequence: two and a half octaves under the fingers.
- Side effects:
  - Furthest from the A-row layout most players know; no velocity keys.
  - By letter it breaks worst on AZERTY; by position it holds.
  - The keys drawn are VCV Rack's; FL Studio's own rows were not confirmed.

## Part 2: the tempo

In all three:

- The app's tempo, 40.0 to 240.0 BPM, kept on this computer and through every sound load; a sound no longer brings its own (D235's per-sound flag would change the saved format and stays out of 0.9.4).
- It drives the arp and the synced LFOs and delays of both layers.
- The value works as a knob: drag, Shift for fine, the wheel, a double-click back to 120.0, Ctrl-click or Enter to type.
- Tap: two taps set it, then the average of the last four; a 2 s pause starts again.
- Saved with the app, never with a sound. In a DAW the reading shows the DAW's tempo and Tap is gone.

A, in the top bar, TAP beside the tempo (recommended):

- TAP, 45 wide, sits 8 left of the tempo well, as in Live's control bar.
- Consequence: one place to read and set it, where DAW players look.
- Side effects:
  - The room line drops from 252 to 199 px with Revert; with Part 1 B as well, to 124.
  - Build: small.
- Why: Live and Kontakt put Tap by the tempo field.

B, on the hint line with the keys' group:

- TEMPO 120.0 BPM and TAP join Part 1 A's group; the top bar's well goes.
- Consequence: everything for playing in one row by the keys, as Surge XT's BPM by its keyboard; the room line gains 93 px (345 px).
- Side effects: the hint line's words get 694 px, and the worst knob hint is cut at its end; the tempo leaves the place it has had since 0.3.

C, in Preferences, a TEMPO row with TAP:

- Under AUDIO AND MIDI: the value, TAP and "For the arp, synced LFOs and delays. In a DAW, the DAW's."; a click on the top bar's reading opens Preferences.
- Consequence: the top bar does not change.
- Side effects: Tap is a dialog away; the left column grows by 79 px, the plate to about 540, inside the 546 Prefs.cpp allows (an estimate, not measured in the app).
- As Arturia's standalones do.

## Part 3: the opening

In all three:

- The sound: Quill Tines (Atelier, Keys), in place of Reese.
  - A keys sound sounds right at C4 to F5, where the computer keys sit, alone or as a held chord.
  - It speaks at once (attack 1 ms); the Atelier pads take 0.9 to 3 s.
  - All eight macros are named (Bell, Hammer, Bark, Ring, Grit, Width, Echo, Space); Reese has four FREE ones and is a bass, thin above C4.
  - The user kept it by ear in D421; Atelier is the first room since 0.9.2.
  - It has no layer B, which option B needs.
  - Side effect: D212's start sound and RESET SOUND's target change, one constant.
- The lid closed; the list inside Atelier with Quill Tines marked.
- Shown once on this computer, until the first note from any source; kept with the app's settings.
- The app only; a new CoolSynth in a DAW opens on the same sound without words.
- No dialog stands before the first note.

A, one line on the hint line:

- "Play: A S D F G H J K L on your computer keys, or a MIDI keyboard · More sounds: ‹ › or the list" in place of "Point at a control to see what it does."
- Consequence: the least to build.
- Side effects: small dim words at the window's foot, easy to miss.

B, A and the same on the glass's empty layer B row (recommended):

- In the glass's print, PLAY A NOTE in its amber, from x 44 on layer B's trace middle; gone at the first note, when the glass comes alive.
- Consequence: the pointer sits where the eye goes first, and the first note answers it.
- Side effects: it needs an opening sound without layer B; loading one with a layer B takes the glass line away and leaves the hint line.
- Why: Nielsen Norman Group, help in place and easy to dismiss beats a tutorial at the start.

C, a short welcome on the glass:

- In place of the live picture: a title line, then 1 Play, 2 Change the sound, 3 Shape it, two lines each; ends at the first note, Escape or a click.
- Consequence: the most help on the first screen without a dialog.
- Side effects: it hides the panel's picture of the sound on the first screen; more words to keep right as the panel changes.

## Measures

All at the panel's true size, measured at zoom 1 / device pixel ratio; `window.__test()` returns ok with no fails, on the full page and on each `?part=`.

- Hint line: the keys' group ends at 1145, 8 before the fold's 110 px room; its middle at y 532, the hint line's middle.
  - The group's words and values sit on the fold's baseline (0.00); the hint words sit 2.75 lower, as built.
  - The hint words' room ends 8 before the group.
  - The group starts at 867 (A), 924 (B), 956 (C), 719 (Part 2 B).
- Letters on the keys: white at y 588.5, black at 572.5 (black keys end at 580); baselines spread 0.00; the nearest letter is 5.5 px from its key's edge.
- Top bar: KEYS at x 709, 67 wide; TAP at 799, 45 wide; both top, bottom and baseline 0.00 from ARP's; gaps 8.00.
- Preferences: TEMPO's label on SOUND's line (0.00); rows 58 apart; the value and TAP 16 under the label, as SAVE SOUND…; TAP 6 after the value.
- Glass: the opening line's middle at 89.2 (layer B's trace middle 89), from x 44 to 617; the welcome's columns at 44, 414 and 784, the furthest word ending at 1126, before the meter's patch at 1183.
- Room line with Revert: today 252 px, Part 1 B 177, Part 2 A 199, Part 2 B 345; the worst room line needs 287.

Contrast, lowest per kind (new words must reach 4.5 to 1):

- The group's words on the hint line: 4.79 Graphite, 5.54 Silver, the same as the built hint words and fold.
- The group's values (C4, 100): 11.77 Graphite, 10.37 Silver.
- Letters on the keys: 14.22.
- New caps (KEYS, TAP): 8.47 Graphite, 12.43 Silver.
- The glass's new words: 11.31 (amber), 13.42 (ink).
- Preferences' new label 11.77 and 10.37; its says line 4.79 and 5.54.

## Found out, by the builder (0.9.5)

- Built in 0.9.5 as picked (D474): Part 1 A, Part 2 A, Part 3 B.
- JUCE hands a key press its virtual key, never the key's place. The places are scan codes; Windows' MapVirtualKeyExW turns each into the layout's key, so AZERTY plays the same shape. The tests use a US and a French table; no real AZERTY keyboard was tried.
- A key held while the window loses the focus is let go; the first key after a mouse click only shows the focus mark, and Space is Hold unless that mark shows.
- Measured on the panel's own picture, both looks the same:
  - TAP at x 799, 45 wide, 8 before the tempo at 852; its word's baseline and ARP's agree (0.00).
  - The opening line's ink from x 61 (glass 17 + 44) to 631, its middle at 146 (the drawing 17 + 617 = 634, 146.2).
- SAVE (K12) came after these drawings, 8 after "›" at x 449, 53 wide. The room line loses 61 px more than Part 2 A's 199: the worst room line is now cut with an ellipsis, its whole words on the hint line.
