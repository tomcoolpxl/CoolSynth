# CoolSynth: rules for AI tools

The one shared instruction file for every AI tool; `CLAUDE.md` and `GEMINI.md` point here. It holds the rules and
the few facts needed at the start of a session. What is built is in `docs/architecture.md`; why, in
`DECISIONS_LOG.md`; open work, in `TODO.md`. Keep this file short: a fact that a document already holds gets a
pointer, not a copy.

## What CoolSynth is

- A bi-timbral, multi-engine synthesizer for Windows, the Mac (Apple silicon, macOS 13 or newer) and Linux: VST3,
  CLAP (through `external/clap-juce-extensions`), an Audio Unit on the Mac, and a standalone app. JUCE 9.0.5, C++20,
  CMake.
- The engine is its own repository, `tomcoolpxl/coolsynth-engine`, the submodule `external/coolsynth-engine`; paths
  written `src/synth/...` are inside it. An engine change is committed and pushed there first (its `main`), then
  the new submodule pointer here. It uses no JUCE GUI module.
- A sound has two layers, each with three source slots, three filter slots and six effect slots, one arp and chord,
  eight macros, and six master effects. The factory sounds are `resources/presets/*.csbank`.
- The screen is a web page in a web view (WebView2, WKWebView, WebKitGTK 4.1): the page in `src/screen/page-play/`
  and `src/screen/shared/`, the editor in `src/screen/WebEditor.cpp` and `ScreenView.cpp`, the link in
  `src/screen/LinkBridge.cpp`, the logic and rules in `src/interface/`. There is no C++ panel. Details:
  `docs/design/screen.md`.
- The kit's copies under `src/screen/shared/kit/` are generated; their source is `docs/design/prototyping/kit/`.
- Controllers: `src/midi/` and `docs/design/CONTROLLERS.md`. Linux: `docs/design/LINUX.md`. The Mac:
  `docs/design/MACOS.md`.

## Where things are

- `README.md`: the player's overview. `docs/guide.md`: the player's guide. `docs/install.md`: installing.
- `docs/architecture.md`: the architecture as built, with "What 1.0 keeps". `docs/design/`: the specifications.
- `docs/release-1.0-plan.md`: the plan to 1.0.0. `docs/releases/<tag>.md`: each version's notes.
- `docs/design/prototyping/`: the kit, the generated facts, the designer's prototypes; its order of work and
  status are in `STATUS.md` there.
- `installer/`, `scripts/ci/`, `.github/workflows/`: installers, CI builds, the release.
- `tools/`: the renderer, the preset normalizer, the checks for the page, the map scripts.

## Building and testing

- Windows: `cmake --preset vs2022-debug`, `cmake --build --preset build-debug` (the folder `build`; one target
  with `cmake --build build --config Debug --target <name>`). The Debug configuration is compiled optimised, so it
  plays in real time. The Mac: `cmake --preset macos`, `cmake --build --preset macos-debug`. Linux:
  `cmake --preset linux`, `cmake --build --preset linux-debug`.
- Required for a change: one Debug build and the tests the change touches. `COOLSYNTH_TEST_ONLY=<part of a name>`
  runs a subset, `COOLSYNTH_TEST_SKIP=<names>` leaves groups out; the whole suite is
  `ctest --test-dir build -C Debug --output-on-failure`.
- A test copy of the app gets its own settings with `COOLSYNTH_SETTINGS_FILE=<full path>`. `COOLSYNTH_WEB_PAGES=
  <checkout>` reads the page from disk; `COOLSYNTH_WEB_LOG=1` writes the editor's log. Validators and hosted tests
  run with `COOLSYNTH_TEST_HOST=1` and `COOLSYNTH_LIBRARY` at an empty folder.
- `CoolSynthRender` and `CoolSynthPresetNormalizer` are not in the `build-debug` preset: rebuild them by target
  after a change to a bank file or the engine.
- UI tests check behaviour and real faults. A check that fails only because a layout changed on purpose is
  deleted, not repaired.
- Sound checks: only the cheap ones for what a change touched, seconds each: its render (`CoolSynthRender --preset
  <name>`), `COOLSYNTH_TEST_ONLY="Click detector" COOLSYNTH_CLICK_ONLY=<name>`, the levelling tool's `--only
  <name>`, `COOLSYNTH_TEST_ONLY=Determinism COOLSYNTH_PRESET_ONLY=<name>`. A broad change checks the sounds it can
  reach, and the report says which set and why. No whole-bank runs, locally or on GitHub; `sound-runs.yml` runs
  only on the owner's word.
- The app's MCP server (`src/mcp`, switched on in Preferences, `http://127.0.0.1:47613/mcp`) reads and works the
  running app: `read_screen`, `click`, `hover`, `drag`, `screenshot`, `play`. Check anything visible that way and
  ask the owner only for ears and hands. Every part a build adds to the page gets its `part=` name in the same
  build, so those tools reach it.

## Build pitfalls

- The folder `build` is shared by every session: one builder at a time in it. A build that stops with MSB4166
  ("child node exited") is run again before anything else is suspected.
- After a change to a header the processor includes, rebuild all plugin targets and run the "Hosted VST3" tests. A
  crash in a hosted test inside code nobody touched is a stale object file first: delete the shared code's object
  files and rebuild before reading for a bug. The renderer and the normalizer go stale the same way.
