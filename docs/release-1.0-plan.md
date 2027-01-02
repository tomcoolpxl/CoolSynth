# CoolSynth 1.0: the plan to the release candidate, and what TODO holds for it

Written 2026-12-29 on main at 004bcc06 (0.41.0 released, 0.42.0 in progress).
A proposal for the owner: nothing here is decided, and TODO.md is not changed.
Not legal advice: the licence part says what the texts say and what the repository records, and where a lawyer or the rights holder has to answer.

## Decided by the owner on 2026-12-29 (D695)

- JUCE: the Starter licence stays, and JUCE's source leaves the release's source archive, which names the JUCE version to fetch.
- The title picture's font: the designer holds the licence for this use. Nothing to do.
- Loop points on the player's own files: the README and the notes are reworded for 1.0; the feature is for a sound release after it.
- The guide: a short one for the new screen, about a day; the old screen's guide is deleted.
- Compatibility: the promise starts at 1.0.0. Files from 0.9.0 to 0.4x keep loading as today, without a promise.
- The classic synths' names in the sounds stay, with a trademark line in the README, the About box and the notices.
- The feature freeze comes after one polish release, 0.43.0, which takes the small polish items of the TODO check and what the owner still names.

Where the text below says a point is undecided, the lines above hold.

## The answer first

Yes: as a synth, there is enough for 1.0.
- Two layers, seven kinds of source, three filter types and five shapers, 16 effect types, a 24-slot matrix, one arp with step lanes and Euclid, chords, 219 sounds, VST3, CLAP, AU and a standalone app on three systems.
- That is more than many synths shipped as 1.0. Nothing in TODO is a missing feature a first user would expect from what the README promises.

What stands between today and 1.0 is not features but promises.
- 1.0 is the first version that promises to keep things: saved sounds, projects, the DAW's lanes.
- The standing rule "no compatibility care yet" (D635) ends there, and the code and tests must be ready for that.

The must items: 14, about 8 to 10 working days of work, plus 1 to 2 days of the owner's hands on the Mac, Linux and in DAWs.
- Legal, 4 items: done on 2026-12-29 (the notices with WebView2's loader and Apple's Audio Unit SDK, JUCE out of the source archive, no title font file anywhere, the trademark line in the README, About and the notices).
- Compatibility, 2 items, about 2 to 3 days: golden 1.0 files every later version must load, and the written rule for adding settings and choices.
- Pipeline, 2 items, about 2 to 3 days: validators on all three systems; the version plumbing for rc tags is done (2026-12-29).
- First user, 4 items, about 3 days: the Matrix route names unreadable in Ice (the default look), a current guide in place of the deleted screen's, the README's promise on loop points for your own files, a WebView2 note in the Scoop manifest.
- Hands, 2 items, the owner's: the Mac and Linux screens and the DAWs by hand since the old screen went; a real file drag and the installers' two runs.

What the owner would ship without (all in "After 1.0" below):
- MPE, microtuning, a free-point MSEG beyond the LFO's drawn shape, parallel filter routing.
- Compare (saved against edited), CLAP preset discovery, tags and favourites in the browser.
- A tape echo with wow and flutter, an overdrive type, a Pitch effect's Tune mode.
- Loop flags on your own files, unless the owner picks to build them.
- Signing and notarising: never planned; the installers stay unsigned and the notes say how to open them.
- winget, the AUR package under the owner's account, a website.
- Every 303 and 808 item: those apps are their own.

## Part one: the plan to 1.0.0-rc.1

### Numbering

