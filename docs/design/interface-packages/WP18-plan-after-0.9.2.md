# WP18, the plan after 0.9.2

What is open after 0.9.2, in what order it could go out, and the choices only the user can make.
Written from `TODO.md`, `DECISIONS_LOG.md` D454 to D472, `REVISIT.md`, the WP14 to WP17 papers with their builders' notes, `docs/releases/v0.9.2.md`, `docs/try-checklist.md`, the Mac's papers and workflows, GitHub, and online sources named where they are used.
Nothing was built, run or tried for it.

The work is split in two tracks, as the user asked on 2026-12-11.
- The UI track: the panel, the model, controllers, hosts, saved state, the MCP server, the papers.
- The sound track: the engine, the bank, the library, levels, clicks.
- A UI bundle runs only the test groups it touches: panel, model, controller, MCP, loading, editing, saved state. Never a click run, a level run, a render comparison, determinism or the engine's suite.
- Sound work, while it is being done, checks only the sound or generator it touches. The full sound runs happen once, as a named step of a release that changes sound.

## Where we are

0.9.2 went out on 2026-12-07: tag `v0.9.2` on d149b65, Windows files from Release run 47762103851 (D472).
- It holds the loading repairs (D466), the editing repairs E1 to E16 with the polish points, the Matrix as picked, Atelier first (D470), and the controller repairs K8, U1, K9, K10, K11 (D471).
- The Mac's files (.pkg and three zips) were attached two hours later from the user's Mac. They were built from 3af2afe, a commit after the tag that makes the Mac compile again.

What it went out without:
- No person has tried it: no hand on a real controller, no host, no downloaded installer run (D472, `docs/try-checklist.md`).
- No sound runs on the final tree: no click run, bank-wide guard, engine suite or determinism result. The determinism group was stopped mid-run on the 0.9.1 bundle and never finished (D468, TODO 63).
- The Release build's own suite runs nowhere (D457).
- The Mac's suite still fails 15 checks in "Panel: menus", and the new interface has never been tried on a Mac (3af2afe's message).
- The last macOS workflow run, 47779615227 on d149b65, failed at compile in 3 minutes. Nothing has run on 3af2afe.
- The README (line 22) and `docs/releases/v0.9.2.md` say 0.9.2 is for Windows only, while the release page offers the .pkg.
- No decision entry records shipping the Mac.

The release notes already name what is known and not fixed: no word when no sound device is found, no computer keyboard, no tempo in the app, K5, K13, K14, and the host's preset field after a saved sound.
GitHub has no open issues.

## The inventory

Every open item, grouped by what it means for the player.
Each line has its mark or TODO number, one sentence, where it is written, its track, and a size.
- small: part of a bundle.
- medium: a bundle of its own.
- large: several bundles, or sound design.

Totals are at the end of the section.

### Work lost, or something untrue shown

- U6: a soloed layer stays soloed with the lid closed, the closed window shows nothing of it, and the glass draws the silent layer as playing. WP15 first minutes, TODO 61. UI, small.
- U4: after the lid opens on a small screen, the closed window comes back smaller, and the open window's foot sits under the taskbar. WP15 first minutes, TODO 61. UI, small to medium.
  - 0.9.2 made it last: `PanelEditor::resized` keeps whatever scale the screen forced as the player's scale, with the project and in the app (`keepEditorScale`, PanelEditor.cpp 216).
  - So the shrunk window now opens shrunk at the next start too.
- K5: learning a setting on a ready controller's knob 1 takes it from the cards while the card still numbers it, and Remove MIDI mapping leaves the knob dead. WP15 keeping, the 0.9.2 notes. UI, small.
- TODO 60: a project's saved sound whose file is gone loads as "(file missing)" and drops the file's path, so saving the project again loses the pointer for good. UI, small.
- TODO 60: a saved sound whose library instrument is not installed is not greyed; only factory sounds are checked. UI, small.
- TODO 62: after a saved sound loads, the DAW's preset field still names the last factory sound, because a VST3 program list holds factory sounds only. The 0.9.2 notes. UI, small to medium.
- TODO 62: a learn or a forget is no undo step, so in a host that keeps Ctrl+Z it cannot be taken back. UI, small.
- TODO 62, latent: a sound added to the bank after 0.9.0, in any room but Atelier, would show as a second copy of its room at the list's end. UI, small.
  - Must land before any sound release adds a factory sound.
- TODO 62, latent: a copied and pasted Sample slot keeps only the instrument's fraction of the list, not its name. UI, small.
  - Must land before the library's list grows anywhere but its end.
- TODO 63, D468: it is not known whether 0.9.2's 209 sounds render as 0.9.0's did. Sound, small: runs only, no build.
  - E1's defaults, E3's zeroed fixed amounts, E2's `followSlotType`, Bypass reaching the engine as amount 0, and the Sample kept by name all touched the load path, with no determinism, click or render comparison since.
- TODO 63: Succession 808 plays the 808 since D466, with 10 clicks at its note starts (loudest -44.6 dBFS above 3 kHz). They read as the strike's own attack but were not checked against the engine's own 808. Sound, small.
- README line 22 and `docs/releases/v0.9.2.md` tell players 0.9.2 is Windows only; the release page and its body offer the Mac. UI track (papers), small, no release needed.

### A core flow broken or untried

