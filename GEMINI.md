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
- Linux (TODO J4, `docs/design/LINUX.md`): the user works on Manjaro since 2026-12-03. `cmake --preset linux` (Clang,
  Ninja Multi-Config in `build`) and `cmake --build --preset linux-debug`; the Windows commands below work too. GCC
  builds as well (D408). `scripts/ci/BuildAndTestLinux.sh` is the CI build, `installer/linux/` the downloads; the
  workflow runs by hand only; a version tag builds Linux with Windows and the Mac since 0.13.1 (D564).
  `installer/linux/coolsynth-instruments` downloads the recorded instruments, filled from `installer/Instruments.iss` (D565).
- Version 0.3.0 was released on 2026-11-19 (D208, D209, D213): installer, VST3 and app zips on GitHub Releases;
  the recorded instruments as zips on the Hugging Face dataset `tomccargo/coolsynth-instruments`. Version 0.4.0
  followed on 2026-11-20 (J3, the CLAP, the stutter, D221 to D228), and 0.5.0 on 2026-11-21 (the Chip, Kick and
  TB-303 generators, the MiniLab scripts for Ableton, Bitwig and FL, D229 to D249), and 0.6.0 on 2026-11-23 (the
  first for the Mac, with its .pkg; the 808 drums in the Kit mode, D255 to D262, D272), 0.7.0 on 2026-11-25 (the
  808 circuits faster, the 303 and 808 apps beside it, D367) and 0.8.0 on 2026-11-28 (a player's list, D373: a
  search box and kinds in Home, the Mixer page, the Pitch and Mod strips, the latched arp line, the reverbs' Size
  in seconds, a layer never emptied by a pick for the other). 0.9.0 followed on 2026-12-06, Windows only (D376): the
  new panel (D375, packages 1 to 12), the Atelier and the Workshop's inits, 209 sounds; sounds and projects of
  0.8.0 and older do not load. 0.9.1 was stopped before it was public (D468). 0.9.2 is the loading repairs (D461,
  D466), the editing repairs, the Matrix as picked (D464, D465), Atelier first and the controller repairs (D467),
  released on 2026-12-07 (D472). 0.9.3 is a UI release of known faults, Windows only, nothing of the sound (D473): the
  first minutes (U2, U4, U6), the controllers (K5, K13, K14, a learn and a Remove undoable) and keeping (TODO 60,
  the host's preset field); the Mac stays on 0.9.2. 0.9.4 is the first sound release since the new interface,
  Windows only, the interface unchanged (D473): TODO 58's 17 knob repairs and Pure Sub's Punch, Acid's comment, a
  Grain note's cloud starting full (an engine change), the renderer's real reason, a bounce waiting a minute for an
  instrument. 0.9.5 is a UI release, Windows only, nothing of the sound (D474): the computer keyboard plays in the
  app by key position, the app's tempo with TAP, the opening on Quill Tines, a macro's targets in its hint, SAVE and
  Ctrl+S, the strips following a keyboard's wheels. 0.9.6 (clearer names, the DAW's lanes renamed once), 0.9.7 (the
  screens drawn from the sound) and 0.9.8 (a knob that does nothing says why) followed, UI releases. The redesign
  (D496, D498) came in four releases on 2026-12-12: 0.10.0 the new panel with the lid open and the looks Fresh and
  Ice, 0.10.1 the lid closed, 0.10.2 the level bars, the scope, the faders' meters and the arp's timing fix, 0.10.3
  the pins (D502, D514). 0.10.4 was built locally, never released (D517): a sound change ends the sound before in
  10 ms, so a load never needs Panic, and the pins', meters' and arp's known faults are fixed. 0.11.0 (2026-12-13,
  D538) carries that and the open lid's new layout: lanes with envelope cards, side tabs, the combine block, plain
  names, click to arm a macro, Clear in a macro's menu. 0.11.1 (2026-12-13, D535, D541) is the one-ring look: the
  layout draft's bigger knob, one ring, modulation as a dot with the range on demand. 0.11.2 (D543) takes the draft's small rules: Oct and Res, FX send,
  the lanes' colours and joined name strips. 0.12.0 (D544 to D547) takes the owner's picks from the draft: the VA order, the master effects in their own lane, Voices and a narrow Arp on the closed lid, two arrows at a card's edge with folded, normal and all-settings sizes in place of compact, and the x drawn under the pointer. 0.12.1 lists Juno Pad's and Deep Field's master effect routes once, layer A holding each with the two amounts added (TODO 66), and a test refuses a master route in both layers of one factory sound. 0.12.2 (D554, D555) saves the Boost in the app as the faders, lists a layer's insert routes under its effects in the Matrix, makes Amp EG and EG the card in hand on a click, ends the Undo button on any setting moved by automation or a controller, and keeps layer copies off the master effects' routes. 0.13.0 (D560) takes the outside designer's look without moving a part: his light look replaces Ice and his dark one Fresh, Inter and JetBrains Mono replace Archivo and IBM Plex Mono, the title is slanted with speed lines, and the lanes and the Pinned strip carry his grain. 0.13.1 (D564) is the first release with Linux downloads (D562), and the scope follows a delay's or reverb's tail (D563). 0.13.2 (D566) takes the rest of the designer's look (the small buttons' fill, the combine block's fill, grey arcs on a switched-off card, purple arcs on Amp EG and EG, the idle opacity of .38) and gives the Chord box an On switch over the chord's type. 0.14.0 to 0.16.0 (D568, D569) build the designer's layout in three steps: 0.14.0 the tab row, the Pinned bar of eight places with empty ones and Hide pinned, Fold under a card's picture and the narrower cards; 0.15.0 the top bar and the band under it (the chain in two rows, Always with white caps, the faders) and the modulation section of tiles over one settings card with upright switches; 0.16.0 Copy to B and Copy to A from the tab row, the layer-wide LFOs named Layer LFO 1 and 2 on the panel (the DAW keeps Global LFO), and a Matrix button on the settings card. 0.16.1 (D571, D572) is a finishing pass on that layout (a pinned place's ×, a card's Copy to layer B, Loop and Trigger as switches, the names Envelope and Layer Env, the voices and CPU on one line, wells sized to their values, the lanes' 10 corners), and 0.17.0 (D571) gives the screens around the panel the designer's shapes: the browser, Preferences, Save sound, the controller card, the small boxes, the knob's box and every menu (WP41). 0.18.0 (D571) draws the Matrix tab and the closed lid as the designer did (WP42): the Matrix a lane with his list rows and count, the closed lid the Pinned bar under the band over the Sounds, Arp, Chord and Voices lanes and a column of two buttons. 0.18.1 (D575) adds the designer's EG int to the EG card (the first filter's Env, Release behind the arrow) and his amount bar to the settings card (one of the source's modulations, set as its Matrix row). 0.18.2 (D577) makes the panel faster on Windows without changing a pixel, measured on Direct2D: kept pictures without JUCE's copy in main memory, a tab's editor ground kept, the Matrix list scrolled in place and the lit shadows kept. 0.18.3 (D579) keeps the app's window still when a card folds at a display scale such as 175 %: the window's frame is read from the editor's place in it, and a size a pixel off the one asked is taken as asked (tests/WindowFoldTests.cpp drives a window like the app's, never shown). 0.18.4 (D581) is a clean-up of parked interface findings: the fitted window inside the work area and on whole screen pixels, the amount bar's menu arrow at the tab row's size, the closed lid's Arp and Chord strips grey while off, the kit's panel.html nearer the app, and test hygiene. 0.19.0 (D582), not published on its own and released as part of 0.20.0, holds the designer's two engine controls: the EG card's Target (EG int to the cutoff, every source's pitch or the second's, `pX.voice.env2Target`) and Wheel on Layer LFO 1 (`pX.voice.wheelToGlfo1`), new parameters at the end of the list, state 24 and patch 23. 0.20.0 (D588) adds the Diode filter type (a diode ladder, `DiodeProcessor.h`) and each layer's Accent, Accent Threshold and Slide (`pX.voice.accent`, `accentThreshold`, `slide`) on the Voices card, new parameters at the end of the list, state 25 and patch 24. 0.21.0 (D590, D593) removes the machine sources (TB-303, Kick, 808 Drums, 808 Snare & Clap, 808 Metal; their type numbers 11 to 15 stay, as silent Off types no menu offers), rebuilds Acid and Succession 808 from the synth's own parts, drops Basic Kit and 808 Kit (their host program numbers kept as places that load nothing), loads an old sound with a removed source on a stand-in with a notice (`src/plugin/RetiredSources.h`), hides the Kit play mode from the menu, and cleans the engine to the synth's own (the machine code at the engine's tag `machines-last`, `docs/engine-handover-2026-12.md`); no new parameters, state 25 and patch 24. 0.25.0 (D604 to D606) builds the designer's newest page, "Consolidate master stuff", in both looks: a short top bar with an Arp button, a top card with the chain (the master effects after a bracket, a "+" or his pink flag between sources, a link's click leading to its block), the scope's padlock, lettered fader caps and six sliders, a bar with the sound's name, Save and Revert and the view switch (Controls, Play, Editor, Keys) in place of the lid, Hide pinned and Hide the keys, the sound list as a popup, and his title picture; no new parameters. 0.25.1 (D619) adds Modulate with and Remove modulation to a knob's menu, takes the designer's keys (48 white keys, C1 to A7) and small distances, and switches the installers to the v0.24.0 instrument packs; no new parameters. 0.26.0 (D621) adds the Vintage Chorus effect type (number 15), rebuilds the Alpha Juno Hoover, repairs Pure Sub, 808 Boom and Acid, keeps Succession 808's program number as a retired stand-in, and takes your own recordings in: Tune and Files on every source slot (`pX.gN.tune`, `pX.gN.files`), new parameters at the end of the list, state 27 and patch 26; a file dropped on a Sample or Grain card or chosen with Add files is copied into `Documents/CoolSynth/My Samples` (`src/plugin/OwnFiles.h`), and the older User folder of the library is still read after it. 0.27.0 (D624, D626) adds Quality in Preferences, the computer's like Multicore and no host parameter (Standard as before; High the voices at twice Standard's rate, two half-band stages down, and the Drive effect at 4x), each layer's envelope follower (`pX.follow.input`, `.attack`, `.release`, `.gain`; source number 30, after Macro 8; read on a frame grid of the sound unit, both layers then rendered in frame-sized pieces so the host's block size never changes the sound), new parameters at the end of the list, state 28 and patch 27, and the Audio Unit on the Mac (`CoolSynth_AU`, codes Tcpx and Csyn, auval in the release's Mac job). 0.28.0 (D627, D630) adds End on the Sample card (`pX.gN.end`, 0 to 1, default 1; matrix destinations G1 End to G3 End after Slide), new parameters at the end of the list, state 29 and patch 28; at End 1 the sample generator runs its old code, so older sounds play bit for bit. 0.29.0 (D634, D636) takes the designer's note of 20 December: one arp for the sound with Hold, Euclid, Div in his order, Offset and two loops (triggers and notes), a switch per layer for whether the arp plays it, Custom 1 to 3 chords with a Learn button, and the Play page's new row; Ratchet, Accent, New patterns and the layers' own arps and chords are gone from the engine and the host's list (D635), state 30 and patch 29. 0.30.0 (D638) lets a CLAP host modulate every continuous setting, a voice's Matrix destinations per note (`src/plugin/ClapHostModulation.h`, the engine's `HostModulation.h`), and names every host setting in the panel's words ("A Filter 2 Cutoff"); no new parameters, IDs and order unchanged. 0.34.0 (D664 to D670) gives a layer's own settings one place, the Layer lane with two layers (Output, Range, Voices, Layers) and the low row's small knobs with one, turns the strip's bar into one low row, tightens the panel to 987 (912 with one layer), names the envelopes Amp Env and Filter Env with Env Amount, makes the layer fader the layer's one volume (`pX.mix.level`, saved with the sound; Layer A and B Volume left the host's list), opens every cutoff to velocity, and puts the version behind the logo; state 33 and patch 32. 0.36.0 (D684, D685) makes the web page the only screen and deletes the C++ panel; no new parameters. Since 0.12.0 a version tag builds and publishes Windows and the Mac together (D549); the Mac's files of 0.11.1 and 0.11.2 were built on the user's Mac and added by hand. The Mac's first release from the workflow again is
  0.12.0 (`docs/design/MACOS.md`).
  The instruments are the v0.24.0 zips; organs is still v0.3.0.
