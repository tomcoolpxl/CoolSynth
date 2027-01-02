# To revisit

Things done or drafted now that will need another look later, and when.
Add a line whenever something is settled for now; take it out when it has been looked at again.

## Papers

- The README's panel chapter and the manual (`docs/drafts/`): drafted before packages 9 and 10.
  - Again after package 9 (drag to modulate) and after package 10 (the glass, the browser, the Arp box).
  - Again before the release, against the app as it is.
  - Those moments passed with 0.9.0. The drafts were last touched for 0.9.5, before 0.10's panel; `docs/guide.md` describes the screen as it is now.

## Open points

- The leftover "not decided" marks in the code (`docs/design/interface-packages/OPEN-POINTS.md`).
  - Again after packages 9 and 10: they replace parts some marks sit in.
- The points the lead settled itself (D415): each can be overruled once seen in the app.

## The app, tried by hand

- The checklist in `docs/try-checklist.md`: tried once the alignment batch was in.
  - Again after each package; add what each package brings.
- Nothing has been tried in a host since Live and FL at package 5. Bitwig waits (D380).
  - Since 0.30.0 (D638), in Bitwig: a polyphonic modulator (an LFO or envelope in the Modulators panel) on A Source 1 Level and on A Filter 1 Cutoff, played as a chord, each note moving its own voice; a modulator on Master Gain for the whole sound; the knob staying put and the sound coming back when the modulator is removed; voices ending with no modulator voice hanging (the note-end CoolSynth tells).
  - And the new names: whether Bitwig lists A Filter 2 Cutoff and the rest, and that a slot's type changed renames its lanes only after the project is reopened (Bitwig is said not to follow renames).

## Screen readers

- The check from the code (`docs/design/interface-packages/WP12-screen-reader-check.md`).
  - Again with Narrator on the running app, and after packages 9 and 10, which add parts.
