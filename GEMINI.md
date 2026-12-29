# CoolSynth Project Rules

This is the shared project memory for every AI tool (`CLAUDE.md` and `AGENTS.md` point here). If your memory file
needs adapting, adapt this file. History is in git and in `DECISIONS_LOG.md`; this file holds only the rules and
the current state.

## What CoolSynth is now

- A bi-timbral synthesizer for Windows, the Mac and Linux: a VST3 plugin, a CLAP plugin, on the Mac an Audio Unit (AUv2), and a standalone app, built with
  JUCE 9.0.5 (C++20, CMake). The CLAP comes from clap-juce-extensions (`external/clap-juce-extensions`, D216, D217)
  and publishes remote control pages that follow the open card (`src/plugin/RemoteControlPages`).
- The Mac (J2, D234, D272): Apple silicon, macOS 13 or newer. Build with `cmake --preset macos` and
  `cmake --build --preset macos-debug` (Ninja Multi-Config in `build`, so the Windows commands below work too);
  `scripts/ci/BuildAndTestMac.sh` is the CI build, `installer/macos/package.py` the unsigned .pkg, `installer/macos/get.sh` the one-line installer (the release's
  `install-macos.sh`; `installers.yml` tries both one-liners by hand). The rest of the
  port (NEON, the helper threads, the audio-thread watch, the MiniLab) is in TODO J2.
- Linux (TODO J4, `docs/design/LINUX.md`): the user works on Manjaro. `cmake --preset linux` (Clang,
  Ninja Multi-Config in `build`) and `cmake --build --preset linux-debug`; the Windows commands below work too. GCC
  builds as well (D408). `scripts/ci/BuildAndTestLinux.sh` is the CI build, `installer/linux/` the downloads; the
  workflow runs by hand only; a version tag builds Linux with Windows and the Mac (D564).
  `installer/linux/coolsynth-instruments` downloads the recorded instruments, filled from `installer/Instruments.iss` (D565).
- Releases are on GitHub Releases, each with its notes in `docs/releases/<tag>.md`; a version tag builds and
  publishes Windows, the Mac and Linux together (D549, D564). The recorded instruments are zips on the Hugging
  Face dataset `tomccargo/coolsynth-instruments`: the v0.24.0 zips, organs still v0.3.0.
- The engine lives in its own public repository, `tomcoolpxl/coolsynth-engine`, a submodule at
  `external/coolsynth-engine` (D265), CoolSynth's alone (D593): CoolSynth 303 and CoolSynth 808 each carry
  their own engine, copied from the tag `machines-last`, the last commit with the 303, 808 and 909 code. Its
  `src/synth`, `src/sync` (the beat sync), `src/diagnostics` and its own tests are there, built as the interface
  libraries `coolsynth_engine` and `coolsynth_sync` that compile into each program; paths below written
  `src/synth/...` are inside it. It uses no JUCE GUI module, and from `juce::dsp` only `FFT` and `FilterDesign`. An engine change: commit and push it in the submodule (its `main`), then
  commit the new submodule pointer here. Its own tests run in `CoolSynthEngineTests`; everything that
  needs presets or the plugin, the determinism and click tests among them, stays in this repository.
- The V3 engine (`src/synth/v3/`): two layers, each with three generator slots, three processor slots, the sound's
  arpeggiator and chord (one of each, with a switch per layer for whether the arp plays it), and six effect slots (I1-I6); 8 macros for the whole
  sound (on the eight Pinned knobs, where a knob can instead be pinned to one setting, D494, D502); six master effect slots (F1-F6) at the end, any of 16 effect types. 219 sounds in 15 rooms (three program places kept as retired stand-ins: Basic Kit, 808 Kit, Succession 808)
  (`resources/presets/*.csbank`), including the recorded instruments of the Conservatory and the Museum's rebuilt
  classic synths.