- New processor or editor tests go in their own `juce::UnitTest` class with `std::make_unique`: many of them as
  locals in one `runTest()` overflow the 1 MB stack in Debug, and the runner dies before its first line.
- To see the page without starting the app: the headless checks in `tools/` (`guide_pictures.py`,
  `kept_views_check.py`, `prototype_check.py --shoot DIR`) picture it on the stand-in synth at 1280 by 985.

## A shared checkout

- Several sessions and tools work in this folder at once. Stage and commit only your own files, by path, after
  reading each file's diff; a file may carry someone else's unfinished change.
- Never `git add -A`, `git stash`, `git reset`, a forced push, or a pull that sets others' uncommitted work aside.
- `DECISIONS_LOG.md` is shared: push your entry before citing its D-number, and check the number is free first.
- A running `CoolSynth.exe` or renderer may be another session's or the owner's: read its command line before
  closing it.

## Compatibility

- From 1.0.0, "What 1.0 keeps" in `docs/architecture.md` rules, held by `tests/CompatibilityTests.cpp`: the host's
  list only grows at its end, a choice list keeps its length (a new entry takes a reserve place), and a file says
  from which version it is readable.
- A state names every parameter; a new parameter raises `processorStateFormatVersion` and `patchFormatVersion`.
- A new float parameter is a `coolsynth::parameters::FloatParameter`, so typed values read back.
- Output is deterministic, held per sound by `tests/DeterminismTests.cpp`.

## Working rules

- Build what was asked and nothing more. Change only what the task needs; match the code around it; remove only
  what your own change made unused. Fix at the general place, not with a one-off patch.
- Every choice that is the owner's goes to the owner as a pick list, each option with its context and consequence,
  the recommended one first. When the owner is away, take the recommended option and log the options in
  `DECISIONS_LOG.md`.
- Research online how others solve a problem before proposing or coding a fix, and name the sources.
- Ask before a large refactor, a change of the directory structure, or removing tests.
- `TODO.md` holds open work only: add an item before starting it, remove it once verified, and record what was
  decided in `DECISIONS_LOG.md`.
- Commit on `main` and push to `origin` after each verified chunk; no branches. Only the designer's prototypes
  come as pull requests.
- Docs follow the code in proportion: `docs/architecture.md` when the engine changes (with
  `python tools/site/build_engine_map.py --png`), `docs/design/screen.md` and `docs/guide.md` when the screen does.
- When a setting or module type changes: run the test group "Prototyping facts" with `COOLSYNTH_WRITE_FACTS=1`,
  then `python docs/design/prototyping/kit/make_facts_js.py`, carry the result into
  `src/screen/shared/kit/facts.js`, and commit them together.
- No heredocs or here-strings in shell commands: write scripts and commit messages to a file and pass the path.
  PowerShell runs with `-NoProfile`.

## Words for players

- Text a player sees (the screen, the installer, the README, release notes) uses plain words and the standard
  synth and DAW terms, in short lines. No internal jargon, no homemade paraphrase.
- CoolSynth is "a bi-timbral, multi-engine synthesizer", never "hybrid"; release notes open with those words.

## The README

The owner's rules; every session that touches the README or writes docs for a release keeps to them, and reads
the README against them once before a tag.

- Headings are the plain standard ones: Install, Getting started, Features, Interface, Documentation, License.
- Under Features every feature is a bullet with its details in sub-bullets.
- It describes the synth as a whole: a new feature gets no more words than an old one, how-tos go to
  `docs/guide.md`, and nothing per version ("new in", which saves load) appears; that belongs in `docs/releases/`.
- The Install section matches what the latest release holds, for every system, as a block to copy per system.
  `docs/install.md` has the details; every release note's Install section leads with Scoop's two lines and the
  one-line installers before the setup programs.
- The MiniLab 3 is one controller among many: named only in the list of controller presets, with no link.
- Pictures are of the app's window, 2560 wide (2x), the default look first, shot with the MCP server's
  `screenshot` at scale 2; never 1x, never stretched. Shoot them again when the look changes.

## Releases

- Set the version in `CMakeLists.txt` (`project(CoolSynth VERSION ...)`), write `docs/releases/<tag>.md` (one line
  per paragraph and per bullet: the release page shows every line break), push the tag. A candidate is tagged
  `v1.0.0-rc.N` and is published as the latest release, like any other.
- `.github/workflows/release.yml` builds, packages and publishes Windows, the Mac and Linux together and runs no
  tests; a build that fails on one system stops the release.
- After a tag is pushed, push nothing to `main` until the release is published.
- Before a candidate: one green validators run on the commit (`gh workflow run validators.yml --ref main -f
  ref=<commit>`); a validator failure is a blocker.
- A release that changes the recorded instruments' download checks the changed instruments' levels with the
  levelling tool's `--only`.
- The Scoop bucket (`tomcoolpxl/scoop-bucket`) follows the latest release; `gh workflow run Excavator -R
  tomcoolpxl/scoop-bucket` refreshes it at once.

## Prototypes

- The designer hands in a folder `docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/` as a pull
  request. The lead, not the owner, checks it (main's copy of `tools/prototype_check.py` with `--base
  origin/main`), reads the page scripts the check lists before opening the folder, merges a pull request that
  passes and changes only its own folder, and writes the status and open decisions into `STATUS.md`.
- A prototype is a proposal: a merge is not a decision, a mock-up decides only its own part, and nothing is built
  from it until the owner names it for a release. The order of work: questions to the owner first, then the build.