- The engine lives in its own public repository, `tomcoolpxl/coolsynth-engine`, a submodule at
  `external/coolsynth-engine` (D265), CoolSynth's alone since D593: CoolSynth 303 and CoolSynth 808 each carry
  their own engine, copied from the tag `machines-last`, the last commit with the 303, 808 and 909 code. Its
  `src/synth`, `src/sync` (the beat sync), `src/diagnostics` and its own tests are there, built as the interface
  libraries `coolsynth_engine` and `coolsynth_sync` that compile into each program; paths below written
  `src/synth/...` are inside it. It uses no JUCE GUI module, and from `juce::dsp` only `FFT` and `FilterDesign`. An engine change: commit and push it in the submodule (its `main`), then
  commit the new submodule pointer here. Its own tests run in `CoolSynthEngineTests`; everything that
  needs presets or the plugin, the determinism and click tests among them, stays in this repository.
- The V3 engine (`src/synth/v3/`): two layers, each with three generator slots, three processor slots, the sound's
  arpeggiator and chord (one of each since 0.29.0, with a switch per layer for whether the arp plays it), and six effect slots (I1-I6); 8 macros for the whole
  sound (on the eight Pinned knobs, where since 0.10.3 a knob can instead be pinned to one setting, D494, D502); six master effect slots (F1-F6) at the end, any of 16 effect types. 219 sounds in 15 rooms (three program places kept as retired stand-ins: Basic Kit, 808 Kit, Succession 808)
  (`resources/presets/*.csbank`), including the recorded instruments of the Conservatory and the Museum's rebuilt
  classic synths.
