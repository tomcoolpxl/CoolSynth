# CoolSynth on Linux

Investigated on 2026-12-03 on the user's Manjaro machine: x86_64, 16 threads, Clang 23, GCC 16, PipeWire 1.6.
Read beside `MACOS.md`: most of what the Mac port changed (the folders, the audio-thread watch) has a Linux twin.

## Where it stands

The user's choices are D408: Clang and GCC both, Linux as the work computer with releases later, the library in
`~/.local/share/CoolSynth`, and four fixes first, all done on 2026-12-03.

Everything builds with Clang 23 and with GCC 16: the app, the VST3, the CLAP and both test programs.
- Both full suites pass with either compiler: the engine's 342 groups, the main 529, the audio-thread watch included.
- The hosted VST3 test finds the Linux bundle, plays it and bounces it twice the same.
- The panel snapshots draw as on Windows: the bundled typefaces carry over.
- No sampled instrument was on this computer: the tests that need the library do not skip themselves, they play the
  test program's stand-in recordings.
- The main suite prints 158 JUCE debug assertions that fail no test: focus given to a hidden component, a
  `FontOptions` with both a typeface and a name, editors and processors, a non-ASCII plain string literal,
  parameters. Compare with a Windows run before chasing them.
- At the end of the main suite JUCE reports a leaked `ThreadPool` with 14 threads.

What GCC needed:
- The engine's drum headers wrote `decltype(front)::Snapshot front`, a member named after the member its type comes
  from. C++'s class scope rule forbids it; MSVC and Clang let it pass, GCC refuses it. Now `decltype(Owner::front)`.
