# Contributing to CoolSynth

Bug reports, ideas, drawings and code are all welcome.

## Bugs and feedback

Open an issue on the [Issues page](https://github.com/tomcoolpxl/CoolSynth/issues).

For a bug, say what you did, what you heard or saw, and what you expected:
- the CoolSynth version (Preferences shows it) and whether it was the app, the VST3 or the CLAP
- your DAW and its version, your audio interface and your MIDI controller, if they play a part
- the sound you had loaded, or the saved sound or project, if you can share it

## Getting the source

The engine, JUCE and the CLAP wrapper are submodules, so clone with them:

```powershell
git clone --recurse-submodules https://github.com/tomcoolpxl/CoolSynth.git
```

In a clone made without them, `git submodule update --init --recursive` fetches them.

A release's source archive holds everything but JUCE: its `JUCE-VERSION.txt` names the JUCE version and commit and the line that fetches it into `external/JUCE`, and CMake stops with that line while it is missing.

JUCE has its own licence, apart from CoolSynth's MIT: whoever builds CoolSynth uses JUCE under its terms, the free [Starter licence](https://juce.com/legal/juce-9-licence/) within its conditions, a paid licence or the AGPLv3.

## Building on Windows

You need Git, CMake 3.22 or newer, and Visual Studio 2022 or its Build Tools.

```powershell
cmake --preset vs2022-debug
cmake --build --preset build-debug --config Debug
```

Debug builds are optimised, so they play in real time. Use `--config Release` for a build you want to give to someone else.

The VST3, the CLAP and the app land in `build/CoolSynth_artefacts/Debug`.

Add `-DCOOLSYNTH_ENABLE_VST3_USER_INSTALL=ON` to the first command to copy the VST3 into your user VST3 folder after every build.

## Building on a Mac or Linux

A version tag builds and publishes the Windows, Mac and Linux files together (Linux since 0.13.1); a build that fails on any of them stops the whole release (`docs/design/MACOS.md`).

On a Mac with Apple silicon you need the Xcode command line tools, CMake 3.22 or newer and Ninja (`brew install cmake ninja`):

```bash
cmake --preset macos
cmake --build --preset macos-debug
ctest --test-dir build -C Debug --output-on-failure
```

`scripts/ci/BuildAndTestMac.sh Release --package <name>` builds, tests and makes the installer and zips as a release does.

Linux builds with the presets `linux` and `linux-debug`; what it needs is in `docs/design/LINUX.md`.

## Running the tests

The whole suite is long, about an hour, since some groups play every sound of the bank:

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

Run the groups your change touches instead. `COOLSYNTH_TEST_ONLY` takes part of a group's name, several parts split by `|`:

```powershell
$env:COOLSYNTH_TEST_ONLY = 'Link:|Hosted VST3'
ctest --test-dir build -C Debug -R CoolSynthMidiLearnTests --output-on-failure
Remove-Item Env:COOLSYNTH_TEST_ONLY
```

The group names are the first argument of each `juce::UnitTest` in `tests/`.

`COOLSYNTH_TEST_SKIP` leaves groups out the same way.

The engine's own tests are `ctest --test-dir build -C Debug -R CoolSynthEngineTests --output-on-failure`.

A change to a sound or a generator also wants its click check, `COOLSYNTH_TEST_ONLY='Click detector'` with `COOLSYNTH_CLICK_ONLY=<sound name>`, and its determinism check, `COOLSYNTH_TEST_ONLY='Determinism'` with `COOLSYNTH_PRESET_ONLY=<sound name>`.

## Proposing a change

Fork the repository, make a branch in your fork, and open a pull request against `main`.

Keep one topic per pull request: a fix, a feature or a cleanup, not all three.

Say in the pull request what changes and why, and which tests you ran.

Every pull request gets an automatic check on GitHub:
- a Release build of the VST3, the CLAP, the app and the test program on Windows
- the app's tests, without the long groups that play every sound, and the VST3 loaded in a host
- about 40 minutes; a change to `docs/` or to Markdown files alone is not checked

Your first pull request waits for approval before the check runs, as GitHub does for first-time contributors.

The full sound runs over the whole bank are started by hand before a release.

## What a change must keep

Host parameters stay as they are: no parameter ID, name or order changes, so automation and controller mappings in saved projects keep working. `tests/HostNamesTests.cpp` holds them.

Saved sounds and projects keep loading:
- a new parameter raises `processorStateFormatVersion` and `patchFormatVersion`
- states from 0.9.0 on load, a setting they do not name at its default

The screen is a web page (`src/screen/page-play/`, `docs/design/screen.md`). A new part of it gets a `part=` name, so the app's MCP server (`src/mcp`) reaches it with `read_screen`, `click` and `screenshot`. `COOLSYNTH_WEB_PAGES` set to your checkout's full path makes the app read the pages from disk and reload them when you save.

Nothing in a test may open a dialog on the desktop: a failure prints to the console and ends the program (`src/diagnostics/QuietFailures.h`).

A feature that changes what a player sees or does updates the README, in proportion: a line for a small change.

## Changes to the sound engine

The engine is its own repository, [coolsynth-engine](https://github.com/tomcoolpxl/coolsynth-engine), a submodule at `external/coolsynth-engine`, shared with CoolSynth 303 and CoolSynth 808.

A change to it goes there first, as a pull request to that repository.

Once it is merged, a pull request here moves the submodule to the new commit, with any change it needs in this repository.

## Interface ideas and drawings

Ideas for the screen are welcome as an issue, with a sketch or a screenshot if you have one.

Drawings and mock-ups can also come as files in a pull request, in a folder of their own under `docs/design/mockups/`.

A prototype built on the prototyping kit, as web pages with the engine's real settings, follows `docs/design/prototyping/README.md`.

## Licence

CoolSynth's own code is under the MIT licence (`LICENSE`).

By opening a pull request you agree that your contribution is under the same licence.