- Package 12 is proved by its handlers' tests only; none of it has run with a screen reader or in a host (D451).
  - With Narrator on the app: the regions by F6 and Narrator's own region keys (the Play strip is one group to it,
    four regions to F6), a knob's value and its steps, the menus, the dialogs' scan mode with the sections left out.
  - The announcer's UI Automation notices heard at all, MostRecent cutting a line short, nothing said with Narrator
    off; `tools/uia-check.ps1` on the open app (PASS or FAIL).
  - In a host: the keys reaching the window (REAPER's "Send all keyboard input to plug-in", Live, FL, Bitwig), the
    notices from a plug-in's child window, Space still going to the transport.
  - On the Mac: VoiceOver, JUCE's announcement in a host's window, the AU.
- A sound the list's cursor loads is not said, a combination's `uses both layers` notice included (TODO 57): its row
  says the name. With Narrator: whether the replaced layer B is missed; if so, put it in the row's description.
- The rows of Preferences and the controller card are groups for the screen reader only (TODO 56). With Narrator:
  whether scan mode reads each group's label once and not twice.

## Latency

- The audit's numbers are read from the code (`docs/design/LATENCY.md`).
  - Again once `LatencyTests` measures them, and on a real audio device.
- Measured now (D423): 3 samples in a host, one block more in the app; on a real audio device still to do.
- Grain's first grain (D423): since 0.9.4 a note's cloud starts full, with the grains a running cloud would be playing, rising over 5 ms; a tenth of its level after 0.6 ms in the app (was 10.7 ms). Chosen on measurement, never heard by the user. Of the factory sounds Basic Grain changes most (a tenth after 1.0 ms, was 14.5); Paper Lungs and Granular Sky keep their slow attacks. Look again if a grain sound is heard to start with a bump.
  - Not taken: the first grain alone starting at its window's peak (the level then dips until the next grains rise); a grain fade-in apart from its size for every grain, as Ashlight's Fade In (changes the texture of every grain sound, and is a new setting).
- Linux: ALSA alone, JACK not built in. For the Linux session.
- No ASIO SDK (D418). cwASIO (MIT) is the way to ASIO drivers if needed (D419): decide after trying the low-latency modes on the real interface. On an interface whose Windows driver offers no small buffers the app is slower than ASIO would be: measure on a real device.

## Looks picked from drawings

- The buttons' low bevel (D407), the compact bars' orange fill (D414), the glass's shared ground behind sources (D413): picked from drawings; look again in the running app.
- A compact bar whose value does not fit drops its name and cuts the value at its end (D438): picked from a drawing of the Sample card only. The blends and four long choices take the user's short forms instead ("Mtl>Glss 85%", "Tri+Saw+Pls", D439). Look in the app at a Modal or VA blend and at Chip's and FM4's bars.
- A modulated knob's four marks (D422): approved from the explainer, built (WP09); look again in the app with sound playing, the small knob most of all.
- A very narrow card's small knobs are 20 apart: with a ring each over their whole travel, 1.5 apart mark to mark (WP09, measured). Look again if a second ring ever comes to the small knob.
- A drag's frame (WP09, Debug, software renderer at 175 %): a move repaints the board under the copy and the line, 6.0 to 7.6 ms median and 6.5 to 9.3 worst over the source strip in three runs, 2.5 ms clear of it (the drag's own drawing 0.3 ms); its start and end repaint each lit part on its own, 13 ms for ten, against 16 ms as one rectangle. Over WP08's budget of 3: look again in a Release build, and at kept chip pictures if a drag stutters.
- A knob the source already moves does not light during a drag (WP09, the builder's reading): look again if players drop on it to reach its box.
- A ring press (WP09): on the 44 knob the band and body take a press to r + 5.3, the first ring to r + 9, the second to r + 12; on the 18 knob the ring from 8.9 to 12. The builder's measure (D425); look again if players turn the knob when they meant the ring.
- A user's file levelled to -11.5 LUFS, the library's median loud note (D445): the library spreads from -21.1 to -1.4. Look again when the library changes, or if users' files sit loud against the presets.
- A knob's count is left out where "+2" would come within 3 of the next knob's name or 4 of the card's edge (WP09): measured, Cutoff's misses by 8.93 beside RESONANCE, VA's Level's by 0.66 at the card's edge, Drive's fits with 0.34. Look again if players miss it.
- The orange band on Silver measures 2.37 against its ground where the other marks are 3.9 or more: the approved colour; look again in the app. Silver gave way to Ice in 0.10.0.
- The words (`docs/design/interface-packages/WP11-hint-words.md`): the user corrects single lines whenever one reads wrong.

## Built but never tried on the real thing

- A real MIDI controller: the new setup card, the guided setup's 17 steps (WP11), knobs 1 to 8 on the open card's pages of 8 and the macros (the Pinned knobs since 0.10.3) with the lid closed, the Page button, the browse knob stepping through cards, the outlined card. Built from tests only. Try a plain keyboard (MPK mini or Launchkey) and the MiniLab.
- A real MiniLab 3: its pads now do nothing and its pad lights go dark (D406); its screen's new lines with the lid open, the 1.5 s the turned setting stays on line 2, Shift with the main knob paging (WP11). Built from reading the driver and tests only.
- The Novation Circuit / Circuit Tracks ready setup (WP11, D447): from Novation's guides, CC 80 to 87 on channels 1 and 2; never played. The colleague's Circuit in FL also answers whether FL passes its CCs on to a plugin.
- The CLAP pages of 8 (WP11): whether Bitwig lists them and follows `suggest_page` on a card's change (D380). No other host is known to read them.
- The `controller` MCP tool feeds the controller input directly; the route from a real device through the app's MIDI input was read, not driven (WP11).
- The Pitch and Mod strips, the on-screen keys' held colour and the key under the mouse: no test moves a real mouse.
- The effects row changing sizes while a host automates two effects: measured in a test (12.9 ms a tab), not seen.
- The Mac: postponed until this interface is finished (D376). Scattered repaints are expected to cost more there.

## Measured once, close to a limit

- A kit timing test (a kept-image frame, limit 5 ms) failed twice in full runs, at 5.82 and 5.59 ms, and passes alone.
- Filling the live record costs 20.4 µs a block with every slot filled (D423): under 1 % of a core, over the 2 µs first written down.
- Painting what moved with a note held and every slot filled: 4.2 ms against the 3 ms aimed at, in the test's software renderer only.
- The "Hosted VST3" tests end with a leak dump: the plugin's own copy of JUCE's per-thread record. Cause not found.

## Left on purpose, to look at again

- The effects row ends short of the right line (how its three sizes work).
- A voice taken from a sounding note fades 5 ms before the new one starts; Drive's 3.4 samples are not reported to a host (D416).
- Hold and Oct -/+ were dropped with the old panel (D404). The on-screen keys stay on C2 to B6.
- A compact or very narrow card that has a controller's knobs is outlined but its settings are not numbered.
- WP11's builder's calls, each overrulable once seen: a card's pages always numbered (`VA 1` with one page); no Amp or Notes CLAP pages for an empty layer; the Page button goes round, Shift with the browse knob stops at the ends; either Circuit synth's channel turns knobs 1 to 8; only the port `Circuit Tracks` sets the Circuit up by itself; Clear layer keeps the locks; a lock is not an undo step.
- Older saves (0.8.0 and before) are refused with no migration (D375).
- A CLAP host's "reset to default" on a slot setting may go to the default of the slot's old type: the default and the modulatable flag follow the type (WP15 E1), and the wrapper tells the host with an info rescan only (clap-validator's state-reproducibility tests, accepted in `scripts/ci/Validators.py`). Look again when a CLAP host is tried by hand, or when clap-juce-extensions can send a full rescan.
- Short attacks and releases have no floor (D432): a sound with an attack near zero ticks at each note start. Look again if the user hears ticks in a sound they did not make sharp on purpose.
- Gains driven by stepped modulators are not slewed (D432). Look again if a gated or stepped sound crackles in play.
- The 2 ms pitch move on legato without glide is the lead's call, with no source for the time (D432). It changes Slap String, Chip Bounce and Boss Bass most; the user accepts fixes unheard (D435), so look again only if they remark on those sounds.
- A fresh note through a hard-driven Folder starts up to 13.5 % off centre at drive 18 to 24 with Symmetry at either end, the price of taking its opening pulse from 5.4 to 1.7 times the body at worst (D441); a Tube drive up to 12.5 %. Look again if a folded or driven bass thumps at note starts.
- What D431's panel build settled itself where the drawing says nothing (`OPEN-POINTS.md`, "Left open by D431's build"): the keyboard line's strength, the bar's live dot in silver, four curve marks, the fill's tint over a bar's number. Look in the app.
- Melting Carillon and Rolling Tines ring a little louder since the Modal fix (0.63 and 0.2 dB, D437). Look again if the user remarks on them.
- Folded Reese is not in Atelier (D435): never named as kept, and one click remains on a key struck again while ringing.
- The output limiter (D696) has no look-ahead and its threshold is the clip's knee: with every fader at its top, 109 factory sounds keep 340 detector events in all (at most 14 on one, at 10 to 24 dB of reduction), the clip catching what the 0.3 ms attack lets through. A look-ahead (latency on every sound) or a lower threshold (changes every sound peaking from -4.4 dBFS) would remove them; the lead left both. Look again if the user hears crackle while Volume shows "Limit", or when latency is spent on something else anyway.
- The click sweep ran on the engine from before the fixes, and could not drive slot switches, layer level and mute, Stop, preset changes or the host's bypass (`docs/research/engine-click-sweep.md`): run it again on the fixed engine, and cover the rest with tests in the engine.

- A host's bounce waits up to a minute for each instrument still loading or waiting for room (0.9.4, was 10 s), as the renderer does. One the library marked missing because it can never fit in the sample memory planned at the first instrument (D155, D162) still bounces silent; the app's hint line says so. Look again if a bounce is reported silent with memory to spare: the fix is the engine's plan, a change to D155 and D162.

## Sounds

- The factory bank against the sound-design study (`docs/research/sound-design-study.md`).
- The factory bank's review (`docs/research/factory-bank-review.md`): 77 of 139 sounds were drafted and never listened to. Nothing was changed. To put to the user after the brief takes:
  - Four macros of the Basic sounds that do too much or too little. The missing inits are in (D454): each
    generator at its own defaults, no macros; look again if players want the Basics' four macros on them too.
  - The ten weakest sounds: improve or drop. The ten that gain most from one move.
  - Faults measured in sounds the user reached by ear, to confirm by ear first: Tuba in mono, the offset below 10 Hz in DX7 E.PIANO 1, Trombone's peak, Balafon's level.
- The brief takes (`docs/research/sound-study/brief-picks.md`): the kept ones are not in the bank yet.
- 0.9.4's 17 knob repairs and Pure Sub's Punch went in on measurement, unheard (D435, `docs/design/sound-work/`): each sound the same sample for sample at rest. Two knobs changed name: Buzz Drop's Glide is Scoop (glide time is no modulation destination), Pure Sub's "-" is Punch. Basic Wavetable's Grit drives its own ladder rather than adding a Drive insert, which is never sample-exact at rest. Look again if players remark on a knob.
- The 303 and 808 synths: rebuild against the new engine after package 10's engine change.
- Levelled by the whole note (D697), unheard: 70 master gains moved by measurement (71, then five brought 0.5 dB down by the bounce fix, one of them back to its old value). Tremolo Garden sits 6.5 LU under the target, held down by its arp's four keys at C2; a change to the sound would give the level back. Thirteen sounds stay under the target, six at the master's +6 dB top (Vowel Scream needs 11; their layer levels could take the rest) and seven held by the peak rule. Look again at the owner's next listen to the bank.

## Picks made to try first

- The browser opened from a Sample card keeps all three tabs (D417): the user said "let's try it like that first".
- A switched-off slot is left out of the glass (D417): look again once the lamp works, whether the missing block is missed.
- Rename and Delete in a small box (D417), and the stronger border of dialogs and boxes: look again in the app.

- Silver's dark lettering a grade heavier (0.026 em, `kit::silverLetteringGrade`): set to bring its weight, as the eye
  grades grey, to graphite's on the panel's pictures; light letters on silver's glass and screens unchanged. Look in
  the app at 175 %: if still thin, raise it toward the irradiation's extra (Adobe's example goes near a full weight
  more); if heavy, lower it. The theme is one for the process: two windows in different themes share the grade
  of the last one switched. Silver's thin lines are not changed.
  - Gone in 0.10.0: Ice sets its weights by measured contrast and the grade is 0 (WP29, `Board::setSkin`).

- Always Glide follows the layer tab (E10), and a card pressed in the other layer; with the lid closed, the layer
  in view last. Since 0.9.8 it names its layer while both layers play, "GLIDE A" and "A · Glide" (WP27; "Glide A" in 0.10's sentence case). Look
  again if a player turns Glide expecting the other layer.
- With the lid open, Up, Down, the Page keys, Home, End, Enter, Escape and Backspace at the editor do nothing (TODO
  55): the old main knob they turned is gone. Look again if players want the arrows to step sounds with the lid open.

## Found in passing, not fixed

- An unused macro knob's name ("Free") looked lower than the other names on a drawing; the builder says the panel has it on the names' line: check in the app.

## Loading (WP14's bundles and the K bundle, settled by the builder)

- Clear layer on Load into's Whole clears B while B has a sound, else A. Look again if players expect A first.
- The notice "uses both layers: A and B replaced" comes only on a load into one layer. Look again if players miss it on a whole load.
- A greyed sound (its library instrument not installed) still loads, silent where the instrument would play. Look again after the first players without the library.
- The browser's head lines cut the longest name edited with the longest room (279.4 in 245); usual names fit. Look again if a longer room name comes.
- A host's program change from another thread than the message thread loads with no undo step. Look again if a host is found that sends it so.
- Saved sounds from 0.9.0 on and projects from 0.9.0 on load in later versions with new settings at their defaults; nothing has migrated a changed meaning of an old setting yet. Look again at the first version that changes one.

## Editing (WP15's bundles, settled by the builder)

- A host's own reset goes to the type's start only if the host reads the setting's default again when its name changes; JUCE's VST3 wrapper sends it with the name. CLAP and AU hosts not tried. Look again when a host is found resetting to another type's start.
- A lock made on another type replaces the one waiting for the first type: one lock a setting. Look again if players want a lock per type.
- Change type, Paste of another type and Clear remove every routing of the slot, even from Ladder to SVF where Cutoff means the same. Look again if players want same-named settings kept (Bitwig's Replace with).
- After a swap of P1 and P2, the fixed Env 2 and Velocity stay on P1, whatever filter is there now. Look again if players expect the sweep to follow the filter.
- While a knob is held, Ctrl+Z, Ctrl+Y and Ctrl+V are refused with "Let go of the mouse first"; a load the host makes in the middle of a drag cannot be refused, so the drag's rest becomes a step of its own. Look again if a host is seen loading mid-drag, or players expect Ctrl+Z to end the drag and undo it.
- A step's layer for "(in layer B)" is read from its name ("B · …", "layer B"); steps named without a layer (a routing's source or curve, Copy layer, a load) say none. Look again if players miss it on the Matrix's edits.
- The dim Undo and Redo arrows are at 40 %, as a Free macro's knob, under 4.5 to 1: a control that does nothing now. Look again if they read as missing on the user's screen.
- A locked knob's padlock sits on its cap over the pointer's inner third, and the Matrix list's amount bar still types on a double-click of its number. Look again if the pointer reads poorly on the user's screen, or when the Matrix list is next touched.
- A ring takes a press 6 degrees past its drawn ends; a short ring is hard to catch, and the knob takes the rest of the rim. Look again if players miss short rings.
- A chosen source in the modulator row outlines its targets only while the pointer or the keys rest on it, not all the time. Look again if players want it to stay lit.
- A drop near the top goes -25 % for one-way sources only; both-ways sources keep +25 % and swing past the top. Look again if a centred amount reads wrong there.
- A macro's name holds 12 characters, about what its name line holds at the macro's width. Look again if names are cut short in use, or a wider macro strip comes.
- The dot for a hidden modulation sits at the top right of N MORE, 5 px, 3 px from the words. Look again if it is missed on the user's screen.
- Fixed connections and bypassed rows give no dot by N MORE. Look again if players miss Env 2's sweep of P1 on a folded card.
- An off slot's knobs and a Free macro's are drawn at the idle 40 %: about 3.2 to 1 dark and 2.4 to 1 Silver (the 0.9 looks) for their names, under 4.5 to 1, though they still turn. Look again if an off slot's settings are hard to read.
- The modulator row's in-effects view (`modRowFx`, `showEffectsAgain` in Rack.cpp) is no longer reached since a chip unfolds the row. Look again when Rack.cpp is next cleaned.
- Knob names went from 9 to 9.25 px only (9.5 px meets FM4's Algorithm against the screen) and values stay 10 px ("12.00 kHz" fills 54 of its 56 line). Look again when the user approves a short name for Algorithm, or values get fewer digits.
- A Sample setting is still a fraction of the instrument list for the host: a lane recorded now would shift if an instrument were added in the list's middle (saved sounds and projects would not). Look again before the engine's catalogue grows anywhere but its end.
- The host's program list still starts with the Workshop, the panel with the Atelier (K17 keeps 0.9.0's numbers). Look again if players read the host's list and expect the panel's order.
- An effects-row touch from outside waits while the pointer rests on the row, however long. Look again if players miss a card opening under automation they watch.
- The panel counts a controller as set up when any MIDI input is open with mappings kept, not only the controller's own input (K9); in a host every input counts as open. Look again if the marks show for a device that is not plugged in.
- The "→ GLIDE" arrow on a handed-over macro is drawn, 7 px long, head 2.5, stroke 1.2, because the panel's faces have no arrow sign. Look again if the faces change. Gone in 0.10.3: knob 5 is Glide itself (WP31).
- Pads get no mark on the panel: their notes play, nothing on the panel is theirs (MCP says "pads: not used"). Look again if pads are given panel actions.
- The first start after an upgrade from 0.9.0 opens every MIDI input once, as a fresh install does. Look again if a player finds an input they had switched off turned on.
- In a host, the closed lid's list takes the arrows only after a click on it; Tab onto a row works too. Look again if players in a host miss the arrows on the list.
- The window's scale is kept with the project and with the app's last state; the lid and tab with a host's project only, never in the app (D375). Look again if players want the app to reopen as it closed.

## The first minutes, controllers and keeping (0.9.3, settled by the builder)

- No audio output is said by the top bar's "NO AUDIO" in the CPU reading's place, the hint line's resting words and Preferences' line under Audio and MIDI; no dialog opens. Look again if players miss it with the lid open and the pointer on a control.
- The app's window frame is read from the system once the window is on the screen; on a first start the window is made smaller a moment after it opens if it would end under the taskbar. Look again if the first start is seen jumping.
- A size the screen forced is never kept as the player's: a window at the screen's full height whose kept size is larger keeps the kept one. A player who sizes the window to exactly the screen's height on purpose keeps the larger one they had. Look again if that is reported.
- Solo shows as "SOLO A" or "SOLO B" in the room line, in the layer mode's place, and as the other layer's row dimmed with MUTED under its letter. Solo still is not saved, and any whole load ends it. Look again if players want solo kept across sounds, as a mixer's is.
- K5: a setting learned on a hardware knob a card follows moves that setting whatever card is open, as a manual mapping overrides a controller's own in Live; the card's place waits under it and has it back on Remove. Not built: the paper's "only while the setting's card is in view". Look again if players want the knob to follow the cards outside that card.
- K5 holds for the faders too: a setting learned on a fader takes F1 to F4 off its volume until Remove.
- A learn and a Remove are undo steps of the sound's history, and their undo puts the whole mapping back as it was. The mapping is shared by every CoolSynth on the computer: an undo in one window drops a learn made meanwhile in another. A learn undone on a mapping that was a detected profile leaves it saved as the player's. Look again if two windows are used to learn at once.
- K13: the learn says why after 5 s of nothing at all, by what the app knows: no input on, the inputs that are on by name, or in a plugin the track's arming and input. It does not tell a controller's own wrong channel or program. Look again if players report a learn that heard nothing with the reason wrong.
- K14: a note on the channel the keys last played the sound on is refused as a button or a knob, at every learn; before any key, channel 1. A controller whose buttons send notes on the keys' channel cannot learn them. Look again if such a controller is reported.
- A saved sound's library instruments are read with its file when My sounds lists it, and checked against the library each time its row is shown. A saved sound that plays a slot's file of the player's own is never greyed for it. Look again if a missing file of the player's own should grey it too.
- A project's saved sound whose file is gone keeps the path it named, even across another computer, and finds the file when it is back on a later open. The sound is not loaded from the file then: the project's own settings play, as before. Look again if players expect an edited file to win over the project.
- The host's preset field: one entry after the 209 factory sounds, "My sounds: <name>", is the host's program while layer A plays a saved sound (or one a project named that the bank has not). Choosing it in the host loads nothing and the field returns. Not taken: no program list (the host's program changes and K17's numbers go), or renaming a factory entry (Steinberg's program lists are fixed). A host that reads the name only when the program number changes may keep the first saved sound's name when a second loads after it. Look again if a host is seen doing so.

## Playing without a keyboard, the tempo, the opening (0.9.5, settled by the builder)

- The computer keys go by the key's place: each place's scan code is turned into the layout's key with Windows' MapVirtualKeyExW, and a key press whose code is that key plays the place. Tested with a US and a French table in the tests, not on a real AZERTY keyboard. Look again if a layout (Dvorak, a German or Nordic one) is reported playing the wrong note.
- On the Mac the keys still go by the US letters (TODO J2). Look again with the Mac port.
- The velocity steps are 1, 20, 40, 60, 80, 100, 120 and 127, as Live's C and V. Look again if players want finer steps.
- Tap: two taps set the tempo, then the average of the last four; a pause of 2 seconds starts again; 40 to 240 BPM. Look again if players tap slower songs than 40 or want the MiniLab's Tap button.
- The app's tempo is kept on this computer, saved at most once a second, not with a sound or project. Look again with the per-sound tempo flag (TODO 25).
- The opening shows once per computer (`opening.shown`), until the first note from any source. Look again if players miss it on a second computer or after a reinstall that kept the options.
- A macro's hint lists what it moves, largest first, cut to "and N more" as "mod:" is. Bypassed and stale routings are left out. Look again if players want the amounts by sign or by layer.
- SAVE stands 8 after the sound's "›" always, Revert after it; Ctrl+S is the app's only, as a DAW saves its project with it (Surge XT takes it inside a plugin when the host passes it). Look again if players in a DAW ask for Ctrl+S.
- With SAVE the room line has 61 px less: 213 px in the app (138 while Revert shows), 266 in a DAW (191). A line wider than that is cut with an ellipsis and its whole words are on the hint line; a factory room and kind with a velocity split reach 273 px and two rooms with one 300 px, and are cut then. Look again if players miss the layer mode of an edited sound in the app.
- The Pitch and Mod strips follow the wheels the sound hears from a keyboard or the host, channel ignored; the strips' own moves are not sent back to them; a strip held with the mouse does not follow. Look again if a second keyboard's wheels are seen fighting.

## The things that confused, and the leftovers (0.9.6, settled by the builder)

- A DAW lists every layer and effect setting with its place first; under 12 characters of room (VST3's short title) the setting alone. Look again if a DAW is seen cutting the place off where it has more room.
- Where two knobs stand in one Matrix grid column, the upper one's number meets the lower one's tick marks, 0 px apart, as drawn. Look again if players see them touch.
- The grid's long names take two lines, the type 12 px over the setting; the widest line ends at x 151, 62 px before the cells.
- The Matrix list bar's hint reads "double-click: 0", as a knob's reads its default. Look again if players expect the bar's own default.
- A missing user file is looked for once a second, from the panel's timer. Look again if a slow network drive is seen stalling the panel.
- "Missing" is painted in the alarm red on the card's plate, the glass keeps its own red for dark. Graphite 6.05 and Silver 6.37 to 1 (the 0.9 looks; Fresh and Ice since 0.10.0).
- The OUT meter says "Out: -inf dB" in silence, without "peak". Look again with a screen reader's user.
- A drag's notice is cleared only when a source is dragged; other notices time out as before.
- The browser's LOAD INTO is kept with a DAW's project, not in the app, which always opens with the browser closed.
- An upgrade from 0.9.0 is told by a saved audio setup without a list of MIDI inputs seen; the inputs present then are marked seen and none opens more than the setup says. Look again if a player's keyboard stays closed after such an upgrade.
- A sound the list's cursor loads always says its notice, even while its row says its name. Look again if Narrator users find the two too much.
- A narrow effect card's small knobs that can take a source get rings of 13.5 px radius each. Look again if they crowd the knob names.
- The SVF's clean HP keeps the drawing's path; its LP and the SID characters are drawn from the filter's own response. The clean HP goes with 0.9.7's screens (TODO 65).
- 0.9.7's screens: Chip, the TB-303 and FM4 draw one played cycle scaled to the glass (the 303 unaccented, Chip and the 303 a cycle 31 ms in, FM4 and FM2 the first). Look again if players read the height as the level.
- 0.9.7's live screens (picks 1A and 2A): a full layer with six modulated cards paints 2.68 ms a frame (median, software renderer at 175 %), against 1.98 before and WP10's 3 ms for a live pass. Look again if the panel stutters with both layers modulated.
- Silver's envelope on the modulator row's dark screen is 3.05 to 1, its LFO 3.47: just over 3. Look again if Silver's purple or teal is changed. Silver gave way to Ice in 0.10.0.
- The thin live curve is 0.75 px at 75 % and still reads in the panel pictures; at 50 % half a pixel. Look again if players at the smallest size ask for it.
- A Combine whose slot before plays the user's own table is drawn with the factory table. Look again if a user's table is combined often.
- The Amp card's little envelope has no Loop or One Shot marks; the chips and the modulator row do. Look again if players miss them there.
- The host stopped mid-note is checked through the processor and the panel in one program, not through the hosted VST3, whose panel would need a window. Look again if a host is seen keeping the meter lit.
- The cards' screens read a user's file or a library instrument on a worker; reading an instrument's outline marks its style wanted, so it stays in memory as if played. Look again if memory use with many library sounds open grows.

## Pins (0.10.3, WP31, settled by the builder)

- A pinned or default knob's host lane takes its setting's default since 0.10.4, and the host is told when the target changes; the knob's own start stays 0. Not seen in a real DAW, and a CLAP host may not read a default again. Look again if a DAW's reset on such a lane goes to the lowest value.
- The macro's own value is kept for its routings and saved while its knob is a pin or a default (state, undo, Revert, the engine read it, not the lane's). Look again if a pinned knob's macro should forget its value.
- A reset on a pinned knob keeps the pin and sets the setting to its own start, written through the knob so its lane records it.
- Pin badges are drawn by one layer over the sections, found again each catch-up while a pin exists; a section repainting under a badge repaints the layer there too. Look again if the frame time with pins grows.
- The closed lid's Chord lane still starts under the button: the wider "Pinned (8) ▾" moves it 13 px left, the Sounds lane 398 wide (411 in 0.10.1), the Chord's keys 136. Look again if a row's name is cut more often.
- Ice's macro knobs on the strip are lightened by 45 %, as the drawing's arcs on the dark track; Fresh's keep their colour.

## The layout (0.11.0, WP34 bundle 1, settled by the builder)

- Ice is the default look where none was saved: an install that never chose a look turns Ice at the update; a saved Fresh stays. The look lives in this computer's options file only, never in a project or a sound. Look again if players who never chose miss Fresh.
- The raised edge's outer line is drawn inside the box (the mock-up draws it outside), so nothing spills over a neighbour. Look again if the edge reads too heavy on small boxes.
- A compact card drops the side tab's 14, in the left lanes as in the right-hand column. Look again with bundle 4's pin square on the tab.
- The tab row's read-outs are 48, 28, 50 and 28 wide with a 64 Own arp switch; the other layer's box gets the rest (about 112). Look again if a long chain name gets cut too soon.
- When the chosen modulator has no chip (a new sound's Env 1), the lane chooses its first chip; with no chips, none, and the row shows its folded line. The view's stored default stays "env1". Look again if the row should open on the first chip after a load too.
- An opened effect card closes when its card turns very narrow; otherwise it follows its card.

## The combine block, the Env knob and Voices (0.11.0, WP34 bundle 2, settled by the builder)

- The block's dot remembers the mode set through the block this session, per layer, forgotten at a load; a mode set from the DAW is not remembered. Look again if players expect the dot to bring back an automated mode.
- A click or the wheel from Off goes to the mode the dot would bring back, not the type's first. Look again with the pins' bundle.
- When the card after a block is compact, the block is 54 high with its dot and word only. Look again with the compact cards' next design pass.
- The Env knob is on P1's controller and DAW pages too, second as on its card; P1's pages grow by one setting (a Ladder's 8 become 9, two pages). Look again if a DAW user misses Resonance on knob 2.
- Voices sits after EG in the browse order, where 0.10.3's Notes card was, and the panel outlines no card while it is in hand. Look again when the tab row's read-outs get a controller badge.
- The Layer B box draws its chain only where it fits whole in more than 20 px; at 112 it never does. Look again if the box grows.

## The names and the pins (0.11.0, WP34 bundles 3 and 4, settled by the builder)

- LFO Shape's "Smooth Random" prints "Rnd glide" under the knob (u-he's "rand glide"); the hint and the DAW keep the whole word. Look again if players do not read it as a shape.
- Two Grain effects beside a Grain source read "Grain FX 1" and "Grain FX 2": the number follows the shown word. Look again if a sound ever holds both.
- FM counts as acting while a routing moves Amount, even from 0. Look again if a routing that only pulls Amount down to 0 should pale the word.
- A VA on Ring or AM with nothing before it keeps Amount live (it still sets the VA's level), its word pale with ", Amount still sets its level". Look again with the combine block's next pass.
- The way to a pinned setting is ringed only while nothing on screen shows the setting; the combine block is ringed whenever it holds it. Look again if players want the chip ringed every time.
- The pin drag drops on knobs and bars only, not on the combine block's mode word; pick mode does pin the word. Look again if players drag onto the word.
- In pick mode a click on a chain chip ends the mode without opening the card, as the cover takes the mouse's click. Look again if players expect the chip to open its card on the way.
- A crowded line drops its widest type to three letters, every chip of that type at once (0.11.0 repair, D524), so a type reads alike on a line. Look again if a line ever needs a fourth step.

## The 0.11.0 repair (D524, settled by the builder)

- Knob 8 on Volume turns along the Volume fader's travel, so 0 dB sits at 0.8 of its arc and the top is +12 dB; the MiniLab's knob 8 and the DAW's lane still move Volume alone. Look again if players miss knob 8 full at 0 dB.
- The on/off switches (Sync, Retrigger, One Shot, Loop) cannot be pinned, so pick mode rings none of them; q1 drew Sync ringed. Look again if pinning a switch is wanted (it means letting `canPin` take switches).
- The soft shadow is on the opened card, the knob's box, the Matrix's box and the menus; the dialogs, the drag's ghost and the ghost chip keep the two bands. Look again with the dialogs' next pass.
- "Src 3 > Cut" is the only setting name the panel puts in its own words (`mainKnobs::panelWords`); every other name is the engine's. Look again if another name ever holds a slot code.

## A sound change (0.10.4, D517, settled by the builder)

- Loading a sound into layer B also ends layer A's held notes: one unit plays both layers, so the 10 ms fade takes both. Look again if playing one layer while swapping the other's sound is wanted; it needs the layers in separate units.
- A key held through a load is silent until pressed again, as u-he does. Look again if players expect the new sound to take over held keys.
- The scope under wide unison still wanders (58 columns): it shows the stack, not one voice. Look again with the scope's design.

## The one-ring look (0.11.1, D535, D539)

- How far a knob is modulated shows only on demand (pointer on the knob, or a source selected, hovered or armed); at rest there is a dot. Look again if the owner misses the range at a glance: the option not taken is a thin range line always inside the ring.
- Several sources share one pale reach and one dot, so which source is not on the knob. Look again if that is missed; a dot per source was the other option.
- At the bigger knob one source alone shows 13 knobs (a lone VA hides Key), three sources 2 each, the first of two filters 5. Look again with the card contents (the draft's first five on a VA).
- The cap's shadow is not drawn over the value arc (about 12 % of the board's paint). Look again if the arc looks flat beside the draft.
- Fresh's new screens read less well than the flat ones (curves 5.2 to 1 at the lightest glass, 7.5 and up before), and on Ice the pink curve is 2.16 to 1 at the glass's lightest corner. Look again at first try on a real screen.

## The designer's newest page (0.25.0, D604)

- The chain with more than two master effects: built in columns of two after the bracket, the layer chips narrowing to make room; no factory sound has more than three. Look again when a sound with six is on screen.
- The Arp button in the designer's nearly empty top bar: the owner's pick over his Arp inside Play only. Look again when the designer draws the top bar again, or if the button looks lost there.


## Candidate 5 (D713 to D716)

- The String's even pluck costs more at the strike: 16 low strings struck at once take 24 % of a block at Standard and about 45 % at High, against a budget of 50 %. Look again if a sound stacks more strings or the budget changes.
- The pluck's gain limit of 30 dB and the level counted with higher harmonics a little less (k to the power -0.25) were chosen from renders of three factory sounds. Look again when a new sound uses the noise pluck behind a strong filter.
- The String's tuning test averages eight plucks, since one heavily damped pluck read 3 cents off in 2 of 400 cases. Look again if the tuning bound is tightened.
- The click detector no longer takes a very high, short note's start for a click, so it cannot hear a jump at the start of such a note. Look again if a fault is reported above key 110.
- A waiting arp line is dropped after 20 s and a Preview phrase after 20 s for a recorded instrument, 2 s for the player's own file. Look again when instruments load slower than that on a real machine.
- A whole-sound load ends both layers even when only one differs, and a DAW that restores an identical state ends held notes. Look again after the first DAW session with candidate 5.

## Candidate 6 (D719, D720)

- Built without the owner's look first: the lamp on a modulator's card, the ringed knobs and dotted line of a pick, the dashed + Add route button and the words of an empty Matrix. Look again when the owner has seen them in the app.
- + Add route reverses D677's choice against such a row, on one tester's video. Look again if the Matrix feels crowded with many routes.
- A layer swap without both locks ends an arp line even when the swapped sound has Arp and Hold on, where a picked sound with both on lets it cross. Look again if a player swaps layers while playing.
- With one layer, a latched line follows a swap only when the arp's Layers setting includes the other layer; the setting is not swapped. Look again with the first report of an arp that stops on a swap.
- A key pressed under ▶ with Hold on starts a new line and cuts the rest of the phrase. Look again if auditioning while holding keys is common.

## After candidate 8 (D729 to D731)

- A pitch route's ring sits on Fine while its swing fits Fine's range and on Transpose or Semitone above it, so it changes knob as the amount crosses that limit. The rule is our own; no other synth was found to do it. Look again when the owner has seen it in the app.
- A drop on Fine starts at 20 ct, picked from the factory bank's LFO routes to pitch (mostly 14 to 38 ct). Look again if testers turn it up or down every time.
- A drop of Step Seq on Transpose or Semitone starts Quantized, every other modulator Linear. Look again if players expect an LFO on Transpose to land on notes too.
- A bare number typed or sent through the MCP server into a pitch amount means st or ct, the unit shown, not percent. Look again with the first script that sets pitch amounts.
- Retrigger restarts at the first key after all keys were up, and a key-up and key-down on one sample count as tied. Ten factory sounds respond differently to a new note during a release. Look again if a player reports a pattern that restarts when it should run on.
- The MIDI channel is for the app only and one for both layers. A channel per layer, and a pair of outputs per layer, were thought of and not built. Look again when a tester asks to play the layers from two keyboards.
- Changing the MIDI channel lets go every note and pedal held from MIDI and puts bend and pressure at rest. Look again if that cuts notes a player wanted kept.
