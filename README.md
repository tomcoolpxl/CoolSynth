# CoolSynth

A bi-timbral, multi-engine synthesizer for Windows, Mac and Linux: virtual analog, FM, wavetable, granular, physical modelling, samples and sound chips, with an arpeggiator and chords, as a VST3, CLAP and Audio Unit plugin and a standalone app. Free and open source.

Website: [tomcoolpxl.github.io/CoolSynth](https://tomcoolpxl.github.io/CoolSynth/)

![CoolSynth in the Studio look with a two-layer sound: the title bar with the navigation, the top card with the layer's chain, the scope, the faders, the low row with Brightness, Space and the sound's name, the eight Pinned knobs, layer A's Layer lane, and its source, filter, envelope, modulation and effect cards](screenshot.png)

Two layers play at once, layered, split or by velocity.

Each layer has three sound sources, three filters or shapers and six effects, and each slot can hold any module of its type. Six master effects process both layers.

It comes with 219 sounds, an arpeggiator and a chord mode. It works with any MIDI keyboard or controller.

## Install

Everything is on the [latest release](https://github.com/tomcoolpxl/CoolSynth/releases/latest): the app, the VST3 and the CLAP, on the Mac also the Audio Unit. [Where it all goes, updating and removing it](docs/install.md).

Windows 10 or 11, 64-bit, with Microsoft's [WebView2 runtime](https://developer.microsoft.com/microsoft-edge/webview2/) (part of Windows 11, and already on most Windows 10 computers): install it with [Scoop](https://scoop.sh), for your user only. New to Scoop? [Getting it takes two lines](docs/install.md#getting-scoop).
```pwsh
scoop bucket add tomcoolpxl https://github.com/tomcoolpxl/scoop-bucket
scoop install coolsynth
```
To get the latest version later, one line:
```pwsh
scoop update coolsynth
```
Or run `CoolSynth-Setup` (the `.exe`) from the latest release, which can also download the recorded instruments. Windows may say the publisher is unknown, because it isn't signed: click More info, then Run anyway.

Mac with Apple silicon, macOS 13 or later: paste this in Terminal.
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh | bash
```
Or open `CoolSynth-Setup` (the `.pkg`), which can also download the recorded instruments. macOS blocks it once, because it isn't signed: click Open Anyway in System Settings > Privacy & Security.

Linux, 64-bit with glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36, Arch or newer): paste this in a terminal.
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh | sh
```
It installs for your user and asks which recorded instruments to download. The screen needs WebKitGTK 4.1 (`libwebkit2gtk-4.1-0` on Ubuntu and Debian, `webkit2gtk4.1` on Fedora, `webkit2gtk-4.1` on Arch): the `.deb`, `.rpm` and Arch packages bring it in, and with the one-line installer you install it yourself if it is missing. Or install the `.deb`, the `.rpm`, the Arch `PKGBUILD` or the `.tar.gz` from the latest release.

The release also has the app and the plugins as zip files for Windows and the Mac, the source with its submodules except JUCE, and checksums.

## Getting started

- Open the CoolSynth app, or put CoolSynth on an instrument track in your DAW.
- Play your MIDI keyboard, the on-screen keyboard, or in the app your computer keyboard: A S D F G H J K L are the white keys from C4.
- Click the sound's name to pick a sound from the list, or step through the sounds with ‹ and ›.
- Switch the Arp on in the title bar. Click Play to see the Arp and Chord; set Chord to Custom 1, click Learn and play a chord.
- Turn the eight Pinned knobs, or edit the whole sound in the Synth view.

## Features

- Sound sources
  - virtual analog, noise, 2- and 4-operator FM, wavetable, Karplus-Strong string, modal (bars, bells), granular
  - multisampled instruments, and your own WAV, AIFF and FLAC files, sliced or as a kit
  - add your own files from the sound browser's Samples tab; Tune finds their pitch, a folder plays as a keymap, round robin or at random
  - sound chips: NES, Game Boy, C64 SID, AY and YM, Konami's SCC
- Filters and shapers
  - ladder, diode ladder (LP, BP, HP), and state-variable with the Oberheim SEM's morph and the SID's 6581 and 8580
  - bit crusher, wavefolder, saturator, formant, comb
- Modulation
  - envelopes, LFOs with a drawn shape, an envelope follower and a 16-step sequencer with slide and accent per step
  - a 24-slot matrix per layer
  - in a CLAP host, the host's modulators move any continuous setting, a voice's own settings per note
- Arpeggiator and chords
  - one arpeggiator for the sound, playing layer A, B or both
  - 19 patterns, 13 divisions with triplets and dotted, swing, chance
  - the note of each step can be edited
  - Euclidean rhythms on two loops, one for the triggers and one for the notes, with rotate
  - step lanes: up to 16 steps, each on or off with its own velocity and length
  - Hold, for sequences of up to 64 steps; the on-screen keyboard's Hold is the same switch while the arp is on
  - chord memory: 12 chords and 3 custom chords you learn from the keys; the arp follows a chord change at once
  - the app follows a MIDI clock, and a sound can keep its own tempo
- Voices
  - poly, mono, legato and unison, glide, and per layer accent and slide
  - per layer key and velocity ranges, volume, pan and transpose
  - oversampled; a High quality setting doubles it for cleaner highs
- Effects
  - distortion, lo-fi, compressor, four-band EQ, tempo-synced ducking
  - phaser, flanger, chorus, vintage chorus, tremolo
  - tape and ping-pong delay, plate reverb with shimmer, room reverb
  - granular, pitch shifter, stutter
- Sounds
  - 219 in 15 rooms, all loudness-matched
  - init sounds, synthwave, techno, ambient, lo-fi, recreations of classic synths
  - 40 sampled acoustic instruments
- Controllers
  - MIDI learn with a range per control, and a setup wizard
  - mappings for the Akai MPK mini mk3, Novation Launchkey Mini MK3 and MK4, Arturia KeyLab Essential mk3 and MiniLab 3, NI Komplete Kontrol M32 and A series, and the Novation Circuit and Circuit Tracks
- MCP server
  - optional, in the app
  - Claude Code can read and set the sound, read and click the screen by name, and play notes

## Interface

The title bar holds Layer A and Layer B, the views Play, Synth and Matrix, the tempo, Undo and Redo, the Arp switch, Keys for the computer keys (in the app), Panic, the ? for pop-up hints and Preferences. A click on the logo shows the version. The sound's name with Init, Save and Revert sits under the scope and the faders.
- Layer B: + Layer B adds a second layer; a layer's right-click menu copies it to the other layer or deletes it.
- Play, Synth or Matrix, one at a time. Play: a large scope with the arp's pattern and its two Euclid loops beside it, the eight Pinned knobs, the arpeggiator and the chord mode. Synth: the whole sound, one layer at a time, as rows of cards, with the modulators, each tile showing its own curve and as many of their cards open as fit. Matrix: every modulation routing of the sound.
- A click on the arp's pattern shows the arp's steps in the scope's place: each step's velocity, length, on or off, note and octave, over the pattern and with the Euclid loops.
- A Layer lane in Play and Synth holds the picked layer's volume, pan, tuning, key and velocity ranges and voice settings, and with two layers how they play together.
- The eight Pinned knobs are saved with the sound. Each is a macro, or any setting you pin to it.
- The on-screen keyboard has the pitch and mod wheels; a switch on the hint line hides it. It shows the computer keys' letters while they play, and a line over the range of your MIDI keyboard.

The top card shows the signal chain of each layer and the master effects as tiles.
- Click a module to see its output on the scope, synced to the note's pitch; the padlock holds the picture.
- Beside it are faders with meters for Layer A, Layer B, the FX mix and the volume, the meter's peak level on the hint line; under them, Brightness and Space.

A card widens to show all its settings, or folds to its name. Cards are dragged by their head to reorder them. Some pictures are edited by dragging: a filter's cutoff and resonance, the step sequencer's steps, a layer's pan and volume on the Output picture's dot, and in the large view a click on a picture with the expand mark opens, the envelopes' times, levels and curves, the EQ's bands, an LFO's drawn shape, a sample's start and end, the loop points of the five built-in samples (the loop also moved whole, or set from a piece selected across its wave) and a grain's position and size. A recorded instrument or a file of your own plays the loop stored in it. The large view has the card's controls under the picture; a click outside it closes it. A click on a Sample or Grain card's sample opens the sound browser on its samples; the browser's Undo takes back the last load, and its Cancel puts everything back as it was when it opened. A sound file dragged from Explorer or Finder onto a Sample or Grain card loads there.

The hint line at the foot says what the control under the pointer does; pop-up hints show the same beside the control, and the ? on the title bar turns them off.

A dot under a knob shows that it is modulated; hover over the knob to see the range. While a note plays, a white dot on the ring shows where the modulation has it now.

![CoolSynth in the Play view with a two-layer sound, a chord held and the arp running: the scope with the chain's stages, the faders, the arp's picture, the eight Pinned knobs large, the Layer lane, and the chord and arp lanes](screenshot-lid.png)

Six themes are in Preferences: Studio (flat light grey, the default), Ice (light), Fresh (dark), Graphite (warm grey), Ember (dark grey and orange) and Prism (deep indigo). Preferences also sets the window size and turns the knobs' value arcs off.

![The Fresh theme: the title bar, the top card, the Pinned knobs and layer A's cards](screenshot-fresh.png)

## Documentation

- [Guide](docs/guide.md): the screen, playing, sounds, modulation, the arp and chords, your own samples, DAWs and controllers
- [All sounds by type](docs/sound-kinds.md)
- [Architecture](docs/architecture.md)
- [Release notes](docs/releases) and [all releases](https://github.com/tomcoolpxl/CoolSynth/releases)
- Related synths: [CoolSynth 303](https://github.com/tomcoolpxl/CoolSynth303), a bass line synthesizer modelled on the TB-303's circuit, and [CoolSynth 808](https://github.com/tomcoolpxl/CoolSynth808), a drum machine modelled on the TR-808's

To report a bug, build from source or propose a change, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

CoolSynth's own code is MIT licensed (see [LICENSE](LICENSE)).

It's built with [JUCE](https://juce.com) 9 under the free [Starter licence](https://juce.com/legal/juce-9-licence/). JUCE is not part of CoolSynth's licence: to build CoolSynth you use JUCE under its own terms (Starter is free within its conditions, or the AGPLv3).

The sampled instruments come from Versilian Studios' VSCO 2 Community Edition and the Versilian Community Sample Library, both CC0.

The interface's fonts are Inter, JetBrains Mono and Archivo, under the SIL Open Font License 1.1. Every third-party notice is in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt).

Other makers' names for synthesizers, instruments and sound chips used in CoolSynth are trademarks of their owners, used only to describe a kind of sound; CoolSynth is not affiliated with or endorsed by them.