What semver says.
- A pre-release is the version with a hyphen and dot-separated identifiers after it, and it sorts below the plain version: 1.0.0-rc.1 < 1.0.0-rc.2 < 1.0.0 (semver.org, rules 9 and 11, https://semver.org/).
- 1.0.0 is where the public interface is fixed (rule 5); for CoolSynth that interface is the DAW's list of settings and the saved files.
- So the tags are v1.0.0-rc.1, v1.0.0-rc.2 as needed, then v1.0.0.

What exists today.
- `CMakeLists.txt` line 7: `project(CoolSynth VERSION 0.41.0 ...)`. CMake's VERSION takes digits only, so an rc's CMake version is 1.0.0.
- `scripts/GenerateBuildInfo.cmake` writes `COOLSYNTH_VERSION_STRING` from `PROJECT_VERSION`, and the About box (a click on the logo) and Preferences show it. An rc build would call itself "1.0.0".
- `.github/workflows/release.yml` already takes `v*.*.*-*` tags, marks a tag with a hyphen as a GitHub pre-release (`prerelease: ${{ contains(github.ref_name, '-') }}`), names files and the notes after the whole tag (`docs/releases/v1.0.0-rc.1.md`).
- Installers: the Windows setup's name is the tag (`CoolSynth-Setup-v1.0.0-rc.1.exe`), its Inno Setup `AppVersion` the CMake digits (1.0.0); the Mac's `package.py` reads the digits too; Linux's `package.sh` hands nfpm the tag without its v, and the PKGBUILD turns `-` into `_`.
- The one-line installers for the Mac and Linux follow `releases/latest`, and GitHub's latest release is the newest that is neither a draft nor a pre-release (https://docs.github.com/en/rest/releases/releases). So an rc never reaches people who paste the one-liner: good, testers take the files from the rc's page.

The Scoop bucket.
- `bucket/coolsynth.json` (tomcoolpxl/scoop-bucket) has `"checkver": "github"` and autoupdate URLs built from `v$version`.
- Scoop's checkver for "github" reads `https://github.com/<owner>/<repo>/releases/latest` (the API's `releases/latest` with a token) and takes the version with the regex `/releases/tag/(?:v|V)?([\d.-]+)` (Scoop's `bin/checkver.ps1`, https://github.com/ScoopInstaller/Scoop/blob/master/bin/checkver.ps1).
- Since latest skips pre-releases, Excavator never sees an rc: it stays on 0.4x until v1.0.0 is out, then offers 1.0.0.
- The one risk: if an rc were ever marked latest by hand, the regex would read "1.0.0-" (it stops at the r) and build URLs that do not exist. Rule: never mark an rc as latest.

Done on 2026-12-29.
- The release jobs hand the tag to CMake (`COOLSYNTH_RELEASE_TAG`): it must be v plus the project's digits, and its "-rc.1" goes into the version label (title bar, About, Preferences, the MCP server); hosts and installers keep the digits.
- The release is marked `make_latest: false` for a tag with a hyphen, besides `prerelease`.
- The Windows setup: `AppVersion`, `AppVerName` and the product text version take "1.0.0-rc.1", `VersionInfoVersion` the digits; the Mac's installer title the same, its packages the digits.
- nfpm (2.49.0, its `deb/deb.go` and `rpm/rpm.go`) writes 1.0.0-rc.1 as `1.0.0~rc.1`, which dpkg and rpm sort below 1.0.0; the PKGBUILD now writes `1.0.0rc1`.
- The fallback body no longer names the MiniLab 3 or a size.
- An rc's notes must not lead with Scoop or the one-liners: those install the last full release.

Changed on 2026-12-30 on the owner's word (D701): a candidate is the latest release.
- The lines above that keep a candidate out of latest, Scoop and the one-liners no longer hold.
- `release.yml` publishes a candidate as a normal, latest release, so the one-line installers give it.
- The bucket's version check takes `$.tag_name` with the regex `v([\w.-]+)`, so Scoop offers 1.0.0-rc.1.
- A candidate's notes lead with Scoop and the one-liners, as any release.

### Scope and feature freeze

- The scope is Part two's must list, and nothing from "could" unless the owner names it before the freeze.
- The freeze starts the day rc.1 is tagged: from then only fixes to faults, the docs and the notices.
- 0.42.0 (screen fixes, four themes, speed) is released first as a normal release; rc.1 follows on the tree with the must items done.

### The compatibility promise from 1.0 on

What exists today.
- GEMINI.md's "Saved sounds and the host's list": nobody uses the software yet (D635); the DAW's list may change freely; saved sounds keep loading; no conversion for a removed feature; a newer version's sound need not load in an older one.
- The state format is 34 and the patch format 33 (`processorStateFormatVersion` in `src/plugin/SynthAudioProcessor.cpp`, `patchFormatVersion` in `src/presets/PatchState.h`); states from 21 (0.9.0) and patches from 20 load, older and newer are refused and kept untouched (K1).
- Each format step is written beside the constant with its conversion: the EG's Target (`EgIntConversion.h`), the four-band EQ (`EqConversion.h`), the layer fader into Layer Volume, the arp's Layers, removed sources onto stand-ins (`RetiredSources.h`).
- The factory sounds' program order is frozen since 0.9.0 (`src/presets/ProgramOrder090.inc`, K17), retired sounds keep their places as stand-ins.
- The instrument catalogue's lines are never reordered or removed (`external/coolsynth-engine/resources/instruments/catalogue.txt`, its header says so); a Sample setting is still a fraction of that list for the host (REVISIT, "Editing").
- An AU parameter's number is its ID's hash, held per ID by `tests/QualityFollowerTests.cpp`.

What tests exist.
- `tests/data/loading-0.9.0/` (four 0.9.0 states and a patch) and `tests/data/host-parameters-0.9.5.txt` (the host list of 0.9.5), read by `LoadingReviewTests`, `HostNamesTests`, `Release0250Tests` and others.
- `PatchStateTests`, `ParameterRoundTripTests` (every parameter's typed value reads back), `RetiredSourcesTests`, `DeterminismTests` (every preset bit for bit).

What is frozen at 1.0, to write into GEMINI.md and the README's contract.
- Parameter IDs, their order in the host's list, their ranges and their skew; a choice list's existing entries and their order.
- The state and patch formats: 1.0's numbers load in every later 1.x.
- The factory sounds' program numbers and names.
- The instrument families' and styles' names and numbers, and the sample pack names on the dataset.
- `controller.json` and `plugin.options` (the settings file): read by every later 1.x.

What is missing, about 2 to 3 days.
- The owner's choice: from which version a 1.0 must still load older saves (today 0.9.0); keeping 0.9.0 costs nothing now.

### Validators in the pipeline on all three systems

What runs today.
- auval on the Mac: in the release's Mac job (`scripts/ci/BuildAndTestMac.sh --auval`, a failure stops the release, D624), in `macos.yml` and in `installers.yml` by hand.
- pluginval: run once by hand on Windows, v1.0.4 at strictness 5 on the VST3, every test passing (D228, 2026-11-20); the binary lies in `tools/validators/` and is not committed. Not run since the web screen.
- clap-validator: run once by hand on Windows, v0.4.1, faults found and fixed (D228); 30 of 44 passed, 11 not applying.
- Steinberg's VST3 validator: never run. JUCE's copy of the SDK (3.8.0, `juce_audio_processors_headless/format_types/VST3_SDK`) holds no validator.
- `tests/HostedPluginTests.cpp` hosts the built VST3 and `tests/HostedClapTests.cpp` the CLAP in the test program; they run on Windows locally and in the Sound runs, on the Mac and Linux only when `macos.yml` or `linux.yml` is run by hand with tests ticked.

What the tools offer now.
- pluginval's latest release is v1.0.4, with LV2 support (https://github.com/Tracktion/pluginval/releases); strictness runs 1 to 10, and level 5 is "generally recognised as the lowest level for host compatibility" (https://github.com/Tracktion/pluginval). Since v1.0.0 it can run Steinberg's validator as one of its tests at level 5 and up. The 2.0.0 betas (since 2026-10-13) build that validator in.
- Steinberg's validator is a command-line host built from the SDK's source (https://steinbergmedia.github.io/vst3_dev_portal/pages/What+is+the+VST+3+SDK/Validator.html).
- clap-validator's latest is 0.4.1 (https://github.com/free-audio/clap-validator/releases).

Built (2026-12-30): `.github/workflows/validators.yml`, by hand with a `ref`, a job per system, the tools pinned in `scripts/ci/Validators.py` (pluginval v1.0.4, clap-validator 0.4.1, Steinberg's validator from VST3 SDK v3.8.0_build_66), all with `COOLSYNTH_TEST_HOST=1` and an empty `COOLSYNTH_LIBRARY`. A failure is an rc blocker.
- First two runs on 0.43.0's main: Steinberg's validator passes everywhere (537 tests); pluginval passes at 10 on Windows and on the Mac (VST3 and AU); auval passes.
- Linux's two pluginval crashes are fixed: a dead WebKitGTK helper no longer ends the host with SIGPIPE (SIGPIPE held on the message thread while a web view lives), and the plugin stays loaded until the program ends (RTLD_NODELETE), so no detached thread is left in an unmapped library. 20 runs at strictness 10 passed without a crash (`validators-debug.yml`, mode trace).
- clap-validator: Arp Rotate's "−8" reads back since clap-juce-extensions b37119e; a Division's place between two names and a spare's "Reserved" name read back since 9ee3f024. The start sound against the declared defaults and a slot setting's default following its type are accepted (`ACCEPTED` in `scripts/ci/Validators.py`, the second also in `docs/design/REVISIT.md`).

### The sound test runs

- None before the rc or 1.0.0 (the owner, 2026-12-29: no whole-bank sound checks; GEMINI.md). "Sound runs" (`.github/workflows/sound-runs.yml`) stays in the repository and runs only on the owner's word.
- A fix after rc.1 that touches sound gets the cheap checks of what it touched.

### Licences

Not legal advice: this lists what the texts and the repository say; the blockers need the owner's answer, and in doubt the rights holder's.

CoolSynth's own code.
- `LICENSE`: MIT, copyright 2026 the owner; the engine's `external/coolsynth-engine/LICENSE` the same.

JUCE 9 (9.0.5, `external/JUCE`).
- Recorded: the Starter licence of the JUCE 9 EULA (D209, the owner's pick; README and `THIRD_PARTY_NOTICES.txt`).
- The EULA's tiers: Starter free up to $20,000 of revenue or funding over a rolling 12 months, Indie to $300,000, Pro unlimited, and the AGPLv3 as a separate option to which the EULA does not apply; the page names no splash screen (https://juce.com/legal/juce-9-licence/).
- CoolSynth is free and earns nothing, so Starter's cap is met.
- The EULA says the licensee may not "Distribute the Framework, or any subset of the Framework, on its own" (s. 1.17). Done (the owner's pick): `installer/linux/source-archive.sh` leaves external/JUCE and the engine's copy out and writes `JUCE-VERSION.txt` (version, commit, the clone line, the licence); CMake stops with that line while JUCE is missing. The README and CONTRIBUTING.md say a builder needs JUCE's terms of their own.
- Still in the archive: JUCE's 581-line web page script, copied three times into `src/screen` (`shared/juce/index.js`, `page/`, `page-kit/`), the same file as JUCE's `webview-interop/dist/index.js`, under JUCE's EULA or the AGPLv3; it is part of CoolSynth's page, not JUCE on its own.

The VST3 SDK.
- JUCE 9.0.5 carries VST3 SDK 3.8.0 (`kVstVersionString`), under MIT since 3.8 (Steinberg's press release of 2025-10-29; https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License). The notice is in `THIRD_PARTY_NOTICES.txt`. The VST name and logo are optional and then follow Steinberg's trademark rules; CoolSynth shows no VST logo.

CLAP.
- clap-juce-extensions (MIT, Paul Walker), CLAP and clap-helpers (MIT, Alexandre Bique), all three in the notices.

WebView2.
- The runtime is not redistributed: the installer only checks for it and links to Microsoft's page (`installer/CoolSynth.iss`, D684), so the runtime EULA's distribution terms do not reach CoolSynth.
- The loader is linked statically (`NEEDS_WEBVIEW2`, `CMakeLists.txt` line 62). The SDK's `LICENSE.txt` (NuGet package Microsoft.Web.WebView2 1.0.3485.44, in `build/nuget/packages/`) is BSD-style: binary redistributions must reproduce its copyright and conditions in their documentation.
- Done: the notice is in `THIRD_PARTY_NOTICES.txt` (2026-12-29).

What JUCE compiles in.
- The notices list zlib, libpng, libjpeg, libwebp, HarfBuzz, SheenBidi, LunaSVG, PlutoVG, FLAC, libogg, libvorbis, Opus, opusfile, libopusenc, each with its text. Checked against JUCE 9.0.5's `modules/**/LICENSE*` (2026-12-29): Apple's Audio Unit SDK (Apache 2.0, in the Mac's AU) was missing and is added; the rest (ASIO, Oboe, AAX, LV2, choc) is not compiled into CoolSynth.

Fonts.
- Inter, JetBrains Mono and Archivo under the SIL Open Font License 1.1, their licence texts beside the files in `src/screen/shared/kit/fonts/` and the kit; listed in the notices. IBM Plex Mono is only in the designer's kit under `docs/`, with its OFL text.
- The title in the top bar is the designer's picture made with a TypeType font (D606); the designer holds the licence (the owner, 2026-12-29). No file of that font is in the repository, its history or the source archive (checked 2026-12-29).

Samples, wavetables and sounds.
- The recorded instruments: VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0 (D99 area, checked against each repository's licence file; README; the catalogue's header). 48 styles from VCSL and 28 from VSCO 2 CE in the catalogue; no other source.
- The four factory wavetables are made in code, nothing to license (D471 area).
- No sample, recording or font is shipped whose origin is unrecorded, as far as the grep for licence, CC0, credit and trademark shows.
- The sounds name other makers' products (Juno, Alpha Juno, 808, DX7, TX81Z, Yamaha, Steinway, Prophet-5, Minimoog, Moog, Odyssey, 2600, ARP, OB-X, OB-Xa, OB-8, SEM, SID, Game Boy, SCC, Clav). Done: one sentence in the README, About and the notices, covering them without naming each.

The notices file.
- `THIRD_PARTY_NOTICES.txt` ships with every installer and package: the Windows setup, the Mac's four bundles (since 2026-12-29 in each), Linux's archive, packages and PKGBUILD, and since 2026-12-29 beside the plugin in each Windows zip.
- It still reads correctly on Open303 (gone since 0.21.0; the notice no longer names it).
- fishhook (BSD) is compiled only into the Mac's test programs, not shipped.

### Robustness outside the normal path

What tests exist.
- Block sizes: blocks of 1, 37 and 129 samples and blocks longer than prepared (`AudioScenarioTests`); uneven blocks in the click run; effects past the prepared size (`StabilityAndDisconnectTests`).
- Sample rates: latency checked at 44.1, 48, 88.2 and 96 kHz on fresh instances (`LatencyTests`); the voice cap's cost at 48, 96 and 192 kHz (`V3VoiceCapTests`).
- Offline render: every preset rendered bit for bit fresh, after a reset, live and bounced (`DeterminismTests`); a bounce waits up to a minute for an instrument (0.9.4).
- State reload: the hosted VST3's state given to a second instance sounds the same bit for bit (`HostedPluginTests`); 0.9.0 states load (`LoadingReviewTests`).
- Missing WebView2: the start notice's words per system (`LinkBridgeTests`, "a missing web view").
- Missing sample packs: an instrument not installed is listed as missing and greyed (`V3InstrumentTests`, `KeepingFixesTests`).
- Denormals: `ScopedNoDenormals` in `processBlock` and in each helper thread (`AudioWorkers.cpp`); no test.
- CPU per sound: the voice cap by measured cost, the live emergency, the factory sounds under three budgets (`V3VoiceCapTests`); the audio-thread watch for the heap, locks, sleeps and files (`AudioScenarioTests`).

What is missing, about a day, no decision needed.
- A sample-rate change on a running instance (48 to 96 kHz and back, playing): not found in the tests (2 hours).
- Many instances at once: no test makes more than two; 16 instances in one process, played and closed in random order, would catch the shared teller thread and per-process records (TODO's leak lines; half a day).
- A denormal check: a long reverb tail into silence, CPU per block not rising (2 hours).
- The heaviest sound there can be, profiled (TODO 23): after 1.0, as long as the voice cap holds.

### First run and docs

What exists today.
- `docs/install.md` (where it all goes, Scoop, updating and removing); the README's Install section per system; each release note's Install section.
- The About box: a click on the logo shows the version (0.34.0), and Preferences repeats it.
- The opening: a new install starts on Quill Tines with a line until the first note (0.9.5).
- A short guide, `docs/guide.md`, with five pictures shot headless (`tools/guide_pictures.py`); the README's Documentation section links it. The deleted panel's guide `docs/interface-v3.md` is gone.
- Unsigned installers: the README and every release note say how to open them on Windows and the Mac. That stays so; signing and notarising are not proposed.

The README against the owner's rules in GEMINI.md (read on 2026-12-29).
- Headings: Install, Getting started, Features, Interface, Documentation, License: as the rules ask.
- First line: "A bi-timbral, multi-engine synthesizer", names the engines: yes.
- Features as bullets with sub-bullets: yes. No per-version facts: yes. The MiniLab 3 only as one name in the presets list: yes.
- Pictures 2560 wide, Ice first: shot from the page on 2026-12-27; the four new themes of 0.42.0 are named in words only, fine.
- The Interface text's loop points now name the five built-in samples, and say that a recorded instrument or your own file plays its stored loop. One point to fix before rc.1: the line "A sound file dragged from Explorer or Finder onto a Sample or Grain card loads there" has had no real drag yet.
- A License section line for the JUCE route and the trademarks, once decided.

Left to do.
- F1 and a help link stay parked (TODO "Postponed, kept").

### Platforms

Hands-on checks so far, read from the repository.
- Windows: the app and Ableton Live by hand on the web screen (0.41.0's notes); FL Studio, Bitwig and Zrythm on the old screen (D228, D249, `docs/test-pass.md`, November 2026).
- The Mac: auval passes on GitHub's Mac; Ableton's VST3 loads and plays (TODO J2); Logic, GarageBand and MainStage never tried; the web screen never tried by hand since the old one went.
- Linux: the app through PipeWire with the MiniLab (0.13.1); the plugins in Bitwig or Reaper never; the web screen never tried by hand since the old one went.
- `docs/try-checklist.md` and `docs/test-pass.md` describe the deleted panel: neither fits as the manual pass.

The manual pass per platform, the owner's, as a short checklist to write into a new `docs/rc-checklist.md` (2 hours to write).
- Every system: install from the rc's installer over the last release and fresh; first start; play; load sounds; save a sound and reload it; a project in one DAW saved, closed and reopened; Preferences; window sizes; the six themes; large views; a file added with Add files; uninstall.
- Windows: the setup with and without the instruments; Scoop's manifest by hand (`scoop install` from a local copy pointing at the rc's files); a real drag from Explorer; Live, FL Studio, Reaper or Bitwig with VST3 and CLAP.
- The Mac: the .pkg and the one-liner (pointed at the rc by hand); Open Anyway; Logic and GarageBand listing the AU, its programs and lanes; a VST3 host; a real drag from Finder.
- Linux: the .deb or .rpm and `install.sh`; WebKitGTK present and missing; Bitwig or Reaper with the VST3 and CLAP; `coolsynth-instruments`.

### The rc cycle

- Freeze: the day the must items are done and 0.42.0 is out. From then only fixes.
- rc.1: tag v1.0.0-rc.1 after the validators pass on its commit; published as the latest release, which Scoop and the one-liners give (D701; first planned as a pre-release).
- rc.2: the owner's feedback on rc.1 (TODO.md), fixes only, out the same way.
- rc.3 (2026-12-30): the owner's pick after rc.2 (D703): cards 98 high, the pinned row always shown.
- rc.4 (2026-12-30): the owner's list after rc.3 (D706): the foot's dim words in Studio, the large-view mark on the EQ and the Arp window, two tests set right, the pictures retaken.
- rc.5 (2026-12-31): a tester's feedback on rc.1 and the owner's picks from it (D711 to D716, D718): equal plucks on the String, the String at Quality High, a latched arp going on with Arp and Hold locked, every load a sound change, Preview in the sound browser, Learn by clicked keys, the drags at a zoom.
- rc.6 (2026-12-31): the four items the owner named from candidate 5's open list (D719 to D721): a layer swap and the undo of a load as sound changes, the browser's phrase kept out of the latch, Lock Arp and Hold, and the Step Seq card with click to route and + Add route in the Matrix.
- rc.7 (2026-12-31): no menu offers MPE Pressure or Slide, as the engine reads no MPE (D722, D723).
- rc.8 (2027-01-01): the Play view and the top bar in the Mac's older web views at a small window (D724, D725).
- rc.9 (2027-01-02): a tester's four points, named by the owner after the freeze: the pitch knobs take a modulator, Retrigger by keys, Output channels and a MIDI channel in the app (D729 to D732).
- The period: two weeks of use after rc.1, the owner's manual pass inside it; an rc.2 only if a blocker was fixed, then one more week.
- What counts as a blocker: a crash or hang; lost or changed saved work; a state, sound or project that does not load; a validator failure; a licence matter; an installer that fails; a README or release-note promise that is not true; a fault a first user meets in the first minutes.
- Everything else goes to TODO for 1.0.1 or later.
- v1.0.0: the same commit as the last rc plus its notes file (`docs/releases/v1.0.0.md`, docs only); the tag's suffix-free name makes the label "1.0.0"; the Scoop bucket then offers 1.0.0.
- No push to main between a tag and its publish (GEMINI.md).

### Order of work and a rough total

- The owner's answers first, because they decide work: the JUCE route, the title font's licence, the trademark line's wording, the loop-flags pick (build or reword), the guide's extent, the oldest version 1.x must load. Half an hour of the owner's time.
- Then, one build each: the Ice route colour; the compatibility rule, golden files and tests; the robustness tests; the validators' workflow; the guide; the Scoop note; the rc checklist.
- 0.42.0 released.
- The validators on the final tree.
- rc.1, the owner's manual pass, rc.2 if needed, 1.0.0.
- Rough total: 8 to 10 working days of work, 1 to 2 days of the owner's hands, then two to three weeks of the rc period.

## Part two: the TODO check

How it was sorted.
- Must: a fault a first user meets, a broken README promise, a crash or data-loss risk, a legal or compatibility matter.
- Could: small visible polish worth doing before the freeze, hours each.
- After: features, larger work, sound additions, and the 303 and 808 sessions' items.
- Stale: already done or overtaken, checked in the code or the git log; the main evidence is that the C++ panel (`Rack.cpp`, `PanelEditor`, `src/ui/`, `ArpScreen`) is deleted since 0.36.0 (commits 263bc75c and 68bfd43e, D684, D685), so a fault of its drawing is gone with it.
- Items already struck in TODO.md are not counted.

Counts, by the first verdict on each line below: must 17, could 22, after 89, stale 58.
- A line may stand for a whole numbered item when every open sub-item in it is the deleted panel's, so the lines cover the roughly 140 top-level items and their sub-items.
- The 17 must lines are 6 matters once the lines that all point at the owner's manual pass are merged: the Ice route colour, the Scoop WebView2 note, the manual pass, the loop-flags decision, the choice-list compatibility rule, the validators.
- The 14 musts in "The answer first" are those 6, the manual pass counted as two (the screens and DAWs; the real drag and the installers' runs), plus the ones Part one finds outside TODO: the four licence points, the golden files, the version plumbing, the current guide.

### UX review of 2026-12-21

- Critical: Layer Mode, split note, Key and Vel ranges have no control: stale, the Layer lane holds them since 0.34.0 (`src/interface/CardSettings.cpp`, `layerSettings`).
- Euclid loops' steps and a learned chord's notes shown nowhere: stale, the Play view shows the arp's pattern and Euclid loops (README, Interface).
- Sample Start, End and loop as knobs over a small picture: stale, the Sample's large view has the wave with its markers (0.40.0).
- Small screens shrink 10 px text, nothing scrolls: could, check the page at the smallest window size in Preferences, an hour.
- Learned MIDI controls have no list: stale, the controller card lists them with Remove (`src/screen/page-play/controller.js`).
- A pinned knob's host name and Bitwig at load not following renames: after, a host check (REVISIT has it).
- Internal slot labels `Gen 1`, `TYPE G1`: stale, the panel model that drew them is deleted.
- get_sound names slots by codes: after, kept for tools.
- The engine map picture lacks the host's modulation: could, an hour of `build_engine_map.py`.
- Foldable strips with an eye (0.36.0): stale, built (`src/screen/page-play/lanes.js`, the eye at the tag's foot).
- The old checks 0.35.1 broke: stale, deleted on 26 December.
- The pop-up hint lacks a line on what a control does: after, a written line per setting, days.
- The Voice LFO target reads "Amp Pitch": could, rename the Matrix's voice targets' words, 2 hours, but host lane names freeze at 1.0, so decide before the freeze.
- A dragged source card keeps slot-numbered settings by number ("Src 3 > Cut"): after, an engine meaning.
- MIDI learn of Pitch bend and Aftertouch: after, not decided.
- The Sample's big screen: no right-click "Type a value" on a flag; loop flags on library samples only: must for the README's promise, see "Loop flags on your own files" under Engine.
- The arp's full view does not show edited notes: stale, the full view on the deleted panel; the page's Open on the arp's pattern shows each step's note.
- The hint's place tag "A · Ladder" against "A · P1 Ladder"; the SVF's Notch without a hint picture: after.
- A learned control's range dragged, not typed: could, 2 hours.
- The Matrix route's source name in a dark section colour on a light look (1.17:1 in Ice, 1.15:1 in Studio): must, the default look's Matrix unreadable, 2 to 3 hours.
- The browser's dim words at about 2.1:1 in every look: could, 2 hours.
- A retired Kick in source slot 2 loads with no pitch drop: after, a removed feature, no conversion by D635; noted for the compatibility rule.
- The live tap record's timing check at 67 µs once: after, watch on GitHub.
- The kit's Mods card hair line not checked against 68: stale, the app's own value went with the panel; the kit is the designer's.
- A narrower window; Copy and Paste on the card's head and Tremolo where listed: after (Tremolo stale, see below).
- 0.32.0's one-layer chain in columns of two, two master effects not fitting, a card's dimmed ›, switches left off a full view's head, "folded by the lane" words, Space on a folded card's Open: stale, each is the deleted panel's layout (`PanelKeysTests` and the full views are gone).
- Dynamic sizing of the cards: after, a design job.
- A place for Voices; which layer is shown at a glance: stale, the title bar holds Layer A and B and the Layer lane Voices (GEMINI.md, the screen).
- The Init sound within easy reach: stale, Init in the low row (`topcard.js`, `sound.init`).
- Copy and paste of a module, Bitwig's head menu: after, the release after the layout one by the owner's word.
- A Tremolo effect: stale, `TremoloInsert.h` in the engine and Tremolo in the README's effects.
- The view buttons unclear and the window resizing without feedback: stale, the views are Play, Synth and Matrix in the title bar since 0.36.0.
- Layers' direction D643: stale, built.
- MPE, microtuning: after.
- A drawable modulator: after for the free-point MSEG; the LFO's drawn shape and the shared picture editing are built (0.33.0, D661, README).
- The arp against Bitwig's: after, not decided by the owner.
- The arp and chord in the Play view, the enhanced view: stale for the panel's enhanced view; the page's Play view and Open on the pattern replace it.
- For 0.33.0, the navigation into the title bar: stale, built.
- For 0.34.0, all 17 note orders and clickable notes: stale, built (README: 19 patterns, a step's note edited).
- The 0.33.0 builder's parked points: the kit draws only the Arp's normal view: after, the kit's; the factory bank has no keys for step lanes or drawn shapes: after, a bank feature; a menu opened through MCP at the panel's top left and the 175 % quarter pixel: stale, the panel's.
- The designer's "what do pan and pitch do on an envelope": stale, the Layer card took them (0.34.0, D663).
- The 0.34.0 audit of settings under the wrong name: could, the remaining host names must be settled before the freeze, since they freeze at 1.0; half a day to read the list against today's.
- The low row and tightened layout: stale, built (0.34.0).
- The version visible, an About box: stale, built (a click on the logo, README).
- Editing on the picture for the EQ and the step modulator: stale, built (README).
- Pop-up hints with a switch: stale, built (the ? at the hint line's end, README).
- Velocity to Cutoff opening a high-pass: after, a sound question for the owner.
- The panel's big screens "garbage": stale, the panel is gone; the page's large views were designed anew (0.40.0).
- A blended value's short form too wide: could, an hour in `mainKnobs::shortForm` if the page still cuts it; check first.
- GEMINI.md's versions sentence lacks 0.31.0 to 0.33.0: could, 30 minutes; the engine map's 220 against 219: stale, the map says 219.
- The web page's window sizing and the black band under the Play view's keys: could, if the band still shows, half a day; the owner's separate work otherwise.
- The page against the panel, function left to build: the big card and what opens it: stale, the large views (0.40.0); look differences: after, the owner's picks.
- Combining rows, collapsing rows into a shelf: after, the owner is still thinking.
- The Samples tab opened from a card: stale, a click on a card's sample opens the browser on its samples (README); a sample row's right-click menu: could, 2 hours.
- A chain chip's quiet state: could, 2 hours.
- `parts.json` and `looks.json` no longer written: after, tooling.
- The Scoop manifest's WebView2 check: must, a Windows 10 user installing by Scoop gets no word before the first start; a line in the manifest's `notes`, 30 minutes. The line is written (2026-12-29); it waits to be applied in the bucket repository.
- Checked by hand still: Add files' window, Preferences actions, hosts other than Live, the Mac and Linux web views: must, the owner's manual pass (Part one, Platforms).
- The editable pictures checked on the stand-in and in tests only: must, inside the same manual pass.
- A file dropped on a card on Windows and the Mac untried, none on Linux: must for the README's line, inside the manual pass; Linux stays as the notes say.
- The README's pictures of the old panel: stale, shot from the page on 2026-12-27.

### The owner's selection (D596, D597), the open list's head

- A drop on the Wavetable card and a source's "+"; Tune Auto per file of a folder; packs calling middle C "C3": after.
- "Copying…" on the hint line, the hovered card not dimmed, added files not lit, a drop not in Recent: stale for the panel's words; check the page's own once, could, an hour.
- Add files' window and a real drag untried: must, the manual pass (counted above with the drop).
- At a block of 1 an effect value steps per 32-sample piece: stale, TODO 49 and 50 record a fixed 20 ms glide across blocks since.
- Acid's second phrase bursts above 15 kHz: after, sound.
- The app test program runs in Release only in the Sound runs: after, those run only on the owner's word (2026-12-29).
- The test program's leak dump at exit (two lines): after, JUCE's own record (TODO 68 traced it).
- A hardware fader's precedence and "Off" under -60 dB: after, not decided.
- The own-recordings group plays files with Tune Off only: after, a test.
- A test instance with `COOLSYNTH_SETTINGS_FILE` still writing `plugin.options`: could, an hour, it touches the owner's settings during checks.
- A modulated End without a moving dot; End's idle rule on a Keymap folder; End never heard: after.
- `ArpScreen` and the Chord card's small keyboard parked: stale, deleted with the panel (no `ArpScreen` in the tree).
- The full levelling and click runs before the tag: stale as an item, it is the standing rule.
- A 0.28.0 project in a real DAW: stale, overtaken by 1.0's own DAW pass.
- The README's `screenshot-lid.png` shows the old Play: stale, shot again on 2026-12-27.
- The Mac's app test program failing in three places (0.27.0): could, run `macos.yml` with tests once before rc.1 and read what fails now, an hour of reading.
- The AU on the owner's Mac in Logic, GarageBand and MainStage: must, the manual pass (counted with the Mac's web screen).
- Quality High and the follower never heard: after, ears.
- Blocks of 17 and 256 differing under -120 dB: after, the owner's call (D626).
- FM and the sync lead folding alike at High: after.
- The Env follower's "This" and "Other" under its knob: stale, the panel's words.
- The older prototype's 11 part names; rows of at most 13 knobs; the chain's 14 px gap: stale, the panel's.
- The two installer runs (over a 0.3.0 library, fresh): must, the first-run path, the owner's hands (counted with the manual pass).
- The keys against the designer's page, the view switch's whole pixels, the window at 150 % on a 1.75 screen, nobody played the new keys: stale, the panel's keys and window.
- Missing against the reference synths (MPE, microtuning, MSEG, parallel filters, resynthesis, warp modes, sidechain, 16 voices shared, tags and favourites): after.
- Acid's first 20 ms off centre and the 303's coupling high-pass: after, sound.
- The MiniLab's Tap button: after, a hands check.
- Filter Type automation by name: must, a compatibility matter, settled by the 1.0 rule that choice lists only grow at their end (Part one).
- A layer's load ending the other layer's notes when macros move: after.
- The Diode's cost per Mode in `VoiceCost.h`: after.
- The levelling tool's void asks: after.
- The test program's child hanging at exit once: after, tests.
- The recorded instruments' installer runs over a 0.3.0 library and fresh: must, the same installer runs as above.
- 13 Museum sounds without a side-by-side; Tuba's loop join; a resonant SVF swept open in 2 to 5 ms; the synced S&H: after, sound.
- The block between two sources, "combine", a design question: after.
- Odyssey Chameleon Bass's bursts: after.
- The designer's title picture in the README with a dark band: after; its font licence is a must under Licences.
- A website: after.
- A sound list that stays open in Play; the kit's light fader thumb: after.
- Postponed, kept: F1 help and a manual link, beat sync in the app, the MiniLab's knob twice, a help entry in every menu, the hands-only tries, the timing items, profiling, the instrument that bounces silent, Link and clock out, the Pitch effect's Tune mode: after (the manual link is replaced by the must "a current guide" in Part one).
- Ideas worth a look (eight): after.

### Controllers

- C4, the FL script linking by itself on a fresh FL; Ableton's MiniLab on 0x220B; macro names in a reopened Live project: after, hands on a clean machine.
- C5, the CLAP's Arp page names in Bitwig: after, a look.
- C6, which hosts call `IMidiMapping`: after.
- C7, the guided setup redesigned with the real interface: stale, the guided setup's steps are served on the page's controller card (0.9.2 onward, `controller.js`); a redesign is after.

### JUCE, platforms and the next release

- J1, J1b: stale, done.
- J2, the Mac's left list (rooms against Windows renders, pluginval and clap-validator, Logic and the hosts, sse2neon and the workgroup, the voice cap's costs, the MiniLab, the wheel step, a clean account): the validators and the hosts are must (Part one); the rest after.
- J4, Linux's left list (the plugins in Bitwig or Reaper, renders, the instruments' tests, `CpuLayout::detect`, the wheel step, the debug assertions): the plugins in a host must (the manual pass); the rest after.
- J5, the Mac's and Linux's test builds by hand only: could, run both once on the rc's commit, an hour of the owner's clicks.
- J6 winget: after, postponed by the owner.
- J7 Homebrew: stale as work, settled (not used).

### Sounds and effects

- 5, the Pitch effect's Tune mode and formant: after.
- 6, the Museum's Alpha Juno "What the" and Juno-106 patches: after.
- 7, wine glasses for the Grain: after.
- 21, the ARP and Oberheim sounds fitted against recordings: after.
- 22, six deep presets: after (the owner listed them as "Out").
- A tape echo with wow and flutter, an overdrive: after.

### Engine

- Loop flags on your own files: must as a decision, not as work: either build it (1 to 2 days, a sound release by the owner's word) or reword the README's Interface line and keep it in the notes' "Not yet" (15 minutes); the lead's recommendation is the rewording for 1.0.
- The levelling tool hanging once at exit: after.
- For the 303 and 808 sessions (the engine repository, the handover, Open303's stray notice line in the 303's notices): after, theirs.
- 19, determinism and the budget, the hands on the cap and multi-core by layer: after.
- 38, Windows CI on push and the unwritten D368: could, a Windows build on push is cheap insurance during the rc, 2 hours; D368: after.
- 39, the engine test program's crash at exit after the beat sync's network test: after, tests only.
- 40, the 303's knobs: after, the 303's.
- 23, profiling the heaviest sound: after.
- 11, streaming from disk: after.
- 12, the recorder: after.
- 14, a 6-point BLEP: after.
- The D588 and f1b9ced notes for the 303 and 808: after, theirs.

### Interface and code

- The stand-in moving Layer Volume along a straight line: after, the stand-in's.
- Compare: after.
- CLAP preset discovery: after.
- 24, your own sounds' full browser: stale for most (the browser, ratings, audio preview and My Sounds exist); Compare and CLAP discovery after (above).
- 28, the MCP server, "perhaps the plugins": after.
- 25, tempo: stale, built (0.9.5, 0.23.0); the Tap button's hands check after.
- 30, 32, 33, 35, 36: after, the 303 and 808 apps' items.
- 34, the computer keyboard: stale, built (0.9.5).
- 37, the beat sync in CoolSynth's own app: after.
- 41, a colleague's feedback: the Circuit's program change in FL: after, hands; the kinds review: after; by hand in the app (Latch twice, the strips with the mouse, the search box with FL's typing keyboard): could, part of the manual pass; a saved sound of layer B alone empties A and "Empty layer" cannot be undone: could, check both on today's page first, an hour, a data-loss feel if true.
- 43, the factory bank's faults: a bounce silent for an instrument that never fits the memory plan: could, rare, REVISIT holds it; the renderer's words: stale, fixed in 0.9.4; mono loss and loud one-shot ends in the library: after, a pack release.
- 44, Revert: stale, built.
- 45, the live tap's cost, the frame timing, C4458, the renderer not exiting, `Matrix::sourceColour`, dialog shadows, the unfolded card's edge, stale MSBuild objects: stale for the panel's points; the renderer not exiting and the build's stale objects after (tools).
- 46, the 808's DC blocker, Folded Reese's click, stale renderer objects: after.
- 47, the click backlog (Basic Sine, LatelyBass, the 21 flagged sounds, the Atelier's groups, Sympathetic Ghost's empty bar name, the leak dump): after, the owner postponed it (D554); the bar name stale, the panel's.
- 48, the click-fix leftovers (LatelyBass, Folded Reese, note-start DC, a group idling at exit, loud one-shot ends, the stand-in instrument, Melting Carillon, the levelling asks): after.
- 49, the second run's leftovers (FM4's DC, EQ High at 64, the Pitch insert, BD Level's cost, Stop's fade across blocks, the Hosted VST3 leak lines, Laser Lead at 17, the low band of 54 sounds, D439's short forms): after; the short forms stale, the panel's.
- 50, the leftovers of TODO 49 (Pump Release, three bounded settings, the Folder's trade, the levelling tool's memory, detect.py's dropout rule): after.
- 51, Show in folder never clicked by tests; the Sample card's Style list; the 303 and 808 rebuilds; the levelling check: after, or stale for the panel's Style list.
- 52, the drag's frame over budget, an unmeasured drag, the library spreading 20 dB: stale for the panel's drag; the library's spread after.
- 55, the old navigation's calls kept for the MiniLab and MCP; a list setting needing 6 counts a step; no picture of the MiniLab's screen: after.
- 57, the old panel's parts still in the code (`turnKnob`, the section pages, `turnMain`): after, a quiet clean-up; the leak dump after.
- 58, the inits' runs; the levelling over 14 threads; the library's channels and loud one-shot ends; Old Upright's 005.flac packed twice; the library release's asides (a version stamp per family so updates skip current families; the 76 middle-C figures; `Instruments.iss` before the upload; the stale 1.4 GB line): after, a library release; the version stamp per family is could only if the owner wants faster updates for 1.0 users, days; the 1.4 GB line could, minutes (also in `release.yml`'s fallback body).
- 60, a 0.9.0 sound must never leave the bank: stale as work, a rule now part of the 1.0 freeze (program order).
- 61, the four reviews' open points: K15 (a missing sample file looks loaded): could, check it on the page, an hour; K16 (host parameter names repeat): must-adjacent, folded into the host-name audit before the freeze (counted under the 0.34.0 audit line); U10 (no manual link, no F1): replaced by the must guide; U12, U13, U15 (lamps, things that look like controls, notices over the hint line): stale, the panel's.
- 62, the 0.9.x builders' leftovers (a stale object after an edit during a build; the room line's short form; the Matrix list's group number in Silver): stale, the panel and Silver are gone; the build note after.
- 63, the click work set apart; the determinism group stopped once: stale as items; no whole-bank runs before the rc (the owner, 2026-12-29).
- 65, the screens' leftovers (the glass's aliasing on low notes, dragging in a drawing, parts with no drawing, the compressor's live reduction): after; dragging in a drawing stale, built on the page.
- 66, everything left in it (the redesign's releases, Draft1's look and rules, the pins' unchecked points, the compressor's dot, distortion circuits last, the reference manuals, and about 60 builder notes of 0.10.0 to 0.21.0): stale for every note about the panel's drawing, sizes, rings, tabs, strips, Silver and the kit's panel.html; after for the rest; three to look at again on the page are listed here:
  - A host's "reset to default" on a pinned lane unchecked in real DAWs: could, inside the manual pass.
  - BankFile has no pin key, so no factory sound ships with pins: after.
  - A project saved within 10 ms of a host's automation keeping the value from before the move: could, rare, postponed by the owner (D554).
  - A CLAP instance starting no teller thread, working by accident: could, a comment and a test, 2 hours, worth it before the freeze.
  - A filter slot's Type lane with 9 choices, lanes landing one type over: must, the same compatibility rule as Filter Type above (counted once).
  - The type numbers 11 to 15 named Off on a source Type lane: could, names such as "Kick (removed)" before the host list freezes, an hour.
  - Succession 808's two pairs of the same Matrix row: after, sound.
- 67, the designer's simplified layout: stale, built over 0.14.0 to 0.18.0 and then replaced by the page; the untried setup on the designer's computer after.
- 68, the owner's notes of 2026-12-17 and the builders' notes of 0.13.0 to 0.21.0: stale, every open note is about the deleted panel or the kit's panel.html; the Audio and MIDI window being JUCE's own: could, check how it reads in the page's look, an hour.

### Standing notes

- The incremental-link note and the specification's place: not items, left as they are.

### "Not yet on the new screen" in 0.41.0's notes

- Dropping a file onto a card on Linux: after, said in the notes.
- Dropping on Windows and the Mac untried with a real drag: must, the manual pass.
- Loop flags on your own files: must as a decision (Engine above).
- The Mac and Linux screens not tried by hand since the old screen went: must, the manual pass.

### docs/design/REVISIT.md

- Papers, Open points, the drafts and `OPEN-POINTS.md`: stale, the panel's.
- The app tried by hand, nothing in a host since Live and FL, Bitwig's polyphonic modulation and renames: must for the DAW part of the manual pass; Bitwig's per-note modulation could inside it.
- Screen readers: after; the page's own accessibility was never checked with Narrator or VoiceOver, worth a line in the rc notes.
- Latency on a real device, Linux ALSA only, no ASIO: after.
- Looks picked from drawings: stale, the panel's.
- Built but never tried on the real thing (a real controller, the MiniLab, the Circuit, the CLAP pages, the strips with a real mouse): could inside the manual pass, for the owner's MiniLab and one plain keyboard; the rest after.
- Measured once, close to a limit (a kit timing test, the live record's cost, painting with every slot filled, the Hosted VST3 leak dump): after; the panel's paint stale.
- Left on purpose: after, each a deliberate choice; "Older saves (0.8.0 and before) refused" becomes part of the 1.0 rule.
- Sounds (the bank against the study, the review's weakest ten, the brief's picks, the 17 knob repairs unheard): after.
- Picks made to try first; the Silver lettering; Always Glide; the arrows with the lid open: stale, the panel's.
- Loading, Editing, the first minutes, 0.9.5, 0.9.6, the pins, the layout, the combine block, the names, the 0.11.0 repair, the one-ring look, the designer's page: each settled for now; stale where it names the panel's drawing, after otherwise; one is compatibility and counted under the 1.0 rule: a Sample setting is a fraction of the instrument list, so the catalogue only grows at its end.

## Sources

- Semantic Versioning 2.0.0: https://semver.org/
- GitHub REST API, releases (latest skips pre-releases): https://docs.github.com/en/rest/releases/releases
- Scoop's checkver script: https://github.com/ScoopInstaller/Scoop/blob/master/bin/checkver.ps1
- pacman's vercmp: https://man.archlinux.org/man/vercmp.8
- nfpm's configuration (version_schema, prerelease): https://nfpm.goreleaser.com/docs/configuration/
- The JUCE 9 licence: https://juce.com/legal/juce-9-licence/
- The VST 3 licence page and the 3.8 change: https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License and https://www.soundonsound.com/news/steinberg-adopt-mit-license-vst3
- Steinberg's validator: https://steinbergmedia.github.io/vst3_dev_portal/pages/What+is+the+VST+3+SDK/Validator.html
- WebView2 distribution: https://learn.microsoft.com/microsoft-edge/webview2/concepts/distribution
- pluginval: https://github.com/Tracktion/pluginval and https://github.com/Tracktion/pluginval/releases
- clap-validator: https://github.com/free-audio/clap-validator/releases
