# WP21: the things that confuse, and the leftovers (proposals for 0.9.6)

Every item of 0.9.6, sorted so its builder can start without a pause.
WP18's plan calls this release 0.9.5; D475 moved the numbers by one, so WP18's 0.9.5 is 0.9.6 here and its 0.9.6 (polish) is 0.9.7.

Three heaps:

- The user's to pick: two questions, where a wrong guess costs a build.
- Settled here: a recommendation with its source and the options not taken.
- Not for this release: where each goes and why.

The pictures: `docs/design/mockups/coolsynth-etched-096-picks.html`, served at http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-096-picks.html.
One part in one look: `?part=1` or `2`, and `&look=silver`.
Rendered: `coolsynth-etched-096-part1.png` and `-part2.png` in the same folder (Graphite, enlarged 1.7 and 2 times).

What was read: WP18's confusion part and inventory, TODO 44, 45, 52, 57, 61, 62 and 64, the nine GAP marks in the code, WP15's keeping review (K15, K16), REVISIT.md, D464 to D480, OPEN-POINTS.md, Matrix.h and Matrix.cpp, Menu.cpp, PanelEditor.cpp's knob menu, SlotParameters.cpp and PartParameters.cpp.

## What others do

A setting's ID and its name in a DAW:

- VST3: a parameter's ID is how the host keeps automation, and the plugin may not change it; a name may change while the plugin runs, announced with restartComponent(kParamTitlesChanged).
  - https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Parameters+Automation/Index.html
- CLAP: the param id must never change; CLAP_PARAM_RESCAN_INFO tells the host that names changed.
  - https://github.com/free-audio/clap/blob/main/include/clap/ext/params.h
- JUCE's VST3 wrapper fills the title with getName(128) and the short title with getName(8); a group becomes a VST3 unit.
  - https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp
- JUCE forum: a name that follows the plugin's state comes from overriding getName and calling updateHostDisplay with parameter info changed; some hosts redraw a lane's name late (REAPER named in the replies).
  - https://forum.juce.com/t/how-can-i-change-the-name-of-parameters-dynamically/47700
  - https://forum.juce.com/t/vst3-parameter-name-changes-dont-work/28313/20
- JUCE forum: changing an ID, not a name, is what breaks saved automation.
  - https://forum.juce.com/t/breaking-change-audio-parameter-id-support/17594
  - https://forum.juce.com/t/adding-parameters-post-launch-to-a-plugin/47502
- Phase Plant: 64 host automation slots the player assigns, each named from what it automates.
  - https://kilohearts.com/docs/host_plugins

A missing sample:

- Ableton Live: a sample that cannot be found is marked Offline in its device and the status bar warns; Collect All and Save keeps a set's files with it.
  - https://www.ableton.com/en/live-manual/12/managing-files-and-sets/
- Kontakt: a "Content Missing" dialog on load, with a search for the files.
  - https://support.native-instruments.com/support/solutions/articles/69000879731-kontakt-error-message-content-missing-
  - https://native-instruments.com/ni-tech-manuals/kontakt-manual/en/loading-and-creating-instruments
- Vital and Serum 2 keep a user's sample inside the preset, which is WP15's "Include my samples" (not in this release).

Long names in a modulation matrix:

- Vital: the destination in one fixed box, one line, no fitting.
  - https://raw.githubusercontent.com/mtytel/vital/main/src/interface/editor_sections/modulation_matrix.cpp
- Ableton Live's automation: a Device chooser, then a Control chooser; the device's name stands apart from the control's.
  - https://www.ableton.com/en/live-manual/12/automation-and-editing-envelopes/
- Serum 2's matrix: remove, bypass and reorder per row; how it fits a long name was not found.
  - https://static.xferrecords.com/Serum%202%20What's%20New.pdf
- Not found from free pages: Pigments' and Phase Plant's handling of a long destination name.

## The user's to pick

### Part 1: the names your DAW shows (K16)