- The screen is a web page in a web view since 0.36.0 (D684, D685; `docs/design/screen.md`): WebView2 on
  Windows (its runtime is part of Windows 11), WKWebView on the Mac, WebKitGTK 4.1 on Linux. The page is
  `src/screen/page-play/` with `src/screen/shared/` (the link, the kit's copies), zipped into the program; the
  editor is `src/screen/WebEditor.cpp` and `ScreenView.cpp`, and `src/screen/LinkBridge.cpp` serves it the
  synth's topics and actions. Its logic and rules live in `src/interface/` (`InterfaceModel`, `CardSettings`,
  `Modulators`, `Chain`, `RouteLines`, `SettingMenu`, `ViewSteps` and the rest). The title bar holds Layer A and B
  and the views Play, Synth and Matrix; the top card the chain, the scope and four faders; its low row Brightness,
  Space, the sound's name and Init | Save | Revert; the keys at the foot. `COOLSYNTH_WEB_PAGES=<checkout>` reads the
  pages from disk and reloads them on a save; `COOLSYNTH_WEB_LOG=1` writes the editor's log. The C++ panel
  (`PanelEditor`, `src/plugin/panel/`, `src/ui/`) is deleted; `docs/interface-v3.md` described it and is kept as
  history. `src/interface/InterfaceModel` drives the controllers' knobs and the Arturia MiniLab 3
  (`src/interface/MiniLab3Driver`, in the app and in the VST3 through Windows MIDI Services).