- Since GCC 15 a replaced `operator new` is assumed to touch no global state, so the test programs' counting new
  read back the count from before it. `coolsynth_counted_new` (the engine's `CoolSynthFlags.cmake`) gives them
  `-fno-assume-sane-operators-new-delete`.
- `tests/PanelModelTests.cpp` compared two `std::uint32_t` with `expectEquals`; JUCE's `String` has no `<<` for a
  plain `unsigned int` on Linux. Now compared as `int`.

This computer is ready for audio work.
- The user is in the `audio` group: real-time priority up to 95, memory locking unlimited
  (`/etc/security/limits.d`).
- PipeWire with its JACK and ALSA layers; JUCE's app talks to either.

## How to build

The packages, by their Manjaro names: `clang`, `cmake`, `ninja`, `alsa-lib`, `freetype2`, `fontconfig`, `libx11`,
`libxrandr`, `libxinerama`, `libxcursor`, `libxi`, `libxext`, `libxcomposite`, `libxrender`, `glu`, `pipewire-jack`.
- No `webkit2gtk` or `curl`: CoolSynth builds with `JUCE_WEB_BROWSER=0` and `JUCE_USE_CURL=0`.

The `linux` preset (Clang, Ninja Multi-Config in `build`, tests on), so the Windows commands work too:
- `cmake --preset linux`
- `cmake --build --preset linux-debug`
- `ctest --test-dir build -C Debug --output-on-failure`
- The app: `build/CoolSynth_artefacts/Debug/Standalone/CoolSynth`; the plugins beside it in `VST3/` and `CLAP/`.
- A full Debug build takes a few minutes on this machine.

## What was wrong on Linux, and what is left

Fixed on 2026-12-03 (D408):
- `src/mcp/McpServer.cpp`: a client that hung up before its answer was sent ended the app, or the DAW holding the
  plugin. Linux has no `SO_NOSIGPIPE` and JUCE's socket write sends without flags; `writeAll` now sends with
  `MSG_NOSIGNAL` on Linux. A plugin must not change the whole process's SIGPIPE handling, so nothing else does.
- `SampleLibrary.cpp`: JUCE's common application data folder on Linux is `/opt`; the library is now
  `$XDG_DATA_HOME/CoolSynth/Library`, `~/.local/share/CoolSynth/Library` by default.
- `FlightRecorder.cpp`: the logs went to `~/Local/CoolSynth/logs`; now `$XDG_STATE_HOME/CoolSynth/logs`,
  `~/.local/state/CoolSynth/logs` by default.
- `tests/AudioThreadAlarm.cpp` (in the engine): the watch rebinds the test program's own PLT and GOT slots by walking
  its ELF dynamic section, as fishhook does on the Mac (plthook does the same; it is archived). It sees the heap,
  pthread locks and waits, libstdc++'s `condition_variable::wait`, the sleeps and the file calls.
- `AudioWorkers.cpp`: the three helpers run on Linux too, SCHED_RR at priority 20 where the user may (PipeWire's own
  audio threads run at 20 here, rtkit's ceiling), an ordinary thread otherwise; they sleep on a futex as Windows'
  sleep on an address. The suite ran with them on and did not hang as the Mac's did (TODO J2).
- `SampleMemory.cpp`: the block is taken with `mmap` and locked with `mlock` 16 MB at a time, as `VirtualLock` on
  Windows; past the user's lock limit (8 MB by default, unlimited in the `audio` group) the rest is touched only.
  The free memory that sizes it is `MemAvailable` from `/proc/meminfo`.
- The per-computer settings (`controller.json`, `plugin.options`, `library.path`) land in `~/.config/CoolSynth`,
  and saved sounds in `~/Documents/CoolSynth/My Sounds`: right as they were.

Fixed on 2026-12-15, after 0.13.0 (D561, D562), when the user first played it on COSMIC through PipeWire:
- The panel said "No audio output" while the sound played. JUCE's ALSA device keeps an error after one late buffer
  and reports "not playing" until it opens again; the app now trusts the audio blocks it is still asked for.
- No icon on the window: a Wayland desktop takes it from a menu entry matching the window's class, `CoolSynth`.
  `installer/linux/coolsynth.desktop` now says `StartupWMClass=CoolSynth`. For a local build, a copy of it with
  `Exec` pointing at the build goes in `~/.local/share/applications`, and the icon in `~/.local/share/icons`.
- The engine's live-tap test wanted ten records read in a second with none waiting between them; a busy computer
  or GitHub's runner reads fewer. Only the run with a wait now counts them.

Left, in `TODO.md` under J4:
- `CpuLayout::detect` and the flight log's memory reading are Windows-only; Linux has `/sys/devices/system/cpu`
  and `/proc/self/statm`.
- `Knob.cpp`: the mouse wheel takes the Mac's step; check how it feels.
- The MiniLab: JUCE on Linux uses the ALSA sequencer, which lets several programs open the same port, so "busy"
  never happens and the duplicate filter handles notes arriving twice. Checked with the MiniLab plugged in: its
  ports are "Minilab3 MIDI", "DIN THRU", "MCU/HUI" and "ALV", and `ml::isDawPort` picks the first.
- JUCE makes the app a MIDI 2.0 client of the sequencer, and the kernel turns its packets back into MIDI 1.0 for
  the MiniLab: a screen message arrived byte for byte (checked with `aseqdump`, 2026-12-03).
- The MiniLab's screen stuck on "DAW" after the player switched its program away and back (Shift + pad 3); the
  driver now connects again when the device reports it (D409). Not Linux's doing: the driver ignored the report on
  every system.
- SSE paths: on, as on Windows. Floating point: plain x86-64 has no fused multiply-add, so no contraction happens
  unless a `-march` with FMA is added; glibc's `sin` and `exp` can differ from Microsoft's in the last bit, yet the
  exact-number tests passed here.

Windows-only tools, each needing a Linux counterpart or none: `scripts/ci/*.ps1`, `tools/uia-check.ps1`,
`tools/zrythm/move-window.ps1`, the Inno Setup installer, `Install-MiniLabScripts.ps1`, the release workflow. The
Python tools (the listening pass, the engine map) and the MCP server have no Windows code.

## Plugins, DAWs and a release

- Folders for one user: `~/.vst3`, `~/.clap`, and `~/.lv2` if LV2 is added (JUCE builds it; Ardour hosts LV2 and
  VST3 but no CLAP).
- DAWs with VST3 and CLAP on Linux: Bitwig, Reaper, Qtractor. Ardour 9 and Renoise: VST3. FL Studio and Ableton have
  no Linux version, and under Wine they cannot load a Linux plugin.
- What others ship: Surge XT a .deb, an RPM, a zip, Flathub and Arch's own repositories; u-he an archive with an
  install script; Vital a .deb or a zip. Built on Ubuntu 22.04 (glibc 2.35) so older systems load them.
- Flatpak hosts cannot see plugins installed outside the sandbox, and an AppImage only suits the app.

## CI and the downloads (D410)

Set up on 2026-12-03; in the releases since 0.13.1 (D564). `.github/workflows/linux.yml` runs by hand only, the
release's `build-linux-assets` job builds with Windows and the Mac on every version tag.
- Built in an Ubuntu 22.04 container on GitHub's 24.04 runner, so the builds need glibc 2.35 or newer (Ubuntu 22.04,
  Debian 12, Mint 21, Fedora 36 and newer, Arch, Manjaro). GitHub is retiring its own 22.04 runner.
- `scripts/ci/SetUpLinuxContainer.sh` readies the container: JUCE's packages, Clang 23 from apt.llvm.org (22.04's
  libstdc++, GCC 12), CMake and Ninja from PyPI, nfpm, Xvfb; every version pinned.