The question: may every repeated setting name in a DAW change to say its place, so that "Cutoff" becomes "A P2 Cutoff"?

What holds in all three:

- Only the names change; every ID, order and range stays, so every recorded lane keeps playing as before.
- The knob menu's Host › (only in a DAW, only where the DAW gives rows of its own) gets two dim lines above the DAW's rows: the name the DAW lists, and what the lane follows.
- Today a slot's settings take their type's names, the fixed ones (Type, Level, Pan, Octave, Semitone, Fine, Key Track, Combine, Combine Amount) carry no place, an unused one reads "P7", and A's and B's envelopes and LFOs share names.
  - In one sound with a VA, two Ladders and an 808 Snare & Clap, the DAW lists "Type" twice, "Cutoff" twice and "Env 1 Attack" twice.
- Already named with their place: "A G1 On" (D391), "A Glide", "A Own Arp", "A Mod 1 Bypass".

A, recommended: the place first, then the setting.

- "A G1 Pulse Width", "A P2 Cutoff", "A P2 Type", "F1 Size", "A Env 1 Attack", unused "A P3 (unused 7)".
- Longest: "A G1 Combine Amount", 19 characters.
- Consequence: no two names alike; a lane says which slot it moves, and its name follows the type as today.
- Side effects: every existing lane's name changes once, the first time a project opens in 0.9.6; the automation is untouched.
  - The 8-character short name would read "A P2 Cut"; below 12 characters of room the short name is the setting alone ("Cutoff").
  - Some DAWs redraw a lane's name late (the JUCE forum's REAPER report).
- Build: small to medium; the names, a test that every name is unique, the MCP's host names, the README's automation line.
- Source: D391's slot switch names; the VST3 and CLAP pages above on IDs versus names.

B: place, type and setting.

- "A G1 VA Pulse Width", "A P2 Ladder Cutoff", "F1 Reverb Size".
- Longest: "A G3 808 Snare & Clap Snappy Decay", 34 characters.
- Consequence: the name says everything, as the panel's own hints do.
- Side effects: as A, and narrow lane columns cut the long names, often before the setting.

C: names as today; Host › says "Automation follows P2, not this setting".

- Consequence: no lane is renamed.
- Side effects: the repeats stay; the hint is seen only by a player who opens the menu. Build: small.

Not offered: Phase Plant's assignable automation slots; a new system with new saved fields and IDs, a release of its own if ever.

### Part 2: a setting's name in the Matrix grid (TODO 62)

The question: the grid's left column cuts "808 Snare & Clap · Snappy Decay" at x 207, losing the setting; how should a long name show?

What holds in all four:

- The tag (G3, P2, AMP) stays first, on the knob's middle line with the setting's name.
- The List view, the knob's box and the hint line keep the whole name.
- Worst rows drawn: 808 Snare & Clap (the longest type) with Snappy Decay and CP/MA Level, String · Pick Position, 808 Drums · MT/MC Tuning; columns Brilliance, Variation, Global LFO 2, Rel Velocity.

A, recommended: two lines, the type 12 px over the setting.

- The setting stays on the knob's middle line, whole; the type above it in a quieter colour (Graphite's printed-scale colour, Silver's dim); a row with no type keeps one line.
- Consequence: every name whole, the cells where they are, 15 columns in view as today; reads as a DAW names a lane, device over control.
- Side effects: more words per row; the type repeats on every row of one slot. Build: small, Matrix::paintGrid and its picture test.
- Measured: the type's middle 12.00 over the name's, its left edge on the name's; the longest ends at x 151, 62 before the cells; contrast 6.17 (Graphite) and 5.07 (Silver) to 1 on a striped row.
- Source: Live's Device and Control choosers; the grid's own two-line column heads (WP16, D464).

B: a wider name column, one line.

- The cells start at x 250 for 213; 14 columns in view for 15 at the 1280 window, so a sound with many sources scrolls sooner and most rows leave the space empty.
- Measured: the longest ends at x 235.6, 14.4 before the cells.