- Nothing in 0.9.2 has been tried by a person: the try checklist's 290 lines, its "With a MiniLab 3" and "In the hosts" parts, the downloaded installer, Narrator. `docs/try-checklist.md`, D471, D472. UI, the user's hands.
- The published Release build and the installer were never started by anyone (D457, D459, D472). UI, the user's hands, in the same try.
- K13: a MIDI learn that hears nothing never says why. WP15 keeping, the 0.9.2 notes. UI, small.
- K14: the guided setup takes a key pressed at a button's step as that button, for every project on the computer. WP15 keeping, the 0.9.2 notes. UI, small to medium.
- TODO 62: with the lid open and no card open, knobs 5 to 8 stay on the macros; K10's hand-off is for the closed lid only. UI, small.
- TODO 62: a browse knob learned while turned only left and fast is taken for offset-gap. UI, small.
- TODO 62, REVISIT: the first start after an upgrade from 0.9.0 opens every MIDI input once, an input switched off included. UI, small.
- TODO 62: Escape, Backspace and Enter on the closed list in a host work only after a click on the list. UI, small; settled as built, look again after the host try.
- TODO 62: the browser's Load into is not kept with the project. UI, small.
- TODO 41: the Pitch and Mod strips do not follow a hardware wheel. UI, small.
- Older host and controller tries never done, each written as "not seen". UI, the user's hands, parked.
  - TODO 2: Ableton finding the installed VST3 with system folders.
  - C4: the FL script on a fresh FL; Live with a MiniLab on product 0x220B.
  - C6: which hosts call `IMidiMapping`; Reaper is not installed.
  - TODO 41: the colleague's Circuit in FL.
  - TODO 42: Bitwig, postponed by the user.
- REVISIT "Built but never tried on the real thing": the Circuit ready setup, the CLAP pages of 8 in Bitwig, the route from a real device through the app's MIDI input. UI, the user's hands.

### The first minutes of a new install

- U2: no sound device, or a lost one, gives silence and not a word; the app already works out "No output device available" and nothing shows it. WP15 first minutes, the 0.9.2 notes. UI, small to medium.
- U3 and TODO 34: the computer keyboard does not play, the panel has no Hold or octave, and the arrows a player tries load sounds. WP15 first minutes, the 0.9.2 notes. UI, medium.
  - TODO 34 says it is designed with the user before it is built.
  - `toggleHold` and `shiftOctave` already sit unused in the model.
- U5: after a click on a knob, the arrows, Home and End work that knob; after a click elsewhere they load sounds, and nothing shows which. WP15 first minutes. UI, small.
- U7, TODO 25 and TODO 37: the tempo cannot be set in the app, a sound with its arp on brings its own tempo, and the standalone does not follow a beat sync. WP15 first minutes, D235, the 0.9.2 notes. Both tracks, large.
  - The UI part, medium: the tempo well as a value with drag, typing and Tap, kept through sound loads. In a DAW the host's tempo still wins.
  - The sound part, medium to large: D235's "a sound marked to bring its own" is a saved-format change; MIDI clock in with its Auto mode and TODO 37's beat sync in CoolSynth's own app drive the arp, synced LFOs and delays.
  - In between: keeping the tempo through loads changes the tempo an arp sound plays at, though no DSP changes.
- U8: a macro does not say what it moves. WP15 first minutes. UI, small.
- K12: Save sound is found only in Preferences; no Ctrl+S, nothing by the name. WP15 keeping. UI, small.
- A nice opening: what the app shows and plays the very first time it opens. TODO 63, D469. Not designed. Both tracks, medium.
  - What shows is UI.
  - Which sound plays first is the user's pick of an existing factory sound, no DSP change.
  - A new sound made for it would be sound work.

### Confusion

- K15: a missing sample file looks loaded on its card, and a project or saved sound carries no samples. WP15 keeping. UI.
  - The "missing" mark is small.
  - "Include my samples" in Save sound is medium, and a saved-format change.
- K16: host parameters are named by slot type and repeat ("Type", "Level", "Cutoff" many times), and a lane follows the slot, not the meaning. WP15 keeping. UI, medium.
  - The names reach every host's automation lanes.
- TODO 44: no way to set or change a sound's kind outside the Save box, and nothing for sounds with none. No drawing. UI, medium.
- TODO 62: a notice from the last action stays on the hint line over a new drag's words. UI, small.
- TODO 62: the Matrix list's amount bar types on a double-click of its number and sets 0 elsewhere, where every knob now resets on a double-click. UI, small.
- TODO 52: a very narrow card where one small knob takes a dragged source and another does not is not lit. UI, small.
- TODO 57, REVISIT: `Modulate with ›` is one flat list to a screen reader, and a sound loaded by the list's cursor is not said. UI, small.
- Nine "GAP (" marks still in the code (WP03, WP04, two of WP06, WP07, three of WP10, D381), each a question no drawing answers. `OPEN-POINTS.md`. UI, small each, picks needed.
- TODO 24's remainder: a player's own sounds in the DAW's program list, CLAP preset discovery, Compare, metadata in the file. UI, large.
- TODO 45: a Wavetable card playing a player's own table draws the factory frame; the SVF's character modes are not shown, and its LP draws the ladder's LP24 curve. UI, small.

### Polish

- U9: the mouse plays louder at a key's foot and softer at its top, and nothing says so. UI, small.
- U10: help is the hint line alone: no manual link, no F1. UI, small.
- U11: 9 px labels, and no zoom row. UI, small to medium.
  - U4's kept scale is the base for it.
- U12: lit and unlit mean on, chosen or open in two colours; every list row carries an unlit lamp; the arp box reads OFF. UI, small to medium.
- U13: things that look like controls and do nothing; a click on the glass grows the window by about 466 px. UI, small.
- U14: idle knobs' names on Silver at about 2.5 to 1. UI, small.
- U15: notices hide the hint line's help, and the Arp box's 10 MORE covers it. UI, small.
- TODO 62: the Matrix grid cuts long setting names before x 207, and an upper knob's number nearly touches the lower knob's ticks. UI, small.
- TODO 62: drag up from a Matrix socket to add and turn in one move is not built. UI, small to medium.
- TODO 62: a card's "20.00 kHz" touches the screen's edge beside it. UI, small.
- TODO 29: Back as an item in the knob and slot menus. UI, small.
- REVISIT "Looks picked from drawings" and the builders' settled calls: about forty lines that each say "look again in the app". UI, the user's eyes, folded into the hand try.
- TODO 52, REVISIT: a drag's frame is 6.0 to 7.6 ms in Debug at 175 %, against a 3 ms budget; to measure in a Release build. UI, small.