- `scripts/ci/BuildAndTestLinux.sh` builds, tests (under `xvfb-run` where there is no screen) and packages, as on a
  Linux computer.
- `installer/linux/package.sh` makes the downloads:
  - `CoolSynth-linux-x64-<tag>.tar.gz`: the app, VST3 and CLAP with `install.sh`, which installs for one user
    (`~/.local/bin/coolsynth`, `~/.vst3`, `~/.clap`, a menu entry) and takes them away with `--uninstall`.
  - The `.deb` and the `.rpm` (nfpm, `installer/linux/nfpm.yaml`), for every user: `/usr/bin/coolsynth`,
    `/usr/lib/vst3`, `/usr/lib/clap`.
  - `install-linux.sh`, the one-line installer (`installer/linux/get.sh`): everything in one function called on its
    last line, so a download cut short runs nothing; it checks the archive's SHA-256 and runs its `install.sh`, as
    the user, never root. The release text shows it both ways:
    `curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh | sh`, and
    download, read, then run.
  - `PKGBUILD` for the AUR's `coolsynth-bin`, with the version and checksum filled in. Publishing needs the user's
    AUR account: `makepkg --printsrcinfo > .SRCINFO`, then commit both to `aur@aur.archlinux.org/coolsynth-bin.git`.
- `installer/linux/source-archive.sh` makes `CoolSynth-source-<tag>.tar.gz` with the submodules (the CLAP
  extensions, the engine), which GitHub's own "Source code" downloads leave out; JUCE stays out, and the archive's
  `JUCE-VERSION.txt` names the JUCE to fetch (the owner, 2026-12-29).
- The recorded instruments (D565): `coolsynth-instruments`, in every package, downloads them as the user runs it.
  - The packages install it and download nothing: the library is each user's own, and Debian's and Ubuntu's
    developers call downloads while a package installs a main cause of failed installs.
  - `package.sh` writes the families of `installer/Instruments.iss` into it (`instruments_list.py`), the same zips
    and SHA-256 sums as the Windows and Mac installers.
  - With no word it shows the families with their sizes and asks which to get; `list`, `install <names|all>`,
    `remove <names|all>` and `where` do it without asking. A family already there is skipped (`--force` gets it
    again); each keeps a mark with its zip's SHA-256, so a newer library shows as available.
  - It unpacks where the app reads the library: `COOLSYNTH_LIBRARY`, the folder in `~/.config/CoolSynth/library.path`,
    else `~/.local/share/CoolSynth/Library`. The zip waits beside the library, on the same disk, and needs twice the
    family's size free. Your own sounds (`Library/User`) are never touched.
  - It takes curl or wget, and unzip, bsdtar or python3; the .deb and .rpm recommend curl and unzip, the AUR package
    lists them as optional.
  - The one-line installer and the archive's `install.sh` ask at the end when there is a terminal, else name the
    command. On Linux the app's hint for a greyed sound names it.
  - Tried on 2026-12-15 with real downloads: the .deb on Ubuntu 22.04, the .rpm on Fedora, the AUR package on Arch
    (no unzip there: bsdtar), the archive's `install.sh` with and without a terminal; a changed checksum refused with
    nothing left behind.