- Any MIDI controller plays the synth through the computer's controller setup (`src/midi/ControllerSetup.h/.cpp`,
  its map and ready profiles in `src/midi/ControllerMap`, read by `src/interface/ControllerInput`;
  `%APPDATA%\CoolSynth\controller.json`, D211). Knobs 1 to 8 hold the open card in pages of 8, the Pinned
  row's eight knobs with the Editor hidden (D448). DAW scripts for the MiniLab's pads are in `resources/daw-scripts/`.
- In a DAW (D216, `docs/design/CONTROLLERS.md`): the host's own mapping comes first. The first eight parameters are
  the eight knobs (D380; since 0.10.3 each a macro, a pin or a free knob 5 to 8's default, its lane named after what
  it moves, as "1 Cutoff", D502), then glide, Brightness, Space and the master volume; the CLAP's remote control pages
  are the eight knobs, then every filled card of both layers and the master effects in pages of 8 (D447); a note reaching CoolSynth by two routes within 3 ms plays once (`src/midi/DuplicateNoteFilter.h`).
- A new CoolSynth starts on Atelier's Quill Tines (0.9.5, D474; Main Stage's Reese before, D212). Stop ends every sound (All Sound Off, after a 3 ms fade).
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
  raises `processorStateFormatVersion` and `patchFormatVersion` (D225). Older states from 0.9.0's on (state 21,
  saved sound 20) load, a setting they do not name at its default (D466); older ones are refused. The Master Boost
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