### Sound work

- TODO 58, D454, D456: the measured repairs, waiting in `build\sound-work` (untracked). Sound, medium.
  - 17 macro repairs, each the same samples at rest, within 4 dB at 1, no new click.
  - Pure Sub's second knob as Punch.
  - Ten of the weak macros found working already.
- TODO 58: Acid's comment: a note at velocity 100 or more is always accented, so Decay is not heard. `factory-bank-faults.md` near 156. Sound, small.
- TODO 58, REVISIT: Grain's first grain takes 10.7 ms to a tenth of its level (D423). Sound, small, an engine change.
- TODO 58 and 43: a host's bounce does not wait for a library instrument that is still loading or short of memory, so that layer bounces silent. Sound with a processor line, medium.
- TODO 58 and 43: the renderer prints "not installed" whatever the real reason. Sound (tools), small.
- TODO 58: the library. Sound, large, and the upload is the user's.
  - Channels lined up in 51 styles.
  - 389 one-shot zones that end above -60 dBFS at playback level.
  - Tuba's loop seams swelling 1 to 2.4 dB.
  - Old Upright's 005.flac packed twice.
  - Then pack, measure, and the user's upload to the dataset.
- D454, REVISIT: the library's instruments spread 20 dB (Vibraphone Bowed -21.1 to Double Bass Vibrato -1.4); a gain per style would move every factory sound's layer balance. Sound, large.
- The click backlog. TODO 46 to 48, 63, REVISIT. Sound, medium to large.
  - 21 sounds flagged by the landed bank's scan.
  - TX81Z LatelyBass's operator 4 edge.
  - Folded Reese's click on a key struck again.
  - Basic Sine's tick at 14 ms.
  - Succession 808's strike.
- The engine's click leftovers: FM4's wave change, the Pitch insert at a block of 1, the guard's three bounded settings, the Folder's trade at drive 18 to 24, Stop's fade across a block, the layer mix ramp's corners, Pump Release. TODO 49, 50. Sound, medium.
  - REVISIT: rerun the click sweep on the fixed engine.
- TODO 19: Succession 808 after a reset differs from a fresh render from sample 18, so determinism skips its reset checks. Sound, medium.
  - A first look's uncommitted FreshRenderDump test sits in `E:\github\coolsynth-engine`.
  - The voice cap and the emergency are untried by hand.
- The levelling tool's asks within its rounding: Dulcimer Rain, Bending Bowls, Sea Pad, and Power-Up, Neon Brass and 808 Kit after the DC blocker. TODO 43, 48, 52. Sound, small.
- REVISIT "Sounds": 77 of 139 drafted sounds never heard, the ten weakest, the brief takes not in the bank, the Basics' macros. Sound, large, needs the user's ear.
- TODO 5, 6, 7, 21, 22: the Pitch effect's Tune and formant, the Alpha Juno hoover, wine glasses for Grain, the Museum's ARP and Oberheim set, six deep presets made with the user. Sound, large each; references the user approves.
- TODO 32: the 303 generator against a real 303's recordings, its own step sequencer, and its code made cheaper (1.36 % a voice). Sound, medium. Everything 909 is parked by the user (TODO 30).
- Engine cost. Sound, medium.
  - TODO 23: profiling the heaviest sound.
  - TODO 45: the live tap's 19 µs a block.
  - TODO 49: BD Level re-analysing the 808 bass drum every 2 samples.
  - TODO 50: the levelling tool's 0.7 GB a job.
  - TODO 42: the app holding 4.7 GB steady.
- TODO 39: the engine's test program crashed once at exit after the beat sync's network test; not repeated. Sound (tests), small.

### The Mac, and Linux

- "Panel: menus" fails 15 checks on the Mac (3af2afe). UI, small to medium.
- The macOS workflow's last run failed at compile on d149b65, and nothing has run since the fix. `.github/workflows/macos.yml` runs by hand only. UI, small.
- `release.yml`'s Mac job is off (`if: ${{ false }}`, D376); 0.9.2's Mac files were made by hand from an untagged commit, and no decision entry says so. UI, small.
- The new interface has never been tried on a Mac. TODO J2, `MACOS.md`, REVISIT. UI, large.
  - Logic, GarageBand, FL, Reaper and Bitwig.
  - AUv2 and auval, pluginval, clap-validator.
  - The MiniLab's port names, the wheel step, scattered repaints, VoiceOver.
  - The installer on a clean account.
- Every room against Windows renders. J2. Sound, medium.
- sse2neon and the helper threads in the audio workgroup wait in a `git stash` on the user's Mac; with the helpers on, the suite hung in a click test. J2. Sound, medium.
- The voice cap's costs measured on the Mac. J2. Sound, small to medium.
- Linux: built and passing, downloads and CI set up and off (D410); the hand tries left are the Linux session's. J4, `LINUX.md`. Both tracks, large.

### Tests and runs parked

- The full sound runs 0.9.2 skipped: the click run over all 209 sounds with the bank-wide guard, the determinism group, the engine's suite. TODO 63, D468. Sound; durations in "The full sound runs" below.
- The C runtime's leak dump at exit, six 24-byte blocks, seen with "Hosted VST3": the plugin's copy of JUCE's thread record. Cause not found. TODO 42, 49, 55 to 57, REVISIT. UI (tests), small.
- "Panel: the live parts" run alone passes and then stays idle without exiting. TODO 48. UI (tests), small.
- The "Interface kit" timing limits fail under a loaded machine (5.6 to 6.3 ms against 5) and pass alone. TODO 45, 56, REVISIT. UI (tests), small.
- The app suite's stand-in instrument is a bare sine at full level from its first frame, so one attack check cannot be judged. TODO 48. Sound (tests), small.
- No pictures of a ring being dragged or of the MiniLab's screen. TODO 52, 55. UI (tests), small.
- Windows CI runs on no push, and the Release build's own suite runs nowhere. TODO 38, D457. Both, small.
- CoolSynthRender sometimes writes its file and does not exit when several run at once. TODO 45. Sound (tools), small.
- `detect.py`'s dropout rule misses a gap inside a sound's own still stretches. TODO 50. Sound (tools), small.