- Tried on 2026-12-03 without GitHub, the job's steps in the same `ubuntu:22.04` container under Docker: built,
  both suites passed under Xvfb (the main one in 9 minutes). The builds need at most glibc 2.35 and GLIBCXX 3.4.30.
  The .deb installed on Ubuntu 22.04 and 24.04 and the .rpm on Fedora, the app and both plugins finding every
  library; `makepkg` built the AUR package from the archive; the one-liner installed into a spare home folder and
  refused a tampered archive; the source archive configured with no git. Found and fixed on the way: `libxi-dev`
  (JUCE 9's XInput), a `| head` that ended the script under `pipefail`, `install.sh` calling itself, the source
  archive's submodules outside its folder (`git submodule foreach` owns `$prefix`), the .deb without its licence.
- First run on GitHub, by hand on 2026-12-15 (Release, with tests): the first failed only the live-tap count (D561);
  the second built, passed both suites (the main one in 18 minutes) and uploaded the packages, 216 MB. About 40
  minutes in all.

## The order from here

- The app plays through PipeWire, with the MiniLab (the user, 2026-12-15). Next: the plugins in Bitwig or Reaper,
  and every room against Windows renders.
- The sampled instruments on Linux: download them into `~/.local/share/CoolSynth`, run the tests that need them.
- The CPU layout and the flight log's memory reading.
- Linux is in the releases since 0.13.1 (D564); left: the AUR package published from the user's account.

## Sources

- JUCE's Linux packages: https://github.com/juce-framework/JUCE/blob/master/docs/Linux%20Dependencies.md
- JUCE's real-time threads on Linux: https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_core/native/juce_SharedCode_posix.h
- Real-time limits on Arch: https://wiki.archlinux.org/title/Realtime_process_management
- rtkit's limits: https://raw.githubusercontent.com/heftig/rtkit/master/rtkit-daemon.c
- The 8 MB lock limit: https://lwn.net/Articles/876288 and https://man7.org/linux/man-pages/man2/mlock.2.html
- RealtimeSanitizer: https://clang.llvm.org/docs/RealtimeSanitizer.html; plthook: https://github.com/kubo/plthook
- XDG folders: https://specifications.freedesktop.org/basedir/latest/
- Plugin folders: https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html
  and https://raw.githubusercontent.com/free-audio/clap/main/include/clap/entry.h
- Surge XT's downloads and release build: https://surge-synthesizer.github.io/downloads and
  https://raw.githubusercontent.com/surge-synthesizer/surge/main/.github/workflows/build-release.yml
- u-he on Linux: https://u-he.com/support/faq/compatibility/install-paths-linux/
- CLAP in Linux DAWs: https://librearts.org/2024/11/clap-api-two-years-later/
- yabridge (Windows plugins in Linux hosts, not the other way): https://github.com/robbert-vdh/yabridge
- JUCE's Linux MIDI (ALSA sequencer only): https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_audio_devices/native/juce_Midi_linux.cpp
- SIGPIPE and MSG_NOSIGNAL: https://man7.org/linux/man-pages/man2/send.2.html
- Fused multiply-add defaults: https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html and
  https://devblogs.microsoft.com/cppblog/the-fpcontract-flag-and-changes-to-fp-modes-in-vs2022/