- The screen is a web page in a web view (D684, D685; `docs/design/screen.md`): WebView2 on
  Windows (its runtime is part of Windows 11), WKWebView on the Mac, WebKitGTK 4.1 on Linux. The page is
  `src/screen/page-play/` with `src/screen/shared/` (the link, the kit's copies), zipped into the program; the
  editor is `src/screen/WebEditor.cpp` and `ScreenView.cpp`, and `src/screen/LinkBridge.cpp` serves it the
  synth's topics and actions. Its logic and rules live in `src/interface/` (`InterfaceModel`, `CardSettings`,
  `Modulators`, `Chain`, `RouteLines`, `SettingMenu`, `ViewSteps` and the rest). The title bar holds Layer A and B
  and the views Play, Synth and Matrix; the top card the chain, the scope and four faders; its low row Brightness,
  Space, the sound's name and Init | Save | Revert; the keys at the foot. `COOLSYNTH_WEB_PAGES=<checkout>` reads the
  pages from disk and reloads them on a save; `COOLSYNTH_WEB_LOG=1` writes the editor's log. There is no C++
  panel (no `PanelEditor`, `src/plugin/panel/` or `src/ui/`); `docs/guide.md` is the player's guide to the screen. `src/interface/InterfaceModel` drives the controllers' knobs and the Arturia MiniLab 3
  (`src/interface/MiniLab3Driver`, in the app and in the VST3 through Windows MIDI Services).
- Any MIDI controller plays the synth through the computer's controller setup (`src/midi/ControllerSetup.h/.cpp`,
  its map and ready profiles in `src/midi/ControllerMap`, read by `src/interface/ControllerInput`;
  `%APPDATA%\CoolSynth\controller.json`, D211). Knobs 1 to 8 hold the open card in pages of 8, the Pinned
  row's eight knobs with the Editor hidden (D448). DAW scripts for the MiniLab's pads are in `resources/daw-scripts/`.
- In a DAW (D216, `docs/design/CONTROLLERS.md`): the host's own mapping comes first. The first eight parameters are
  the eight knobs (D380; each a macro, a pin or a free knob 5 to 8's default, its lane named after what
  it moves, as "1 Cutoff", D502), then glide, Brightness, Space and the master volume; the CLAP's remote control pages
  are the eight knobs, then every filled card of both layers and the master effects in pages of 8 (D447); a note reaching CoolSynth by two routes within 3 ms plays once (`src/midi/DuplicateNoteFilter.h`).