C: the setting alone, "G3 SNAPPY DECAY".

- The quietest grid; which type G3 holds is not said in the grid, so after a type change a row's meaning changes with no word in it.
- Source: Vital's one-box destination.

D: as built, cut with "…" at the last whole letter, the whole name on the hint line.

- Nothing moves; the worst names still lose their setting ("808 SNARE & CLAP · SNAPP…").

Settled with it, not a pick: TODO 62's grid number "nearly touching" the lower knob.

- At the built measures (number 36 down the 44 box) its ink stands 1.50 px under its own knob's rim and 1.50 px over the lower knob's top tick, in all options.
- Moving it trades one gap for the other, so it stays; the builder compares the panel's picture (panel-matrix-grid.png) with these 1.5 px and matches the drawing if the panel's gap is smaller.

## Settled here

The nine GAP marks (none is a real fork; each mark goes once its line is settled):

- `src/interface/ModRoutings.cpp:321` (WP03), Env 1 and bend have no amount: settled by D425, a fixed row shows no amount; the mark goes.
- `src/plugin/SynthAudioProcessor.cpp:2115` (WP07), a kept layer B reading macros 5 to 8 meets a new A sound's: settled by D390 (keepAMacros); B's macros hold their values, the hint line says so.
- `src/plugin/panel/PlayStrip.cpp:330` (WP10), the meter's hint in silence reads "-100.0": settled as "Out: -inf dB", the DAW term.
- `PlayStrip.cpp:1328` (WP10), no layer sounds and the master effects stand alone: settled as built.
- `PlayStrip.cpp:2032` (WP10), a lone layer B shown as a lone A: settled by D417 (way B's symmetry), as built.
- `src/plugin/panel/Rack.cpp:1069` (D381), a library instrument's outline: settled by D381, the true outline read on a worker thread, nothing drawn until read.
- `Rack.cpp:1105` and `Rack.cpp:4722` (WP06), the chooser in a knob's place and its list: settled as built, D402's etched menu (only Sample's Style still uses it; Sample and Grain open the browser).
- `src/plugin/panel/SoundList.cpp:140` (WP04), the cursor row and the playing sound: settled by D389, the cursor loads, one lit row.
- In tests, `tests/InterfaceModelTests.cpp:492` and `tests/V3PartsTests.cpp:853` (WP07): answered by D380 and D390; the marks go.

K15, a missing sample:

- The card shows "Missing" in place of the file name, in NO AUDIO's reds (4.7 Silver, 5.3 Graphite to 1); pointing at it puts the path and "(file missing)" on the hint line; the glass block the same.
- Source: Live's Offline mark. Not taken: Kontakt's dialog on load (stops play for a note that only matters when the slot sounds).

K14's two points not built:

- The guided controller setup starts with Knob 1, the browse knob after the knobs; Cancel restores the map as it was.

TODO 62, one line each:

- Dragging up from a Matrix socket: as the paper drew it, the drag starts a routing from that cell.
- A notice still over a new drag's words: cleared when a drag starts.
- Dead code: modRowFx, showEffectsAgain, AuditionEditor.cpp and the old panel parts no one calls, with their tests; turnKnob, turnPageKnob, turnMain, pressMain and back stay while MiniLab and the MCP use them (TODO 57).
- The Matrix list bar on a double-click: resets as a knob does; Ctrl-click types a value (bundle 6's rule).
- "20.00 kHz" at the screen's edge: one decimal from 10 kHz, "20.0 kHz".
- A pasted Sample slot keeps a fraction: it carries the instrument's name, as a loaded one does.
- A room shown twice for a later sound: rooms grouped by room, not by change.
- Knobs 5 to 8 with the lid open and no card: they hand off whenever no card is open (K10).
- The browse knob's guess taking a fast left turn for the offset's gap: it waits for a turn in both directions before it guesses.
- The first start after an upgrade from 0.9.0 opening every MIDI input: present inputs are marked seen, and only those the saved device state had on are opened.
- Into not kept with the project: saved with the plugin's state.
- Escape, Backspace and Enter on the closed lid's list in a host only after a click: no change (U5's rule, REVISIT); struck.
- The CPU reading's yellow and red under 4.5 to 1: darker in Silver and lighter in Graphite to NO AUDIO's reds (4.7 and 5.3).
- The room line "A Conservatory · B Observatory · Velocity split 127" in 252 px: as built in 0.9.5 (cut with "…", the whole line on the hint line); struck.
- The closed lid's row of a saved sound whose library is missing: greyed as the browser's row is; factory sounds checked the same way.
- The engine pill counting a level-0 generator: it skips a generator at level 0 that no modulation reaches (Siren's Snarl back to Filter).

The rest of WP18's confusion list:

- TODO 52, the narrow card: the small knobs that take the light get it, as the wide card's do.
- TODO 57, the screen reader: Modulate with › says its groups' names; a sound loaded by the cursor is said.
- TODO 45, the screens: a user wavetable draws its own frame, not the factory one; the SVF's character modes shown; the SVF's LP draws its own curve, not the Ladder's LP24.
- D404's "idle: slot empty" words: as D404 settled.
- The warnings (about 100): cleaned in this release, as the plan says.
- Found while drawing: the grid's group number ("01") is #e8742a in both looks (Skin.cpp p.source), about 1.8 to 1 on Silver's ground in the drawing; Silver takes the grid number's #7a3a04 (4.6 to 1 measured).
- The user's small bugs from trying 0.9.2 (TODO 64, not named yet): asked for before the list closes, and added if they are confusion.

Fixed list for the builder, in order: K16 and the Matrix names (the picks), K15, K14's two points, the GAP marks, TODO 62's lines, TODO 52, 57 and 45's points, the warnings and dead code last (they touch the most files).

## Not for this release

- U9 to U15 and TODO 29's Back: 0.9.7, the polish release, as D473 placed them.
- OPEN-POINTS' Amp and Notes cards drawing a lamp with no switch: 0.9.7, with U12.
- The drag frame's Release measure (TODO 52): 0.9.7, a look, not a confusion.
- The Matrix grid's looks beyond the name (D464's later points): 0.9.7.
- K15's "Include my samples": a later release; it changes the saved sound's format.
- TODO 44, the kinds: a later release, as WP18 left it out.
- TODO 24's remainder: a later release, as WP18 left it out.
- The Mac's "Panel: menus" checks: the Mac session (D376).
- Anything that changes a sound: the sound track.

## The check

`window.__test()` on the page: ok, no fails, at 1:1 and at 1 / device pixel ratio (1.87).

New words, lowest contrast:

- The Host › lines: 5.46 (Graphite), 7.46 (Silver).
- The DAW's list: 13.91 on its light ground, both looks.
- Option A's type line: 6.17 (Graphite), 5.07 (Silver).
- Option D's cut names: 10.78 (Graphite), 9.48 (Silver).

As built, for comparison: the grid numbers 4.86 and 4.60; the group count 4.79 and 5.54; the menu's "›" on the lit row 4.07 in Graphite (a symbol, over 3 to 1); the group number 4.95 Graphite, 1.76 Silver (settled above).

Offsets:

- The Host submenu's first row on the Host row's top (0.00); its words' middle 0.50 higher at 1/dpr, a rounding of the pane.
- The menu 190 wide (Menu.cpp's least); the submenu 252 (A, B) or 217 (C).
- The grid's name middle 20.00 down its row, the knob's 20.00, the tag's 20.75 (as built).
- Nothing overlaps at the worst case in A, B, C or D; today's cut name runs 22.6 px past x 213 under its clip, the fault itself.

Not checked: the panel itself (no build); how Live, Bitwig, Cubase and REAPER print a renamed lane; Serum 2's, Pigments' and Phase Plant's long names.