### Housekeeping

- Dead code. TODO 55, 57, 62, REVISIT. UI, small.
  - The modulator row's old view (`modRowFx`, `showEffectsAgain` in Rack.cpp).
  - `src/plugin/AuditionEditor.cpp`, unused.
  - The old panel's `turnKnob`, `turnPageKnob`, section pages and `cpuSummary`.
  - `toggleHold` and `shiftOctave`: wired by U3, or removed.
- About 130 compiler warnings, and one C4244 not traced to its file. TODO 57. Both, small.
- Stale papers. UI (papers), small.
  - `GEMINI.md` says 0.9.2's tag waits and releases are Windows only.
  - TODO J2 says the Mac is postponed.
  - TODO 38's three doc points: `architecture.md:84` offers the TR-909, TODO 36's Open303 line, D368 never written.
  - `Matrix.h` counts rows from 0 where the code counts from 1 (D464).
  - TODO.md items that are done or dead but not struck: 1, C5, C7, J1, J1b, 4, 13, 18, 20, 26, 27, 53, 59, and parts of 41 and 47.
- A stray worktree, `.claude/worktrees/simd-across-voices-3c2b5d`, detached at 1e49503. Both, small.
- `build\` holds 71 GB of kept measurement folders beside 7.8 GB of build output. Both, small.
  - click-fixes 30.0 GB, click-sweep 16.4, click-trial 6.2, bank-fixes 6.0, and others.
  - `build\sound-work`, which holds TODO 58's measured repairs, is untracked and would go with a clean.
- TODO 38: no test covers a saved 909 Kick loading into another slot; E2's types-first rule has probably changed what it does, unchecked. Sound, small.
- CoolSynth 303 and 808 are not rebuilt against engine e66ea2e. Their sessions; noted only.

Not counted, decided or someone else's: TODO 11 and 12 (not chosen, D215), 14 (only if the alias floor shows in a mix), 35, 36, 40 and the 808 part of 46 (the 303 and 808 sessions).

### Totals

- Work lost or untrue shown: 12. UI 10, sound 2.
- A core flow broken or untried: 12, all UI; 4 of them need the user's hands.
- The first minutes: 7. UI 5, both 2.
- Confusion: 10, all UI.
- Polish: 13, all UI.
- Sound work: 16, all sound.
- The Mac and Linux: 8. UI 4, sound 3, both 1.
- Tests and runs: 9. UI 4, sound 4, both 1.
- Housekeeping: 7. UI 2, sound 1, both 3, and 1 other sessions'.
- In all 94 lines: 60 UI, 26 sound, 7 both, and 1 left to the other sessions.
  - Many lines hold several small points.

The heaviest:
- Sound design with the user's ear: the bank review's 77 unheard sounds, the Museum set, the six deep presets.
- The library: lining up, trimming, packing, the upload, and the 20 dB spread.
- The tempo across both tracks: the tempo well, the format mark, MIDI clock in, the beat sync.
- The new interface on the Mac.

## The full sound runs, and the cheap checks

The full runs, measured here on the optimised Debug build (TODO 52 to 58, D455, D457):
- The app's suite without the bank-wide guard: 1936, 1866, 1882 and 1943 s in four runs on 2026-12-06, about 32 minutes.
  - It holds UI and sound groups alike.
  - The "Determinism" group alone took 601 s and "V3 bank files" 82 s (TODO 58).
- The click run, `COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"`, with the bank-wide guard: 1307 to 1427 s, about 23 minutes; 1418 s over all 209 sounds.
- The engine's suite: 227 s, 416 tests (2026-12-06).
- The levelling tool over the bank (`CoolSynthPresetNormalizer`): 595 s on the 3 jobs the commit allowed (TODO 50).
- In all about 4,130 s, some 70 minutes, run one after the other, with the machine doing nothing else.
  - Timing groups fail under load (TODO 56).
- On GitHub's runner the same tests were estimated at about 80 minutes; the release runs none (D457).

The cheap checks, one sound or one generator, all already in the code:
- A bank file edit to one sound (a macro repaired, a knob given a job, a level) gets four checks, with `<name>` part of the sound's name.
  - Its render, `CoolSynthRender --preset <name>`: seconds.
  - The click detector on it alone, `COOLSYNTH_TEST_ONLY="Click detector" COOLSYNTH_CLICK_ONLY=<name>`. The whole run averages about 7 s a sound; the group's fixed tests still run, so one sound's run is not measured.
  - Determinism on it alone, `COOLSYNTH_TEST_ONLY=Determinism COOLSYNTH_PRESET_ONLY=<name>`: the whole group is about 3 s a sound plus its fixed tests.
  - The levelling tool, `--only <name>`: about 9 s a sound for each job.
- A change to one generator or effect in the engine: that unit's group in `CoolSynthEngineTests` (the whole suite is 227 s), then the cheap checks above on each factory sound using it, found by a search of `resources/presets/` for the type.
- A change on the processor's load or bounce path: the groups it touches ("Loading", "Hosted VST3"), then the render comparison below.
- The library's packing: `CoolSynthPackLibrary` and the agent's `align_rule.py` and `zone_fade2.py` on the touched instruments. No timing is written down.