- A new CoolSynth starts on Atelier's Quill Tines (D474). Stop ends every sound (All Sound Off, after a 3 ms fade).
- The app has an MCP server (D225, `src/mcp`): switched on in Prefs, on `http://127.0.0.1:47613/mcp`, registered
  for this project with `claude mcp add --transport http coolsynth http://127.0.0.1:47613/mcp`. Use it to read and set
  the running app while guiding a test, instead of asking the user to turn knobs. `read_screen` gives the page as
  text and `click`, `hover` and `drag` work it by name (D227, through `src/screen/shared/screen.js`); `screenshot`
  pictures the window (Windows only, `src/screen/WindowPicture.cpp`). Check anything visible that way, and ask the user only for ears and hands.
  For a listening pass, `tools/listening-pass` serves a local page whose buttons set each sound up through that
  server and play it, a reference and its before-and-after tries; the user's answers go to `marks.json` there.
  `make_items.py` writes `items.json` from `special.json` and a card per bank preset (a follow-up round from its
  own file with `--no-bank`); `server.py --precheck` plays every card first. Only what needs ears and has a reference goes on it (DAW and display checks are Claude's).
  `play` takes a `sequence` of timed, overlapping keys for lines with slides, and a `file` (a full path) to write
  what it played as a WAV, stereo 32-bit float at the device's rate, for measuring and the click detector (D443).
  Every part a build adds to the page gets its name for `read_screen`, `click` and `screenshot` in the same build,
  its `part=` attribute (else its `setting=`), as `fader.layerA` or `sound.name` (D443).
- Output is deterministic (D224): every random source restarts from its seed at a reset and when the host's
  transport starts, a bounce waits for sounds to load, and a voice cap by measured cost (`src/synth/v3/VoiceCost.h`)
  keeps a sound within half a block; `tests/DeterminismTests.cpp` holds every preset to it bit for bit.
- A state of this version must name every parameter (`buildSanitizedParameterStateTree`): a new parameter always
  raises `processorStateFormatVersion` and `patchFormatVersion` (D225). Older states from state 21 and saved
  sound 20 on load, a setting they do not name at its default (D466); older ones are refused. The Master Boost
  (`masterBoost`, 0 to +12 dB) sits above the Master fader's top; presets stay at -20 LUFS (D153). A controller's
  fader 4 runs along the Master's whole travel, 0 dB at four fifths (D228).
- Plugin checks (D228): `tests/HostedPluginTests.cpp` hosts the built VST3; pluginval and clap-validator live in
  `tools/validators` (not committed; run them with `COOLSYNTH_TEST_HOST=1` and `COOLSYNTH_LIBRARY` at an empty
  folder, so the plugin leaves the MiniLab, the flight log and the 3.8 GB library alone). A new float parameter
  is a `coolsynth::parameters::FloatParameter`, so typed values read back. The release's Mac job runs auval on the
  Audio Unit (`scripts/ci/BuildAndTestMac.sh --auval`); a failure stops the release (D624). JUCE numbers an Audio
  Unit's parameters by their IDs' `juce::String::hashCode()`: `tests/QualityFollowerTests.cpp` holds every ID's
  number to its own.

## Where things are

- `README.md`: the player's overview; `docs/guide.md`: the player's guide, its pictures in `docs/guide/` (shot headless from the page on the stand-in synth). `docs/architecture.md`: the architecture as built, with the engine map and the code map.
- `docs/design/`: the V3 engine's specification (`DESIGN_V3.md`, `REQUIREMENTS_V3.md`, `IMPLEMENTATION_PLAN_V3.md`,
  `SOUND_BANK_V3.md`), kept here. `COOLSYNTH_808.md`: the planned standalone 808 app (D264). `COOLSYNTH_303.md`: the planned 303 app, the TB-303 as its circuit (D275). `docs/design/screen.md`: the web editor, its link and its pages. `INTERFACE_ARCHITECTURE.md`: what lies under the screen (the live tap, the models, the flows). `INTERFACE_PLAN.md` and `interface-packages/`: the deleted C++ panel's plan and packages (D375), kept as history; its guide, `docs/interface-v3.md`, was deleted for 1.0 and is in git's history. `docs/minilab3-screen.md`: the MiniLab
  3 protocol as tested on the device. `docs/design/prototyping/`: the prototyping kit, the facts generated from the code, and the designer's prototypes (D557).
- `TODO.md`: open work only. `DECISIONS_LOG.md`: every decision, with the options and the reason.
- `docs/releases/<tag>.md`: the release notes of each version.
- `installer/`: the Inno Setup installer; `installer/macos/`: the Mac's; `installer/linux/`: Linux's. `scripts/ci/` and `.github/workflows/`:
  validation and release builds.
- `tools/`: the preset normalizer, the renderer, the library packer, the audition, engine-map and code-map scripts.

## Saved sounds and the host's list

- From 1.0.0 on, "What 1.0 keeps" in docs/architecture.md rules instead, held by `tests/CompatibilityTests.cpp`:
  the host's list only grows at its end, a choice list keeps its length (a new entry takes a spare's place), and a
  file says from which version it is readable. The rules below hold until 1.0.0.
