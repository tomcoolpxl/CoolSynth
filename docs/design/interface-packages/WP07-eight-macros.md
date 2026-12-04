# WP07: 8 shared macros, and the sound's own arp

Built by an agent on 2026-11-29 (engine 6af32b4, then the commits here that name WP07); waits for the lead's check. It changed the shared engine and the saved format.
The gaps it left are marked "GAP (WP07 question)" in the code and listed in its report.
Decided in D375 (8 macros per sound, shared by both layers; saves from 0.8.0 and older are refused, with no migration) and D380 (whose macros are which; the sound's own arp).
Where something is not decided or drawn, build the plainest thing that works, mark it "GAP (WP07 question)" and list it in the report.

CoolSynth stays not releasable until WP10 (D375).

## What it is for

One set of 8 macros for the whole sound in place of 4 for each layer, so the Play strip's 8 knobs all work, and one arp and chord for the whole sound that each layer follows unless it has its own.
Every factory sound must play as before.

## Found out: how it is today

Macros.
- Parameters `pA.macro1` to `pA.macro4` and `pB.macro1` to `pB.macro4` (`src/parameters/v3/PartParameters.cpp` 425, 459 to 495, 652, 799). The first eight host parameters are layer A's four macros, layer A's Glide, Brightness, Space and the master volume (`src/parameters/ParameterLayout.cpp` 303 to 331, D216).
- Engine: `macroCount = 4` (`Part.h` 56), a part's own array of macros (`Part.h` 95), `ModSource` ends `genv, step, macro1..macro4, wheel, bend, expression, chaos, count` (`Modulation.h` 23 to 52), `trackedGlobalSources` is an array of 9 (`Voice.h` 141), a part smooths its macros into frame slots (`Part.cpp` 540 to 570), `LiveLayer::sources` is an array of 26 tied to the count by a `static_assert` (`LiveTap.h` 35, `Voice.cpp` 758), `isPartWideSource` names macro1 to macro4 (`EffectRoutes.h` 47 to 58).
- A layer's macros move only that layer's voices and inserts, and the master effects through that layer's 8 effect routes (`SoundUnit.cpp` 458 to 477, 551 to 574). Nothing keeps layer A's and layer B's macros in step.
- Names: `macros = names=...` and `b.macros = names=...` in a bank file, `BankPreset::macroNames` (`src/presets/BankFile.h` 53), `LayerSound::macros` (`SynthAudioProcessor.h` 226 to 237), state attributes `layerAMacros`, `layerBMacros`, My Sound files `macrosA`, `macrosB`. A missing name falls back to "Tone", "Character", "Time", "Movement" (`InterfaceModel.cpp` 22, 682 to 686); the host shows "A1 Bite" or "A Macro 1" (D248).
- The bank parser takes exactly four names (`BankFile.cpp` 639 to 663) and `macro1` to `macro4` as sources (175 to 188) and as starting values.
- Of 139 factory sounds 133 fill one layer and 6 fill both (Deep Field, Juno Pad, Supersaw, Tine Clav, Fizz Melody, Sea Pad). None names more than four macros. The six give both layers the same four names; their `b.macros` lines are at `05-observatory.csbank` 90, `08-studio-1982.csbank` 36, `09-main-stage.csbank` 49, `14-night-bus.csbank` 67, 181 and 392. The 808 Kit sets starting values (`08-studio-1982.csbank` 216).

Loading.
- A sound with any `pB.` entry fills both layers (`setCurrentProgram`, `SynthAudioProcessor.cpp` 955 to 984). A one-layer sound goes into the layer in view and the other layer is kept (`loadIntoLayer`, 1011 to 1064); global settings come along only when the other layer is empty; the name becomes "A-name + B-name".

The arp and the chord.
- One arp for each layer, 17 settings each (`src/parameters/ParameterIDs.h` 26 to 62), and one chord for each layer (`pA.chord.*`); the tempo is shared. Bank lines `arp`, `b.arp`, `chord`, `b.chord`; 9 sounds have `arp`, one has `b.arp` (Sea Pad).

Saved state.
- `processorStateFormatVersion` is 17 (`SynthAudioProcessor.cpp` 58), checked in `setStateInformation` (1418 to 1449), which migrates 9 to 16. `patchFormatVersion` is 16 (`src/presets/PatchState.h` 14), checked in `parseWrappedPatchXml` (`PatchState.cpp` 24 to 61), which migrates 8 to 16. Release 0.8.0 has the same two numbers.

Places that count macros as four, beyond the above: `SynthAudioProcessor.cpp` 37 to 44, 211 to 216, 1496, 1505 and `.h` 231, 275, 464, 536; `InterfaceModel.h` 47 (a page holds 4); `ModRoutings.cpp` 187; `RemoteControlPages.cpp` 27 to 37; `PlayStrip.cpp` 119 to 128, 199 to 213; `Skin.h` 24, 45; `Matrix.cpp` 689; `Rack.cpp` 2100.
CoolSynth 303 and 808 do not use macros or `ModSource`, but both build against `PartSettings` and `LiveLayer`.

## What to build

The engine, in `external/coolsynth-engine`, committed and pushed there first.
- 8 macros: `macro5` to `macro8` come after `chaos` in `ModSource`, so every existing number keeps its meaning. Everything that follows the count follows: the tracked sources, the frame slots, the live record, the part-wide sources of the effect routes.
- The 8 values are the sound's: both parts are given the same 8, and each part's voices, inserts and effect routes read them as before.
- The engine's own tests for it; the engine's determinism tests pass.

The parameters.
- `macro1` to `macro8`, the sound's, in place of the two layers' four. They are the first eight a DAW sees; Glide, Brightness, Space and the master volume follow (the plan's default).
- A host sees the sound's name for a macro as it does today, numbered 1 to 8 without a layer's letter; the exact words are a gap.

Whose macros are which (D380).
- Layer A's sound owns macros 1 to 4. A sound loaded into layer B brings its four onto 5 to 8: its routings' sources and "scaled by", its effect routes, its names and its starting values are moved from 1 to 4 to 5 to 8 as it is loaded.
- A two-layer sound is one sound: its macros are 1 to 4 for both layers, and one knob moves both. 5 to 8 are free unless it names them.
- A one-layer sound loaded into layer A while layer B is kept: A's knobs 1 to 4 take the new sound's names. If layer B was the other half of a two-layer sound and so reads 1 to 4, its references, names and values move to 5 to 8 first, so B goes on as it was.
- A layer emptied gives its knobs' names back; a knob no routing reads and that has no name is "Free", as the Play strip shows it now.
- A saved sound of both layers keeps its 8 names and loads whole.
- What is not covered above (a layer A sound that itself reads 5 to 8 when another is loaded into B, for one): the plainest thing, as a gap.

The bank.
- `macros = names=` takes from one to eight names. The six `b.macros` lines go; `b.macros` is then an error that says a sound has one set.
- `macro5` to `macro8` are sources, "scaled by" and starting values like the first four.
- Every factory sound must sound as before: with every macro at 0 nothing changes, and a macro turned moves what it moved before, plus, in the six two-layer sounds, what the same-named macro of layer B moved.

The sound's own arp and chord (D380).
- A third arp and chord, the sound's, with the settings a layer's have today. Each layer has a switch, "Own arp": off, the layer plays the sound's arp and chord; on, its own. The switch covers the chord too.
- The plainest place for it is where a part is given its settings: a part whose switch is off is handed the sound's arp and chord. Say in the report whether the engine had to change for it.
- In a bank file `arp` and `chord` are the sound's; a layer's own are written with the layer's letter and switch its "Own arp" on. Sea Pad's `b.arp` is layer B's own.
- A one-layer sound loaded beside a kept layer: its arp and chord become that layer's own, with its switch on, so the kept layer plays as it did; loaded into an empty sound they are the sound's. A gap for the user to confirm.
- The Notes card (`src/plugin/panel/Rack.cpp`) and Home's Arp and Chord pages (`InterfaceModel`) show the set the layer in view plays; the Notes card gets the "Own arp" switch where the two-faces mock-up has it, in the plainest form. The Play strip's Arp button and box are WP10.

The saved format.
- `processorStateFormatVersion` 17 to 18 and `patchFormatVersion` 16 to 17, once, for everything in this package. No migration: a project's or the app's state of 17 or older, and a saved sound of 16 or older, are refused, and the migrations of older versions are taken out.
- A refused state leaves CoolSynth on its starting sound and says so once on the hint line; a refused saved sound is not loaded and says so. The words are a gap; how My Sounds lists files it cannot open is a gap.

The panel and the model.
- The Play strip's 8 knobs are the 8 macros, each with its name, a learn menu and a ring like the first four; a macro without a name or a routing is "Free", faint.
- Macros 4 to 8 take the colours the user approved on `docs/design/mockups/coolsynth-etched-macros.html` (D380), macros 1 to 3 the drawing's own: the palette holds eight macro colours, used for the Play strip's value bands, a knob's rings in the rack, the Matrix's dots, bars and lenses and the knob's box. A "Free" macro stays faint.
- Home's Macros page in `InterfaceModel` holds four knobs: a second page for 5 to 8 after it is the plainest thing, as a gap. The CLAP's remote control pages follow the same way.
- `ModRoutings` names all 8 by the sound's names; the Matrix and the rack's rings and knob's box follow.
- The MCP: `get_sound`, `list_parameters`, `set_values` and `read_screen` say 8 macros and the two "Own arp" switches; the tools' descriptions follow.

## What must stay untouched

- How every factory sound sounds.
- The drawings, and the panel's look apart from knobs 5 to 8 coming alive.
- `src/mcp/McpServer.*`.
- CoolSynth 303 and CoolSynth 808: do not build or change them. Say in `TODO.md` that both need a rebuild against the new engine, with the engine's commit.

## Checks

- The engine's tests; the engine's determinism tests.
- "Every factory sound plays as before": the render hashes and `DeterminismTests`, with the macros at rest. Where a hash moves, find out why before accepting it, and list each one with its reason.
- Macros: turning macro 2 of Supersaw moves layer A's detune and layer B's shape; a sound loaded into layer B has its routings on 5 to 8 and its names on knobs 5 to 8, and layer A's knobs move nothing in it; a sound loaded into layer A beside the other half of a two-layer sound leaves that half playing as before, on 5 to 8; undo puts a load back whole.
- The bank: one to eight names; `macro5` as a source; `b.macros` refused with its message; all 139 sounds parse.
- The arp: a layer with its switch off plays the sound's arp and chord, on its own; Sea Pad plays as before; the nine sounds with an arp play as before.
- The format: a state of 17 and a saved sound of 16 are refused with their words and change nothing; a state of 18 and a saved sound of 17 go round whole (every parameter named, the 8 names, the two switches).
- The host: the first eight parameters are the 8 macros, then Glide, Brightness, Space, the master volume; a macro's name follows the sound.
- Every test the change touches is moved, each still testing what it tested: the fact-finding named them in `tests/ControllerTests.cpp` 440 to 599, `tests/V3BankTests.cpp` 83 and 106, `tests/V3GlobalModulatorTests.cpp` 229 and 278, `tests/PatchStateTests.cpp` (the count at 74 and every version test from 164 to 952), `tests/AudioScenarioTests.cpp` 272 and 502 to 522, `tests/ClickDetectorTests.cpp` 344 and 391, `tests/PanelModelTests.cpp`, `tests/InterfaceModelTests.cpp`, `tests/HostedPluginTests.cpp` 103, `tests/McpServerTests.cpp`, `tests/PanelTests.cpp`, `tests/PanelLidTests.cpp`, `tests/KitTests.cpp` 304, `tests/V3MatrixTests.cpp` 193, and in the engine `tests/V3ModulationTests.cpp` 165 and `tests/V3LiveTapTests.cpp` 179.
- The pictures: `panel-play.png` with knobs 5 to 8 alive on a sound that fills them (a one-layer sound loaded into each layer), both themes.
- The whole suite once at the end.

Not for the agent: the running app and the hosts. Do not start them or touch the screen.
- If linking the VST3 or the CLAP fails because the file is in use, go on and link them later. Never close a program you did not start.

## Done when

- The engine's change is committed and pushed in the submodule, then the pointer here.
- The build (the test program, the app, the VST3, the CLAP) and the touched tests pass; the whole suite is run once at the end.
- `docs/architecture.md`, `GEMINI.md` where they name macros or the arp, `TODO.md` item 42 and the note for 303 and 808, `docs/design/INTERFACE_PLAN.md`'s status line and this file's first lines say what was built.
- Commits on `main`, small and checked, each pushed; only your own files, by path. `docs/design/mockups/lid/` is another session's.
- The work is large: the engine first, then the parameters and the format, then the bank and the loading rules, then the arp, then the panel and the MCP; commit after each part that stands.

## Questions this package hands back, not answers

- The words a host shows for a macro, and for a refused save.
- How My Sounds lists a file it cannot open.
- A layer A sound that reads macros 5 to 8 when another sound is loaded into layer B.
- Whether a loaded sound's arp becomes its layer's own, as written above.
- Home's second Macros page and the CLAP's pages for 5 to 8.
- The "Own arp" switch's place and words on the Notes card.