How a release knows it changed no sound:
- First, by its paths. A UI-only release must not have touched these since the last full sound run:
  - `external/coolsynth-engine` (the submodule's pointer).
  - `resources/presets/`.
  - `src/presets/FactoryPresets.cpp`, `BankFile.cpp`, `PatchState.cpp`, `SampleKeys.h`, `ProgramOrder090.inc`.
  - `src/parameters/`, whose ranges, defaults and skews reach the sound.
  - `src/plugin/UserFileLevel.cpp`, `SampleChoices.cpp`.
  - In `src/plugin/SynthAudioProcessor.cpp`, `processBlock` and the load path (`writeValues`, `applyProgram`, `loadIntoLayer`).
  - `tools/NormalizePresets.cpp`, `tools/PackLibrary.cpp`.
- Much UI work touches `SynthAudioProcessor.cpp` and `src/parameters/` (every bundle of 0.9.2 did), so the paths alone rarely settle it.
- Then by bits: the test "Every preset with all its macros full up stays sound, and not much louder" in "Audio scenarios" writes a hash of each sound's render, at rest and with every macro up, when `COOLSYNTH_RENDER_HASHES=<file>` is set (`tests/AudioScenarioTests.cpp` 276).
  - Written at each full sound run and kept, it is the reference.
  - A UI release runs that one test and compares. Equal hashes for all 209 sounds mean no sound changed.
  - Its duration is not measured.
- A release that changes nothing in the sound may skip the click run, the bank-wide guard, the determinism group, the engine's suite and the levelling run, and the sound groups of the app's suite.
  - It runs the UI groups the release touched, on its final tree, and the hash comparison.

## A proposed order

The user's rule since D468: a release has a short fixed list and goes out quickly, and whatever turns up on the way is parked in TODO, not built in.
Each release below is UI or sound, one version line (see the choices).

### Now, before anything is built

The user's try of 0.9.2, about 45 minutes; the times are estimates, not measured.
- 10 minutes, the installer and the first start.
  - Download `CoolSynth-Setup-v0.9.2.exe` from the release page and run it (More info, Run anyway).
  - Start the app from the Start menu: does it open, show a sound, play from the MIDI keyboard at once?
- 15 minutes, the try checklist's "With a MiniLab 3": Prefs naming the driver, a learn on knob 1, the guided setup's browse step, knobs 5 to 8 on a FREE macro, the badges with the lid closed and open, a fresh start, an input switched off.
- 20 minutes, one host, FL Studio or Live, from "In the hosts".
  - The window's size, the keys reaching the panel, Ctrl+Z with and without a step.
  - The lid, tab and size kept across a save and reopen; the preset field after a factory sound.
  - A lock kept; "(file missing)" after a deleted saved sound.
- The rest of the checklist (Narrator, the Circuit, a second host) is about two hours more and can wait.
- Whatever the try finds that loses work, blocks a task or shows something untrue goes onto 0.9.3's list; the list closes when the answers are in.

The full sound runs owed by 0.9.2, about 70 minutes, once, on today's tree, as 0.9.2's missing release step.
- Not during the hand try: the load would spoil "does a key sound at once".
- They also write the first render-hash reference.
- What fails goes onto the sound track; nothing is built from it at once.

The papers that tell players something untrue: README line 22 and `docs/releases/v0.9.2.md`, against the release page. A commit, no release.

### UI track

0.9.3, repairs from the try and what loses work:
- The list.
  - The try's findings in its three classes.
  - U2, U4 with its kept scale, U6.
  - K5, K13, K14.
  - TODO 60's lost path and the greyed saved sounds.
  - The preset field after a saved sound; a learn as an undo step.
  - The Mac's 15 "Panel: menus" checks, if the Mac rides along.
- Why first: it loses work, shows something untrue, or is named in 0.9.2's notes as known.
- From the user first: the try.
- Leaves out: everything of the first minutes but U2.
- Three bundles, each one build, its groups, one push.
  - Keeping: TODO 60, the preset field, K5, the learn's undo step.
  - Controllers: K13, K14 and the try's controller findings.
  - The window and the sound device: U2, U4, U6.
- The release step: the UI groups and the hash comparison.

0.9.4, playing without a MIDI keyboard:
- The list.
  - U3 with TODO 34: the computer keyboard, Hold and octave, with `toggleHold` and `shiftOctave` wired.
  - U5.
  - U7's UI part: the tempo a value with Tap, kept through loads.
  - U8, K12, TODO 41's strips.
  - A nice opening, if the user puts it here.
- Why here: it is the block 0.9.2's notes name, and the opening points at the keyboard it brings.
- From the user first, each with a drawing:
  - The keyboard's layout and keys (TODO 34 asks it).
  - Whether a sound may still bring its own tempo; that is a format change, and without it the tempo just stays the app's.
  - The opening.
- Leaves out: MIDI clock in and the beat sync (sound track), the tempo mark.

0.9.5, confusion:
- The list.
  - K15's missing mark.
  - K16's names.
  - The nine GAP marks answered.
  - TODO 62's notice, the Matrix bar's double-click, the narrow card's light.
  - TODO 57's two screen-reader points.
  - TODO 45's screens.
  - The dead code and the warnings.
- From the user first: the GAP picks.
  - K16 renames every slot parameter a host shows, so a word on whether old lanes' names may change.
- Leaves out: K15's "Include my samples" (a format change), TODO 44's kinds (no drawing yet), TODO 24's remainder.

0.9.6, polish:
- The list: U9 to U15, TODO 62's Matrix looks and the socket drag, "20.00 kHz", TODO 29's Back, the Release measure of a drag.
- From the user first: U11's zoom sizes and U12's one "on" colour, as drawings.
- Leaves out: whatever the user's eyes found in REVISIT's "look again" lines beyond the list.

Later, each its own release when picked:
- TODO 44's kinds, with a drawing.
- K15's "Include my samples".
- TODO 24's remainder: own sounds in the host's program list, CLAP preset discovery, Compare.
- The Mac's hosts and devices, on the user's Mac.

### Sound track

The first sound release, TODO 58's measured work:
- The list.
  - The 17 macro repairs, Pure Sub's Punch, Acid's comment.
  - Grain's first grain as D423 recommends.
  - The renderer's real reason.
  - The host's bounce waiting for an instrument.
- Why first: it is measured and waiting, and `build\sound-work` is untracked.
- From the user first: nothing. D435 and D454 accept fixes on measurement.
- During the work: the cheap checks of each sound and of Grain.
- The release step: the full sound runs, about 70 minutes, and a new hash reference.
- Leaves out: the library, the click backlog.
- Grain's change is an engine commit, so the 303 and 808 sessions are told.

The second sound release, the library:
- The list: the channels, the one-shot ends, Tuba's seams, the duplicate file; pack, measure, keep the old packs aside.
- From the user first: the upload of the new zips from their account, and whether the 20 dB spread between instruments is levelled now (a pick, since it moves every factory sound's layer balance).
- The release step: the full runs and the library's own measures.

Then the click backlog:
- The 21 flagged sounds, LatelyBass, Folded Reese, Succession 808's strike, TODO 49 and 50's leftovers.
- The sweep rerun on the fixed engine.
- TODO 19's reset difference.

Then sound design with the user's ear and references: the bank review, the Museum set, the six deep presets, the hoover, the Pitch effect's Tune, the 303 generator's checks.

MIDI clock in and the beat sync in the app (U7's sound part, TODO 25, 37) after the UI track's tempo well.

### What can run side by side, and what cannot

The UI track works in these paths:
- `src/plugin/panel/`, `src/interface/`, `src/midi/`, `src/mcp/`, `src/ui/`.
- `src/plugin/PanelEditor.*`, `src/standalone/` (U2).
- `tests/Panel*`, `Controller*`, `McpServer*`, `Loading*`.

The sound track works in these paths:
- `resources/presets/`, `external/coolsynth-engine`.
- `tools/RenderPreset.cpp`, `NormalizePresets.cpp`, `PackLibrary.cpp`.
- `src/presets/FactoryPresets.cpp`.

They meet in these places:
- `src/plugin/SynthAudioProcessor.cpp`: U6, U7, the opening's start sound, K15 and TODO 60 on one side; the host's bounce on the other. 0.9.3's keeping bundle and the first sound release's bounce item must not run at once; the bounce goes after that bundle.
- The saved formats (`processorStateFormatVersion`, `patchFormatVersion`): the tempo mark, "Include my samples" and any new sound parameter each raise them. One track at a time.
- `src/parameters/`: K16's renames against any new parameter.
- The one test program, `CoolSynthMidiLearnTests`, which holds every group of both tracks.
- The papers: README, `interface-v3.md`, the release notes, and `TODO.md` and `DECISIONS_LOG.md`, which the 808 session shares too (claim the D-number first).

A sound release that adds a factory sound waits for TODO 62's room fix. One that grows the library's list mid-list waits for the pasted Sample's name.

The build folder takes one builder: two at once is not supported by CMake, and a shared folder already left stale objects that crashed tests twice (TODO 45, 49).

## The choices that are the user's

### Does the user try 0.9.2 by hand before anything is built?

- Recommended: yes, a 45-minute try in three parts, now. Answers are one line each.
  - The three parts: the downloaded installer and the first start; the MiniLab 3 part; one host.
  - Context: nobody has tried 0.9.2. D462 found the tests hold the app to its papers and missed what the user met by hand; 0.9.2 went out without a controller, host or installer try (D472).
  - Consequence: 0.9.3 is built against faults seen, not guessed, and its list closes when the answers are in.
  - Side effects: 45 minutes of the user's time; anything beyond the list is parked; the parked sound runs wait until the try is done.
  - Source: D462 and D472. Anisoptera Games' release checklist found paid testers turned up UI and first-run problems the developer had missed: https://anisopteragames.com/steam-release-checklist
- The whole try checklist, Narrator included.
  - Context: about 290 lines, two to three hours by my estimate.
  - Consequence: every part of 0.9.2 seen once.
  - Side effects: a long session first; 0.9.3 starts later.
- No try now; 0.9.3 is built from the known list and that build is tried before its tag.
  - Consequence: building starts at once.
  - Side effects: a fault the try would have found can land a release later; it repeats 0.9.0's and 0.9.2's way.
- No hand tries; the user reports what they meet in use.
  - Consequence: no time asked.
  - Side effects: the controller and host repairs stay unproven on real hardware.

### How do the workers run?

- Recommended: sub-agents under the lead, the two tracks side by side.
  - The UI builder works in the main checkout and its build folder; the sound worker in a git worktree with its own build folder.
  - The lead staggers their compiles, and no full sound run overlaps the UI builder's timed groups.
  - Context:
    - CMake does not support two builds in one folder at once.
    - A worktree is a fresh checkout whose submodules need `git submodule update --init`.
    - A second build folder is about 8 GB, and its first build is a full one (estimated 15 to 30 minutes here). E: has 127 GB free.
  - Consequence: UI bundles never wait for the sound track's renders and runs.
  - Side effects:
    - The worktree holds a local branch or a detached HEAD whose commits the lead rebases onto `main` and pushes as fast-forwards; nothing but `main` reaches GitHub.
    - Two compiles at once on 8 cores and 32 GB risk the compiler's out-of-heap stop (C1060), already seen with one build (TODO 49).
    - The kit's timing tests fail under load.
  - Sources:
    - https://git-scm.com/docs/git-worktree (one branch per worktree; submodule support called incomplete).
    - https://discourse.cmake.org/t/how-to-avoid-race-for-two-cmake-build-in-parallel/9431 (two builds in one folder unsupported).
    - https://code.claude.com/docs/en/worktrees (a worktree's setup is redone; gitignored build output goes with it at cleanup).
    - TODO 45 and 49.
- One builder at a time under the lead, in the one build folder, the tracks taking turns, as 0.9.2 was built.
  - Consequence: the simplest; no worktree, no second build, no rebase.
  - Side effects: a sound release's 70-minute run and the sound worker's renders stop UI building while they last.
- Separate sessions the user starts, a UI session and a sound session, each in its own worktree.
  - Consequence: the user talks to each directly.
  - Side effects:
    - Both share `TODO.md` and `DECISIONS_LOG.md` with the 808 session (claim the D-number first, stage only one's own hunks).
    - The user carries the coordination the lead would.
- Side by side with a shared compiler cache, sccache or ccache, so a worktree's first build reuses the other's objects.
  - Context: CMake's compiler launcher works with Ninja, not with the Visual Studio generator this build uses, and MSVC needs `/Z7` through CMP0141.
  - Consequence: cheaper second builds.
  - Side effects: a change to the build system first, with its own risk.
  - Sources:
    - https://cmake.org/cmake/help/latest/prop_tgt/LANG_COMPILER_LAUNCHER.html
    - https://docs.rs/crate/sccache/0.14.0/source/README.md
    - https://ccache.dev/platform-compiler-language-support.html

### What is the next release, and how much does it hold?

- Recommended: 0.9.3, UI only, in three bundles.
  - It holds the try's findings that lose work, block or show something untrue.
  - It holds 0.9.2's known small faults and what loses work: U2, U4, U6, K5, K13, K14, TODO 60's lost path and greying, the preset field after a saved sound, a learn as an undo step.
  - Context: 0.9.2's notes promise these; TODO 60's path and U4's kept small scale outlast a restart.
  - Consequence: a short release on the rule of D468.
  - Side effects: the computer keyboard and the tempo wait one release more.
  - Sources:
    - Mozilla's severity S1, data loss with no workaround, "likely dot release driver": https://wiki.mozilla.org/BMO/UserGuide/BugFields
    - Ubuntu's fix-only updates, which take likely data loss and minimal changes: https://ubuntu.com/project/docs/SRU/reference/requirements
- 0.9.3 with the whole first-minutes block as well: the computer keyboard, the tempo well, Save sound by the name, a macro's targets, the opening.
  - Consequence: one larger release, six to eight bundles.
  - Side effects: three picks with drawings first; days longer; against the short-list rule.
- 0.9.3 with the try's findings only, one bundle.
  - Consequence: out fastest.
  - Side effects: K5, K13, K14 and TODO 60's lost path wait a release more.
- A sound release first: TODO 58's measured repairs with the owed full runs.
  - Consequence: the measured work is safe in git soonest.
  - Side effects: the players' known faults wait.

### Does the Mac go out in every release, and who repairs its failing checks?

- Recommended: the Mac in every release, the same day.
  - `release.yml`'s Mac job comes back on (commit 03c7328 shows how).
  - `macos.yml` runs by hand with its tests before each tag.
  - The UI builder repairs the 15 "Panel: menus" checks in 0.9.3 from that workflow's log.
  - Hosts and devices on the Mac stay with the user's Mac session.
  - Context: 0.9.2's Mac files exist, built by hand from a commit after the tag, while the README and notes say Windows only; nothing has run since the compile fix.
  - Consequence: one tag gives both, from the same commit.
  - Side effects:
    - A red Mac stops the tag. The macOS workflow took 40 to 86 minutes with tests on 2026-11-28, queue included.
    - The .pkg stays unsigned (D234): on macOS 15 and 26 a player opens Privacy & Security, clicks Open Anyway and gives an administrator password. A 99 USD a year Developer ID would end that.
  - Sources:
    - Surge XT builds every platform on every commit: https://surge-synthesizer.github.io/nightly_XT
    - Vital's last releases are listed for all platforms on the same dates: https://www.kvraudio.com/product/vital-by-matt-tytel/timeline
    - Apple on Sequoia's Gatekeeper: https://developer.apple.com/news/?id=saqachfa and https://support.apple.com/en-us/102445
    - On Open Anyway and the password: https://eclecticlight.co/2024/10/01/living-without-notarization/
- The Mac a release behind, built and attached by the user from their Mac when they have time.
  - Consequence: Windows releases never wait.
  - Side effects: each release's notes and the README must say which Mac version is current; the Mac may carry faults Windows has lost.
  - Source: a KVR developer reports the Mac at about 25 % of his sales and 65 % of his support calls: https://www.kvraudio.com/forum/viewtopic.php?p=7920286
- Windows only again until the UI track's releases are done, as D376 had it; the 0.9.2 Mac files stay up as they are.
  - Consequence: no Mac work now.
  - Side effects: the README and notes say so; Mac players stay on 0.9.2.

### When do the parked click and audio runs run again?

- Recommended: once now, on today's tree, while the user is away, as the release step 0.9.2 skipped.
  - The runs: the app's suite (about 32 minutes), the click run with the guard (about 23), the engine's suite (4), the levelling tool (10). About 70 minutes, which also write the first render-hash reference.
  - Context: since the 0.9.1 bundle the determinism group has no result, and the load path changed in five places.
  - Consequence: a known baseline for the sound track, and the reference every UI release compares with.
  - Side effects: the machine does nothing else for 70 minutes. Not during the hand try. A failure becomes a sound-track item, not an urgent build.
  - Source: the user's rule to test sound properly only at a release (2026-12-11); `GEMINI.md`'s release procedure (D457) lists these runs at every release, and 0.9.2 skipped them (D472).
- At the first sound release only.
  - Consequence: no machine time now.
  - Side effects: a fault 0.9.2 brought shows only then, mixed with that release's own changes, and UI releases have no reference to compare with until then.
- At the next release, whatever it is.
  - Consequence: the same runs a little later.
  - Side effects: a UI release gets a 70-minute step it does not need.

### Do UI-only releases go out with no sound run at all?

- Recommended: no full sound run. The UI groups the release touched, plus one render-hash comparison of all 209 sounds against the last full run's reference. If any hash differs, the release waits for the full runs.
  - Context: most UI work touches `SynthAudioProcessor.cpp` or `src/parameters/`, so the files alone cannot prove the sound is the same.
  - Consequence: proof by bits in one test, minutes, not measured yet.
  - Side effects: the reference file has to be kept; the first one comes from the owed runs.
- No sound check at all, by the paths alone: no change in the engine's pointer, the bank, the presets' code, the parameters, the processor's audio and load paths.
  - Consequence: the fastest release.
  - Side effects: a change on the load path that changes a sound goes out unseen. Succession 808 played the 909 through all of 0.9.0 that way (D466).
- Every release runs the full sound runs, as `GEMINI.md` says now.
  - Consequence: the strongest check.
  - Side effects: 70 minutes on every UI release, against the user's rule.

### Does the sound track release on its own numbers or with the UI track?

- Recommended: one version line, each release UI, sound or both, in turn (0.9.3 UI, then a sound release, and so on).
  - The notes say which; only a release that touches sound runs the full runs.
  - Context: CoolSynth is one installer and one plugin with one version, `project(CoolSynth VERSION ...)` in `CMakeLists.txt`.
  - Consequence: each track releases when its list is done.
  - Side effects: more, smaller releases.
  - Source: Surge XT ships fix-only point releases on one line, three within a week in 1.2.x: https://surge-synthesizer.github.io/changelog
- Sound work waits and rides in the next UI release, which then runs the full runs.
  - Consequence: fewer releases.
  - Side effects: a UI release with sound inside waits 70 minutes more, and a sound fault holds back UI repairs.
- Sound releases raise the minor number (0.10.0), UI releases the patch number.
  - Consequence: the number says which track.
  - Side effects: the two lines still meet in one binary; the next UI release after a sound release is 0.10.1, not 0.9.x.

### Where does a nice opening go?

- Recommended: in the release for playing without a MIDI keyboard, 0.9.4, designed then with a drawing.
  - What the window shows on the very first start, and a line pointing at the keys and the computer keyboard.
  - The start sound stays Reese unless the user picks another factory sound.
  - Context:
    - CoolSynth already reopens the sound in work after a quit, so the opening matters on the first start only.
    - Vital opens on "Init Preset". Surge XT opens a default patch the player can choose. Pigments Play's first start shows a sign-in pop-up, and it plays from the computer keyboard.
    - JUCE's own app wrapper stays silent when the device fails.
  - Consequence: the opening lands with the keyboard it points at.
  - Side effects: another start sound changes D212, with no DSP change. A sound made for the opening would be sound-track work, after TODO 62's room fix.
  - Sources:
    - https://forum.vital.audio/t/why-does-the-preset-name-always-go-back-to-init-when-i-close-vital/4736
    - https://surge-synthesizer.github.io/changelog
    - https://bedroomproducersblog.com/2026/08/04/arturia-pigments-play/
    - https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h
- Its own small release after the first-minutes block.
  - Consequence: designed apart, with room for a sound of its own.
  - Side effects: one release more.
- After the polish, or not at all.
  - Consequence: no time now.
  - Side effects: a new install keeps opening as it does.

### Where does TODO 58's postponed sound work go?

- Recommended: the first sound release, built beside 0.9.3 if the tracks run side by side, else right after it.
  - It holds the measured macro repairs, Pure Sub's Punch, Acid's comment, Grain's first grain, the renderer's reason, and the host's bounce. The library comes later.
  - Context: the 17 repairs and Punch are measured and sit in `build\sound-work`, which git does not track.
  - Consequence: they reach the bank before a clean loses them.
  - Side effects: the full runs at its release. Grain's change is an engine commit that the 303 and 808 sessions must hear about.
  - Source: D454 and D456, the user's postponement ("postpone stuff that will take extensive testing"), now met by the full runs at that release only.
- After the UI track's first three releases.
  - Consequence: the sound track waits.
  - Side effects: the measured work stays untracked weeks longer.
- Split: the measured repairs in one sound release now; the bounce, Grain and the renderer with the library.
  - Consequence: the safest part first.
  - Side effects: two full runs where one would do.

## Build time and disk

- No log here records a full local build's time.
- The nearest measure is the renderer's last full rebuild, read from its objects' times: 127 objects from 13:37:07 to 13:41:54 on 2026-12-06, 4 minutes 47 seconds.
- The plugin's shared code has 224 objects and the app's test program 337; a full Debug build of the default targets is estimated at 15 to 30 minutes on this computer (Ryzen 7 3700X, 8 cores, 16 threads, 32 GB). An inference, not a measure.
- GitHub's Windows runner built the Release in 21 and 24 minutes (D459); the 0.9.2 release run took 30 minutes start to end.
- E: has 127.4 GB free of 1,515 GB.
- `build\` is 79.4 GB: 7.8 GB of build output, tools included, and 71 GB of kept measurement folders.
- A worktree adds about 0.2 GB of sources (its git objects are shared) and a build folder of about 8 GB.

## What could not be found out

- A full local build's time.
- How long one sound's click or determinism check takes alone, and the render-hash test's own time: the groups' fixed tests have no logged times.
- How long the full try checklist takes a person.
- Whether the Mac's 0.9.2 files run: no Mac tries are written down, and no CI ran on 3af2afe.
- Whether files a .pkg installs stay free of quarantine on macOS 15 and 26: the one test found is from Big Sur.
- Whether a DAW on a current Mac blocks an unsigned plugin that a .pkg installed.
- What Vital, Surge XT, Pigments and Dexed do when no audio device is found; only JUCE's own wrapper is documented.
- Whether E2's types-first rule changed TODO 38's 909 fallback.
- Which of 0.9.2's changes, if any, changed a factory sound; the owed runs answer it.
- Online sources on how others order work after an early release name first-run problems only inside "a core flow broken" and "UX", never as a class of their own.
  - https://source.firefox.dev/docs/bug-mgmt/guides/severity.html
  - https://docs.cataclysmdda.org/ISSUE_TRIAGE.html
  - https://forum.vital.audio/t/vital-change-log/4724, whose first updates went to state that did not survive a save.