- `README.md`: the player's guide. `docs/architecture.md`: the architecture as built, with the engine map and the code map.
- `docs/design/`: the V3 engine's specification (`DESIGN_V3.md`, `REQUIREMENTS_V3.md`, `IMPLEMENTATION_PLAN_V3.md`,
  `SOUND_BANK_V3.md`), kept here though the engine moved. `COOLSYNTH_808.md`: the planned standalone 808 app (D264). `COOLSYNTH_303.md`: the planned 303 app, the TB-303 as its circuit (D275). `docs/design/screen.md`: the web editor, its link and its pages. `INTERFACE_ARCHITECTURE.md`: what lies under the screen (the live tap, the models, the flows). `docs/interface-v3.md`, `INTERFACE_PLAN.md` and `interface-packages/`: the deleted C++ panel's guide, plan and packages (D375), kept as history. `docs/minilab3-screen.md`: the MiniLab
  3 protocol as tested on the device. `docs/design/prototyping/`: the prototyping kit, the facts generated from the code, and the designer's prototypes (D557).
- `TODO.md`: open work only. `DECISIONS_LOG.md`: every decision, with the options and the reason.
- `docs/releases/<tag>.md`: the release notes of each version.
- `installer/`: the Inno Setup installer; `installer/macos/`: the Mac's; `installer/linux/`: Linux's. `scripts/ci/` and `.github/workflows/`:
  validation and release builds.
- `tools/`: the preset normalizer, the renderer, the library packer, the audition and engine-map scripts.

## Saved sounds and the host's list

- Nobody uses the software yet (D635, the owner, 2026-12-21). Until the owner says otherwise:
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
  - It describes the synth as a whole. A feature of the latest release gets no more words than an old one; how-tos go to `docs/interface-v3.md`.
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
  - On GitHub: the whole bank's full runs, "Sound runs" (`.github/workflows/sound-runs.yml`), once, on the final
    tree, before a sound release's tag.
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
  - A release that changes sound needs a green "Sound runs" on the commit to be tagged: started by hand once the
    tree is final, one run after the last change, `gh workflow run sound-runs.yml --ref main -f ref=main`. About an
    hour; its summary says the whole bank and every group ran.
  - A UI release needs none (D473). A release that changes the recorded instruments' download changes sound and
    needs the run (D625: 0.25.1 went out without one, and three instruments were off their level until 0.26.0).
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