- Nobody uses the software yet (D635, the owner, 2026-12-21). Until 1.0.0:
  - The host's list of settings may change freely: a setting that loses its use is deleted, not kept inert; a new
    setting or choice goes where it reads best, not only at the end. An older DAW project's automation may then
    point at another setting; it is reconnected by hand, and the release note says so in one line.
  - Saved sounds keep loading: every setting that still exists loads as before, and plain settings that were
    renamed or moved carry over. When the parameter contract changes, bump the state and patch formats and keep the
    older formats loading.
  - No conversion for a feature removed on purpose: a saved sound that used it loads without it.
  - Sounds that do not use a redesigned feature play bit for bit, with a test; a redesigned feature need not.
  - A sound saved with a newer version need not load in an older one.

## Project rules

- Keep one `TODO.md` item small enough for one review cycle. Update `TODO.md` before starting a chunk and after it;
  remove an item once it is verified, and record what was decided in `DECISIONS_LOG.md`.
- Every choice that is the user's goes to the user as a pick list, with context and consequences per option and
  the recommended one first. When the user is away, take the recommended option and log all options in
  `DECISIONS_LOG.md`.
- Research online how others solve a problem before proposing or coding a fix, and name the sources.
- Text a player sees (the screen, the installer, the README, release notes) uses plain words, no internal jargon.
- `README.md` (the owner's rules of 2026-12-13, D552). Every session that touches it, or updates docs for a release, keeps to them:
  - Headings are the plain standard ones: Install (the owner's word, 2026-12-21; it was Download), Getting started, Features, Interface, Documentation, License. No conversational heading.
  - What it is, in the standard words (the user, 2026-12-15): "a bi-timbral, multi-engine synthesizer", never "hybrid". The README's first line and the GitHub About text name the engines; release notes open with "a bi-timbral, multi-engine synthesizer".
  - Standard synth and DAW words, short lines. No homemade paraphrase.
  - Under Features every feature is a bullet with its details in sub-bullets.
  - It describes the synth as a whole. A feature of the latest release gets no more words than an old one; how-tos go to `docs/guide.md`.
  - No per-version facts: no line on which versions' saves load, no "new in". Those belong in `docs/releases/`.
  - The download part matches what the latest release holds, for every system the release workflow builds.
  - The MiniLab 3 is one controller among many (the owner, 2026-12-21): the README, the install page and release notes do not single it out; in the README it appears only as one name in the list of controller presets, with no link to its doc pages (the owner refused a "The MiniLab 3 in a DAW" link). It keeps working as it does.
  - Installing is offered in three places, each immediately actionable (the owner, 2026-12-21): the README's Install section, a block to copy per system; `docs/install.md`, the details and how to get Scoop; and every release note's Install section, which leads with Scoop's two lines for Windows and the one-line installers for the Mac and Linux before the setup programs.
  - Its pictures are 2560 wide (2x), Ice first, of the app's window; never a 1x picture, never a stretched one. Shoot them again when the screen's look changes. They are shot from the running app with the MCP server's `screenshot` at scale 2 and cropped to 2560 wide.
  - Before a release is tagged, read the README once against these points and against the release.
- Prototyping (D557, `docs/design/prototyping/README.md`):
  - The order of work is in `docs/design/prototyping/STATUS.md`, "The order of work": first the questions to
    the owner as pick lists, then the build, then the pull request, then the note, then the owner sees the result.
    A question is asked before the cost it decides, never after.
  - When a setting or a module type changes, run the group "Prototyping facts"
    with `COOLSYNTH_WRITE_FACTS=1`, then `python docs/design/prototyping/kit/make_facts_js.py`, and commit both.
  - The designer hands in a sketch (new layout) or a mock-up (a change of look, or a picked sketch's layout), each
    its own pull request adding one folder `docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/`:
    mock.css, an optional small mock.js, sketch .html files, views.txt (since 29 December 2026; no canvas, zip or
    font). The real page lays it over itself with `?mock=<folder>` on the made-up synth only; `compare.html?mock=`
    shows it beside the page as built.
  - The lead handles every pull request, not the owner: it runs the check, merges a pull request that passes and
    changes only its own folder, opens the folder in the page and the compare page, and writes the status, the
    evidence and the open decisions into `docs/design/prototyping/STATUS.md`. In a session the lead puts those
    decisions to the owner as pick lists on the mock-up page and notes each pick there with the pull request and
    the commit. A merge is not a decision; a mock-up decides only its own part.
  - To check a prototype pull request, run main's copy of the check on its branch:
    `git show origin/main:tools/prototype_check.py` into a temporary file, then that file with `--base origin/main`
    (`--shoot DIR` for the pictures the pull request's check also leaves as its artifact).
  - Before opening a folder in the page, read every script the check lists ("Page script:" lines).
  - His look reaches `src/screen/shared/designer.css` only by the lead's hand after the owner's pick; designer.css
    holds his values only (the old panel's look is `panel-look.css`). His folder then is history.
  - A prototype is a proposal: nothing is built from it until the owner names it for a release.
- Update `docs/design/` when the engine's scope changes, and `docs/architecture.md` when the engine changes: update
  the facts in `tools/site/build_engine_map.py` and the page, run `python tools/site/build_engine_map.py --png`,
  and commit both.
- Ask before a large refactor, a change of the directory structure, or removing tests.
- Required checks: the Debug build and the tests the change touches (`ctest --test-dir build -C Debug
  --output-on-failure` for the whole suite; `COOLSYNTH_TEST_ONLY=<part of a test's name>` runs a subset;
  `COOLSYNTH_SETTINGS_FILE=<full path>` gives a test instance of the standalone app its own settings file, its saved
  sound, faders, device and Prefs, so it neither reads nor writes the player's; the computer's options, the view
  and the look among them, go beside it with the suffix `.options` in place of `plugin.options`). The Debug
  configuration is compiled optimised (`coolsynth_config_flags`), so it plays in real time; keep JUCE's recommended
  config flags off CoolSynth targets.
- Sound checks come in three sizes (D477, WP20):
  - Locally, always: the sound or generator a change touched, with the cheap checks, seconds each: its render
    (`CoolSynthRender --preset <name>`), `COOLSYNTH_TEST_ONLY="Click detector" COOLSYNTH_CLICK_ONLY=<name>`, the
    levelling tool's `--only <name>`, `COOLSYNTH_TEST_ONLY=Determinism COOLSYNTH_PRESET_ONLY=<name>`.
  - Locally, when a change is broad: the set it can reach, minutes. Every sound that uses a changed generator;
    every sound after a change in the loading path or in shared DSP. The builder decides the set from what the
    change can reach and says in its report which set it ran and why.
  - No whole-bank sound checks before a release, locally or on GitHub (the owner, 2026-12-29: "I do not want big
    sound checks anymore. We have checked enough."). "Sound runs" (`.github/workflows/sound-runs.yml`) stays in the
    repository and runs only when the owner asks for it.
- A whole local run of the app's test program skips the bank renders GitHub's Sound runs do:
  `COOLSYNTH_TEST_SKIP="Click detector|=Determinism|Levels (0.10.2)"` (about 14 minutes since 0.35.0's clean-up, D672).
  The UI tests check behaviour and real faults only; a check that fails only because a layout changed on purpose is
  deleted, never repaired, and the page's look is checked by eye, through the MCP server's `screenshot`.
- The full runs on this computer stay a fallback, when GitHub cannot run them or the user asks for it: the click
  detector on every preset, `COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"` (its Brightness and Space
  sweep otherwise samples every third preset; D261), which holds the bank-wide click guard (D441); the app's suite
  with `COOLSYNTH_TEST_SKIP="bank-wide guard"` and no `COOLSYNTH_CLICK_ALL`; the engine's suite; the levelling tool
  over the bank. About 70 minutes with the machine doing nothing else.
- `CoolSynthRender` and `CoolSynthPresetNormalizer` are not in the `build-debug` preset: rebuild them by target
  after any change to a bank file or the engine.
- Commit on `main` and push to `origin` after each verified chunk; no branches, no pull requests.
- A release: set the version in `CMakeLists.txt` (`project(CoolSynth VERSION ...)`; Preferences shows it), write
  `docs/releases/v<version>.md` (one line per paragraph and per bullet: the release page shows every line break),
  then push the tag `v<version>`. `.github/workflows/release.yml` only builds, packages and publishes; it runs no
  tests (D457). Windows and the Mac since 2026-12-13 (D376's pause is over), Linux since 0.13.1 (D564): a build that fails on any of them stops the whole release.
    It builds only what it ships, the app, the VST3 and the CLAP (D584), no test programs. Test code builds on the
    Mac and Linux only in their own workflows (macos.yml, linux.yml), run by hand.
  - Before a release candidate: one green validators run on the commit (`gh workflow run validators.yml --ref main
    -f ref=<commit>`, `.github/workflows/validators.yml`); a validator failure is a blocker.
  - A release that changes sound is tagged on the cheap checks of what changed; it does not wait for "Sound runs"
    (the owner, 2026-12-29). Only on his word: `gh workflow run sound-runs.yml --ref main -f ref=main`, about an hour.
  - A release that changes the recorded instruments' download changes sound: check the changed instruments' levels
    with the levelling tool's `--only` (D625: 0.25.1 went out unchecked, and three instruments were off their level until 0.26.0).
  - The kit's facts (`docs/design/prototyping/facts/`) are not rewritten for a version: the "Prototyping facts" group
    leaves the version line out of its comparison (0.43.0). Rewrite them when settings, names or modules change:
    the group with `COOLSYNTH_WRITE_FACTS=1`, then `make_facts_js.py`, then the same two lines carried into
    `src/screen/shared/kit/facts.js`.
  - After a release tag is pushed, nothing is pushed to `main` until the Release workflow has published: commit
    locally and wait (v0.26.0's publish step got a 403 after pushes in between and the release was made by hand, D625).
- Keep terminal commands profile-free (PowerShell `-NoProfile`) to avoid profile noise.
- Never use heredocs (`<<'EOF'`, `<<EOF`, PowerShell here-strings) in shell commands. Write scripts, test snippets
  and commit messages to a file first and pass the file by path (`python script.py`, `git commit -F message.txt`).

## 1. Think Before Coding

**Don't assume. Don't hide confusion. Surface tradeoffs.**

Before implementing:
- State your assumptions explicitly. If uncertain, ask.
- If multiple interpretations exist, present them - don't pick silently.
- If a simpler approach exists, say so. Push back when warranted.
- If something is unclear, stop. Name what's confusing. Ask.

## 2. Simplicity First

**Minimum code that solves the problem. Nothing speculative.**

- No features beyond what was asked.
- No abstractions for single-use code.
- No "flexibility" or "configurability" that wasn't requested.
- No error handling for impossible scenarios.
- If you write 200 lines and it could be 50, rewrite it.

Ask yourself: "Would a senior engineer say this is overcomplicated?" If yes, simplify.

## 3. Surgical Changes

**Touch only what you must. Clean up only your own mess.**

When editing existing code:
- Don't "improve" adjacent code, comments, or formatting.
- Don't refactor things that aren't broken.
- Match existing style, even if you'd do it differently.
- If you notice unrelated dead code, mention it - don't delete it.

When your changes create orphans:
- Remove imports/variables/functions that YOUR changes made unused.
- Don't remove pre-existing dead code unless asked.

The test: Every changed line should trace directly to the user's request.

## 4. Goal-Driven Execution

**Define success criteria. Loop until verified.**

Transform tasks into verifiable goals:
- "Add validation" → "Write tests for invalid inputs, then make them pass"
- "Fix the bug" → "Write a test that reproduces it, then make it pass"
- "Refactor X" → "Ensure tests pass before and after"

For multi-step tasks, state a brief plan:

1. [Step] → verify: [check]
2. [Step] → verify: [check]
3. [Step] → verify: [check]

Strong success criteria let you loop independently. Weak criteria ("make it work") require constant clarification.
