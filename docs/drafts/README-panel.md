# README: chapters still to write (package 13)

The README's panel, samples, controllers and MiniLab chapters are in `README.md` itself and match the app as built (commit e4ef539, packages 9 to 12 in).
This draft holds what the README still lacks, each part with the place it goes.

Applied for 0.9.0 (2026-12-06): the Download chapter and The app are in  now.

## The app (new, after Controllers)

**PREFS > AUDIO AND MIDI SETTINGS…** chooses the sound card, its buffer size and the MIDI inputs.

On its first start the app takes Windows Audio's low-latency mode at 128 samples where the sound card allows it, else its exclusive mode, else the shared mode, "Windows Audio". What you choose in the settings is kept. In the shared mode the buffer size has no effect.

**PREFS > MCP SERVER** lets Claude Code read and set the sound and play notes while it helps you. It is off until you switch it on, and only this computer can reach it.

The MCP line moves here from the end of Controllers, where it is today.

## Download: replaces lines 20, 22 and 30 to 34, at the release

Get the latest `CoolSynth-Setup` installer from the [Releases page](https://github.com/tomcoolpxl/CoolSynth/releases).

CoolSynth runs on 64-bit Windows 10 or 11. This release is for Windows only.

Sounds and projects saved with CoolSynth 0.8.0 or older do not open in this version.

The "Windows" part, lines 24 to 28, stays as it is; the "Mac" part, lines 30 to 34, goes.

## To check before the release

- Whether the Mac lines elsewhere go with the Download chapter's: line 133's Mac folder for your own samples, line 157's "on a Mac it hasn't been tried yet".
- Whether the 0.8.0 line belongs in the README or in the release notes alone (D454 puts it in the notes).
- "In the shared mode the buffer size has no effect": from `docs/design/LATENCY.md` and the code's comment in `src/standalone/StandaloneAudioSupport.h`, not measured on a real device.
- Line 145 names the ready setups; `src/midi/ControllerMap.cpp` also lists the Arturia MiniLab 3 for its driver switched off, which the README leaves out.
